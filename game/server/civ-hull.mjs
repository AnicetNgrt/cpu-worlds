// Static-map hull contact, after all inertial and support motion. Chart
// samples are in metres from the host body, in its rotating frame.
import {civAt,civCities,civMovedOut} from './civ-course.mjs'
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const add=(a,b,t=1)=>[a[0]+b[0]*t,a[1]+b[1]*t,a[2]+b[2]*t]
const mul=(a,t)=>[a[0]*t,a[1]*t,a[2]*t]
const length=a=>Math.sqrt(dot(a,a))
const FLYER=.652
const ceilings=process.env.PERI_CIV_CEILING==='1'
const charts=process.env.PERI_CIV_HULL==='1'?civCities():[]
// PERI_CIV_HULL_SLIP=1: beside a face that leans out, a whole step was refused because the hull ended a few hundredths of a
// millimetre too close to it. A ship held inside the ground there was never lifted out. Now it is set off that face instead.
const slips=process.env.PERI_CIV_HULL_SLIP==='1'
// The size with which he was let in: the smallest ball he has had here, kept until he stands in the open. Whoever never had less room than his own ball is not in this list.
const slim=new WeakMap(),SLIM=.05,OPEN=1
function size_(map,p,start,gap){
  let had=slim.get(p);if(had&&Math.hypot(start[0]-had.at[0],start[1]-had.at[1],start[2]-had.at[2])>1){slim.delete(p);had=undefined}      // put somewhere else: his own size again
  if(had)had.at=start;const old=had?.map===map?had.r:FLYER
  if(gap===undefined){if(!had)return FLYER;gap=map.nearest(start,OPEN)?.gap??OPEN}      // the look above ends just beyond the ball
  if(gap>=OPEN){if(had)slim.delete(p);return FLYER}
  const r=Math.max(SLIM,Math.min(old,gap))
  if(r<FLYER-.0005)slim.set(p,{map,r,at:start});return r<FLYER-.0005?r:FLYER
}
function sweep(map,start,course,span,p){
  const clearance=map.nearest(start,Math.min(3,span+FLYER+.03))
  // A saved position may already lie in newly commissioned geometry.
  // Keep the old escape there. In free space, also sweep an upward
  // launch under low beams with the largest sphere that initially fits.
  if(clearance&&(clearance.gap<.002||
      (!ceilings&&clearance.gap<.65-.00001&&p.keys?.has('Space'))))return null
  let radius=Math.min(size_(map,p,start,clearance?.gap),(clearance?.gap??2)-.0000002)
  if(radius<.001)radius=.001
  if(!clearance&&span+FLYER<2.99)return null
  const d=mul(course,1/span)
  const scene=map.course(start,{hull:[[0,0,0,radius]],margin:0})
  let cast=scene.predict(d,span+.003,1)
  if(ceilings&&radius<FLYER&&(!cast||cast.distance>=span+.002)){
    // The full initial sphere can be tangent at its origin. A second,
    // smaller sphere cannot start on that same face.
    const narrow=map.course(start,{hull:[[0,0,0,radius*.5]],margin:0})
    const hit=narrow.predict(d,span+.002,1)
    if(hit&&hit.distance<span+.002)cast=hit
  }
  if(!cast||cast.distance>=span+.002){
    // At a nearly tangent start the query may ignore its own face.
    // The final sample must still fit, even on a rounded trim edge.
    const end=map.nearest(add(start,course),radius+.001)
    if(!end||end.gap>=radius-.000001)return null
    let lo=0,hi=1,normal=end.normal
    for(let i=0;i<24&&(hi-lo)*span>.00015;i++){
      const m=(lo+hi)*.5
      const h=map.nearest(add(start,course,m),radius+.001)
      if(!h||h.gap>=radius)lo=m
      else {hi=m;normal=h.normal}
    }
    cast={distance:lo*span,normal}
  }
  return {map,scene,radius,cast}
}

// Solid walking decks must carry the eye even with automatic steering
// disabled. Ask the same signed chart used by sweep for the load face.
// The complete lifted chord is still subject to the hull and peer tests.
const boards=process.env.PERI_CIV_BOARD==='1'
function planted(p,from,b,start,motion,dt){
  if(!boards||b.id!==4||length(motion)>4)return motion
  const to=add(start,motion),map=civAt(b.id,to)
  if(!map?.deck||length(add(to,map.middle,-1))>map.radius+3)return motion
  const up=mul(to,1/length(to)),down=mul(up,-1),r=.012
  const cap=3.55*dt
  const support=point=>{
    const foot=map.course(point,{hull:[[0,0,0,r]],margin:0}).predict(down,2.14,1)
    return foot&&dot(foot.normal,up)>.74?foot.distance+r:3
  }
  let gap=support(to)
  const h=dot(motion,up),side=add(motion,up,-h),reach=length(side)
  if(reach>1e-5&&gap<2.10){
    // A boot can land on the next tread before its centre crosses
    // the riser. Limit the ascent to one plausible step at a time.
    const facing=mul(side,1/reach),ledge=point=>{
      const g=support(point)
      const close=support(add(point,facing,.16))
      return close<g&&close>g-.44 ? .73*close+.27*g:g
    }
    const ahead=ledge(to)
    gap=ahead
    if(ahead<1.76&&reach>1.93*dt){
      const on=support(start)
      if((on<2.22&&on+h-ahead>.072)||ahead<1.67){
        const travel=1.93*dt
        motion=add(mul(facing,travel),up,h)
        const v=dot(p.velocity,facing)
        if(v>1.93e-6)p.velocity=add(p.velocity,facing,1.93e-6-v)
        gap=ledge(add(start,motion))
        p.pos=add(from,motion,1e-6)
      }
    }
  }
  if(gap<.15||gap>=1.85)return motion
  const rise=Math.min(1.85-gap,Math.max(0,cap-h))
  if(rise<=1e-7)return motion
  const lifted=add(motion,up,rise)
  p.pos=add(from,lifted,1e-6)
  const v=dot(p.velocity,up)
  if(v<0)p.velocity=add(p.velocity,up,-v)
  return lifted
}
function crossed(p,from,b,dt){
  if(p.mode!=='manual'||p.plan||p.ride||p.passenger||p.platform||p.outer||p.pos===from)return
  if(civMovedOut(p))return true                                         // on his way out of solid matter: nothing drawn holds him, other people still do
  const start=mul(add(from,b.pos,-1),1e6)
  const motion=planted(p,from,b,start,mul(add(p.pos,from,-1),1e6),dt),span=length(motion)
  if(span<1e-8)return
  let best,relevant=false
  for(const record of charts){
    if(record.body!==b.id)continue
    const t=Math.max(0,Math.min(1,dot(add(record.origin,start,-1),motion)/(span*span)))
    const map=civAt(b.id,add(start,motion,t))
    if(!map)continue
    const a=add(map.middle,start,-1)
    if(length(a)>map.radius+span+180)continue
    relevant=true
    if(length(a)>map.radius+span+3)continue
    const s=sweep(map,start,motion,span,p)
    if(s&&(!best||s.cast.distance<best.cast.distance))best=s
  }
  if(!best)return relevant
  // Stop before the face. Keep tangential motion only to the extent
  // that its straight, rendered chord also clears every intervening rib.
  const {map,scene,cast,radius}=best
  const n=cast.normal,t=Math.max(0,cast.distance-.002)/span
  let step=mul(motion,t)
  const into=dot(n,motion)
  const side=add(motion,n,-into)
  const drift=length(side)
  if(into<0&&drift>.0005&&-into<span*.985){
    let f=(1-t)*Math.min(1,1.3/drift)
    for(let i=0;i<3;i++,f*=.35){
      const q=add(step,side,f),l=length(q)
      const blocker=scene.predict(mul(q,1/l),l+.002,1)
      if(!blocker||blocker.distance>l+.001){
        step=q
        break
      }
    }
  }
  const end=map.nearest(add(start,step),radius+.001)
  if(end&&end.gap<radius-.0000002){
    let clear
    if(slips&&end.gap>radius-.01){
      const q=add(step,end.normal,radius-end.gap+.0005),l=length(q)
      const blocker=l>1e-6?scene.predict(mul(q,1/l),l+.002,1):null
      const last=map.nearest(add(start,q),radius+.001)
      if((!blocker||blocker.distance>=l)&&(!last||last.gap>=radius-.0000002))clear=q
    }
    step=clear??[0,0,0]
  }
  p.pos=add(from,step,1e-6)
  const v=dot(p.velocity,n)
  if(v<0)p.velocity=add(p.velocity,n,-v)
  const h=length(step)
  if(h<.00001)p.velocity=[0,0,0]
  else{
    // Do not bank the speed of rejected motion to be released beyond an edge.
    const pace=length(p.velocity)
    const allowed=(1.1*h/dt+.35)*1e-6
    if(pace>allowed)p.velocity=mul(p.velocity,allowed/pace)
  }
  return true
}
export const guardHull=charts.length?crossed:null
