/**
 * Optional cross-camera placement for the independent H.264 band scheduler.
 * A command can batch several pilots. Its reply is a barrier: a small view
 * still waits for the most expensive tile from another pilot on that VM.
 * Keep batching inexpensive views, and lease teams when the costs diverge.
 * Decisions use only measured per-strip thread time, excluding link delays.
 */
import {pairCuts} from './pairing.mjs'
import {reserveTeams} from './fresh.mjs'
const books=new WeakMap()
const count=xs=>new Set(xs).size
const sum=xs=>xs.reduce((a,b)=>a+b,0)
const clip=(x,l,h)=>Math.max(l,Math.min(x,h))
const round=x=>Math.round(x*100)/100
const armed=(c,cfg)=>cfg.elastic&&c.elastic&&c.tiles?.live&&!c.pause&&!c.side&&!c.owner
const weight=node=>node.cores**.92
const cost=(entry,pool)=>sum(entry.work)/sum(pool.map(weight))
function work(r){
  return r.parts.map((_,i)=>r.demand?.work[i]??.11*(r.cuts?.[i]?.h??1080/r.count)*(r.cuts?.[i]?.w??1920)/1920)
}
function quotas(entries,n,exponent,solo){
  // Four immutable bands can fit in one worker command. Avoid an
  // accidental second command for the same view whenever capacity permits.
  const floor=entries.map(e=>solo?1:Math.ceil(e.r.count/4))
  const q=sum(floor)<=n?floor:entries.map(()=>1)
  const demand=entries.map(e=>Math.max(1,sum(e.work))**exponent)
  for(let spare=n-sum(q);spare>0;spare--){
    let best=-1,value=-1
    for(let i=0;i<entries.length;i++){
      if(q[i]>=entries[i].r.count)continue
      const priority=demand[i]/(q[i]+.5)
      if(priority>value){best=i;value=priority}
    }
    if(best<0)break
    q[best]++
  }
  return q
}
function idleSplit(entries,pool,q,opening=false,stay=false){
  // Keep the most valuable old owners first. Slots consumed by an
  // existing assignment avoid both IDR traffic and cache eviction.
  const open=new Set(pool),teams=entries.map(()=>[])
  const offers=[]
  for(const [i,e] of entries.entries())for(const n of pool){
    const assigned=sum(e.r.parts.map((p,j)=>p.node===n?e.work[j]:0))
    // At a staggered start, protect existing owners even if a cold
    // pilot's nominal job estimates are larger than the last camera.
    const prior=stay?(e.team?.includes(n)?10:0)+(assigned>0?5:0):opening&&e.r.demand&&assigned>0?10:e.team?.includes(n)?1:0
    offers.push({node:n,i,score:prior*10000+assigned+weight(n)*.1})
  }
  offers.sort((a,b)=>b.score-a.score||a.node.id-b.node.id||a.i-b.i)
  for(const {node,i} of offers)if(open.has(node)&&teams[i].length<q[i]){
    teams[i].push(node);open.delete(node)
  }
  return teams
}
function expectedService(e,nodes){
  const load=nodes.map(()=>0)
  for(const w of [...e.work].sort((a,b)=>b-a)){
    let best=0
    for(let i=1;i<load.length;i++)if((load[i]+w)/weight(nodes[i])<(load[best]+w)/weight(nodes[best]))best=i
    load[best]+=w
  }
  return Math.max(...load.map((v,i)=>v/weight(nodes[i])))
}
// All disjoint plans fit in 254 masks for the supported eight-band pools.
// Prefer high throughput for both pilots and limit reference-chain churn.
function balanced(entries,pool,budget,opt){
  const floors=entries.map(e=>Math.ceil(e.r.count/4))
  if(sum(floors)>pool.length)floors.fill(1)
  let best=null,score=Infinity
  for(let mask=1;mask<(1<<pool.length)-1;mask++){
    const pair=[[],[]]
    for(const [i,n] of pool.entries())pair[(mask>>i)&1].push(n)
    if(pair.some((v,i)=>v.length<floors[i]||v.length>entries[i].r.count))continue
    let loss=0
    for(const [i,team] of pair.entries()){
      const e=entries[i],ms=expectedService(e,team)
      const churn=e.team?team.filter(n=>!e.team.includes(n)).length:0
      loss+=Math.log(Math.max(budget,ms))+(opt.turnover??.055)*churn
    }
    if(loss<score){score=loss;best=pair}
  }
  return best
}
// Restrict the search to the weighted quota, preserving the heavier view's
// entitlement. A high-latency worker belongs on a view able to hide its
// round trip behind another cut. A short job on that same VM can dominate
// an otherwise cheap 60 Hz camera. Sort its costs before assigning strips
// so the estimates include queue and propagation in the predicted barrier.
function affinity(entries,pool,slots,budget,opt){
  if(sum(slots)!==pool.length)return null
  const cost=(e,team)=>{
    const delay=team.map(n=>clip(n.delay||0,0,45))
    const capacity=team.map(weight)
    const assigned=team.map(()=>0)
    let ms=0
    for(const w of [...e.work].sort((a,b)=>b-a)){
      let best=-1,fast=Infinity
      const empty=assigned.includes(0)
      for(let j=0;j<team.length;j++){
        if(empty&&assigned[j])continue
        const time=delay[j]+(assigned[j]+w)/capacity[j]
        if(time<fast){fast=time;best=j}
      }
      assigned[best]+=w
      ms=Math.max(ms,fast)
    }
    const moves=e.team?team.filter(n=>!e.team.includes(n)).length:0
    return Math.log(Math.max(.9*budget,ms))+(opt.turnover??.075)*moves
  }
  let best=null,loss=Infinity
  for(let mask=1;mask<(1<<pool.length)-1;mask++){
    const pair=[[],[]]
    for(const [i,n] of pool.entries())pair[(mask>>i)&1].push(n)
    if(pair[0].length!==slots[0])continue
    const value=cost(entries[0],pair[0])+cost(entries[1],pair[1])
    if(value<loss){loss=value;best=pair}
  }
  return best
}
// Keep disjoint default teams. Let the busier camera put one of its cuts
// in an otherwise short command on the other team only when predicted to
// fit below both the target period and the other view's existing barrier.
// The estimate assumes simultaneous execution even if one pilot is idle.
export function assist(entries,budget,opt={}){
  if(entries.length!==2)return
  const views=entries.map(e=>{
    const jobs=new Map()
    for(const [i,s] of e.r.parts.entries()){
      if(!e.subset.includes(s.node)||s.handoff)return null
      const task=jobs.get(s.node)||{work:0,bands:0,node:s.node}
      task.work+=e.work[i]
      task.bands++
      jobs.set(s.node,task)
    }
    const list=[...jobs.values()]
    for(const j of list)j.cost=clip(j.node.delay||0,0,50)+j.work/weight(j.node)
    return {jobs,list,peak:Math.max(...list.map(j=>j.cost))}
  })
  if(views.some(x=>!x))return
  let best=null,credit=0
  for(let i=0;i<2;i++){
    const own=views[i],peer=views[i^1]
    const entry=entries[i],donor=entries[i^1]
    const target=Math.min(budget*(opt.window??1.12),peer.peak-.3)
    for(const [index,s] of entry.r.parts.entries()){
      const origin=own.jobs.get(s.node)
      if(origin.bands<2||origin.cost<own.peak)continue
      const effort=entry.work[index]
      const local=Math.max(...own.list.map(j=>j===origin?j.cost-effort/weight(j.node):j.cost))
      for(const spare of peer.list){
        if(spare.bands>=4)continue
        const joined=spare.cost+effort/weight(spare.node)
        if(joined>target)continue
        const same=entry.loan?.index===index&&entry.loan?.node===spare.node
        const gain=own.peak-Math.max(local,joined)-(same?0:opt.switchCost??2.4)
        if(gain>credit){
          credit=gain
          best={entry,index,node:spare.node,origin:s.node,backups:donor.subset,joined}
        }
      }
    }
  }
  return best
}
// With no encoded references or work in flight, align provisional
// nominees with the actual team before sizing the opening picture.
// Extra backup hosts follow the primary owners.
function nominate(r,team){
  if(r.demand||r.prediction||r.parts.some(p=>!p.reset||p.waiting||p.handoff||p.encoderNode))return
  const free=new Set(team.slice(0,r.count)),missing=[]
  for(const p of r.parts)if(!free.delete(p.node))missing.push(p)
  let i=0
  for(const n of free)missing[i++].node=n
}
function plan(table,entries,pool,cfg,now){
  const opt=cfg.pilotSchedule,mode=opt.mode
  const joint=sum(entries.map(e=>cost(e,pool))),budget=1000/cfg.fps
  const load=entries.map(e=>sum(e.work))
  const ratio=Math.max(...load)/Math.max(1,Math.min(...load))
  const warm=entries.every(e=>e.r.demand?.frames>=4)
  const threshold=table.separate ? .78 : 1
  const skew=ratio>(opt.skew??1.7)*threshold
  const hot=joint>(opt.pressure??1.18)*threshold*budget
  const bands=entries[0].r.count
  const wide=opt.openingWide===true&&(bands===16||bands===18)
  const opening=(wide||bands===12&&opt.opening===true)&&mode==='hybrid'&&!warm&&!opt.overlap&&entries.length>=2&&
    cfg.elasticStart>=bands&&pool.length>=entries.length*12&&pool.every(n=>n.windows)&&
    !cfg.regionLead&&!cfg.regionFlow&&!cfg.regionMosaic&&entries.every(({r})=>r.count===bands&&
      r.parts.length===bands&&!r.guard&&!r.crop&&!r.ports&&!r.banks&&!r.shelter&&!r.flex&&
      (!wide||r.cuts?.length===bands&&r.cuts.every(c=>c.w&&!c.atlas)))
  const split=entries.length>=2&&pool.length>=entries.length&&(opening||warm&&
    (mode==='fixed'||mode==='quota'||mode==='spill'||mode==='balanced'||mode==='affinity'||mode==='assist'||mode==='hybrid'&&(skew||hot)))
  if(!opening)table.separate=split
  table.revision++
  table.next=now+clip(warm?opt.period??560:110,50,4000)
  let shared=null,teams,slots
  if(split){
    let candidates=pool
    if((mode==='spill'||mode==='hybrid'&&opt.overlap)&&pool.length>=2*entries.length+1){
      // Share at most one VM and only the cheapest immutable cut per
      // camera. Disable this lane when the shared work exceeds one slot.
      const smallest=sum(entries.map(e=>Math.min(...e.work)))
      const lane=pool.find(n=>n===table.shared)||
        pool.slice().sort((a,b)=>weight(b)-weight(a)||a.id-b.id)[0]
      if(smallest/weight(lane)<budget*(opt.share??.83)){
        shared=lane
        candidates=pool.filter(n=>n!==lane)
      }
    }
    // The asymmetric trial may pay for two serial commands on one VM
    // when the second camera's measured demand is several times higher.
    const solo=opt.solo===true&&ratio>=4&&entries.length===2&&pool.length>=5
    // Keep shares even until all cameras have comparable measurements.
    // A wide grid can still have more cuts than its team has workers.
    slots=quotas(entries,candidates.length,mode==='fixed'||opening?0:clip(opt.power??.48,0,1.5),solo)
    if(cfg.cityStay===true){
      // The same players on as many machines: their shares stay until one is wrong by more than two machines. Another share is
      // another team, and every piece that has to leave its machine is a key picture and is drawn from nothing.
      const who=entries.map(e=>e.r.run).join(',')+'|'+entries.map(e=>e.r.count).join(',')+'|'+candidates.length,old=table.shares
      if(old?.who===who&&old.slots.every((n,i)=>Math.abs(n-slots[i])<=2))slots=old.slots
      table.shares={who,slots}
    }
    if(mode==='balanced'&&entries.length===2&&pool.length<=8)
      teams=balanced(entries,candidates,budget,opt)
    if((mode==='affinity'||mode==='assist'||mode==='hybrid'&&opt.placement==='affinity')&&entries.length===2&&pool.length<=8)
      teams=affinity(entries,candidates,slots,budget,opt)
    teams??=idleSplit(entries,candidates,slots,opening,cfg.cityStay===true)
    if(mode==='hybrid'&&!shared&&cfg.regionQueue?.reserve)
      reserveTeams(entries,candidates,teams,cfg,now)
  }
  const pair=mode==='paired'&&warm?pairCuts(entries,pool,opt,budget,cfg):null
  table.shared=shared
  for(const [i,e] of entries.entries()){
    e.team=split?teams[i]:null
    if(opening&&e.team.length>=bands)nominate(e.r,e.team)
    e.shared=shared
    e.subset=split?shared?[...e.team,shared]:e.team:pool
    e.snapshot={policy:mode,plan:split?shared?'spill':'exclusive':'batch',
      team:e.subset.length,peers:entries.length-1,revision:table.revision,
      pressure:round(joint/budget),ratio:round(ratio),service:round(cost(e,pool))}
    e.spillIndex=shared?e.work.indexOf(Math.min(...e.work)):-1
    e.owners=null
    e.pair=pair?.[i]
    if(e.pair){
      e.snapshot.plan='paired'
      e.snapshot.overlap=e.pair.overlap
      e.snapshot.team=count(e.pair.owners)
    }
  }
  const loan=split&&mode==='assist'?assist(entries,budget,opt):null
  for(const entry of entries)entry.loan=loan?.entry===entry?loan:null
}
export function planTeams(pilots,pool,cfg,now){
  if(!cfg.pilotSchedule||!cfg.elastic||cfg.regionDepth!==1||!pool.length)return null
  let table=books.get(cfg)
  if(!table){
    table={entries:new Map(),next:0,revision:0,signature:'',separate:false}
    books.set(cfg,table)
  }
  for(const c of pilots)if(armed(c,cfg)){
    const r=c.tiles
    let e=table.entries.get(r)
    if(!e){e={r,c};table.entries.set(r,e)}
    e.seen=now
  }
  for(const [r,e] of table.entries){
    if(e.c.tiles!==r||!armed(e.c,cfg)||now-e.seen>(cfg.cityStay===true?6000:1500))      // pictures of 2 s and more: a player between two of them is still here
      table.entries.delete(r)
  }
  const entries=[...table.entries.values()].sort((a,b)=>a.c.p.id-b.c.p.id)
  if(!entries.length)return null
  // Refresh immediately when a VM reconnects, even if its ordinal is
  // unchanged. No cached lease may revive a detached worker connection.
  const key=entries.map(e=>e.r.run).join(',')+'|'+pool.map(n=>n.id).join(',')
  if(key!==table.signature||now>=table.next||entries.some(e=>!e.subset||e.subset.some(n=>!pool.includes(n)))){
    table.signature=key
    for(const entry of entries)entry.work=work(entry.r)
    plan(table,entries,pool,cfg,now)
  }
  return table.entries
}
function spillOwners(e){
  const out=[],load=e.team.map(()=>0)
  out[e.spillIndex]=e.shared
  const order=e.work.map((w,i)=>({w,i})).filter(x=>x.i!==e.spillIndex).sort((a,b)=>b.w-a.w)
  for(const [j,{i,w}] of order.entries()){
    let best=-1,time=Infinity
    for(const [k,n] of e.team.entries()){
      if(j<e.team.length&&load[k])continue
      const estimate=(load[k]+w)/weight(n)+(e.r.parts[i].node===n?0:.45)
      if(estimate<time){best=k;time=estimate}
    }
    out[i]=e.team[best]
    load[best]+=w
  }
  return out
}
export function applyTeam(e,sample,pool){
  if(!e||!sample)return
  if(e.pair) e.snapshot.team=sample.info.active
  if(e.shared&&sample.state.limit>=e.subset.length&&e.r.parts.every(p=>!p.waiting)){
    e.owners??=spillOwners(e)
    const s=sample.state
    for(const [i,p] of e.r.parts.entries()){
      if(p.node===e.owners[i])continue
      p.node=e.owners[i];p.reset=true;s.moves++
    }
    sample.info.active=s.active=count(e.owners)
    sample.info.moves=s.moves
  }
  sample.info.pool=pool.length
  sample.info.team=e.snapshot.team
}
