import {currentRate} from './relative-rate.mjs'
// A pilot owns a persistent set of AVC streams. Compare complete layouts
// before dispatch, using only previous complete cameras. No image, worker
// reply, client ACK or encoder is held while a layout decision is pending.
import {windows} from './windows.mjs'
import {supplyRatio} from './supply.mjs'
import {staticRate} from './worker-rate.mjs'
import {fitColumns,ownerRates} from './capacity-fit.mjs'
import * as placement from './fresh.mjs'
import {localFit} from './local-fit.mjs'
import {resizeCharge} from './reference-cost.mjs'

const clip=(x,l,h)=>Math.max(l,Math.min(x,h))
const finite=(x,d,l,h)=>Number.isFinite(x)?clip(x,l,h):d
const vec=v=>v?.length===3&&v.every(Number.isFinite)
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const same=(a,b)=>a.x===b.x&&a.y===b.y&&a.w===b.w&&a.h===b.h
const mean=a=>a.reduce((s,x)=>s+x,0)/a.length
const distance=(a,b)=>Math.hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2])

// When the line of tangency spans the image, tall cuts integrate the
// expensive limb, the clear sky and the terrain on *each* machine. For
// oblique, clipped, small or nearby horizons, wait for real timings.
function projectedLimb(v){
  if(!vec(v.pos)||!vec(v.right)||!vec(v.up)||!vec(v.forward)||
     !(v.tanHalf>0)||!Array.isArray(v.bodies))return false
  for(const [index,body] of v.bodies.entries()){
    if(!body||body.kind==='station'||!vec(body.pos)||!(body.radius>0))continue
    const delta=v.pos.map((x,i)=>x-body.pos[i]),d=Math.hypot(...delta)
    const sine=Math.sqrt(1-(body.radius/d)**2)
    if(!(sine>=.11&&sine<.61))continue
    const f=dot(delta,v.forward)/d,r=dot(delta,v.right)/d,up=dot(delta,v.up)/d,u=Math.abs(up)
    if(Math.abs(r)>.23*u)continue
    // At a tangent the unit viewing ray has radial component -sine.
    // Test both ends and the centre, allowing a band of sky and ground.
    const x=.87*(1920/1080)*v.tanHalf,y=.72*v.tanHalf
    const z=f+sine*Math.hypot(1,x,y)
    if(!(Math.abs(z)+x*Math.abs(r)<y*u&&Math.abs(f+sine*Math.hypot(1,y))<y*u))continue
    const sign=Math.sign(up)
    // The test above brackets a crossing at each sample. Solve the
    // signed tangent equation to within two visible scan lines.
    const heights=[-x,0,x].map(a=>{
      let lo=-y,hi=y
      for(let j=0;j<9;j++){
        const b=(lo+hi)*.5
        if(sign*(f+a*r+b*up+sine*Math.hypot(1,a,b))>0)hi=b
        else lo=b
      }
      return 540*(lo+hi)*.5/v.tanHalf
    })
    return {id:body.id??index,sector:v.sector,radius:body.radius,sign,heights}
  }
  return false
}
export function spansLimb(v){return !!projectedLimb(v)}

// An orbit can move far in world coordinates while keeping the same
// horizon on screen. This exception only admits analytic tall strips.
// The measured workload map still requires a nearby camera.
function steadyLimb(p,v,limb){
  const q=p?.limb
  return !!(q&&limb&&q.id===limb.id&&q.sector===limb.sector&&q.radius===limb.radius&&q.sign===limb.sign&&
    dot(p.forward,v.forward)>.99&&dot(p.up,v.up)>.99&&Math.abs(Math.log(p.fov/v.tanHalf))<.08&&
    q.heights.every((y,i)=>Math.abs(y-limb.heights[i])<=32))
}

function pose(v){
  return {forward:v.forward.slice(),up:v.up?.slice(),pos:v.pos?.slice(),alt:v.alt,fov:v.tanHalf}
}
function near(p,v,angle=.995){
  if(!p||dot(p.forward,v.forward)<angle)return false
  if(p.up&&v.up&&dot(p.up,v.up)<angle)return false
  if(p.fov&&v.tanHalf&&Math.abs(Math.log(p.fov/v.tanHalf))>.12)return false
  return !p.pos||!v.pos||distance(p.pos,v.pos)<Math.max(.00025,Math.abs(p.alt||0)*.35)
}
function padded(c){
  return [c.x-c.left,c.y-c.top,c.x+c.w+c.right,c.y+c.h+c.bottom]
}
// Worker render is a sum of elapsed thread times, already inflated by
// contention. Remove the per-core speed factor to infer intrinsic density,
// then reapply it to the predicted owner of each candidate. A shared node
// contributes its capacity once even when hosting multiple bands.
function field(r,cfg,time,rates){
  const n=r.count,work=r.demand.work
  const eff=r.parts.map(({node},i)=>(rates?.[i]??(cfg.relativeRate===true?currentRate(node,cfg,time):finite(staticRate(node,cfg),1,.33,3)))*supplyRatio(node,cfg,time))
  const capacity=r.parts.map(({node},i)=>eff[i]*node.cores**finite(cfg.elasticPower,.92,.4,1.1))
  // A rescue can finish the job on a different worker. The queue
  // model normalizes each completed lane on the actual winner before
  // smoothing. Apply current capacity only when evaluating a new cut.
  const observed=cfg.cutBalance?.normalized&&placement.normalizedFrame?.(r,cfg,time)
  const density=r.cuts.map((c,i)=>{
    const cost=observed?observed.work[i]*(cfg.relativeRate===true?1:supplyRatio(observed.nodes[i],cfg,time)):eff[i]*work[i]
    return cost/((c.w+c.left+c.right)*(c.h+c.top+c.bottom))
  })
  const average=mean(density)
  const weights=density.map(d=>average*.12+.88*clip(d,.02*average,6*average))
  const owners=r.parts.map(p=>r.parts.findIndex(q=>p.node===q.node))
  const loads=new Float64Array(n)
  function area(l,t,bx,by){
    let total=0
    for(let i=0;i<n;i++){
      const c=r.cuts[i],w=Math.min(bx,c.x+c.w)-Math.max(l,c.x)
      if(w>0)total+=w*Math.max(0,Math.min(by,c.y+c.h)-Math.max(t,c.y))*weights[i]
    }
    return total
  }
  function score(cuts){
    loads.fill(0)
    for(let i=0;i<n;i++)loads[owners[i]]+=area(...padded(cuts[i]))/capacity[i]
    let peak=0,sum=0
    for(const v of loads){peak=Math.max(peak,v);sum+=v**6}
    return .8*peak+.2*(sum/n)**(1/6)
  }
  return {score,capacity,area,weights,density}
}

const columns=c=>c.filter(q=>q.y===0).length
const grid=(cols,pad,n=12)=>windows(n,{regionColumns:cols,regionPad:pad})
// Pair similar upper and lower capacities to reduce the need for
// asymmetric heights before the first scene measurements arrive.
// Only the lower rectangles move. Stream and worker identity stay put.
function pairedOpening(f){
  const order=f.capacity.map((_,i)=>i),byRate=(i,j)=>f.capacity[i]-f.capacity[j]
  const top=order.slice(0,12).sort(byRate),bottom=order.slice(12).sort(byRate)
  for(let i=0;i<12;i++)order[top[i]+12]=bottom[i]
  const tmp=fitColumns({...f,capacity:order.map(i=>f.capacity[i])},24,true)
  if(!tmp)return
  const rects=Array(24)
  for(const c of tmp)rects[order[c.index]]=[c.x,c.y,c.w,c.h]
  return windows(24,{regionWindows:rects,regionPad:16})
}
// With a full calibrated team and no reference pictures yet, fit a
// conservative uniform-density first picture. There is no preceding
// sample to review. Leave the first work-based correction unrestricted.
function seed(r,cfg,time,limb){
  const o=cfg.cutBalance,n=r.count
  if(o.seed!==true||!r.resize||!(cfg.elasticStart>=n))return
  const rates=ownerRates({...r,demand:{active:n}},cfg,time,true)
  if(!rates)return
  // An incomplete team can still start with conservative cuts. Use the
  // lower decile for a small number of unmeasured workers on this picture
  // only. Never feed an imputed value into calibration or the live model.
  const known=rates.filter(Number.isFinite).sort((a,b)=>a-b)
  if(known.length<n*5/6)return
  const estimate=known[Math.floor((known.length-1)/10)]
  const capacity=r.parts.map(({node},i)=>(rates[i]??estimate)*node.cores**finite(cfg.elasticPower,.92,.4,1.1)*supplyRatio(node,cfg,time))
  const f={capacity,area:(l,t,x,y)=>(x-l)*(y-t)}
  // At 24 streams a one-row partition has only five macroblocks per
  // lane. Reserve ten per column on average to accommodate weak owners.
  let cuts=fitColumns(f,n,n===24||!limb)
  const peak=cuts=>Math.max(...cuts.map((c,i)=>f.area(...padded(c))/capacity[i]))
  const baseline=limb?grid(n,16,n):r.cuts
  const limit=peak(baseline)*(1-finite(o.threshold,.15,.035,.60))
  if(cuts&&n===24&&o.match===true){
    const paired=pairedOpening(f)
    if(paired&&peak(paired)<=Math.min(limit,1.05*peak(cuts)))cuts=paired
  }
  if(!cuts||peak(cuts)>limit)return
  if(cuts.some((c,i)=>rates[i]===undefined&&f.area(...padded(c))>1.1*f.area(...padded(baseline[i]))))return
  return {cuts,cols:columns(cuts),gain:null,seed:true}
}
// The coarse grid is good evidence for a row-wide hotspot, poor evidence
// for the exact position of a small object. Require independent spatial
// support across the width before switching all reference pictures.
function evidence(cuts,f){
  const cols=columns(cuts),rows=cuts.length/cols
  if(rows<2)return false
  let strongest=0
  for(let row=0;row<rows;row++){
    const total=mean(f.weights)
    let support=0
    for(let j=0;j<cols;j++)if(f.weights[row*cols+j]>total*1.14)support++
    strongest=Math.max(strongest,support/cols)
  }
  return strongest>=.66
}
export function proposal(r,cfg,time,rates=ownerRates(r,cfg,time)){
  const f=field(r,cfg,time,rates),prior=r.cuts,base=f.score(prior)
  const supported=evidence(prior,f)
  if(!supported&&!rates&&!cfg.cutBalance?.local)return
  let best=base,result
  for(const cols of r.count===24?[4,6,8,12,24]:[6,12]){
    if(!supported||cols<=columns(prior))continue
    const cuts=grid(cols,cfg.regionPad,r.count),loss=f.score(cuts)
    if(loss<best){
      best=loss
      result={cuts,cols,gain:1-loss/base}
    }
  }
  if(supported&&r.count===24&&columns(prior)<12&&cfg.cutBalance?.splitPairs&&(cfg.regionPad??16)===16){
    const cuts=fitColumns(f,24,true,true),loss=f.score(cuts)
    if(loss<best*.97){best=loss;result={cuts,cols:12,gain:1-loss/base,split:true}}
  }
  if(rates)for(const paired of [true,false]){
    const cuts=fitColumns(f,r.count,paired)
    if(!cuts)continue
    const loss=f.score(cuts)
    if(columns(cuts)===columns(prior)&&loss>base*.76)continue
    if(loss<(result?best*.96:best)){
      best=loss
      result={cuts,cols:columns(cuts),gain:1-loss/base,split:true,fitted:true}
    }
  }
  const local=!rates&&!(time<r.prediction?.localNext)&&localFit(r,cfg,f)
  if(local&&(!result||local.gain>result.gain+.03))return local
  return result
}

// Compare the cost of the same view before and after a speculative
// change. A camera turn alone does not make the old grid cheaper.
const effort=d=>d.work.reduce((a,b)=>a+b,0)
function review(s,d,v,time){
  const t=s.trial
  if(time-t.time>9000||!near(t.pose,v,.99)||t.active!==d.active||
     !(d.cpu>0)||d.reason==='queue'){
    s.trial=null
    return
  }
  if(d.frames<t.frames+4)return
  const cost=d.cpu/t.cpu,work=effort(d)/t.work
  t.probes++
  // An increase in total occupied thread time can be worthwhile when
  // it actually shortens the critical path. Require repeated losses.
  if(cost>1.12||cost>1.015&&work>1.08)t.losses++
  if(t.losses>=3){
    s.trial=null
    return {cuts:t.cuts,cols:t.cols,rollback:true,gain:null}
  }
  if(t.probes>=5||t.probes-t.losses>=3)s.trial=null
}
// A migration changes the owner of the previous raw service sample.
// Invalidate outstanding votes and cost comparisons even during dwell
// or a rescue. Observe three more completed cameras and at least one
// smoothing interval before considering another speculative fit.
function changingOwners(r,cfg,time){
  const d=r.demand,s=r.prediction
  if(!s||!d)return false
  const moves=d.moves??0,changes=d.changes??0
  const a=s.assignment??={moves:0,changes:0,active:d.active}
  if(moves!==a.moves||changes!==a.changes||d.active!==a.active||
     r.parts.some(p=>p.handoff||p.encoderNode&&p.encoderNode!==p.node)){
    s.assignment={moves,changes,active:d.active,
      frames:d.frames+3,after:time+finite(cfg.elasticTau,235,0,500)}
    s.votes=0
    s.trial=null
    return true
  }
  return d.frames<a.frames||time<a.after
}
export function predictive(c,r,v,cfg,time){
  const o=cfg.cutBalance,d=r.demand,n=r.count
  if(o?.strategy==='predictive'&&o.settle===true&&changingOwners(r,cfg,time))return false
  if(o?.strategy!=='predictive'||(n!==12&&!(n===24&&o.wide))||r.guard||r.banks||r.flex||r.ports||r.shelter||
      cfg.regionFlow||cfg.regionLead||cfg.regionMosaic||cfg.regionWindows||cfg.regionLayout||
      v.w!==1920||v.h!==1080||!vec(v.forward)||r.cuts?.length!==n||
      r.cuts.some(s=>!s.w||s.atlas)||r.parts.length!==n||
      r.parts.some(s=>s.waiting||s.handoff||!s.node?.windows))return false
  const fresh=!r.prediction
  const s=r.prediction??={probes:0,changes:0,next:0,until:0,votes:0}
  const cold=fresh&&!d&&r.parts.every(p=>p.reset&&!p.encoderNode)
  const permitted=n===24?c.resizeTwentyFour:c.resizeTwelve
  if(!cold&&(!r.resize||!permitted||time<s.next||time<s.until||!d||d.frames<3||
      d.frame===s.frame||!Number.isSafeInteger(d.frame)))return false
  const previous=s.pose
  s.pose=pose(v)
  s.probes++
  s.frame=d?.frame
  s.next=time+finite(o.interval,160,50,2000)
  const cols=columns(r.cuts)
  if(!s.base)s.base=cols
  const limb=s.pose.limb=projectedLimb(v)
  const moved=previous&&!near(previous,v)
  if(!cold&&((moved&&!(o.orbit&&steadyLimb(previous,v,limb)))||d.reason==='link'||d.active<n*2/3||d.work.length!==n||
      d.work.some(x=>!Number.isFinite(x)||x<=0))){
    s.votes=0
    return false
  }
  const rates=!cold&&ownerRates(r,cfg,time)
  if(moved&&rates){s.votes=0;return false}
  let pick
  if(cold&&permitted)pick=seed(r,cfg,time,limb)
  if(o.verify&&s.trial){
    pick=review(s,d,v,time)
    if(!pick)return false
  }else if(time<s.fitNext)return false
  else if(limb&&!rates&&!pick&&(cols<n||!o.local||moved)){
    if(cols!==n)pick={cols:n,cuts:grid(n,cfg.regionPad,n),gain:null}
    else s.anchor=s.pose
  }else if(!cold){
    if(!o.verify&&cols!==s.base&&!near(s.anchor,v,.94))pick={cols:s.base,cuts:grid(s.base,cfg.regionPad,n),gain:null}
    else if(cols<n||rates||o.local){
      const choice=proposal(r,cfg,time,rates)
      if(choice?.gain>=finite(o.threshold,.15,.035,.60))pick=choice
    }
  }
  if(!pick){s.votes=0;return false}
  const stable=pick.split?s.split?.every((c,i)=>Math.abs(c.h-pick.cuts[i].h)<=80&&
    Math.abs(c.x-pick.cuts[i].x)<=64&&Math.abs(c.w-pick.cuts[i].w)<=48&&
    (!pick.local||Math.abs(c.y-pick.cuts[i].y)<=64&&r.parts[i].node.id===s.owners?.[i])):!s.split
  s.owners=pick.local?r.parts.map(p=>p.node.id):null
  s.split=pick.split?pick.cuts:null
  s.votes=pick.cols===s.target&&d?.rev===s.rev&&stable?s.votes+1:1
  s.target=pick.cols
  s.rev=d?.rev
  if(!cold&&!pick.rollback&&s.votes<finite(o.votes,2,1,6))return false
  if(!cold&&!pick.rollback&&cfg.feedback?.reference===true){
    const charge=resizeCharge(r,pick.cuts,cfg,time)
    if(charge){
      s.deferred=(s.deferred||0)+1
      s.lastCharge=charge
      s.votes=0
      return false
    }
  }
  s.trial=o.verify&&pick.gain!=null&&d?.cpu>0?{
    cuts:r.cuts,cols,time,pose:s.pose,cpu:d.cpu,work:effort(d),active:d.active,
    frames:d.frames,probes:0,losses:0
  }:null
  // Geometry is immutable for every admitted camera. Preserve unchanged
  // encoders and reset each changed reference before its next submission.
  for(let i=0;i<n;i++)if(!same(r.cuts[i],pick.cuts[i]))r.parts[i].reset=true
  r.cuts=pick.cuts
  if(d){d.work=[];d.rev++}
  r.previousLease=null
  s.anchor=s.pose
  s.predicted=pick.gain
  s.until=time+(pick.seed?200:finite(o.dwell,2200,500,30000))
  if(pick.fitted)s.fitNext=Math.max(s.until,time+7500)
  if(pick.local)s.localNext=Math.max(s.until,time+7500)
  if(pick.rollback){
    s.rollbacks=(s.rollbacks||0)+1
    s.until=Math.max(s.until,time+10000)
  }
  s.changes++
  s.votes=0
  return true
}
