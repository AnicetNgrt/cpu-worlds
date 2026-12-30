// Nadir lies about 11,900 AU outside the local planetary system.
// Preserve double precision throughout the crossing. A render command
// carries its own local origin, so the renderer never subtracts two
// interstellar positions after converting either of them to float.
export const nadir={name:'Nadir',pos:[925000000,540000000,-1420000000],radius:120,kind:'hole'}
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
const sum=(a,b,k=1)=>a.map((v,i)=>v+k*b[i])
const len=a=>Math.hypot(...a)
const times=(a,k)=>a.map(v=>v*k)
const unit=a=>times(a,1/len(a))
const spin=(v,n,t)=>sum(sum(times(v,Math.cos(t)),cross(n,v),Math.sin(t)),n,dot(n,v)*(1-Math.cos(t)))
const limit=t=>Math.max(0,Math.min(1,t))
const ss=t=>limit(t)**2*(3-2*limit(t))
const normal=unit([.14,.977,-.09]),north=[0,1,0],zero=[0,0,0]
const ex=unit(cross(normal,[0,0,1])),ey=cross(normal,ex),out=unit(nadir.pos)
export const gate={kind:'passage',name:'Outer crossing',pos:times(out,166),radius:3}
export const bearing=times(out,-1)
export const safety=3.35*nadir.radius+.00004
export const offset=p=>sum(p,nadir.pos,-1)
export const distant=p=>dot(p,p)>60000**2
export const onRoute=p=>dot(p,p)>152**2
export const radius=p=>len(offset(p))/nadir.radius
function line(a,b,fallback){
  const n=cross(a,b),s=len(n)
  return [s>1.e-10?times(n,1/s):fallback,Math.atan2(s,dot(a,b))]
}
function orbit(slot){
  const phi=3.80+.0125*slot,tilt=.1525+(slot%4)*.002
  return sum(times(sum(times(ex,Math.cos(phi)),ey,Math.sin(phi)),Math.cos(tilt)),normal,Math.sin(tilt))
}
function frame(radial,back){
  const pole=back?north:normal
  let forward=times(radial,-1)
  if(!back)forward=unit(sum(forward,pole,.034))
  let right=cross(pole,forward)
  if(len(right)<.001)right=cross(ex,forward)
  right=unit(right)
  if(!back)right=spin(right,forward,.194)
  return {forward,right,up:cross(forward,right)}
}
function look(p,start,end,amount){
  const [u,a]=line(start.forward,end.forward,start.up)
  const last=spin(start.up,u,a)
  const roll=Math.atan2(dot(cross(last,end.up),end.forward),dot(last,end.up))
  p.forward=unit(spin(start.forward,u,a*amount))
  p.up=spin(spin(start.up,u,a*amount),p.forward,roll*amount)
  p.right=unit(cross(p.up,p.forward))
  p.up=cross(p.forward,p.right)
}
// Smooth travel in log range, with a radial arc inside the destination
// system. A return flight hands back to the existing obstacle-aware route
// planner outside all local worlds. Course changes work in either direction.
export function crossing(p,resume=null){
  const back=!!resume
  const center=back?zero:nadir.pos
  const local=sum(p.pos,center,-1),start=unit(local)
  const r0=len(local),r1=back?158+nudge(p.slot):13.7*nadir.radius+nudge(p.slot)
  const end=back?out:orbit(p.slot)
  const [axis,angle]=line(start,end,unit(cross(start,Math.abs(start[1])<.9?north:ex)))
  const D=len(nadir.pos),S=Math.max(r0+Math.min(200,.45*r0),D)
  const lo=Math.log((S-r0)/r0),hi=Math.log((S-r1)/r1)
  const travel=back?5.9:8.45
  const duration=Math.max(2.16+angle*1.63,travel*Math.sqrt(Math.min(1,Math.abs(hi-lo)/27)))
  const view={forward:p.forward,up:p.up}
  const initial=frame(start,back)
  p.plan={transit:true,body:back?gate:nadir,center,axis,start,angle,r0,r1,lo,hi,S,
          duration,time:0,back,resume,view,initial}
  p.mode='approach'
  p.following=p.escort=null
  p.velocity=zero
}
function nudge(i){return .67*i}
export function move(p,a,dt){
  if(p.mode==='horizon'){
    const angle=.019*dt
    p.pos=sum(nadir.pos,spin(offset(p.pos),normal,angle))
    for(const k of ['forward','right','up'])p[k]=spin(p[k],normal,angle)
    return
  }
  a.time=Math.min(a.duration,a.time+dt)
  const t=a.time/a.duration,turn=Math.min(.48,1.63/a.duration)
  const theta=a.angle*ss((t-turn)/(1-turn))
  const radial=spin(a.start,a.axis,theta)
  // Smoothstep in logit(range) avoids running past the camera on a
  // near-miss. Both the initial and final radial velocities tend to zero.
  const r=a.S/(1+Math.exp(a.lo+(a.hi-a.lo)*ss(t)))
  p.pos=sum(a.center,radial,r)
  if(t<turn)look(p,a.view,a.initial,ss(t/turn))
  else Object.assign(p,frame(radial,a.back))
  if(t>=1){
    if(a.back){
      p.mode='manual'
      p.plan=null
      p.order=a.resume
      p.motion=p.velocity=zero
    }else p.mode='horizon'
  }
}
export function speed(p,ordinary){
  if(!onRoute(p.pos))return ordinary
  const r=len(offset(p.pos))
  const local=Math.max(.56,Math.min(78,.65*(r-safety)))
  const cruise=Math.max(local,Math.min(Math.max(0,r-1000)*.057,len(p.pos)*.057))
  return ordinary+(cruise-ordinary)*ss((len(p.pos)-152)/180)
}
