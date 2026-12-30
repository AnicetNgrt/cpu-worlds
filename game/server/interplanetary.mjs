// The orbit solver works in metres. Flight, collision and view packets work
// in megametres in a rotating chart. Never subtract two rounded interplanetary
// positions to recover a local street, formation or surface coordinate.
import {domain,position,directions,forward,inverse,reference,compact} from './ephemeris.mjs'
import {steerDebris} from './orbit-route.mjs'
import {skyClock} from './daylight.mjs'
export const travel=process.env.PERI_TRAVEL==='1'&&process.env.PERI_SOLAR==='1'
export const here=(p,id)=>p.sector==null||domain(id)===p.sector
const sectors=[0,1,3,4,5]
const mul=(a,s)=>[a[0]*s,a[1]*s,a[2]*s]
const add=(a,b)=>[a[0]+b[0],a[1]+b[1],a[2]+b[2]]
const sub=(a,b)=>[a[0]-b[0],a[1]-b[1],a[2]-b[2]]
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
const length=v=>Math.hypot(...v)
const unit=v=>mul(v,1/length(v))
const side=a=>unit(cross(a,Math.abs(a[1])>.85?[1,0,0]:[0,1,0]))
const clamp=t=>Math.max(0,Math.min(1,t))
const ss=u=>{const t=clamp(u);return t*t*(3-2*t)}
function arc(a,b,t){
  if(t<=0)return a
  if(t>=1)return b
  const axis=cross(a,b),l=length(axis),angle=Math.atan2(l,dot(a,b))*t
  return add(mul(a,Math.cos(angle)),mul(l>1e-14?cross(mul(axis,1/l),a):side(a),Math.sin(angle)))
}
function bodyAt(id,t,course){
  if(!course)return position(id,t)
  return course[id]??=position(id,t)
}
function chart(bodies,id,t,course){
  const {center,local}=bodyAt(id,t,course)
  const anchor=bodies[id].pos
  return {id,local,center,anchor,
    point:p=>add(center,forward(local,mul(sub(p,anchor),1e6))),
    relative:q=>add(anchor,mul(inverse(local,sub(q,center)),1e-6)),
    direction:d=>forward(local,d),axis:d=>inverse(local,d)}
}
export function cameraSpace(bodies,id,t){
  const origin=chart(bodies,id,t)
  const frames=[]
  const pose=sector=>frames[sector]??=chart(bodies,sector,t)
  const map=(point,other)=>origin.relative(pose(other).point(point))
  return {
    bodies:bodies.map(b=>id===domain(b.id)?b:{...b,pos:map(b.pos,domain(b.id))}),
    peer(q,other){
      if(other===id)return q
      const convert=v=>origin.axis(pose(other).direction(v))
      return {...q,pos:map(q.pos,other),forward:convert(q.forward),up:convert(q.up)}
    }
  }
}
// In free flight, switch charts only in empty space. A hysteresis zone
// prevents toggling near the moving Voronoi surface between two bodies.
export function reframe(p,bodies,time){
  if(p.sector==null||p.alt<(compact?29:1000)||p.plan||p.outer)return false
  const old=chart(bodies,p.sector,time),eye=old.point(p.pos)
  let next,best=length(sub(eye,old.center))*.9
  for(const id of sectors)if(id!==old.id){
    const c=chart(bodies,id,time),r=length(sub(eye,c.center))
    if(r<best){best=r;next=c}
  }
  if(!next)return false
  for(const key of ['forward','right','up','velocity','shutter','motion'])
    if(p[key]&&length(p[key]))p[key]=next.axis(old.direction(p[key]))
  p.sector=next.id
  p.pos=next.relative(eye)
  return true
}
// A named ground feature always remains at its surveyed coordinates.
// Unnamed orbital flybys may start at any longitude. Choose the visible
// day limb at estimated arrival, then keep flying through the night.
export function orbitBearing(body,bearing,time){
  const sun=directions(position(body.id,time))[0]
  const mu=body.id===1?.37:.56
  const projection=sub(bearing,mul(sun,dot(sun,bearing)))
  const tangent=length(projection)>1e-8?unit(projection):side(sun)
  return add(mul(sun,mu),mul(tangent,Math.sqrt(1-mu*mu)))
}
// A guided trip to a menu place (calm.mjs) passes other planets at this many radii, not close over their clouds, where they would fill the picture for an instant.
// The planet it starts beside limits that: never more than nine tenths of its own distance.
const WIDE=5,CAP=.9
export function launchLeg(p,bodies,binary,body,normal,radius){
  const from=p.sector,to=domain(body.id)
  const station=from===5
  const near=station&&length(sub(p.pos,binary.pos))<.2?binary:bodies[p.near]
  const delta=sub(p.pos,near.pos),r0=length(delta)
  const localStart={point:p.pos,center:near.pos,r:r0}
  const dest=body===binary?.082:to===5?body===bodies[5]?.12:9.6:Math.max(1.33*body.radius,(radius||0)*1.03)
  const end=add(body.pos,mul(normal,dest))
  const localEnd={point:end,center:body.pos,r:dest}
  return {from,to,localStart,localEnd,initial:p.forward,time:0,duration:station?6.7:5.8,...(p.calm?{wide:WIDE}:{})}
}
// Route in a common astronomical chart. A clear chord stays a chord.
// Every intercepted sphere adds its two exact tangents and an arc in
// the plane of the endpoints and its centre. Solve the geometry once
// at the middle epoch so small changes of spin cannot choose a new side.
// Endpoints and intervening bodies retain their own live ephemerides.
// Arc parameters travel with the pilot through planned gateway restarts.
function arcPoint({c,x,tangent,radius,left,sweep},f){
  const t=left+sweep*f
  return add(c,mul(add(mul(x,Math.cos(t)),mul(tangent,Math.sin(t))),radius))
}
function corridor(leg,bodies,time){
  const A=chart(bodies,leg.from,time), B=chart(bodies,leg.to,time)
  const start=A.point(leg.localStart.point), end=B.point(leg.localEnd.point)
  const center=Array.from({length:5},(_,i)=>position(i,time).center)
  const exclusion=center.map((c,id)=>{
    const r=bodies[id].radius*1e6
    // A cushion pays for curvature, weather and the satellite's drift
    // during the transition. A pilot starting below it is never lifted
    // instantaneously. Ring and cloud layers remain permeable.
    const extra=Math.min(.117*r,1.22e6)
    const ds=length(sub(c,start)),de=length(sub(c,end)),near=Math.min(r+extra,ds,de)
    return {c,id,r:leg.wide&&id!==domain(leg.from)&&id!==domain(leg.to)?Math.max(near,Math.min(leg.wide*r,CAP*ds,CAP*de)):near}
  })
  if(leg.swarm){
    // The pair is an obstacle on departure, even though its whole orbit
    // fits between two ordinary samples of an interplanetary crossing.
    const c=A.point(leg.localStart.center)
    center.push(c)
    exclusion.push({c,id:5,r:Math.min(19500,length(sub(c,start)))})
  }
  const knot=(point,id)=>({point,id})
  const pieces=[]
  function trace(a,b,avoid){
    const l=a.point,r=b.point,d=sub(r,l),span=length(d)
    if(span<1e-5)return
    let best,hit=1
    for(const planet of exclusion){
      if(avoid&(1<<planet.id))continue
      const t=dot(d,sub(planet.c,l))/(span*span)
      if(t<=0||t>=hit)continue
      if(length(sub(add(l,mul(d,t)),planet.c))<planet.r-.002){
        hit=t;best=planet
      }
    }
    if(!best){pieces.push({a,b,span});return}
    const {c,id,r:radius}=best
    const u=sub(l,c),v=sub(r,c),x=unit(u),y=unit(v)
    const dir=cross(x,y),axis=length(dir)>1e-8?unit(dir):side(x)
    const phase=Math.atan2(length(dir),dot(x,y))
    const left=Math.acos(clamp(radius/length(u)))
    const right=Math.acos(clamp(radius/length(v)))
    const sweep=Math.max(0,phase-left-right)
    const tangent=cross(axis,x)
    const arc={c,x,tangent,radius,left,sweep}
    const enter=knot(arcPoint(arc,0),id),exit=knot(arcPoint(arc,1),id)
    const mask=avoid|(1<<id)
    trace(a,enter,mask)
    if(sweep>1e-10)pieces.push({a:enter,b:exit,span:radius*sweep,arc})
    trace(exit,b,mask)
  }
  trace(knot(start,-1),knot(end,-2),0)
  const total=pieces.reduce((v,p)=>v+p.span,0)
  // Arc length is the position coordinate. Budget time to the region
  // near each endpoint, not to the irrelevant boundary between charts.
  // Time for each metre falls with distance and angular speed. This
  // is a single monotone map with no stop halfway through the trip.
  const stations=[]
  const ra=Math.max(6e4,Math.min(.11*total,leg.localStart.r*1e6))
  const rb=Math.max(6e4,Math.min(.11*total,leg.localEnd.r*1e6))
  const focus=B.point(leg.localEnd.center)
  let distance=0,clock=0,previous
  for(const p of pieces){
    const segments=Math.max(52,Math.ceil(254*p.span/total))
    const point=t=>p.arc?arcPoint(p.arc,t):add(p.a.point,mul(sub(p.b.point,p.a.point),t))
    p.start=distance
    for(let i=0;i<=segments;i++){
      const t=.5-.5*Math.cos(Math.PI*i/segments)
      const eye=point(t),where=distance+p.span*t,dir=unit(sub(focus,eye))
      if(i){
        const ds=where-previous.where,mid=where-ds*.5
        const turn=Math.atan2(length(cross(previous.dir,dir)),dot(previous.dir,dir))
        clock+=ds*(1.16/total+.44/(mid+ra)+.44/(total-mid+rb))+1.17*turn
      }
      previous={where,dir}
      if(i||!stations.length)stations.push({where,clock})
    }
    distance+=p.span
  }
  for(const q of stations)q.clock/=clock
  return {start,end,center,source:A.local,destination:B.local,stations,pieces,total}
}
function cruiseAt(leg,s,A,B,centers){
  const {center,source,destination,stations,pieces}=leg.route
  if(s<=0)return A.point(leg.localStart.point)
  if(s>=1||!pieces.length)return B.point(leg.localEnd.point)
  const t=ss(s)
  let i=0,j=stations.length-1
  while(j>i+1){
    const k=(i+j)>>1
    if(stations[k].clock<t)i=k
    else j=k
  }
  const a=stations[i],b=stations[j]
  const distance=a.where+(b.where-a.where)*(t-a.clock)/Math.max(1e-15,b.clock-a.clock)
  let p=pieces[0]
  for(const q of pieces){if(q.start>distance)break;p=q}
  const f=clamp((distance-p.start)/p.span)
  // An endpoint can itself be the last point of a tangent arc. Translation
  // alone leaves that point on the old meridian, then snaps the camera to
  // the rotating terminal on the next tick. Carry both ends of a local arc
  // and its joining lines in the same live axes, including Pelagos' moon.
  function carry(point,id){
    const sector=domain(id)
    if(leg.swarm&&id===5)return add(A.point(leg.localStart.center),A.direction(inverse(source,sub(point,center[id]))))
    if(sector===leg.from)return add(centers[id],A.direction(inverse(source,sub(point,center[id]))))
    if(sector===leg.to)return add(centers[id],B.direction(inverse(destination,sub(point,center[id]))))
    return add(point,sub(centers[id],center[id]))
  }
  function now(k){
    if(k.id===-1)return A.point(leg.localStart.point)
    if(k.id===-2)return B.point(leg.localEnd.point)
    return carry(k.point,k.id)
  }
  if(p.arc)return carry(arcPoint(p.arc,f),p.a.id)
  const u=now(p.a)
  return add(u,mul(sub(now(p.b),u),f))
}
// Predict the first seconds of the departure in the local inertial frame.
// Store only the displacement due to moving debris. The underlying course
// still follows the live stellar ephemeris on every tick.
function departure(leg,A,B,centers){
  const route=[],start=leg.localStart
  for(let i=0;i<=120;i++){
    const pos=A.relative(cruiseAt(leg,i/(60*leg.duration),A,B,centers))
    route.push({pos})
    if(length(sub(pos,start.center))>.112)break
  }
  const before=route.map(p=>p.pos)
  if(!steerDebris(route,leg.swarm,(route.length-1)/60,start.center))return []
  return route.map((p,i)=>mul(sub(p.pos,before[i]),1e6))
}
// Parallel transport the head frame through the shortest rotation.
// Projecting the old vertical onto a changed view can roll when a
// long render gap causes one large update near the pole.
function orient(p,frame,A,look){
  const axis=v=>p.sector===frame.id?v:frame.axis(A.direction(v))
  const before=axis(p.forward),up=axis(p.up),f=unit(frame.axis(look))
  const c=dot(before,f)
  const head=c>-.999999?sub(up,mul(add(before,f),dot(up,f)/(1+c))):up
  const sidewise=cross(head,f)
  p.right=length(sidewise)<1e-10?side(f):unit(sidewise)
  p.forward=f
  p.up=unit(cross(f,p.right))
}
// Pilots can share an ephemeris without sharing their routes. Each
// orbit and rotation is a pure function of solar time on these charts.
const snapshots=new Map()
function track(time){
  const epoch=skyClock.time(time)
  let row=snapshots.get(epoch)
  if(!row){
    if(snapshots.size>=192)snapshots.delete(snapshots.keys().next().value)
    snapshots.set(epoch,row=[])
  }
  return row
}
// A lane of its own between two worlds too: aside from the line of the trip, the same way for everybody on it.
const LANE=2000,OPEN=300000
function beside(leg,A,B,eye){
  const a=A.point(leg.localStart.point),b=B.point(leg.localEnd.point),d=unit(sub(b,a)),x=cross(d,[.36,.48,.8]),n=unit(length(x)>.1?x:cross(d,[.8,-.6,0]))
  const f=ss(Math.min(1,Math.min(length(sub(eye,a)),length(sub(eye,b)))/OPEN))
  return add(eye,mul(n,(leg.lane&1?1:-1)*Math.ceil(leg.lane/2)*LANE*f))
}
function crossing(leg,bodies,A,B,frame,s,time,elapsed,course){
  const centers=Array.from({length:5},(_,id)=>id===A.id?A.center:id===B.id?B.center:bodyAt(id,time,course).center)
  let eye=cruiseAt(leg,s,A,B,centers)
  if(leg.swarm){
    const trim=leg.trim??=departure(leg,A,B,centers)
    const i=Math.floor(elapsed*60)
    if(i+1<trim.length){
      const offset=add(trim[i],mul(sub(trim[i+1],trim[i]),elapsed*60-i))
      eye=add(eye,A.direction(offset))
    }
  }
  for(let id=0;id<centers.length;id++){
    const r=bodies[id].radius*1e6,d=sub(eye,centers[id]),radius=length(d)
    const room=Math.min(.046*r,417000)
    if(radius>=r+room*2)continue
    // Keep a continuous safety margin when two moving anchors change
    // the angle of the chord. The original departure is recovered even
    // when the pilot starts at ground level or below the cloud datum.
    const gap=(radius-r)/room
    const w=domain(id)===frame.id?ss(Math.min(s,1-s)*18):1
    const adjust=gap>0?.25*(2-gap)**2:1-gap
    eye=add(eye,mul(radius>1e-6?unit(d):reference[2],room*w*adjust))
  }
  return leg.lane?beside(leg,A,B,eye):eye
}

// Sample the approaching stretch of the true course in the elevator's chart.
// Only an actual hull intersection can create a diversion. Keep the forecast
// outside the transferable flight. A confirmed correction travels with it.
const sightings=new WeakMap()
// Do not introduce lateral velocity or acceleration at either join.
function bow(u){
  const t=clamp(u)
  return t*t*t*(10+t*(6*t-15))
}
function approach(leg,bodies,start,protect,dt){
  const first=leg.from===0?0:leg.duration*.5,last=first+leg.duration*.5
  const n=Math.ceil((last-first)*90),scale=n/(last-first)
  const now=clamp((leg.time-first)/(last-first))*n
  const begin=Math.max(0,Math.floor(now)-1)
  let sample=sightings.get(leg)
  if(!sample||sample.revision!==skyClock.revision||Math.abs(sample.start-start)>.002){
    sample={start,revision:skyClock.revision,from:begin,next:begin,points:[]}
    sightings.set(leg,sample)
  }
  const {points}=sample
  function predict(i){
    if(points[i])return points[i]
    const t=first+i/scale,time=sample.start+t
    const course=track(time)
    const A=chart(bodies,leg.from,time,course),B=chart(bodies,leg.to,time,course)
    const frame=leg.from===0?A:B
    return points[i]=protect.local(frame.relative(crossing(leg,bodies,A,B,frame,t/leg.duration,time,t,course)))
  }
  // Start close, then extend the forecast by a few samples per step.
  const reach=leg.from===0?18:12
  const end=Math.min(n,Math.max(begin+reach,Math.min(begin+46,sample.next+2)))
  while(sample.next<=end){
    const i=sample.next++,b=predict(i)
    if(i<=sample.from||!protect.hit(predict(i-1),b,12))continue
    // Start the curve at the last confirmed sample or later. Backdating
    // it one or two steps gives a short control update a sideways impulse.
    const origin=Math.max(begin,Math.min(i-2,Math.ceil(now-dt*scale-1e-8)))
    for(let edge=Math.min(n,i+30);;edge=Math.min(n,edge+24)){
      const route=[]
      for(let j=origin;j<=edge;j++)route.push({pos:predict(j)})
      const transfer={ease:bow}
      if(protect.trim(route,v=>v,v=>v,transfer)){
        sample.next=edge+1
        return {first:first+origin/scale,last:first+edge/scale,
          rise:transfer.rise/scale,fall:transfer.fall/scale,side:transfer.side}
      }
      if(edge===n)break
    }
  }
}

export function sail(p,bodies,leg,dt,time,protect){
  const course=protect?track(time):null
  const A=chart(bodies,leg.from,time,course),B=chart(bodies,leg.to,time,course)
  if(!leg.route)leg.route=corridor(leg,bodies,time+leg.duration*.5-dt)
  const s=clamp((leg.time+=dt)/leg.duration)
  const frame=s<.5?A:B
  let eye=crossing(leg,bodies,A,B,frame,s,time,leg.time,course)
  if(protect&&frame.id===0){
    let shift=leg.passage
    if(!shift||leg.time>=shift.last){
      shift=approach(leg,bodies,time-leg.time,protect,dt)
      if(shift)leg.passage=shift
      else if(leg.passage)delete leg.passage
    }
    if(shift){
      const side=mul(shift.side,bow(Math.min((leg.time-shift.first)/shift.rise,(shift.last-leg.time)/shift.fall)))
      eye=add(eye,frame.direction(protect.vector(side)))
    }
  }
  const next=frame.relative(eye)
  const rel=frame.id===p.sector?p.pos:frame.relative(A.point(p.pos))
  const velocity=mul(sub(next,rel),1/Math.max(1e-7,dt))
  const focus=B.point(leg.localEnd.center)
  const toGoal=unit(sub(focus,eye))
  if(!leg.turn){
    const start=A.direction(leg.initial),axis=cross(start,toGoal)
    leg.turn={start,target:toGoal,axis:length(axis)>1e-9?unit(axis):side(start)}
  }
  const {start,target}=leg.turn
  const angle=Math.atan2(length(cross(start,target)),dot(start,target))
  const phase=ss(s/Math.min(.444,.175+.083*angle)),swing=angle*phase
  const forward=add(mul(start,Math.cos(swing)),mul(cross(leg.turn.axis,start),Math.sin(swing)))
  // Transport the full great-circle turn by the smaller motion of
  // the target itself. Interpolating a second time toward the destination
  // multiplied the turn rate and could exceed 185 degrees per second.
  const bias=cross(target,toGoal)
  const correction=length(bias)
  let look=forward
  if(phase===1)look=toGoal
  else if(correction>1e-10){
    const axis=mul(bias,1/correction)
    const v=Math.atan2(correction,dot(target,toGoal))*phase
    look=add(add(mul(forward,Math.cos(v)),mul(cross(axis,forward),Math.sin(v))),
             mul(axis,dot(axis,forward)*(1-Math.cos(v))))
  }
  orient(p,frame,A,look)
  p.pos=next
  p.sector=frame.id
  p.motion=velocity
  p.shutter=mul(velocity,1e6)
  p.speed=length(velocity)
  return s>=1
}
