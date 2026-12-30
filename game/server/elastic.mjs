import {observeHeat} from './heatmap.mjs'
import {currentRate,observeRelativeFrame,relativeWork} from './relative-rate.mjs'
/**
 * Per-camera admission and placement. Decisions consume *finished* frames only.
 * All time quantities are ms. Renderers report thread-time for each strip and
 * the wall time of their batch. Never misread work for another pilot as ours.
 */
import {regionLimit} from './windows.mjs'
import {supplyRatio} from './supply.mjs'
import {staticRate} from './worker-rate.mjs'
import {trackQueue,observeFrame,refine,progress,retainOwners,criticalCost} from './fresh.mjs'
const clip=(x,l,h)=>Math.max(l,Math.min(h,x))
const mix=(s,x,a)=>s==null?x:s+(x-s)*a
const round=x=>Math.round(x*100)/100
const count=arr=>new Set(arr).size
const enabled=(c,cfg)=>cfg.elastic&&c.elastic&&!c.side&&!c.owner
export function regionsFor(c,n,cfg,pool){
  if(n!==0||!enabled(c,cfg)||!cfg.regions||!c.h264||c.codec==='jpeg'||c.wantPair)return n
  const usable=pool.filter(x=>x.regions&&(!cfg.regionMask?.length||cfg.regionMask.includes(x.id)))
  // The number of streams is a codec layout, independent of how many
  // VMs can host them at any instant. Preserve it through network dips.
  const cap=cfg.fleetPaths&&usable.length>=2?usable.length*3:usable.length
  const size=Math.min(cfg.autoBands??4,cap,regionLimit(cfg,c))
  return size>=2?size:0
}

export function controller(initial,at=0){
  return {frames:0,limit:initial,pressure:1,reason:'sampling',active:initial,
    last:at,changed:at,planned:at,checks:0,times:[],high:0,low:0,work:[],
    moves:0,rev:0,changes:0,lock:0}
}

// Separate the rotating propagation floor from time spent in the decoder,
// the render pipeline, and queue inflation at the viewer. Age includes the
// input path. A long but consistent round trip alone isn't congestion.
export function sample(s,c,cfg,time,{elapsed,service,effort,frame,rev}){
  if(rev!==s.rev||frame<=s.frame||!Number.isFinite(elapsed)||elapsed<0)return false
  const dt=clip(time-s.last,3,200),budget=1000/cfg.fps
  const weight=s.frames<3?.50:1-Math.exp(-dt/(cfg.elasticTau??235))
  const smooth=x=>clip(x,0,500)
  s.last=time
  s.frame=frame
  s.took=elapsed
  s.frames++
  s.elapsed=mix(s.elapsed,smooth(elapsed),weight)
  s.cpu=mix(s.cpu,smooth(service),weight)
  s.queue=mix(s.queue,smooth(elapsed-service),weight)
  for(let i=0;i<effort.length;i++){
    s.work[i]=mix(s.work[i],clip(effort[i],.001,6000),Math.max(.09,weight))
  }
  const client=time-c.statsAt<3200?c.client:null
  const base=c.minAck??client?.ping??0
  const ack=c.ackDelay??base
  const age=Math.max(0,(client?.age95??0)-base)
  const gap=client?.gap95||0
  const fps=client?.fps??c.fps
  const lag=Math.max(0,ack-base)
  const demand=fps>0?clip(cfg.fps/fps-1,0,1.8):0
  // Only add cores for a problem that shorter render jobs could plausibly fix.
  const bound=s.elapsed<budget*.90 &&
    (lag>1.75*budget || ((client?.codec95??client?.decode95??0)>1.2*budget && demand>.1) ||
      (demand>.40 && gap>2.2*budget && age>s.elapsed+2*budget))
  const queued=s.elapsed>budget*1.12&&s.queue>Math.max(7,s.cpu*.70)
  const deficit=bound?0:Math.min(.25,demand*.16+clip((age-s.elapsed-15)/320,0,.1)+clip((gap-s.elapsed-budget)/250,0,.1))
  const goal=budget*(cfg.elasticBudget??.87)*(bound?1.12:1)
  s.pressure=(s.cpu+Math.min(s.queue,queued?goal:goal*.35))/goal*(1+deficit)
  s.reason=bound?'link':queued?'queue':s.pressure>1?'compute':s.pressure<.74?'headroom':'steady'
  s.high=s.pressure>1||queued?s.high+dt:0
  s.low=s.pressure<.74&&!queued?s.low+dt:0
  s.goal=goal
  return true
}

function chooseLimit(s,cap,time,cfg){
  let k=Math.min(s.limit,cap)
  if(s.frames>=3&&time>=s.lock){
    if(k<cap&&s.high>=(s.pressure>1.6?38:cfg.elasticRise??110)){
      k=Math.min(cap,Math.max(k+1,Math.ceil(k*Math.min(3,s.pressure)*.88)))
    }else if(k>1&&s.low>=(cfg.elasticFall??950)&&
      s.pressure*(k/(k-1))<(cfg.elasticSpare??.91))k--
  }
  return Math.max(1,Math.min(cap,s.floor??cfg.elasticFloor??1),k)
}
function change(s,limit,time,cfg){
  s.limit=limit
  s.rev++
  s.changes++
  s.changed=time
  s.high=s.low=0
  s.lock=time+(cfg.elasticLock??270)
}
function status(s,pool){
  return {active:s.active,pool,limit:s.limit,reason:s.reason,pressure:round(s.pressure),
    ms:round(s.cpu||0),queue:round(s.queue||0),switches:s.changes,moves:s.moves}
}

export function jpegTeam(c,pool,cfg,now){
  if(!enabled(c,cfg))return pool
  const s=c.elasticJPEG??=controller(Math.min(2,pool.length),now)
  if(cfg.vmChoice===true||s.floor)s.floor=cfg.vmChoice===true?c.vmFloor:undefined
  const limit=chooseLimit(s,pool.length,now,cfg)
  if(limit!==s.limit)change(s,limit,now,cfg)
  // Prefer existing peers within 10% of the estimated marginal price.
  const score=n=>n.cores**.87/(1+.08*Math.min(12,n.delay||0)+.20*n.jobs.size+
       (n.skipUntil>now?4:0))*(s.ids?.includes(n.id)?1.10:1)
  const team=pool.slice().sort((a,b)=>score(b)-score(a)||a.id-b.id).slice(0,limit)
  team.sort((a,b)=>a.id-b.id)
  s.ids=team.map(n=>n.id)
  s.active=team.length
  c.allocation=status(s,pool.length)
  return team
}
export function jpegComplete(c,view,cfg,ms,tiles,stats,rev,now){
  const s=c.elasticJPEG
  if(!enabled(c,cfg)||!s||rev!==s.rev)return
  const work=tiles.reduce((v,t)=>v+t.ms+t.encode,0)
  const service=Math.max(0,...stats.filter(n=>n.players.some(p=>p.id===view.me)).map(n=>n.ms))
  if(sample(s,c,cfg,now,{frame:view.frame,elapsed:ms,effort:[work],service,rev})){
    s.active=count(tiles.map(t=>t.worker))
    view.elastic=status(s,c.allocation.pool)
    c.allocation=view.elastic
  }
}
// Costs in one-core milliseconds. A slightly sublinear speed curve leaves
// room for the serial portion of conversion and compression. The reservation
// is work another admitted camera is about to submit in the same scheduler tick.
function speeds(pool,cfg,now,reservations){
  return pool.map(node=>{
    const delay=Math.min(25,node.delay||0)
    const speed=(cfg.relativeRate===true?currentRate(node,cfg,now):staticRate(node,cfg)??1)*node.cores**(cfg.elasticPower??.92)*supplyRatio(node,cfg,now)
    const queue=Math.min(4,node.jobs.size)*3+(reservations.get(node)||0)/speed
    const base=delay+queue+(node.skipUntil>now?120:0)+criticalCost(node,cfg,now)
    return {node,speed,base}
  })
}
function estimate(owners,list,work){
  const effort=new Map()
  for(let i=0;i<work.length;i++)effort.set(owners[i],(effort.get(owners[i])||0)+work[i])
  return Math.max(...list.map(({node,speed,base})=>effort.has(node)?base+effort.get(node)/speed:0))
}

// Allocate immutable codec regions rather than changing the image dimensions.
// Greedy longest-processing-time first, then local exchanges. Require every
// chosen VM to carry work, even when the last band is much smaller than the rest.
export function place(pool,prior,work,limit,cfg,now,reservations=new Map()){
  const all=speeds(pool,cfg,now,reservations)
  const total=work.reduce((a,b)=>a+b,0)
  const value=x=>x.base+total/(x.speed*limit)+(prior.includes(x.node)?0:1.75)
  const hosts=all.sort((a,b)=>value(a)-value(b)||a.node.id-b.node.id).slice(0,limit)
  const costs=hosts.map(x=>x.base)
  const grouped=cfg.regionQueue?.admission||cfg.regionQueue?.batchFloor===true
  const occupied=grouped&&limit*4>=work.length?new Uint8Array(limit):null
  const next=Array(work.length)
  const order=work.map((cost,i)=>({cost,i})).sort((a,b)=>b.cost-a.cost)
  for(const [j,{cost,i}] of order.entries()){
    const finish=h=>costs[h]+cost/hosts[h].speed+(hosts[h].node===prior[i]?0:.48)
    let best
    for(let h=0;h<hosts.length;h++){
      if(occupied&&occupied[h]>=4)continue
      if(j<limit&&costs[h]!==hosts[h].base)continue
      if(best===undefined||finish(h)<finish(best))best=h
    }
    next[i]=hosts[best].node
    if(occupied)occupied[best]++
    costs[best]+=cost/hosts[best].speed
  }
  const predict=plan=>estimate(plan,all,work)
  const score=plan=>predict(plan)+.44*plan.filter((n,i)=>n!==prior[i]).length
  let best=score(next)
  for(let i=0;i<work.length;i++)for(let j=i+1;j<work.length;j++){
    if(next[i]===next[j])continue
    ;[next[i],next[j]]=[next[j],next[i]]
    const x=score(next)
    if(x+.05<best)best=x
    else [next[i],next[j]]=[next[j],next[i]]
  }
  const previous=prior.every(n=>pool.includes(n))?predict(prior):Infinity
  return {next,predicted:predict(next),previous}
}
// cfg.cityStay: true. When a machine is missing or carries two pieces of one picture while others of the team carry none, only those pieces move;
// place() deals out all of them anew, and every piece on another machine is a key picture and is drawn from nothing. null = more machines than wanted.
export function repairOwners(pool,prior,work,limit,cfg,now,reservations=new Map()){
  const all=new Map(speeds(pool,cfg,now,reservations).map(x=>[x.node,x])),at=new Map(),loose=[],next=prior.slice()
  for(const [i,n] of prior.entries())if(all.has(n)){if(!at.has(n))at.set(n,[]);at.get(n).push(i)}else loose.push(i)
  if(at.size>limit)return null
  const most=Math.ceil(work.length/limit)
  for(const list of at.values()){list.sort((a,b)=>work[b]-work[a]);while(list.length>most)loose.push(list.pop())}
  while(at.size+loose.length<limit){
    const list=[...at.values()].sort((a,b)=>b.length-a.length)[0]
    if(!(list?.length>1))return null
    loose.push(list.pop())
  }
  const ends=(x,i)=>x.base+((at.get(x.node)??[]).reduce((v,j)=>v+work[j],0)+work[i])/x.speed
  for(const i of loose.sort((a,b)=>work[b]-work[a])){
    let best
    for(const x of all.values()){
      if(at.size<limit?at.has(x.node):!at.has(x.node)||at.get(x.node).length>=most)continue
      if(!best||ends(x,i)<ends(best,i))best=x
    }
    if(!best)return null
    if(!at.has(best.node))at.set(best.node,[])
    at.get(best.node).push(i);next[i]=best.node
  }
  return next
}
export function admit(c,pool,cfg,now,reservations,pair,r=c.tiles){
  if(!enabled(c,cfg)||!pool?.length)return
  const prior=r.parts.map(p=>p.node)
  const s=r.demand??=controller(Math.min(count(prior),cfg.elasticStart||8),now)
  if(cfg.vmChoice===true||s.floor)s.floor=cfg.vmChoice===true?c.vmFloor:undefined      // team-limits.mjs: the player's own minimum
  const cap=Math.min(r.count,pool.length)
  const missing=prior.some(n=>!pool.includes(n))
  const queue=trackQueue(r,cfg)
  // One worker command carries four spatial cuts. While an assigned team
  // has spare members, avoid serializing a quiet view onto fewer hosts
  // than its commands need. Smaller quotas still render every region.
  const target=chooseLimit(s,cap,now,cfg)
  const limit=queue&&cfg.regionQueue.batchFloor===true
    ?Math.min(cap,Math.max(target,Math.ceil(r.count/4))):target
  if(queue&&!pair&&!missing&&limit===s.limit&&count(prior)===limit&&(limit===cap||s.pressure<1)){
    const owners=refine(r,pool,cfg,now,reservations)
    if(owners)pair={owners,refined:true}
  }
  const inspect=limit!==s.active||missing||count(prior)!==limit||
      (!queue&&s.frames>=5&&now>=s.lock&&now-s.planned>=(cfg.elasticPeriod??460))
  if(pair&&limit===s.limit&&count(pair.owners)<=limit&&pair.owners.every(node=>pool.includes(node))&&r.parts.every(p=>!p.waiting)){
    let moves=0
    for(const [i,p] of r.parts.entries()){
      if(p.node===pair.owners[i])continue
      p.reset=true;p.node=pair.owners[i];moves++
    }
    if(moves){
      s.moves+=moves
      s.planned=now
      if(pair.refined)s.rev++
      else change(s,limit,now,cfg)
    }
    s.drain=false
  }else if(inspect){
    const ready=r.parts.every(p=>!p.waiting)
    if(!ready){s.drain=true}
    else{
      s.planned=now
      s.drain=false
      const work=r.cuts.map((cut,i)=>relativeWork(r,i,s.work[i],cfg,now)??.11*(cut.h+cut.top+cut.bottom)*(cut.w?(cut.w+cut.left+cut.right)/1920:1))
      const plan=place(pool,prior,work,limit,cfg,now,reservations)
      const {previous,predicted}=plan
      const reassign=missing||limit!==count(prior)||predicted+2<previous*(cfg.elasticGain??.79)
      if(reassign){
        const fixed=cfg.cityStay===true&&(missing||count(prior)<limit)?repairOwners(pool,prior,work,limit,cfg,now,reservations):null
        const kept=!fixed&&queue&&cfg.regionQueue?.retain?retainOwners(r,plan.next,cfg,now,reservations):null
        const next=fixed??kept??plan.next
        for(const [i,p] of r.parts.entries()){
          if(p.node===next[i])continue
          p.reset=true
          p.node=next[i]
          s.moves++
        }
        if(fixed&&limit===s.limit)s.rev++          // the same team: measuring goes on
        else change(s,limit,now,cfg)
      }
    }
  }
  s.active=count(r.parts.map(p=>p.node))
  for(const p of r.parts){
    reservations.set(p.node,(reservations.get(p.node)||0)+(relativeWork(r,p.index,s.work[p.index],cfg,now)??r.cuts[p.index].h*.11*((r.cuts[p.index].w||1920)/1920)))
  }
  c.allocation=status(s,pool.length)
  // Shared by callbacks only, with no delay to forwarding the first region.
  return {state:s,track:r,frame:c.frame,rev:s.rev,left:r.count,service:0,effort:[],info:c.allocation,
    queue:queue?{nodes:pool,owner:[]}:null}
}

export function completeBand(packet,c,cfg,slot,tile,stat,threads,elapsed,now){
  if(!packet)return
  const s=packet.state
  if(packet.relative){
    packet.relative.nodes[slot]=packet.relative.pool.find(n=>n.id===tile.worker)
    packet.relative.effort[slot]=tile.ms
  }
  if(packet.heat){
    const h=packet.heat
    h.nodes[slot]=packet.relative?.nodes[slot]??h.pool.find(n=>n.id===tile.worker)
    h.effort[slot]=tile.ms
    h.payload[slot]=tile.data?.length
    h.profiles[slot]=tile.costBands
    h.service[slot]=stat.ms
  }
  if(packet.queue)packet.queue.owner[slot]=tile.worker
  if(packet.queue&&cfg.regionQueue?.critical){
    const q=packet.queue
    q.origins??=[]
    q.ends??=[]
    q.origins[slot]=tile.rescuedFrom??tile.worker
    q.ends[slot]=elapsed
  }
  packet.effort[slot]=tile.ms+tile.encode*threads
  if(cfg.regionQueue?.tail&&packet.queue)progress(packet,slot,elapsed,cfg,now)
  packet.service=Math.max(packet.service,stat.ms)
  if(--packet.left||!enabled(c,cfg))return
  if(s!==c.tiles?.demand&&!c.tiles?.banks?.pipelines.some(t=>t===packet.track&&t.demand===s))return
  if(sample(s,c,cfg,now,{...packet,elapsed})){
    if(packet.relative)observeRelativeFrame(packet.track,cfg,now,packet.relative)
    if(packet.heat)observeHeat(packet.track,cfg,now,packet.heat)
    if(packet.queue)observeFrame(packet,cfg,now)
    if(cfg.regionRescue?.packLease)c.tiles.previousLease={effort:packet.effort,frame:packet.frame}
  }
}

// Lease-local packing of six immutable regions. All outputs are nominal
// owners only, so the existing admission and rescue rules stay authoritative.
export function repackLease(lease,pool,now,cfg){
  const opt=cfg.regionRescue?.packLease
  if(!opt||!lease||lease.snapshot?.plan!=='exclusive'||lease.loan||lease.shared||lease.pair)return
  const r=lease.r,st=r.demand,n=pool.length
  if(r.flex||r.guard||r.ports||n<2||n>4||!st||r.parts.length!==6||st.limit!==n||st.frames<2||
    st.work.length!==6||st.work.some(x=>!Number.isFinite(x)||x<=0)||
    r.parts.some(s=>s.waiting||s.handoff)||
    pool.some(w=>w.syncing||w.sock.destroyed||w.skipUntil>now))return
  const unit=pool.map(w=>1/((staticRate(w,cfg)??1)*w.cores**(cfg.elasticPower??.92)))
  const delay=pool.map(w=>Math.max(0,Math.min(w.delay||0,15)))
  const prior=r.parts.map(s=>pool.indexOf(s.node))
  const fresh=new Set(prior).size!==n||prior.includes(-1)
  if(fresh)return
  // Only fully completed preceding images may influence this decision.
  const snapshot=r.previousLease
  const a=opt.recent??.80
  const work=st.work.map((v,i)=>{
    const update=snapshot?.frame===st.frame?snapshot.effort[i]:v
    const latest=Math.min(v*2.7,Math.max(v*.25,update))
    return v+a*(latest-v)
  })
  const parts=pool.map(()=>0)
  const load=new Float64Array(4)
  const base=work.reduce((a,b)=>a+b)/pool.reduce((a,b,i)=>a+1/unit[i],0)
  const price=(opt.price??.015)*base+(opt.floor??1)
  const penalty=opt.penalty??.8
  const size=pool.length
  function score(pick){
    load.fill(0);parts.fill(0)
    let diff=0
    for(let i=0;i<6;i++){
      const target=pick[i]
      if(target!==prior[i])diff++
      if(++parts[target]>4)return 1e6
      load[target]+=work[i]*unit[target]
    }
    let peak=0
    for(let i=0;i<size;i++){
      if(!parts[i])return 1e6
      const val=load[i]+delay[i]+penalty*(parts[i]-1)
      if(val>peak)peak=val
    }
    return peak+diff*price
  }
  const last=st.lastPack??-Infinity
  const values=prior.slice()
  let best=score(values),current=best,owners=prior
  if(now-last>=(opt.cool??85)){
    for(let i=0;i<6;i++){
      const h=prior[i]
      for(let j=0;j<size;j++)if(h!==j){
        values[i]=j
        const loss=score(values)
        if(loss<best){best=loss;owners=values.slice()}
      }
      values[i]=h
      for(let j=i+1;j<6;j++)if(prior[j]!==h){
        values[i]=prior[j];values[j]=h
        const loss=score(values)
        if(loss<best){best=loss;owners=values.slice()}
        values[i]=h;values[j]=prior[j]
      }
    }
  }
  if(best>current*(1-(opt.gain??.045)))owners=prior
  if(owners!==prior)st.lastPack=now
  return {owners:owners.map(h=>pool[h])}
}
