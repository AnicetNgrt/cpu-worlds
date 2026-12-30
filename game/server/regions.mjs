/** One picture is drawn in strips by several machines. Each strip comes back as pixels without loss and goes to the joiner
 * (join.mjs, ../stream), which makes one video stream of them. A picture leaves when its last strip is there, never with one missing.
 */
import {acceptsProof,canRepeat,frameStats} from './bank-frame-state.mjs'
import {statesFor,drawsSame,drawnBus} from './solverbus.mjs'
import {worldSecond} from './clock.mjs'
import {servingNodes,standbyHelpers,beginDelivery,sentStrip} from './bank-render-routing.mjs'
import {uniqueCities} from './city-unique.mjs'
import {performance} from 'node:perf_hooks'
import {admit,completeBand,repackLease} from './elastic.mjs'
import {limitTeams,shown,ownMachines} from './team-limits.mjs'
import {safe,drawsPolygons,rememberFields,phase62} from './share.mjs'
import {helpers} from './helpers.mjs'
import {selectSupply} from './supply.mjs'
import {calibration,estimateJobs,tailPlan} from './fresh.mjs'
import {renderRegions,nodes as physicalNodes,canDraw} from './pool.mjs'
import {rescuePolicy,chooseRegionOwner,raceRegionJob} from './rescue.mjs'
import {planTeams,applyTeam} from './teams.mjs'
import {windows,paddedRegion,crop,regionLimit,gridFor} from './windows.mjs'
import {repartition} from './reshape.mjs'
import {rebalance} from './balance.mjs'
import {cityAt,spreadCities,warmed} from './city-commands.mjs'
import {cityTrace} from './city-job-trace.mjs'
const now=()=>performance.now()
// Numeric totals on the existing health snapshot only. Times accumulate
// in microseconds. The two weak keys are a layout and one dispatched view.
const screens62=new WeakMap(),shots62=new WeakMap()
const micros62=x=>Math.round(Math.max(0,x)*1000)
function plus62(k,n=1){
  const next=phase62[k]+n
  if(Number.isSafeInteger(next)&&next>=0)phase62[k]=next
  else fault62()
}
function fault62(){if(phase62.errors<Number.MAX_SAFE_INTEGER)phase62.errors++}
function bin62(m,t){
  const n=Math.floor((t-m.at)/1000)
  if(n>0){
    const low=n>1?0:m.complete
    phase62.lowest=phase62.seconds?Math.min(phase62.lowest,low):low
    plus62('seconds',n);plus62('frames',m.complete);plus62('empty',n-(m.complete>0?1:0))
    m.at+=1000*n;m.complete=0
  }
}
function begin62(r,v,start){
  try{
    if(!r?.live||!Number.isInteger(r.count)||r.count<1)return
    const t=now()
    let m=screens62.get(r)
    if(!m||m.run!==r.run)screens62.set(r,m={run:r.run,at:t,complete:0})
    bin62(m,t);plus62('started')
    shots62.set(v,{m,start,entry:t,n:r.count,frame:v.frame,seen:new Set(),owners:new Map(),work:new Set(),
      cpu:0,cores:0,load:0,raw:0,own:0,maxOwn:0,setup:0,send:0,phase:0,clocks:0,
      backup:0,contested:0,unknown:0})
  }catch{fault62()}
}
function sent62(item,stat,tile,{contested,rescueStart},before){
  try{
    const t=now(),{r,v,s}=item,f=shots62.get(v),i=s.index
    if(!f||f.m!==screens62.get(r)||f.m.run!==r.run||f.n!==r.count||v.frame!==f.frame||
       !r.live||!Number.isInteger(i)||i<0||i>=f.n||f.seen.has(i))return
    f.seen.add(i)
    const k=f.seen.size,a=stat.screen62,p=a&&stat.phase
    f.first??=t
    if(k===Math.ceil(f.n/2))f.middle=t
    if(k===f.n-1)f.penult=t
    f.send+=t-before
    if(contested)f.contested++
    if(rescueStart!=null)f.backup++
    if(a){
      f.raw+=tile.ms
      if(a.work)f.work.add(a.work)
      if(a.whole!=null){f.clocks++;f.own+=a.own;f.maxOwn=Math.max(f.maxOwn,a.max)}
    }else f.unknown++
    if(p&&Number.isFinite(p.cpu)&&stat.cores>0){
      f.phase++;f.cpu+=p.cpu;f.setup=Math.max(f.setup,p.setup)
      if(!f.owners.has(stat.id))f.cores+=stat.cores
      const used=(f.owners.get(stat.id)||0)+p.cpu/stat.cores
      f.owners.set(stat.id,used);f.load=Math.max(f.load,used)
    }
    if(k!==f.n)return
    shots62.delete(v)
    const {m}=f,us=micros62,add=plus62
    bin62(m,t);add('complete')
    if(!Number.isSafeInteger(f.frame)||f.frame<=(m.frame??-1)){add('stale');return}
    m.frame=f.frame;m.complete++
    if(m.last!=null){
      const gap=us(t-m.last)
      add('gaps');add('gap',gap);phase62.maxGap=Math.max(phase62.maxGap,gap)
      if(gap<=1000000)add(gap<=33000?'g33':gap<=66000?'g66':gap<=125000?'g125':gap<=250000?'g250':gap<=500000?'g500':'g1000')
    }
    m.last=t
    add('strips',k);add('races',f.contested);add('wins',f.backup)
    add('age',us(t-f.start));add('first',us(f.first-f.start));add('middle',us(f.middle-f.start))
    add('last',us(t-(f.penult??t)));add('writes',us(f.send))
    if(f.phase===k){add('cpuN');add('cpu',us(f.cpu));add('pooled',us(f.cpu/f.cores));add('fixed',us(f.load));add('setupMax',us(f.setup))}
    if(!f.unknown){add('rawN');add('raw',us(f.raw))}
    if(f.clocks===k){add('clockN');add('own',us(f.own));add('maxOwn',us(f.maxOwn))}
    if(f.work.size){
      let sum=0,max=0
      for(const w of f.work){sum+=w.sum;max=Math.max(max,w.max)}
      add('helpN');add('help',us(sum));add('maxHelp',us(max))
    }
    if(!a)return
    const prep=a.pass-a.start
    add('tailN');add('entry',us(f.entry-f.start));add('issue',us(a.start-f.entry));add('plan',us(prep))
    add('rtt',us(stat.rtt));add('service',us(stat.ms));add('encode',us(tile.encode))
    add('assembly',us(before-a.received));add('write',us(t-before))
    if(a.far!=null){add('farN');add('afterFar',us(a.received-a.far))}
    if(p&&Number.isFinite(p.cpu)){add('phaseN');add('setup',us(p.setup));add('tailCPU',us(p.cpu));add('pending',p.pending)}
    if(p?.pre&&p.post){
      add('spanN');add('preLo',us(p.pre[0]-prep));add('preHi',us(p.pre[1]-prep))
      add('postLo',us(p.post[0]));add('postHi',us(p.post[1]))
    }
  }catch{fault62()}
}
let generation=0
function signal(c,message){
  if(c.socket.readyState===1)c.socket.send(JSON.stringify(message))
}
export function deactivate(c){
  const r=c.tiles
  if(!r)return
  c.tiles=null
  r.live=false
  clearTimeout(r.shot?.timer)
  if(r.shot&&!r.shot.released)release(r.shot)
}
function eligibleRegions(workers,cfg){
  return workers.filter(n=>canDraw(n,cfg)&&n.regions&&n.windows&&!n.syncing&&!n.sock.destroyed&&
    (!cfg.regionMask?.length||cfg.regionMask.includes(n.id))&&(!cfg.mask?.length||cfg.mask.includes(n.id)))
}
// How long newly opened pages take, in ms after the connection: to their agreement to H.264 and to the first order. Numbers only, the last 64 pages, nothing about whom.
// opened - ready = pages that never got that far, or are on their way.
export const landing={opened:0,ready:0,last:[]}
function landed(c){
  if(c.landAt===undefined)return
  const ms=t=>Math.round(t-c.landAt)
  landing.ready++;landing.last.push([c.agreedAt===undefined?-1:ms(c.agreedAt),ms(now())]);if(landing.last.length>64)landing.last.shift()
  c.landAt=undefined
}
// The layout of a player's picture. A page that takes H.264 has one as soon as two machines can draw.
export function layOut(c,cfg,workers){
  if(!cfg.regions||!c.h264||c.codec==='jpeg')return deactivate(c)
  if(c.tiles)return
  const list=eligibleRegions(workers,cfg).sort((a,b)=>b.cores-a.cores||a.id-b.id)
  const count=Math.min(cfg.autoBands??12,3*list.length,regionLimit(cfg))
  if(list.length<2||count<2)return
  const parts=Array.from({length:count},(_,index)=>({index,node:list[index%list.length],waiting:0,reset:true}))
  c.tiles={run:++generation,count,parts,live:true,columns:cfg.layoutByCount?.[count]?.cols??cfg.regionColumns,resize:!!cfg.cutBalance}
  landed(c)
}
// ---- One record per picture, on the player's layout (r.shot): 25 ms after half of its strips are back the next picture may start, so two can be in work.
// A strip of the next one whose machine is still busy goes to a free machine; without a free one its order waits (s.queued) until the machine is done.
const PATIENCE=25
function release(shot){
  if(shot.released)return
  shot.released=true
  shot.at=now()
  clearTimeout(shot.timer)
  shot.c.waiting--
  shot.wake?.()
}
function stripBack(shot){
  if(++shot.back>=shot.total){if(shot.released)shot.wake?.();else release(shot)}
  else if(!shot.timer&&shot.back>=shot.half)shot.timer=setTimeout(safe('release',release),PATIENCE,shot)
}
// The state of the world this picture shows is gone, or nobody could draw one of its strips: it is not shown, the next one starts.
export const pictures={made:0,lost:0,again:0,kept:0,queued:0,moved:0,passed:0,prevented:0}
function lose(shot,r){
  if(shot.lost)return
  shot.lost=true;pictures.lost++;shot.drop()
  for(const p of r.parts)if(p.queued?.shot===shot)p.queued=null
  release(shot)
}
const TOO_LATE=500
// ---- A machine whose host leaves it almost no time ends its strip last, however few pieces it has, and the whole picture waits for it.
// Below SLOW of the usual speed for SLOWFOR ms it holds no strip: the quickest machine without one takes it. It goes on drawing pieces for others, as many as its
// speed allows (partPace), and that measures it. At WELL or more for WELLFOR ms it may hold strips again. Between the two nothing changes.
// Without a free quick machine the strip stays where it is. One strip a picture.
const SLOW=.3,WELL=.6,SLOWFOR=1000,WELLFOR=5000,UNSEEN=3000
// Only actual work can extend a run. Reweighting the whole team cannot qualify a receiver.
function readyReceiver(n,at){
  return n.slowAt===undefined&&n.partPace>=WELL&&at>=n.quickLast&&at-n.quickLast<UNSEEN&&n.quickLast-n.quickStart>=WELLFOR
}
function weigh(n,at){
  const v=n.partPace??1,seen=n.weighedAt
  n.weighedAt=at
  if(v<WELL||at-n.quickLast>=UNSEEN)n.quickStart=n.quickLast=undefined
  if(!(at-seen<UNSEEN))n.slowSince=n.wellSince=undefined      // nobody looked for a while: the time in between says nothing
  if(n.slowAt===undefined){
    if(v>=SLOW)n.slowSince=undefined
    else if(at-(n.slowSince??=at)>=SLOWFOR){n.slowAt=at;n.wellSince=undefined}
  }else if(v<WELL)n.wellSince=undefined
  else if(at-(n.wellSince??=at)>=WELLFOR)n.slowAt=n.slowSince=n.wellSince=undefined
}
const usable=(n,nodes)=>!n.sock.destroyed&&!n.syncing&&nodes.get(n.id)===n
// The quickest machine that has nothing to do and holds no strip of this picture.
function freeMachine(r,allowed,nodes,at){
  const taken=new Set(r.parts.flatMap(p=>[p.node,p.on,p.handoff?.winner])),speed=n=>n.cores*(n.partPace??1)
  let best=null
  for(const n of allowed)if(!taken.has(n)&&readyReceiver(n,at)&&n.aside===undefined&&!n.jobs.size&&usable(n,nodes)&&
    !n.queue?.length&&!n.partNext&&!n.partNow?.units?.size&&!n.help&&!n.partMute&&!(n.skipUntil>at)&&
    !(at-n.lateAt<30000)&&(!best||speed(n)>speed(best)))best=n
  return best
}
// A strip that came more than TOO_LATE ms after its picture was let go, or whose machine is slow: another machine has it for ten seconds.
function moveAway(r,s,allowed,nodes,at,shot){
  const h=s.handoff?.home===s.node?s.handoff:null,on=h?h.winner:s.node
  if(on.slowAt===undefined&&h&&h.home.slowAt!==undefined)h.until=Math.max(h.until,at+10000)      // its own machine is still slow: the strip stays away
  const late=s.tooLate&&!(h&&h.winner!==s.on),slow=on.slowAt!==undefined&&!shot.movedSlow
  s.tooLate=false
  if(!late&&!slow)return
  const n=freeMachine(r,allowed,nodes,at)
  if(!n)return
  s.handoff={home:s.node,winner:n,until:at+10000}
  if(slow)shot.movedSlow=true
  pictures.moved++
}
export function isAvailable(c,cfg,nodes){
  const r=c.tiles
  if(!r)return true
  const lost=r.parts.some(s=>!usable(s.node,nodes))
  if(lost&&!eligibleRegions([...nodes.values()],cfg).length){deactivate(c);return true}
  const s=r.shot
  if((lost||r.demand?.drain)&&r.parts.some(p=>p.waiting)&&!(lost&&s?.released&&now()-s.at>1000))return false      // the layout is about to change: first everything comes back
  return (!s||s.released)&&r.parts.every(p=>!p.queued&&p.waiting<2)
}
function cuts(r,cfg){
  return windows(r.count,{...cfg,regionColumns:r.columns})??windows(r.count,{regionWindows:gridFor(r.count),regionPad:cfg.regionPad})
}
// Every strip of every player has a number of its own, whichever machine draws it.
export const regionStream=(pilot,index)=>0x40000000+32*pilot+(index&31)+(index>=32?0x20000000:0)
// A late order can miss an activation between the first strip and a
// rescue. Keep the two weather ids by value. For trains and people the
// renderer can also select the original pair by time from its history.
const stalePicture=Symbol('weather advanced before first order')
function pictureWorld(n,v){
  const pair=n.activeFields
  return {a:pair?.[0],b:pair?.[1],states:statesFor(n,worldSecond(v.t)),bus:JSON.stringify(drawnBus(n))}
}
function drawsPicture(n,w){
  if(n.activeFields?.[0]!==w.a||n.activeFields?.[1]!==w.b)return false
  return w.states?drawsSame(n,w.states):JSON.stringify(drawnBus(n))===w.bus
}
// begin(c,v): a picture starts. strip(c,v,at,data) hands a strip to the joiner, data null: the pixels of the picture before stay. done(c,v,made): all strips are there. drop(c,v): it will not be finished.
export function dispatchRegions(pilots,getView,cfg,{begin,strip,done,drop,capture,onError,start,onReady}){
  const worlds=new WeakMap()
  function pinWorld(n,v){
    let w=worlds.get(v)
    if(!w){w=pictureWorld(n,v);worlds.set(v,w)}
    return w
  }
  const nodes=servingNodes(physicalNodes)
  const jobs=new Map(),reservations=new Map(),issued=new Map()
  const eligible=eligibleRegions([...nodes.values()],cfg)
  const open=cfg.cityCommands?eligible.filter(n=>!n.cityPending):eligible
  // Every synchronized machine of the serving group draws. A late echo or a busy host lowers its share (partPace), never its place.
  const pool=open.length?open:eligible
  for(const n of pool)weigh(n,start)
  if(helpers.size)selectSupply([...standbyHelpers(helpers).values()],cfg,start)
  const limits=limitTeams(pilots,pool,cfg,start,pool,[...nodes.values()].filter(n=>n.regions&&!n.sock.destroyed&&(!cfg.regionMask?.length||cfg.regionMask.includes(n.id))&&(!cfg.mask?.length||cfg.mask.includes(n.id))))      // cfg.vmChoice: null while it is off
  const policy=rescuePolicy(cfg,pilots.map(c=>c.p?.id)),budget={used:0}
  const teams=planTeams(pilots,pool,cfg,start)
  let guarded=false
  for(const c of pilots){
    const r=c.tiles,v=getView(c)
    begin62(r,v,start)
    const city=cfg.cityCommands&&cityAt(v,r,cfg)
    if(city)guarded=true
    r.cuts??=cuts(r,cfg)
    const lease=teams?.get(r),given=(lease&&cfg.shareRows?.poly?.part?pool:lease?.subset)??pool,wished=limits?.pick(c,given)??given,allowed=ownMachines(c,wished===given&&lease?.subset===given?pool:wished,cfg,start)??wished,limited=limits?.has(c)||allowed!==wished
    if(r.count===12||r.count>=24)rebalance(c,r,v,cfg,start)
    else repartition(c,r,v,cfg,start)
    const local=cfg.regionRescue?.packLease?repackLease(lease,allowed,start,cfg):null
    const sample=admit(c,allowed,cfg,start,reservations,local??lease?.pair,r)
    if(lease){
      if(!limited)applyTeam(lease,sample,pool)
      v.placement=lease.snapshot
    }
    if(limited&&sample)sample.info.pool=pool.length      // the page shows them against all there are
    if(sample&&cfg.relativeRate===true)sample.relative={frame:v.frame,capture:start,pool:allowed,view:v,cuts:r.cuts,nodes:[],effort:[]}
    if(sample&&cfg.regionHeat===true)
      sample.heat={frame:v.frame,capture:start,pool:allowed,view:v,cuts:r.cuts.map(q=>({...q})),nodes:[],effort:[],payload:[],profiles:[],service:[]}
    if(sample)v.elastic=sample.info
    const shot=r.shot={c,total:r.count,back:0,here:0,released:false,at:0,timer:0,half:Math.ceil(r.count/2),wake:onReady,made:[],drop:()=>drop(c,v)}
    begin(c,v)
    beginDelivery(c,r,v)
    const waits=[]
    for(const s of r.parts){
      const item={c,s,r,v,cut:r.cuts[s.index],shot,city,allowed,reset:!!s.reset,tries:0}
      s.reset=false
      if(s.waiting){
        const free=freeMachine(r,allowed,nodes,start)
        if(free)give(free,item,null)
        else{
          pictures.queued++;waits.push(s)
          s.queued={shot,go(){
            s.queued=null
            if(gone(item))return shot.drop()
            const at=now()
            moveAway(r,s,allowed,nodes,at,shot)
            const node=choose(item,chooseRegionOwner(r,s,allowed,policy,at))
            if(!node)return lose(shot,r)
            s.waiting++;s.order=item
            dispatchGroup(node,[item],at)
          }}
        }
        continue
      }
      moveAway(r,s,allowed,nodes,start,shot)
      const home=chooseRegionOwner(r,s,allowed,policy,start),loan=limited?null:lease?.loan
      // An emergency handoff or a new nominal owner supersedes the loan.
      const taken=loan?.index===s.index&&loan.origin===home&&!s.handoff,node=choose(item,taken?loan.node:home)
      if(!node){lose(shot,r);break}
      if(taken){item.allowed=loan.backups;v.placement={...lease.snapshot,plan:'assist',team:lease.subset.length+1,loan:s.index}}
      give(node,item,sample)
    }
    // For share.mjs: strips whose order waits, their numbers and places (whole pixels of the picture). Complete here: the orders go out only after this loop.
    v.leftOut=[]
    v.waits=waits.map(s=>{const q=r.cuts[s.index];return {stream:regionStream(c.p.id,s.index),x0:q.x,y0:q.y,x1:q.x+q.w,y1:q.y+q.h}})
  }
  function give(node,item,sample){
    item.sample=sample;item.s.waiting++;item.s.order=item
    let group=jobs.get(node)
    if(!group)jobs.set(node,group=[])
    group.push(item)
  }
  // The machine itself while it is there, else the one with the least to do.
  function choose(item,node){
    if(node&&usable(node,nodes))return node
    let best=null
    for(const n of item.allowed)if(usable(n,nodes)&&!item.tried?.has(n)&&(!best||n.jobs.size<best.jobs.size))best=n
    return best
  }
  if(guarded)spreadCities(jobs,cfg,start)
  if(guarded&&(cfg.cityUnique===true||cfg.cityUnique==='bounded'))uniqueCities(jobs,cfg,start)
  const comparison=!guarded&&policy&&cfg.regionQueue?.probe?calibration(jobs,cfg,start):null
  if(cfg.shareRows?.poly?.part&&jobs.size<=12)rememberFields(jobs)
  const warned=new Set(),notices=new Set()
  for(const [home,all] of jobs)for(let k=0;k<all.length;){
    const x=all[k]
    let end=k+1
    // An order with several strips is drawn whole by its one machine: share.mjs shares only single ones. While the polygons share this player's picture every strip goes alone; a second one on the same machine follows behind the first (share.mjs, behind).
    const alone=q=>acceptsProof(home)||!!q.city||!!cfg.shareRows?.poly?.part&&drawsPolygons(q.c.p?.id)
    if(!alone(x))while(end<all.length&&end<k+4&&!alone(all[end]))end++
    if(x.city&&!warmed(home,x.city)&&!warned.has(x.r)){
      warned.add(x.r)
      signal(x.c,{cityOpening:{run:x.r.run,frame:x.v.frame,ms:10000}})
    }
    if(x.city&&!notices.has(x.r)&&(cfg.cityAwait===true||cfg.cityRemind===true&&warned.has(x.r))){
      const {r,c}=x,frame=x.v.frame,at=now()
      notices.add(r)
      // One still-unresolved city picture can be slower than the viewer
      // watchdog. Preserve the cold deadline across back-to-back arrivals,
      // and use a shorter allowance for an actual warm worker queue.
      setTimeout(safe('opening',()=>{
        const ms=Math.floor(at+(warned.has(r)?10000:6000)-now())
        if(ms>0&&c.tiles===r&&!c.pause&&c.frame===frame&&r.parts.some(s=>s.waiting))
          signal(c,{cityOpening:{run:r.run,frame,ms}})
      }),1250).unref?.()
    }
    dispatchGroup(home,all.slice(k,end),start)
    k=end
  }
  // Nobody waits for this strip any more.
  function gone({c,r,shot,dispatchGeneration=r.renderGeneration}){return c.tiles!==r||shot.lost||c.pause||dispatchGeneration!==r.renderGeneration}
  function dispatchGroup(home,items,launched){
    for(const item of items)item.dispatchGeneration=item.r.renderGeneration
    const retired=item=>item.dispatchGeneration!==item.r.renderGeneration
    for(const x of items){x.pictureWorld=pinWorld(home,x.v);x.s.on=home}
    // An order released by a queue callback can already be stale.
    // Split a mixed batch so a late pilot cannot cost the others a frame.
    const stale=items.some(x=>!drawsPicture(home,x.pictureWorld))
    if(stale&&items.length>1){
      for(const x of items)dispatchGroup(home,[x],launched)
      return
    }
    const views=items.map(x=>x.v)
    const parts=items.map(({cut},view)=>paddedRegion(home.id,cut,view))
    const params=items.map(({c,s,r,city,allowed})=>({
      stream:regionStream(c.p.id,s.index),threads:1,
      ...(city?{city}:null),
      ...(cityTrace(cfg)?{supply:{pool:pool.length,allowed:allowed?.length,
        active:r.demand?.active,limit:r.demand?.limit,count:r.count,index:s.index}}:null)
    }))
    if(cfg.regionQueue?.placement)estimateJobs(params,items,cfg)
    const submit=(node,backup)=>{
      const issue=issued.get(node)||0
      issued.set(node,issue+1)
      if(backup&&cfg.regionQueue?.placement)estimateJobs(params,items,cfg)
      return renderRegions(node,views,backup?parts.map(part=>({...part,worker:node.id,rescuedFrom:home.id})):parts,params,cfg)
    }
    const city=items[0].city
    const candidates=policy&&teams?pool.filter(n=>items.every(x=>x.allowed.includes(n))):limits?.wide(items,pool)??pool
    // Do not turn a single cold camera into a wave of cold backup jobs.
    // "warmed" is only this server's memory of who has drawn the city: after every start it is empty and the first picture had nobody to step in (24 Dec 2026, gorge: one strip 4 s late, ten of twelve there after .45 s).
    // The machines load all their places before they get orders, so when no other machine is known to be warm, any may step in; the usual limits (one rescue a picture, one more each `third` ms) keep it from becoming a wave.
    const warm=list=>{if(!city)return list;const w=list.filter(n=>warmed(n,city));return w.some(n=>n!==home)?w:list}
    const backups=warm(candidates)
    const far=policy?.again?warm(pool):null,wide=limits&&far?limits.wide(items,far):far      // regionRescue.again: late strips may leave the team
    const probe=comparison?.item===items[0]&&items.length===1?comparison:null
    const tail=policy&&cfg.regionQueue?.tail&&!probe?tailPlan(home,items,cfg,launched):null
    const retry=policy&&(!city||(wide??backups).some(n=>n!==home))
    let reported=false
    const matches=n=>{
      if(items.every((x,i)=>drawsPicture(n,x.pictureWorld)&&canRepeat(n,views[i])))return true
      if(!reported){reported=true;pictures.prevented++}
      return false
    }
    const work=stale?Promise.reject(stalePicture):retry?raceRegionJob({cfg,home,items,matches,pool:backups,wide,policy,
      start:launched,submit,budget,probe,tail,
      singleStream:pilots.length===1&&items.length===1&&!probe?params[0].stream:null}):submit(home,false)
    work.then(({stat,tiles,rescueStart,contested})=>{
      for(const x of items)if(retired(x)||gone(x))x.shot.drop()
      if(items.every(retired))return
      const at=now(),ms=Math.round((at-start)*100)/100
      const shapes=tiles.map((tile,i)=>crop(tile,items[i].cut))
      capture(views,shapes.map(s=>[s]),[stat],ms,items.map(x=>x.r.count))
      for(const [i,tile] of tiles.entries()){
        const x=items[i],{c,s,r,v,cut,shot,sample}=x
        if(retired(x))continue
        completeBand(sample,c,cfg,s.index,tile,stat,1,ms,at)
        if(gone(x))continue
        const {data,view,...strip}=shapes[i]
        arrived(x,data,{stat,strip,ms,by:tile.makers?[...tile.makers]:null})
        sent62(x,stat,tile,{contested,rescueStart},at)
      }
    }).catch(err=>{
      const moved=err===stalePicture||err?.pictureState
      if(err?.pictureState)++frameStats.restarted
      if(!moved)onError(err)
      for(const x of items){
        if(retired(x)||gone(x)){x.shot.drop();continue}
        x.s.handoff=null
        if(moved){lose(x.shot,x.r);continue}
        // One strip that failed does not stop the picture: two more machines may try, each strip alone.
        ;(x.tried??=new Set()).add(home)
        const next=x.tries++<2?choose(x,null):null
        if(next){pictures.again++;x.again=next}
        else if(err?.message==='Spot held back'){pictures.kept++;arrived(x,null,null)}      // guard.mjs: this spot is not drawn for now
        else lose(x.shot,x.r)
      }
    }).finally(()=>{
      for(const x of items){
        if(retired(x))continue
        const {s,shot,again}=x
        if(again){x.again=null;dispatchGroup(again,[x],now());continue}
        s.waiting--
        s.returnedAt=now()
        if(shot.released&&now()-shot.at>TOO_LATE){s.tooLate=true;if(s.on)s.on.lateAt=now()}
        stripBack(shot)
        if(!s.waiting&&s.queued)setImmediate(safe('queue of one',()=>{if(!s.waiting)s.queued?.go()}))
      }
    }).catch(onError)
  }
  function arrived({c,s,r,v,cut,shot},data,from){
    const {x,y,w,h,left,top}=cut
    strip(c,v,{x,y,w,h,left,top},data)
    if(from)shot.made.push(from)
    shown(v.me,r.run,v.frame,s.index,r.count,from?.by)
    sentStrip(v,s.index)
    if(++shot.here<r.count)return
    pictures.made++
    done(c,v,shot.made)
  }
}
