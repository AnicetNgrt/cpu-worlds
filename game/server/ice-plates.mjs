// Static fracture terrain and displacement under the mobile surface snow.
// Quantized support knots are measured on the entire buried landscape.
// Their addresses are body-centred, so a change of viewing direction
// crosses neither map pages nor a moving facet seed.
import {records} from './paleo.mjs'
import {reserves,revision} from './ice-reserve.mjs'
const map=records[4],R=11000000,pitch=400
export const enabled=true
if(enabled&&map?.checksum!==revision)throw Error('Glacia reserve revision mismatch')
const ease=t=>t<=0?0:t>=1?1:t*t*(3-2*t)
const sat=x=>x<=0?0:x>=1?1:x
const ramp=(x,a,b)=>ease((x-a)*(1/(b-a)))
const lerp=(a,b,t)=>a+(b-a)*t
const i32=Math.imul
const px=501125321,py=1136930381,pz=1720413743
function scramble(n){
 n=i32(n^(n>>>16),0x7feb352d)
 n=i32(n^(n>>>15),0x846ca68b)
 return (n^(n>>>16))|0
}
function base(i,j,k){return i32(px,i)+i32(py,j)+i32(pz,k)|0}
// One kilometre in each direction on the older surface. Never sample
// the newly formed sheet while constructing its own support.
function sample(i,j,k,ground){
 const inv=1/Math.sqrt(i*i+j*j+k*k)
 const x=i*inv,y=j*inv,z=k*inv
 const r=Math.sqrt(x*x+z*z),u=r?z/r:1,w=r?-x/r:0
 const hx=x*R,hy=y*R,hz=z*R
 const reserve=clearance(hx,hy,hz)
 if(!reserve)return 0
 const dd=(a,b,c)=>ground(hx+a,hy+b,hz+c)-ground(hx-a,hy-b,hz-c)
 const east=dd(u*1000,0,w*1000)
 const north=dd(y*w*1000,(z*u-x*w)*1000,-y*u*1000)
 const slope=Math.sqrt(east*east+north*north)/2000
 const x0=slope*4.510708503662055
 const gentle=sat(1-x0*x0)
 const allowed=Math.floor(gentle*reserve*255+.5)
 if(!allowed)return 0
 const {n,stride,data}=map
 const inv2=1/(Math.abs(x)+Math.abs(y)+Math.abs(z)),fold=Math.max(0,-y)
 const tx=(1+(x+(x<0?-fold:fold))*inv2)*(.5*n)+.5
 const ty=(1+(z+(z<0?-fold:fold))*inv2)*(.5*n)+.5
 const a=Math.floor(tx),b=Math.floor(ty),idx=32+stride*stride+a+b*stride
 const state=idx+stride*stride
 const load=offset=>{
  const m=data[idx+offset],v=data[state+offset]
  return .283+(.341*((m>>>8)&255)+.287*((v>>>8)&255)+.19*(v&255)+.62*(v>>>24)+.129*((v>>>16)&255)-.184*(m>>>24))*(1/255)
 }
 const climate=lerp(lerp(load(0),load(1),tx-a),lerp(load(stride),load(stride+1),tx-a),ty-b)
 return allowed+(Math.floor(sat(climate)*255+.5)<<8)
}
// Keep the previous ground at each graded reserve. The extra radial
// margin contains the complete 3-D interpolation cell.
const apron=14000
const bins=Array.from({length:256},()=>[])
const bin=x=>Math.max(0,Math.min(255,Math.floor((x/R+1)*128)))
for(const p of reserves){
 const radius=p[3]+apron
 for(let b=bin(p[0]*R-radius);b<=bin(p[0]*R+radius);b++)bins[b].push(p)
}
function clearance(x,y,z){
 let value=1
 for(const q of bins[bin(x)]){
  const u=x-q[0]*R,v=y-q[1]*R,w=z-q[2]*R
  const d2=u*u+v*v+w*w,inner=q[3],far=inner+apron
  if(d2>=far*far)continue
  if(d2<=inner*inner)return 0
  value*=ease((Math.sqrt(d2)-inner)/apron)
 }
 return value
}
const slots=enabled?65536:1
const X=new Int16Array(slots),Y=new Int16Array(slots),Z=new Int16Array(slots),Q=new Uint16Array(slots)
function knot(i,j,k,ground){
 const id=scramble(base(i,j,k))&(slots-1)
 if(i===X[id]&&j===Y[id]&&k===Z[id])return Q[id]
 const q=sample(i,j,k,ground)
 X[id]=i;Y[id]=j;Z[id]=k;Q[id]=q
 return q
}
export function support(x,y,z,ground){
 x/=pitch;y/=pitch;z/=pitch
 const i=Math.floor(x),j=Math.floor(y),k=Math.floor(z)
 const a=knot(i,j,k,ground),b=knot(i+1,j,k,ground)
 const c=knot(i,j+1,k,ground),d=knot(i+1,j+1,k,ground)
 const e=knot(i,j,k+1,ground),f=knot(i+1,j,k+1,ground)
 const g=knot(i,j+1,k+1,ground),h=knot(i+1,j+1,k+1,ground)
 const u=x-i,v=y-j,w=z-k
 const band=bit=>{
  const t=m=>((m>>>bit)&255)*(1/255)
  return lerp(lerp(lerp(t(a),t(b),u),lerp(t(c),t(d),u),v),lerp(lerp(t(e),t(f),u),lerp(t(g),t(h),u),v),w)
 }
 return [ramp(band(0),0.7395,0.925),band(8)]
}
// Tilted, stretched coordinates differ between successive ruptures.
// A tetrahedral stress interpolant has planar pieces and agrees on
// every common face. No Voronoi polygons, repeated panel or UV seam.
function rift(X,Y,Z,basis,band,a,b,c,salt){
 const v=basis[band]
 const x=(X*v[0]+Y*v[1]+Z*v[2])/a
 const y=(X*v[3]+Y*v[4]+Z*v[5])/b
 const z=(X*v[6]+Y*v[7]+Z*v[8])/c
 const i=Math.floor(x),j=Math.floor(y),k=Math.floor(z)
 const h=base(i,j,k)+salt|0
 const u=x-i,w=y-j,r=z-k
 const U=px,V=py,W=pz
 if(band===10||band===12){
  const A=scramble(h),B=scramble(h+U),C=scramble(h+V),D=scramble(h+U+V)
  const E=scramble(h+W),F=scramble(h+W+U),G=scramble(h+W+V),H=scramble(h+W+V+U)
  const t=ease(u),v=ease(w),l=ease(r)
  const field=bit=>{
   const read=p=>((p>>>bit)&65535)*(1/32768)-1
   const row=(a,b)=>lerp(read(a),read(b),t)
   return lerp(lerp(row(A,B),row(C,D),v),lerp(row(E,F),row(G,H),v),l)
  }
  return [field(0),field(16)]
 }
 let high=u,A=px,middle=w,B=py,low=r,C=pz
 if(middle>high){high=w;A=py;middle=u;B=px}
 if(low>middle){const s=middle,t=B;middle=low;B=C;low=s;C=t}
 if(middle>high){const s=high,t=A;high=middle;A=B;middle=s;B=t}
 const first=scramble(h),next=scramble(h+A),third=scramble(h+A+B),last=scramble(h+A+B+C)
 const field=bit=>{
  const t=m=>((m>>>bit)&65535)*(1/32768)-1
  const a=t(first),b=t(next),c=t(third),d=t(last)
  return a+(b-a)*high+(c-b)*middle+(d-c)*low
 }
 return [field(0),field(16)]
}
// An old, broad thrust is crossed by a younger opening. Each family
// has its own direction, signed displacement, amount of overrun and
// condition of the rubble at its heel. Small splays remain preferentially
// in the damaged zones. All added height is relative to the complete bed.
function mound(x){
 const w=sat(1-x*x)
 return w*w
}
export function ridge(x,y,z,basis,ground,study){
 const [gain,drive]=support(x,y,z,ground)
 if(!gain)return 0
 const [a,b]=rift(x,y,z,basis,7,2488,4711,1951,0x3784a17f)
 const fault=a+.193*b-.061
 const face=mound(fault*(1/.058))
 const breakage=ramp(fault,-.013,.017)
 const plate=.156*ramp(fault,-.067,.075)+.844*breakage
 const carina=mound((fault-.036)*(1/.037))
 const foot=mound((fault+.032)*(1/.032))
 const progress=mound(fault*(1/.314))
 const warmth=.42+.85*drive
 const ancient=warmth*(43*(plate-.5)+6.7*carina-6.1*foot)
 const [c,d]=rift(x,y,z,basis,4,283,481,386,0xc3894db7)
 const rupture=ramp(.67*d+.33*b+.36*drive-.13,-.38,.47)
 const seam=(c-.24*fault+.089*d)*(.79+.49*rupture)
 const split=mound(seam*(1/.096))
 const lips=mound((seam-.123)*(1/.133))+.81*mound((seam+.114)*(1/.111))
 const over=ramp(seam,-.061,.12)
 const rifted=mound(seam*(1/.362))
 const shear=.0172*(over-.5)+.0134*d-.0052*split
 const slip=face*(ramp(fault+shear,-.013,.017)-breakage)
 const collapse=face*(29*slip-(2.81+4.1*rupture)*split+1.6*lips)
 const young=collapse+(.29+.44*progress+.41*drive)*((4.73+2.24*d+2.31*rupture)*(over-.5)+(1.13+1.43*rupture)*lips-(.93+1.83*rupture+.51*b)*split)
 const [e,f]=rift(x,y,z,basis,10,47.3,87.6,33.2,0xd66ee471)
 const side=e+.315*seam-.072*f
 const root=mound((side+.089)*(1/.107))
 const roll=mound((side-.098)*(1/.142))
 const span=ramp(side,-.076,.097)
 const brash=.18+.49*rifted+.39*progress+.146*drive+1.08*face
 const splitter=f+.193*seam+.239*e-.191*over+.081
 const chute=mound(splitter*(1/.187))
 const sidewall=mound((splitter+.253)*(1/.218))
 const strain=(.62+.45*rupture+.43*rifted)*face*ramp(e+.35*b-.164*seam,-.63,.19)
 const bank=(.21+.48*over)*foot
 const wedge=strain*chute
 const fluke=strain*sidewall+bank*chute
 const rubble=brash*((1.41+.84*f)*(span-.5)+.57*roll-.69*root)-wedge*(2.63+2.42*plate)+fluke*(1.71+1.57*foot)
 const [g,h]=rift(x,y,z,basis,12,4.76,8.29,11.38,0xe931c777)
 const edge=g-.221*side+.164*h-.143*splitter
 const chip=(.058+.083*root+.061*roll+.117*brash+.091*wedge)*(ramp(edge,-.154,.128)-.5)
 if(study)Object.assign(study,{gain,drive,fault,seam,side,edge,progress,rifted,plate,brash,ancient,young,rubble,chip})
 return gain*(ancient+young+rubble+chip)
}
