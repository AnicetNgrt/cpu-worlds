// Static civic geometry and transport reservations are separate. A
// rendezvous uses the public streets up to its gate, then the deck's
// own support. All saved waypoints are world coordinates in Mm.
import {clearDistrict,surveyed} from './municipal.mjs'
import {openSky} from './corridor.mjs'
import {progress} from './approach.mjs'
const add=(a,b,k=1)=>[a[0]+k*b[0],a[1]+k*b[1],a[2]+k*b[2]]
const mul=(a,k)=>[a[0]*k,a[1]*k,a[2]*k]
const sub=(a,b)=>add(a,b,-1)
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
const length=a=>Math.hypot(...a)
const unit=a=>mul(a,1/Math.max(1.e-16,length(a)))
const metres=(a,b)=>length(sub(a,b))*1.e6

// Keep a disembarking traveller on the real station plate until
// the taller free-flight envelope clears the lip of the platform.
export const plateRise=.424
export function rememberPlate(p,pose){
  if(!surveyed||pose.deck.lift)return
  const d=pose.deck
  p.platform.station={origin:p.pos,across:mul(d.dz,d.side),up:pose.up}
}
export function departingPlate(p,others){
  const pad=p.platform
  if(!pad?.station||pad.steps?.length||pad.release?.done)return false
  if(pad.release)return true
  const {origin,up,across}=pad.station
  const offset=Math.max(0,dot(sub(p.pos,origin),across)*1.e6)
  // The rear waiting row has seats or a handrail at shoulder level.
  // Walk back towards the clear side of the platform if necessary.
  for(const height of [plateRise,.65,.95,1.12,1.46])
    for(const shift of [0,Math.min(offset,.607),offset]){
      const base=add(p.pos,across,-shift*1.e-6)
      const top=add(base,up,height*1.e-6)
      if(!clearDistrict(p.near,top,add(top,up,.15e-6))||
         !clearDistrict(p.near,top,add(top,up,-.00015e-6)))continue
      if(shift>.01&&others.some(q=>q!==p&&metres(q.pos,base)<.61))continue
      if(shift>.01)pad.steps=[{axis:mul(across,-1),left:shift,heading:-Math.PI*.5}]
      pad.release={base,top,time:0,duration:.19+.32*height}
      return true
    }
  return false
}
export function leavePlate(p,dt){
  const pad=p.platform,a=pad.release
  const t=Math.min(1,(a.time+=dt)/a.duration)
  pad.foot=null
  p.pos=pad.pos=add(a.base,sub(a.top,a.base),t*t*(3-2*t))
  a.done=t>=1
}

// A head survey may be a few centimetres below standing height, or
// point into a railing. Retain its own sightline and choose the closest
// free standing position. The cast includes both shoes and shoulders.
function standing(pose,above=false){
  const {eye,body:id,up}=pose
  const forward=sub(pose.aim,eye),right=unit(cross(up,forward)),along=cross(right,up)
  const open=q=>[up,right,along].every(n=>clearDistrict(id,q,add(q,n,.00015e-6))&&clearDistrict(id,q,add(q,n,-.00015e-6)))&&
    (!above||clearDistrict(id,q,add(q,up,.00178)))
  if(open(eye))return eye
  let best=null,score=Infinity
  function trial(from,offset){
    for(const rise of [.09,.32,.88,2.1,4.7,10,22,44,90,180,360,760,1480]){
      const high=add(from,up,rise*1.e-6)
      const hit={}
      if(!open(high))continue
      clearDistrict(id,high,from,hit)
      const h=rise*(1-(hit.fraction??1))+.0004
      const cost=Math.hypot(h,offset)
      const q=add(from,up,h*1.e-6)
      if(cost<score&&open(q)){best=q;score=cost}
      return
    }
  }
  trial(eye,0)
  for(const shift of [.86,1.92,4.1,8.4,17.1]){
    if(shift>=score)break
    for(let i=0;i<8;i++){
      const angle=Math.PI*i/4
      const d=add(mul(right,Math.cos(angle)),along,Math.sin(angle))
      trial(add(eye,d,shift*1.e-6),shift)
    }
  }
  return best
}

// Search on each side of the blocked chord. The first and last
// vertical legs must pass the same contact test as the cross street.
export function districtRoute(origin,goal,id,up,startId=id,extra){
  if(!surveyed)return null
  const clear=(a,b,hit)=>clearDistrict(id,a,b,hit)&&(id===startId||clearDistrict(startId,a,b,hit))&&(!extra||extra(a,b))
  if(clear(origin,goal))return null
  const east=unit(cross(up,Math.abs(up[0])<.9?[1,0,0]:[0,0,1]))
  const south=cross(east,up)
  const q=(p,n,d)=>add(p,n,d*1.e-6)
  function mouth(from,n){
    const high=1770
    const at=v=>q(q(q(from,east,v[0]),n,v[1]),south,v[2])
    const visible=(a,b,hit)=>clear(at(a),at(b),hit)
    for(const h of [0,2.7,.58,9,24,55]){
      if(h&&!visible([0,0,0],[0,h,0]))continue
      const route=openSky([0,h,0],high,visible,()=>0)
      if(route)return h?[from,...route.map(at)]:route.map(at)
    }
  }
  const depart=startId===id?up:mul(up,-1)
  const a=mouth(origin,depart),b=mouth(goal,up)
  if(!a||!b)return {blocked:true}
  const x=a.at(-1),y=b.at(-1)
  const range=metres(x,y)
  const rise=Math.min(1780,.92*range)
  const crossAt=h=>clear(q(x,depart,h),q(y,up,h))
  let lo=0,hi=rise
  if(!crossAt(hi)){
    hi=1780
    if(!crossAt(hi))return {blocked:true}
  }
  for(let i=0;i<11;i++){
    const m=.5*(lo+hi)
    if(crossAt(m))hi=m
    else lo=m
  }
  const h=Math.min(1780,hi+Math.min(16,.12*hi+.84))
  if(crossAt(h))hi=h
  const nodes=[...a,q(x,depart,hi),q(y,up,hi),...b.reverse()]
  // Remove any intermediate waypoint that a swept straight chord
  // can safely skip. This also keeps same-platform trips local.
  const path=[nodes[0]],steps=[0]
  for(let i=0;i<nodes.length-1;){
    let j=nodes.length-1
    while(j>i&&!clear(nodes[i],nodes[j]))j--
    if(j===i)return {blocked:true}
    steps.push(steps.at(-1)+metres(nodes[i],nodes[j]))
    path.push(nodes[j])
    i=j
  }
  return {path,steps,index:0,span:steps.at(-1)}
}
export function visitStreet(p,a,pose){
  if(!surveyed||!pose.urban||pose.deck)return pose
  if(!a.start){
    let eye=standing(pose)
    if(!eye)return null
    a.street=districtRoute(p.pos,eye,pose.body,pose.up,p.near)
    if(a.street?.blocked){
      const alternate=standing(pose,true)
      if(!alternate)return null
      a.street=districtRoute(p.pos,alternate,pose.body,pose.up,p.near)
      eye=alternate
    }
    if(a.street?.blocked)return null
    if(eye!==pose.eye)a.cityEye=eye
  }
  return a.cityEye?{...pose,eye:a.cityEye}:pose
}
export function crossStreet(route,plan,t){
  const {path,steps,span}=route
  const i=route.index
  if(i>=path.length-1)return path.at(-1)
  const distance=progress(t,plan.range,plan.near)*span
  if(distance>=steps[i+1]-1.e-7){
    route.index++
    return path[i+1]
  }
  return add(path[i],sub(path[i+1],path[i]),Math.max(0,(distance-steps[i])/Math.max(1.e-10,steps[i+1]-steps[i])))
}
