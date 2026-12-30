// The two moving guides share the solver's displaced line. Distances
// are metres. The public pilot frame uses Mm and the gateway clock.
import * as t from './tether.mjs'
import * as trunk from './trunk-contact.mjs'
import {field} from './landing.mjs'
import {lines} from './lift-clearance.mjs'
import {ties} from './lift-ties.mjs'
const {abs,min,max,hypot,sqrt}=Math
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const add=(a,b,k=1)=>[a[0]+b[0]*k,a[1]+b[1]*k,a[2]+b[2]*k]
const sub=(a,b)=>add(a,b,-1)
const mul=(v,k)=>[v[0]*k,v[1]*k,v[2]*k]
const unit=(x,y,z)=>mul([x,y,z],1/hypot(x,y,z))
const world=([x,y,z])=>add(add(mul(t.x,x),t.up,y),t.z,z)
const floor=(v,n,low)=>dot(v,n)<low?add(v,n,low-dot(v,n)):v
const at=(line,y)=>line.on(max(0,min(t.span,y)))
const radius=4.61,height=49.78
const edge=t.lineOnly?0:116
// A returning crosshead moves sideways between the landing piers.
// Leave through a clear opening while it is still approaching instead
// of being carried along and squeezed against the stationary platform.
function across(scope,p,id,rate,dt){
  const {before,u,y,w}=scope
  const x=t.track(id,before.time)
  const end=t.track(id,before.time+rate*1.35)
  if(abs(x-end)<1e-5)return false
  if(abs(w)>=4.79)return dot(scope.target,t.z)*w>=0
  const sign=end>x?1:-1
  const span=sqrt(max(0,4.79**2-w*w))
  if(sign*(u-x)<0||sign*(u-end)>span)return false
  const site=y>t.span*.5?2:1,base=site===1?55:t.span-55
  const town=field(site)
  const a=[u,y-base,w],towards=w<0?-1:1
  let low=0,high=1.35
  for(let i=0;i<8;i++){
    const at=.5*(low+high)
    if(sign*(u-t.track(id,before.time+rate*at))>span)low=at
    else high=at
  }
  for(const dz of [towards,-towards])for(const dy of [0,.38,-.38,.87,-.87,1.42,-1.42]){
    const b=[u,a[1]+dy,4.85*dz]
    if(!town.clearSegment(a,b))continue
    const length=hypot(dy,b[2]-w)
    const n=world([0,dy/length,(b[2]-w)/length])
    const speed=length*1e-6/max(dt,.56*high)
    scope.target=floor(scope.target,n,speed)
    p.velocity=floor(p.velocity,n,speed)
    return true
  }
  return false
}
// Aim for the outside of an approaching express car. The regular
// elevator climb keeps its current bearing if the lane is already free.
export function liftTraffic(p,target,dt,fast,local,speed){
  const [x,y,z]=local
  const gap=max(1.34*min(160,speed),speed*dt)+78
  if(y< -gap||y>t.span+gap||abs(x)>2e5+gap||abs(z)>2e5+gap)return
  if(t.trunk){
    const outside=hypot(x,z)>35800
    const radius=outside?trunk.roomAt(local):trunk.roomBeside(local)??1.55
    if(hypot(x,z)>trunk.outer+gap)return
    if(p.autoLevel!==false){
      // Look ahead along actual motion. Brake its closing component,
      // never a parallel passage through a clear lane.
      const close=v=>{
        const length=hypot(...v)*1e6
        if(length<=1)return v
        const reach=min(.85,90000/length)
        const move=[dot(v,t.x),dot(v,t.up),dot(v,t.z)]
        const hit=trunk.contact(local,add(local,move,reach*1e6),radius)
        if(!hit)return v
        const n=world(hit.n),closing=-dot(v,n)
        const limit=(1.2+fast*2.7)*1e-6+closing*hit.t
        return floor(v,n,-limit)
      }
      target=close(target)
      p.velocity=close(p.velocity)
    }
    return {start:local,radius,target}
  }
  const now=t.line(p.instrumentTime)
  if(!now)return
  const before=t.line(p.instrumentTime-dt)
  const base=at(before,y)
  const u=x-base[0],w=z-base[2]
  if(abs(u)>gap||abs(w)>gap)return
  const scope={before,now,base,y,u,w,target}
  if(t.lineOnly)return scope
  if(abs(u)>100||abs(w)>100)return scope
  const rate=(now.time-before.time)/dt
  const vy=dot(target,t.up)*1e6
  for(let id=0;id<12;id++){
    const cy=t.carriage(id,before.time)+.5
    const next=t.carriage(id,before.time+rate*1.35)+.5
    const dy=y-cy,sign=dy<0?-1:1
    const room=abs(dy)-height
    const closing=sign*((next-cy)/1.35-vy)
    if(room<=0&&(y<112||y>t.span-112)&&across(scope,p,id,rate,dt))continue
    // A passing express can cross the entire visible area in one
    // step. Even with guidance off, resolve that contact over the
    // available time so an idle observer is never flung up the line.
    if(p.autoLevel===false&&(!(room>0)||closing<360))continue
    if(room>max(0,closing*1.35)+3)continue
    let eta=room>0&&closing>0?min(1.35,room/closing):0
    // At full speed the clock can advance by several kilometres per
    // frame. Resolve the crossing time and the sway at that height.
    // The latest committed line is held if the next one is pending.
    for(let i=0;i<2&&eta>1e-5;i++){
      const step=t.carriage(id,before.time+rate*eta)+.5-cy
      const rateY=sign*(step/eta-vy)
      if(rateY<=0)break
      eta=min(1.35,room/rateY)
    }
    const future=eta>0?t.line(p.instrumentTime-dt+eta):before
    const delta=eta>0?sub(at(future,y+vy*eta),base):[0,0,0]
    const lane=t.track(id,before.time+rate*eta)
    const dx=u-lane-delta[0],dz=w-delta[2],r=hypot(dx,dz)
    if(room<0&&r<radius)continue
    const n=world(r>.002?[dx/r,0,dz/r]:[.382683432365,0,.923879532511])
    const velocity=(t.track(id,now.time)-t.track(id,before.time))/dt
    const wall=velocity*dot(n,t.x)
    const clear=r-radius
    const slow=.74+1.6*fast+max(0,clear)*(1.26+fast)
    let lateral=room>0&&closing>1?(5.05-r)/max(.09,.79*eta):-slow
    if(room>0&&closing<=1)continue
    // Inside a hollow collar there is no room beside an express car.
    // Clear the nearer lip on a diagonal before crossing the inner rim.
    if(room>0&&r<4.548){
      const k=Math.round((y-32)/192),h=y-(192*k+32)
      const low=k%16===0?-11.24:-1.47,high=1.48
      if(k>0&&192*k+32<t.span-edge&&h>low&&h<high){
        const side=high-h<h-low?1:-1
        const direction=mul(t.up,side)
        const step=min(high-h,h-low)/max(.02,4.548-r)
        lateral=(4.93-r)/max(.075,.924*eta)
        const rise=step*lateral*1e-6
        scope.target=floor(scope.target,direction,rise)
        p.velocity=floor(p.velocity,direction,rise)
      }
    }
    // A perpendicular escape remains a few metres at full line speed.
    // Avoid inheriting that speed from an approaching end shield.
    const limit=room>0?max(-slow,lateral):wall-slow
    scope.target=floor(scope.target,n,limit*1e-6)
    p.velocity=floor(p.velocity,n,(limit<0?1.38*limit:limit)*1e-6)
  }
  if(p.autoLevel!==false){
    const ahead=min(.97,116/max(1,speed))
    const v=scope.target
    const end=add(local,[dot(v,t.x),dot(v,t.up),dot(v,t.z)],ahead*1e6)
    const hit=structure(scope,end)
    if(hit){
      const n=world(hit.n)
      const wall=dot(hit.travel,hit.n)*1e-6/dt
      const gap=max(0,(wall-dot(v,n))*ahead*hit.first)
      const crawl=(.51+1.24*fast)*1e-6+(1.13+1.27*fast)*gap
      scope.target=floor(v,n,wall-crawl)
      p.velocity=floor(p.velocity,n,wall-1.42*crawl)
    }
  }
  return scope
}
// A capped cylinder swept in its own moving frame. Keep the first
// contact plane for the entire step. Otherwise a single long frame
// can pass through a strand and end up outside on the opposite side.
function cylinder(a,v,r,half){
  const [x,y,z]=a,[dx,dy,dz]=v
  let lo=-Infinity,hi=Infinity
  const d=dx*dx+dz*dz,m=x*dx+z*dz,c=x*x+z*z-r*r
  if(d<1e-16){
    if(c>0)return
  }else{
    const disc=m*m-c*d
    if(disc<=0)return
    const s=sqrt(disc)
    lo=(-m-s)/d;hi=(-m+s)/d
  }
  let bottom=-Infinity,top=Infinity
  if(abs(dy)<1e-10){
    if(abs(y)>half)return
  }else{
    const u=(-half-y)/dy,w=(half-y)/dy
    bottom=min(u,w);top=max(u,w)
  }
  const first=max(lo,bottom)
  if(first>1||min(hi,top)<max(0,first))return
  if(first<0)return
  const cap=bottom>lo
  let n
  if(!cap)n=unit(x+first*dx,0,z+first*dz)
  else{
    const sign=dy<0?1:-1
    n=[0,sign,0]
    // At a high-speed crossing the nearest safe separating plane can
    // run from the old eye to the rim. It redirects the pilot sideways
    // instead of imparting the full axial motion of the carriage.
    const radial=hypot(x,z),room=abs(y)-half
    if(abs(dy)>4&&room>.02){
      const p=radial>.001?[x/radial,0,z/radial]:[.382683432365,0,.923879532511]
      n=unit(p[0]*room,sign*max(.0001,r-radial+.001),p[2]*room)
    }
  }
  const support=half*abs(n[1])+r*hypot(n[0],n[2])
  const correction=support-dot(add(a,v),n)
  if(correction>0)return {n,first,correction}
}
// The end halls and intermediate service galleries share the cable
// displacement at their own floor. Sweep the entire step in that frame
// so the eye cannot pass through a window between two long frames.
function structure(scope,local){
  const {before,now,base,y,u,w}=scope
  const low=min(y,local[1]),high=max(y,local[1])
  const old=[base[0]+u,y,base[2]+w]
  let best
  function test(h,site,type){
    const start=before.on(h),end=now.on(h)
    const a=sub(old,start),b=sub(local,end)
    if(min(a[0],b[0])>41||max(a[0],b[0])< -41||min(a[2],b[2])>28||max(a[2],b[2])< -28)return
    const hit={fraction:best?.first??1}
    if(type!==undefined)ties(a,b,type,hit)
    if(site!==null)field(site).clearSegment(a,b,hit)
    if(!hit.normal)return
    const {fraction:first,normal:n}=hit
    best={n,first,correction:-(1-first)*dot(sub(b,a),n),travel:sub(end,start)}
  }
  if(low<121&&high>5)test(55,1)
  if(high>t.span-121&&low<t.span-5)test(t.span-55,2)
  if(low<120&&high>113)test(118,null,1)
  if(high>t.span-120&&low<t.span-113)test(t.span-118,null,2)
  const start=max(1,Math.ceil((low-60)/192)),end=min(Math.ceil((t.span-edge-32)/192)-1,Math.floor((high-12)/192))
  const delta=local[1]-y,dir=delta<0?-1:1
  // A boosted axial step may span thousands of brackets. Cull whole
  // runs with conservative bounds on both time samples of the cable.
  function run(begin,end){
    const low=begin*192+12,high=end*192+60
    const box=[Infinity,-Infinity,Infinity,-Infinity]
    before.bounds(low,high,box)
    now.bounds(low,high,box)
    const f=max(0,min(1,(low-y)/delta)),g=max(0,min(1,(high-y)/delta))
    const dx=local[0]-old[0],dz=local[2]-old[2]
    const x=old[0]+min(f*dx,g*dx)-box[1],X=old[0]+max(f*dx,g*dx)-box[0]
    const z=old[2]+min(f*dz,g*dz)-box[3],Z=old[2]+max(f*dz,g*dz)-box[2]
    if(x>41||X< -41||z>23||Z< -23)return 0
    if(x>17||X< -17||z>7||Z< -7)return 16
    const side=x>0?9.4:-9.4
    if(max((x-side)**2,(X-side)**2)+max(z*z,Z*Z)<4.4**2)return 0
    return 1
  }
  const grouped=end-start>=16
  let batch,skip=1
  for(let i=dir<0?end:start;i>=start&&i<=end;i+=dir){
    const level=i*192+32
    if(best&&dir*(level-y)-28>best.first*abs(delta))break
    if(grouped){
      if(batch===undefined||dir*(i-batch)>0){
        batch=dir>0?min(end,i+63):max(start,i-63)
        skip=run(min(i,batch),max(i,batch))
      }
      if(!skip){i=batch;continue}
      if(skip===16&&i%16!==0)continue
    }
    if(i%16===0)test(level,0,3)
    else if(level+8.5>=low&&level-2.5<=high)test(level,null,0)
  }
  return best
}
function firstBarrier(scope,local){
  const {before,now,base,y,u,w}=scope
  const axis=at(now,local[1])
  const end=sub(local,axis)
  const drift=[axis[0]-base[0],0,axis[2]-base[2]]
  const low=min(y,local[1]),high=max(y,local[1])
  const move=[end[0]-u,local[1]-y,end[2]-w]
  const pass=max(0,min(1,-(u*move[0]+w*move[2])/max(1e-12,move[0]**2+move[2]**2)))
  if(hypot(u+pass*move[0],w+pass*move[2])>48)return
  let best=t.lineOnly?undefined:structure(scope,local)
  function cast(x,h,z,r,len,shift){
    if(max(h,h+shift[1])+len<low||min(h,h+shift[1])-len>high)return
    const hit=cylinder([u-x,y-h,w-z],sub(move,shift),r,len)
    if(hit&&(!best||hit.first<best.first))best={...hit,travel:add(drift,shift)}
  }
  if(!t.lineOnly)for(let id=0;id<12;id++){
    const a=t.carriage(id,before.time),b=t.carriage(id,now.time)
    if(max(a,b)+51<low||min(a,b)-51>high)continue
    const x=t.track(id,before.time)
    cast(x,a+.5,0,radius,height,[t.track(id,now.time)-x,b-a,0])
  }
  if(high>edge&&low<t.span-edge){
    const fixed=[0,0,0],h=t.span*.5
    const section=now.section(max(edge,min(t.span-edge,y)))
    for(const [x,z,r,kind] of lines){
      if(kind===1&&!section.air)continue
      cast(x,h,z,(kind===2?section.taper:r)+.176,h-edge,fixed)
    }
    if(t.lineOnly)return best
    // Each service station has a pair of pressurised drums with two
    // outboard pods per side. Their guides have an open central bore.
    const start=max(1,Math.ceil((low-60)/3072)),end=min(Math.ceil((t.span-edge-32)/3072)-1,Math.floor((high-12)/3072))
    for(let i=start;i<=end;i++){
      const level=i*3072+32
      for(const s of [-1,1]){
        cast(24*s,level-1.6,0,5.08,17.65,fixed)
        for(const z of [-16,16])cast(24*s,level-4.2,z,4.52,10.56,fixed)
      }
    }
  }
  return best
}
export function restoreTrunk(p){
  if(!t.trunk||!t.active(p))return false
  const local=t.toLocal(p.pos),pad=hypot(local[0],local[2])>35800?trunk.roomAt(local):trunk.roomBeside(local)??1.55
  const next=trunk.settle(trunk.traffic(local,p.instrumentTime,0,pad)??local,pad)
  if(next===local)return false
  p.pos=t.toGlobal(next)
  p.velocity=[0,0,0]
  return true
}
export function slideLift(p,dt,scope){
  if(t.trunk){
    const {start,radius}=scope
    const a=t.toLocal(p.pos),b=trunk.traffic(a,p.instrumentTime,dt,radius)??a
    const v=[dot(p.velocity,t.x),dot(p.velocity,t.up),dot(p.velocity,t.z)]
    const hit=trunk.sweepFor(p,start,b,v,radius,dt)
    if(hit){
      p.pos=t.toGlobal(hit.pos)
      p.velocity=world(hit.velocity)
    }else if(a!==b)p.pos=t.toGlobal(b)
    return
  }
  for(let i=0;i<=5;i++){
    const goal=t.toLocal(p.pos)
    const hit=firstBarrier(scope,goal)
    if(!hit)return
    const n=world(hit.n)
    p.velocity=floor(p.velocity,n,dot(hit.travel,hit.n)*1e-6/dt)
    if(i===5){
      // In a corner, alternating projections can introduce another
      // contact. Keep the already swept length in that contact frame.
      const {base,u,y,w}=scope
      const from=add([base[0]+u,y,base[2]+w],hit.travel)
      const move=sub(goal,from)
      const q=max(0,hit.first-.00018/max(.00018,hypot(...move)))
      p.pos=t.toGlobal(add(from,move,q))
      return
    }
    p.pos=add(p.pos,n,(hit.correction+.00008)*1e-6)
  }
}
