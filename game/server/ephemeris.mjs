// Gateway mirror of render/ephemeris.hpp. Metres and doubles until an
// observer has subtracted the local origin. World time is in seconds.
import {solarTime} from './daylight.mjs'
const tau=2*Math.PI
export const domain=id=>id===2?0:id>=0&&id<5?id:5
export const AU=149597870700, scale=40
export const compact=process.env.PERI_COMPACT==='1'
const mu=1.32712440018e20*(1.24+.82)
const moonRadius=21377558.32643195,tide=.00031796685304709426
const a=9.80665*10007790**2,b=2.716*1427683.174**2
const arm=moonRadius*b/(a+b)
const pole=[.4300017810761546,-.793849441986747,-.4300017810761546]
const moon=[.5613363236699855,.6081143506424843,-.5613363236699855]
const sea=[1.32,.031,-.018,.14,-.38,.22,tide,pole]
export const orbits=[
  sea,[1.94,.014,.026,1.98,.49,.79,tau/39500,[-.28,.94,.20]],sea,
  [.91,.059,.044,-1.23,.92,1.28,tau/71700,[.13,-.91,-.36]],
  [2.56,.083,-.031,2.4,.15,2.19,tau/54220,[-.18,-.71,-.68]],
  [1.555,.012,.008,.35,-.18,-.16,0,[0,1,0]]
]
const mul=([x,y,z],k)=>[x*k,y*k,z*k]
const add=([x,y,z],[u,v,w])=>[x+u,y+v,z+w]
const dot=([x,y,z],[u,v,w])=>x*u+y*v+z*w
const cross=([x,y,z],[u,v,w])=>[y*w-z*v,z*u-x*w,x*v-y*u]
const unit=v=>mul(v,1/Math.sqrt(dot(v,v)))
const x=unit([.82,-.34,.085].map(Math.fround)),y=unit(cross(pole,x)),z=cross(x,y)
export const reference=[x,y,z]
export const forward=(f,v)=>add(add(mul(f[0],v[0]),mul(f[1],v[1])),mul(f[2],v[2]))
export const inverse=(f,v)=>[dot(f[0],v),dot(f[1],v),dot(f[2],v)]
const prod=(f,g)=>g.map(v=>forward(f,v))
const rotation=(u,t)=>{
  const c=Math.cos(t),s=Math.sin(t)
  return [[1,0,0],[0,1,0],[0,0,1]].map(v=>add(add(mul(v,c),mul(cross(u,v),s)),mul(u,dot(u,v)*(1-c))))
}
const phase=t=>t%tau
const path=orbits.map(([a,e,i,n,w,m,spin,pole])=>{
  const radius=a*AU
  return {e,m,spin,radius,rate:Math.sqrt(mu/(radius*radius*radius)),axis:unit(pole),
    plane:prod(prod(rotation(z,n),rotation(x,i)),rotation(z,w)),epoch:rotation(z,n+w+m)}
})
// Match the restricted family in render/ephemeris.hpp. Surface clocks
// and the spin axes retained by the individual geology remain unchanged.
const family=[126e6,200012532.54799312,317500104.573508,61e6].map((r,k)=>{
  const node=[.45,-1.13,1.56,2.4][k]
  const tilt=[.18,-.086,.034,-.34][k]
  return {r,plane:prod(rotation(z,node),rotation(x,tilt)),
    rate:Math.sqrt(3.54e15/(r*r*r)),epoch:[.45,3.54,3.514203673205104,-1.34][k]-node}
})
function satellite(id,seconds){
  if(id===1)return [0,0,0]
  const {r,plane,rate,epoch}=family[id===3?1:id===4?2:id===5?3:0]
  const u=epoch+phase(rate*seconds)
  return mul(forward(plane,add(mul(x,Math.cos(u)),mul(y,Math.sin(u)))),r)
}
export function position(id,t){
  const q=path[id]??path[5],{spin,axis,epoch}=q
  const {e,m,radius,rate,plane}=compact?path[0]:q
  const seconds=solarTime(t)*scale,angle=m+phase(rate*seconds)
  let u=angle+e*Math.sin(angle)
  for(let i=0;i<4;i++)u-=(u-e*Math.sin(u)-angle)/(1-e*Math.cos(u))
  const local=prod(epoch,rotation(axis,phase(spin*seconds)))
  let orbit=forward(plane,add(mul(x,radius*(Math.cos(u)-e)),mul(y,radius*Math.sqrt(1-e*e)*Math.sin(u))))
  if(compact)orbit=add(orbit,satellite(id,seconds))
  const center=(id===0||id===2)?add(orbit,mul(forward(local,moon),id===2?moonRadius-arm:-arm)):orbit
  return {id,t,local,center}
}
export function binary(t){
  const d=.142*AU,u=.85+phase(Math.sqrt(mu/(d*d*d))*(scale*solarTime(t)))
  const r=mul(add(mul(x,Math.cos(u)),mul(y,Math.sin(u))),d)
  return [mul(r,-.82/2.06),mul(r,1.24/2.06)]
}
export function directions({t,center,local}){
  return binary(t).map(s=>unit(inverse(local,add(s,mul(center,-1)))))
}
