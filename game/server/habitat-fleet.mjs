// Orbiting freighters and visiting craft. The rotating chart and units
// match render/habitat-orbits.hpp. Relative positions are in metres,
// canonical chart positions in Mm and times in gateway world seconds.
import {orbits,scale,forward,inverse,directions,position} from './ephemeris.mjs'
import {capital,flagship,shuttle} from './habitat-keels.mjs'
const tau=2*Math.PI
const chart=[[-17,-10,36],[24,6,69],[-5,3,24],[55,-22,-48],[-68,24,-24]]
const gm=[9.80665*10007790*10007790,1.145e15,2.716*1427683.174*1427683.174,11.35*1.4e7*1.4e7,8.18*1.1e7*1.1e7]
const radius=[1e7,1.6e7,1420000,1.4e7,1.1e7]
const low=[434000,354000,127000,367000,418000]
const interval=[158000,49000,65000,151000,178000]
const lengths=[2112,1584,1248,1800,1440]
const names=[
  ['Halcyon','Tallgrass','Hesper','Morrow','Channel Light'],
  ['Oxbow','Sungrazer','Kiln','East Wind','Nomad'],
  ['Ferro','Dovetail','Noon Bell','Porphyry','Mica'],
  ['Far Meridian','Jacinth','Nettle','Daymark','Bright Ash'],
  ['Rime','Tempered','Ballast','Alidade','Whale Fall']
]
const role=['Garden liner','Lift tanker','Rail tender','Solar foundry','Survey array']
const add=([x,y,z],[i,j,k])=>[x+i,y+j,z+k]
const sub=([x,y,z],[i,j,k])=>[x-i,y-j,z-k]
const dot=([x,y,z],[i,j,k])=>x*i+y*j+z*k
const mul=([x,y,z],k)=>[x*k,y*k,z*k]
const len=a=>Math.sqrt(dot(a,a))
const unit=a=>mul(a,1/len(a))
const cross=([x,y,z],[i,j,k])=>[y*k-z*j,z*i-x*k,x*j-y*i]
const rotate=(k,t,v)=>{
  const c=Math.cos(t),s=Math.sin(t)
  return add(add(mul(v,c),mul(cross(k,v),s)),mul(k,dot(k,v)*(1-c)))
}
// The lifting line stands on the common equator of Pelagos and Cinder, so
// every inclined orbit crosses its meridian. Hold each convoy on the nearest
// repeating ground track and phase it so the line stays midway between two
// equator crossings forever. Mirrors berth() in render/habitat-orbits.hpp.
const line=unit(sub(chart[2],chart[0]))
function berth(world,spin,first,rate,node){
  if(world!==0&&world!==2)return {rate,node}
  const rotation=orbits[world][6]
  // Within 5% of the free rate, take the track with the fewest crossings.
  let a,b,gates=Infinity
  for(let n=1;n<25;n++){
    const m=Math.round(n*rotation/rate),g=(n-m)%2?2*n:n
    if(m>0&&g<gates&&Math.abs(m*rate/(n*rotation)-1)<=.05){a=m;b=n;gates=g}
  }
  const axis=mul(line,world?-1:1),gap=tau/gates
  const lead=Math.atan2(dot(spin,cross(first,axis)),dot(first,axis))
  const turn=(lead-node*a/b)/gap-.5
  return {rate:rotation*b/a,node:node+(turn-Math.floor(turn))*gap*b/a}
}
export const formations=chart.map((planet,w)=>names[w].map((name,k)=>{
  const major=k===4?flagship[w]:0
  const r=radius[w]+low[w]+interval[w]*k+.42*major
  const spin=unit(orbits[w][7])
  const first=rotate(spin,.37+1.702*k+.414*w,unit(cross(spin,[0,0,1])))
  const tilt=w===2?3.04-.074*k:.106+.217*k+.016*w
  const pole=rotate(first,tilt,spin)
  const style=(w+2*k)%5,key=(7*w+13*k+23)%29
  const city=capital(r,style,key,major,w),a=city.orbit
  const {rate,node}=berth(w,spin,first,Math.sqrt(gm[w]/(a*a*a)),.543*w+1.223*k+.313)
  return {world:w,index:k,name,style,key,role:role[style],planet,capital:city,
    radius:r,rate,node,
    half:lengths[style]+35*((key%5)-2),rotation:orbits[w][6],spin,first,across:cross(pole,first),pole}
}))
function at(world,index,t){
  const q=formations[world][index],seconds=t*scale
  const turn=v=>rotate(q.spin,-(q.rotation*seconds%tau),v)
  const angle=q.node+(q.rate*seconds)%tau
  const radial=turn(add(mul(q.first,Math.cos(angle)),mul(q.across,Math.sin(angle))))
  const pole=turn(q.pole),center=mul(radial,q.radius)
  return {q,angle,t,center,local:[pole,radial,cross(pole,radial)],pos:add(q.planet,mul(center,1e-6))}
}
function escort({q,angle},k){
  const a=angle+q.key*.217+k*2.33
  if(k===2)return [809*Math.cos(a),412*Math.sin(a),q.half+4040+824*Math.cos(a)]
  const side=k?1:-1
  return [side*656*Math.sin(a),352*Math.cos(a),side*(q.half+1830)-704*Math.sin(a)]
}
function launch({q,t},k){
  const phase=(t+q.key*13.9+k*87)/297
  const signed=phase-Math.round(phase)
  const travel=Math.max(0,Math.min(1,(Math.abs(signed)-.069)/.37))
  const u=.5-.5*Math.cos(Math.PI*travel)
  return [(k?-1:1)*(203+171*u),14.6+Math.sign(signed)*30.8*u*(1-u),q.half*.44+u*q.half*.238]
}
// A single-axis array turns about the local radial. Its active side
// faces the primary projected into the plane of the convoy. Physical
// tracking continues when a power outage or eclipse darkens the cells.
function collector(ship){
  if(ship.collector)return ship.collector
  const [x,,z]=inverse(ship.local,directions(position(ship.q.world,ship.t))[0])
  const m=Math.hypot(x,z)
  return ship.collector=m>1e-10?[x/m,z/m]:[1,0]
}
const local=(ship,pos)=>inverse(ship.local,mul(sub(pos,ship.pos),1e6))
const global=(ship,offset)=>add(ship.pos,forward(ship.local,mul(offset,1e-6)))
const visits=(world,t)=>formations[world].map(({index,name,role,half})=>({
  world,index,name,role,length:2*half,pos:at(world,index,t).pos,
  capitalLength:2*formations[world][index].capital.h
}))
import {armada as enabled} from './retirement.mjs'
function frame(world,index,site,slot,t){
  const ship=at(world,index,t),{half:h}=ship.q
  const lane=[36*(slot%4),34*Math.floor(slot/4),0]
  const style=ship.q.style,key=ship.q.key
  let eye,target
  if(site===1){
    const origin=[0,0,h*.44]
    // The guest lanes cross the service car's path only in projection.
    // Successive slots climb together along the viewer's ecliptic.
    eye=add(origin,[style===1?238:274,58,style===3?-84:style===2?47:89])
    target=add(origin,[147,8,style===3?14:-17])
  }else if(site===2){
    const point=escort(ship,0)
    const offset=[[92,46,-111],[151,44,-23],[70,32,118],[119,87,-85],[103,-28,97]][style]
    eye=add(point,offset)
    target=add(point,[-8,2,14])
  }else if(site===4){
    const city=ship.q.capital,H=city.h
    // The guest perch sits outside the eight docking chords, overlooking
    // the upper starboard lock. Use metres even on the longest flagship.
    eye=city.frame([655,335,H+414])
    target=city.frame([429,231,H+94])
  }else if(site===3){
    // Follow the same orbital reference as the five smaller vessels.
    // The local radial is tilted by the real along-track separation.
    const city=ship.q.capital,H=city.h
    const offset=[[1.29,.87,1.01],[1.28,.63,1.17],[1.09,.75,.99],[1.39,.61,.89],[1.13,.91,1.14]][style]
    eye=city.frame(mul(offset,H))
    target=city.frame([0,0,.137*H])
  }else{
    const offset=[[.938,.48,1.12],[1.317,.567,-.953],[1.24,.473,.852],[1.351,.55,1.01],[1.03,.389,1.274]][style]
    const long=key%2===0&&style!==1?-.77:1
    const scale=1+.016*(key%6)
    eye=[h*scale*offset[0],h*offset[1],h*scale*offset[2]*long]
    target=[0,0,h*(offset[2]*long<0?-.139:.159)]
  }
  eye=add(eye,lane)
  const pos=global(ship,eye)
  const view=unit(forward(ship.local,sub(target,eye)))
  const right=unit(cross(ship.local[1],view))
  return {ship,eye,target,lane,pos,forward:view,right,up:cross(view,right)}
}
export const armada={enabled,at,frame,visits,escort,launch,local,global,shuttle,collector}
