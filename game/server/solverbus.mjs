import {activateOn} from './bank-frame-state.mjs'
import {receive as cable} from './tether.mjs'
import {receive as train} from './rail.mjs'
// Gateway-side timing only. Each rendering VM receives the large fields
// directly from the simulation host. The gateway orders 48-byte local-file
// commits between draw commands, never on a player's presentation clock.
import tls from 'node:tls'
import {serve,known,everyone} from './helpers.mjs'
import {readFileSync as file} from 'node:fs'
import {performance} from 'node:perf_hooks'
import {HEADER,split,period,describe,same,pin,transit} from './meshwire.mjs'
import {reporting,pulse} from './meshwire.mjs'
import {readFile} from 'node:fs/promises'
import {crc32} from 'node:zlib'
import {worldSecond} from './clock.mjs'
import {servingNodes} from './bank-render-routing.mjs'
const now=()=>worldSecond(performance.now()*.001)
export const message=0x31564c53
export function commit(info,when,reset){
  const b=Buffer.alloc(48)
  b.writeUInt32LE(0x31524850);b.writeUInt32LE(info.seq,4);b.writeUInt32LE(24,12)
  b.writeUInt32LE(message,16);b.writeUInt32LE(info.c,20)
  b.writeUInt32LE(info.session,24);b.writeUInt32LE(info.n,28)
  b.writeDoubleLE(when,32);b.writeUInt32LE(reset?1:0,40);b.writeUInt32LE(info.crc,44)
  return b
}
export class Sequence {
  constructor(channels){
    if(!channels?.length||!period(channels[0])||channels.some(c=>period(c)!==period(channels[0])))
      throw Error('A coupled model requires a common step')
    this.channels=channels
    this.period=period(channels[0])
    this.before=this.active=null
    this.gaps=0;this.publications=0;this.resets=0;this.freezes=0
    this.wasLate=false
  }
  joined(row){
    const first=row.get(this.channels[0])||[]
    const out=[]
    for(const entry of first){
      const parts=[entry]
      for(const c of this.channels.slice(1)){
        const part=row.get(c)?.find(q=>q.seq===entry.seq)
        if(part)parts.push(part)
      }
      if(parts.length===this.channels.length)
        out.push({seq:entry.seq,parts,id:parts.map(q=>[q.session,q.seq,q.crc].join('.')).join('-'),generation:parts.map(q=>q.session).join('-')})
    }
    return out
  }
  // The step is valid (a strict majority holds it). Before it becomes active, about nine in ten of the machines that follow the
  // present one must hold it too: whoever does not is out of the pool until it has caught up. Never longer than the limit, so a
  // dead reporter holds nobody up. For traffic and people the limit lies below the pause that would rebase them.
  waits(rows,old,use,clock){
    if(clock-old.at>=this.period*(transit(this.channels[0])?.18:.9))return false
    let on=0,have=0
    for(const row of rows.values())if(this.owns(row,old)){++on;if(this.owns(row,use))++have}
    return have<Math.ceil(on*.9)
  }
  step(rows,clock,expected,serving=false){
    // Use observations from the workers themselves, with independent
    // confirmation of all coupled channels and their payload checksums.
    // A slow worker can rejoin from the same two immutable endpoints later.
    if(this.active&&clock<this.active.at)return
    const counts=new Map(),samples=new Map()
    for(const row of rows.values()){
      for(const p of this.joined(row)){
        counts.set(p.id,(counts.get(p.id)??0)+1);samples.set(p.id,p)
      }
    }
    // At twelve workers three slow receivers left only nine timely votes.
    // Requiring ten stranded even the entire healthy cohort. A strict
    // majority still excludes any conflicting commit at this sequence.
    const floor=expected<8?Math.max(1,Math.ceil(expected*.76)):Math.floor(expected/2)+1
    const ready=[...samples.values()].filter(p=>counts.get(p.id)>=floor)
    // A total reporting outage is still a stall, even when there is no
    // quorum sample left from which to compute an age.
    const hold=()=>{
      if(this.active&&clock-this.active.at>this.period*.06&&!this.wasLate){
        ++this.freezes;this.wasLate=true
      }
    }
    const newest=ready.at(-1)
    if(!newest)return hold()
    const all=ready.filter(p=>p.generation===newest.generation).sort((a,b)=>a.seq-b.seq)
    const recent=all.at(-1)
    const old=this.active
    const overlap=(a,b)=>{
      let n=0
      for(const row of rows.values())
        if(this.owns(row,a)&&this.owns(row,b)&&++n>=floor)return true
      return false
    }
    const paused=old&&transit(this.channels[0])&&clock-old.at>this.period*.2
    const use=old&&all.find(p=>p.seq>old.seq)
    const resume=paused&&use&&old.generation===use.generation&&use.seq-old.seq<=5&&overlap(old,use)
    if(!old||old.generation!==recent.generation||recent.seq-old.seq>5||paused&&use&&!resume){
      // Transit describes ambient traffic and passenger motion, never
      // pilot input. Reserve two future half-second knots instead of
      // one for these large, bursty fields only. An interpolating car
      // and the attached camera still see the exact same endpoints.
      const reserve=[8,9].includes(this.channels[0])?2:1
      // Separate majorities need not hold even one common pair of files.
      // Never rebase a camera onto two unrelated points across a hole.
      let end,prior
      for(let i=all.length-1-reserve;i>0;--i){
        if(old&&old.generation===all[i].generation&&all[i].seq<=old.seq)break
        if(all[i-1].seq+1!==all[i].seq||!overlap(all[i-1],all[i]))continue
        end=all[i];prior=all[i-1];break
      }
      if(!end)return hold()
      end.at=clock+.86*this.period
      prior.at=end.at-(end.seq-prior.seq)*this.period
      end.rebase=true
      this.active=end;this.before=prior;this.resets++;this.wasLate=false
      this.publications++;return
    }
    if(!use||serving&&this.waits(rows,old,use,clock))return hold()
    const steps=use.seq-old.seq
    this.gaps+=steps-1
    // A previous city endpoint can have been held for minutes. Give
    // it the resumption time on *every* worker. Otherwise Pair::commit
    // discards it beyond 3.1 s, and an actor jumps to a future stamp.
    this.before=resume?{...old,at:clock}:old
    this.active=use
    use.rebase=!!resume
    use.at=resume?clock+steps*this.period:
      Math.max(old.at+steps*this.period,clock+this.period*(this.wasLate?1.6:.85))
    this.wasLate=false
    ++this.publications
  }
  owns(row,p){return p&&p.parts.every(q=>row?.get(q.c)?.some(x=>same(x,q)))}
  refresh(row,worker,index){
    const {before,active}=this
    if(!active)return false
    const previous=worker.bus[index]
    if(previous===active.id)return true
    if(!this.owns(row,active))return false
    const rebase=active.rebase||previous!==before?.id
    if(rebase&&before&&!this.owns(row,before))return false
    if(rebase&&before)for(const h of before.parts)activateOn(worker.sock,commit(h,before.at,true))
    for(const h of active.parts)activateOn(worker.sock,commit(h,active.at,rebase&&!before))
    worker.bus[index]=active.id
    // The states this machine holds in a row, newest last. A rebase clears its older ones (citizens.hpp Pair::clear, spindle Archive).
    const row_=rebase?before?[before.id]:[]:(worker.trail??=[])[index]??[]
    ;(worker.trail??=[])[index]=[...row_,active.id].slice(-5)
    return true
  }
  stats(rows,t,expected=0){
    const a=this.active
    const out={channels:this.channels,seq:a?.seq??0,period:this.period,ageMs:a?Math.round(Date.now()-a.parts[0].at):null,
      aheadMs:a?Math.round((a.at-t)*1000):null,gaps:this.gaps,freezes:this.freezes,
      activations:this.publications,resets:this.resets,receivers:0,
      raw:a?.parts.reduce((s,x)=>s+x.n,0)??0,compressed:a?.parts.reduce((s,x)=>s+x.size,0)??0}
    for(const row of rows.values())if(this.owns(row,a))++out.receivers
    // Expose pool indices and lag only. This distinguishes a dead
    // reporter from a single missing source without logging a peer.
    if(a&&out.receivers<expected){
      out.late=[]
      for(let id=1;id<=expected;++id){
        const row=rows.get(id)
        if(this.owns(row,a))continue
        const part=a.parts.find(h=>!row?.get(h.c)?.some(q=>same(q,h)))
        const seen=row?.get(part.c)?.at(-1)
        out.late.push({id,channel:part.c,lag:seen?.session===part.session?part.seq-seen.seq:null,
          reason:!row?'reporter':!seen?'missing':seen.session!==part.session?'generation':
            seen.seq<part.seq?'behind':'absent'})
      }
    }
    if(transit(a?.parts[0].c)){
      const b=a.parts[0].header
      out.census=Object.fromEntries(['inhabitants','visible','workers','walking','boardings','onboard','journeys','stopped','road','rail','air','signals'].map((k,i)=>[k,b.readUInt32LE(64+i*4)]))
      out.census.simulation=b.readDoubleLE(112)
      out.census.local=b.readDoubleLE(120)
      out.census.checks=b.readUInt32LE(136)
      out.census.nearby=b.readUInt32LE(140)
    }
    if(a?.parts[0].c===5){
      const b=a.parts[0].header
      out.tether=Object.fromEntries(['seconds','stressGPa','swayM','seaNewtons','moonNewtons','windMS'].map((k,i)=>[k,b.readDoubleLE(64+i*8)]))
    }
    return out
  }
}
let controller,undrawn=[],coupled=[],wanted=[]
// shareRows.undrawn (off by default): channels no machine of this pool draws: the closed cities 2,6,7,8,9 (PERI_RETIRE=127) and the old elevator 5 (PERI_RETIRE
// with PERI_CIV_CABLE=1, scene.cpp getLift). They are delivered as before, but a machine that lags on them alone stays in the pool, and they do not count when
// two machines' worlds are compared. Weather (3,4) is always drawn and is refused here.
let undrawnNow=()=>null,seenList=null,provenFor=[]
// The list counts only for machines whose fingerprint (program and all PERI_ settings, sent once by the worker) is named in shareRows.undrawnFor: whoever
// changes a setting or the program changes the fingerprint and the list falls away by itself. ['any'] is for the lab only. Missing = the list does not count.
// The replacement cable still samples model 5. The old city feeds alone
// are unused by this exact renderer with PERI_RETIRE=127.
const cityOnlyPrints=new Set(['304f90e7031e2888d3fabdc9f51ed719','81854499731a5fb7f5a8f4d455a556e7','70ae0fc1eed2f13f7d84e9fa4bc7bb71','00a8fdc6cb88fdb3102a0ba09ab0e490','a61e881f5b720ceeadf75501add2bd0b','d61ea5812aa5295da30d1a411a717b46','88768ab0c3d8d9ce1f6c6839b3530b47','3180cb9b5e848d716a3da57a373c5a1e','d9e5d10f3b371b06747821719073c79f','ad63ed405822a6a885967b58ade2ec06','3c0da91bbbd27a9430b1986109c2c6ea','ea543384ec89afe82d3733273ed24cd3','14fa70a746344baebcc6d88b3976eb6e','04b22a7d2f4f51f7e49d8517ec89d4b6','24f57524e8223850381a4d868d292f4f','64e7574ed8e93cc3037d4520f3c3d3d0','e603e651867e4094755fc349eb701045','6938f7eaf74cc3c5b1371205836ef6d8','0de7ad682c159da505300eef091202b2','5ee97170b761043cedd9a2116f47ee0f','4d95e98f8d29456fbfaf3c08ad3edd2c','e287ec248f2ba702350ec1cad72511b4','5dff2ac4ad6a45914e4685ba1839e565'])
const cityOnlyChannels=new Set([2,6,7,8,9])
function shut(n,i){
  if(!undrawn[i])return false
  const key=n.realPrint??n.print
  if(cityOnlyPrints.has(key))return coupled[i].every(c=>cityOnlyChannels.has(c))
  return provenFor.includes(key)||provenFor[0]==='any'
}
export const undrawnFrom=f=>{undrawnNow=f}                               // share.mjs hands over the live settings: a change of config.json counts at once
function lookUndrawn(){const q=undrawnNow()??null;if(q===seenList)return;seenList=q;provenFor=Array.isArray(q?.undrawnFor)?q.undrawnFor:[];setUndrawn(q?.undrawn)}
function setUndrawn(list){
  let l=Array.isArray(list)?list:[];if(!l.every(c=>c===5||transit(c))){console.error('shareRows.undrawn refused: only city channels and 5');l=[]}
  wanted=l;undrawn=coupled.map(g=>g.every(c=>l.includes(c)))
}
// for counting only: does the world of this machine differ from an earlier one (JSON of its bus) in any channel other than the cities and the old elevator?
export function differs(n,was){const b=JSON.parse(was??'null');return coupled.some((g,i)=>!g.every(c=>c===5||transit(c))&&(n.bus?.[i]??null)!==(b?.[i]??null))}
// the world a machine draws, without the channels nobody draws
export const drawnBus=n=>n.bus?undrawn.length?undrawn.map((u,i)=>shut(n,i)?0:n.bus[i]??null):n.bus:null
export function primeSolver(n){
  if(!controller)return
  n.bus=[];n.trail=[]
  n.solving=true
  controller.refresh(n)
}
export function alignSolvers(ms){controller?.align(worldSecond(ms*.001))}
// For share.mjs: the states a machine draws a strip with, and whether another machine draws the very same picture of it. Machines keep their older half-second
// states and take the pair by the strip's own time (citizens.hpp Pair::window: 4 older, spindle-live.hpp Archive: 6), so up to three steps MORE do no harm. Air (channels
// 3 and 4) keeps two only: there the states must be equal. A strip whose time is not safely inside its own pair (state late or held) needs equal states as well.
export function statesFor(n,time){return controller?controller.states(n,time):null}
export function drawsSame(n,s){return !!s&&s.every((q,i)=>shut(n,i)||n.bus?.[i]===q.now||q.span&&(j=>j>0&&n.trail[i][j-1]===q.before)(n.trail?.[i]?.lastIndexOf(q.now)??-1))}
export function solverStats(){return controller?.report()}
// Only serve the already committed simulation sample. Never let a query
// supply a path, choose a sequence, or ask a renderer to produce data.
const publicMaps=new Map()
export async function streetState(req,res,channel=2){
  const info=controller?.street(channel)
  let publicMap=publicMaps.get(channel)
  res.setHeader('Cache-Control','private, no-cache')
  if(!info)return res.writeHead(503).end()
  const etag='"'+info.session+'.'+info.seq+'.'+info.crc+'"'
  res.setHeader('ETag',etag)
  res.setHeader('X-Simulation-Sequence',info.seq)
  if(req.headers['if-none-match']===etag)return res.writeHead(304).end()
  try{
    if(publicMap?.etag!==etag)publicMap={etag,bytes:readFile(pin(info)).then(b=>{
      if(b.length!==info.n||crc32(b)!==info.crc)throw Error('Missing street state')
      return b
    })}
    publicMaps.set(channel,publicMap)
    const b=await publicMap.bytes
    if(res.destroyed)return
    res.writeHead(200,{'Content-Type':'application/octet-stream','Content-Length':b.length}).end(b)
  }catch{
    if(publicMaps.get(channel)?.etag===etag)publicMaps.delete(channel)
    if(!res.destroyed)res.writeHead(503).end()
  }
}
export function attachSolvers(nodes,plan,port){
  const groups=plan.groups.map(ch=>new Sequence(ch))
  coupled=groups.map(g=>g.channels);setUndrawn(wanted)
  const channels=new Set(groups.flatMap(g=>g.channels))
  if(channels.size!==plan.groups.flat().length||!Number.isInteger(plan.nodes)||plan.nodes<1)throw Error('Invalid simulation plan')
  const rows=new Map(),clients=new Map()
  const extra=new Map(),rowOf=id=>rows.get(id)??extra.get(id)   // helpers follow the world, they do not vote
  function refresh(node){
    if(!node.bus||!node.solver||node.sock.destroyed)return
    const row=rowOf(node.id)
    node.solving=!groups.map((g,i)=>g.refresh(row,node,i)||shut(node,i)).every(Boolean)
  }
  controller={states:(n,t)=>groups.map((g,i)=>{const now_=n.bus?.[i],l=n.trail?.[i],a=g.active,b=g.before
    return {now:now_,before:l?.at(-2),span:!g.channels.some(c=>c===3||c===4)&&!!a&&!!b&&a.id===now_&&l?.at(-1)===now_&&l.at(-2)===b.id&&Number.isFinite(t)&&t>b.at+.05&&t<a.at-.05}}),refresh,street:c=>groups.find(g=>g.channels[0]===c)?.active?.parts[0],
    report:()=>groups.map(g=>g.stats(rows,now(),plan.nodes)),align(t){
    if(t>=deadline)advance(t)
  }}
  // Who votes on the next step: the machines that draw. A machine without one full state has no vote yet. If fewer than five, or
  // no majority of the group, can vote (start, reconnection), the first machines vote as before. They also do when a step is overdue
  // by three seconds and two steps: machines on slow links can hold different steps and would never agree, and the world must not stop.
  const roll=(g,i,t)=>{
    const team=servingNodes(nodes)
    if(team===nodes||g.active&&t-g.active.at>Math.max(3,2*g.period))return null
    const vote=new Map()
    let asked=0
    for(const n of team.values()){
      if(!n.bus||!n.solver||n.sock.destroyed||shut(n,i))continue
      ++asked
      const row=rowOf(n.id)
      if(row&&g.joined(row).length)vote.set(n.id,row)
    }
    return vote.size>=5&&vote.size*2>asked?vote:null
  }
  let deadline=0
  const advance=t=>{
    lookUndrawn()
    for(const [i,g] of groups.entries()){
      const vote=roll(g,i,t)
      g.step(vote??rows,t,vote?.size??plan.nodes,!!vote)
      if(g.channels[0]===5&&g.active)cable(g.active.parts[0],g.active.at,g.before)
      if((g.channels[0]===8||g.channels[0]===9)&&g.active)train(g.active.parts[0],g.active.at,g.before)
    }
    for(const n of everyone(nodes))refresh(n)
    deadline=Math.min(...groups.map(g=>Math.max(t+.001,g.active?.at??t+.014)))
  }
  const listen=serve(tls,{
    key:file('keys/gateway.key'),cert:file('keys/gateway.crt'),ca:file('keys/ca.crt'),
    ALPNProtocols:[reporting],
    requestCert:true,rejectUnauthorized:true,minVersion:'TLSv1.3',handshakeTimeout:4200
  },function(s){
    const who=known(s,this,/^node-[1-9]\d*$/)
    if(!who||!who.helper&&who.id>plan.nodes)return s.destroy()
    const id=who.id,into=who.helper?extra:rows
    clients.get(id)?.destroy()
    const row=new Map()
    into.set(id,row);clients.set(id,s)
    s.setNoDelay(true);s.setKeepAlive(true,5500)
    const read=split(HEADER,h=>{
      const info=describe(h)
      if(!channels.has(info.c))throw Error('Unsubscribed model')
      let list=row.get(info.c)||[]
      if(info.session!==list.at(-1)?.session)list=[]
      if(info.seq>(list.at(-1)?.seq??0))list.push(info)
      if(list.length>(transit(info.c)?15:6))list.shift()
      row.set(info.c,list)
      return 0
    })
    s.on('data',data=>{try{read(data)}catch{s.destroy()}})
    s.on('error',()=>s.destroy())
    s.on('close',()=>{if(clients.get(id)===s){clients.delete(id);into.delete(id)}})
  })
  const timer=setInterval(()=>advance(now()),42)
  const receipts=setInterval(()=>{
    for(const [id,s] of clients){
      if(s.alpnProtocol!==reporting||s.destroyed||!s.writable)continue
      if(s.writableLength>65536)s.destroy()
      else s.write(pulse(groups,rowOf(id)))
    }
  },1100)
  listen.on('close',()=>{clearInterval(timer);clearInterval(receipts)})
  return listen.listen(port,'::')
}
