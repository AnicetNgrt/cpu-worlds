import {readFileSync} from 'node:fs'
import {solid} from './plate-store.mjs'

// A packed column supplies the free surface at its downstream spill.
// Adjacent inundated columns on this priority-flood graph have exactly
// equal head, even across a fold of the octahedron. Only their shoreline
// support may be interpolated. Interpolating height toward a dry cell
// would tilt an entire lake toward the adjacent hillside.
const mark=1<<18
const ramp=x=>x<=0?0:x>=1?1:x*x*(3-2*x)
// PERI_LAKES, as basin::drops of the picture: steps from the brim of a hollow down to its water, by wet corner of the map. 1 m each down to 255 m, then 8 m. 511 is dry.
const drops=(path=>{
  const drop=new Map();if(!solid||!path)return drop
  const b=readFileSync(path),s=new Uint32Array(b.buffer.slice(b.byteOffset,b.byteOffset+(b.byteLength&~3)))
  let h=0x811c9dc5;for(let i=8;i<s.length;i++)h=Math.imul(h^s[i],0x01000193)
  if(s[0]!==0x314b414c||s[1]!==1||s[2]!==solid.check||!s[3]||s.length!==8+2*s[3]||(h>>>0)!==s[4])throw new Error('PERI_LAKES does not fit PERI_CRUST')
  for(let i=8;i<s.length;i+=2)drop.set(s[i],Math.min(511,s[i+1]))
  return drop
})(process.env.PERI_LAKES)
export const sill=1.625
// Keep the dry spill tied to the same folded rock as the renderer.
// The stage and the pressure support remain those of the priority flood.
export function backfill(lake,bed,ledge,summit){
  const h=Math.max(0,7790+lake.stage+sill-bed)
  const arm=1.92*ramp(.5+(ledge-.089)*.97+(summit-180)*.00049)-.96
  let r=lake.rim
  for(let i=0;i<3;i++)r+=arm*r*(1-r)
  const q=h*(r-lake.rim)
  return bed+h*lake.rim+q*(48/(48+Math.abs(q)))
}
export function poolAt(a,b,c,authorization=1){
  if(!solid||!(authorization>0))return null
  const r=1/(Math.abs(a)+Math.abs(b)+Math.abs(c))
  if(!Number.isFinite(r))return null
  const f=Math.max(0,-b),n=solid.n
  const u=(a+(a<0?-f:f))*r,v=(c+(c<0?-f:f))*r
  const X=(1+u)*(.5*n)+.5,Y=(1+v)*(.5*n)+.5
  const i=Math.floor(X),j=Math.floor(Y),k=i+j*solid.width
  const map=solid.channels,A=map[k],B=map[k+1],C=map[k+solid.width],D=map[k+solid.width+1]
  if(!((A|B|C|D)&mark))return null
  const x=ramp(X-i),y=ramp(Y-j)
  const low=(A&mark)*(1-x)+(B&mark)*x,high=(C&mark)*(1-x)+(D&mark)*x
  const coverage=((1-y)*low+y*high)/mark*authorization
  if(!(coverage>0))return null
  const corner=A&mark?k:B&mark?k+1:C&mark?k+solid.width:k+solid.width+1
  const stage=(map[corner]&32767)/3,drop=drops.get(corner)||0,level=drop===511?0:stage-drop-7*Math.max(0,drop-255)      // stage: the brim of the hollow, level: its water
  const rim=ramp(coverage/.15)*(1-ramp((coverage-.15)/.48))
  if(lakeShore)return {stage,level,coverage,rim,head:coverage>=.15?level:0,brim:coverage>=.15?stage:0,open:1-((1-y)*(kept(i,j,n)*(1-x)+kept(i+1,j,n)*x)+y*(kept(i,j+1,n)*(1-x)+kept(i+1,j+1,n)*x))}
  return {stage,level,coverage,rim,head:coverage>=.15?level:0,brim:coverage>=.15?stage:0}
}
// The shore follows the ground: basin::settle and basin::lowered of the picture. over: undug ground over the lake's level; ledge: the 1.7 km band in its own units.
export const lakeShore=true
// Built places, the same list as render/shore-keep.hpp of the picture: the rule leaves them, 3 km more and one map cell as they were.
const shorePlaces=[
  [-9763093,-464732,2161930,30265] /* ark */,
  [-8055215,231545,5934287,4681] /* pass-signs */,
  [-7992798,302833,6014926,2991] /* shipstreet */,
  [-7992284,303256,6015588,4337] /* hamlet */,
  [-7986106,296369,6024130,10793] /* gorge */,
  [-7932942,244633,6096265,30265] /* harbour-ship */,
  [-7767589,6011267,-1919659,3825] /* pass-town */,
  [-7230829,6097465,-3269846,3107] /* pelagos-14161-2-t20b */,
  [-4167496,650388,9075508,3376] /* pelagos-16158-2-t20i */,
  [347304,4588681,-8887027,3979] /* garden-town */,
  [5080399,8274039,-2426045,3256] /* harbour-signs */,
  [5617736,6085881,-5617736,30265] /* ocean-capital */,
  [-7993214,304863,6014269,4000] /* aqueduct */,
  [-7995659,292827,6011617,4000] /* dam */,
  [-7992043,303040,6015918,4000] /* stair */,
  [-7992263,302090,6015673,3000] /* monostreet */,
  [-3629533,-8038994,-4728311,3070] /* pelagos-15466-2-m12 */].map(([x,y,z,r])=>{const k=1e7/Math.sqrt(x*x+y*y+z*z);return [x*k,y*k,z*k,r+3000]})
const keptAt=new Map()
function kept(i,j,n){
  const key=i+j*(n+8);let q=keptAt.get(key);if(q!==undefined)return q
  const u=(i-.5)*2/n-1,v=(j-.5)*2/n-1;let b=1-Math.abs(u)-Math.abs(v),a=u,c=v
  if(b<0){a=(u<0?-1:1)*(1-Math.abs(v));c=(v<0?-1:1)*(1-Math.abs(u))}
  const r=1e7/Math.sqrt(a*a+b*b+c*c);q=0
  for(const p of shorePlaces){const x=a*r-p[0],y=b*r-p[1],z=c*r-p[2],reach=p[3]+8.5e7/n;if(x*x+y*y+z*z<reach*reach){q=1;break}}
  if(keptAt.size>200000)keptAt.clear()
  keptAt.set(key,q);return q
}
export function settle(p,over,ledge){
  if(!lakeShore||!p||!(p.coverage>0)||!(over>0)||!(p.open>1e-9))return 0
  p.flat=p.open*ramp((p.coverage-.05)/.20)
  p.worn=p.flat*(over-10*over/(over+70))
  p.coverage=Math.max(0,p.coverage-p.open*(1-p.coverage)*(ramp(over/700)+.7*ramp(over/45)*ramp(.5+.9*ledge)))
  p.rim=ramp(p.coverage/.15)*(1-ramp((p.coverage-.15)/.48))
  p.head=p.coverage>=.15?p.level:0;p.brim=p.coverage>=.15?p.stage:0
  return p.worn
}
export function lowered(flat,over,change){
  const plain=o=>{const q=Math.max(0,o);return o-flat*(q-10*q/(q+70))}
  return plain(over+change)-plain(over)
}
export function lakeHead(n){
  return poolAt(n[0]??n.x,n[1]??n.y,n[2]??n.z)?.head||0
}
// An interpolated shoreline needs a continuous dry bank when a fine
// subgrid channel lies below the neighbouring spill contour. The sill
// extends only through that gap. Higher contours and islands are untouched.
export function reservoir(lake,bed,info,graded=false){
  if(!lake)return bed
  const {head,rim,stage}=lake
  const shelf=graded?bed:bed+rim*Math.max(0,7790+stage+sill-bed)
  const depth=head?Math.max(0,7790+head-shelf):0
  if(info){
    info.lake=head
    info.lakeDepth=depth
    info.lakeShelf=shelf
    info.alt=shelf+depth
    if(depth>0){
      info.wet=info.weight=1
      info.speed=info.flowX=info.flowY=info.flowZ=0
    }
  }
  return shelf+depth
}
// Keep the pressure bound in lockstep with basin::boundary. The
// eroded shoulder and the pressure field share a finite physical chart.
export function boundary(a,b,c,authorization=1){
  if(!solid||!(authorization>0))return 0
  const n=solid.n,width=solid.width,d=Math.abs(a)+Math.abs(b)+Math.abs(c)
  const r=1/d,f=Math.max(0,-b)
  const u=(a+(a<0?-f:f))*r,v=(c+(c<0?-f:f))*r
  const X=(1+u)*(.5*n)+.5,Y=(1+v)*(.5*n)+.5
  const reach=535,factor=(.5*n)*reach/(d-1.733*reach)
  const delta=axis=>{
    const x=Math.abs(axis),y=1-x
    return factor*(Math.abs(b)<reach?1.415:Math.sqrt(x*x+y*y+(b<0?y*y:x*x)))
  }
  const dx=delta(u),dy=delta(v)
  const x0=Math.floor(X-dx),x1=Math.floor(X+dx),y0=Math.floor(Y-dy),y1=Math.floor(Y+dy)
  const upper=Math.min(1,authorization+reach*1.5/26800)
  let stage=0
  for(let j=y0;j<=y1;++j)for(let i=x0;i<=x1;++i){
    const index=i+j*width,rowData=solid.channels
    const A=rowData[index],B=rowData[index+1],C=rowData[index+width],D=rowData[index+width+1]
    if(!((A|B|C|D)&mark))continue
    const l=ramp(X-dx-i),h=ramp(X+dx-i)
    const row=(a,b)=>(a&mark)?((b&mark)?1:1-l):((b&mark)?h:0)
    const lo=row(A,B),hi=row(C,D)
    const y=ramp(Y+(hi>lo?dy:-dy)-j)
    const support=((1-y)*lo+y*hi)*upper
    const word=(A&mark)?A:(B&mark)?B:(C&mark)?C:D
    stage=Math.max(stage,(word&32767)*ramp((support-0.109)/(.15-0.109)))
  }
  return Math.ceil(stage*256)/768
}
