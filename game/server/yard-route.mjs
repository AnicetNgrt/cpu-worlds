// Departure from the wheel, service berths and carrier. Position is in
// station coordinates (metres), time is the same world clock as envelope.
import {envelope,convoyHull,localPoint,localOrbit,shipRadius,sub,dot,unit,scale,sum} from './habitat-orbit.mjs'
const length=a=>Math.hypot(...a)
const along=(a,d,k)=>sum(a,scale(d,k))
const clamp=x=>Math.max(0,Math.min(1,x))
const carrier=localOrbit(convoyHull.pos)
const axes=[[0,0,1],[0,0,-1],[0,1,0],[0,-1,0],[1,0,0],[-1,0,0]]
const rays=Array.from({length:72},(_,i)=>{
  const y=1-2*(i+.5)/72,r=Math.sqrt(1-y*y),a=i*2.39996323
  return [r*Math.cos(a),y,r*Math.sin(a)]
})
const zero=[0,0,0]
function incident(a,b,c,r){
  const q=sub(c,a),d=sub(b,a)
  return length(along(q,d,-clamp(dot(q,d)/Math.max(1e-8,dot(d,d)))))<r
}
function onward(q,goal){
  // The planet solver starts with a tangent from the gateway. Leave
  // room for the small change in bearing of that tangent as time passes.
  return !incident(q,goal,zero,Math.min(1930,length(goal)-2))&&
    !incident(q,goal,carrier,Math.min(1680,length(sub(goal,carrier))-2))
}
// The rim runs at 94 m/s. Charge its motion against the distance to
// each sampled obstacle so even the longest control frame is swept.
function visible(a,b,t,dt){
  const d=sub(b,a),speed=length(d)+110*dt
  for(let i=0,u=0;i<200;i++){
    const gap=envelope(along(a,d,u),t+u*dt)-shipRadius
    if(gap<.012)return false
    if(u>=1||gap>speed*(1-u))return true
    u=Math.min(1,u+.81*gap/speed)
  }
  return false
}
function point(a,u){
  const progress=u*u*(3-2*u)
  const distance=a.start*Math.expm1(a.span*progress)
  // A sliding load or rotating spoke can already be approaching at
  // the first sample. Match that speed before adding launch thrust.
  const bias=a.closing*a.duration*u*(1-u)**3
  return along(a.origin,a.direction,distance+bias)
}
function plan(origin,goal,time){
  const delta=sub(goal,origin)
  const aim=length(delta)>1e-6?unit(delta):unit(origin)
  const gap=envelope(origin,time)
  const grad=zero.map((_,k)=>{
    const step=[0,0,0];step[k]=.1
    return envelope(sum(origin,step),time)-envelope(sub(origin,step),time)
  })
  const normal=length(grad)>.001?unit(grad):unit(origin)
  let closing=0
  for(let i=1;i<=9;i++){
    const dt=i*.04
    closing=Math.max(closing,(gap-envelope(origin,time+dt))/dt)
  }
  const hemisphere=[normal,aim,unit(origin),unit(sub(origin,carrier)),...axes,...rays]
  const order=hemisphere.map(direction=>({direction,score:dot(direction,aim)+dot(direction,normal)*(gap<50?1.5:.66)}))
    .sort((a,b)=>b.score-a.score)
  let fallback=null
  for(const distance of [2480,4250,720,154])for(const {direction} of order){
    const toward=dot(direction,normal)
    if(toward<0&&gap<22)continue
    const end=along(origin,direction,distance)
    const open=onward(end,goal)
    if(!open&&(distance>900||fallback||envelope(end,time)<gap+60))continue
    const start=Math.min(distance*.37,Math.max(6,gap-shipRadius))
    const span=Math.log1p(distance/start)
    const duration=.46+.167*span+.11*Math.min(2,distance/1500)
    const leg={origin,direction,start,span,duration,closing:1.55*closing/Math.max(.45,toward),age:0,open}
    let clear=true
    const steps=Math.ceil(duration*10)
    const dt=duration/steps
    let a=origin
    for(let i=1;i<=steps;i++){
      const b=point(leg,i/steps)
      if(!visible(a,b,time+(i-1)*dt,dt)){clear=false;break}
      a=b
    }
    if(!clear)continue
    if(open)return leg
    fallback=leg
  }
  return fallback
}
export function leavingYard(p,order,body,target,time){
  const origin=localOrbit(p.pos),goal=localOrbit(target)
  const distance=length(sub(origin,carrier))
  if(length(origin)>5900||length(origin)>1400&&distance>1700&&onward(origin,goal))return false
  const exit=plan(origin,goal,time)
  if(!exit){p.mode='manual';p.plan=p.following=p.escort=null;return true}
  p.plan={body,yard:{...exit,order,goal}}
  p.following=p.escort=p.fleetOrder=null
  p.mode='approach'
  p.velocity=zero
  return true
}
export function leaveYard(p,dt){
  const yard=p.plan.yard
  yard.age=Math.min(yard.age+dt,yard.duration)
  const end=point(yard,yard.age/yard.duration)
  if(visible(localOrbit(p.pos),end,p.instrumentTime-dt,dt)){
    p.pos=localPoint(end)
    if(yard.age<yard.duration)return
    yard.done=yard.open
  }
  p.order=yard.order
}
