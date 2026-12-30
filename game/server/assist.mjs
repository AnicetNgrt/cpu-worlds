// Velocity guidance in the camera chart. Public positions and velocities
// are Mm and Mm/s. Hull projections and cable coordinates use metres.
import {here} from './interplanetary.mjs'
import {streetCourse} from './habitat.mjs'
import {localCourse} from './municipal.mjs'
import {civGuard} from './civ-course.mjs'
import {yardCourse} from './habitat-orbit.mjs'
import {hasTowns,nearestTown,town} from './settlements.mjs'
import * as tether from './tether.mjs'

const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const mul=(a,k)=>[a[0]*k,a[1]*k,a[2]*k]
const add=(a,b,k=1)=>[a[0]+b[0]*k,a[1]+b[1]*k,a[2]+b[2]*k]
const length=a=>Math.sqrt(dot(a,a))
const unit=a=>mul(a,1/Math.max(1e-14,length(a)))
const smooth=t=>t<=0?0:t>=1?1:t*t*(3-2*t)
const zero=[0,0,0]

// A half-space in velocity space. The smoothed knee preserves both
// tangential components, and a pilot can still creep up to a surface.
function brake(v,n,allow){
  const closing=-dot(v,n)
  if(closing<=.78*allow)return v
  const shoulder=.22*allow
  const bound=allow-shoulder*Math.exp((.78*allow-closing)/Math.max(1e-14,shoulder))
  return add(v,n,closing-bound)
}

// Predict both the requested line and the residual momentum. An unrelated
// moon behind the pilot or a world whose limb will be missed never brakes
// the flight. Near the ground constrain the sink rate only, so a shallow
// pass can continue at speed even when the camera pitches down.
function approachWorld(p,bodies,v,coefficient,crawl){
  for(const body of bodies){
    if(!body.descent||!here(p,body.id))continue
    const rel=add(p.pos,body.pos,-1)
    if(dot(rel,v)>=0)continue
    const r=length(rel)
    const gap=Math.max(0,body.id===p.near?p.agl-(body.id===1?.003:1.85e-6):r-body.radius-.0178)
    const speed=length(v)
    if(speed<=.78*coefficient*gap)continue
    const n=mul(rel,1/r),cos=-dot(n,v)/speed
    const h=gap*(2*r-gap)
    const discriminant=(r*cos)**2-h
    if(discriminant<=0)continue
    // Rationalized root remains accurate within centimetres of a planet.
    const distance=h/(r*cos+Math.sqrt(discriminant))
    const floor=body.id===1?Math.max(.00082,crawl):crawl
    const allowance=floor+coefficient*distance
    const mode=smooth((gap-.00015)/.045)*smooth((cos-.22)/.42)
    const slide=brake(v,n,floor+coefficient*gap)
    if(mode===0)v=slide
    else{
      const straight=brake(v,mul(v,-1/speed),allowance)
      v=add(mul(slide,1-mode),straight,mode)
    }
  }
  return v
}

function forecast(course,target,p,fast){
  if(!course?.predict)return target
  function stop(v,n,limit,gap){
    const along=brake(v,n,limit)
    if(!course.municipal)return along
    // Straight descents should not drift down a gently crowned road.
    // As incidence moves off normal, restore intentional sliding.
    const closing=-dot(v,n),facing=closing/Math.max(1.e-15,length(v))
    if(facing<=.983)return along
    const straight=mul(v,Math.min(1,limit/closing))
    const contact=mul(n,-Math.min(closing,limit))
    const press=add(straight,add(contact,straight,-1),smooth((.064-gap)/.048))
    return add(along,add(press,along,-1),smooth((facing-.983)/.016))
  }
  // Probe at least a second ahead. The sweep still has the last word
  // for a sudden turn into a nearby support or a moving dock arm.
  const speed=length(target),incoming=length(p.velocity)
  const consider=v=>{
    const magnitude=length(v)
    if(magnitude<1e-10)return
    const dir=mul(v,1/magnitude)
    const wanted=1e6*Math.max(speed,incoming)
    const horizon=Math.min(15000,Math.max(12,1.45*wanted))
    const hit=course.predict(dir,horizon,wanted)
    if(!hit)return
    const {normal,distance}=hit
    const gap=Math.max(0,-distance*dot(dir,normal))
    const limit=((.5+fast*1.6)+gap*(1.12+fast*1.37))*1e-6
    target=stop(target,normal,limit,gap)
    p.velocity=stop(p.velocity,normal,1.48*limit,gap)
  }
  consider(target)
  if(incoming>1e-9&&dot(target,p.velocity)<.97*length(target)*incoming)consider(p.velocity)
  return target
}

// The procedural survey contains the central street datum and its two
// axes. It does not expose individual tower footprints. Dampen a shallow
// drift out of the surveyed lanes. Turning or strafing across releases it.
const crossings=new WeakMap()
function intersection(p,target,boost){
  if(p.agl>.002||!hasTowns(p.near))return target
  let c=crossings.get(p)
  if(!c||c.body!==p.near||length(add(c.from,p.pos,-1))>.0005){
    const site=town(nearestTown(p.near,p.pos))
    if(!site)return target
    const n=site.up,v=add(site.aim,site.eye,-1)
    const x=unit(add(v,n,-dot(v,n)))
    const z=[n[1]*x[2]-n[2]*x[1],n[2]*x[0]-n[0]*x[2],n[0]*x[1]-n[1]*x[0]]
    c={body:p.near,from:p.pos,eye:site.eye,n,x,z}
    crossings.set(p,c)
  }
  const d=mul(add(p.pos,c.eye,-1),1e6)
  if(dot(d,d)>320**2)return target
  const x=dot(d,c.x),z=dot(d,c.z),y=96+dot(d,c.n)
  const weight=smooth((135-Math.abs(x))/36)*smooth((66-Math.abs(z))/20)*smooth((320-y)/172)*smooth((y+5)/7)
  if(!weight)return target
  const trim=(v,n,limit,w)=>add(mul(v,1-w),brake(v,n,limit),w)
  const sink=(.72+boost*1.6+Math.max(0,y-3.5)*(.92+1.4*boost))*1e-6
  target=trim(target,c.n,sink,weight)
  p.velocity=trim(p.velocity,c.n,1.45*sink,weight)
  const u=dot(target,c.x),v=dot(target,c.z),street=Math.abs(u)>Math.abs(v)
  const across=street?v:u,side=street?z:x
  const lane=weight*smooth((7-Math.abs(side))/3)*
    smooth((.37-Math.abs(across)/Math.max(1e-14,Math.hypot(u,v)))/.19)
  if(!lane)return target
  const sign=across<0?-1:1
  const n=mul(street?c.z:c.x,-sign)
  const slip=(.16+1.17*Math.max(0,3.8-side*sign))*1e-6
  p.velocity=trim(p.velocity,n,1.43*slip,lane)
  return trim(target,n,slip,lane)
}

// A cable is a slender moving line, not a series of concentric speed
// limits. Follow its bend when climbing, leave the parallel axis open
// and brake only closing motion against the wire or the approaching dock.
function cable(p,target,held,boost,gain){
  if(!tether.active(p))return target
  const [x,y,z]=tether.toLocal(p.pos),span=tether.span
  if(x*x+z*z>40000**2||y< -3400||y>span+3400)return target
  const line=tether.trunk?null:tether.line(p.instrumentTime)
  const at=s=>line?.on(Math.min(span,Math.max(0,s)))??zero
  const foot=at(y),dx=x-foot[0],dz=z-foot[2]
  const radius=Math.hypot(dx,dz)
  const n=radius>1e-6?unit(add(mul(tether.x,dx),tether.z,dz)):tether.x
  const axis=tether.up,axial=dot(target,axis),side=add(target,axis,-axial)
  const magnitude=Math.max(1e-14,length(target))
  const edge=Math.min(y,span-y),pad=tether.lineOnly?18:55+145*smooth((500-edge)/500)
  const fast=1+3.8*boost,scale=gain*fast*1e-6
  const dock=Math.max(0,Math.abs(edge)-12)
  const lateralScale=Math.min(46+1.22*radius,14+1.28*dock+1.1*Math.max(0,radius-31500))
  const climbScale=(84+1.3*radius)*Math.exp(Math.min(12,1.55*held))
  const sign=axial<0?-1:1
  const available=Math.max(0,sign<0?y:span-y)
  const arrival=(5+available*(1.06+1.4*boost))*1e-6
  const climb=sign*Math.min(Math.abs(axial)*Math.min(1,climbScale*scale/magnitude),arrival)
  const lateral=mul(side,Math.min(1,lateralScale*scale/magnitude))
  const closing=dot(p.velocity,axis)
  const room=Math.max(0,closing<0?y:span-y)
  p.velocity=brake(p.velocity,mul(axis,closing<0?1:-1),(8+room*(1.45+1.77*boost))*1e-6)
  // Keep the conservative pad for a tap or an axial pass. A sustained
  // lateral approach can use the space up to the nearest actual tower,
  // service gallery or track, then settle to the same inspection speed.
  const toward=Math.max(0,-dot(lateral,n))
  const active=smooth((held-.27)/.64)*smooth(toward/3e-6)
  const station=Math.min(Math.abs(y),Math.abs(y-span))
  const support=32+3072*Math.round((y-32)/3072)
  const gate=support>116&&support<span-116?Math.abs(y-support):Infinity
  const obstacle=tether.lineOnly?17:18+16*smooth((128-station)/28)+28*smooth((42-gate)/18)
  const nose=Math.max(0,radius-obstacle)
  const closingRoom=Math.max(Math.max(0,radius-pad)*(1.26+boost),active*nose*(.48+.85*boost))
  const limit=(1.1+2*boost+closingRoom)*1e-6
  // A direct approach must stay on the pilot's chosen sightline.
  // Removing just the radial projection near one track could deflect
  // a side-on approach into a fast slingshot around the other track.
  function approach(v,allow){
    const inward=-dot(v,n)
    if(inward<=.78*allow)return v
    const side=add(v,axis,-dot(v,axis))
    const weight=smooth((inward/Math.max(1e-14,length(side))-.13)/.31)
    const slide=brake(v,n,allow)
    const ratio=-dot(slide,n)/inward
    const straight=add(v,side,ratio-1)
    return add(mul(slide,1-weight),straight,weight)
  }
  let steering=approach(lateral,limit)
  p.velocity=approach(p.velocity,limit*1.52)
  if(Math.abs(climb)>1e-8){
    const sample=sign*Math.min(6000,Math.max(4,Math.abs(climb)*1.5e5))
    const next=at(y+sample)
    const correction=add(mul(tether.x,next[0]-foot[0]),tether.z,next[2]-foot[2])
    steering=add(steering,correction,climb/sample)
    if(radius<pad&&dot(lateral,n)>=-1e-6){
      const offset=Math.min(.46*Math.abs(climb),(pad-radius)*1.8e-6)
      steering=add(steering,n,offset)
    }
  }
  const guided=add(steering,axis,climb)
  const blend=smooth((40000-radius)/6000)*smooth((3400+edge)/3000)
  return add(mul(target,1-blend),guided,blend)
}

// PERI_CIV_DECK_PACE: height that counts for somebody over a drawn floor (flight.mjs sets it; empty without the switch)
export const floors=new WeakMap()

export function drive(p,bodies,dir,requested,fast,down,dt){
  if(dot(dir,dir)<.5)return {target:civGuard?civGuard(p,bodies,0,zero,dt):zero,rate:13.6}
  const held=p.thrustTime+.5*dt
  const boost=fast?smooth((p.boostTime+.5*dt)/.42):0
  const assist=p.autoLevel!==false
  let course
  if(assist){
    if(p.near===5&&p.alt<.36)course=yardCourse(p,requested)
    else course=streetCourse(p,requested,down)??localCourse(p,requested,down)
  }
  const world=bodies[p.near]
  const terrain=assist&&(!course||course.municipal)&&world?.descent==='ground'
  const climb=terrain?dot(dir,unit(add(p.pos,world.pos,-1))):0
  let speed=course?.speed??requested
  // Flying off a ledge must not suddenly multiply the throttle. On a
  // held input let its range open continuously as clearance increases.
  // Climbing out can still traverse many scales. Brake without delay.
  if(terrain&&p.thrustTime>0&&p.thrustScale>0){
    const rise=1.05+2.7*smooth((climb-.08)/.61)
    speed=Math.min(speed,p.thrustScale*Math.exp(dt*rise))
  }
  p.thrustScale=terrain?speed:0
  // A tap moves immediately at a small fraction of cruise. A sustained
  // command opens the throttle smoothly. Releasing thrust brakes faster.
  const rise=.28+.38*smooth(speed/.10)
  const gain=.18+.82*smooth(held/rise)
  let target=mul(dir,speed*gain*(1+3.8*boost))
  if(assist){
    // Let sustained lateral flight open up on a clear course. Short
    // moves, foot travel and steep descents retain their fine range.
    const cruise=smooth((held-.3)/1.03)
    if(cruise&&!p.foot){
      if(course?.predict)target=mul(target,1+.21*cruise)
      else if(terrain&&p.agl<.55){
        const level=1-smooth((Math.abs(climb)-.055)/.32)
        const clear=smooth((Math.min(p.agl,floors.get(p)??Infinity)-4e-6)/110e-6)*(1-smooth((p.agl-.09)/.46))
        target=mul(target,1+.57*cruise*level*clear)
      }
    }
    if(!course)target=intersection(p,target,boost)
    target=cable(p,target,held,boost,gain)
    target=forecast(course,target,p,boost)
    // A held boost is still faster on approach, but the sink rate is
    // tied to the remaining range. Leave time to react to the visible
    // change in scale, including the integration lag in the thrust loop.
    const approach=world?.descent==='ground'
    const k=.88+boost*(approach ? .82+.22*smooth(p.agl/.22) : 6.7)
    const crawl=(2.6+boost*(approach?2.9:13.4))*1e-6
    target=approachWorld(p,bodies,target,k,crawl)
    p.velocity=approachWorld(p,bodies,p.velocity,k*1.46,1.4*crawl)
    if(civGuard)target=civGuard(p,bodies,boost,target,dt)
  }
  const forward=dot(p.velocity,target)
  const reverse=assist&&forward<-.32*length(target)*length(p.velocity)
  return {target,rate:reverse?21.5:forward<dot(p.velocity,p.velocity)?10.4:5.7}
}
