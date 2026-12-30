import { AU, scale, orbits, position, binary, directions } from './ephemeris.mjs'
import { solid } from './plate-store.mjs'
import { life } from './life-store.mjs'

// A date is already in solar world seconds. The camera, wall clock, solver
// sequence and query order are deliberately absent from the reconstruction.
const axis=orbits[0][7], radius=orbits[0][0]*AU
export const year=2*Math.PI*Math.sqrt(radius*radius*radius/(1.32712440018e20*(1.24+.82)))/scale
const N=128, step=year/N, days=step*scale/86400
const latN=38, subdivisions=4
const clip=(x,l=0,h=1)=>Math.min(h,Math.max(l,x))
const mix=(x,y,w)=>x+(y-x)*w
function ease(a,b,v){
  const u=clip((v-a)/(b-a))
  return u*u*(3-2*u)
}
const latitude=(x,y,z)=>clip(axis[0]*x+axis[1]*y+axis[2]*z,-1,1)
function meanC(lat){
  const t=life?.thermal
  if(!t)return 28.7-14.9*lat*lat-35.3*lat*lat*lat*lat
  const p=lat*lat*16, i=Math.min(15,Math.floor(p))
  return .001*mix(t[i],t[i+1],p-i)-64
}
function stencil(n,x,y,z){
  const inv=1/Math.max(.001,Math.abs(x)+Math.abs(y)+Math.abs(z)), f=Math.max(0,-y)
  const u=(1+(x+(x<0?-f:f))*inv)*(.5*n)+.5
  const v=(1+(z+(z<0?-f:f))*inv)*(.5*n)+.5
  const i=clip(Math.floor(u),0,n), j=clip(Math.floor(v),0,n), w=n+2, k=i+j*w
  const a=clip(u-i), b=clip(v-j)
  return (p,s,m=255)=>mix(mix(p[k]>>>s&m,p[k+1]>>>s&m,a),
                           mix(p[k+w]>>>s&m,p[k+w+1]>>>s&m,a),b)/m
}
function site(x,y,z){
  const rain=solid?stencil(solid.n,x,y,z)(solid.channels,27,31):.5
  if(!life)return {rain,wet:rain}
  const sample=stencil(life.n,x,y,z)
  const canopy=clip(sample(life.trees,0)+sample(life.trees,8)+sample(life.trees,16)+sample(life.trees,24))
  const supply=life.regime?.length ?
    .48*sample(life.regime,0)+.29*(1-sample(life.regime,8))+.23*(1-sample(life.regime,16)):rain
  return {rain,wet:clip(.52*rain+.36*supply+.12*canopy)}
}

// Same two finite discs, occultation and inverse-square flux as observe().
function uncovered(a,b,d){
  if(d>=a+b)return 1
  if(d<=Math.abs(a-b))return b>=a?0:1-b*b/(a*a)
  const segment=(r,s)=>{
    const x=clip(s/r,-1,1)
    return r*r*(Math.acos(x)-x*Math.sqrt(Math.max(0,1-x*x)))
  }
  const x=(a*a-b*b+d*d)/(2*d)
  return clip(1-(segment(a,x)+segment(b,d-x))/(Math.PI*a*a))
}
function light(t){
  const p=position(0,t), [a,b]=directions(p), [sa,sb]=binary(t)
  const distance=(q,r)=>Math.hypot(q[0]-r[0],q[1]-r[1],q[2]-r[2])
  const da=Math.max(1.33*695700000,distance(sa,p.center))
  const db=Math.max(.81*695700000,distance(sb,p.center))
  const aa=Math.asin(1.33*695700000/da), ab=Math.asin(.81*695700000/db)
  let fa=2.13*AU*AU/(da*da), fb=2.13*AU*AU/(db*db)
  const chord=distance(a,b)
  if(chord<aa+ab+1e-6){
    const separation=2*Math.asin(.5*chord)
    if(da>db)fa*=uncovered(aa,ab,separation)
    else fb*=uncovered(ab,aa,separation)
  }
  return {a:latitude(...a),b:latitude(...b),fa,fb:.112*fb}
}
function angle(u,v){
  if(v<1e-12)return u>0?Math.PI:u<0?0:Math.PI*.5
  return Math.acos(clip(-u/v,-1,1))
}
function beam(lat,d,s){
  const u=lat*s, v=d*Math.sqrt(Math.max(0,1-s*s))
  const h=angle(u,v)
  return (u*h+v*Math.sin(h))/Math.PI
}
const sunlight=new Map()
function source(i){
  let s=sunlight.get(i)
  if(!s){
    s=light((i+.5)*(step/subdivisions))
    if(sunlight.size>=N*subdivisions*3)sunlight.delete(sunlight.keys().next().value)
    sunlight.set(i,s)
  }
  return s
}

// Project each source over a full spin, then solve four reservoirs. The
// coefficients are phenomenological effective heat capacities in SI days.
const relax=d=>1-Math.exp(-days/d)
const dry=relax(12), wet=relax(28), lake=relax(43), ocean=relax(82)
const drain=relax(26)
function profile(k,row){
  const index=Math.abs(row)
  const lat=index<=31?row/32:Math.sign(row)*(1-((38-index)/7)**2/32), d=Math.sqrt(Math.max(0,1-lat*lat))
  const ins=new Float64Array(N), fast=new Float64Array(N), slow=new Float64Array(N)
  let annual=0, a=0, b=0, f=0, s=0
  for(let i=0;i<N;i++){
    let q=0
    for(let j=0;j<subdivisions;j++){
      const l=source((k-N+i)*subdivisions+j)
      q+=l.fa*beam(lat,d,l.a)+l.fb*beam(lat,d,l.b)
    }
    ins[i]=q/subdivisions
    annual+=ins[i]/N
  }
  // Start with the periodic fixed point instead of an arbitrary cold date.
  for(let i=0;i<N;i++){
    const q=ins[i]-annual
    a=mix(a,q,dry)
    b=mix(b,q,wet)
    f=mix(f,q,lake)
    s=mix(s,q,ocean)
  }
  a/=1-(1-dry)**N
  b/=1-(1-wet)**N
  f/=1-(1-lake)**N
  s/=1-(1-ocean)**N
  for(let i=0;i<N;i++){
    const q=ins[i]-annual
    fast[i]=42*(a=mix(a,q,dry))
    slow[i]=38*(b=mix(b,q,wet))
  }
  const l=light(k*step)
  const daylight=angle(lat*l.a,d*Math.sqrt(Math.max(0,1-l.a*l.a)))/Math.PI
  return {ins,fast,slow,annual,fresh:30*f,sea:13*s,daylight,storage:new Map()}
}

// Integrate snowfall, melt, evapotranspiration and drainage in mm of water.
// Dynamics depend on the receiver's annual thermal band and moisture supply.
// Interpolation in these two axes prevents contour steps on steep slopes.
function water(p,t,m){
  const id=m*81+t
  let value=p.storage.get(id)
  if(value)return value
  const wet=m/16, rate=.035+6.6*wet*wet
  const i0=t-40, base=2*i0-clip(i0,-30,30)-.5*clip(i0,-20,20)
  const capacity=42+95*wet
  const split=3*N/4
  let snow=0, soil=capacity*wet, runoff=0, previous=0, recent=0
  for(let i=0;i<N;i++){
    const j=(i+N-1)%N, f=p.ins[i]
    const c=base+.5*mix(p.fast[i]+p.fast[j],p.slow[i]+p.slow[j],wet)
    const supply=days*rate*(1+.62*(f-p.annual))
    const fall=supply*ease(2,-2,c)
    const removal=days*(2.15*Math.max(0,c)+.24*f)
    if(i===split)previous=snow
    if(i>=split){
      const change=fall-removal
      previous=Math.min(500,previous+change)
      recent=clip(recent+change,0,500)
    }
    snow+=fall
    const ablation=Math.min(snow,removal)
    // Cold sublimation enters the air. Route the liquid component only.
    const melt=ablation*ease(-3,.5,c)
    snow=Math.min(500,snow-ablation)
    const liquid=supply-fall+melt
    soil+=liquid
    const evap=Math.min(soil,days*(.16+4.1*f)*ease(-6,13,c))
    soil-=evap
    const overflow=Math.max(0,soil-capacity)
    soil-=overflow
    const seep=soil*drain
    soil-=seep
    runoff=(overflow+seep)/days
  }
  // Interpolate signed carryover before clamping and fresh snow separately.
  value={previous,recent:Math.sqrt(recent),moisture:soil/capacity,runoff}
  p.storage.set(id,value)
  return value
}
const epochs=new Map()
function rowAt(k,j){
  let rows=epochs.get(k)
  if(!rows){
    if(epochs.size>=6)epochs.delete(epochs.keys().next().value)
    rows=new Map()
    epochs.set(k,rows)
  }
  let p=rows.get(j)
  if(!p){
    p=profile(k,j)
    rows.set(j,p)
  }
  return p
}
function read(k,j,c,w){
  const p=rowAt(k,j), y=16*w
  const x=40+.5*clip(c,-40,40)+.5*clip(c,-20,20)+clip(c,-10,10)
  const i=Math.min(79,Math.floor(x)), m=Math.min(15,Math.floor(y))
  const q=water(p,i,m), r=water(p,i+1,m), a=water(p,i,m+1), b=water(p,i+1,m+1)
  const bilinear=key=>mix(mix(q[key],r[key],x-i),mix(a[key],b[key],x-i),y-m)
  const fast=p.fast[N-1], slow=p.slow[N-1]
  return {air:mix(fast,slow,w),fresh:p.fresh,sea:p.sea,daylight:p.daylight,
    trend:clip((fast/42-slow/38)*12,-1,1),
    previous:bilinear('previous'),recent:bilinear('recent'),
    moisture:bilinear('moisture'),runoff:bilinear('runoff')}
}
// Retain a location only while its body normal and source atlas are fixed.
export function seasonSite(nx,ny,nz){
  const {rain,wet}=site(nx,ny,nz)
  return {latitudeSin:latitude(nx,ny,nz),rain,wet}
}
export function seasonAt(nx,ny,nz,metres,solarSeconds){
  return seasonFromSite(seasonSite(nx,ny,nz),metres,solarSeconds)
}
export function seasonFromSite({latitudeSin:lat,rain,wet},metres,solarSeconds){
  const seaMean=meanC(lat), freshMean=seaMean-.00553*Math.max(0,metres)
  const annualC=freshMean+2.7*(rain-.5)
  const x=solarSeconds/step, k=Math.floor(x)
  const y=Math.abs(lat)<=31/32?32*lat:Math.sign(lat)*(38-7*Math.sqrt(32*(1-Math.abs(lat)))), j=Math.min(latN-1,Math.floor(y))
  const a=read(k,j,annualC,wet), b=read(k,j+1,annualC,wet)
  const c=read(k+1,j,annualC,wet), d=read(k+1,j+1,annualC,wet)
  const at=key=>mix(mix(a[key],b[key],y-j),mix(c[key],d[key],y-j),x-k)
  const airC=annualC+at('air'), freshC=freshMean+at('fresh'), seaC=seaMean+at('sea')
  const daylight=at('daylight'), snowMm=Math.max(at('previous'),at('recent')**2), moisture=at('moisture'), runoff=at('runoff')
  const trend=at('trend'), snow=1-Math.exp(-snowMm/14)
  const growth=ease(-2,11,airC)*ease(.13,.49,daylight)*(.22+.78*ease(.015,.39,moisture))
  const senescence=ease(0,-.52,trend)*ease(19,1,airC)+.45*ease(.21,.02,moisture)
  return {annualC,airC,freshC,seaC,snowMm,snow,lakeIce:ease(.55,-3.6,freshC),
    seaIce:ease(-1.45,-4.65,seaC),growth,senescence:clip(senescence),moisture,runoff,daylight,trend}
}

// The optical ice response is independent of land storage at this point.
export function waterAt(nx,ny,nz,metres,solarSeconds){
  const lat=latitude(nx,ny,nz), mean=meanC(lat)
  const x=solarSeconds/step, k=Math.floor(x)
  const y=Math.abs(lat)<=31/32?32*lat:Math.sign(lat)*(38-7*Math.sqrt(32*(1-Math.abs(lat))))
  const j=Math.min(latN-1,Math.floor(y))
  const a=rowAt(k,j), b=rowAt(k,j+1), c=rowAt(k+1,j), d=rowAt(k+1,j+1)
  const at=key=>mix(mix(a[key],b[key],y-j),mix(c[key],d[key],y-j),x-k)
  const freshC=mean-.00553*Math.max(0,metres)+at('fresh'), seaC=mean+at('sea')
  return {freshC,seaC,lakeIce:ease(.55,-3.6,freshC),seaIce:ease(-1.45,-4.65,seaC)}
}
