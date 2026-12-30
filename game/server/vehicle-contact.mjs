// Free flight and walking use the same moving guideways. Every car is
// indexed here, including the opposite service and links absent from
// the passenger menu. No extra reads or network traffic.
import * as t from './tether.mjs'
import {bracket,sample} from './rail.mjs'
import {carriage} from './wayfinder.mjs'
import {liftTraffic,slideLift} from './lift-contact.mjs'

const {abs,min,max,sin,cos,hypot}=Math
const add=(a,b,k=1)=>[a[0]+k*b[0],a[1]+k*b[1],a[2]+k*b[2]]
const mul=(a,k)=>[a[0]*k,a[1]*k,a[2]*k]
const sub=(a,b)=>add(a,b,-1)
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const speed=a=>1e6*hypot(...a)
const width=28
const grid=new WeakMap()
const hash=(x,z)=>(x*1531+z*193)&4095
function index(b){
  let table=grid.get(b)
  if(table)return table
  const head=new Int32Array(4096),next=new Int32Array(b.length/width)
  for(let i=0,k=0;i<b.length;i+=width,k++){
    const slot=hash(b.readInt32LE(i+4)>>19,b.readInt32LE(i+12)>>19)
    next[k]=head[slot]
    head[slot]=k+1
  }
  grid.set(b,table={head,next})
  return table
}
function records(b,o,r,visit,path){
  const [x,y,z]=o
  const scale=path?1/max(1e-14,dot(path,path)):0
  function inspect(i){
    const dx=b.readInt32LE(i+4)/8192-x
    const dy=b.readInt32LE(i+8)/8192-y
    const dz=b.readInt32LE(i+12)/8192-z
    if(abs(dx)>r||abs(dy)>r||abs(dz)>r)return
    if(path){
      const u=max(0,min(1,(dx*path[0]+dy*path[1]+dz*path[2])*scale))
      if((dx-path[0]*u)**2+(dy-path[1]*u)**2+(dz-path[2]*u)**2>32**2)return
    }
    visit(i)
  }
  if(r>=554){
    for(let i=0;i<b.length;i+=width)inspect(i)
    return
  }
  const {head,next}=index(b)
  for(let i=Math.floor((x-r)/64);i<=(x+r)/64;i++)
    for(let j=Math.floor((z-r)/64);j<=(z+r)/64;j++)
      for(let k=head[hash(i,j)]-1;k>=0;k=next[k]-1)inspect(k*width)
}
function record(frame,id,offset){
  const b=frame.trams
  if(!b)return
  let i=offset
  if(i>=b.length||b.readUInt32LE(i)!==id){
    let lo=0,hi=b.length/width
    while(lo<hi){
      const m=(lo+hi)>>1
      if(b.readUInt32LE(m*width)<id)lo=m+1
      else hi=m
    }
    i=lo*width
    if(i===b.length||b.readUInt32LE(i)!==id)return
  }
  const at=frame.at
  const pos=[4,8,12].map(j=>b.readInt32LE(i+j)/8192)
  const unit=Math.PI/32768
  const yaw=b.readInt16LE(i+16)*unit,grade=b.readInt16LE(i+18)*unit
  const axis=[sin(yaw),cos(yaw)]
  const s=b.readUInt16LE(i+20)/256,h=cos(grade)*s
  const v=[axis[0]*h,s*sin(grade),axis[1]*h]
  return {at,pos,v,axis,grade}
}
// Interpolate each endpoint separately when a pilot interval straddles
// publication. Never extrapolate during a held or missing observation.
function scan(c,now,dt,origin,r,visit,path){
  const pair=bracket(c,now)
  if(!pair)return
  const [a,b]=pair
  const prev=a.at>now-dt?bracket(c,now-dt)[0]:a
  const packet=b.trams
  if(packet){
    records(packet,origin,r,i=>{
      const id=packet.readUInt32LE(i)
      const j=id&1?i:i-width
      const deck=j>=0&&j+2*width<=packet.length&&packet.readUInt32LE(j)+1===packet.readUInt32LE(j+width)?
        carriage(packet,j,true):null
      const end=record(b,id,i),start=record(a,id,i)??end
      const old=prev===a?start:record(prev,id,i)??start
      visit(end,deck?.length??21.6,sample(old,prev===a?end:start,now-dt),sample(start,end,now))
    },path)
    return
  }
  // Directly published chart samples carry an explicit car envelope.
  const at=(k,id)=>k.key===id?k:k.services?.find(q=>q.key===id)
  const each=q=>{
    if(!q.deck||q.pos.some((v,i)=>abs(v-origin[i])>r))return
    const start=at(a,q.key)??q,old=at(prev,q.key)??start
    visit(q,q.deck.length,sample(old,prev===a?q:start,now-dt),sample(start,q,now))
  }
  each(b)
  if(b.services)b.services.forEach(each)
}
function slab(car,relative){
  const {axes,half,local}=car
  let near=-Infinity,far=Infinity,face,sign
  for(let i=0;i<3;i++){
    const u=local[i],v=dot(axes[i],relative),r=half[i]
    if(abs(v)<1e-10){
      if(abs(u)>r)return
      continue
    }
    const s=v<0?1:-1
    const a=(s*r-u)/v
    if(a>near){near=a;face=i;sign=s}
    far=min(far,(-s*r-u)/v)
    if(near>far)return
  }
  if(near>1||far<0)return
  if(near<0){
    // A held frame can already lie inside the protective allowance.
    // Preserve separation or let the pilot leave through the near side.
    let gap=-Infinity
    for(let i=0;i<3;i++){
      const clearance=abs(local[i])-half[i]
      if(clearance>gap){gap=clearance;face=i}
    }
    const normal=mul(axes[face],local[face]<0?-1:1)
    if(dot(normal,relative)>-1e-7)return
    return {fraction:0,normal,gap}
  }
  return {fraction:near,normal:mul(axes[face],sign),gap:sign*local[face]-half[face]}
}
function test(car,motion,horizon){
  const relative=mul(sub(motion,car.velocity),horizon*1e6)
  return slab(car,relative)
}
// Brake only the closing component in the carrier frame. A parallel
// pass keeps its full speed. The moving surface can still push a pilot.
function ease(v,n,limit){
  const offset=limit-dot(v,n)
  return offset>0?add(v,n,offset):v
}
function nearby(time,local,range,dt,path){
  const [x,y,z]=local
  const moon=y>t.span*.5,h=moon?t.span-y:y
  if(t.retired(moon?'lunarrail':'skyrail'))return
  if(abs(h)>2100+range||abs(x)>62000+range||abs(z)>62000+range)return
  const origin=[x,h,moon?-z:z],k=moon?-1:1
  const vector=(x,y,z)=>add(add(mul(t.x,x),t.up,k*y),t.z,k*z)
  const delta=path&&[path[0],k*path[1],k*path[2]]
  if(delta){
    let low=0,high=1
    for(let i=0;i<3;i++){
      const pad=i===1?2132:62032,u=origin[i],d=delta[i]
      if(abs(d)<1e-9){
        if(abs(u)>pad)return
        continue
      }
      const a=(-pad-u)/d,b=(pad-u)/d
      low=max(low,min(a,b));high=min(high,max(a,b))
      if(low>high)return
    }
  }
  let field
  scan(moon?9:8,time,dt,origin,range,(q,length,from,to)=>{
    const [x,z]=q.axis,g=sin(q.grade??0),h=cos(q.grade??0)
    const axes=[vector(x*h,g,z*h),vector(-x*g,h,-z*g),vector(-z,0,x)]
    const rel=vector(...sub(origin,from))
    // Native eye at 1.811 m, roof vents at 2.88 m, sill at .41 m.
    // The inflated side remains clear of the 1.727 m boarding datum.
    const local=axes.map(a=>dot(rel,a))
    local[1]-=1.43
    const car={axes,local,half:[.5*length+.26,1.63,1.44],velocity:mul(vector(...sub(to,from)),1e-6/dt)}
    if(!field)field=[]
    field.push(car)
  },delta)
  return field
}
export function approachVehicles(p,target,dt,fast){
  if(!t.active(p))return
  const local=t.toLocal(p.pos)
  const v=max(speed(target),speed(p.velocity))
  const lift=liftTraffic(p,target,dt,fast,local,v)
  if(lift)target=lift.target
  const horizon=min(1.25,145/max(1,v))
  const range=32+v*horizon
  const field=nearby(p.instrumentTime,local,range,dt)
  if(field&&p.autoLevel!==false)for(const car of field){
    const hit=test(car,target,horizon)??test(car,p.velocity,horizon)
    if(!hit)continue
    const {normal:n,gap}=hit
    const crawl=(.51+1.22*fast+max(0,gap)*(1.12+1.28*fast))*1e-6
    const wall=dot(n,car.velocity)
    target=ease(target,n,wall-crawl)
    p.velocity=ease(p.velocity,n,wall-1.42*crawl)
  }
  // A fast approach can span an entire city. Test the actual segment
  // after thrust and terrain response instead of expanding a spherical
  // broad phase to include thousands of irrelevant vehicles.
  if(dt>horizon)return {field:{local,lift},target}
  if(field||lift)return {field:{cars:field,lift},target}
}
// Sweep the entire segment relative to the moving frame. Project the
// unspent displacement onto the first contact plane, then test adjacent
// cars again. The car's tangent velocity never drags a free aircraft.
export function slideVehicles(p,old,dt,{cars,local,lift}){
  if(lift)slideLift(p,dt,lift)
  if(local){
    const path=sub(t.toLocal(p.pos),local)
    cars=nearby(p.instrumentTime,local,32+hypot(...path),dt,path)
  }
  if(!cars)return
  for(let pass=0;pass<4;pass++){
    let first,body
    const v=mul(sub(p.pos,old),1/dt)
    for(const car of cars){
      const hit=test(car,v,dt)
      if(hit&&(!first||hit.fraction<first.fraction)){first=hit;body=car}
    }
    if(!first)return
    const {normal:n,gap}=first
    const correction=-gap-dot(sub(v,body.velocity),n)*dt*1e6
    p.pos=add(p.pos,n,(correction+.00008)*1e-6)
    p.velocity=ease(p.velocity,n,dot(body.velocity,n))
  }
}
