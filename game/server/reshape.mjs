// Fit six independent picture regions to a coarse estimate of work.
// Geometry changes are infrequent keyframe operations. Never wait for a
// planner, an idle worker or a particular client credit to change them.
import {windows} from './windows.mjs'
import {integral,predict,balanced,belt,fixed,price,normalized} from './tile-cost.mjs'
const locked={flat:.27,step:32,depth:12,search:false,area:.14,cap:2.35,edge:0,regular:.04,gain:.11}
const normal=[-.28,.94,.20].map(v=>v/Math.hypot(-.28,.94,.20))
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const clip=(x,l,h)=>Math.max(l,Math.min(x,h))
const rect=s=>[s.x,s.y,s.w,s.h]
const equals=(a,b)=>a.every((v,i)=>v===b[i])
const match=(a,b)=>a.every((v,i)=>equals(v,b[i]))
// Use the measured orbit preset only near the physical co-orbit, looking
// in the prograde direction with the limb to the right of the camera.
export function orbitEligible(c){
  if(c.near!==1||c.mode!=='ring')return false
  const p=c.pos.map((v,i)=>v-c.bodies[1].pos[i])
  const h=dot(p,normal),d=dot(p,p)-h*h
  if(h<.000070||h>.28||Math.abs(d-625)>.02)return false
  const r=p.map((v,i)=>(v-h*normal[i])/25)
  const t=r.map((_,j)=>normal[(j+1)%3]*r[(j+2)%3]-normal[(j+2)%3]*r[(j+1)%3])
  const facing=(dot(c.forward,t)-dot(c.forward,r)*.601-dot(c.forward,normal)*.162)/Math.hypot(1,.601,.162)
  return facing>.996&&dot(c.up,normal)>.958
}
function decision(v,current,o){
  const coasting=o.belt!==false&&orbitEligible(v)
  if(coasting&&!o.generic)return {grid:belt,preferred:true,gain:1}
  if(o.orbitOnly)return {grid:fixed,preferred:true,gain:1}
  const grid=integral(predict(v))
  const policy={...locked,...o}
  const test=balanced(grid,policy,current)
  if(!Number.isFinite(test.gain))return {grid:fixed,gain:1}
  // Return to a regular grid when it is within a few percent of the
  // best cost. This avoids moving back and forth among similar grids.
  const baseline=price(fixed,normalized(grid,policy.flat),policy)
  if(test.best>baseline*.96)return {grid:fixed,gain:1-baseline/test.old}
  return {grid:test.rectangles,gain:test.gain}
}
export function repartition(c,r,v,cfg,now){
  const policy=cfg.partition
  if(!policy||r.count!==6||r.guard||r.flex||r.ports||r.shelter||!c.resizeRegions||
      v.w!==1920||v.h!==1080||!v.bodies?.[1]||cfg.regionLead||cfg.regionFlow||
      r.cuts.length!==6||!r.cuts.every(s=>s.w&&!s.atlas)||r.parts.some(s=>s.waiting))return false
  const s=r.shaping??={changes:0,probes:0,last:-Infinity,next:-Infinity,repeat:0,first:true}
  if(s.next>now)return false
  const period=clip(policy.interval??270,80,2400)
  const current=r.cuts.map(rect)
  s.next=now+period
  s.probes++
  const proposal=decision(v,current,policy)
  const {grid,gain}=proposal
  const cold=s.first
  s.first=false
  const returnToBase=match(grid,fixed)
  const moving=s.dir&&dot(v.forward,s.dir)<.965
  s.dir=v.forward.slice()
  s.predicted=gain
  if(match(grid,current)||gain<(returnToBase?.07:(policy.gain??locked.gain))){
    s.repeat=0
    return false
  }
  if(!cold){
    if(moving&&!proposal.preferred){s.repeat=0;return false}
    const wait=clip(policy.dwell??1750,250,18000)
    if(now-s.last<wait)return false
    const diff=s.previous?Math.max(...grid.map((v,i)=>Math.max(...v.map((e,j)=>Math.abs(e-s.previous[i][j]))))):Infinity
    s.repeat=diff<=128?s.repeat+1:1
    s.previous=grid
    if(!proposal.preferred&&s.repeat<(policy.votes??2))return false
    // Under shared congestion an encoder reset is usually more expensive
    // than a small compute win. Leave that decision to a later camera.
    if(!returnToBase&&!proposal.preferred&&r.demand?.reason==='link'&&gain<.35)return false
  }
  const cuts=windows(6,{regionWindows:grid,regionPad:cfg.regionPad})
  if(!cuts)return false
  for(let i=0;i<6;i++)if(!equals(rect(cuts[i]),current[i]))r.parts[i].reset=true
  // Frame tags, reference IDs and membership survive the handoff. Do not
  // interpret the cost of the old coordinates as work on the new ones.
  if(r.demand){r.demand.work=[];r.demand.rev++}
  r.cuts=cuts
  s.last=now
  s.next=now+clip(policy.dwell??1750,250,18000)
  s.repeat=0;s.changes++
  return true
}
