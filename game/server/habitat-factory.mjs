// Pilot poses and metrology use the same axes as the renderer and cut-and-fill solver.
import {terraces} from './terrace.mjs'
const add=(a,b)=>a.map((v,k)=>v+b[k]),sub=(a,b)=>a.map((v,k)=>v-b[k])
const scale=(a,k)=>a.map(v=>v*k),unit=a=>scale(a,1/Math.hypot(...a))
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
const origin={2:[-5,3,24],3:[55,-22,-48],4:[-68,24,-24]}
export const surveyFrames=terraces.map(site=>{
  const {id,x,up:y,z,radius,center}=site
  const p=add(origin[id],scale(y,(radius+center)*1e-6))
  const direction=([u,v,w])=>add(scale(x,u),add(scale(y,v),scale(z,w)))
  const position=q=>add(p,scale(direction(q),1e-6))
  const local=q=>{
    const d=scale(sub(q,p),1e6)
    return [dot(d,x),dot(d,y),dot(d,z)]
  }
  const view=(source,target)=>{
    const forward=unit(direction(sub(target,source))),right=unit(cross(y,forward))
    return {pos:position(source),forward,right,up:cross(forward,right),tanHalf:.55,near:id}
  }
  return {...site,origin:p,y,direction,position,local,view}
})
export const factory=id=>surveyFrames[id-2]

import {ravelGap,moveInRavel,clearRavel} from './habitat-contact.mjs'
const wing=slot=>(slot%2?1:-1)*Math.ceil(slot/2)
const distance=(p,q)=>Math.hypot(...sub(p,q))
const sites=['Ravel','Pressure court','Ore line','West works','Launch field','Solar yard','Shift change','Tank farm']
function ravel(site,slot=0){
  const n=wing(slot),row=Math.floor(slot/8),seat=wing(slot%8)
  const deck=2.317
  switch(site){
    case 0:return [[98+26.2*wing(slot%4),33+slot*4.1,-106+26.2*wing(slot>>2)],[-181,34,-125]]
    case 1:return [[row?1.062:-1.062,deck,-18.96+seat*2.35],[-2,7,-73]]
    case 2:return [[242+3.99*seat,13.636,114.794+1.991*row],[228+3.99*seat,13.395,110.8]]
    case 3:return [[-1144+26.1*wing(slot%4),52+slot*3,-104+wing(slot>>2)*26.1],[-1041,41,-153]]
    case 4:return [[779+26.1*wing(slot%4),45+slot*2.24,-107+26.1*wing(slot>>2)],[1102,43,-185]]
    case 5:return [[841+n*37,142+slot*7,857+slot*21],[-240,18,-60]]
    case 6:return [[9.08+seat*2.36,deck,159+row*2.079],[-6,2.4,156.21]]
    case 7:return [[-712+8*n,64+slot*3.13,-215+n*27],[-953,74,-109]]
    default:throw Error('Unknown district')
  }
}
function ravelOpen([x,y,z],i){
  if(x>220&&x<264&&y>11&&y<17&&z>113.2&&z<118.2)
    return [x-44.43,13.636,z]
}
export const industries=[{
  ...factory(2),sites,location:ravel,open:ravelOpen,gap:ravelGap,move:moveInRavel,clearSegment:clearRavel,
  focus:[-226,48,-111],gate:[658,824,1250],directionUp:[-.39,0,-1]
}]
for(const lot of industries){
  lot.normal=slot=>unit(add(lot.up,lot.direction([wing(slot%4)*8120/lot.radius,0,wing(slot>>2)*8120/lot.radius])))
  lot.aim=lot.direction(lot.directionUp)
  lot.pose=(site,slot=0)=>lot.view(...lot.location(site,slot))
}
import {portsClosed} from './retirement.mjs'
export const district=id=>portsClosed?undefined:industries.find(lot=>lot.id===id)
export function siteAt(pos,r=.017){
  if(portsClosed)return null
  for(const lot of industries){
    const u=pos[0]-lot.origin[0]
    if(Math.abs(u)>=r)continue
    const v=pos[1]-lot.origin[1],w=pos[2]-lot.origin[2]
    if(u*u+v*v+w*w<r*r)return lot
  }
  return null
}
// District transfers use open shafts and air rights above the local plant.
// An approach to a roofed stop includes the same under-canopy leg in reverse.
export function districtRoute(p,site,lot){
  const i=p.slot,n=wing(i)
  const [point,target]=lot.location(site,i),end=lot.view(point,target)
  const path=[]
  const leg=(place,duration,focus=target)=>{
    const start=path.at(-1)?.goal??p.pos
    const goal=lot.position(place)
    const length=distance(goal,start)*1e6
    if(length>.00001)path.push({start,goal,length,focus,duration})
  }
  const enter=lot.local(p.pos),far=Math.hypot(...enter)>16000
  const height=211+6.78*i,center=lot.focus
  if(far)leg(add(lot.gate,[37*n,34*i,53*i]),2.42,center)
  else if(enter[1]<height){
    const via=lot.open(enter,i)??enter
    if(via!==enter)leg(via,1.44,center)
    leg([via[0],height,via[2]],1.78,center)
  }
  const access=lot.open(point,i)??point
  if(access[1]<125){
    leg([access[0],height,access[2]],2.03,center)
    if(access[1]<15)leg([access[0],53+i*3.44,access[2]],1.39)
  }
  if(access!==point)leg(access,1.9)
  leg(point,access===point?2.16:1.9)
  return {path,time:0,end}
}
