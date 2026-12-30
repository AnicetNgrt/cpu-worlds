// Meter-scale navigation in a double-precision tangent frame on Aurelia.
import {portsClosed} from './retirement.mjs'
import {altitude,radial as y,east as x} from './habitat-plan.mjs'
import {localGap,moveInCity,havenGap,moveInHaven,clearSegment,clearHaven} from './habitat-contact.mjs'
import {approach,sightline,progress} from './approach.mjs'
import {alongStreet,corridor,openSky} from './corridor.mjs'
import {occupied,lineOfFlight,nearby,roomAt,schedule,interrupted} from './berths.mjs'
import {district,districtRoute,siteAt} from './habitat-factory.mjs'
import {shoreX,shoreZ,shoreUp} from './habitat-coast.mjs'
import {inHaven,havenRoute,havenPose,havenPosition,havenLocal,havenOrigin,shoreDir} from './habitat-coastal.mjs'
const add=(a,b)=>a.map((v,i)=>v+b[i]),sub=(a,b)=>a.map((v,i)=>v-b[i])
const scale=(a,w)=>a.map(v=>w*v)
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
const unit=a=>scale(a,1/Math.hypot(...a))
const z=unit(cross(x,y))
export const quayOrigin=add([24,6,69],scale(y,16+altitude))
const direction=([a,b,c])=>add(add(scale(x,a),scale(y,b)),scale(z,c))
export const absolutePosition=v=>add(quayOrigin,scale(direction(v),1e-6))
export const quayLocal=p=>{
  const q=scale(sub(p,quayOrigin),1e6)
  return [dot(q,x),dot(q,y),dot(q,z)]
}
export const quayView=(point,target)=>{
  const forward=unit(direction(sub(target,point))),right=unit(cross(y,forward))
  return {pos:absolutePosition(point),forward,right,up:cross(forward,right),tanHalf:.55,near:1}
}
export const habitatNames=['Solenne Quay','Flight pier','Arrivals','Refinery']
export const urbanPorts=[...habitatNames,'Strand','Tram station','Exchange','Underworks']
export function habitatPose(which,slot=0){
  const sign=(slot%2?1:-1)*Math.ceil(slot/2)
  if(which===7)return quayView([106+32*sign,-186+sign*3,796+sign*12],[0,-92,-160])
  if(which===6)return quayView([-362+sign*27,237+slot*8,-463+slot*3],[38,97,-371])
  if(which===5)return quayView([sign*2.08,13.775,-393.26],[sign*2.08-13,13.67,-397.9])
  if(which===4)return quayView([9.39+((slot%2)-.5)*2.1,1.776,68.12+Math.floor(slot/2)*2.49],[5.41,7.63,-39.4])
  if(which===3)return quayView([817+16*sign,121+Math.abs(sign)*5,497-19*sign],[578,4,36])
  if(which===2)return quayView([seat(slot),1.77,270+Math.floor(slot/8)*10],[0,4.3,235])
  if(which===1)return quayView([-162+25*sign,31+Math.abs(sign)*4,392+sign*5],[-25,12,252])
  return quayView([-463-slot*23,294+slot*4,691+slot*11],[16,52,-216])
}

// Distinct radial intercepts prevent a dozen simultaneous arrivals from
// fighting for a single point before they fan out over the terminal.
const gates=[[0,0],[1,0],[-1,0],[0,1],[0,-1],[1,1],[-1,1],[1,-1],[-1,-1],[2,0],[0,2],[-2,0],[0,-2],[2,1],[-2,1],[1,2]]
export const portNormal=slot=>{
  const [u,v]=gates[slot%gates.length]
  return unit(add(y,direction([u*.017,0,v*.017])))
}
export const portUp=direction([-.24,0,-1])
const seat=slot=>[0,-4,4,-8,8,-12,12,-16][slot%8]
const clamp=t=>Math.min(1,Math.max(0,t))
const ease=t=>clamp(t)**2*(3-2*clamp(t))
const mix=(a,b,t)=>a.map((v,i)=>v+(b[i]-v)*t)
export function inPort(pos){
  if(portsClosed)return false
  const u=pos[0]-quayOrigin[0],v=pos[1]-quayOrigin[1],w=pos[2]-quayOrigin[2]
  return u*u+v*v+w*w<.017*.017||inHaven(pos)||!!siteAt(pos)
}
export function localSpacing(pos,original){
  if(portsClosed)return original
  const lot=siteAt(pos,.337)
  if(lot||inHaven(pos,.337)){
    const gap=Math.hypot(...sub(pos,lot?.origin??havenOrigin))
    let scale=24e-6
    // Close formations keep a walking clearance on aerial transfer lines
    // over the public decks. Preserve space for unfettered manual flight.
    if(gap<.00324){
      const q=(lot?.local??havenLocal)(pos)
      const sample=support(pos,q)
      if(sample.standing)return 1.6e-6
      // Separation is projected repeatedly for every nearby pilot.
      // The unexpanded hull distance is the same at this exact point
      // even when different observers ask for different clearances.
      const clearance=sample.gap??=(lot?.gap??havenGap)(q)
      scale=1.6e-6+(scale-1.6e-6)*ease((clearance-2.1)/18)
    }
    return Math.min(original,scale+(original-scale)*ease((gap-.017)/.32))
  }
  const u=pos[0]-quayOrigin[0],v=pos[1]-quayOrigin[1],w=pos[2]-quayOrigin[2]
  const sq=u*u+v*v+w*w
  if(sq>=.337*.337)return original
  let scale=24e-6
  if(sq<.00324**2){
    const [a,b,c]=quayLocal(pos)
    if(support(pos,[a,b,c]).standing)return 1.6e-6
    if(Math.abs(a)<104&&c>211&&c<372)scale=1.6e-6+(scale-1.6e-6)*ease(Math.max((b-2.1)/19,(c-297)/55))
    else if(Math.abs(a)<24&&c>-407&&c< -386)scale=1.6e-6+(scale-1.6e-6)*ease((b-14.15)/18)
    else if(Math.abs(a)<24&&c>45&&c<128)scale=1.6e-6+(scale-1.6e-6)*ease((b-2.13)/19)
  }
  return Math.min(original,scale)
}
export function escortBerth(p,slot){
  const lot=siteAt(p.pos)
  if(lot||inHaven(p.pos)){
    const gap=lot?.gap??havenGap
    const side=slot%2?-1:1,rank=1+(slot>>1)
    if(p.foot){
      const [a,b,c]=(lot?.local??havenLocal)(p.pos)
      for(let i=0;i<16;++i){
        const angle=(side*rank*1.231+i*1.319)
        const candidate=[a+(2.97+.39*rank)*Math.cos(angle),b,c+(2.97+.39*rank)*Math.sin(angle)]
        const n=[],height=gap(candidate,true,n,1.)
        if(n[1]>.95&&height>-.32&&height<.41){
          candidate[1]+=.004-height
          if(gap(candidate,true,null,.01)>=-.0001)return (lot?.position??havenPosition)(candidate)
        }
      }
    }
    return add(p.pos,add(scale(p.right,side*rank*25e-6),add(scale(p.forward,-(37+rank*5)*1e-6),scale(lot?.up??shoreUp,10e-6))))
  }
  const [a,b,c]=quayLocal(p.pos)
  const low=Math.abs(a)<96&&b<5&&c>215&&c<290,side=(slot%2?1:-1)*Math.ceil((slot+1)/2)
  if(low)return absolutePosition([a+side*2.74,b,Math.min(297,c+3.68)])
  const u=Math.floor(slot/2)
  return add(p.pos,add(scale(p.right,side*25e-6),add(scale(p.forward,-(37+u*5)*1e-6),scale(y,8e-6))))
}
// Fly through the open channel in front of the passenger apron, slowing
// from planetary distances to a walk. Time brackets bound every leg.
export function portRoute(p,habitat){
  const end=habitatPose(habitat,p.slot)
  const enter=quayLocal(p.pos)
  const deck=habitat===2
  const path=[]
  const addLeg=(point,duration,focus)=>{
    const start=path.length?path.at(-1).goal:p.pos
    const goal=absolutePosition(point)
    const length=1e6*Math.hypot(...sub(start,goal))
    if(length<.00001)return
    path.push({start,goal,length,focus,duration})
  }
  const far=Math.hypot(...enter)>16000
  const lane=seat(p.slot),row=Math.floor(p.slot/8)
  const sign=(p.slot%2?1:-1)*Math.ceil(p.slot/2),slot=p.slot
  const high=habitat>=4
  const trip=quayLocal(end.pos)
  const near=enter[2]>204&&enter[2]<329&&enter[1]<14&&Math.abs(enter[0])<154
  const platform=enter[2]>-405&&enter[2]<-385&&Math.abs(enter[0])<21&&enter[1]>11&&enter[1]<16.56
  let egress=enter
  if(!far&&near){
    egress=[enter[0],5.54,354]
    addLeg(egress,1.44,[0,5,238])
  }else if(!far&&platform){
    egress=[-24.65+sign*-.519,13.84,-393.27]
    addLeg(egress,1.29,[0,13,-399])
  }
  if(!far&&(high||platform||egress[2]<285||egress[1]<0)){
    egress=[egress[0],Math.max(egress[1],485+16*row),egress[2]]
    addLeg(egress,1.66,[0,121,-326])
  }
  if(high){
    const focus=[0,68,-343]
    if(far)addLeg([630+lane*23,1090+row*63,2480+sign*37],2.65,focus)
    if(habitat===7){
      addLeg([trip[0],475,897+slot*11],1.59,focus)
      addLeg([trip[0],78,1340+slot*16],1.53,[0,-52,-310])
      addLeg(trip,2.27,[0,-92,-160])
    }else if(habitat===6){
      addLeg([trip[0],486,trip[2]],2.53,[38,97,-371])
      addLeg(trip,2.71,[38,97,-371])
    }else{
      const interchange=habitat===5
      const goal=interchange?[trip[0]-13,13.67,-397.9]:[5.41,7.63,-39.4]
      const staging=interchange?[-24.65-sign*.519,13.84,-393.27]:[trip[0],28.7,trip[2]]
      addLeg([staging[0],420+slot*12,staging[2]],2.49,focus)
      addLeg([staging[0],102.12+slot*4,staging[2]],1.82,[0,19,-323])
      addLeg(staging,1.96,goal)
      addLeg(trip,1.91,goal)
    }
    return {path,time:0,end}
  }
  if(far){
    const target=quayLocal(end.pos)
    const offset=deck?[lane*6,row*25,row*42]:sub(target,quayLocal(habitatPose(habitat).pos))
    addLeg(add([630,1060,2480],offset),2.65,[0,60,0])
  }
  if(deck){
    const X=seat(p.slot)
    if(far||egress[2]>470||egress[2]<210||egress[1]>60)addLeg([X*5,60+row*14,480+row*23],far?1.95:1.55,[0,5,223])
    addLeg([X*3,6.1+row,317+row*8],1.45,[0,2.9,231])
  }
  if(habitat===3)addLeg(quayLocal(end.pos),2.73,[578,4,36])
  else addLeg(quayLocal(end.pos),deck?2.45:habitat?2.68:2.08,deck?[0,4.3,235]:habitat?[-25,12,252]:[16,52,-216])
  return {path,time:0,end}
}
// Each corner is trimmed inside a certified free sphere. A quadratic
// Bezier remains in that sphere and shares its endpoint tangents with
// both lines. The whole itinerary uses a single arc-length clock.
function rounding(points,gap,position){
  const path=[]
  let length=0
  const distance=(a,b)=>Math.hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2])
  const curve=(a,b,c,t)=>{
    const x=a+(b-a)*t,y=b+(c-b)*t
    return x+(y-x)*t
  }
  function append(q){
    if(path.length)length+=distance(q,path[path.length-1].q)
    path.push({q,pos:position(q),length})
  }
  append(points[0])
  for(let i=1;i+1<points.length;i++){
    const q=points[i],a=points[i-1],b=points[i+1]
    const left=distance(a,q),right=distance(b,q)
    const size=.42*Math.min(left,right)
    const radius=.98*Math.min(size,gap(q,true,null,size))
    if(radius<1e-5){append(q);continue}
    const from=mix(q,a,radius/left),to=mix(q,b,radius/right)
    for(let j=0;j<=32;j++){
      const t=j/32
      append([curve(from[0],q[0],to[0],t),curve(from[1],q[1],to[1],t),curve(from[2],q[2],to[2],t)])
    }
  }
  append(points.at(-1))
  return {path,length}
}
const visibleIn=id=>district(id)?.clearSegment??(id===0?clearHaven:clearSegment)

// Two residents of a district can join one another directly. Only
// interplanetary transfers need a departure into the orbital chart.
export function sameStreet(p,leader){
  if(portsClosed)return false
  if(p.near!==leader.near||p.sector!==leader.sector)return false
  const origin=p.near===0?havenOrigin:p.near===1?quayOrigin:district(p.near)?.origin
  if(!origin)return false
  const inside=v=>Math.hypot(v[0]-origin[0],v[1]-origin[1],v[2]-origin[2])<.004
  return inside(p.pos)&&inside(leader.pos)
}
function companion(start,end,seat,floor,blocks,surface,visible,radius){
  const clear=lineOfFlight(visible,blocks)
  let reserve
  const free=q=>{
    if(floor){
      const normal=[],height=surface(q,true,normal,.46)
      if(!(normal[1]>.86)||height<-.32||height>.41)return
      q[1]+=.005-height
      // Lowering a berth beside a sill can leave the nearest face
      // side-on. Confirm the same support the walking rig will use.
      normal.length=0
      const gap=surface(q,true,normal,.161)
      if(!(gap>=0&&gap<.16&&normal[1]>.86))return
    }
    if(seat.closed?.some(v=>Math.hypot(...sub(q,v))<.84))return
    return roomAt(q,blocks)>=0&&(floor||surface(q,true,null,.03)>=0)&&visible(end,q)
  }
  // Preserve the berth while the leader walks. If a column or a curb
  // closes the gap, look for a place on this side of the same floor.
  const previous=seat.street
  const range=Math.hypot(...sub(start,end))
  if(previous&&previous.floor===floor&&Math.hypot(...previous.offset)<=Math.max(12.41,radius+.29)){
    const q=add(end,previous.offset)
    if(free(q)){
      if(range>36||clear(start,q))return q
      reserve=q
    }
  }
  if(floor&&range>1.82&&range<5.55){
    const q=start.slice()
    if(free(q)&&clear(start,q))return q
  }
  const a=Math.atan2(start[2]-end[2],start[0]-end[0])
  const radii=floor?[3.36,2.14,4.76,6.7,9.3,12.4]:[radius,radius+1.9,radius+3.8,radius+5.7,24,32,48]
  for(const r of radii)for(let i=0;i<24;i++){
    if(i===0&&reserve&&r>Math.max(12.41,radius+.29))return reserve
    const turn=(i%2?1:-1)*Math.ceil(i*.5)*Math.PI/12
    const q=[end[0]+r*Math.cos(a+turn),end[1],end[2]+r*Math.sin(a+turn)]
    if(!free(q))continue
    if(range>36||clear(start,q))return q
    reserve??=q
  }
  return reserve
}
function streetRoute(p,leader,seat,others,local,position,surface,visible){
  const start=local(p.pos),end=local(leader.pos)
  const blocks=[]
  const reserve=(pos,radius)=>{
    const at=local(pos)
    const d=Math.hypot(...sub(start,at))
    if(d>1.59)blocks.push({at,radius:Math.min(d-.00005,radius+.11)})
  }
  for(const q of others){
    if(q===p||q.sector!==p.sector||!sameStreet(p,q))continue
    reserve(q.pos,q.escort?.urban||q.order?.follow===leader.id?1.6:.5*(1.6+localSpacing(q.pos,24e-6)*1e6))
    if(q.escort?.street&&q.following===leader.id)reserve(q.escort.street.goal,1.66)
  }
  const floor=!!leader.foot||support(leader.pos,end).standing
  const radius=Math.max(3.36,1.22+.5*localSpacing(leader.pos,24e-6)*1e6)
  const target=companion(start,end,seat,floor,blocks,surface,visible,radius)
  if(!target){seat.closed=null;return}
  const clear=lineOfFlight(visible,blocks)
  const gap=(q,...args)=>roomAt(q,blocks,surface(q,...args))
  const goal=position(target),span=Math.hypot(...sub(target,start))
  const path=corridor([{start:p.pos,goal,length:span}],local,clear,gap)
  if(!path){
    // A clear line of sight can still be sealed on the far side by
    // other arrivals. Try the next reachable opening on the next pass.
    const closed=seat.closed??=[]
    closed.push(target)
    if(closed.length>20)closed.shift()
    return
  }
  seat.closed=null
  const walk=!!p.foot&&floor&&span<8&&path.length===2
  if(!walk&&p.foot&&floor&&path.length===2){
    // Take off for a long crossing. Keep the floor all the way
    // through a short join or under a roof with no free headroom.
    const u=Math.min(.25,4/span),height=Math.min(3,.046*span)
    const a=mix(start,target,u),b=mix(start,target,1-u)
    a[1]+=height;b[1]+=height
    if(clear(start,a)&&clear(a,b)&&clear(b,target))path.splice(1,0,a,b)
  }
  return {...rounding(path,gap,position),index:0,walked:0,offset:sub(target,end),
    anchor:leader.pos,goal,floor,blocks,walk}
}
// Compare the two complete chords, including the stationary intent
// of a pilot who has yet to move on this simulation step.
function crossesFollower(p,from,next,others,dt,margin){
  for(const q of others){
    if(q===p||q.sector!==p.sector||!q.escort?.urban&&!q.order?.follow&&!p.escort?.urban)continue
    const prior=q.instrumentTime===p.instrumentTime&&q.shutter?dt*1e-6:0
    const x=from[0]-q.pos[0]+(prior?q.shutter[0]*prior:0)
    const y=from[1]-q.pos[1]+(prior?q.shutter[1]*prior:0)
    const z=from[2]-q.pos[2]+(prior?q.shutter[2]*prior:0)
    const u=next[0]-q.pos[0]-x,v=next[1]-q.pos[1]-y,w=next[2]-q.pos[2]-z
    const toward=-(x*u+y*v+z*w)
    if(toward<=0)continue
    const t=Math.min(1,toward/Math.max(1e-26,u*u+v*v+w*w))
    const safe=Math.min(margin*margin,(x*x+y*y+z*z)*.999998)
    if((x+t*u)**2+(y+t*v)**2+(z+t*w)**2<safe)return true
  }
  return false
}
// A manual turn can cross another pilot's chord even when both
// endpoints are clear. Keep the longest safe prefix of that step.
export function guardStreet(p,from,others,dt){
  if(!others.length||p.pos===from||!inPort(p.pos))return
  if(!crossesFollower(p,from,p.pos,others,dt,1.60001e-6))return
  let lo=0,hi=1
  for(let i=0;i<16;i++){
    const t=(lo+hi)*.5
    if(crossesFollower(p,from,mix(from,p.pos,t),others,dt,1.60001e-6))hi=t
    else lo=t
  }
  p.pos=mix(from,p.pos,lo)
}
export function followStreet(p,leader,seat,others,dt){
  const id=p.near,lot=district(id)
  const local=lot?.local??(id===0?havenLocal:quayLocal)
  const position=lot?.position??(id===0?havenPosition:absolutePosition)
  const surface=lot?.gap??(id===0?havenGap:localGap)
  const visible=visibleIn(id)
  let route=seat.street
  const remaining=route?route.length-route.walked:0
  const moved=route?Math.hypot(...sub(leader.pos,route.anchor))*1e6:Infinity
  if(!route||!route.floor&&leader.foot||moved>Math.min(3,.025+.04*remaining)||
      seat.previous&&Math.hypot(...sub(p.pos,seat.previous))>.12e-6){
    if(seat.retry>0){seat.retry-=dt;return}
    route=streetRoute(p,leader,seat,others,local,position,surface,visible)
    if(!route){seat.retry=.071;seat.pace=0;return}
    seat.street=route
  }
  const distance=route.length-route.walked
  const lead=Math.min(60,leader.speed*1e6)
  const speed=route.walk?Math.min(3.18,lead+1.62+distance*.88):
    Math.min(1150,Math.max(3.18,1.72*distance-2.7)+lead)
  const pace=seat.pace??0
  seat.pace=pace+(speed-pace)*(1-Math.exp(-dt*6.4))
  const step=Math.min(distance,.5*(pace+seat.pace)*dt,dt*(3.25*distance+.61+lead))
  route.walked=Math.min(route.length,route.walked+step)
  const goal=alongStreet(route,route.walked,lineOfFlight(visible,route.blocks))
  const next=goal??route.goal
  if(interrupted(p,next,others,localSpacing)||crossesFollower(p,p.pos,next,others,dt,1.618e-6)){
    if(route.goal)(seat.closed??=[]).push(local(route.goal))
    seat.street=null;seat.pace=0
    seat.retry=.07+.021*(seat.slot%4)
    return
  }
  seat.previous=p.pos=next
  if(!goal)seat.pace=Math.min(lead,seat.pace)
  const error=Math.hypot(...sub(next,route.goal))
  p.mode=error<(p.mode==='formation'?1.7e-6:.28e-6)?'formation':'rendezvous'
}

// A local ceiling changes the departure point of the planetary lift.
// Test the actual planetary radial, including the slight divergence of
// the local plumb lines near the edge of a district. Store only plain
// data in the flight plan so a resumed pilot keeps the very same route.
export function portExit(p,body){
  if(!inPort(p.pos))return null
  const lot=district(body.id),coast=body.id===0
  const local=lot?.local??(coast?havenLocal:quayLocal)
  const position=lot?.position??(coast?havenPosition:absolutePosition)
  const gap=lot?.gap??(coast?havenGap:localGap)
  const visible=visibleIn(body.id)
  const q=local(p.pos)
  if(Math.hypot(...q)>4600||q[1]>920)return null
  const toward=(a,h)=>{
    const v=position(a)
    return local(add(v,scale(unit(sub(v,body.pos)),h*1e-6)))
  }
  const clear=(a,b,hit)=>visible(a,b[1]===1300?toward(a,1300-a[1]):b,hit)
  const route=openSky(q,1300,clear,gap)
  if(!route)return {blocked:true}
  const margin=v=>Math.max(1.85,1.77+gap(v,true,null,280))*1e-6
  if(route.length===1)return {eye:p.pos,margin:margin(q)}
  const edge=route.at(-1),last=toward(edge,32)
  route.push(last)
  const arc=rounding(route,gap,position)
  const duration=.62+.29*Math.sqrt(arc.length)
  return {eye:position(last),margin:margin(last),...arc,time:0,duration,index:0}
}
export function leavePort(p,arc,body,dt){
  const t=clamp((arc.time+=dt)/arc.duration)
  const distance=progress(t,arc.length,Math.max(10,arc.length*.55))*arc.length
  const point=alongStreet(arc,distance,visibleIn(body.id))
  p.pos=point??arc.eye
  return !point
}
function flightPath(p,a,others,dt){
  const coast=a.body?.id===0,lot=district(a.body?.id)
  const {path,end}=lot?districtRoute(p,a.habitat,lot):(coast?havenRoute:portRoute)(p,a.habitat)
  const local=lot?.local??(coast?havenLocal:quayLocal)
  const position=lot?.position??(coast?havenPosition:absolutePosition)
  const reserve=q=>(lot?.pose??(coast?havenPose:habitatPose))(q.plan.habitat,q.slot)
  const blocks=occupied(p,others,local,localSpacing,reserve)
  const visible=lineOfFlight(visibleIn(a.body.id),blocks)
  const surface=lot?.gap??(coast?havenGap:localGap)
  const gap=blocks.length?(q,...args)=>roomAt(q,blocks,surface(q,...args)):surface
  const up=lot?.up??(coast?shoreUp:y)
  let shifted=false
  if(blocks.length){
    const origin=local(p.pos),goal=local(end.pos)
    const extra=Math.max(0,.5*(localSpacing(end.pos,24e-6)*1e6-1.6))
    const q=nearby(origin,goal,blocks,surface,visibleIn(a.body.id),extra)
    if(!q)return null
    if(q!==goal){
      shifted=true
      end.pos=position(q)
      if(path.length)path.at(-1).goal=end.pos
      else path.push({start:p.pos,goal:end.pos,length:Math.hypot(...sub(origin,q))})
    }
  }
  const points=path.length?corridor(path,local,visible,gap):[local(p.pos),local(end.pos)]
  if(!points)return null
  const route=rounding(points,gap,position)
  const aim=path.length&&!shifted?position(path.at(-1).focus):add(end.pos,scale(end.forward,shifted?20e-6:1e-6))
  const pose={eye:end.pos,aim,up,street:true}
  const view=approach(p,pose,route.length)
  const plan={...route,pose,view,time:0,index:0,end,blocks}
  schedule(p,plan,others,dt,visibleIn(a.body.id))
  return plan
}
export function arrivePort(p,a,dt,others=[]){
  // An arriving group may brush a stationary observer. Recover its
  // surveyed berth on the following tick without recentering free look.
  if(p.mode==='habitat'){p.pos=a.quay.end.pos;return}
  const plan=a.quay??=flightPath(p,a,others,dt)
  if(!plan){
    p.plan=null
    p.mode='manual'
    return
  }
  plan.time+=dt
  if(plan.time<=0)return
  const {view,pose,path,length}=plan
  const t=clamp(plan.time/view.duration)
  const visible=lineOfFlight(visibleIn(a.body.id),plan.blocks)
  const point=alongStreet(plan,progress(t,length,view.near)*length,visible)
  if(interrupted(p,point??plan.end.pos,others,localSpacing)){
    a.quay=flightPath(p,a,others,dt)
    return
  }
  if(!point){
    Object.assign(p,plan.end)
    p.mode='habitat'
    p.velocity=[0,0,0]
    return
  }
  p.pos=point
  const {forward,up}=sightline(view,pose,t)
  p.forward=forward
  p.up=up
  p.right=cross(up,forward)
}

export function localSpeed(p,nominal){
  if(portsClosed)return nominal
  const coast=p.near===0,lot=district(p.near)
  const delta=sub(p.pos,lot?.origin??(coast?havenOrigin:quayOrigin))
  const d=dot(delta,delta)
  if(d>.14*.14)return nominal
  const q=(lot?.local??(coast?havenLocal:quayLocal))(p.pos)
  const clearance=(lot?.gap??(coast?havenGap:localGap))(q)
  const walk=1.46+.515*Math.max(0,clearance-1.42)
  let velocity=Math.min(nominal,walk*1e-6)
  velocity+=(nominal-velocity)*ease((Math.sqrt(d)-.017)/.122)
  const speed=Math.hypot(...p.velocity)
  if(speed>5*velocity)p.velocity=scale(p.velocity,5*velocity/speed)
  return velocity
}

// Query in metres. Only the first plane intersecting the intended flight
// vector can require braking. Side walls, the floor and objects behind
// the pilot do not determine the speed of a clear line down a street.
export function streetCourse(p,speed,precision){
  if(portsClosed)return null
  const lot=district(p.near),coast=p.near===0
  if(!lot&&!coast&&p.near!==1)return null
  const origin=lot?.origin??(coast?havenOrigin:quayOrigin)
  const delta=sub(p.pos,origin)
  if(dot(delta,delta)>.14*.14)return null
  const local=lot?.local??(coast?havenLocal:quayLocal)
  const point=local(p.pos)
  const distance=Math.hypot(...point)
  const outside=Math.max(0,Math.hypot(point[0],point[2])-2600)
  const stride=p.foot?(precision?2.16:6.4):24+1.05*Math.max(0,Math.abs(point[1])-18)
  const limit=(stride+1.8*outside)*1e-6
  speed=Math.min(speed,limit+(speed-limit)*ease((distance-.012e6)/.122e6))
  const course={speed}
  if(distance>7000)return course
  const cast=lot?.clearSegment??(coast?clearHaven:clearSegment)
  const global=lot?.direction??(coast?shoreDir:direction)
  const axes=[lot?.x??(coast?shoreX:x),lot?.up??(coast?shoreUp:y),lot?.z??(coast?shoreZ:z)]
  course.predict=(dir,range)=>{
    const ray=axes.map(v=>dot(v,dir)),hit={}
    cast(point,add(point,scale(ray,range)),hit)
    if(hit.normal)return {normal:global(hit.normal),distance:range*hit.fraction}
  }
  return course
}
export function clearPort(p,old){
  if(!inPort(p.pos))return
  const coast=inHaven(p.pos),lot=siteAt(p.pos)
  const toLocal=lot?.local??(coast?havenLocal:quayLocal)
  const end=toLocal(p.pos)
  if(end.some(v=>Math.abs(v)>5400))return
  const q=(lot?.move??(coast?moveInHaven:moveInCity))(toLocal(old),end,(x,y,z,increment)=>{
    const normal=(lot?.direction??(coast?shoreDir:direction))([x,y,z])
    const colliding=dot(normal,p.velocity)
    if(colliding<0)p.velocity=sub(p.velocity,scale(normal,colliding))
    const closing=x*increment[0]+y*increment[1]+z*increment[2]
    if(closing<0){
      increment[0]-=closing*x
      increment[1]-=closing*y
      increment[2]-=closing*z
    }
  })
  p.pos=(lot?.position??(coast?havenPosition:absolutePosition))(q)
}

// Track a pedestrian only when a real upward-facing surface supports them.
// The weak map follows the immutable positions already sampled by spacing.
const supportCache=new WeakMap()
function support(pos,q){
  const cached=supportCache.get(pos)
  if(cached&&cached.x===pos[0]&&cached.y===pos[1]&&cached.z===pos[2])return cached
  const n=[]
  const coast=inHaven(pos),lot=siteAt(pos)
  const near=lot?.local??(coast?havenLocal:quayLocal)
  const face=(lot?.gap??(coast?havenGap:localGap))(q??near(pos),true,n,.161)
  const sample={x:pos[0],y:pos[1],z:pos[2],standing:face<.16&&face>-.041&&n[1]>.78,gap:null}
  supportCache.set(pos,sample)
  return sample
}
export function activity(p,old,dt){
  if(!inPort(p.pos)||p.mode==='approach'||!support(p.pos).standing){
    p.foot=null
    return
  }
  const motion=scale(sub(p.pos,old),1e6)
  const coast=inHaven(p.pos),lot=siteAt(p.pos)
  const east=lot?.x??(coast?shoreX:x),north=lot?.z??(coast?shoreZ:z)
  const dx=dot(motion,east),dz=dot(motion,north)
  const displacement=Math.hypot(dx,dz)
  const pace=displacement/Math.max(.0001,dt)
  const stopped=pace<.039||pace>19
  const speed=stopped?0:Math.min(3.21,pace)
  const cycleMetres=Math.max(.85,Math.min(1.48,.57+.57*speed))
  const gait=((p.foot?.[0]??0)+(stopped?0:displacement/cycleMetres))%1
  const heading=stopped?Math.atan2(dot(p.forward,east),dot(p.forward,north)):Math.atan2(dx,dz)
  p.foot=[gait,speed,heading]
}
// A broken step or low hover is still personal-scale transport. Support
// alone is an unsafe test for spawning a full hull. Use the same clearance
// envelope as localSpacing, including the other pilot during a transition.
// Leave the foot contact and gait simulation alone when feet leave the deck.
function suited(p,viewer){
  if(!viewer||p.sector!==viewer.sector||!inPort(p.pos))return null
  const delta=sub(p.pos,viewer.pos)
  const d2=dot(delta,delta)
  if(d2>6.7e-2**2)return null
  const lot=siteAt(p.pos),coast=inHaven(p.pos)
  if(!lot&&!coast&&p.near!==1)return null
  if(d2>24e-6**2&&localSpacing(p.pos,24e-6)>=24e-6)return null
  const east=lot?.x??(coast?shoreX:x),north=lot?.z??(coast?shoreZ:z)
  return [0,0,Math.atan2(dot(p.forward,east),dot(p.forward,north))]
}
export function crewPeer({p},viewer){
  const {id,name,pos,forward,up}=p
  const peer={id,name,pos,forward,up}
  // Keep the private kinematics on the server side of the JSON/metadata ABI.
  const walk=p.passenger?.foot||((p.plan?.attached||p.plan?.ingress?.staged)&&p.plan.foot)||p.platform?.foot||p.outfit||p.foot||suited(p,viewer)
  if(walk)Object.defineProperty(peer,'onDeck',{value:walk})
  return peer
}
