import {currentRate} from './relative-rate.mjs'
// Admission and placement for one-deep regional AVC reference chains.
// Each completed camera contributes a normalized work vector. Keep this
// independent of d.work, which is raw occupied thread time for geometry.
import {selectSupply,supplyRatio} from './supply.mjs'
import {delay} from './transit.mjs'
import {staticRate} from './worker-rate.mjs'

const models=new WeakMap()
const nextProbe=new WeakMap()
const serviced=new WeakMap()
const deferred=new WeakMap()
const pending=new WeakMap()
const recent=new WeakMap()
const clip=(x,l,h)=>Math.max(l,Math.min(x,h))
const sum=a=>a.reduce((s,n)=>s+n,0)
function extent(r,b){
  const pad=r.crop?.pad===16?16:Infinity
  const width=(b.w||1920)+Math.min(pad,b.left||0)+Math.min(pad,b.right||0)
  return width*(b.h+(b.top||0)+(b.bottom||0))
}
const priorRate=(n,cfg)=>clip(staticRate(n,cfg)??1,.35,2.4)
const scoreRate=(n,cfg,t)=>cfg.relativeRate===true&&Number.isFinite(t)?currentRate(n,cfg,t):
  n.calibration?.cfg===cfg?n.calibration.rate:priorRate(n,cfg)
const capacity=(n,cfg,t)=>n.cores**(cfg.elasticPower??.92)*scoreRate(n,cfg,t)*supplyRatio(n,cfg,t)
// A transiently late peer may recover or reconnect. Price the observed
// lead over every other owner for less than two seconds on this worker
// object only. Keep the primary's own rescue deadline independent of it.
export function criticalCost(n,cfg,t){
  if(!cfg.regionQueue?.critical)return 0
  const mark=recent.get(n)
  if(mark?.cfg!==cfg||t<mark.at||t-mark.at>=1800)return 0
  return mark.cost*(1-(t-mark.at)/1800)
}
function criticalOwner(q,cfg,t){
  const end=Math.max(...q.ends)
  if(!(end>100))return
  const owner=q.origins[q.ends.indexOf(end)]
  let peer=0
  for(let i=0;i<q.ends.length;i++)if(q.origins[i]!==owner)peer=Math.max(peer,q.ends[i])
  if(!peer||end-peer<=18)return
  const node=q.nodes.find(n=>n.id===owner)
  if(!node||node.sock.destroyed||node.syncing)return
  const strength=cfg.regionQueue.critical
  const gain=Number.isFinite(strength)?clip(strength,.01,1):.18
  const cost=Math.min(62,gain*(end-peer)+.5*criticalCost(node,cfg,t))
  recent.set(node,{cfg,at:t,cost})
}
// A 12-cut camera can use only twelve primary hosts. With two such
// cameras and 28 hosts, quota planning used to strand the remaining
// four outside either team's rescue set. Partition that idle reserve
// without taking an owner from a peer or increasing the primary count.
export function reserveTeams(entries,pool,teams,cfg,now){
  if(!cfg.regionQueue?.reserve||!entries.every(({r})=>trackQueue(r,cfg)&&
      !r.guard&&!r.crop&&!r.flex&&!r.shelter&&!r.cuts?.some(c=>c.atlas)))return
  const claimed=new Set(teams.flat())
  const free=pool.filter(n=>!claimed.has(n)&&!n.jobs.size&&!n.syncing&&!n.sock.destroyed&&!(n.skipUntil>now))
  if(!free.length)return
  const cap=cfg.regionQueue.reserve===true?3:Math.floor(clip(cfg.regionQueue.reserve,0,8))
  const need=entries.map(e=>Math.max(1,sum(e.work)/e.r.count))
  const gain=entries.map(()=>0)
  const typical=sum(need)/need.length
  const cost=n=>typical/capacity(n,cfg,now)+pathCost(n,now)+criticalCost(n,cfg,now)
  free.sort((a,b)=>cost(a)-cost(b)||a.id-b.id)
  for(const n of free){
    let winner=-1,best=Infinity
    for(let i=0;i<entries.length;i++){
      const e=entries[i]
      if(gain[i]>=cap||!n.windows&&(e.r.count>8||e.r.cuts?.some(c=>c.w)))continue
      const kept=e.team?.includes(n)
      const price=gain[i]+(kept?-.55:0)-.3*need[i]/(need[i]+typical)
      if(price<best){winner=i;best=price}
    }
    if(winner<0)continue
    teams[winner].push(n)
    gain[winner]++
  }
}
export function trackQueue(r,cfg){
  return cfg.regionQueue?.placement&&cfg.regionDepth===1&&!cfg.regionLead&&!r.banks&&!r.ports&&
    r.count>=2&&r.count<=64&&r.parts.length===r.count
}
export function observeFrame(packet,cfg,t){
  const q=packet.queue
  if(!q||!q.nodes||!q.owner)return
  const r=packet.track
  const nodes=q.owner.map(id=>q.nodes.find(n=>n.id===id))
  const rate=nodes.map(n=>n?scoreRate(n,cfg,t):NaN)
  const value=packet.effort.map((ms,i)=>ms*rate[i]*(cfg.relativeRate===true&&nodes[i]?supplyRatio(nodes[i],cfg,t):1))
  if(value.length!==r.count||value.some(v=>!Number.isFinite(v)||v<=0))return
  if(cfg.regionQueue.critical&&q.ends)criticalOwner(q,cfg,t)
  let m=models.get(r)
  if(m?.cfg!==cfg||m.cuts!==r.cuts&&!r.crop||t-m.at>1500)m={cfg,next:0,samples:0}
  m.cuts=r.cuts
  m.rev=packet.rev
  m.frame=packet.frame
  m.nodes=nodes
  m.rate=rate
  const area=r.cuts.map(b=>extent(r,b))
  const prior=m.work&&m.work.map((v,i)=>v*area[i]/m.area[i])
  const scale=prior?sum(value)/sum(prior):1
  const alpha=clip(cfg.regionQueue.smooth??.56,.1,1)
  m.work=value.map((v,i)=>{
    if(!prior)return v
    const base=prior[i]*scale
    return base+alpha*(clip(v,.33*base,2.5*base)-base)
  })
  m.area=area
  m.samples++
  if(cfg.regionQueue.probe){
    m.credit=Math.min(2*Math.max(...m.work),(m.credit||0)+sum(value)*clip(cfg.regionQueue.share??.033,0,.08))
  }
  if(cfg.regionQueue.tail){
    m.hedges=Math.min(2*Math.max(...m.work),(m.hedges||0)+sum(value)*clip(cfg.regionQueue.raceShare??.02,0,.08))
  }
  m.at=t
  models.set(r,m)
}

// Only completed, revision-matched camera work may drive a new cut.
// The nodes are actual workers, including winning rescues. The rate
// array is the per-worker multiplier used before smoothing thread work.
export function normalizedFrame(r,cfg,now){
  const m=models.get(r)
  if(!cfg.regionQueue?.placement||m?.cfg!==cfg||m.cuts!==r.cuts||!r.live||
      !Number.isFinite(now)||now<m.at||now-m.at>1500||m.rev!==r.demand?.rev||
      m.frame!==r.demand?.frame||m.work.length!==r.count||
      m.nodes.some(n=>n.syncing||n.sock.destroyed))return
  return {work:m.work.slice(),nodes:m.nodes.slice(),rate:m.rate.slice(),at:m.at,frame:m.frame,cuts:m.cuts}
}

function pathCost(n,now){
  const path=delay(n.path,now)
  let lag=n.delay??path??1
  // An idle VM can recover independently of a stale video residual.
  if(path!=null&&now-(n.samples?.at(-1)?.now??0)>2200)lag=.8*path+.2*lag
  return clip(lag,0,42)
}

// Keep predicted work on gateway-only descriptors. Direct settings remain
// byte-for-byte unchanged on the worker command. The first job may have
// partially run; subsequent jobs cannot start ahead of a predecessor.
export function estimateJobs(params,items,cfg){
  for(const [i,{r,s}] of items.entries()){
    const m=models.get(r)
    if(m?.cfg===cfg&&m.work[s.index]>0)pending.set(params[i],m.work[s.index])
  }
}
function baseline(n,now,cfg,reservation,speed){
  const lag=pathCost(n,now)+criticalCost(n,cfg,now)
  let until=0
  for(const j of n.jobs.values()){
    let ms=0
    if(j.direct)for(const d of j.direct)ms+=(pending.get(d)||0)/speed
    until=Math.max(now+4,Math.max(until,j.start??now)+(ms||16))
  }
  const extra=Math.max(0,until-now)
  return lag+Math.min(120,extra)+(reservation||0)/speed+(n.skipUntil>now?120:0)
}

// Only account for the late camera's own completed siblings. Rendering a
// denser view on another pilot must not lower this camera's priority.
export function progress(packet,slot,elapsed,cfg,now){
  const m=models.get(packet.track),q=packet.queue
  if(m?.cfg!==cfg||m.cuts!==packet.track.cuts||!q)return
  const node=q.nodes.find(n=>n.id===q.owner[slot])
  if(!node)return
  q.expected=(q.expected||0)+m.work[slot]
  q.observed=(q.observed||0)+packet.effort[slot]*scoreRate(node,m.cfg,now)*(m.cfg.relativeRate===true?supplyRatio(node,m.cfg,now):1)
  q.latest=Math.max(q.latest||0,elapsed)
}

// A backup on a fast VM can block a future command if that VM also owns
// a primary. Charge this opportunity cost before ranking idle backups.
// Bring forward only isolated, affordable outliers in a warmed camera.
export function tailPlan(home,items,cfg,start){
  const {sample,r}=items[0],m=models.get(r),opt=cfg.regionQueue
  if(!opt?.tail||!sample?.queue||m?.cfg!==cfg||m.cuts!==r.cuts||m.samples<3||
      start-m.at>1000||r.banks||r.ports||r.shelter||r.guard||r.flex||r.crop||
      items.some(x=>x.sample!==sample||x.s.handoff||x.refresh||x.cut.atlas))return
  const work=sum(items.map(x=>m.work[x.s.index]))
  if(!Number.isFinite(work)||work<=0)return
  const compute=work/capacity(home,cfg,start),lag=pathCost(home,start)
  const forecast=.93*compute+lag
  const typical=Math.max(...items.map(x=>x.s.typical||0))
  const estimate=.76*forecast+.24*clip(typical,.7*forecast,1.4*forecast)
  const planned=clip(opt.late??1.20,1,3)*estimate+6
  const gain=opt.learnRaces===true?.45:Number.isFinite(opt.learnRaces)?clip(opt.learnRaces,0,1):0
  let first,ms
  return {
    at:planned,
    // Both contenders already rendered the same crop. Learn only from
    // their occupied thread times. Dispatch delays, queueing and the IDR
    // encoder's wall time are excluded. Timer-selected pairs may favor
    // a temporarily overloaded primary, so give them less weight.
    observe:gain&&items.length===1?(n,result)=>{
      const {c}=items[0]
      if(c.tiles!==r||!r.live||models.get(r)!==m||m.cuts!==r.cuts||
          result.tiles.length!==1||n.sock.destroyed)return
      const value=result.tiles[0].ms
      if(!(value>0&&Number.isFinite(value)))return
      if(!first){first=n;ms=value;return}
      if(first===n||first.sock.destroyed||first!==home&&n!==home)return
      if(!train(first,n,ms,value,cfg,start,gain))return
      if(r.rescue)r.rescue.matched=(r.rescue.matched||0)+1
    }:undefined,
    get latest(){return sample.queue.latest??0},
    cost(n,t){
      const local=work/capacity(n,cfg,t)
      return local+pathCost(n,t)+criticalCost(n,cfg,t)+(r.parts.some(p=>p.node===n)?Math.min(64,.65*local):0)
    },
    early(n,t){
      const q=sample.queue,age=t-start
      if(sample.left!==items.length||!q.expected||!q.observed||!(m.hedges>=work)||
          age<q.latest+clip(.12*q.latest,4,16))return false
      // The completed part of the image may itself have become much
      // more costly since the preceding shot. Never invent spare CPU.
      const ratio=clip(q.observed/q.expected,.87,2.2)
      if(age<planned*ratio)return false
      const replacement=.93*work/capacity(n,cfg,t)+pathCost(n,t)+criticalCost(n,cfg,t)
      if(replacement>age*.88)return false
      m.hedges-=work
      return true
    }
  }
}

// Compare complete-camera finish times. A move onto an unused host is
// independent of pairwise exchanges between existing owners. Prefer a
// small number of new references to an entirely new assignment.
export function refine(r,pool,cfg,now,reservations){
  const m=models.get(r),opt=cfg.regionQueue
  if(m?.cfg!==cfg||m.samples<2||m.next>now||now-m.at>1500||r.demand?.work.length!==r.count||
      r.parts.some(p=>p.waiting||p.handoff)||pool.length<2)return
  m.next=now+clip(opt.period??145,20,2000)
  const work=m.work.map((v,i)=>v*extent(r,r.cuts[i])/m.area[i])
  const prior=r.parts.map(p=>pool.indexOf(p.node))
  if(prior.includes(-1))return
  const count=prior.length,n=pool.length
  const speed=pool.map(w=>capacity(w,cfg,now))
  const base=pool.map((w,i)=>baseline(w,now,cfg,reservations.get(w),speed[i]))
  const load=new Float64Array(n),jobs=new Int16Array(n)
  const owners=prior.slice()
  for(let i=0;i<count;i++){load[owners[i]]+=work[i];jobs[owners[i]]++}
  const active=new Set(owners).size
  function evaluate(){
    let peak=0,second=0,avg=0
    for(let i=0;i<n;i++)if(jobs[i]){
      const x=base[i]+load[i]/speed[i]
      if(x>peak){second=peak;peak=x}
      else if(x>second)second=x
      avg+=x
    }
    return .78*peak+.16*second+.06*avg/active
  }
  const original=evaluate()
  if(original<1000/cfg.fps)return
  const threshold=original-Math.max(opt.minMs??1.25,original*clip(opt.gain??.05,0,.8))
  const price=Math.max(.35,original*(opt.reset??.009))
  let best=original,changed=0
  const move=(i,target)=>{
    const from=owners[i]
    load[from]-=work[i];jobs[from]--
    load[target]+=work[i];jobs[target]++
    owners[i]=target
  }
  for(let k=0;k<clip(opt.steps??2,1,6);++k){
    let choice=-1,swap=-1,node=-1
    // A move or swap can only lower the score through the two owners
    // it touches. If both leaders remain, even removing two entire loads
    // cannot save more than their share of the mean. Keep the original
    // move/undo arithmetic and rescore ties and near misses in full.
    let first=-1,second=-1,skipMove=false,skipSwap=false
    if(opt.boundOwners===true&&count>=12&&count<=64&&n<=64){
      let hi=0,next=0,sum=0
      for(let j=0;j<n;j++)if(jobs[j]){
        const v=base[j]+load[j]/speed[j]
        if(v>hi){second=first;next=hi;first=j;hi=v}
        else if(v>next){second=j;next=v}
        sum+=v
      }
      const floor=.78*hi+.16*next+.06*(sum-hi-next)/active
      const tie=best+Math.max(1,best)*1e-7
      skipMove=floor+(changed+1)*price>tie
      skipSwap=floor+(changed+2)*price>tie
    }
    for(let i=0;i<count;i++){
      const origin=owners[i]
      if(origin!==prior[i])continue
      for(let j=0;j<n;j++){
        if(j===origin||jobs[j]>=4||(jobs[origin]===1)!==(jobs[j]===0))continue
        move(i,j)
        const candidate=skipMove&&origin!==first&&origin!==second&&j!==first&&j!==second
          ?best:evaluate()+(changed+1)*price
        move(i,origin)
        if(candidate<best){best=candidate;choice=i;node=j;swap=-1}
      }
      for(let j=i+1;j<count;j++){
        const target=owners[j]
        if(target===origin||target!==prior[j])continue
        move(i,target);move(j,origin)
        const candidate=skipSwap&&origin!==first&&origin!==second&&target!==first&&target!==second
          ?best:evaluate()+(changed+2)*price
        move(i,origin);move(j,target)
        if(candidate<best){best=candidate;choice=i;node=target;swap=j}
      }
    }
    if(choice<0)break
    if(swap>=0){move(swap,owners[choice]);changed++}
    move(choice,node);changed++
  }
  if(changed&&best<threshold)return owners.map(i=>pool[i])
}

// A route change may evict just one owner. LPT can nevertheless permute
// all the surviving references. Keep its exact worker set and, by default,
// each job count while restoring old owners close to the predicted peak.
export function retainOwners(r,next,cfg,now,reservations){
  const m=models.get(r)
  if(!cfg.regionQueue?.retain||m?.cfg!==cfg||m.cuts!==r.cuts||now-m.at>1000||
      r.banks||r.ports||r.guard||r.flex||r.crop||r.shelter||
      r.parts.some(s=>s.waiting||s.handoff)||r.cuts.some(c=>c.atlas))return
  const pool=[...new Set(next)]
  if(pool.length<2||pool.some(n=>n.syncing||n.sock.destroyed||n.skipUntil>now))return
  const old=r.parts.map(p=>pool.indexOf(p.node)),base=next.map(n=>pool.indexOf(n))
  const changes=a=>a.reduce((k,n,i)=>k+(old[i]!==n),0)
  const count=changes(base)
  if(count<2)return
  const speed=pool.map(n=>capacity(n,cfg,now))
  const begin=pool.map((n,i)=>baseline(n,now,cfg,reservations.get(n),speed[i]))
  const load=new Float64Array(pool.length)
  const peak=a=>{
    load.set(begin)
    for(let i=0;i<a.length;i++)load[a[i]]+=m.work[i]/speed[a[i]]
    return Math.max(...load)
  }
  const best=peak(base)
  const bound=best+Math.min(3,Math.max(.5,best*.03))
  const remaining=new Uint8Array(pool.length)
  for(const n of base)remaining[n]++
  const keep=Array(base.length),deferred=[]
  const indices=base.map((_,i)=>i).sort((a,b)=>
    (old[b]===base[b])-(old[a]===base[a])||m.work[b]-m.work[a])
  load.set(begin)
  for(const i of indices){
    const n=old[i]
    if(n<0||!remaining[n]){deferred.push(i);continue}
    keep[i]=n
    load[n]+=m.work[i]/speed[n]
    remaining[n]--
  }
  for(const i of deferred){
    let dest=-1,finish=Infinity
    for(let j=0;j<pool.length;j++)if(remaining[j]){
      const end=load[j]+m.work[i]/speed[j]
      if(end<finish){finish=end;dest=j}
    }
    if(dest<0)return
    keep[i]=dest
    load[dest]=finish
    remaining[dest]--
  }
  const finish=plan=>{
    if(cfg.regionQueue.retainExtra===true&&r.live&&m.frame===r.demand?.frame&&m.rev===r.demand?.rev&&
       (r.count===12||r.count>=24&&r.count<=64)){
      const target=peak(plan)
      const candidate=restoreSlots(plan,old,load,speed,m.work,target)
      if(candidate&&changes(candidate)<changes(plan)&&peak(candidate)<=target+1e-8)plan=candidate
    }
    if(changes(plan)<count)return plan.map(i=>pool[i])
  }
  if(changes(keep)<count&&peak(keep)<=bound)return finish(keep)
  // Restore individual side exchanges when a full rotation would put
  // a heavy crop back on a much slower host.
  const parts=base.slice()
  for(const i of indices){
    if(parts[i]===old[i]||old[i]<0)continue
    for(const j of indices){
      if(parts[j]!==old[i]||parts[j]===old[j])continue
      const n=parts[i]
      parts[i]=parts[j]
      parts[j]=n
      if(peak(parts)<=bound)break
      parts[j]=parts[i]
      parts[i]=n
    }
  }
  return finish(parts)
}

// Keep the admitted workers and the completion ceiling. A surviving
// owner can take a displaced reference back if doing so leaves every
// selected worker with one through four jobs and saves a reset.
function restoreSlots(plan,old,load,speed,work,ceiling){
  const v=plan.slice(),slots=new Uint8Array(speed.length)
  for(const k of v)if(++slots[k]>4)return
  let changed=false
  for(let pass=0;pass<3;pass++){
    let restored=0
    for(let i=0;i<v.length;i++){
      const home=old[i],from=v[i],cost=work[i]
      if(home<0||home===from)continue
      const end=load[home]+cost/speed[home]
      if(slots[from]>1&&slots[home]<4&&end<=ceiling){
        v[i]=home
        slots[from]--;slots[home]++
        load[from]-=cost/speed[from];load[home]=end
        restored++
        continue
      }
      // Move at most one other displaced reference. Retained reference
      // chains are never touched here or during a later pass.
      let chosen=-1,dest=-1,best=Infinity
      for(let j=0;j<v.length;j++){
        if(v[j]!==home||old[j]===home||end-work[j]/speed[home]>ceiling)continue
        for(let k=0;k<speed.length;k++){
          if(k===home||k!==from&&(slots[k]>=4||slots[from]===1))continue
          const arrival=load[k]+(work[j]-(k===from?cost:0))/speed[k]
          if(arrival>ceiling)continue
          const score=arrival-(k===old[j]?ceiling:0)
          if(score<best){best=score;dest=k;chosen=j}
        }
      }
      if(dest<0)continue
      v[i]=home;v[chosen]=dest
      slots[from]--;slots[dest]++
      load[from]-=cost/speed[from]
      load[home]=end-work[chosen]/speed[home]
      load[dest]+=work[chosen]/speed[dest]
      restored++
    }
    if(!restored)break
    changed=true
  }
  if(changed)return v
}

// A paired calibration uses the very same immutable, padded crop on both
// VMs. Dividing their measured occupied thread times removes the unknown
// image complexity. Keep the ratio on worker objects, never recycled IDs.
function train(a,b,am,bm,cfg,now,gain=1){
  if(!(am>0&&bm>0)||!Number.isFinite(am+bm)||a===b)return
  // The loser can finish after a subsequent comparison, even under a
  // new configuration. Never replace that newer calibration with the
  // obsolete table. Pairs from one configuration may finish in any order.
  for(const n of [a,b])if(n.calibration&&n.calibration.cfg!==cfg&&n.calibration.at>=now)return
  const confidence=n=>n.calibration?.cfg===cfg?n.calibration.samples:0
  const x=scoreRate(a,cfg),y=scoreRate(b,cfg)
  const dx=1/(1+Math.min(7,confidence(a))),dy=1/(1+Math.min(7,confidence(b)))
  const error=.82*gain*clip(Math.log(am*x/(bm*y)),-.8,.8)
  const update=(n,rate)=>Object.defineProperty(n,'calibration',{configurable:true,
    value:{cfg,rate:clip(rate,.52,1.9),samples:confidence(n)+1,at:Math.max(now,n.calibration?.at??now)}})
  update(a,x*Math.exp(-error*dx/(dx+dy)))
  update(b,y*Math.exp(error*dy/(dx+dy)))
  return true
}
export function rateInfo(n,cfg){
  const m=n.calibration
  return m?.cfg===cfg?{samples:m.samples,rate:Math.round(1000*m.rate)/1000}:undefined
}

// Issue at most one comparison in the entire dispatch, exclusively on
// an eligible idle machine with no primary work planned. The camera
// earns credit in proportion to completed normalized CPU work.
export function calibration(jobs,cfg,now){
  const opt=cfg.regionQueue
  if(!opt?.probe||!opt.placement||cfg.regionDepth!==1||!cfg.regionRescue||
      (cfg.regionRescue.max??1)<=0||now<(nextProbe.get(cfg)||0))return
  let choice,score=0
  for(const [home,group] of jobs){
    if(group.length!==1||home.jobs.size)continue
    const item=group[0],{s,r,allowed,sample,cut}=item,m=models.get(r)
    if(!sample?.queue||m?.cfg!==cfg||m.cuts!==r.cuts||m.samples<2||m.at<now-1000||
        r.flex||r.crop||r.guard||r.banks||r.ports||cut.atlas||r.shelter||item.refresh||
        s.handoff||s.node!==home||s.waiting!==1||sample.state.active!==r.count||!allowed.includes(home))continue
    const work=m.work[s.index],cost=work/capacity(home,cfg,now)
    if(!Number.isFinite(cost)||cost<1000/cfg.fps||m.credit<work)continue
    const current=rateInfo(home,cfg)?.samples||0
    for(const node of allowed){
      if(node===home||jobs.has(node)||node.jobs.size||node.syncing||node.sock.destroyed||node.skipUntil>now||
          cut.w&&!node.windows||r.parts.some(p=>p.node===node))continue
      const trials=rateInfo(node,cfg)?.samples||0
      const estimate=work/capacity(node,cfg,now)+pathCost(node,now)+criticalCost(node,cfg,now)
      const scoreHere=cost+pathCost(home,now)-estimate+.34*cost/(1+trials)+.14*cost/(1+current)
      if(scoreHere>score){
        score=scoreHere
        choice={home,node,item,work,m}
      }
    }
  }
  if(!choice)return
  const {home,node,item,work,m}=choice
  m.credit-=work
  nextProbe.set(cfg,now+clip(opt.cool??175,40,4000))
  let a,b
  return {item,node,observe(n,result){
    const {r,c}=item
    if(c.tiles!==r||!r.live||result.tiles.length!==1||home.sock.destroyed||node.sock.destroyed)return
    const cost=result.tiles[0].ms
    if(n===home)a=cost
    else if(n===node)b=cost
    if(a&&b)train(home,node,a,b,cfg,now)
  }}
}

// Take the camera only after a worker slot is available. The next gateway
// tick samples the latest controls. Keep the existing per-pilot admission
// order unless the whole regional pool is working, or a new simultaneous
// arrival cannot fit even at four cuts per command.
const fair=c=>c.tiles?.live&&c.elastic&&!c.pause&&!c.side&&!c.owner&&!c.tiles.ports&&!c.tiles.banks
export function admitPilots(active,clients,workers,cfg,t){
  const opt=cfg.regionQueue
  if(!opt?.admission||!cfg.asynchronous||!cfg.elastic||cfg.regionDepth!==1||cfg.regionLead||
      !cfg.pilotSchedule||cfg.pilotSchedule.mode!=='hybrid'||!active.some(fair))return active
  const candidates=active.filter(fair)
  const eligible=workers.filter(n=>n.regions&&!n.syncing&&!n.sock.destroyed&&
    (!cfg.regionMask?.length||cfg.regionMask.includes(n.id))&&(!cfg.mask?.length||cfg.mask.includes(n.id)))
  const pool=selectSupply(eligible,cfg,t)
  if(!pool.length)return active
  let room=pool.filter(n=>!n.jobs.size).length*4
  const accept=c=>{
    serviced.set(c.tiles,t)
    deferred.delete(c.tiles)
  }
  if(room&&room>=sum(candidates.map(c=>c.tiles.count))){
    for(const c of candidates)accept(c)
    return active
  }
  const stamp=c=>serviced.get(c.tiles)??-Infinity
  candidates.sort((a,b)=>stamp(a)-stamp(b)||a.p.id-b.p.id)
  const picks=new Set()
  // This is a soft wait for a fresh camera. On a continuously occupied
  // fleet, release the normal scheduler within one target frame.
  const ceiling=1000/cfg.fps
  for(const c of candidates){
    const r=c.tiles
    if(!room){
      const since=deferred.get(r)??t
      if(t-since<ceiling){deferred.set(r,since);continue}
    }
    picks.add(c)
    room=Math.max(0,room-r.count)
    accept(c)
  }
  return active.filter(c=>!fair(c)||picks.has(c))
}
