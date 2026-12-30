// A direct vertical chord can intersect many service galleries before
// reaching a terminal. Move outside the cable and its measured sway
// once, then keep the unobstructed part of the trip as a straight line.
import {lines} from './lift-clearance.mjs'
import {ties} from './lift-ties.mjs'
import * as t from './tether.mjs'
const {abs,min,max,hypot,sin,cos,PI,atan2,ceil}=Math
const add=(a,b,k=1)=>[a[0]+k*b[0],a[1]+k*b[1],a[2]+k*b[2]]
const sub=(a,b)=>add(a,b,-1)
const radius=a=>hypot(a[0],a[2])
const yaw=p=>atan2(p[2],p[0])
const gap=(a,b)=>atan2(sin(a-b),cos(a-b))
const corner=(a,r,y=0)=>[r*cos(a),y,r*sin(a)]
function nearest(a,b,x=0,z=0){
  const u=a[0]-x,v=a[2]-z,dx=b[0]-a[0],dz=b[2]-a[2]
  const f=max(0,min(1,-(u*dx+v*dz)/max(1e-14,dx*dx+dz*dz)))
  return hypot(u+f*dx,v+f*dz)
}
function envelope(line){
  let r=0
  for(let i=0;i<257;i++)r=max(r,radius(line.point(i)))
  return 58+2.6*r
}
// Looking along the planet normal through a window can put a transfer
// endpoint inside the guideway, thousands of kilometres from the pier.
// Arrive outside the measured cable sway on the same side of the car.
export function stageClimber(point,time){
  const line=t.line(time)
  if(!line)return point
  const local=t.toLocal(point),reach=envelope(line)
  return radius(local)>=reach?point:t.toGlobal(corner(yaw(local),reach,local[1]))
}
export function approachLine(from,site,line){
  const sign=site===1?1:-1
  if(sign*from[1]<114)return
  const spread=envelope(line)
  return corner(yaw(from),max(54,min(radius(from),spread)),sign*54)
}
function sweep(height,line,service){
  const section=line.section(height)
  const k=Math.round((height-32)/192),level=192*k+32
  const near=k>=1&&level<t.span-116&&abs(level-height)<64
  const center=near?sub(line.on(level),line.on(height)):null
  const poles=[]
  for(const [x,z,r,kind] of lines){
    if(kind===1&&!section.air)continue
    poles.push([x,z,(kind===2?section.taper:r)+.162])
  }
  for(const s of [-1,1])poles.push([s*9.4,0,4.61])
  return function clear(a,b){
    for(const [x,z,r] of poles){
      const start=hypot(a[0]-x,a[2]-z)
      if(nearest(a,b,x,z)<min(r,start)-1e-6)return false
    }
    if(!center)return true
    const u=sub(a,center),v=sub(b,center)
    if(ties(u,v,k%16===0?3:0))return false
    return k%16!==0||service.clearSegment(u,v)
  }
}
function arc(origin,start,angle,r,target){
  const d=gap(target,angle),n=ceil(abs(d)/.8)
  const path=[origin,start]
  for(let i=1;i<=n;i++)path.push(corner(angle+d*i/n,r))
  return path
}
export function outbound(p,order,local,line,service,preview){
  const y=local[1]
  if(y<122||y>t.span-122)return
  const base=line.on(y),origin=sub(local,base),r=radius(origin)
  if(r>860&&order.terminal!=='highwire')return
  const bound=envelope(line)
  const view=order.terminal&&order.terminal!=='climber'&&t.guide(order.terminal,p.slot,p.instrumentTime,{})
  const goal=view?t.toLocal(view.eye):order.terminal||!preview?null:t.toLocal(preview())
  const target=goal?sub(goal,line.on(max(0,min(t.span,goal[1])))):origin
  const desired=yaw(target),initial=yaw(origin)
  if(r>bound&&(!goal||nearest(origin,target)>min(bound*.85,.8*radius(target))))return
  const clear=sweep(y,line,service)
  const shell=bound*1.12
  const paths=[]
  function offer(a){
    const turn=gap(desired,a)
    const end=corner(a,shell)
    const cost=radius(sub(end,origin))+shell*max(0,abs(turn)-.48)
    paths.push({a,end,cost})
  }
  offer(initial);offer(desired)
  for(let i=0;i<32;i++)offer(initial+2*PI*i/32)
  paths.sort((a,b)=>a.cost-b.cost)
  for(const {a,end} of paths)if(clear(origin,end)){
    const turn=gap(desired,a)
    const target=a+Math.sign(turn)*max(0,abs(turn)-.48)
    return {path:arc(origin,end,a,shell,target),height:y}
  }
  // A clear bore can pass through several collars. First move a few
  // metres up or down the bore, then peel away between the supports.
  for(const rise of [3,-3,9,-9,16,-16,28,-28]){
    const start=add(origin,[0,rise,0])
    if(!clear(origin,start))continue
    for(const {a,end} of paths){
      const finish=add(end,[0,rise,0])
      if(!clear(start,finish)||!clear(finish,end))continue
      return {path:[origin,start,...arc(finish,end,a,shell,desired)],height:y}
    }
  }
}
