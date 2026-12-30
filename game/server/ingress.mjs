// All path samples use metres in one car or landing frame. The final
// crossing is released by the same committed gate as a walking passenger.
import * as t from './tether.mjs'
import {nextService,bracket} from './rail.mjs'
import {stops,surveyed} from './municipal.mjs'
import {districtRoute,plateRise} from './district-route.mjs'
import {arrival} from './landing.mjs'
import {deckSlot} from './boarding.mjs'
import {lineOfFlight} from './berths.mjs'
import {approach,progress,sightline} from './approach.mjs'
const {abs,min,max,hypot,sin,cos,atan2,PI}=Math
const theta=3*PI/8
const delta=(a,b)=>atan2(sin(a-b),cos(a-b))
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const add=(a,b,k=1)=>a.map((v,i)=>v+k*b[i])
const sub=(a,b)=>add(a,b,-1)
const len=a=>hypot(...a)
const smooth=t=>t<=0?0:t>=1?1:t*t*(3-2*t)
const axis=(d,up,x,y,z)=>d.dx.map((v,i)=>x*v+y*up[i]+z*d.dz[i])
function position(origin,pose,x,y,z){
  return add(origin,axis(pose.deck,pose.up,x,y,z),1e-6)
}
function relative(pos,origin,pose){
  const v=sub(pos,origin)
  return [pose.deck.dx,pose.up,pose.deck.dz].map(e=>dot(e,v)*1e6)
}
// A train gives the camera a fixed coordinate system, independent of
// the signed direction and its changes at the two terminals.
function centre(pose){
  return position(pose.eye,pose,-pose.deck.u,0,-pose.deck.v)
}
function plannedStop(line,id,time,slot){
  const y=t.carriage(id,time)
  const place=line.on(y)
  place[0]+=t.track(id,time)
  if(slot>=8)place[1]-=4.12
  return t.toGlobal(place)
}
// Use the two physical ends of the committed line. The train may be
// several hundred metres from either platform when a ticket is booked.
// The waiting point must stay on the platform throughout that interval.
function trainStop(p,a,pose,origin){
  const d=pose.deck
  const ends=stops(pose.body,d.tag)
  if(!ends||Math.abs(ends[6]-d.length)>.01)return
  const list=bracket(pose.body===2?9:8,p.instrumentTime)
  const head=list?.[1]
  const car=head?.key===d.tag?head:head?.services?.find(k=>k.key===d.tag)
  if(!car)return
  const near=add(ends.slice(0,3),pose.up,1.811e-6)
  const far=add(ends.slice(3,6),pose.up,1.811e-6)
  const span=sub(far,near)
  const along=dot(sub(origin,near),span)/dot(span,span)
  const error=len(sub(origin,add(near,span,along)))
  if(error>.075e-6||along<-.002||along>1.002)return
  const side=along<.5?0:1
  const end=side?far:near
  if(car.speed<.05&&len(sub(origin,end))<.09e-6){
    const time=p.instrumentTime
    const reach=1.e6*len(sub(p.pos,end))
    const arrival=max(2.2,.65+.345*Math.log1p(reach/3))
    const remaining=(d.length>20?9.6:6.6)-(time-(car.opened??time))
    if(!car.observed||arrival<remaining)return end
    return side?near:far
  }
  const direction=car.v[0]*car.axis[0]+car.v[2]*car.axis[1]
  return direction*dot(span,d.dx)>0?far:near
}
// The rail passenger's eye is 1.397 m above the plate. The public
// street envelope is 1.770 m high to the eye. Include the maximum
// guideway grade at the shoulders before handing off to the plate.
function towardPlatform(p,a,pose,origin,candidate){
  const d=pose.deck,gate=candidate.gate.slice()
  gate[1]+=plateRise
  const goal=position(origin,pose,...gate)
  const relativeToCar=q=>relative(q,origin,pose)
  const size=[d.length*.5+.17,1.61,1.29]
  const visible=(u,v)=>clear(relativeToCar(u),relativeToCar(v),size)
  const axis=pose.body===2?t.up.map(x=>-x):t.up
  const route=districtRoute(p.pos,goal,pose.body,axis,p.near,visible)
  if(route?.blocked)return
  candidate.platform=true
  return route?route.path.map(relativeToCar):[relativeToCar(p.pos),gate]
}
function party(p,a,others,lift){
  if(a.party!==undefined)return a.party
  let rank=0,size=1
  for(const q of others){
    const plan=q.order??q.plan?.landing?.order??q.plan
    const travelling=a.ticket&&q.order?.follow===a.ticket.pilot
    if(q===p||lift&&!travelling&&(deckSlot(q,plan)>=8)!==(deckSlot(p,a)>=8))continue
    if(a.ticket&&plan?.ticket&&a.ticket.tag!==plan.ticket.tag)continue
    if(!travelling&&q.order?.terminal!==a.terminal&&q.plan?.landing?.order?.terminal!==a.terminal&&
      (q.plan?.terminal!==a.terminal||q.plan?.attached))continue
    if(q.id<p.id)rank++
    size++
  }
  a.party=size>1?{end:rank%2?1:-1,row:rank>>1,size}:null
  return a.party
}
export function pickup(p,a,time,others){
  if(t.retired(a.terminal))return
  if(!a.attached&&a.vehicle==null&&t.riding(a.terminal)){
    const q=t.toLocal(p.pos)
    const chart=a.terminal==='lunarrail'?[q[0],t.span-q[1],-q[2]]:q
    const riding=others.find(q=>q!==p&&q.plan?.terminal===a.terminal&&q.plan.vehicle!=null&&!q.plan.attached)
    a.vehicle=a.ticket?.tag??riding?.plan.vehicle??nextService(a.terminal,time,chart,p.slot,party(p,a,others,false)?.size??1,!!surveyed)
  }
  if(a.terminal!=='climber'||a.attached)return
  const line=t.line(time)
  if(!line)return
  const now=line.time
  if(a.boardAt!=null){
    if(now<=a.boardAt+9)return
    a.index=a.ingress=a.berth=null
    a.party=null
  }
  const group=party(p,a,others,true)
  const pin=a.ticket?.tag??a.index
  if(a.ticket){
    // The pressure window is just .20 s at the gateway clock. Assign
    // one walker to each door on that floor at every physical exchange.
    // Missing a stop must not take another party's reserved wing.
    // Exclude the current instant when there isn't time to get there.
    const booked=[]
    for(const q of others){
      const b=q.plan
      if(q===p||b?.terminal!=='climber'||b.index!==pin||b.attached||b.boardAt==null||
         (deckSlot(q,b)>=8)!==(deckSlot(p,a)>=8))continue
      booked.push({when:b.boardAt,end:b.ingress?.end??b.party?.end})
    }
    let stop=now+t.lock(pin,now).arrival*40,row=0
    const windows=booked.length+(group?.row??0)+4
    for(;row<windows;row++){
      if(row>=(group?.row??0)){
        const range=1e6*len(sub(p.pos,plannedStop(line,pin,stop,deckSlot(p,a))))
        if(stop-now>=40*max(3.1,.64+.345*Math.log1p(range/3))){
          let left=true,right=true
          for(const b of booked)if(abs(b.when-stop)<10){
            if(b.end!==1)left=false
            if(b.end!==-1)right=false
          }
          if(left||right){
            if(group||!left||!right||row>=2){
              const end=left&&right?group?.end??-1:left?-1:1
              a.party={end,row,size:group?.size??1}
            }
            break
          }
        }
      }
      const after=stop+11
      stop=after+t.lock(pin,after).arrival*40
    }
    if(row===windows)return
    a.index=pin
    a.boardAt=stop
    return
  }
  const options=[]
  for(let id=0;id<12;id++){
    if(pin!=null&&pin!==id)continue
    // Allow time to reach the next boarding point. Reconsider the next
    // pressure cycle if a distant approach consumes the current one.
    let lead=pin!=null?0:3
    for(let i=0;i<4;i++){
      const after=now+40*lead
      const wait=lead+t.lock(id,after).arrival
      const stop=now+40*wait
      const range=1e6*len(sub(p.pos,plannedStop(line,id,stop,deckSlot(p,a))))
      const needed=max(3.1,.64+.345*Math.log1p(range/3))
      if(pin==null&&wait+.05<needed){lead=needed;continue}
      const cost=wait+min(42,range*4.5e-6)
      options.push({cost,at:stop,id})
      if(!group||pin!=null)break
      lead=wait+.72
    }
  }
  options.sort((a,b)=>a.cost-b.cost)
  const stop=options[group?.row??0]??options[0]
  if(!stop)return
  a.boardAt=stop.at
  a.index=stop.id
}
// Exact line clearance against the passenger compartment. Use points
// along the upper edge to reach a door on the far side of the car.
function clear(a,b,h){
  let low=0,high=1
  for(let i=0;i<3;i++){
    const step=b[i]-a[i]
    if(abs(step)<1e-8){
      if(abs(a[i])>=h[i])return true
      continue
    }
    const l=(-h[i]-a[i])/step,r=(h[i]-a[i])/step
    low=max(low,min(l,r));high=min(high,max(l,r))
    if(low>=high)return true
  }
  return false
}
function railRoute(from,goal,d,people){
  const half=.5*d.length
  const h=[half+.17,1.61,1.29]
  const visible=lineOfFlight((a,b)=>clear(a,b,h),people)
  if(visible(from,goal))return [from,goal]
  const points=[from,goal]
  if(people){
    points.push([goal[0],goal[1],goal[2]+d.side*.79])
    for(const {at} of people.slice(0,3)){
      for(let j=0;j<3;j++)for(const turn of [-1,1]){
        const q=at.slice()
        q[j]+=turn*.71
        points.push(q)
      }
    }
  }
  for(const z of [-1.57,1.57]){
    points.push([goal[0],1.91,z])
    for(const x of [-half-.55,half+.55]){
      points.push([x,1.91,z],[x,0,z])
    }
  }
  const costs=points.map(()=>Infinity),closed=[],back=[]
  costs[0]=0
  for(;;){
    let u=-1
    for(let i=0;i<points.length;i++)if(!closed[i]&&costs[i]<(u<0?Infinity:costs[u]))u=i
    if(u<0)return null
    if(u===1){
      const path=[]
      for(let i=1;i!=null;i=back[i])path.unshift(points[i])
      return path
    }
    closed[u]=true
    for(let i=1;i<points.length;i++){
      if(closed[i])continue
      const via=costs[u]+len(sub(points[i],points[u]))
      if(via<costs[i]&&visible(points[u],points[i])){
        costs[i]=via;back[i]=u
      }
    }
  }
}
function liftRoute(from,gate,lower){
  const path=[from]
  // The lower deck cannot be reached by dropping through the upper
  // occupants. Descend beside the edge of the fixed plate, then step
  // across at the correct height. Use separate approaches per level.
  const sign=gate[2]<0?-1:1
  const goal=[(lower ? .61 : from[1]<0 ? -.63 : 3.37)*sign,0,gate[2]]
  const angle=atan2(goal[2],goal[0])
  const radius=hypot(from[0],from[2])
  // A vertical arrival must leave the shaft centre before descending.
  // Never run lengthwise through the swept volume of the car.
  if(radius<4.96)path.push([goal[0],from[1],goal[2]])
  else{
    const first=atan2(from[2],from[0])
    const turn=delta(angle,first)
    const n=Math.ceil(abs(turn)/.79)
    for(let i=1;i<n;i++){
      const yaw=first+i*turn/n
      path.push([5.18*cos(yaw),from[1]*(1-i/n),5.18*sin(yaw)])
    }
  }
  path.push(goal,gate)
  return path
}
function target(origin,pose,g){
  const eye=position(origin,pose,...g.gate)
  const aim=position(eye,pose,-g.x*3,-.17,-g.z*3)
  return {eye,aim,up:pose.up,street:true}
}
function neighbours(p,a,d,others){
  const feet=[]
  for(const q of others){
    if(q===p||d.lift&&(deckSlot(q)>=8)!==(deckSlot(p,a)>=8))continue
    const b=q.passenger??q.plan
    if(b?.terminal!==a.terminal||!b.attached||b.u==null||b.tag!==d.tag)continue
    feet.push({u:b.u,v:b.v,id:q.id,moving:b.queued||b.moving||b.ingress})
  }
  return feet
}
function portal(d,end){
  const x=d.lift?end*cos(theta):0,z=d.lift?end*sin(theta):d.side
  const u=d.lift?0:end*(.5*d.length-2.49-.326)
  const r=d.lift?5.18:1.727
  return {x,z,u,r,gate:[u+r*x,0,r*z]}
}
// Leave everyone on the same supported floor. If a quiet passenger
// is standing at the door, find the least displacement that opens
// the gate without changing the order of neighbours in the aisle.
function makeRoom(d,g,feet){
  const result={}
  if(d.lift){
    const angle=atan2(g.z,g.x)
    for(const f of feet){
      const bearing=delta(atan2(f.v,f.u),angle)
      if(abs(bearing)<.173&&!f.moving)result[f.id]=angle+(bearing<0?-.182:.182)
    }
    return result
  }
  if(g.host)return {[g.host.id]:g.host.u}
  if(!feet.some(f=>abs(f.u-g.u)<.436))return result
  const row=feet.slice().sort((a,b)=>a.u-b.u)
  const length=d.length*.5-1.855
  const stride=.425,buffer=.456
  let best=Infinity
  for(let turn=0;turn<=row.length;turn++){
    const out=[]
    let low=g.u+buffer,high=g.u-buffer,cost=0
    if(turn&&high-(turn-1)*stride< -length||turn<row.length&&low+(row.length-turn-1)*stride>length)continue
    for(let i=turn-1;i>=0;i--){
      out[i]=max(-length+i*stride,min(high,row[i].u))
      high=out[i]-stride
    }
    for(let i=turn;i<row.length;i++){
      out[i]=min(length-(row.length-i-1)*stride,max(low,row[i].u))
      low=out[i]+stride
    }
    for(let i=0;i<row.length;i++){
      const dist=out[i]-row[i].u
      if(row[i].moving&&abs(dist)>.001)cost=Infinity
      cost+=dist*dist
    }
    if(cost<best){
      best=cost
      for(let i=0;i<row.length;i++)result[row[i].id]=out[i]
    }
  }
  return result
}
// Stop at the nearest reachable point to the requested standing
// place. A booked seat beyond a stationary person is not reachable
// by passing straight through them in a one-person aisle.
function seat(d,g,feet,goal){
  const angle=atan2(g.z,g.x)
  let low=-Infinity,high=Infinity
  for(const f of feet){
    if(d.lift){
      const r=hypot(f.u,f.v)
      if(abs(r-3.1)>.422)continue
      const gap=delta(atan2(f.v,f.u),angle)
      if(abs(gap)<.141)return
      low=max(low,(gap<0?gap:gap-2*PI)+.14)
      high=min(high,(gap>0?gap:gap+2*PI)-.14)
    }else{
      if(abs(f.u-g.u)<.414)return
      if(f.u<g.u)low=max(low,f.u+.419)
      else high=min(high,f.u-.419)
    }
  }
  if(d.lift){
    const arc=max(low,min(high,delta(atan2(goal.v,goal.u),angle)))
    return {u:3.1*cos(angle+arc),v:3.1*sin(angle+arc)}
  }
  return {u:max(low,min(high,goal.u)),v:0}
}
function start(p,a,pose,origin,others){
  const d=pose.deck
  const from=relative(p.pos,origin,pose)
  const side=d.lift?from[0]*cos(theta)+from[2]*sin(theta):a.berth.u||from[0]
  const group=party(p,a,others,d.lift)
  const first=group?.end??(side<0?-1:1)
  const feet=neighbours(p,a,d,others)
  let g,best=Infinity
  for(const sign of group?[first]:[first,-first]){
    const candidate=portal(d,sign)
    if(group&&!d.lift){
      candidate.row=group.row
      candidate.gate[1]=.69*group.row
      if(a.ticket&&feet.length===1&&feet[0].id===a.ticket.pilot&&!feet[0].moving){
        // Fill the two files away from a resident. Keep their place
        // whenever each side has enough room between it and the sill.
        const left=Math.ceil(group.size/2),right=group.size-left
        const extent=n=>.429*(d.length<11?min(5,n):n)+.425
        const edge=abs(candidate.u)
        const u=max(-edge+extent(left),min(edge-extent(right),feet[0].u))
        candidate.host={id:feet[0].id,u}
      }
    }
    const route=d.lift?arrival(origin,from,candidate.gate,p,others):
      a.stop?towardPlatform(p,a,pose,origin,candidate):railRoute(from,candidate.gate,d)
    const path=d.lift&&route===undefined?liftRoute(from,candidate.gate,deckSlot(p,a)>=8):route
    if(!path)continue
    const spot=seat(d,candidate,feet,a.berth)
    const miss=spot?hypot(spot.u-a.berth.u,spot.v-a.berth.v):10
    const foot=d.lift?3.1*abs(delta(atan2(a.berth.v,a.berth.u),atan2(candidate.z,candidate.x))):abs(a.berth.u-candidate.u)
    const cost=1.84*miss+.13*min(40,len(sub(candidate.gate,from)))+.37*foot
    if(cost<best){best=cost;g={...candidate,path,elapsed:0,walk:0,end:sign}}
  }
  if(!g)return
  trace(p,g,origin,pose)
  if(g.row!=null&&group.size>2){
    g.approach.duration=max(g.approach.duration,3.35)
    g.elapsed=-(a.ticket ? .62 : .38)*g.row
  }
  if(d.lift&&group)g.elapsed=-.29*(deckSlot(p,a)<8)-.25*(g.end>0)-.12*group.row
  return g
}
function trace(p,g,origin,pose){
  const {path}=g
  let distance=0
  g.steps=path.map((q,i)=>{
    if(i)distance+=len(sub(q,path[i-1]))
    return distance
  })
  g.distance=distance
  g.approach=approach(p,target(origin,pose,g),distance)
}
// A shorter approach can let a later passenger reach the platform
// first. Reopen the earlier path around the blocked line, preserving
// the door, current height and every assigned place in the car.
function passQueue(p,a,pose,origin,g,others){
  const people=[]
  for(const q of others){
    const b=q.plan,at=b?.ingress?.local
    if(q===p||!at||b.attached||a.terminal!==b.terminal||a.berth.tag!==b.berth?.tag)continue
    const distance=len(sub(g.from,at))
    people.push({at,distance,radius:min(.47,max(.39,distance-.00002))})
  }
  people.sort((x,y)=>x.distance-y.distance)
  const route=railRoute(g.from,g.gate,pose.deck,people)
  if(!route)return
  g.walk=g.elapsed=0
  g.stop=undefined
  g.path=route
  trace(p,g,origin,pose)
  g.approach.duration=min(g.approach.duration,.48+.27*g.distance)
}
function along(g,t){
  const q=g.approach
  const d=g.distance*progress(t,q.range,q.near)
  // Even a long tick stops at each required corner. Keep its residual
  // distance for the next sample instead of cutting through the roof.
  const path=g.path
  while(g.walk+1<path.length-1&&g.steps[g.walk+1]<d-1e-8){
    if(g.stop!==g.walk){g.stop=g.walk;return path[g.walk+1]}
    g.walk++
  }
  const i=g.walk
  const u=max(0,min(1,(d-g.steps[i])/max(1e-9,g.steps[i+1]-g.steps[i])))
  return add(path[i],sub(path[i+1],path[i]),u)
}
function reserved(p,a,pose,others,g){
  const d=pose.deck
  for(const q of others){
    if(q===p)continue
    const b=q.passenger??q.plan
    if(b?.terminal!==a.terminal||!b.attached||b.tag!==d.tag||b.u==null)continue
    if(d.lift&&(deckSlot(q,b)>=8)!==(deckSlot(p,a)>=8))continue
    const crossing=b.ingress
    if(!d.lift&&crossing?.crossing&&crossing.end===g.end&&crossing.step>.61)continue
    const x=b.u-g.u
    const r=min(g.r,max(d.lift?3.1:0,x*g.x+b.v*g.z))
    if(hypot(x-r*g.x,b.v-r*g.z)<.404)return true
  }
  return false
}
function waiting(p,a,pose,g,dt,others){
  if(!g.row)return 0
  let floor=0
  for(const q of others){
    const other=q.plan,m=other?.ingress
    if(q===p||!m||other.terminal!==a.terminal||m.end!==g.end||m.row>=g.row)continue
    if(!m.crossing)floor=max(floor,(m.height??m.gate[1])+.595)
    else if(m.step<.55)floor=max(floor,.595)
  }
  return max(floor,(g.height??g.gate[1])-1.79*dt)
}
// Fill each half of a train from the middle outwards. A short
// carriage uses the space beyond the door before the final person
// turns into the aisle. Preserve the opposite half for the other file.
function berth(g,d,feet,b){
  if(d.lift&&g.wave!=null){
    const door=atan2(g.z,g.x)
    let best,room=0
    // Keep the doorway usable for the next pair of walkers even when
    // a resident is already standing beside one of the two sills.
    for(const sign of g.wave%2?[-1,1]:[1,-1]){
      const axis=door+sign*.84
      const q=seat(d,g,feet,{u:3.1*cos(axis),v:3.1*sin(axis)})
      if(!q)continue
      const span=abs(delta(atan2(q.v,q.u),door))
      if(span>room+1e-6){best=q;room=span}
    }
    return best
  }
  if(g.row==null)return seat(d,g,feet,b)
  const u=g.row<5||d.length>11?(g.host?.u??0)+g.end*.429*(g.row+(g.host?1:.5)):
    g.end*(g.row<7 ? .5*d.length-1.855-.427*(g.row-5) : abs(g.u))
  if(feet.every(f=>f.moving||f.u<min(g.u,u)-.403||f.u>max(g.u,u)+.403))return {u,v:0}
  if(g.host)return
  return seat(d,g,feet,b)
}
function place(p,a,pose,u,v,dt,distance,bend){
  const d=pose.deck
  const du=u-a.u,dv=v-a.v,speed=distance/dt
  a.u=u;a.v=v
  const tag=d.lift?65536+d.tag:d.tag&65535
  // The door route is parametrised by distance along the floor.
  // In the circular aisle the shoe points along the final tangent.
  const bearing=bend?atan2(-v*bend,u*bend):
    d.lift?atan2(du,dv):atan2(dv*d.side,-du*d.side)
  const stride=max(.85,min(1.48,.57+.57*speed))
  a.phase=((a.phase||0)+distance/stride)%1
  a.foot=[-tag-.25-.5*a.phase,speed,bearing]
  a.tag=d.tag
  p.pos=position(pose.eye,pose,u-d.u,0,v-d.v)
}
function stride(p,a,pose,dt,g,others){
  const d=pose.deck,b=a.berth
  const aisle=d.lift?3.10:0
  const line=g.r-aisle
  const first=atan2(g.z,g.x)
  const angle=d.lift?delta(atan2(b.v,b.u),first):0
  const last=d.lift?3.1*abs(angle):abs(b.u-g.u)
  const before=g.step
  const next=before+(before<line?(d.lift?2.29:2.01):1.57)*dt
  g.step=g.cancel?min(next,line):min(next,line+last)
  const r=max(aisle,g.r-g.step)
  const f=min(1,max(0,(g.step-line)/max(1e-9,last)))
  const u=d.lift?r*cos(first+angle*f):g.u+(b.u-g.u)*f
  const v=d.lift?r*sin(first+angle*f):r*g.z
  // Look through the opening first, then turn toward the selected
  // window on the way inside. A manual look owns the view thereafter.
  const forward=sub(pose.aim,pose.eye)
  const dx=dot(forward,d.dx),dz=dot(forward,d.dz),height=dot(forward,pose.up)
  const turn=delta(d.lift?atan2(b.v,b.u):atan2(dz,dx),atan2(-g.z,-g.x))
  const sink=atan2(height,hypot(dx,dz))
  const duration=max(.46,.694*hypot(turn,sink))
  const entered=max(0,(g.step-.72)/(d.lift?2.29:2.01))
  if(entered>0)g.turn=(g.turn??0)+dt
  const k=smooth((g.turn??0)/duration)
  const yaw=atan2(-g.z,-g.x)+turn*k
  const pitch=atan2(-.17,3)*(1-k)+sink*k
  const x=cos(yaw),z=sin(yaw),h=cos(pitch),v0=sin(pitch)
  const stopped=g.step>=line&&(g.cancel||g.step>=line+last&&(g.look||k>=1))
  place(p,a,pose,u,v,dt,g.step-before,f>0?Math.sign(angle):0)
  if(stopped){
    b.u=u;b.v=v
    a.ingress=null
  }
  return {eye:p.pos,done:stopped,forward:axis(d,pose.up,x*h,v0,z*h),up:axis(d,pose.up,-x*v0,h,-z*v0)}
}
// Two paths to opposite doors can intersect well above the roof.
// Compare the complete chords on the rail frame or the fixed landing.
// The second walker also sees the first one's departure point.
function crossingFile(p,a,g,next,others,dt,lift){
  const start=g.local??g.path[0]
  g.from=start
  g.stamp=p.instrumentTime
  for(const q of others){
    if(q===p||q.sector!==p.sector||q.plan?.attached)continue
    let x,y,z,u,v,w
    if(lift){
      if(q.plan?.terminal!==a.terminal&&q.plan?.landing?.order?.terminal!==a.terminal)continue
      const step=q.instrumentTime===p.instrumentTime&&q.shutter?dt:0
      x=1e6*(p.pos[0]-q.pos[0])+(step?q.shutter[0]*step:0)
      y=1e6*(p.pos[1]-q.pos[1])+(step?q.shutter[1]*step:0)
      z=1e6*(p.pos[2]-q.pos[2])+(step?q.shutter[2]*step:0)
      u=1e6*(next[0]-q.pos[0])-x;v=1e6*(next[1]-q.pos[1])-y;w=1e6*(next[2]-q.pos[2])-z
    }else{
      if(q.plan?.terminal!==a.terminal||q.plan.berth?.tag!==a.berth.tag)continue
      const b=q.plan.ingress
      if(!b?.local)continue
      const before=b.stamp===p.instrumentTime?b.from:b.local
      x=start[0]-before[0];y=start[1]-before[1];z=start[2]-before[2]
      u=next[0]-b.local[0]-x;v=next[1]-b.local[1]-y;w=next[2]-b.local[2]-z
    }
    const toward=-(x*u+y*v+z*w)
    if(toward<=0)continue
    const t=min(1,toward/max(1e-14,u*u+v*v+w*w))
    if((x+t*u)**2+(y+t*v)**2+(z+t*w)**2<min(.421**2,x*x+y*y+z*z))return true
  }
  return false
}
export function walkIn(p,a,pose,dt,others){
  if(t.retired(a.terminal))return false
  const d=pose.deck
  if(a.ingress?.crossing)return stride(p,a,pose,dt,a.ingress,others)
  let origin=centre(pose)
  const line=d.lift?t.line(p.instrumentTime):null
  if(line){
    a.waitForCar=max(0,(a.boardAt-line.time)/40)
    if(a.waitForCar>11&&(a.ticket||a.party?.row>=2))return
  }
  if(line&&a.boardAt!=null)origin=plannedStop(line,d.tag,a.boardAt,deckSlot(p,a))
  if(!d.lift){
    if(a.stop===undefined)a.stop=trainStop(p,a,pose,origin)??null
    if(a.stop)origin=a.stop
  }
  if(!a.ingress&&a.retry>p.instrumentTime)return
  const g=a.ingress??=start(p,a,pose,origin,others)
  if(!g){a.retry=p.instrumentTime+.31;return}
  if(d.lift&&a.party)g.wave=a.party.row
  const h=g.approach
  const u=max(0,min(1,(g.elapsed+=dt)/h.duration))
  const frame=sightline(h,target(origin,pose,g),u)
  if(!g.moves&&others.length&&g.elapsed>=h.duration-2.3)
    g.moves=makeRoom(d,g,neighbours(p,a,d,others))
  const walk=g.walk,stop=g.stop
  let point=along(g,u)
  if(g.platform&&u===1&&g.walk===g.path.length-2){
    // Board at the fixed platform, where the smaller passenger rig
    // supplies support. The same clear height applies to both doors.
    if(g.seated!=null){
      g.seated=min(1,g.seated+dt/.32)
      point=add(g.gate,[0,plateRise,0],1-smooth(g.seated))
      g.supported=true
    }else g.seated=0
  }
  frame.eye=position(origin,pose,...point)
  const hold=others.length&&g.height==null&&crossingFile(p,a,g,d.lift?frame.eye:point,others,dt,d.lift)
  // Even a stationary visitor is on the current service frame. The
  // deck transform and personal clearance must survive a yielding step.
  const b=a.berth
  b.near=hold&&d.lift?len(sub(p.pos,origin))<28e-6:len(hold?g.from:point)<28
  if(b.near)Object.assign(b,{eye:position(g.platform?origin:centre(pose),pose,b.u,0,b.v),dx:d.dx,dz:d.dz,up:pose.up})
  if(hold){
    g.walk=walk;g.stop=stop;g.elapsed-=dt
    if(!d.lift)g.local=g.from
    frame.eye=d.lift?p.pos:position(origin,pose,...g.from)
    if(!d.lift&&(g.yielded=(g.yielded??0)+dt)>.058+.023*(g.row??0)){
      passQueue(p,a,pose,origin,g,others)
      g.yielded=0
    }
    return frame
  }
  g.yielded=0
  if(!d.lift)g.local=point.slice()
  if(u===1&&g.row&&len(sub(point,g.gate))<1e-6){
    g.height=waiting(p,a,pose,g,dt,others)
    frame.eye=position(origin,pose,g.u,g.height,g.r*g.z)
    g.local[1]=g.height
    if(g.height>0)return frame
  }
  g.staged=u===1&&len(sub(point,g.gate))<1e-6
  if(g.staged&&d.lift)a.foot=[-65548.25,0,atan2(-g.x,-g.z)]
  if(g.staged&&d.ready&&d.entry!==false&&len(sub(origin,centre(pose)))<.02e-6&&!reserved(p,a,pose,others,g)){
    frame.eye=position(origin,pose,g.u+g.r*g.x,0,g.r*g.z)
    const spot=berth(g,d,neighbours(p,a,d,others),b)
    if(!spot)return frame
    Object.assign(b,spot)
    g.crossing=true
    g.step=0
    a.u=g.gate[0];a.v=g.gate[2];a.tag=d.tag
    a.attached=true
    a.deckUp=pose.up;a.deckHeading=pose.heading
  }
  return frame
}
