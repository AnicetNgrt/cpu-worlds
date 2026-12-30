// Passenger approaches and last-mile views in the destination's chart.
// Public points are in Mm. All timing, route lengths and offsets use metres.
const minus=(p,q)=>p.map((x,i)=>x-q[i])
const add=(p,v,w)=>p.map((x,i)=>x+w*v[i])
const mul=(v,w)=>v.map(x=>x*w)
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const norm=a=>Math.hypot(...a)
const unit=(v,f)=>norm(v)>1e-12?mul(v,1/norm(v)):f
const bound=x=>Math.max(0,Math.min(1,x))
const ease=x=>{x=bound(x);return x*x*x*(10+x*(6*x-15))}
// A fixed ramp time bounds angular acceleration for short turns as well
// as wide sweeps. The integral of each smooth ramp is half its duration.
const ramp=.33,panRate=2.38
const panTime=angle=>ramp+Math.max(ramp,angle/panRate)
function pan(t,duration){
    if(t<=0||t>=1)return bound(t)
    if(t>.5)return 1-pan(1-t,duration)
    const r=ramp/duration
    if(t>=r)return (t-.5*r)/(1-r)
    const u=t/r
    return r*u*u*u*(1-.5*u)/(1-r)
}
const mix=(p,q,t)=>t>=1?q:t<=0?p:add(p,minus(q,p),t)
const cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
function level(forward,n,fallback){
    const safe=unit(cross(forward,cross(fallback,forward)),
        unit(cross(forward,Math.abs(forward[0])<.8?[1,0,0]:[0,0,1])))
    return unit(cross(forward,cross(n,forward)),safe)
}
const turn=(x,y,n)=>Math.atan2(dot(n,cross(x,y)),dot(x,y))
const pitch=(d,n)=>Math.atan2(dot(d,n),norm(cross(n,d)))
const spin=(d,n,a)=>add(add(mul(d,Math.cos(a)),cross(n,d),Math.sin(a)),n,dot(d,n)*(1-Math.cos(a)))
const across=(d,n,fallback)=>unit(cross(n,cross(d,n)),fallback)

// Reject an obstructed planetary chord before leaving the long-range
// planner. Endpoints in ports sit close to their respective sea levels.
export function clearChord(start,finish,bodies){
    const v=minus(finish,start)
    for(const i of [0,2]){
        const b=bodies[i],a=minus(start,b.pos),z=minus(finish,b.pos)
        const entry=-dot(a,v)/Math.max(1.e-24,dot(v,v))
        if(entry<=0||entry>=1)continue
        const safe=Math.min(norm(a),norm(z),b.radius+.026)
        if(norm(add(a,v,entry))<safe-.0003)return false
    }
    return true
}
// A single smooth clock, even at the midpoint. A log ratio of distances
// to both endpoints gives a finite close-up speed at each end. Quintic
// easing in that coordinate has zero velocity and acceleration at rest.
function fraction(t,h,denominator){
    if(t<=0||t>=1)return bound(t)
    const v=ease(t)
    return h<1e-5?v:.5+.5*Math.tanh(h*(2*v-1))/denominator
}
export function progress(t,range,near){
    const h=.5*Math.asinh(range/(2*near))
    return fraction(t,h,Math.tanh(h))
}
// A reservation samples one trajectory many times at a common scale.
export function trajectory(range,near){
    const h=.5*Math.asinh(range/(2*near)),denominator=Math.tanh(h)
    return t=>fraction(t,h,denominator)
}
export function approach(start,pose,range=1.e6*norm(minus(pose.eye,start.pos))){
    const local=range<78000
    const near=local?Math.min(180,Math.max(6,range*.067)):Math.min(32000,Math.max(160,range*.003))
    const n=pose.up
    // Solve azimuth once, before the flight. In particular, a vertical
    // cable has no preferred azimuth and must never acquire one from
    // millimetres of lateral solver movement. Resolve it from the head.
    const forward=unit(minus(pose.aim,pose.eye),start.forward)
    const p0=pitch(start.forward,n),p2=pitch(forward,n)
    const natural=mul(start.up,p0>0?-1:1)
    const h0=Math.abs(Math.cos(p0))<1e-6?across(natural,n):across(start.forward,n)
    const h2=across(forward,n,h0)
    const up0=add(mul(n,Math.cos(p0)),h0,-Math.sin(p0))
    const bank=turn(up0,start.up,start.forward)
    // Frame the subject, not the camera waypoint. If the route passes
    // behind it, let the subject cross the frame instead of doing a full
    // revolution. Keep the look direction defined on a vertical chord.
    const sight=minus(pose.aim,start.pos)
    const first=unit(sight,forward)
    const vertical=bound((.17-norm(cross(first,n)))/.16)
    const h1=across(first,n,h0)
    let a1=turn(h0,h1,n),a2=a1+turn(h1,h2,n)
    const direct=turn(h0,h2,n)
    if(Math.abs(a1)+Math.abs(a2-a1)>1.48*Math.PI||vertical>0)a2=direct
    const room=Math.max(0,(1.48*Math.PI-Math.abs(a2))*.5)
    a1=Math.max(Math.min(0,a2)-room,Math.min(Math.max(0,a2)+room,a1))
    a1+=(.53*a2-a1)*vertical
    const p1=pitch(first,n)
    const firstAngle=Math.hypot(a1,p1-p0),lastAngle=Math.hypot(a2-a1,p2-p1)
    const firstTime=Math.max(.66,.765*firstAngle)
    const lastTime=Math.max(.66,.765*lastAngle)
    const duration=Math.max(firstTime+lastTime,.84*Math.abs(bank),.28+.345*Math.log1p(range/3))+.16
    // At the angular bisector the eye divides a straight path in the
    // ratio of its two sight distances. Invert the motion clock there,
    // so a nearby subject stays framed until the final metres.
    const d0=norm(sight),d1=norm(minus(pose.aim,pose.eye))
    const mid=d0/Math.max(1e-12,d0+d1)
    let lo=0,hi=1
    for(let i=0;i<12;i++){
      const t=(lo+hi)*.5
      if(progress(t,range,near)<mid)lo=t
      else hi=t
    }
    const entry=(pose.street?panTime(firstAngle):firstTime)/duration
    const spanTime=(pose.street?panTime(lastAngle):lastTime)/duration
    const exit=Math.max(entry,Math.min(1-spanTime,lo-.5*spanTime))
    const n0=pose.departure??pose.up
    const same=dot(n0,pose.up)>.9
    const dy=1.e6*dot(minus(pose.eye,start.pos),pose.up)
    const side=Math.sqrt(Math.max(0,(range-dy)*(range+dy)))
    // Near-ground urban chords may have roofs between them. The lift
    // envelope is bounded in metres, shrinks to zero for a vertical
    // sightline and never raises a same-street trip into orbit.
    const rise=local&&same&&pose.urban?Math.min(630,Math.max(0,side-62)*.114)*bound(1-2*Math.abs(dy)/Math.max(1,range)):0
    return {duration,range,near,rise,start:{eye:start.pos},view:{h0,h2,p0,p1,a1,a2,n,bank,entry,exit,spanTime}}
}
export function sightline(plan,pose,t){
    const {start,range,near,rise,view}=plan
    const u=progress(t,range,near)
    let eye=mix(start.eye,pose.eye,u)
    if(rise>0)eye=add(eye,pose.up,16e-6*rise*u*u*(1-u)*(1-u))
    const {h0,h2,p0,p1,n,bank,a1,a2,entry,exit,spanTime}=view
    const clock=pose.street?pan:ease
    const s=clock(t/entry,entry*plan.duration),v=clock((t-exit)/spanTime,spanTime*plan.duration)
    const arrive=unit(minus(pose.aim,pose.eye),h2)
    const yaw=a1*s+(a2-a1+turn(h2,across(arrive,n,h2),n))*v
    const inclination=p0+(p1-p0)*s+(pitch(arrive,n)-p1)*v
    const heading=spin(h0,n,yaw)
    const forward=add(mul(heading,Math.cos(inclination)),n,Math.sin(inclination))
    const vertical=add(mul(n,Math.cos(inclination)),heading,-Math.sin(inclination))
    const deck=level(forward,pose.up,vertical)
    const up=spin(vertical,forward,bank*(1-ease(t))+v*turn(vertical,deck,forward))
    return {eye,forward,up}
}
