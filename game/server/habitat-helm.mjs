// Distances in this file are metres except the published p.pos and
// p.velocity, which use the gateway's canonical megametre chart.
import {armada as f,formations} from './habitat-fleet.mjs'
import {forward,inverse} from './ephemeris.mjs'
import {accelerate} from './momentum.mjs'
const add=([x,y,z],[i,j,k])=>[x+i,y+j,z+k]
const sub=([x,y,z],[i,j,k])=>[x-i,y-j,z-k]
const dot=([x,y,z],[i,j,k])=>x*i+y*j+z*k
const mul=([x,y,z],k)=>[x*k,y*k,z*k]
const len=a=>Math.sqrt(dot(a,a))
const unit=(a,fallback=X)=>len(a)>1e-11?mul(a,1/len(a)):fallback
const cross=([x,y,z],[i,j,k])=>[y*k-z*j,z*i-x*k,x*j-y*i]
const ZERO=[0,0,0],X=[1,0,0],Y=[0,1,0],Z=[0,0,1]
const clamp=(t,a=0,b=1)=>Math.max(a,Math.min(t,b))
const smooth=t=>clamp(t)**2*(3-2*clamp(t))
const mix=(a,b,t)=>add(a,mul(sub(b,a),t))
const spin=(v,k,t)=>add(add(mul(v,Math.cos(t)),mul(cross(k,v),Math.sin(t))),mul(k,dot(k,v)*(1-Math.cos(t))))
const orthogonal=(v,z)=>unit(cross(z,cross(v,z)),unit(cross(z,Math.abs(z[1])<.87?Y:Z)))
function frame(p,z,u){
  p.forward=unit(z)
  p.up=orthogonal(u,p.forward)
  p.right=unit(cross(p.up,p.forward))
}
const localFrame=(pose,v)=>inverse(pose.local,v)
const globalFrame=(pose,v)=>forward(pose.local,v)
function swing(a,b){
  const axis=cross(a,b),s=len(axis),c=clamp(dot(a,b),-1,1)
  return [s>1.e-10?unit(axis):orthogonal(Z,a),Math.atan2(s,c)]
}
export function interpolate(p,start,target,t){
  const [axis,yaw]=swing(start.forward,target.forward)
  const u=spin(start.up,axis,yaw)
  const bank=Math.atan2(dot(target.forward,cross(u,target.up)),dot(u,target.up))
  const z=spin(start.forward,axis,yaw*t)
  frame(p,z,spin(spin(start.up,axis,yaw*t),z,bank*t))
}
function request(data){
  if(!f.enabled||!data||typeof data!=='object')return null
  let {world,index,site=0}=data
  if(!Number.isInteger(world)||world<0||world>4||!Number.isInteger(index)||index<0||index>=5||
      !Number.isInteger(site)||site<0||site>=5)return null
  return {dest:world,low:false,fleet:{world,index,site}}
}
function catalog(body){
  return formations[body].map(({name})=>name)
}
function reset(p){
  p.ride=p.fleetOrder=null
}
function menu(p,msg){
  const order=request(msg.fleet)
  if(!order)return false
  p.order=order
  p.keys.clear()
  p.pressed.clear()
  p.dx=p.dy=p.lookLeft=0
  return true
}
function ride(p,ship,visit){
  p.ride={ship,visit}
  p.velocity=ZERO
}
function transformed(p,ship,a){
  return globalFrame(ship,localFrame(p.ride.ship,a))
}
function rideOffset(p,prior,ship){
  let local=f.local(prior,p.pos)
  if(!p.plan&&p.ride.pace==null&&p.ride.visit.site===2){
    const last=f.escort(prior,0),now=f.escort(ship,0)
    local=add(local,mul(sub(now,last),smooth((1800-len(sub(local,last)))/984)))
  }
  if(!p.plan&&p.ride.pace!=null&&p.autoLevel!==false){
    const i=p.ride.pace
    const last=f.shuttle(prior.q,prior.t,i),next=f.shuttle(ship.q,ship.t,i)
    const d=pacingRoom(prior.q,sub(local,last),i)
    local=add(local,mul(sub(next,last),smooth((23-d)/23)))
  }
  return local
}
// The inboard observation lane stays clear of both the capital's prow
// and the depot arms. Fade out at the edge for a manual departure.
function pacingRoom(q,[x,y,z],i){
  const {s,c}=q.capital
  return Math.max(Math.abs(x*(i%2?1:-1)+76)-31,Math.abs(c*y-s*z)-49,
    Math.abs(s*y+c*z-25)-40)
}
function matchFeeder(p,ship,local){
  if(p.plan)return
  if(p.autoLevel===false||p.mode!=='manual'){
    p.ride.pace=null
    return
  }
  const {q,t}=ship
  const lane=p.ride.pace
  if(lane!=null){
    if(pacingRoom(q,sub(local,f.shuttle(q,t,lane)),lane)>=23)p.ride.pace=null
    return
  }
  // An observer watching from a deck must not be pulled along by a
  // passing feeder. Engage only after a close, slow manual rendezvous.
  const [x,y,z]=local
  if(Math.abs(x)>2190||Math.abs(x)<375||Math.abs(y)>2640||z< -14400||z> -2650)return
  for(let i=x>0?1:0;i<8;i+=2){
    if(pacingRoom(q,sub(local,f.shuttle(q,t,i)),i)>0)continue
    const drift=f.shuttle(q,t,i,true)
    const relative=sub(p.velocity,globalFrame(ship,mul(drift,1e-6)))
    if(len(relative)<18e-6){
      p.ride.pace=i
      p.velocity=relative
    }
    return
  }
}
// Execute before ordinary look and thrust. Old and new camera positions
// are in the same comoving chart for collision sweeps and the shutter.
function rotate(p,t){
  const prior=p.ride.ship
  if(prior.t===t)return
  const ship=f.at(prior.q.world,prior.q.index,t)
  const local=rideOffset(p,prior,ship)
  p.pos=f.global(ship,local)
  p.velocity=transformed(p,ship,p.velocity)
  frame(p,transformed(p,ship,p.forward),transformed(p,ship,p.up))
  p.ride.ship=ship
}
function lock(p,body,visit,time,local){
  const {world,index,site}=visit
  const ship=f.at(world,index,time)
  const worldRel=sub(p.pos,body.pos)
  const initial=len(worldRel),normal=unit(worldRel)
  const target=ship.q.radius*1e-6
  const climb=local?0:1.75
  // Stay inside the ring system before moving over the target meridian.
  // Choose the arc at entry and rotate it with the followed hull only
  // after climb. Avoid even a single discontinuous antipodal choice.
  const capture=f.at(world,index,time+climb)
  const [axis,arc]=swing(normal,capture.local[1])
  const travel=local?0:1.47+.784*arc
  const duration=local?3.44:visit.site===0?2.16:3.71
  const lane=f.frame(world,index,site,p.slot,time).lane
  const a={body,fleet:visit,lane,start:time,climb,travel,duration,initial,normal,target,axis,arc,capture,
    pose:{forward:p.forward,up:p.up,right:p.right},site,local}
  if(local){
    a.eye=sub(f.local(ship,p.pos),lane)
    a.look=localFrame(ship,p.forward)
    a.head=localFrame(ship,p.up)
    ride(p,ship,visit)
    // Re-selecting a berth already occupied in this moving ship's frame
    // must not send the rider back to the distant approach gate.
    const v=f.frame(world,index,site,p.slot,time)
    const gapToSeat=len(sub(add(a.eye,lane),v.eye))
    const turn=Math.acos(clamp(Math.min(dot(p.forward,v.forward),dot(p.up,v.up)),-1,1))
    if(gapToSeat<.001&&turn<1e-5){
      p.pos=v.pos
      frame(p,v.forward,v.up)
      p.mode='formation'
      p.plan=p.following=p.escort=p.fleetOrder=null
      return
    }
  }
  p.plan=a
  p.mode='approach'
  p.following=p.escort=p.fleetOrder=null
  p.velocity=ZERO
}
function order(p,command,bodies,time){
  const next=command.fleet,prev=p.ride
  if(!next){reset(p);return false}
  p.fleetOrder=next
  if(next.world===prev?.ship.q.world&&next.index===prev.ship.q.index){
    rotate(p,time)
    lock(p,bodies[next.world],next,time,true)
    return true
  }
  p.ride=null
  return false
}
function after(p,time){
  const visit=p.fleetOrder
  if(!visit)return
  if(p.mode==='orbit'&&p.plan?.body?.id===visit.world)lock(p,p.plan.body,visit,time,false)
  else if(!p.plan&&p.mode==='manual')p.fleetOrder=null
}
function tangentArc(p,a,time){
  const first=a.climb
  const {world,index}=a.fleet
  const elapsed=time-a.start
  const hold=a.target+.098
  const capture=a.capture
  if(elapsed<first){
    const t=smooth(elapsed/first)
    const range=a.initial+(hold-a.initial)*t
    p.pos=add(a.body.pos,mul(a.normal,range))
    interpolate(p,a.pose,{forward:mul(a.normal,-1),up:orthogonal(a.pose.up,a.normal)},t)
    return
  }
  const instant=f.at(world,index,time)
  const u=smooth((elapsed-first)/a.travel)
  const n=spin(a.normal,a.axis,a.arc*u)
  const local=x=>globalFrame(instant,localFrame(capture,x))
  const delta=v=>unit(mix(v,local(v),smooth(2*u)))
  const bearing=delta(n)
  const startUp=orthogonal(a.pose.up,a.normal)
  const carried=spin(startUp,a.axis,a.arc)
  const roll=Math.atan2(dot(capture.local[1],cross(carried,capture.local[2])),dot(carried,capture.local[2]))
  const level=delta(spin(spin(startUp,a.axis,a.arc*u),n,roll*u))
  frame(p,mul(bearing,-1),level)
  p.pos=add(add(a.body.pos,mul(bearing,hold)),mul(globalFrame(instant,a.lane),1e-6*smooth((u-.56)/.4)))
}
function arrival(p,a,time){
  const {world,index,site}=a.fleet
  const v=f.frame(world,index,site,p.slot,time)
  const {ship,lane}=v
  const eye=sub(v.eye,lane)
  const t=clamp((time-a.start-a.climb-a.travel)/a.duration)
  if(!p.ride)ride(p,ship,a.fleet)
  const from=a.local?a.eye:[0,98000,0]
  const target=v.target
  const final=sub(eye,target)
  // Ascend to a common, positive, out-of-plane approach before
  // turning toward a lock. A moving escort is approached from aft.
  const axisOfGate=site===1?[.93,.79,.53]:unit(eye)
  const safe=site===4?ship.q.capital.frame([1750,1860,ship.q.capital.h+2440]):
    site===3?add(eye,[0,ship.q.capital.h*.58,0]):
    site===2?add(target,[.72*final[0],1290.,final[2]*4.8]):mul(unit(axisOfGate),site===0?1.33*len(eye):2800.)
  const hand=a.local?.47:site===0?.73:.51
  // Interpolate between fixed endpoint frames on S². The camera never
  // re-solves a shortest turn toward a changing tangent, which can flip
  // an almost-opposed heading by an entire turn in one simulator tick.
  const atGate=unit(sub(target,safe))
  const gate={forward:atGate,up:orthogonal(Y,atGate)}
  const finish={forward:localFrame(ship,v.forward),up:localFrame(ship,v.up)}
  const start=a.local?{forward:a.look,up:a.head}:{forward:mul(Y,-1),up:Z}
  const out={}
  let offset
  if(t<hand){
    const k=smooth(t/hand)
    const arc=(a,b,u)=>{
      const [axis,angle]=swing(unit(a),unit(b))
      const distance=Math.exp((1-u)*Math.log(len(a))+u*Math.log(len(b)))
      return mul(spin(unit(a),axis,angle*u),distance)
    }
    // At a flagship the pressure bulkhead can be tens of kilometres
    // wide. Cross the short ferry gap before expanding the orbital arc.
    // The hand-off lies clear of the service craft and ahead of the bow.
    if((ship.q.index===4||site===4||site===3)&&((len(from)>15000)!==(len(safe)>15000))){
      const checkpoint=[5200,7400,4200]
      const split=len(from)>15000?.64:.36
      offset=k<split?arc(from,checkpoint,k/split):arc(checkpoint,safe,(k-split)/(1-split))
    }else offset=arc(from,safe,k)
    interpolate(out,start,gate,k)
  }else{
    const k=smooth((t-hand)/(1-hand))
    const approach=sub(safe,target)
    const [axis,angle]=swing(unit(approach),unit(final))
    const d=Math.exp(Math.log(len(approach))*(1-k)+Math.log(len(final))*k)
    offset=add(target,mul(spin(unit(approach),axis,angle*k),d))
    interpolate(out,gate,finish,k)
  }
  p.pos=f.global(ship,add(offset,lane))
  frame(p,globalFrame(ship,out.forward),globalFrame(ship,out.up))
  if(t>=1){
    p.pos=v.pos
    frame(p,v.forward,v.up)
    p.mode='formation'
    p.plan=null
    p.velocity=ZERO
  }
}
function guide(p,t){
  const a=p.plan
  if(t<a.start+a.climb+a.travel)tangentArc(p,a,t)
  else arrival(p,a,t)
}
// Conservative local solids around the pressure shells, struts and
// rotating components. Keep the annular hub, underside and two approach
// channels open. All arming and sweep comparisons are made in metres.
function box(x,y,z,a,b,c){
  x=Math.abs(x)-a;y=Math.abs(y)-b;z=Math.abs(z)-c
  const p=Math.max(0,x),q=Math.max(0,y),r=Math.max(0,z)
  return Math.sqrt(p*p+q*q+r*r)+Math.min(0,Math.max(x,y,z))
}
// Exact capsule around a spoke in a radial collector section. Given
// a point (along,side,depth), project onto the segment before testing
// radius. A linear interpolation in the radial coordinate alone can
// overstep a diagonal tube on a grazing approach.
function spoke(along,side,depth,y,z,tip,end,radius){
  const u=tip-y,v=end-z
  const p=along-y,q=depth-z,t=clamp((p*u+q*v)/(u*u+v*v))
  const a=p-t*u,b=q-t*v
  return Math.sqrt(side*side+a*a+b*b)-radius
}
// Outboard cargo terminals, in the same chart as habitat-exchange.hpp.
// Keep the recessed service alleys open and rotate the cutter with the
// actual solar collector instead of blocking its full swept cylinder.
function exchange(ship,x,y,z,d){
  const u=Math.abs(x)-2211,v=y+1480,w=z+ship.q.half+1720
  if(Math.max(Math.abs(u-324)-312,Math.abs(v)-663,Math.abs(w)-164)>=d)return d
  const a=v-317*(clamp(Math.round(v/317+1.5),0,3)-1.5)
  d=Math.min(d,
    box(u-215,v,w,75,656,79),
    box(u-124,a,w,76,67,81),
    box(u-41,a,w,18,29,39),
    box(u-24,a,w,6,9,26),
    box(u-243,a,Math.abs(w)-94,54,112,38),
    box(u-374,a+126,w,118,16,19),
    box(u-374,a-126,w,118,16,19),
    box(u-477,a,w,18,135,18))
  if(Math.max(Math.abs(u-477)-150,Math.abs(a)-115,Math.abs(w)-150)<d){
    const [nx,nz]=f.collector(ship),dx=(x<0?-1:1)*(u-477)
    d=Math.min(d,box(nz*dx-nx*w,a,nx*dx+nz*w,149,115,8))
  }
  return d
}
function gap(ship,p){
  const [x,y,z]=p
  const {half:h,key,style,capital}=ship.q
  // The escort and launch envelope and the eight transfer lanes travel
  // on the same local track. Most probes near a city miss both outright.
  const lead=Math.max(Math.abs(x)-900,Math.abs(y)-810,Math.abs(z)-h-5100)
  const flight=Math.max(Math.abs(x)-2860,Math.abs(y)-2850,Math.abs(z+8500)-6050)
  const bound=Math.min(lead,flight)
  const shell=bound>0?capital.gap(p):Infinity
  if(shell<bound)return shell
  const radial=Math.hypot(x,y),u=Math.abs(x)
  let d=Math.max(radial-67,Math.abs(z)-h+132)
  const span=z-.44*h
  d=Math.min(d,box(x,y-9,span,162,75,105),box(u-163,y-36,span,21,17,45),box(u-156,y+16,Math.abs(span)-70,35,27,17))
  const lab=z-.678*h
  d=Math.min(d,box(u-170,y-14,span,24.3,3.8,3.8),box(u-196,y-81,lab,171,10,11),
    box(u-373,y-56,lab,25,32,24),box(u-344,y-65,lab,36,23,10),box(u-374,y-23,lab,5,7,5))
  // Pressure bay and diagonal bracing. Leave the berth in front clear.
  d=Math.min(d,box(u-62,y+16,Math.abs(span)-127,64,18,57),
    box(u-154,y+19.2,span,13.4,1.1,58.5))
  const width=style===2?95:137
  d=Math.min(d,box(x,y-41,z-.744*h,102,90,.236*h),box(x,y-46,z-h+168,width,132,192),box(u-36,y-156,z-h+204,26,79,20))
  const mount=z+h*.675
  d=Math.min(d,Math.max(radial-188,Math.abs(z+h-166)-168))
  if(Math.abs(mount)<210){
    const count=style===3?6:style===2?2:4
    for(let k=0;k<count;k++){
      const a=k*tau/count+.211
      const w=x*Math.cos(a)+y*Math.sin(a),v=y*Math.cos(a)-x*Math.sin(a)
      const height=302+(key%5)*69
      d=Math.min(d,box(w,v-.5*height,mount,21,.5*height+13,106))
    }
  }
  if(style===0){
    const radius=432+key%4*32
    for(const k of [-.278,.138]){
      const along=z-h*k
      d=Math.min(d,Math.max(radial-116,Math.abs(along)-118.1),box(radial-radius,0,along,61,95,119))
      if(Math.abs(along)>245||radial>radius+147)continue
      const count=6+key%3
      const angle=Math.atan2(-x,y)-(k<0?-1:1)*Math.sqrt(9.80665/radius)*ship.t-key*.377
      const a=angle-Math.round(angle/(tau/count))*(tau/count)
      d=Math.min(d,box(radial*Math.sin(a),radial*Math.cos(a)-radius*.5,along,27,radius*.5,98))
    }
  }else if(style===1){
    const n=5+key%3,r=91+key%5*6
    for(const row of [-1,0,1]){
      const along=z-(row*.245-.105)*h
      const angle=Math.atan2(-x,y)-(.121+.14*row)*tau/n
      const a=angle-Math.round(angle/(tau/n))*(tau/n)
      const dx=radial*Math.sin(a),dy=radial*Math.cos(a)
      const dz=Math.max(0,Math.abs(along)-h*.056)
      d=Math.min(d,Math.hypot(dx,dy-2.15*r,dz)-r-20,box(dx,dy-3.15*r,along,27,24,27),
        box(dx,dy-r,along,27,1.15*r,95))
    }
  }else if(style===2){
    d=Math.min(d,box(u-184,y-16,z+h*.109,135,125,h*.353),
      box(u-233,y-174,z+h*.109,153,67,h*.375),
      box(u-182,y-50,Math.abs(z+h*.109)-h*.37,167,163,32))
  }else if(style===3){
    d=Math.min(d,box(x,y-105,z+h*.109,84,113,84),box(x,y-90,z+h*.109,131,109,23))
    for(const s of [-1,1]){
      const sx=x-201*s,sy=y+14,sz=z+h*.094
      d=Math.min(d,box(sx,sy,sz,62,69,h*.39),
        box(x,sy,Math.abs(sz)-h*.373,247,118,135),box(sx,sy,sz-.409*h,49,49,82))
      const n=10+key%5,step=h*.688/n
      if(Math.abs(sz)<h*.35+240)for(let j=0;j<n;j++){
        const w=sz-(j+.5-.5*n)*step
        const reach=step*.44+8
        if(Math.abs(w)-reach>d)continue
        const angle=-s*(.11+.078*((j+key)%3)+.116*(j%2))
        const rise=(390+17*(key%6))*Math.sin((j+1)*.92*tau*.5/(n+1))+108
        const size=rise*((j+key)%4===2?.42:1)
        const dx=sx*Math.cos(angle)+sy*Math.sin(angle),dy=sy*Math.cos(angle)-sx*Math.sin(angle)
        d=Math.min(d,box(dx,dy-.21*size,w,19,.79*size+14,reach))
      }
    }
  }else{
    const r=417+(key%5)*31
    for(const s of [-1,1]){
      const lane=z-(s<0?-.221:.02)*h
      const depth=x*s-240
      const circle=Math.hypot(y,lane)
      // Clamp at the radial end of the reflector. Continuing its
      // quadratic surface beyond the rim can give an overlong step.
      const edge=Math.min(circle,r+18),slope=edge*edge/(2.28*r)
      d=Math.min(d,box(circle,depth+129,0,67,155,100),
        Math.max(circle-r-18,Math.abs(depth-slope)*.707-12),
        box(circle,depth-.57*r,0,34,58,50))
      // At every axial coordinate all 24 supports have identical
      // nonnegative radii. The closest azimuth owns the nearest rib.
      const angle=Math.atan2(s*lane,y)
      const sector=angle-Math.round(angle*(24/tau))*(tau/24)
      const across=circle*Math.cos(sector),side=circle*Math.sin(sector)
      let a=21,b=-26
      for(let index=2;index<=8;index+=2){
        const edge=index===8?7:index,tip=r*edge/7,end=tip*tip/(2.28*r)-(edge===7?13:19)
        d=Math.min(d,spoke(across,side,depth,a,b,tip,end,5.7))
        a=tip
        b=end
      }
      const leg=angle-Math.round(angle*(3/tau))*(tau/3)
      d=Math.min(d,spoke(circle*Math.cos(leg),circle*Math.sin(leg),depth,0,r*.57,r,r/2.28-2,5.6))
    }
  }
  for(let i=0;i<3;i++){
    const [dx,dy,dz]=sub(p,f.escort(ship,i))
    d=Math.min(d,box(dx,dy,dz,22,18,64))
  }
  for(let i=0;i<2;i++)d=Math.min(d,len(sub(p,f.launch(ship,i)))-11.)
  // An enclosing slab bounds even the longest lunar arc. In particular
  // a high-speed crossing must not march straight past a second hull.
  d=bound>0?Math.min(shell,d):capital.gap(p,d)
  if(flight<d){
    d=exchange(ship,x,y,z,d)
    for(let i=0;i<8;i++){
      const [x,y,z]=sub(p,f.shuttle(ship.q,ship.t,i))
      d=Math.min(d,box(x,y,z,24,21,65))
    }
  }
  return d
}
const tau=2*Math.PI
const room=12.4
function normalTo(ship,p){
  const axis=[X,Y,Z].map(a=>gap(ship,add(p,mul(a,.1)))-gap(ship,sub(p,mul(a,.1))))
  return unit(axis,unit(p))
}
// Sphere tracing along a relative chord. Reproject a trapped observer
// along the outward gradient before the next flight step. This also
// covers an escort moving into a stationary pilot's clearance volume.
function stop(ship,old,next){
  const shift=sub(next,old),advance=len(shift)
  let offset=0
  for(let k=0;k<192;k++){
    const p=advance?mix(old,next,offset/advance):next
    const safe=gap(ship,p)-room
    // Grazing incidence may converge slowly. If the iteration budget
    // expires, return the last proven safe centre before the contact.
    if(k===191&&safe>=.02&&offset+safe<advance)return {p,n:normalTo(ship,p)}
    if(safe<.02){
      const n=normalTo(ship,p)
      let mark=add(p,mul(n,Math.max(.05,-safe+.05)))
      for(let j=0;j<7&&gap(ship,mark)<room;j++){
        mark=add(mark,mul(normalTo(ship,mark),room-gap(ship,mark)+.07))
      }
      if(gap(ship,mark)<room){
        // A bad spawn or an overtaking vehicle can straddle two
        // intersecting volumes. Find the shortest open escape ray.
        let best=Infinity
        for(const v of [n,X,Y,Z,mul(X,-1),mul(Y,-1),mul(Z,-1)]){
          let d=0
          for(let j=0;j<68&&d<best;j++){
            const q=add(p,mul(v,d)),need=room-gap(ship,q)
            if(need<=0){best=d;mark=q;break}
            d+=Math.max(3,need+.1)
          }
        }
      }
      return {p:mark,n}
    }
    if(advance===offset)break
    offset=Math.min(advance,offset+.88*safe)
  }
  return null
}
function protect(p,old){
  const ship=p.ride.ship
  const next=f.local(ship,p.pos)
  let end=next
  let hit=stop(ship,f.local(ship,old),end)
  // Spend unused movement along the contact plane, then sweep that
  // displacement as well. In a corner each face can constrain one axis.
  for(let i=0;hit&&i<3;i++){
    const n=globalFrame(ship,hit.n)
    p.pos=f.global(ship,hit.p)
    p.velocity=sub(p.velocity,mul(n,Math.min(0,dot(p.velocity,n))))
    const tail=sub(end,hit.p)
    const slide=sub(tail,mul(hit.n,dot(tail,hit.n)))
    if(len(slide)<.01||i===2)break
    // At a shallow contact a tiny air gap avoids asymptotic marching.
    // Bound the offset by the available clearance along the escape ray.
    const away=Math.min(.94,len(slide)*.017)
    end=add(add(hit.p,slide),mul(hit.n,away))
    hit=stop(ship,hit.p,end)
    if(!hit)p.pos=f.global(ship,end)
  }
  // A spherical departure test can hold a diver in a flagship's frame
  // all the way to the ground. Hand back to planet guidance once below
  // this convoy's occupied band, before reaching the next lower one.
  // Keep the commanded velocity in the common rotating world chart.
  const local=f.local(ship,p.pos),{capital,radius}=ship.q
  matchFeeder(p,ship,local)
  const below=Math.hypot(local[0],local[1]+radius,local[2])<capital.releaseBelow
  if(!p.plan&&(below||len(local)>3.15*capital.h+29000)){
    p.ride=null
    p.mode='manual'
    p.release=Math.max(.37,p.release||0)
  }
}
function steer(p,dt,x,y,z,fast){
  const ship=p.ride.ship
  const direction=unit(add(add(mul(p.right,x),mul(p.up,y)),mul(p.forward,z)),ZERO)
  const active=len(direction)>0
  // A tap gives close control. Sustained thrust builds lateral speed even
  // along a long straight hull. Braking is a constraint on the component
  // closing on each plane, so a nearby fin never caps sideways travel.
  const held=p.ride.held=active?Math.min(4,(p.ride.held||0)+dt):0
  let target=ZERO
  let rate=11.6
  if(active){
    p.mode='manual'
    const start=f.local(ship,p.pos),aim=localFrame(ship,direction)
    const distance=Math.max(0,gap(ship,start)-room)
    const throttle=held-.5*dt
    const lateral=76+211*smooth((throttle-.27)/1.47)+522*smooth((throttle-1.42)/2.58)
    const cruise=Math.min(fast?184000:65000,(lateral+1.58*distance)*(fast?3.35:1))
    const speed=cruise*(.42+.58*smooth(throttle/.62))
    let thrust=mul(aim,speed)
    if(p.autoLevel!==false){
      // Check the nearby surface and a short look ahead in the commanded
      // direction. The second sample sees the next bulkhead while passing
      // parallel to the first. Exact swept collision remains independent.
      const probe=Math.min(.27*speed,96+.92*distance)
      const limit=(point,margin,along)=>{
        const n=normalTo(ship,point),closing=-dot(thrust,n)
        if(closing<=0)return
        const free=Math.max(0,margin-along*dot(aim,n))
        const brake=Math.min((3.8+.84*free)*(fast?1.87:1),Math.max(0,free-.31)*2.1)
        if(closing>brake){
          const slide=add(thrust,mul(n,closing-brake))
          // Keep the stick bearing on long approaches. Hand off to the
          // local tangent only as the pilot starts skimming a surface.
          const hold=smooth((free-26)/310)
          thrust=mix(slide,mul(thrust,brake/closing),hold)
        }
      }
      if(speed>3.8+.84*distance)limit(start,distance,0)
      const point=add(start,mul(aim,probe))
      const margin=gap(ship,point)-room
      if(margin<distance-.04)limit(point,margin,probe)
    }
    target=mul(globalFrame(ship,thrust),1e-6)
    rate=dot(p.velocity,target)<0||len(p.velocity)>len(target)?10.9:6.9
  }
  accelerate(p,target,rate,dt,p.autoLevel!==false&&direction)
  if(len(p.velocity)<1e-9)p.velocity=ZERO
}
// An unpaired pilot can be stationary in the body frame while an
// orbital convoy travels kilometres in one step. Test the relative
// chord, even if neither endpoint is close to the vessel.
function crossing(p,before,dt,time){
  if(p.ride||p.outer||p.plan||p.following||p.near<0||p.near>4)return false
  const travel=len(sub(p.pos,before))*1.e6
  const motion=travel+dt*720000
  if(p.alt>2.76+motion*1.e-6)return false
  for(const q of formations[p.near]){
    const guard=motion+2.27*q.capital.h+14400
    const delta=mul(sub(p.pos,q.planet),1.e6)
    // Radial thickness is much smaller than the axial baseline. Reject
    // the entire reserved orbit before evaluating its moving local pose.
    if(Math.abs(len(delta)-q.radius)>motion+.35*q.capital.h+8300)continue
    const ship=f.at(q.world,q.index,time)
    const b=f.local(ship,p.pos)
    if(len(b)>guard)continue
    const prior=f.at(q.world,q.index,time-dt)
    const start=f.local(prior,before)
    const step=sub(b,start)
    const nearest=add(start,mul(step,clamp(-dot(step,start)/Math.max(1e-8,dot(step,step)))))
    if(len(nearest)>2.27*q.capital.h+14400)continue
    const hit=stop(ship,start,b)
    if(!hit)continue
    ride(p,ship,{world:q.world,index:q.index,site:0})
    p.pos=f.global(ship,hit.p)
    p.mode='manual'
    return true
  }
  return false
}
function neighbors(p,peers,t){
  if(!p.ride||!peers.some(q=>q.ride&&q.ride.ship.t!==t))return peers
  return peers.map(q=>{
    const prior=q.ride?.ship
    if(!prior||prior.t===t||prior.q!==p.ride.ship.q)return q
    const current=p.ride.ship
    const offset=rideOffset(q,prior,current)
    return {...q,pos:f.global(current,offset)}
  })
}
export const flotilla={crossing,neighbors,enabled:f.enabled,reset,catalog,menu,request,order,rotate,after,guide,gap,stop,protect,steer}
