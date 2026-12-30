// Static people and parked vehicles occupy space before, during and
// after the turn onto the approach path. All coordinates here are metres.
import {alongStreet} from './corridor.mjs'
import {trajectory} from './approach.mjs'
const d=(a,b)=>Math.sqrt((a[0]-b[0])**2+(a[1]-b[1])**2+(a[2]-b[2])**2)
const sub=(a,b)=>a.map((v,i)=>v-b[i])
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const destinations=new WeakMap()
export function occupied(p,others,local,spacing,reserve){
  const blocks=[]
  const place=(pos,radius)=>{
    const start=d(p.pos,pos)*1e6
    if(start>radius-.001)blocks.push({at:local(pos),radius:Math.min(radius+.13,start-.0001)})
  }
  for(const q of others){
    if(q===p||q.sector!==p.sector||d(q.pos,p.pos)>.42)continue
    if(q.mode==='approach'&&q.plan?.body?.id===p.near&&q.plan.habitat!=null){
      // Protect either end of a shared route even when a neighbour's
      // tick in this frame has not yet been evaluated.
      place(q.plan.quay?.path[0].pos??q.pos,1.6)
      let end=q.plan.quay?.end??destinations.get(q.plan)
      if(!end){end=reserve(q);destinations.set(q.plan,end)}
      if(end)place(end.pos,.5*(1.6+spacing(end.pos,24e-6)*1e6))
      continue
    }
    if(q.mode==='approach'||q.mode==='descent'||q.following)continue
    const radius=.5*(1.6+spacing(q.pos,24e-6)*1e6)
    place(q.pos,radius)
  }
  return blocks
}
// A human may step into an aisle after the original survey. Check the
// actual next chord before committing it, even on an otherwise straight
// line. Neighbours already on an approach use the shared clock below.
export function interrupted(p,next,others,spacing){
  if(!others.length)return false
  const v=sub(next,p.pos),speed=dot(v,v)
  for(const q of others){
    if(q===p||q.sector!==p.sector||q.mode==='approach'||q.mode==='descent'||q.following)continue
    const r=sub(q.pos,p.pos),toward=dot(r,v)
    if(toward<=0)continue
    const t=Math.min(1,toward/speed)
    const distance=Math.hypot(r[0]-v[0]*t,r[1]-v[1]*t,r[2]-v[2]*t)
    if(distance<13e-6&&distance<.5*(1.63e-6+spacing(q.pos,24e-6)))return true
  }
  return false
}
export function lineOfFlight(visible,blocks){
  if(!blocks?.length)return visible
  return (a,b,contact)=>{
    let valid=true
    const dx=b[0]-a[0],dy=b[1]-a[1],dz=b[2]-a[2]
    const dd=dx*dx+dy*dy+dz*dz
    for(const {at,radius} of blocks){
      const x=a[0]-at[0],y=a[1]-at[1],z=a[2]-at[2]
      const toward=-(x*dx+y*dy+z*dz),room=x*x+y*y+z*z-radius*radius
      if(room>=0&&(toward<=0||toward*toward<=room*dd))continue
      const u=room<0?0:(toward-Math.sqrt(Math.max(0,toward*toward-room*dd)))/dd
      if(u>=1)continue
      if(!contact)return false
      valid=false
      if(u<(contact.fraction??1)){
        contact.fraction=u
        contact.normal=[(x+u*dx)/radius,(y+u*dy)/radius,(z+u*dz)/radius]
      }
    }
    if(!valid){
      const hit={}
      visible(a,b,hit)
      if(hit.fraction<contact.fraction)Object.assign(contact,hit)
      return false
    }
    return visible(a,b,contact)
  }
}
export function roomAt(point,blocks,roof=Infinity){
  for(const {at,radius} of blocks)roof=Math.min(roof,d(at,point)-radius)
  return roof
}
// A full berth can be shifted sideways on the same floor. Project the
// candidate onto an actual upward-facing hull and keep the original
// line of sight to that landing. A wall behind a pedestrian is solid.
export function nearby(start,end,blocks,gap,visible,terminal){
  const available=q=>roomAt(q,blocks)>=terminal
  if(available(end))return end
  const n=[]
  const floor=gap(end,true,n,.161)<.16&&n[1]>.78
  const azimuth=Math.atan2(start[2]-end[2],start[0]-end[0])
  for(const r of floor?[1.86,2.77,3.8,4.76,6.1,8.4,11.8,15.6,20,27]:[14,21,28,37,48,68]){
    for(let i=0;i<32;i++){
      const a=azimuth+(i%2?1:-1)*Math.ceil(i*.5)*Math.PI/16
      const q=[end[0]+r*Math.cos(a),end[1],end[2]+r*Math.sin(a)]
      if(!available(q))continue
      if(floor){
        const normal=[]
        const altitude=gap(q,true,normal,.32)
        if(altitude<-.22||altitude>.22||!(normal[1]>.9))continue
        q[1]+=.006-altitude
      }
      if(available(q)&&gap(q,true,null,.01)>=0&&visible(end,q))return q
    }
  }
  return null
}

// Two pilots can pass between successive samples. Test their relative
// chord and the two intermediate states of a sequential gateway tick.
function intersect(a,b,c,e){
  const x=a[0]-c[0],y=a[1]-c[1],z=a[2]-c[2]
  const u=b[0]-e[0]-x,v=b[1]-e[1]-y,w=b[2]-e[2]-z
  const t=Math.max(0,Math.min(1,-(x*u+y*v+z*w)/Math.max(1e-14,u*u+v*v+w*w)))
  return (x+t*u)**2+(y+t*v)**2+(z+t*w)**2<1.78**2||
    (b[0]-c[0])**2+(b[1]-c[1])**2+(b[2]-c[2])**2<1.7**2||
    (a[0]-e[0])**2+(a[1]-e[1])**2+(a[2]-e[2])**2<1.7**2
}
const predictions=new WeakMap()
// A block contains both endpoints of each of sixteen consecutive
// chords. This also covers a sequential update in either actor order.
function blocks(path){
  const result=[]
  for(let i=0;i<path.length;i+=16){
    let x=Infinity,y=Infinity,z=Infinity,X=-Infinity,Y=-Infinity,Z=-Infinity
    for(let k=i;k<=i+16&&k<path.length;k++){
      const p=path[k]
      x=Math.min(x,p[0]);y=Math.min(y,p[1]);z=Math.min(z,p[2])
      X=Math.max(X,p[0]);Y=Math.max(Y,p[1]);Z=Math.max(Z,p[2])
    }
    result.push({x,y,z,X,Y,Z})
  }
  return result
}
function crossing(a,b,offset){
  const end=Math.min(a.out.length,b.out.length-offset)
  let j=1
  while(j<end){
    const i=(j-1)>>4,k=Math.max(0,j-1+offset)>>4
    const limit=Math.min(end,17+16*i,17+16*k-offset)
    const l=a.blocks[i],r=b.blocks[k]
    if(l.X+1.781<r.x||r.X+1.781<l.x||l.Z+1.781<r.z||r.Z+1.781<l.z||l.Y+1.781<r.y||r.Y+1.781<l.y){
      j=limit
      continue
    }
    for(;j<limit;j++){
      const t=j+offset
      if(intersect(a.out[j-1],a.out[j],b.out[Math.max(0,t-1)],b.out[Math.max(0,t)]))return true
    }
  }
  return false
}
function samples(plan,step,visible){
  const {path,view,length}=plan
  let track=predictions.get(plan)
  if(track?.step!==step){
    const clear=lineOfFlight(visible,plan.blocks)
    const copy={...plan,index:0,here:null}
    track={step,out:[path[0].q]}
    const progress=trajectory(length,view.near)
    for(let i=1;i<=1+Math.ceil(view.duration/step);i++){
      const t=Math.min(1,i*step/view.duration)
      const q=alongStreet(copy,progress(t)*length,clear,true)
      track.out.push(q??path.at(-1).q)
      if(!q)break
    }
    track.blocks=blocks(track.out)
    predictions.set(plan,track)
  }
  return track
}
export function schedule(p,plan,others,dt,visible){
  const active=others.filter(q=>q!==p&&q.mode==='approach'&&q.sector===p.sector&&
    q.plan?.quay&&q.plan.body.id===p.near)
  if(!active.length)return
  const step=Math.max(dt,1/120)
  const mine=samples(plan,step,visible)
  // Keep the predicted poses in the original street frame. A negative
  // index means that the neighbour is still waiting at the first pose.
  const traffic=active.map(q=>{
    const age=q.plan.quay.time-(q.instrumentTime===p.instrumentTime?dt:0)
    return {path:samples(q.plan.quay,step,visible),index:Math.round(age/step)}
  })
  const latest=Math.max(0,...traffic.map(a=>a.path.out.length-a.index))
  for(let delay=0;delay<=latest;delay+=Math.max(1,Math.round(.044/step))){
    const conflict=traffic.some(({path,index})=>crossing(mine,path,index+delay))
    if(!conflict){plan.time=-delay*step;return}
  }
  plan.time=-latest*step
}
