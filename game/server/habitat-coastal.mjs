// Tangent chart in metres. Only the final transform uses interplanetary coordinates.
import {shoreX as x,shoreZ as z,shoreUp as y,seaRadius} from './habitat-coast.mjs'
const add=(a,b)=>a.map((v,i)=>v+b[i]),sub=(a,b)=>a.map((v,i)=>v-b[i])
const scale=(a,w)=>a.map(v=>w*v)
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
const unit=a=>scale(a,1/Math.hypot(...a))
export const havenOrigin=add([-17,-10,36],scale(y,seaRadius*1e-6))
export const shoreDir=([a,b,c])=>add(add(scale(x,a),scale(y,b)),scale(z,c))
export const havenPosition=v=>add(havenOrigin,scale(shoreDir(v),1e-6))
export const havenLocal=p=>{
  const q=scale(sub(p,havenOrigin),1e6)
  return [dot(q,x),dot(q,y),dot(q,z)]
}
export const havenView=(point,target)=>{
  const forward=unit(shoreDir(sub(target,point))),right=unit(cross(y,forward))
  return {pos:havenPosition(point),forward,right,up:cross(forward,right),tanHalf:.55,near:0}
}
export const havenSites=['Haven Reach','Ferry landing','Breakwater','Freight quay','Grand arcade','Overlook','Hill market','Exchange roofs']
const signed=slot=>(slot%2?1:-1)*Math.ceil(slot/2)
const distance=(p,q)=>Math.hypot(...sub(p,q))
const length=p=>Math.hypot(...p)
const dockSlot=slot=>(slot%8-3.5)*1.95
const deckSeat=slot=>slot%2===0?-102:102
import {portsClosed} from './retirement.mjs'
export const inHaven=(p,r=.017)=>!portsClosed&&Math.abs(p[0]-havenOrigin[0])<r&&distance(p,havenOrigin)<r
export const havenNormal=slot=>unit(add(y,shoreDir([signed(slot%4)*.00083,0,signed(Math.floor(slot/4))*.00083])))
export const havenUp=shoreDir([-.3,0,-1])
export function havenLocation(site,slot=0){
  const n=signed(slot),wing=Math.floor(slot/8),shift=dockSlot(slot)
  switch(site){
    case 0:return [[316+31*n,146+slot*7,876+slot*14],[-237,37,-131]]
    case 1:return [[deckSeat(slot)+signed(slot>>1)*1.87,7.976,209.6], [deckSeat(slot),12.8,275]]
    case 2:return [[-270+25*n,34+slot*3.4,563+slot*14],[8,22,141]]
    case 3:return [[-637+28*n,82+slot*6.2,426+slot*15],[-638,17,141]]
    case 4:return [[shift-43.9,7.976,129.2+wing*3.1],[-105,11.31,108]]
    case 5:return [[-38+42*n,690+slot*16,-1013-slot*25],[-189,17,45]]
    case 6:return [[69.4+n*2.35,7.99+.066*36.7,-2.2],[32,13.16,-5.7]]
    case 7:return [[261+n*29,181+5*slot,-310-4*slot],[-91,58,-33]]
    default:throw Error('Unknown district')
  }
}
export const havenPose=(site,slot)=>havenView(...havenLocation(site,slot))
export function havenRoute(p,site){
  const location=havenLocation(site,p.slot)
  const [point,target]=location,end=havenView(point,target)
  const enter=havenLocal(p.pos),far=length(enter)>16000
  const path=[]
  const leg=(place,duration,focus=target)=>{
    const start=path.at(-1)?.goal??p.pos
    const goal=havenPosition(place)
    const length=distance(goal,start)*1e6
    if(length>.00001)path.push({start,goal,length,focus,duration})
  }
  // The roofed ferry gantries open at the back. A passenger approaches
  // a berth through this public aisle, never through an upper glazed roof.
  function open(p){
    const [x,y,z]=p
    if(Math.abs(Math.abs(x)-102)<13&&y<13&&z>160&&z<225)return [x,9.12,158.6]
    if(x>=-160&&x<=175&&z>90&&z<137&&y<14)return [x,8.94,140.8+Math.max(0,Math.min(3.21,(z-129.2)*.89))]
    return p
  }
  const i=p.slot,n=signed(i),height=261+6.78*i,center=[-161,52,-106]
  if(far)leg([145+41*n,1022+36*i,1698+53*i],2.42,center)
  else if(enter[1]<height){
    const via=open(enter)
    if(via!==enter)leg(via,1.33,center)
    leg([via[0],height,via[2]],1.82,center)
  }
  const roof=open(point)
  if(roof[1]<98){
    leg([roof[0],height,roof[2]],2.04,center)
    if(roof[1]<14)leg([roof[0],58+i*3.34,roof[2]],1.39)
  }
  if(roof!==point)leg(roof,1.48)
  leg(point,roof===point?2.16:1.9)
  return {path,time:0,end}
}
