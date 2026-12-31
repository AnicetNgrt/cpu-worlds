// Coordinates and radii mirror core.h. Distances are in thousands of kilometres.
import {civAt as wallsAt,civWay as wallAhead,civTrials,civSetDown,civHeld} from './civ-course.mjs'
import * as horizon from './horizon.mjs'
import * as tether from './tether.mjs'
import * as ringPace from './ring-pace.mjs'
import * as ringUp from './ring-up.mjs'
import {restoreTrunk} from './lift-contact.mjs'
import {divert as clearTrunkPath} from './trunk-contact.mjs'
import {stageClimber} from './cable-route.mjs'
import {step as walkDeck,together,dismount,walkOff} from './passenger.mjs'
import {boarding,rendezvous,carriedPeers,ticketFor,deckSlot} from './boarding.mjs'
import {pickup,walkIn} from './ingress.mjs'
import {transitSuit} from './transit-suit.mjs'
import {leavingLanding,leaveLanding} from './landing.mjs'
import {approach,clearChord,sightline} from './approach.mjs'
import {town,nearestTown,hasTowns,sameTown} from './settlements.mjs'
import {retired,portsClosed} from './retirement.mjs'
import {clearDistrict,townSpacing,slideTown,townExit,leaveTown,townSuit,townVisit,townVisitor,arriveTown} from './municipal.mjs'
import {visitStreet,crossStreet,rememberPlate,departingPlate,leavePlate} from './district-route.mjs'
import {wearSuit} from './traveller.mjs'
import {flotilla} from './habitat-helm.mjs'
import {leaving,disembark} from './castoff.mjs'
import {leavingYard,leaveYard} from './yard-route.mjs'
import {worldSecond} from './clock.mjs'
import {structures as bridgeWalls} from './structures.mjs'
import {bridgeFor} from './bridge-tram.mjs'
import {meridianCentre,stationRadius,shipGap,launch,stationGap,stationSpeed,clearStation,
  dockPath,dockView,localVector,north,convoyHull,convoyPath} from './habitat-orbit.mjs'
import {inPort,localSpacing,localSpeed,clearPort,arrivePort,escortBerth,portNormal,portUp,habitatNames,urbanPorts,activity,portExit,leavePort} from './habitat.mjs'
import {sameStreet,followStreet,guardStreet} from './habitat.mjs'
import {industries,district,siteAt} from './habitat-factory.mjs'
import {havenSites,inHaven,havenNormal,havenUp} from './habitat-coastal.mjs'
import {river as riverNetwork} from './surface.mjs'
import {surfaceHeight as landHeight,civWalk,civStand,thresholds} from './civ-land.mjs'
import {rooms,roomFloor,roomAt} from './under-rooms.mjs'
const surfaceHeight=rooms?(id,x,y,z,info,range)=>roomFloor(id,x,y,z,range)??landHeight(id,x,y,z,info,range):landHeight
import {civAt,civOver} from './civ-course.mjs'
import {crossThreshold,nearWalk,checkSeams,underpass,cohort,clearCohort} from './threshold.mjs'
import {drive,floors} from './assist.mjs'
import {approachVehicles,slideVehicles} from './vehicle-contact.mjs'
import {accelerate} from './momentum.mjs'
import {riverGuide} from './river-guide.mjs'
import {guardHull} from './civ-hull.mjs'
import {sideFree} from './hull-free.mjs'
import {wayBack} from './way-back.mjs'
import {solid as continentalChart} from './plate-store.mjs'
import {life as naturalCover} from './life-store.mjs'
import {incision} from './incision.mjs'
import {protectTransfers,contact as hitTrunk} from './trunk-contact.mjs'
import {outcropHeight,slideOutcrops,outcropSweep} from './outcrops.mjs'
import {slideTrunks,trunksNear} from './trees.mjs'
import {restoreTreeEye} from './restore-grove.mjs'
import {passages,caveGap,caveLaunch,slideCaves,slideLaunch,caveRise} from './cave-route.mjs'
import {profile as exposure,phase} from './exposure.mjs'
import {steerDebris} from './orbit-route.mjs'
import * as binoculars from './zoom.mjs'
import {travel,here,launchLeg,sail,reframe,orbitBearing,cameraSpace} from './interplanetary.mjs'
import {skyClock} from './daylight.mjs'
import {compact,directions,position,domain,orbits,scale} from './ephemeris.mjs'
import * as newSites from './sites.mjs'
import * as rides from './aboard.mjs'
import * as ease from './ease.mjs'
import * as calmView from './calm.mjs'
import * as curve from './curve.mjs'
const outer=p=>travel?p.outer:horizon.onRoute(p.pos)
const detailed=process.env.SURFACE==='1'
export const bodies = [
  {id:0, name:'Pelagos', pos:[-17,-10,36], radius:10},
  {id:1, name:'Aurelia', pos:[24,6,69], radius:16},
  {id:2, name:'Cinder', pos:[-5,3,24], radius:1.42},
  {id:3, name:'Vesper', pos:[55,-22,-48], radius:14},
  {id:4, name:'Glacia', pos:[-68,24,-24], radius:11}
]
// During a rolling upgrade advertise only destinations rendered by all nodes.
const reference=!!(retired&8)
// Use the registered arrival and terrain clearance for this sector too.
const sledgeHome=true
const initial=reference&&(sledgeHome
  ?[newSites.find('sledge-town'),newSites.find('harbour-ship'),newSites.find('ark')].find(
    v=>v?.id==='sledge-town'?v.body===4&&!v.floats:v?.floats&&v.body===0)
  :[newSites.find('ark'),newSites.find('harbour-ship')].find(v=>v?.floats&&v.body===0))
if(reference&&(!detailed||!travel||process.env.MERIDIAN!=='1'))
  throw Error('A coordinate chart and interplanetary controls are required')
if (process.env.MERIDIAN==='1') {
  bodies[1].rings=true
  if(reference)bodies.push({id:5,horizon:horizon.nadir,reference:true,name:'Deep space',kind:'chart',pos:meridianCentre,radius:0})
  else bodies.push({id:5,horizon:detailed?horizon.nadir:undefined,carrier:true,name:'Meridian',pos:meridianCentre,radius:stationRadius*1e-6,kind:'station'})
}
if(detailed&&tether.enabled&&(tether.sites.length||rides.ready)){
  bodies[0].tether=true
  if(retired&112){
    const stops=tether.sites.map(q=>q.id)
    // The new ride has its own car. Keep retired stations and the old shuttle route hidden.
    if(rides.ready&&!stops.includes('climber'))stops.push('climber')
    bodies[0].cableStops=stops
  }
}
if(detailed&&flotilla.enabled)for(const body of bodies)if(body.id<5)body.fleet=flotilla.catalog(body.id)
const binary={kind:'binary',pos:[-.0452,.0142,.062],radius:.00875,name:'Kestrel'}
export const transferBodies=()=>[...bodies,binary,horizon.gate]
let currentSwarm=null
export function enableBinary(source){
  currentSwarm=source
  if(bodies[5])bodies[5].kestrel=true
}
const ZERO = [0,0,0], X = [1,0,0], Y = [0,1,0], Z = [0,0,1]
const tau = 2*Math.PI
const add = (a,b) => [a[0]+b[0], a[1]+b[1], a[2]+b[2]]
const sub = (a,b) => [a[0]-b[0], a[1]-b[1], a[2]-b[2]]
const mul = (a,k) => [a[0]*k, a[1]*k, a[2]*k]
const dot = (a,b) => a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const cross = (a,b) => [a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
const length = a => Math.sqrt(dot(a,a))
const protectPassage=tether.enabled&&protectTransfers
  ?{local:tether.toLocal,hit:hitTrunk,trim:clearTrunkPath,
     vector:([x,y,z])=>add(add(mul(tether.x,x),mul(tether.up,y)),mul(tether.z,z))}:null
const unit = (a,b=X) => {
  const d=length(a)
  return d>1e-10 ? mul(a,1/d) : b
}
const along = (a,b,t) => add(a,mul(b,t))
const mix = (a,b,t) => along(a,sub(b,a),t)
const clamp = (x,lo=0,hi=1) => Math.min(hi, Math.max(lo,x))
const smooth = x => clamp(x)**2*(3-2*clamp(x))
const tangent = (a,n) => along(a,n,-dot(a,n))
const angle = (a,b) => Math.acos(clamp(dot(a,b),-1,1))
const perpendicular = n => unit(cross(Math.abs(n[1])<0.92 ? Y : Z,n))
const spaceOut=process.env.PERI_CIV_SPACE_OUT==='1'
const spin = (v,axis,t) => {
  const c=Math.cos(t)
  return along(along(mul(v,c),cross(axis,v),Math.sin(t)),axis,dot(axis,v)*(1-c))
}

const callsigns=['Kestrel','Nova','Merlin','Echo','Sparrow','Atlas','Iris','Rook','Vega','Lyra','Vireo','Argo','Talon','Scout','Lumen','Oriel']
const clearance = 0.024
const spacing = shipGap
const ringRoom=!!process.env.PERI_CIV_RING_EXACT
const ringWays=ringRoom?Array.from({length:64},(_,i)=>{const y=1-(2*i+1)/64,r=Math.sqrt(1-y*y),a=i*2.399963229728653;return [r*Math.cos(a),y,r*Math.sin(a)]}):[]
const guardedRise=process.env.PERI_CIV_RISE_SWEEP==='1'&&guardHull
// PERI_CIV_SINK_SWEEP=1: whoever is held at the edge of a slab sinks gently to the floor below him (civStand). That came after the last look at the walls,
// so he sank through the edge itself. Now this last bit of the way is swept like any other step.
const sinkSwept=process.env.PERI_CIV_SINK_SWEEP==='1'&&guardHull
const eyeClearance=1.85e-6
// PERI_CIV_NO_WEDGE=1: where a slab hangs low over rising ground nobody walks on into the hill. The slab keeps him from rising with the slope, and the slope did not stop him.
// Now it does: with less than .9 m between his eye and the land, a ceiling within 1.3 m over it and no drawn floor under his feet, the uphill part of the step is taken out. Downhill, along the slope and out always stay free.
const noWedge=process.env.PERI_CIV_NO_WEDGE==='1'&&!!guardHull
function overLand(b,q){const v=sub(q,b.pos),h=length(v)-b.radius;return h-ground(b,v,h-.0178)}
function wedgeStop(p,old,b,dt){
  if(b?.descent!=='ground')return
  const at=mul(sub(p.pos,b.pos),1e6),city=civAt(b.id,at)
  if(!city)return
  if(overLand(b,p.pos)>.9e-6)return
  const height=q=>{const v=sub(q,b.pos);return ground(b,v,length(v)-b.radius-.0178)},was=height(old),gain=height(p.pos)-was,step=sub(p.pos,old),speed=p.velocity
  if(gain<=1e-11)return
  const up=unit(at),sight=(d,far)=>{const h=city.course(at,{hull:[[0,0,0,.05]],margin:0}).predict(d,far,1);return !!h&&h.distance<far}
  if(!sight(up,1.3)||sight(mul(up,-1),2.2))return
  const e=perpendicular(up),g=cross(up,e),s=.3e-6,here=was+gain,x=height(add(p.pos,mul(e,s)))-here,y=height(add(p.pos,mul(g,s)))-here,m=Math.hypot(x,y)
  if(m>1e-12){
    const n=add(mul(e,x/m),mul(g,y/m)),k=dot(sub(p.pos,old),n),v=dot(p.velocity,n)
    if(k>0){p.pos=sub(p.pos,mul(n,k));guardHull(p,old,b,dt)}
    if(v>0)p.velocity=sub(p.velocity,mul(n,v))
    if(height(p.pos)-was<=.2*gain)return
  }
  // straight up and down is never taken away: whoever stands jammed between slab and slope sinks clear as before
  p.pos=add(old,mul(up,dot(step,up)));p.velocity=mul(up,dot(speed,up));guardHull(p,old,b,dt)
}
// Speed in m/s near a surface: 1.5 plus 1.5 times the free height each second, 4.8 times that with the fast key.
// At eye height that is a walk of 4 m/s. The same rule holds up to orbit, so an approach always takes about the same time.
const FOOT=1.5e-6,RISE=1.5
// PERI_CIV_DECK_PACE=1: speed over a drawn floor as over land at the same height. Where a floor begins or ends the limit glides from the speed he has:
// down by a factor e in .4 s at most (at once to his own speed: who has landed and stands does not shoot off again), up by a factor e in .8 s at most, until the free speed is reached again.
const deckPace=process.env.PERI_CIV_DECK_PACE==='1',paced=new WeakMap()
function paceOver(p,speed,fast,dt){
  let over=Infinity
  if(p.agl>4e-6){
    const rel=sub(p.pos,bodies[p.near].pos)
    over=civOver(p.near,mul(rel,1e6))
    if(tether.trunk&&tether.active(p)){
      // The ring city, more than 40 km from the axis, has its own floors and its own pace. Outside the middle the nearest body is the moon and "down" turns round,
      // the decks do not: so both ways along the axis count.
      const a=tether.toLocal(p.pos)
      if(Math.abs(a[1]-8837000)>5400||a[0]*a[0]+a[2]*a[2]<1.6e9)for(const way of [-40,40]){
        const h=hitTrunk(a,[a[0],a[1]+way,a[2]],.3)
        if(h)over=Math.min(over,40*h.t+.3)
      }
    }
  }
  const want=over<40?Math.min(speed,(FOOT+RISE*over*1e-6)/Math.max(1e-9,1-smooth((over-10)/30))):speed
  const own=length(p.velocity)/(fast?4.8:1)
  let now=paced.get(p)
  if(now===undefined){
    if(want>=speed)return speed
    now=Math.min(speed,Math.max(want,own))
  }
  now=want<now?Math.max(want,Math.min(own,now*Math.exp(-dt/.4))):Math.min(want,now*Math.exp(dt/.8))
  if(now>=speed){paced.delete(p);floors.delete(p);return speed}
  paced.set(p,now);floors.set(p,Math.max(0,(now-FOOT)/RISE))
  return now
}
if(detailed)for(const b of bodies)if(b.id<5)b.descent=b.id===1?'clouds':'ground'
if(detailed)for(const b of bodies)if(b.descent==='ground'){
  Object.defineProperty(b,'towns',{enumerable:true,get:()=>hasTowns(b.id)})
}
// The suspension, final hull and instruments often need the same
// terrain column in one tick. Keep one exact key per solid body. The
// raw coordinates matter at millimetre scales and river range is part
// of the physical query. Never reuse a neighbouring contact.
const lastColumn=bodies.map(()=>({x:NaN,y:0,z:0,range:0,height:0}))
const floorsAll=process.env.PERI_CIV_FLOORS_ALL==='1'
function ground(b,n,range=0){
  if(b.id===1)return 0
  if(rooms){const floor=roomFloor(b.id,n[0],n[1],n[2],range);if(floor!==null)return floor}
  if(b.id!==0&&!floorsAll)range=0
  const q=lastColumn[b.id]
  if(q.x===n[0]&&q.y===n[1]&&q.z===n[2]&&q.range===range)return q.height
  const bed=surfaceHeight(b.id,n[0],n[1],n[2],null,range)
  q.x=n[0];q.y=n[1];q.z=n[2];q.range=range
  q.height=b.id>=2&&b.id<=4 ? outcropHeight(b,n,bed) : bed
  return q.height
}

function orient(p,forward,up) {
  p.forward=unit(forward,Z)
  p.right=unit(cross(up,p.forward),perpendicular(p.forward))
  p.up=cross(p.forward,p.right)
}

function instruments(p,time=worldSecond(performance.now()*.001)) {
  p.instrumentTime=time
  p.alt=Infinity
  for (const b of bodies) {
    if(!here(p,b.id))continue
    const alt=b.reference?length(sub(p.pos,binary.pos)):b.kind==='station'?stationGap(p.pos,time):length(sub(p.pos,b.pos))-b.radius
    if (alt<p.alt) {
      p.alt=alt
      p.near=b.id
    }
  }
  p.heading=(Math.atan2(p.forward[0],p.forward[2])*360/tau+360)%360
  const b=bodies[p.near]
  p.agl=b.descent&&p.alt<1.7 ? p.alt-ground(b,sub(p.pos,b.pos),p.alt-.0178) : p.alt
  if(detailed&&b.id===0)p.agl=caveGap(p,b)
}

// Only seat 1 of the Glacia survey 3e7fd243 is open. Keep ordinary
// arrival spacing and flight clearance for every other pilot.
const kitchen=initial?.id==='sledge-town'&&true
const counter=mul([5392249.5553,8406867.4297,4626702.5495],1e-6)
const stand=add(bodies[4].pos,counter)
function atCounter(p,old,dt){
  return kitchen&&p.sector===4&&!p.outer&&length(sub(p.pos,stand))<8e-6&&
    wearSuit(p,old,dt,2,unit(sub(p.pos,bodies[4].pos)),false)
}

function home(p,others) {
  p.platform=p.passenger=null
  p.terminal=p.ticket=null
  p.town=null
  flotilla.reset(p)
  if(travel){p.sector=reference?domain(initial?.body??0):5;p.outer=false;p.fleetOrder=null;others=others.filter(o=>o.sector===p.sector&&(!reference||!o.outer))}
  let onApproach
  if(initial){
    if(kitchen&&p.slot===0&&others.every(q=>q===p||length(sub(q.pos,stand))>shipGap)&&
       length(counter)>=bodies[4].radius+ground(bodies[4],counter)+eyeClearance){
      p.pos=[...stand]
      onApproach={forward:sub([5392265.3091,8406864.9827,4626690.5382],mul(counter,1e6)),up:unit(counter)}
    }
    for(let i=0;!onApproach&&i<64;i++){
      const target=siteVisit(initial,p.slot+i)
      if(!others.every(q=>q===p||length(sub(q.pos,target.eye))>shipGap))continue
      p.pos=target.eye
      onApproach={forward:sub(target.aim,target.eye),up:target.up}
      break
    }
  }else if(!reference&&bodies[5]){
    for(let i=0;i<64;i++){
      const view=launch(p.slot+i,3)
      if(others.every(q=>q===p||length(sub(q.pos,view.pos))>shipGap)){
        p.pos=view.pos
        onApproach=view
        break
      }
    }
  }
  if(!onApproach)for (let i=0;i<64;i++) {
    const sign = i%2 ? 1 : -1
    const slot = i===0 ? ZERO : [sign*(.61+.28*(i%3)),.40*Math.sin(i*2.7),1.85+Math.floor((i-1)/2)*.74]
    if (others.every(q=>q===p || length(sub(q.pos,slot))>.54)) {
      p.pos=[...slot]
      break
    }
  }
  p.autoLevel??=true
  p.beltSide=null
  p.cableSide=null
  p.release=p.recoverSign=0
  p.tanHalf=.55
  if(binoculars.enabled)binoculars.reset(p)
  if(reference){p.townBerth=p.outfit=p.foot=null;p.landedSite=onApproach?initial.id:null}
  p.mode=reference&&onApproach?'habitat':'manual'
  p.plan=p.following=p.escort=p.order=null
  p.speed=p.dx=p.dy=p.lookLeft=p.thrustTime=p.boostTime=0
  p.keys=new Set()
  p.pressed=new Set()
  p.velocity=ZERO
  orient(p,onApproach?.forward||Z,onApproach?.up||Y)
  if(kitchen)atCounter(p,p.pos,0)
  instruments(p)
}

export function spawn(id,others=[]) {
  const p={id,slot:0,name:callsigns[(id-1)%callsigns.length]+'-'+String(id).padStart(2,'0')}
  while(others.some(q=>q.slot===p.slot)) p.slot++
  home(p,others)
  return p
}

// Replace the part of a chord inside a safety sphere by its two tangents
// and the shortest arc between them. Endpoint padding contracts on takeoff.
function avoid(a,b,body,margin) {
  const start=sub(a,body.pos), end=sub(b,body.pos), chord=sub(b,a)
  const da=length(start), db=length(end)
  const r=Math.min(body.radius+margin,da,db)
  const nearest=clamp(-dot(start,chord)/Math.max(1e-12,dot(chord,chord)))
  if (length(along(start,chord,nearest))>=r-1e-6) return [b]
  const u=unit(start), v=unit(end)
  const axis=unit(cross(u,v),perpendicular(u))
  const first=Math.acos(clamp(r/da)), last=angle(u,v)-Math.acos(clamp(r/db))
  const n=Math.max(1,Math.ceil((last-first)/.05))
  const path=[]
  for (let i=0;i<=n;i++) {
    const dir=spin(u,axis,first+(last-first)*(i/n))
    path.push(along(body.pos,dir,r))
  }
  path.push(b)
  return path
}

// Choose a different approach for each world. The destination faces a
// three-quarter disc, or looks across the terminator on a low pass.
const views=[[-.66,.08,.75],[-.35,.20,-.91],[.2,.78,-.59],[-.2,.35,-.89],[-.92,-.35,-.22]]
const light=unit([-.82,.34,-.085])
// Follow the same tilted dipole and day meridian as the current solver.
// Space the approaches around the oval so pilots have different sightlines
// and can turn back along the same luminous arc.
if(detailed)bodies[4].aurora=true
if(detailed&&travel&&compact){
  bodies[0].skyway='conjunction'
  bodies[2].skyway='moonrise'
}
// Choose a near-terminator viewpoint in the planet's actual orbital frame.
// Keep the sun moving. An eclipse or a thin crescent here is real geography.
export function horizonView(name,t,slot=0){
  const id=name==='moonrise'?2:0
  const planet=bodies[id],target=cameraSpace(bodies,0,t).bodies[id?0:1].pos
  const to=unit(sub(target,planet.pos)),sun=directions(position(0,t))[0]
  const side=unit(tangent(sun,to),perpendicular(to))
  const height=id?.267:.249
  const limb=spin(side,to,(id?1.14:-1.43)+.008*(slot%2?1:-1)*Math.ceil(slot/2))
  const n=unit(along(mul(limb,Math.cos(height)),to,Math.sin(height)))
  const radius=planet.radius+(id?Math.max(.021,surfaceHeight(id,...n)+.004):.093)
  const axis=unit(cross(n,to)),level=cross(axis,n)
  const dir=unit(sub(target,along(planet.pos,n,radius)))
  const pitch=.64*Math.asin(dot(dir,n))
  return {n,axis,radius,pitch,forward:spin(level,axis,-pitch),up:spin(n,axis,-pitch)}
}
export function auroraSurvey(slot=0){
  const pole=unit([-.339191011,-.80499817,-.486751895])
  const east=unit(cross(pole,light))
  const az=(167+(slot%2?1:-1)*Math.ceil(slot/2)*4.4)*tau/360
  const polar=Math.acos(.91636273+106*.40034903/11007.41)
  const alongArc=spin(east,pole,az)
  const n=spin(pole,alongArc,polar)
  const level=spin(cross(alongArc,n),n,105*tau/360)
  const axis=unit(cross(n,level)),pitch=21*tau/360
  const radius=bodies[4].radius+surfaceHeight(4,...n)+.033
  return {n,axis,radius,pitch,forward:spin(level,axis,-pitch),up:spin(n,axis,-pitch)}
}
const ringPole=unit([-.28,.94,.20])
// Circular velocity from GM=1.145e15 SI, shared with the particulate model.
// At radius 25,000 km one unit/s would be a thousand km/s.
const ringRate=r=>Math.sqrt(.001145/(r*r*r))
// Both the guided dive and manual flight can cross the ring plane.
function ringFrame(p){
  const origin=sub(p,bodies[1].pos)
  const h=dot(origin,ringPole),radial=along(origin,ringPole,-h)
  const r=length(radial),off=Math.max(0,19-r,r-35)
  return {r,h,off,origin,weight:smooth(1-off/.37)*smooth((.62-Math.abs(h))/.56)}
}
export function ringLocal(c){
  if(!bodies[1].rings)return
  const {origin,r,weight}=ringFrame(c.pos)
  const d=dot(origin,origin)
  if(d>=37**2||d<17.7**2)return
  // The legacy protocol stores time as a float. Match the sub-float
  // motion of the nearby material without changing the view or the clock.
  const shift=Math.fround(c.t)-c.t
  return weight>0&&Number.isFinite(shift)?spin(origin,ringPole,weight*ringRate(r)*shift):origin
}
// Guided crossing in the local, co-rotating particle frame.
// A double cycloid blended with a single pass keeps moving at 7.83 m/s
// through the dense centre. It has zero speed and acceleration at both
// endpoints. Keep the drift prograde across the midplane.
const ringPitch=Math.atan2(.162,Math.hypot(1,.601))
function ride(p,a,dt){
  const course=a.course,before=course.elapsed||0
  const u=Math.min(1,(course.elapsed=before+dt)/20)
  const s=u-Math.sin(tau*u)/tau
  const descent=Math.log(.000094/.51)
  const range=.51*Math.exp(descent*s)
  // A transferred old pass may have been parked at the near face for
  // hours. Count only the part of this step after the approach ended.
  const advance=Math.max(0,dt-Math.max(0,20-before))
  const v=(course.transit=Math.min(12,(course.transit||0)+advance))/12
  const pass=v-(.25*Math.sin(tau*v)+.375*Math.sin(2*tau*v))/tau
  const face=(course.entrySide??=course.side)
  // The legacy orbit multiplies its range by course.side. Keep the
  // signed fraction current so a rollback holds this precise height.
  course.side=face*(1-2*pass)
  const h=range*course.side
  a.radius=Math.hypot(25,h)
  const drift=.044+.94*smooth((range-.00011)/.081)
  const rate=ringRate(25)
  const angle=(rate+drift*range/25)*dt
  const arm=spin(unit(tangent(a.normal,ringPole)),ringPole,angle)
  a.normal=unit(along(mul(arm,25),ringPole,h))
  p.pos=along(along(a.body.pos,arm,25),ringPole,h)
  orient(p,spin(p.forward,ringPole,angle),spin(p.up,ringPole,angle))
  // Retain the pilot's view offset as the guided pass looks back at
  // the sheet. No interpolation between opposing up vectors is needed.
  const pitch=2*ringPitch*((course.pass||0)-pass)
  course.pass=pass
  if(pitch)steer(p,0,pitch,0)
  // Manual flight already advances the adjacent orbital frame. Hand off
  // just the residual speed in it, including an in-flight vertical rate.
  const transitRate=(1-.25*Math.cos(tau*v)-.75*Math.cos(2*tau*v))/12
  const sink=range*(descent*(1-Math.cos(tau*u))/20-2*transitRate)
  const forward=drift*range+25*rate*(1-ringFrame(p.pos).weight)
  course.velocity=along(mul(cross(ringPole,arm),forward),ringPole,face*sink)
}

const ringStart=unit(cross(ringPole,Y))

// Aurelia's storm is fixed in the renderer's planet frame. Enter it along
// the sunward tangent from the same hemisphere as the orbital camera.
export const stormEye=unit([-.5128520858229664,.26068156241442086,-.8179412332705873])
export const stormHeading=unit(tangent(light,stormEye))
const stormU=unit(cross(ringPole,stormEye))
const stormV=cross(stormEye,stormU)
const stormRight=cross(stormEye,stormHeading)
const stormScale=1/Math.hypot(dot(stormHeading,stormU)/1.82,dot(stormHeading,stormV)/1.09)
const stormFloor=.003
if(detailed)bodies[1].stormEye=stormEye
if(detailed&&!portsClosed){bodies[1].habitats=habitatNames;bodies[1].ports=urbanPorts}
export function stormRadius(normal){
  const n=unit(normal)
  return bodies[1].radius*Math.hypot(dot(n,stormU)/1.82,dot(n,stormV)/1.09)
}
function stormNormal(q,slot=0){
  const row=Math.ceil(slot/2)
  const x=-q*stormScale-.10*row,y=(slot%2?1:-1)*.25*row
  const R=bodies[1].radius
  return along(along(mul(stormEye,Math.sqrt(Math.max(0,1-(x*x+y*y)/(R*R)))),stormHeading,x/R),stormRight,y/R)
}
function stormView(n,alt,pitch,yaw){
  const body=bodies[1]
  const heading=spin(unit(tangent(stormHeading,n)),n,yaw)
  const forward=along(mul(heading,Math.cos(pitch)),n,-Math.sin(pitch))
  const right=unit(cross(n,heading))
  return {pos:along(body.pos,n,body.radius+alt),forward,right,up:cross(forward,right),tanHalf:.55}
}
export function stormPose(q,alt,pitch=.16,yaw=0,slot=0){
  return stormView(stormNormal(q,slot),alt,pitch,yaw)
}

// Ice is a collection of moving particles, never a solid annulus. The
// approach may pass through either face, just as a pilot can in free flight.
function ringCourse(normal) {
  const radial=unit(tangent(normal,ringPole))
  const prograde=unit(cross(ringPole,radial))
  const side=Math.sign(dot(normal,ringPole))||1
  // The planet fills an edge of the frame while nearby rocks pass below.
  const direction=unit(along(along(prograde,radial,-.601),ringPole,-.162*side))
  const down=mul(normal,-1)
  const axis=unit(cross(down,direction))
  const angleToCourse=angle(down,direction)
  const level=unit(tangent(mul(ringPole,side),direction))
  return {axis,angleToCourse,side,up:spin(level,axis,-angleToCourse)}
}

// Transport the camera frame along the sight line. Independent interpolation
// of up and forward can accidentally put them parallel and flip the horizon.
// Here the entry turn and final roll are solved once, on a continuous frame.
function bearings(p,path,center,endUp) {
  const first=unit(sub(center,p.pos))
  const axis=unit(cross(p.forward,first),p.up)
  const turn=angle(p.forward,first)
  const up=spin(p.up,axis,turn)
  const yaw=dot(axis,up), pitch=dot(axis,cross(up,first))
  let forward=first
  let previous=path[0]
  previous.up=up
  for(let i=1;i<path.length;i++) {
    const point=path[i]
    const next=unit(sub(center,point.pos))
    const pole=unit(cross(forward,next),previous.up)
    point.up=spin(previous.up,pole,angle(forward,next))
    previous=point
    forward=next
  }
  const level=unit(tangent(endUp,forward),previous.up)
  const roll=Math.atan2(dot(cross(previous.up,level),forward),dot(previous.up,level))
  return {turn,yaw,pitch,roll}
}

// For short, same-world surface flights transport the horizon itself.
// Decompose the starting camera in the transported basis to avoid a dip
// through the centre of the planet, including vertical initial views.
function horizonTurn(p,route,body,normal,axis){
  const n=unit(sub(p.pos,body.pos))
  const elevation=Math.asin(clamp(dot(p.forward,n),-1,1))
  const heading=unit(tangent(p.forward,n),unit(tangent(mul(p.up,elevation>0?-1:1),n),route[0].up))
  const level=along(mul(n,Math.cos(elevation)),heading,-Math.sin(elevation))
  const signed=(a,b,pole)=>Math.atan2(dot(cross(a,b),pole),dot(a,b))
  const start=signed(route[0].up,heading,n)
  const finish=signed(route.at(-1).up,cross(axis,normal),normal)
  const sweep=Math.atan2(Math.sin(finish-start),Math.cos(finish-start))
  const dip=body.id===1?.14:Math.atan(.30)
  // Use the physical ray of the final camera. Fit a bounded correction
  // in the transported basis where that target clears the horizon.
  const end=sub(route.at(-1).pos,body.pos),r=length(end)
  const ray=along(mul(cross(axis,normal),Math.cos(dip)),normal,-Math.sin(dip))
  const disc=body.radius**2-(r*Math.cos(dip))**2
  const mark=along(end,ray,r*Math.sin(dip)-Math.sqrt(Math.max(0,disc)))
  const lock=smooth((p.agl/body.radius-.023)/.119)
  const m=unit(mark)
  let yaw=0,tilt=0,weight=0
  for(let i=1;i<route.length-1;i+=6){
    const {at,pos,up}=route[i],eye=sub(pos,body.pos),local=unit(eye)
    const visible=smooth(.66+dot(sub(eye,mark),m)/.035)
    if(!visible)continue
    const w=lookPhase(at,lock),window=16*at*at*(1-at)*(1-at)
    const aim=unit(sub(mark,eye)),level=spin(up,local,start+sweep*w)
    const delta=elevation*(1-w)-dip*w
    const gain=visible*window
    yaw+=gain*dot(cross(level,aim),local)
    const elevationTarget=Math.asin(clamp(dot(aim,local),-1,1))
    const facing=clamp(Math.atan2(dot(aim,local),dot(aim,level)),-1.47,1.47)
    tilt+=gain*(elevationTarget+(facing-elevationTarget)*lock-delta)
    weight+=gain
  }
  const normalizer=weight+route.length/150
  const limit=.42+.85*lock
  const sweepLimit=.32+.34*lock
  return {start,sweep,elevation,dip,bank:signed(level,p.up,p.forward),lock,
    yaw:clamp(yaw/normalizer,-sweepLimit,sweepLimit),
    tilt:clamp(tilt/normalizer-.12*lock,-limit,limit)}
}

function lookPhase(t,lock){
  const s=smooth(t)
  return s+(.36+.35*lock)*s*(1-s)
}

function faceHorizon(p,view,n,up,at){
  const t=lookPhase(at,view.lock),window=16*at*at*(1-at)*(1-at)
  const heading=spin(up,n,view.start+view.sweep*t+view.yaw*window)
  const span=smooth(at/.34)*smooth((1-at)/.37)
  const blend=window+view.lock*(span-window)
  const base=view.elevation*(1-t)-view.dip*t
  const pitch=base+blend*(clamp(base+view.tilt,-1.49,1.49)-base)
  const forward=along(mul(heading,Math.cos(pitch)),n,Math.sin(pitch))
  const level=along(mul(n,Math.cos(pitch)),heading,-Math.sin(pitch))
  orient(p,forward,spin(level,forward,view.bank*(1-t)))
}

function freeRadius(p,space={}) {
  let gap=1e6                // nothing near. A number, because the callers divide by it
  for(const b of bodies)if(!b.reference&&here(space,b.id))gap=Math.min(gap,length(sub(p,b.pos))-b.radius-(b.kind==='station'?.000119:clearance))
  if(currentSwarm&&here(space,5))gap=Math.min(gap,length(sub(p,binary.pos))-.01745)
  return Math.max(0,gap)
}

// Round tangent joins in time within each sample's available clearance.
function smoothPath(path,lengthCost,duration,space) {
  const steps=Math.ceil(duration*90)
  let k=0
  const route=Array.from({length:steps+1},(_,i)=>{
    const at=i/steps
    const d=smooth(at)*lengthCost
    while(k+1<path.length && path[k+1].at<=d)k++
    const a=path[k],b=path[k+1]
    if(!b)return {at,pos:a.pos}
    const span=b.at-a.at
    let u=(d-a.at)/span
    if(b.optical){
      // Invert the continuous launch metric even if a near-tangent
      // corner disappears and the segment partition changes.
      const k=b.optical,r=span-.22*Math.log1p(k)
      for(let j=0;j<2;j++)
        u-=(r*u+.22*Math.log1p(k*u)-(d-a.at))/(r+.22*k/(1+k*u))
    }
    return {at,pos:mix(a.pos,b.pos,u)}
  })
  let points=route.map(p=>p.pos)
  for(let pass=0;pass<3;pass++) {
    const next=[]
    for(let i=0;i<points.length;i++){
      let x=0,y=0,z=0
      for(let j=i-5;j<=i+5;j++) {
        const q=points[clamp(j,0,steps)]
        x+=q[0]
        y+=q[1]
        z+=q[2]
      }
      next.push([x/11,y/11,z/11])
    }
    points=next
  }
  for(let i=1;i<steps;i++) {
    const p=route[i].pos, q=points[i], shift=length(sub(q,p))
    if(shift<1e-10)continue
    const gap=freeRadius(p,space)
    const gate=smooth(Math.min(i,steps-i)/18)
    // At high speed a time filter can cut deeply inside a low orbital
    // arc. Keep half the original margin to avoid sudden terrain flybys.
    const budget=detailed?.5*gap:gap
    route[i].pos=mix(p,q,gate*clamp(budget/shift))
  }
  return route
}

// Sixteen natural beaches, separated by at least 770 km. Each arrival
// looks down the breaking edge from a point five metres landward.
const beaches=continentalChart?[
  [-0.5294201439842056,0.09286622163871643,0.8432616296395157,-0.7169682463107666,-0.13495774188297602,-0.683917350041591],
  [-0.8266017478550229,-0.3942114763909058,-0.40165515348956193,0.32252433675975795,-0.7316983219641938,0.6004961430621024],
  [-0.8583087993123549,0.17778464771144487,0.481350832617023,-0.12785606124576496,0.4735577292815501,-0.8714332473806707],
  [-0.47553746364652116,-0.5287872120102133,0.7030278835743996,-0.4440005600169579,-0.2785500890334111,-0.8516298201707749],
  [-0.6864476902534176,-0.029593988256662252,0.7265767436443397,-0.3608324136389297,0.6790750320128932,-0.639262911613205],
  [-0.96070715261166,-0.191797184763991,-0.20063799948515373,0.24240715115030587,0.7059620324950213,-0.6654745537935248],
  [-0.9629180070470843,-0.2687461010117476,0.023758049066678447,0.21292390700013383,-0.08256697962198865,-0.9735738819955579],
  [-0.5805716332788191,0.3265624421500578,-0.7458508899297195,-0.2257388760209041,-0.9722273111800707,0.06177390426700014],
  [-0.9314526693274144,0.15415693344378809,-0.3295930288614155,0.5466364528254699,-0.05025967065687987,-0.835860367494386],
  [-0.34843717606908103,0.5970824129164873,-0.7225538917747447,-0.8487781450984097,-0.28365114311380824,0.4462260519215936],
  [-0.49257360214821033,0.693472662685925,0.5258012101298646,-0.1547900439900236,0.3089124832711263,-0.9384098891000845],
  [-0.7945384581734708,0.6069579909732072,-0.017624859633247527,-0.38161078683889943,-0.8862943042647772,0.2624035319808228],
  [-0.8339520783289125,-0.47948181151349656,0.27316867221301794,-0.27823093746887007,0.9584464900046915,0.06299104089376953],
  [-0.00839604273319857,0.5842647854893399,-0.8115196651366606,-0.002457358576572298,0.6564840218537085,0.7543359267856767],
  [-0.9612556884488723,0.1886928041001313,-0.20095404227214264,0.11958264178228312,0.479914304501085,0.8691272933924064],
  [-0.7002243414378642,0.5749882165891946,0.4231718592268243,-0.48241818010863663,-0.4457894696302095,-0.7540188646628728]
]:[
  [-0.8826928259871709,-0.366279968943961,-0.2944356624140379,-0.24423374574219914,0.8931781963643267,0.37760109504621825],
  [-0.264769105946155,0.3424247741143973,0.9014669126535803,-0.47418105604315963,-0.8790005768720819,-0.0501030133658763],
  [-0.3183056242733119,0.3646497183274557,-0.8750497771439543,-0.4106534996738147,0.615641211242353,0.6725694032779789],
  [-0.9986424657160935,-0.05205817246369973,0.0017811087054120686,0.19780792581169754,0.7705688257621379,-0.6058842374989086],
  [-0.1881935851774332,0.608236216307109,0.7711237771398803,0.40256091348406287,-0.8032006679442338,0.43910522423311427],
  [-0.8439241792092209,-0.2711892692313367,-0.46286970088764334,0.6187125848225747,0.24589025128318126,-0.7461452416963216],
  [-0.7841478507134015,0.3610237470985831,0.504751426201503,-0.039010370891790165,0.5193663791477339,-0.8536607963200943],
  [-0.5987867679957978,-0.7623657326021716,-0.24546465372248769,-0.5589751078797557,0.5260884764064189,0.6409194518527178],
  [-0.8120095307117683,-0.35899259396010225,-0.46017913850483366,-0.26918140196735924,-0.04531755099410791,0.9620227088831028],
  [-0.9488940278300323,-0.25200833472862183,0.18997874401049444,-0.09000800047422725,0.8707300133209881,-0.483454034787862],
  [-0.7830317801757362,0.14533774714246062,0.6047629043603551,0.09449248408095007,0.9104261172643562,-0.4027349692479658],
  [-0.8340683995464389,0.551021226717507,0.02656148687057239,-0.019975751817368256,-0.441020810786184,0.8972745476122832],
  [-0.8289704440022639,0.20579599867909507,-0.5200538528829136,0.0014035449201590922,0.7103661119015382,0.7038309577757633],
  [-0.21141643641882094,0.7007784693415771,-0.6813315105873518,-0.3718531924743704,0.3721887917411352,0.8504120804344756],
  [-0.9073724029488383,-0.25246140370860065,0.3360633303476213,-0.20861071568270978,0.8314826769130366,-0.5148962296384374],
  [-0.8838025550711255,-0.4489804051286642,-0.13156610300624855,-0.2139815080939328,0.8199311859512978,0.5309658788456605]
]
// Openings in mature forest, surveyed from intact tree positions. The
// aircraft descends through a gap without removing any living trees.
const clearings=naturalCover?[
  // This evolved highland's surveyed opening is on the lower shoulder.
  incision?.model===22001?[-0.7995528930075909,0.07267415395943068,0.5961825547845832,-0.6027663248577432,0.03281637647186186,-0.7972426500462367]:
    [-0.7995566171033573,0.07277773748724733,0.5961649243057431,-0.5579567908920268,0.3732594877444846,-0.7411892972150878],
  [-0.6874693690654298,0.6518260858440862,0.3201696744071148,-0.22174575766842247,-0.5890300759573823,0.7770922651614139],
  [-0.6480678158074474,-0.6883161206784972,0.32592794315411017,-0.7046251474488546,0.3280816133164402,-0.6291787159355932],
  [-0.7452102550583152,0.6189380703868662,-0.2481478204250513,0.6271100965008989,0.6989396873665377,-0.3438258865917456],
  incision?[-0.6948200700360795,0.7185497559678536,-0.030188051835045367,-0.7452792216828823,-0.6634998258135559,-0.06577889382725886]:
    [-0.6948137760543389,0.7185556532741035,-0.03019254465819601,-0.1969513662522715,-0.15102510476101086,-0.9687112970659987],
  [-0.87305643999201,-0.3195523211456072,0.3683188382895082,-0.3984983318029699,0.9028506896749706,-0.16143020691208784],
  [-0.6078074559163011,-0.7439634103525573,-0.27764823174143605,-0.3290018897615207,0.5093402401877982,-0.7951919744682943],
  [-0.9910942525292575,-0.12964065184084378,-0.03042176841923497,0.09454345007136195,-0.6868839064393762,-0.7205914481335358],
  [-0.9514005334616745,0.2298015846577378,0.20500794281596443,-0.32021253632314156,-0.37836183656735584,-0.868508061108749],
  [-0.667790181964645,0.6958027287396124,0.2644141364415602,-0.1637896870590549,-0.5032318568041015,0.8484872637291576],
  [-0.6593015804356593,-0.7010516216444018,-0.27174997667855666,-0.3307801064342239,0.5087023628320114,-0.7948625209660423],
  [-0.47113959658841564,-0.7429827139106658,-0.4753989559900682,-0.8289689721352502,0.5480074569879102,-0.11179566325520213],
  [-0.44044200863105676,0.1462926493759861,-0.8857817438689932,-0.526239242171577,0.7775613010041028,0.3441957047661855],
  [-0.8987049969422407,-0.3574012445825147,-0.25415286510664603,-0.4281442128467937,0.9036833909222305,0.006990134268980832],
  [-0.13612776654836153,0.559596838732095,-0.8175087823721531,-0.8998804462094766,-0.4014444693800446,-0.17046266610025668],
  [-0.8353636348554604,-0.3508862937097145,-0.4231387555492088,0.14342825341075116,0.5780596367572329,-0.8032903537797755]
] : continentalChart?[
  [-0.14170821031738523,0.6290514700959613,-0.7643382962397958,-0.9912016290118647,-0.11662293616181281,0.06259729551045234],
  [-0.7995566171033573,0.07277773748724733,0.5961649243057431,-0.5579567908920268,0.3732594877444846,-0.7411892972150878],
  [-0.6480678158074474,-0.6883161206784972,0.32592794315411017,-0.7046251474488546,0.3280816133164402,-0.6291787159355932],
  [-0.8353636348554604,-0.3508862937097145,-0.4231387555492088,0.14342825341075116,0.5780596367572329,-0.8032903537797755],
  [-0.49360176740454975,-0.07690877973316522,0.866280748265284,-0.39664809240911814,0.9156132337415183,-0.06574722036411504],
  [-0.418841025453893,0.25186475988463336,0.8724312798868383,-0.9119748025243765,-0.18944825061753012,-0.3638836625881714],
  [-0.28965760062436646,0.0528133448723902,0.9556721325872829,-0.9090067887707508,0.27855378907146777,-0.3100232968062502],
  [-0.7365445922230477,0.3831763457696315,-0.557384922391713,-0.6710773401790214,-0.18528892929412596,0.7178601647809179],
  [-0.9910942525292575,-0.12964065184084378,-0.03042176841923497,0.09454345007136195,-0.6868839064393762,-0.7205914481335358],
  [-0.5169571758599127,0.2093934079282959,0.8300058307283857,-0.8089300741608483,0.22486166148185718,-0.5432028795153272],
  [-0.9666923744042415,-0.058914588385454235,0.24906811225859896,-0.22487112421739847,0.9357641150662837,-0.27162197710682096],
  [-0.6593015804356593,-0.7010516216444018,-0.27174997667855666,-0.3307801064342239,0.5087023628320114,-0.7948625209660423],
  [-0.6718042696991892,0.308508481620908,0.6734252296891624,-0.48812331186257346,0.5111547749054381,-0.7074294512583454],
  [-0.44044200863105676,0.1462926493759861,-0.8857817438689932,-0.526239242171577,0.7775613010041028,0.3441957047661855],
  [-0.87305643999201,-0.3195523211456072,0.3683188382895082,-0.3984983318029699,0.9028506896749706,-0.16143020691208784],
  [-0.2755949808605331,0.24317542659999314,0.9300070528885217,-0.7153326275986148,0.5963494828124495,-0.3642341640238951]
]:[
  [-0.033908053944054446,0.22225558334973494,-0.9743986348243702,-0.9985659612807231,0.05353066983648697,0.0006988264178767761],
  [-0.7219026362297306,0.38459569067017685,0.575276228017893,-0.6536678295603947,0.06674622128072774,-0.753832415423048],
  [-0.6469505831773771,-0.7299107214372098,-0.2206474147989589,0.2904915438631918,-0.018834731846113062,-0.9566921740143296],
  [-0.964817830101174,-0.18984861733245842,0.18189023397592233,0.18929194381798495,0.03546358037650768,0.981280232386492],
  [-0.7449840702683141,-0.6534838307501671,0.13400603715707196,-0.6284237924302726,0.7650782455444872,0.14049489422083367],
  [-0.6653137575377277,-0.7051744033803986,0.24512581432425382,-0.583609096502287,0.6257036204101865,0.5175861299198131],
  [-0.3943019437731926,0.39946893559956764,-0.8276173914482648,0.15518499165154417,0.9216632810190661,0.35560429523176534],
  [-0.5145154102584433,-0.013878065598126162,0.8573688190632079,0.8177761287014141,-0.11872928446390434,0.5631567813112236],
  [-0.3577521374056791,0.5677401610341415,-0.7414071200970457,-0.8644572255006752,0.1456074447967163,0.4811571232970019],
  [-0.8558863293950897,-0.35236815287428797,0.3785436249556483,-0.09246656897273654,-0.7143369195610496,-0.6936661293262347],
  [-0.9338129248160572,0.2855872058661041,0.2154840348890661,-0.335248570145723,-0.8089104303258811,-0.4829827242513404],
  [-0.3516375050957009,0.6844909426693067,-0.6386103776276696,0.8800455592088821,0.4694713092441592,-0.07152973866372447],
  [-0.5440481907827945,-0.7395031950239971,-0.3964171926837533,-0.6165180764505402,0.6265127826878154,-0.476851333791252],
  [-0.8102154955196831,-0.4287897813986662,-0.39961253006866354,-0.12478185389683288,0.7775792391166809,-0.6162791703706959],
  [-0.4072025583814181,0.16003384389032124,-0.899208121214058,0.8012811530669087,0.5404086697777232,-0.25672355437091693],
  [-0.739057277089399,0.08635771764974387,-0.6680843403220362,-0.5326764975410369,0.5887242248611034,0.6079963289602223]
]
if(detailed&&!portsClosed)for(const {id,sites} of industries)bodies[id].ports=sites
if(detailed&&continentalChart){
  if(!portsClosed)bodies[0].ports=havenSites
  bodies[0].lakes=true
}
if(detailed&&passages.length)bodies[0].caves=true
// Search real river networks before accepting control packets. The
// illumination estimate includes approach time. Water and collision
// depend on actual geography even when the optional survey seed changes.
const courseSun=t=>process.env.PERI_SOLAR==='1'?directions(position(0,t+13))[0]:light
const streams=detailed?riverGuide(courseSun(worldSecond(0)),
    bodies[0].radius*1e6,Number(process.env.PERI_SURVEY_SEED)||0):null
if(detailed){
  bodies[0].river=!!streams.at(callsigns.length-1)
  riverNetwork.releaseSurvey()
  bodies[0].shore=true
  bodies[0].forest=true
}
const riverRun=.044
const mantleSurvey=process.env.PERI_MANTLE==='1'&&incision
function surveyMark(slot,shore){
  if(shore==='lake'){
    // Keep pilots in the same cove, with disjoint approaches and endpoints.
    const center=mantleSurvey?[-0.07020754532580233,-0.17013201358427738,-0.9829170862962372]:[-.07018583056462949,-.1702379720078247,-.9829002910135984]
    const course=mantleSurvey?[-0.9067388445519908,-0.3998442149660208,0.13397489144883476]:[-.4435927004488775,-.8772189261566066,.18360956320715646]
    const across=unit(cross(center,course))
    const offset=((slot>>>0)%16+1)>>1
    const n=unit(along(center,across,offset*(slot&1?-4.1:4.1)*1e-6))
    const axis=unit(cross(n,course)),heading=cross(axis,n),pitch=Math.atan(.128)
    return {n,axis,heading,forward:unit(along(heading,n,-.128)),pitch,arrival:.000145}
  }
  if(!shore){
    const {n,look:forward}=streams.at((slot>>>0)%callsigns.length)
    const axis=unit(cross(n,forward))
    return {n,axis,heading:cross(axis,n),forward,pitch:Math.asin(-dot(n,forward))}
  }
  const routes=shore==='cave'?passages:shore==='forest'?clearings:beaches
  const [x,y,z,dx,dy,dz]=routes[(slot>>>0)%routes.length]
  const n=unit([x,y,z]),forward=unit([dx,dy,dz])
  const axis=unit(cross(n,forward))
  return {n,axis,heading:cross(axis,n),forward,pitch:Math.asin(-dot(n,forward))}
}
export function riverSurvey(slot=0,t=29){return bodies[0].river?surveyCamera(slot,t,false):null}
export function shoreSurvey(slot=0,t=29){return surveyCamera(slot,t,true)}
export function lakeSurvey(slot=0,t=29){return continentalChart?surveyCamera(slot,t,'lake'):null}
export function caveSurvey(slot=0,t=29){return passages.length?surveyCamera(slot,t,'cave'):null}
export function forestSurvey(slot=0,t=29){return surveyCamera(slot,t,'forest')}
function surveyCamera(slot,t,shore){
  const {n,axis:right,forward,arrival=2.43e-6}=surveyMark(slot,shore)
  const nearEye=mul(n,bodies[0].radius+ground(bodies[0],n)+arrival)
  return {pos:add(bodies[0].pos,nearEye),forward,right,up:cross(forward,right),
    near:0,nearBody:0,nearEye,t,tanHalf:.55,w:1920,h:1080,peers:[]}
}

// Round the vertical-to-tangent corner in the clear portion of the
// corridor. The convex hull stays above the launch ceiling's tangent
// plane minus the explicitly bounded headroom. The projection of a
// lateral exit is continuous even with only centimetres of rise left.
function roundExit(points,body,n){
  if(points.length<3)return
  const apex=points[1],h=dot(sub(apex,body.pos),n)-body.radius
  const rise=dot(sub(apex,points[0]),n)
  if(Math.abs(h-.038)>1e-8||rise<1e-8)return
  let k=2
  while(k<points.length&&length(sub(points[k],apex))<1e-8)k++
  if(k===points.length)return
  const span=sub(points[k],apex),d=length(span)
  const start=along(apex,n,-Math.min(.012,rise))
  const finish=along(apex,span,Math.min(.47,.032/d))
  const corner=mix(start,apex,smooth(rise/.012))
  const arc=[start]
  for(let i=1;i<=16;i++){
    const t=i/16
    arc.push(mix(mix(start,corner,t),mix(corner,finish,t),t))
  }
  points.splice(1,k-1,...arc)
}

// Aurelia in trailer_003, frames 345 and 420. Coordinates are local to
// the planet, in Mm. Only the observer moves. The storm follows its
// geographic mark, while the orbital portrait follows the primary sun.
const giantPortrait={"eye":[-15.0204436223449,-11.602433347823172,-35.361732894413876],"forward":[0.23925282061100006,0.29527872800827026,0.924969494342804],"up":[-0.35733264684677124,0.9125551581382751,-0.19888794422149658],"lens":0.43746790289878845}
const giantStorm={"eye":[-7.985333272199897,4.4886996920266915,-16.21996988124719],"forward":[0.9766018390655518,-0.13828279078006744,0.1647019386291504],"up":[0.16934584081172943,0.02243543043732643,-0.9853013157844543],"lens":0.40472251176834106}
function giantView(p,storm){
  const shot=storm?giantStorm:giantPortrait
  const slot=(p.slot%2?1:-1)*Math.ceil((p.slot??0)/2)
  let azimuth=slot*.004
  if(!storm&&travel){
    // In the film the primary was at this azimuth in the rotating chart.
    // Advance to the expected arrival using the room's astronomical clock.
    const sun=[-.43669027905006075,-.6269278227570764,-.6451845513000539]
    const now=p.instrumentTime+(here(p,1)?0:p.sector===5?6.7:5.8)+2.35
    const a=tangent(sun,ringPole),b=tangent(directions(position(1,now))[0],ringPole)
    azimuth+=Math.atan2(dot(ringPole,cross(a,b)),dot(a,b))
  }
  const rotate=v=>unit(spin(v,ringPole,azimuth))
  const normal=rotate(shot.eye),down=mul(normal,-1),f=rotate(shot.forward)
  const axis=unit(cross(down,f)),tilt=angle(down,f)
  // Transport the bank back to the downward camera for bearings().
  return {normal,radius:length(shot.eye),axis,tilt,up:spin(rotate(shot.up),axis,-tilt),lens:shot.lens}
}
// The storm is fixed in the rotating chart. Sample one spin for a date
// that lights the opening sightline and the subsequent dive. Keep the
// room's date if it already serves both.
function stormDay(a,t){
  const rate=skyClock.frame(t+1)?.speed??1
  const {normal,radius,axis,tilt}=a.giant
  const f=spin(mul(normal,-1),axis,tilt),r=a.body.radius
  const b=-radius*dot(normal,f)
  const sight=unit(along(mul(normal,radius),f,b-Math.sqrt(Math.max(0,b*b+r*r-radius*radius))))
  const light=(date,points)=>{
    const chart=position(1,date),sun=directions(chart)[0]
    const height=Math.min(...points.map(n=>dot(n,sun)))
    if(height<=0)return height
    for(const body of bodies){
      if(body.id===1||body.id>4)continue
      const d=sub(position(body.id,date).center,chart.center)
      const center=chart.local.map(v=>dot(v,d))
      for(const n of points){
        const ray=sub(center,mul(n,r*1e6))
        if(dot(ray,sun)>0&&length(cross(ray,sun))<body.radius*1e6)return -1
      }
    }
    return height
  }
  // Allow 75 astronomical seconds, or the full nine-second dive at high speed.
  const step=tau/(orbits[1][6]*scale*32)
  let best=-Infinity,advance=0
  for(let i=0;i<32;i++){
    const date=t+i*step/rate
    const start=light(date,[sight,stormEye])
    if(start<=best)continue
    const score=Math.min(start,light(date+Math.max(9,75/rate),[stormEye]))
    if(i===0&&score>.45)return 0
    if(score>best){best=score;advance=i*step}
  }
  return advance
}
// An installed place with a single survey has no other sunny view to select.
// Advance the observer's sky only when that survey would arrive in darkness.
// Forecast in astronomical seconds. Clock speed changes only the real wait.
function fixedDay(site,t,from){
  const id=site.body,eye=mul(site.eye,1e6),up=unit(eye)
  const rate=skyClock.frame(t+.6)?.speed??1
  const period=tau/(orbits[id][6]*scale),span=Math.max(90,Math.min(.3*period,240,30*rate))
  const compute=phase=>{
    const date=observerDate(t,phase),chart=position(id,date),suns=directions(chart)
    const heights=suns.map(s=>dot(s,up))
    if(Math.max(...heights)<=0)return -1
    for(const body of bodies){
      if(body.id===id||body.id>4)continue
      const d=sub(position(body.id,date).center,chart.center)
      const ray=sub(chart.local.map(v=>dot(v,d)),eye)
      for(let j=0;j<suns.length;j++)if(heights[j]>0){
        const along=dot(ray,suns[j])
        // At most 1.5 sky seconds between the sampled ray and the limb.
        if(along>0&&length(cross(ray,suns[j]))<body.radius*1e6+.022*along)heights[j]=-1
      }
    }
    return Math.max(heights[0],.65*heights[1])
  }
  const sampled=new Map()
  const light=phase=>{
    if(!sampled.has(phase))sampled.set(phase,compute(phase))
    return sampled.get(phase)
  }
  // Prefer a climbing sun near 28 degrees. Keep the current view if clear.
  let best=-Infinity,advance=from
  const tryPhase=shift=>{
    const start=light(shift)
    if(start<=0)return false
    const next=light(shift+3)
    const grade=.2*(next>start)-Math.abs(start-.47)
    let k=0
    if(next>0)for(k=3;k<span+rate;k+=3)
      if(light(shift+k+3)<=0)break
    const score=Math.min(k,span+rate)+grade
    if(score>best){best=score;advance=shift}
    return k>=span+rate&&start>=.08
  }
  if(!tryPhase(from)){
    const order=[],original=best
    for(let i=1;i<49;i++){
      const shift=from+3*Math.round(i*period/144),h=light(shift)
      if(h>0)order.push({shift,grade:.2*(light(shift+3)>h)-Math.abs(h-.47)})
    }
    order.sort((a,b)=>b.grade-a.grade)
    for(const {shift} of order)if(tryPhase(shift))break
    // At polar sites and behind a large moon, keep a clear start on ties.
    if(original>=60&&best<=original+6)return from
  }
  return advance
}
function fixedLens(p,a,dt){
  if(!travel)return
  let v=p.visitLight
  if(v&&domain(v[0])!==p.sector){delete p.visitLight;v=null}
  const town=a?.town
  if(p.mode==='approach'&&p.following==null&&town?.site&&!town.end&&p.sector===domain(town.body)){
    const site=newSites.find(town.site)
    if(site&&!site.days&&!site.down&&!site.door){
      const now=a.curve?.t??a.time,end=a.curve?.T??a.duration
      if(!(end>now))return
      let day=a.visitDay
      if(!day&&end-now<.65)return
      if(!day||end-now>.65&&(day.revision!==skyClock.revision||day.rate!==skyClock.current.to)){
        const from=v?.[1]??(p.sector===1?p.stormAdvance??0:0)
        day=a.visitDay={start:now,from,revision:skyClock.revision,rate:skyClock.current.to,
          to:fixedDay(site,p.instrumentTime+end-now,from)}
      }
      const q=smooth((now-day.start)/(.85*(end-day.start)))
      p.visitLight=[town.body,day.from+(day.to-day.from)*q]
      return
    }
  }
  if(!v)return
  // On foot the sky continues at room speed. Other routes use room time.
  if(!a&&p.following==null&&(p.mode==='habitat'||p.mode==='manual'&&p.near===v[0]))return
  if(a?.giant&&p.sector===1)p.stormAdvance=v[1]
  else if(v[1]>0){
    const src=v[2]??v[1],age=(v[3]??0)+Math.max(0,dt)
    const duration=v[4]??clamp(a?.lift?.duration??a?.curve?.half??a?.duration??1.25,1.25,4)
    if(age<duration){
      p.visitLight=[v[0],src*(1-smooth(age/duration)),src,age,duration]
      return
    }
  }
  delete p.visitLight
}
// Use the same date for remote planets, peer transforms and both suns.
// Only the observer moves in astronomical time. Flight and weather keep t.
export function stormDate(p,t){
  const shift=p.visitLight&&domain(p.visitLight[0])===p.sector?p.visitLight[1]:p.sector===1?p.stormAdvance:0
  return observerDate(t,shift)
}
function observerDate(t,shift){
  if(!(shift>0))return t
  const goal=skyClock.time(t)+shift
  if(goal-t>1e11)return t
  const date=t+shift/(skyClock.frame(t)?.speed??1)
  if(Math.abs(skyClock.time(date)-goal)<1e-7)return date
  // During a room speed change the clock is nonlinear but strictly increasing.
  let lo=t,hi=t+shift
  for(let i=0;i<36;i++){
    const mid=(lo+hi)*.5
    if(skyClock.time(mid)<goal)lo=mid
    else hi=mid
  }
  return hi
}
function giantLens(p,dt){
  const a=p.plan
  fixedLens(p,a,dt)
  if(travel&&a?.giant&&(a.storm||p.stormAdvance)){
    let day=a.giant.day
    if(!day||a.storm&&p.mode==='approach'&&day.revision!==skyClock.revision){
      const arrival=p.instrumentTime+Math.max(0,a.duration-a.time)
      day=a.giant.day={revision:skyClock.revision,start:day?a.time:0,from:p.stormAdvance??0,
        to:a.storm?stormDay(a,arrival):0}
    }
    const progress=smooth((a.time-day.start)/(a.duration-day.start))
    p.stormAdvance=day.from+(day.to-day.from)*progress
  }else if(p.stormAdvance!=null&&!a?.storm&&(a||p.mode!=='manual'||p.following!=null||p.sector!==1||p.near!==1)){
    delete p.stormAdvance
  }
  const view=p.plan?.giant??p.plan?.town?.end?.plan?.giant
  if(!view&&p.giantLens==null)return
  const target=view?.lens??.55,now=p.giantLens??.55
  const step=.24*Math.max(0,dt)
  const lens=Math.abs(target-now)<=step?target:now+Math.sign(target-now)*step
  if(!view&&lens===.55)delete p.giantLens
  else p.giantLens=lens
  if(binoculars.enabled)p.tanHalf0=lens
  p.tanHalf=lens/(p.zoom||1)
}

// A plain surface pass has no surveyed endpoint. Fly along the lit
// limb at entry, with the ground moving under the ship from then on.
// Keep the original target through an interrupted or multi-leg approach.
function surfacePass(p,body){
  const keep=p.order?.pass??(!p.order&&p.plan?.body?.id===body.id?p.plan.pass:null)
  if(keep)return keep
  const eta=here(p,body.id)?0:p.sector===5?6.7:5.8
  const t=p.instrumentTime+eta+2.35
  const sun=directions(position(body.id,t))[0]
  const ahead=directions(position(body.id,t+5))[0]
  const later=directions(position(body.id,t+10))[0]
  const lead=tangent(along(ahead,later,.85),sun)
  const side=unit(tangent(views[body.id],sun),perpendicular(sun))
  // On a rapidly rotating world enter on the morning side. Distribute
  // nearby pilots around the sun, preserving the angle of incidence.
  const dawn=unit(mix(side,unit(lead,side),smooth(length(sub(ahead,sun))/.6)),side)
  const slot=(p.slot%2?1:-1)*Math.ceil((p.slot??0)/2)
  const across=spin(dawn,sun,slot*Math.min(.123,.315/body.radius))
  const normal=unit(along(across,sun,.45))
  return {normal,axis:unit(cross(normal,ahead),unit(cross(normal,sun)))}
}

function navigate(p,body,low,ring,river=false,aurora=false,habitat,carrier=false,preview=false,departure=null) {
  const R=body.radius
  const station=body.kind==='station'
  const dock=station&&low?(carrier?convoyPath(p.slot):dockPath(p.slot)):null
  const passage=body===horizon.gate
  const pair=body===binary
  const skim=low && !station
  const storm=detailed&&skim&&body.id===1
  let normal=passage ? horizon.bearing : pair ? unit([.76,.272,-.254]) : station ? unit(dock ? localVector(dock.launch) : [.162,-.093,-1]) : unit(views[body.id])
  if(habitat!=null)normal=(district(body.id)?.normal??(body.id===0?havenNormal:portNormal))(p.slot)
  else if(storm)normal=stormNormal(departure?.94:1.42,p.slot)
  else if (skim) normal=unit(along(unit(tangent(normal,light)),light,.34))
  if(ring){
    // Choose the illuminated face once. Do not reverse up as a rider
    // manually crosses the plane or the sun moves through an equinox.
    const side=travel&&dot(directions(position(1,p.instrumentTime))[0],ringPole)<0?-1:1
    normal=unit(along(mul(ringStart,25),ringPole,side*.51))
  }
  // Kestrel shares Meridian's local chart. Pick its illuminated limb
  // once at entry. The subsequent orbit can pass naturally into night.
  const pairSun=pair&&travel&&bodies[5]&&directions(position(5,p.instrumentTime))[0]
  if(pairSun)normal=unit(along(unit(tangent(normal,pairSun),perpendicular(pairSun)),pairSun,.362))
  const survey=river?surveyMark(p.slot,river==='lake'?'lake':river==='cave'?'cave':river==='forest'?'forest':river==='shore'):null
  if(survey)normal=spin(survey.n,survey.axis,-riverRun/R)
  const polar=typeof aurora==='string'
    ? horizonView(aurora,p.instrumentTime+(here(p,body.id)?0:p.sector===5?6.7:5.8)+4.8,p.slot)
    : aurora?auroraSurvey(p.slot):null
  if(polar)normal=polar.n
  if(travel&&!low&&!ring&&!pair&&!station&&!passage&&body.id<5&&!p.fleetOrder){
    const eta=here(p,body.id)?0:p.sector===5?6.7:5.8
    normal=orbitBearing(body,normal,p.instrumentTime+eta+2.35)
  }
  const terminal=p.terminal&&body.id===(tether.request(p.terminal)?.dest)
  const townView=p.town?.body===body.id?p.town:null
  if(terminal)normal=unit(along(mul(tether.up,body.id===2?-1:1),tether.z,-.0009))
  if(townView)normal=unit(sub(townView.entry??townView.eye,body.pos))
  const giant=detailed&&body.id===1&&!ring&&!terminal&&!townView&&!survey&&!polar&&habitat==null&&!p.fleetOrder?giantView(p,storm):null
  const pass=detailed&&travel&&skim&&body.id<5&&!ring&&!pair&&!passage&&!storm&&!river&&!aurora&&!survey&&!polar&&
    !terminal&&!townView&&habitat==null&&!p.fleetOrder?surfacePass(p,body):null
  if(giant)normal=giant.normal
  if(pass)normal=pass.normal
  const axis=pass ? pass.axis : polar ? polar.axis : survey ? survey.axis : ring ? ringPole : storm ? unit(cross(normal,stormHeading)) : skim ? unit(cross(normal,light)) : unit(tangent(Y,normal))
  const radius = giant ? giant.radius : townView ? townView.route??R+.021+p.slot*32e-6 : polar ? polar.radius : pair ? .021+.00056*(p.slot%3) : ring ? Math.hypot(25,.51) : station ? (dock ? length(dock.launch)*1e-6 : .00221)
    : storm ? R+(departure?.16:.34) : low ? R+Math.max(.055,.016*R) : R*(body.id===1 ? 3.42 : 2.64)
  // Independent of the connection counter, so each solo pilot sees the
  // same vistas and concurrent arrivals are staggered around the centre.
  const offset=pair&&!pairSun ? .255*p.slot : (p.slot%2 ? 1 : -1)*Math.ceil(p.slot/2)*
    (pairSun ? .123 : station ? (dock?0:.021) : .315/(ring ? radius : R))
  if(!pass&&!giant&&!townView&&!terminal&&!storm&&!survey&&!polar&&habitat==null)normal=spin(normal,pairSun||axis,offset)
  if(pair&&p.order?.bearing)normal=p.order.bearing
  if(preview&&here(p,body.id))return along(body.pos,normal,radius)
  if(!here(p,body.id)){
    // The lift and moon share the Pelagos rotating chart. Intercept the
    // requested side of the cable itself, without a sideways flyby first.
    const trip=launchLeg(p,bodies,binary,body,normal,radius)
    if(preview)return cameraSpace(bodies,p.sector,p.instrumentTime).peer(
      {pos:trip.localEnd.point,forward:p.forward,up:p.up},trip.to).pos
    if(currentSwarm&&trip.localStart.center===binary.pos)trip.swarm=currentSwarm(true)
    if(terminal){
      // The visible target can be millions of metres above either city.
      // Approach its outward side and frame the actual deck instead of
      // flying down to the planet and then doubling back along the wire.
      const pose=tether.guide(p.terminal,p.ticket?.slot??p.slot,p.instrumentTime,
        p.terminal==='climber'?{index:p.ticket?.tag}:{vehicle:p.ticket?.tag})
      if(pose){
        const n=unit(sub(pose.eye,body.pos)),r=Math.min(.97,.095*R)
        const radial=along(pose.eye,n,r)
        const point=p.terminal==='climber'?stageClimber(radial,p.instrumentTime):radial
        if(clearChord(point,pose.eye,bodies))trip.localEnd={point,center:pose.eye,r:point===radial?r:length(sub(point,pose.eye))}
      }
    }
    if(lanes&&p.lane)trip.lane=p.lane
    p.plan={body,low,ring,river,aurora,habitat,carrier,trip,...(pass&&{pass})}
    p.following=p.escort=null
    p.velocity=ZERO
    p.mode='approach'
    return
  }
  const goal=along(body.pos,normal,radius)
  const points=[p.pos]
  // Convex open-sky exit. Keep the true radial through terrain, then allow
  // a tangent to the existing obstacle envelope. A same-column target can
  // never be passed on this leg.
  if(departure){
    const ceiling=Math.min(radius,R+.038)
    if(length(sub(p.pos,body.pos))<ceiling-1e-8)
      points.push(along(body.pos,departure.normal,ceiling))
  }
  if(!reference&&bodies[5]&&here(p,5)&&length(sub(p.pos,meridianCentre))<.00126){
    const from=unit(sub(p.pos,meridianCentre))
    points.push(along(meridianCentre,from,.00143))
  }
  const course=ring ? ringCourse(normal) : null
  points.push(goal)
  for (const obstacle of [body,...bodies.filter(q=>q!==body&&!q.reference&&here(p,q.id)),...(bodies[5]?.carrier&&here(p,5)?[convoyHull]:[])]) {
    // Keep a true chord wherever possible. A planet's physical envelope
    // and a small near-surface clearance suffice for the tangent arcs.
    const margin=obstacle.id<5?Math.max(.092,.012*obstacle.radius):
      obstacle===body?R*(low?.42:1.04):.24*obstacle.radius
    // The inflated Pelagos approach sphere overlaps Cinder. Its tangent
    // points can fall inside the moon, which endpoint-aware avoidance alone
    // cannot correct. Move interior waypoints out before routing each chord.
    if(detailed&&obstacle!==body)for(let i=1;i<points.length-1;i++){
      const local=sub(points[i],obstacle.pos)
      if(length(local)<obstacle.radius+margin)
        points[i]=along(obstacle.pos,unit(local),obstacle.radius+margin)
    }
    for (let i=1;i<points.length;) {
      const path=avoid(points[i-1],points[i],obstacle,margin)
      points.splice(i,1,...path)
      i+=path.length
    }
  }

  // A transfer can cross 80 km between two ordinary planetary path
  // samples. Route through an exterior tangent before smoothing. The
  // envelope includes the orbit of the faster secondary and its hull.
  const nearby=currentSwarm&&here(p,5)&&!pair&&length(sub(p.pos,binary.pos))<.053
  if(currentSwarm&&here(p,5)&&!pair){
    for(let i=1;i<points.length;){
      const arc=avoid(points[i-1],points[i],binary,.01075)
      points.splice(i,1,...arc)
      i+=arc.length
    }
  }

  // Spend time where a unit of travel causes a large change in bearing.
  if(departure)roundExit(points,body,departure.normal)
  const path=[{at:0,pos:p.pos}]
  let lengthCost=0,traveled=0,air=0
  for (let i=1;i<points.length;i++) {
    const a=points[i-1],b=points[i]
    const leaving=nearby&&length(sub(a,binary.pos))<.122
    const scale=leaving?1+length(sub(a,b))/.02:1
    const segment=length(sub(a,b))
    const localStation=!reference&&bodies[5]&&here(p,5)&&(station||Math.min(length(sub(a,meridianCentre)),length(sub(b,meridianCentre)))<.009)
    const span=localStation&&segment>1e-9?unit(sub(b,a)):null
    // Equal increments in asinh correspond to equal apparent motion
    // near the station, including the final metres of a very long chord.
    const start=span?dot(sub(a,meridianCentre),span):0
    const impact=span?Math.max(.00024,length(tangent(sub(a,meridianCentre),span))):1
    const t0=Math.asinh(start/impact),t1=Math.asinh((start+segment)/impact)
    // Resolve equal fractions of optical distance, including the first
    // few metres. The metric stays continuous across the radial exit.
    const stretch=departure?Math.log1p(segment/(departure.start+traveled)):0
    const minimum=stretch?Math.ceil(20*stretch):span?Math.ceil(24*(t1-t0)):1
    const home=detailed&&p.near!==body.id&&bodies[p.near]?.descent?bodies[p.near]:null
    const returning=home&&length(sub(a,home.pos))<home.radius+1
    const steps=clamp(Math.ceil(leaving?Math.log(scale)*48:segment/(pair?.001:returning?.032:.7)),minimum,pair?4096:1024)
    for (let j=1;j<=steps;j++) {
      const u=j/steps
      const v=stretch?Math.expm1(stretch*u)/Math.expm1(stretch):span?clamp((Math.sinh(t0+(t1-t0)*u)*impact-start)/segment):
        leaving&&scale>1?(Math.pow(scale,u)-1)/(scale-1):pair?1-(1-u)**2:u
      const pos=j===steps?b:mix(a,b,v)
      const prev=path.at(-1).pos
      const dist=length(sub(pos,prev))
      if (dist<1e-8) continue
      const optical=departure?dist/(departure.start+traveled):0
      if(departure){
        lengthCost+=.22*Math.log1p(optical)
        traveled+=dist
        if(departure.clock&&traveled<.05){
          // Retain the existing atmospheric exposure weighting through
          // the cloud layer without retiming the rest of the trajectory.
          const z=clamp(Math.log1p(traveled/departure.start)/departure.span)
          const u=.5-Math.sin(Math.asin(1-2*z)/3)
          const rows=departure.clock,s=u*(rows.length-1)
          const j=Math.min(rows.length-2,Math.floor(s))
          const extra=rows[j]+(rows[j+1]-rows[j])*(s-j)-u
          lengthCost+=.22*departure.span*Math.max(0,extra-air)
          air=Math.max(air,extra)
        }
      }
      // Integrate 1/r over a clear chord exactly, independent of how
      // many points were needed to describe neighbouring bends.
      const endRadius=length(sub(pos,body.pos))
      if(departure)lengthCost+=.025*dist+2.3*Math.atanh(dist/(length(sub(prev,body.pos))+endRadius))
      else lengthCost+=dist*(.025+1.15/endRadius)
      // Surface speed is governed by both ends of a tangent, including
      // departure from a moon beside the destination planet. Spend more
      // time per metre wherever the local horizon sweeps past quickly.
      if(home){
        const h=length(sub(mix(prev,pos,.5),home.pos))-home.radius
        lengthCost+=.048*dist*smooth((.8-h)/.7)/Math.max(.07,h)
      }
      if(span&&!station){
        const range=length(sub(pos,meridianCentre))
        // Bound angular motion at every scale. A compact falloff at 80 km
        // left no samples across the following half-million metres. The
        // broad shoulder joins the planetary part of the route smoothly.
        lengthCost+=.214*dist/Math.hypot(.00038,range)/(1+range*range*.37)
      }
      if(leaving){
        const range=length(sub(pos,binary.pos))
        lengthCost+=dist*1.03*smooth((.31-range)/.21)/Math.max(.006,range)
      }
      path.push({at:lengthCost,pos,optical})
    }
  }
  // Reserve the last 2.55 seconds of this approach for the crown crossing.
  const duration=passage?Math.min(4.2,2.38+lengthCost*.095):clamp(1.6+lengthCost*(departure?.718:.62),departure?2.1+.59*smooth((departure.start/body.radius-.023)/.119):2.1,storm&&!departure?4.34:6.6)
  const route=laneRoute(p,smoothPath(path,lengthCost,duration,p),body)
  if(tether.trunk&&tether.active(p))clearTrunkPath(route,tether.toLocal,tether.toGlobal)
  if(currentSwarm&&here(p,5)&&(pair||nearby||crossesSwarm(p.pos,goal)))
    steerDebris(route,currentSwarm(true),duration,binary.pos)
  const aim=bearings(p,route,dock?.carrier?convoyHull.pos:body.pos,giant?giant.up:townView?sub(townView.aim,townView.eye):dock?.carrier?Y:dock?north:habitat!=null ? (district(body.id)?.aim??(body.id===0?havenUp:portUp)) : course ? course.up : skim ? cross(axis,normal) : Y)
  if(departure&&!giant)aim.horizon=horizonTurn(p,route,body,normal,axis)
  const carry=detailed&&p.mode==='approach'&&!p.plan?.lift&&p.speed>.1?p.motion:null
  p.plan={low,giant,...(pass&&{pass}),skim:skim&&!terminal&&!townView&&habitat==null,storm,course,survey,polar,habitat,dock,body,axis,normal,radius,path:route,index:0,time:0,duration:duration+(route.extra??0),aim,carry}
  p.following=p.escort=null
  p.mode='approach'
  p.velocity=ZERO
}

// A world-scale path takes kilometre-sized steps. First climb radially in
// log height, so the first frame after a ground command moves centimetres.
// Keep the target and mode available to the HUD throughout the climb.
function takeoff(p) {
  const body=bodies[p.near]
  if(!body.descent)return null
  const street=detailed&&(portExit(p,body)??townExit(p,body))
  if(street?.blocked)return {body,blocked:true}
  if(!street&&p.agl>=.06)return null
  const passage=caveLaunch(p,body)
  const radial=sub(passage?passage.points.at(-1):street?.eye??p.pos,body.pos)
  const start=Math.max(passage?length(radial)-body.radius-ground(body,radial):street?.margin??p.agl,eyeClearance)
  const span=Math.log(.55/start)
  // Stagger departures from neighbouring pads to avoid intersecting
  // transfers when several pilots issue the same order on the same tick.
  const radius=length(radial)-start
  const clock=exposure(body.id,radius-body.radius,start,.55)
  return {body,normal:unit(radial),radius,start,span,time:0,clock,passage,street:!passage&&street?.path?street:null,
    duration:.48+.145*span+.09*Math.min(6,p.slot)}
}
// A receiving gateway can finish a planned passage even during rollback.
// Keep the choice on the pilot until the current motion is complete.
const launchLanes=true
// Occupied viewing berths share the radial through a site. Never lift
// straight through the next ship, including one that stays parked. Give
// each slot a different heading on a small circle before starting the
// normal ascent. Its distance to any of the other 15 radial segments is
// at least 3 * shipGap * sin(pi/8), even if the other pilot launches late.
function sideLane(n,slot,back){
  // Approach low berths from behind the eye, keeping the foreground in front.
  // The higher berths alternate sides around this heading in 22.5-degree steps.
  const x=unit(tangent(back,n),perpendicular(n)),z=cross(n,x)
  const a=(slot&1?1:-1)*Math.ceil(slot/2)*tau/16
  return mul(along(mul(x,Math.cos(a)),z,Math.sin(a)),3*shipGap)
}
function occupiedColumn(p,n,others,sign=0){
  return others.some(q=>{
    if(q===p||q.sector!==p.sector)return false
    const d=sub(q.pos,p.pos),h=dot(d,n)
    return (!sign||sign*h>0)&&Math.abs(h)<.551&&length(tangent(d,n))<shipGap
  })
}
const freeSide=process.env.PERI_CIV_SIDE==='1'
// The way aside knows no houses. Take the nearest of the 16 headings on which the
// step and the climb after it are free of walls, ground and other ships: the full
// step, then the same rising 20 metres, then a short one. None free, or no walls
// known here: highSide.
function openSide(p,n,offset,others){
  const body=bodies[p.near],x=unit(offset),z=cross(n,x),start=sub(p.pos,body.pos)
  if(!wallsAt(body.id,mul(start,1e6)))return null
  const clear=(from,way)=>wallAhead(mul(from,1e6),body.id,unit(way),length(way)*1e6)===null
  const dry=way=>{
    if(body.descent!=='ground')return true
    for(let k=1;k<=8;k++){const q=along(start,way,k/8);if(length(q)-body.radius-ground(body,unit(q))<1.2e-6)return false}
    return true
  }
  const taken=goal=>others.some(q=>q!==p&&q.sector===p.sector&&(length(sub(q.pos,goal))<shipGap||
    [q.order?.siteExit,q.plan?.lift?.siteExit].some(e=>e&&length(sub(add(e.origin,e.offset),goal))<shipGap)))
  for(const [away,lift] of [[length(offset),0],[length(offset),20e-6],[1.1*shipGap,0],[1.1*shipGap,20e-6]])for(let i=0;i<16;i++){
    const a=(i&1?1:-1)*Math.ceil(i/2)*tau/16
    const way=along(along(mul(x,away*Math.cos(a)),z,away*Math.sin(a)),n,lift)
    if(!taken(add(p.pos,way))&&clear(start,way)&&clear(add(start,way),mul(n,300e-6))&&dry(way))return way
  }
  return null
}
// Straight up over the roofs first, then out on this berth's own heading. All
// berths climb alike and part at the same height, so their sixteen bearings and
// the distance between them stay those of sideLane.
function highSide(p,n,lane){
  const body=bodies[p.near],start=sub(p.pos,body.pos)
  const known=wallsAt(body.id,mul(start,1e6))
  for(const height of [300e-6,600e-6,1200e-6]){
    const up=mul(n,height),top=add(start,up);let open=true
    for(let k=1;open&&body.descent==='ground'&&k<=8;k++){
      const q=along(top,lane,k/8)
      open=length(q)-body.radius-ground(body,unit(q))>=20e-6
    }
    if(open&&known)open=wallAhead(mul(top,1e6),body.id,unit(lane),length(lane)*1e6)===null
    if(open)return {t:0,origin:p.pos,offset:add(up,lane),up}
  }
  return null
}
function sideStep(p,n,others=[]){
  const place=p.landedSite&&newSites.find(p.landedSite)
  const back=place?sub(place.eye,place.aim):mul(p.forward,-1)
  // The day kitchen faces a diagonal brace across its rear sightline.
  // Leave through the clear stretch of ice. Rotate every berth together
  // so their distinct bearings and separation on ascent stay intact.
  const exit=place?.id==='sledge-town'?spin(back,n,35*tau/360):back
  const lane=sideLane(n,p.slot,exit),way=freeSide?openSide(p,n,lane,others):lane
  return way?{t:0,origin:p.pos,offset:way}:highSide(p,n,lane)
}
// Seconds for the 72 m out of somebody else's column, and back onto the own spot on arrival. In .48 s it was a jerk of 225 m/s.
const ASIDE=1.2
function leaveSide(p,exit,dt){
  exit.t=Math.min(ASIDE,exit.t+dt)
  const half=ASIDE/2
  p.pos=exit.up?along(along(exit.origin,exit.up,smooth(clamp(exit.t/half))),sub(exit.offset,exit.up),smooth(clamp(exit.t/half-1))):
    along(exit.origin,exit.offset,smooth(exit.t/ASIDE))
  return exit.t>=ASIDE
}
function leaveColumn(p,others){
  if(p.plan||p.ride||p.passenger||p.platform||p.mode!=='habitat')return
  const body=bodies[p.near],n=unit(sub(p.pos,body.pos))
  const down=p.order.land&&p.order.dest===body.id
  if(!occupiedColumn(p,n,others,down?-1:1))return
  // Preserve the plain destination through a transfer to an older gateway.
  const exit=sideStep(p,n,others)
  if(!exit)return
  p.order.siteExit=exit
  p.mode='approach'
  p.velocity=ZERO
}
const curvePlan=(p,town)=>curve.need(lanes?p:{...p,lane:0},town,bodies,p.instrumentTime,freeRadius(p.pos,p),(id,n)=>id===1?0:surfaceHeight(id,n[0],n[1],n[2],null,1))
function curved(p,lift){
  if(!p.town?.site||p.town.straight||p.ride||outer(p)||lift&&(lift.blocked||lift.street||lift.passage))return false
  const key=(p.order?.site||p.order?.view)&&curve.done(p.order)?p.order:p.town
  let c=curve.ready(key,p.instrumentTime,()=>curvePlan(p,p.town))
  if(c===undefined)return false                                          // still being planned: until then he climbs as today
  if(c&&!curve.adjust(p,c,bodies)){if(key===p.town)c=null;else return false}
  if(!c){p.town.straight=true;return false}                              // tried once: this trip flies as without the curve
  p.calm=null
  p.plan={body:bodies[p.town.body],town:p.town,low:p.town.end?p.order.low:true,curve:c}
  p.following=p.escort=null;p.mode='approach';p.velocity=ZERO
  return true
}
// Other visitors: the lanes and the passing rule of the ordinary trip hold on the curve too.
function curveBeside(p,c,others,before,sector,dt,arrived){
  const town=p.plan.town,h=dot(sub(p.pos,town.eye),town.up),last=p.sector===bodies[town.body].id||p.sector===domain(town.body)
  // Beside the start the pilot is on his own way up (leaveColumn has moved him aside there); the lane beside the goal comes in only with the passage.
  const share=curve.passage(c)
  if(p.siteLane&&last&&(h>.003||share===0)||c.column===undefined)
    c.column=!town.beside&&others.some(q=>q!==p&&q.slot>p.slot&&(q.landedSite===town.site||q.town?.site===town.site||q.plan?.town?.site===town.site))?sideLane(town.up,p.slot,sub(town.eye,town.aim)):null
  if(!c.column||!last)return arrived
  if(arrived)c.settle=(c.settle??0)+dt
  const width=share*smooth((.003-h)/.0019)*(1-smooth((c.settle??0)/ASIDE))
  if(width>0){
    const eye=p.pos;p.pos=along(eye,c.column,width)
    const ideal=sub(town.aim,eye),shifted=sub(town.aim,p.pos),n=cross(ideal,shifted),s=length(n)
    if(s>1.e-16){const axis=mul(n,1/s),angle=Math.atan2(s,dot(ideal,shifted));orient(p,spin(p.forward,axis,angle),spin(p.up,axis,angle))}
  }
  if(p.sector===sector&&dt>0){p.motion=mul(sub(p.pos,before),1/dt);p.shutter=mul(p.motion,1e6);p.speed=length(p.motion)}
  return arrived&&c.settle>=ASIDE
}
// Whoever is moved aside for others stays over the ground there: as high as the curve itself is over its own ground, 5 m are enough.
function curveAbove(p,own){
  for(const b of bodies){
    if(b.id>4||b.id===1||!here(p,b.id))continue
    const height=pos=>{const o=sub(pos,b.pos),h=length(o)-b.radius;return h>.03?h:h-ground(b,o)}
    const lack=Math.min(5e-6,height(own))-height(p.pos)
    if(lack>0){p.pos=along(p.pos,unit(sub(p.pos,b.pos)),lack);return true}
  }
  return false
}
// The tick in which the pilot changes to the other world's chart: passSite can't compare two charts and leaves it out. Whoever crosses later keeps away from those already there.
function curveCross(p,others){
  const gap=shipGap+.005e-6
  for(let k=0;k<64;k++){
    let near=null,least=gap-1e-9
    for(const q of others)if(q!==p&&q.sector===p.sector){const d=length(sub(p.pos,q.pos));if(d<least){least=d;near=q}}
    if(!near)return
    const away=least>1e-12?unit(sub(p.pos,near.pos)):spin(p.right,p.forward,p.slot*2.4)
    p.pos=along(near.pos,away,gap*(1+k*.02))
  }
}
// This curve goes no further: the pilot stays where he was before this step, and the trip starts anew from there as it does without the curve.
function curveEnds(p,before,sector,time){
  if(p.plan.town.end){
    const {body,low}=p.plan,land=p.plan.town.land,pass=p.plan.town.end.plan?.pass
    curve.why.stopped++;p.pos=before;p.sector=sector;p.plan=p.town=null;p.mode='manual';p.motion=p.shutter=p.velocity=ZERO;p.speed=0
    p.order={dest:body.id,low,land,view:null,...(pass&&{pass})};instruments(p,time);return
  }
  const own=newSites.find(p.plan.town.site),site=newSites.sunny?.(own,time,p)??own,body=p.plan.town.body
  curve.why.stopped++;p.pos=before;p.sector=sector;p.plan=p.town=null;p.mode='manual'
  p.motion=p.shutter=p.velocity=ZERO;p.speed=0
  p.order={dest:body,low:true,town:true,site,chosen:true,straight:true}
  instruments(p,time)
}
// passSite pushes away from one after the other. Between two who are less than two gaps apart that never ends: the way out is sideways, on the circle that has
// the full distance from both, on the side where he was before. Whoever still has to move in this tick looks after himself, as in passSite.
function curveNear(p,others,from,sector,time,dt){
  const near=[]
  for(const q of others){
    const other=siteLegs.get(q)
    if(q===p||q.sector!==sector||length(sub(p.pos,q.pos))>4*shipGap&&length(sub(from,q.pos))>4*shipGap)continue
    if(other&&other.time<time&&time-other.time<=(siteSweep?Math.max(.011112,dt*1.001):.011112)&&q.siteLane&&(q.plan?.trip||q.plan?.curve)&&!q.order&&!q.resetRequested&&!q.dx&&!q.dy&&!q.keys.size&&!q.pressed.size)continue
    near.push({pos:q.pos,start:other?.time===time&&other.sector===sector?other.from:q.pos})
  }
  return near
}
// Early enough: the closer two others come to each other, from three gaps to two, the further he keeps from the line between them, up to 8 m.
// Not beside the places themselves (share 0): there everyone goes to his own spot.
function curveRoom(p,others,from,sector,dt,time,share){
  if(p.sector!==sector||!(share>0))return
  const near=curveNear(p,others,from,sector,time,dt),own=p.pos
  for(let i=0;i<near.length;i++)for(let j=i+1;j<near.length;j++){
    const a=near[i],b=near[j],line=sub(b.pos,a.pos),wide=length(line);if(wide>3*shipGap||wide<shipGap/2)continue
    const axis=mul(line,1/wide),o=sub(p.pos,a.pos),s=dot(o,axis);if(s<=0||s>=wide)continue
    const x=clamp((3*shipGap-wide)/shipGap),room=share*8e-6*x*x*(3-2*x),y=sub(o,mul(axis,s)),w=sub(from,a.start),was=sub(w,mul(axis,dot(w,axis)))
    if(length(y)>=room&&dot(y,was)>=0)continue
    // on the side where he was
    const to=length(was)>1e-9?unit(length(y)>1e-9&&dot(y,was)>0?add(y,was):was):perpendicular(axis)
    p.pos=along(along(a.pos,axis,s),to,Math.max(room,Math.min(length(y),length(was))))
  }
  if(p.pos!==own&&dt>0){p.motion=mul(sub(p.pos,from),1/dt);p.shutter=mul(p.motion,1e6);p.speed=length(p.motion)}
}
function curveApart(p,others,from,sector,dt,time){
  if(p.sector!==sector)return false
  const least=shipGap+.002e-6,near=curveNear(p,others,from,sector,time,dt)
  const free=pos=>near.every(q=>{
    const a=sub(from,q.start),b=sub(pos,q.pos),v=sub(b,a),t=clamp(-dot(a,v)/Math.max(1e-24,dot(v,v)))
    return length(b)>=least&&length(along(a,v,t))>=Math.min(least,length(a)-1e-12)
  })
  if(free(p.pos))return false
  const own=p.pos
  // If no place is clean over the whole step, the one that is clean at its end and was nearest to clean on the way.
  let spare=null,most=0
  const chord=pos=>Math.min(...near.map(q=>{const a=sub(from,q.start),v=sub(sub(pos,q.pos),a);return length(along(a,v,clamp(-dot(a,v)/Math.max(1e-24,dot(v,v)))))}))
  for(let k=0;k<24;k++){
    const gap=(shipGap+.005e-6)*(1+k*k*.0006);let best=null,far=Infinity
    const look=pos=>{const d=length(sub(pos,own));if(d<far&&free(pos)){far=d;best=pos}else if(d<12e-6&&near.every(q=>length(sub(pos,q.pos))>=least)){const c=chord(pos);if(c>most){most=c;spare=pos}}}
    for(let i=0;i<near.length;i++)for(let j=i+1;j<near.length;j++){
      const a=near[i],b=near[j],line=sub(b.pos,a.pos),wide=length(line)
      if(wide>2*gap||wide<1e-12)continue
      const axis=mul(line,1/wide),middle=along(a.pos,axis,wide/2),out=Math.sqrt(Math.max(0,gap*gap-wide*wide/4))
      const was=sub(from,mul(add(a.start,b.start),.5)),side=sub(was,mul(axis,dot(was,axis))),x=length(side)>1e-9?unit(side):perpendicular(axis),y=cross(axis,x)
      // the old side first; the other directions only where that one is taken
      for(const turn of [0,.4,-.4,.8,-.8,1.2,-1.2,1.6,-1.6,2,-2,2.4,-2.4,2.8,-2.8,3.14]){look(along(along(middle,x,out*Math.cos(turn)),y,out*Math.sin(turn)));if(best)break}
    }
    if(!best)for(const q of near)look(along(q.pos,unit(sub(own,q.pos),p.right),gap))
    if(best){
      p.pos=best;curve.why.aside=(curve.why.aside??0)+1
      if(dt>0){p.motion=mul(sub(p.pos,from),1/dt);p.shutter=mul(p.motion,1e6);p.speed=length(p.motion)}
      return true
    }
  }
  curve.why.stuck=(curve.why.stuck??0)+1
  if(!spare||most<=chord(own))return false
  p.pos=spare;if(dt>0){p.motion=mul(sub(p.pos,from),1/dt);p.shutter=mul(p.motion,1e6);p.speed=length(p.motion)}
  return true
}
// Where today's own trip to a planet or moon would end: a pilot who exists only here flies its last moment. That place and view are the arrival point.
function orbitEnd(p,body,low){
  const g={...p,keys:new Set(),pressed:new Set(),sector:travel?domain(body.id):p.sector,outer:false,near:body.id,instrumentTime:p.instrumentTime+9,
    order:null,plan:null,following:null,escort:null,terminal:null,town:null,ticket:null,fleetOrder:null,ride:null,passenger:null,platform:null,calm:null,velocity:ZERO,motion:ZERO,speed:0,mode:'manual'}
  g.pos=along(body.pos,unit([.2,1,.1]),body.radius*3)
  const eye=navigate(g,body,low,false,false,false,undefined,false,true);if(!eye?.every(Number.isFinite))return null
  g.pos=along(eye,unit(sub(eye,body.pos)),2e-6);g.near=body.id
  navigate(g,body,low,false)
  for(let i=0;i<900&&g.mode==='approach'&&g.plan;i++)automatic(g,1/20,[])
  return (g.mode==='orbit'||g.mode==='surface')&&g.plan?{plan:g.plan,mode:g.mode,pos:g.pos,forward:g.forward,up:g.up}:null
}
function orbitView(p,o){
  const body=bodies[o.dest]
  if(!detailed||!travel||!body||!(o.dest<5)||o.straight||o.siteExit||o.ring||o.river||o.aurora||o.carrier||o.habitat!=null||o.follow||o.binary||o.horizon||o.terminal||o.ticket||o.fleet||o.town||o.board||
    o.dest===1&&(o.low||o.land)||p.ride||outer(p))return null
  const end=orbitEnd(p,body,o.low);if(!end)return null
  const d=sub(body.pos,end.pos),reach=dot(end.forward,unit(d))>.9?length(d):Math.min(.4,.3*body.radius)
  return {id:'view-'+o.dest,site:'view-'+o.dest,body:body.id,eye:end.pos,aim:along(end.pos,end.forward,reach),up:end.up,entry:end.pos,route:length(d)+.012,end,land:o.land}
}
function curveStep(p,c,dt,time,others=[]){
  const before=p.pos,sector=p.sector;let arrived=curve.step(p,c,bodies,dt,time);const own=p.pos
  if(others.length){
    arrived=curveBeside(p,c,others,before,sector,dt,arrived)
    if(p.pos!==own)curveAbove(p,own)
    if(p.siteLane&&p.sector!==sector)curveCross(p,others)
    const goal=p.plan.town.eye,rest=p.sector===domain(p.plan.town.body)?length(sub(p.pos,goal)):Infinity
    if(p.siteLane)curveRoom(p,others,before,sector,dt,time,smooth((rest-.001)/.004)*smooth(c.t-1))
    if(p.siteLane)passSite(p,others,before,sector,dt,time)
    for(let i=0;i<4&&p.pos!==own&&curveAbove(p,own);i++)if(p.siteLane)passSite(p,others,before,sector,dt,time)
    for(let i=0;i<3&&p.siteLane&&curveApart(p,others,before,sector,dt,time)&&curveAbove(p,own);i++);
    if(p.pos!==own)curveAbove(p,own)                                      // the ground has the last word
  }
  // A start under leaning or moving trees: the same sweep as the ordinary climb.
  if(detailed&&!arrived&&p.near===0&&p.sector===0&&c.from===0&&p.agl<72e-6&&c.t<c.up){
    const free=p.pos,slid=slideTrunks(p,before,bodies[0].pos,dt,true,true)
    if(slid===null)return curveEnds(p,before,sector,time)
    if(slid)curve.slip(c,sub(p.pos,free))
  }
  instruments(p,time)
  // curve.step can replay an old destination column after restoreHeight
  // has lifted the current eye. This path returns before the normal floor
  // pass. Only correct an actual terrain penetration at the final position.
  if(detailed&&p.agl<0&&!p.outer){
    const b=bodies[p.near]
    if(b.descent==='ground'&&here(p,b.id)){
      const at=p.pos,bed=ground(b,sub(at,b.pos),p.alt-.0178)
      if(p.alt<bed){
        restoreHeight(p,b,p.alt,bed+eyeClearance)
        const rate=1/Math.max(1.e-7,dt)
        p.motion=sector===p.sector?mul(sub(p.pos,before),rate):add(p.motion,mul(sub(p.pos,at),rate))
        p.shutter=mul(p.motion,1.e6);p.speed=length(p.motion)
        instruments(p,time)
      }
    }
  }
  if(!arrived)return
  const town=p.plan.town
  if(town.end){                                                            // a planet: from here on its own plan leads
    const {end,land}=town,body=p.plan.body
    if(p.pos===own){p.pos=end.pos;orient(p,p.forward,p.up)}
    p.plan=end.plan;p.mode=end.mode;p.town=p.terminal=null
    if(land)descend(p,body,others,p.plan.survey)
    return
  }
  p.motion=p.shutter=p.velocity=ZERO;p.speed=0;p.mode='habitat';p.landedSite=town.site
  if(town.lane)p.townBerth={body:town.body,eye:town.eye}
  p.plan=p.terminal=p.town=null
}
function rise(p,lift,dt) {
  if(lift.siteExit){
    if(leaveSide(p,lift.siteExit,dt)){
      const rel=sub(p.pos,lift.body.pos)
      lift.normal=unit(rel)
      lift.radius=length(rel)-lift.start*Math.exp(lift.span*smooth(phase(lift.clock,lift.time/lift.duration)))
      delete lift.siteExit
    }
    return false
  }
  if(lift.blocked){detach(p);return false}
  if(lift.street){
    const exited=lift.street.municipal?leaveTown(p,lift.street,dt):leavePort(p,lift.street,lift.body,dt)
    if(exited)lift.street=null
    return false
  }
  if(lift.passage){
    if(slideLaunch(p,lift.passage,dt))lift.passage=null
    return false
  }
  lift.time=Math.min(lift.time+dt,lift.duration)
  const height=lift.start*Math.exp(lift.span*smooth(phase(lift.clock,lift.time/lift.duration)))
  const before=p.pos
  p.pos=along(lift.body.pos,lift.normal,lift.radius+height)
  // An open departure point can sit under a leaning or moving tree.
  // Sweep this actual climb and retain the new radial after a slide.
  if(detailed&&lift.body.id===0&&p.agl<72.e-6&&slideTrunks(p,before,lift.body.pos,dt,true)){
    const rel=sub(p.pos,lift.body.pos)
    lift.normal=unit(rel)
    lift.radius=length(rel)-height
  }
  return lift.time>=lift.duration
}

// Start the low pass well above the cold outer crown. At the gate keep
// station so a pilot can look around, take the controls or commit to X.
function crossCrown(p,a,dt,others){
  if(p.mode==='surface')return
  a.time=Math.min(a.duration,a.time+dt)
  const r=1-smooth(a.time/a.duration)
  const camera=stormPose(.94+.48*r,.16+.18*r,.14+(Math.atan(.30)-.14)*r**1.8,0,p.slot)
  p.pos=camera.pos
  orient(p,camera.forward,camera.up)
  if(a.time>=a.duration){
    a.radius=a.body.radius+.16
    a.normal=unit(sub(p.pos,a.body.pos))
    p.mode='surface'
    if(a.land)descend(p,a.body,others)
  }
}

// Clear the red wall at q=.60 by about 25 km. Keep the nose down into the
// open eye at q=.16 and taper along-track speed inside the shaft.
function enterStorm(p,body){
  const radial=sub(p.pos,body.pos),base=unit(radial),finish=stormNormal(0,p.slot)
  const start=Math.max(stormFloor,length(radial)-body.radius)
  const camera=stormView(base,start,.14,0)
  const axis=unit(cross(camera.forward,p.forward),p.up)
  const turn=angle(camera.forward,p.forward)
  const up=spin(camera.up,axis,turn)
  const roll=Math.atan2(dot(cross(up,p.up),p.forward),dot(up,p.up))
  const duration=clamp(3+length(sub(base,finish))*body.radius*3.8,3,9)
  p.plan={body,storm:true,base,finish,start,axis,turn,roll,time:0,duration}
  p.mode='descent'
  p.following=p.escort=null
  p.velocity=ZERO
}
function flyEye(p,a,dt){
  a.time=Math.min(a.duration,a.time+dt)
  const t=smooth(a.time/a.duration)
  const n=unit(mix(a.finish,a.base,(1-t)**1.23))
  const alt=stormFloor+(a.start-stormFloor)*(1-t)*(1+.9*t)
  const pitch=.14+.28*t+.11*smooth((t-.55)/.30)-.55*smooth((t-.87)/.13)
  const camera=stormView(n,alt,pitch,.095*Math.sin(t*tau))
  // Free look at the gate can be rolled or even inverted. Remove that
  // orientation continuously using a fixed rotation and a signed bank.
  const remaining=1-smooth(a.time/Math.min(a.duration*.9,Math.max(1.6,.68*Math.hypot(a.turn,a.roll))))
  const forward=spin(camera.forward,a.axis,a.turn*remaining)
  const up=spin(camera.up,a.axis,a.turn*remaining)
  p.pos=camera.pos
  orient(p,forward,spin(up,forward,a.roll*remaining))
  if(a.time>=a.duration)detach(p)
}

function coastArc(body,base,axis,start,others) {
  let distance=Math.min(.29*start,.072)
  // Prefer a coast over open ocean. Search along the current heading.
  if(body.id===0&&start>.022){
    // The equatorial rookery is a surveyed meadow. On its standard
    // approach, measure the arc to the mark rather than deriving the
    // landing point from a summit tens of kilometres behind it.
    const meadow=unit([-4.608011253028565,-.30337121005998924,8.878902802985749])
    if(start>.12&&Math.abs(dot(axis,meadow))<1e-10){
      const arc=body.radius*Math.atan2(dot(axis,cross(base,meadow)),dot(base,meadow))
      if(arc>.056&&arc<.057)return arc
    }
    // The automatic surface tracks are .315 apart. Leave at least one
    // old survey-slot spacing when two pilots search the same coastline.
    const probes=others.some(q=>q.near===body.id||q.plan?.body===body) ? 5 : 38
    for(let i=1;i<=probes;i++){
      const arc=distance+.013*i
      const n=spin(base,axis,arc/body.radius)
      if(ground(body,n,1)>.00788){distance=arc;break}
    }
  }
  return distance
}
// Prime the finite drainage survey at the first solo landing point before
// a pilot is connected. The exact same path search is used in flight.
if(detailed){
  const body=bodies[0]
  const normal=unit(along(unit(tangent(unit(views[0]),light)),light,.34))
  const axis=unit(cross(normal,light))
  const start=.016*body.radius-ground(body,normal,1)
  const distance=coastArc(body,normal,axis,start,[])
  ground(body,spin(normal,axis,distance/body.radius))
}

// Exponential height changes give a steady rate of optical expansion over
// five orders of magnitude. Keep the final point fixed in planet space.
function descend(p,body,others,survey=null){
  if(body.id===1)return enterStorm(p,body)
  const radial=sub(p.pos,body.pos)
  const base=unit(radial)
  const startPitch=Math.asin(clamp(-dot(p.forward,base),-1,1))
  const heading=unit(tangent(p.forward,base),unit(mul(p.up,Math.sign(startPitch)),perpendicular(base)))
  const level=along(mul(base,Math.cos(startPitch)),heading,Math.sin(startPitch))
  const bank=Math.atan2(dot(cross(level,p.up),p.forward),dot(level,p.up))
  const start=Math.max(eyeClearance,length(radial)-body.radius-ground(body,base,length(radial)-body.radius-.0178))
  const finish=survey?(survey.arrival??2.43e-6):2.4e-6
  const axis=unit(cross(base,heading))
  const distance=survey?riverRun:coastArc(body,base,axis,start,others)
  const duration=clamp(2+Math.log(Math.max(1,start/finish))*.69,2.4,10.5)
  const levelTime=Math.min(duration*.94,Math.max(1.7,.64*Math.hypot(bank,startPitch-.69)))
  const clock=exposure(body.id,length(radial)-body.radius-start,start,finish)
  p.plan={body,base,heading,axis,distance,start,finish,time:0,duration,startPitch,bank,levelTime,survey,clock}
  p.mode='descent'
  p.following=p.escort=null
  p.velocity=ZERO
}
function settle(p,dt){
  const a=p.plan
  const {body,base,axis,heading,start,finish}=a
  a.time=Math.min(a.duration,a.time+dt)
  const u=a.time/a.duration,t=smooth(phase(a.clock,u))
  const agl=finish*Math.pow(start/finish,1-t)
  const arc=a.distance/body.radius*(1-Math.pow(1-t,2)*agl/start)
  const survey=a.survey
  const remain=arc-a.distance/body.radius
  const n=survey?spin(survey.n,survey.axis,remain):spin(base,axis,arc)
  const look=survey?spin(survey.heading,survey.axis,remain):spin(heading,axis,arc)
  const surface=body.id>=2&&body.id<=4 ?
    Math.max(surfaceHeight(body.id,...n),ground(body,n)-Math.max(0,agl-3.1e-6)) : ground(body,n,agl)
  p.pos=along(body.pos,n,body.radius+surface+agl)
  // Blend signed angles in a transported horizon frame. Blending up vectors
  // instead passes through zero when the pilot starts inverted.
  const goal=.69+.37*Math.sin(Math.PI*t)-(survey ? .69-survey.pitch : .46)*smooth((t-.75)*4)
  const gain=smooth(a.time/a.levelTime)
  const pitch=a.startPitch+(goal-a.startPitch)*gain
  const target=along(mul(look,Math.cos(pitch)),n,-Math.sin(pitch))
  const level=along(mul(look,Math.sin(pitch)),n,Math.cos(pitch))
  orient(p,target,spin(level,target,a.bank*(1-gain)))
  if(u>=1){
    p.plan=null
    p.mode='manual'
  }
}

// A new menu command owns all input received up to this point. releaseAll()
// can be in the same physical tick, leaving a buffered key edge or drag.
const siteVisit=(site,slot)=>site.door?rides.visit(site,bodies[site.body]):calmView.slant(newSites.visit(site,bodies[site.body],slot,(n)=>ground(bodies[site.body],n)),bodies[site.body].pos,n=>bodies[site.body].radius+Math.max(0,surfaceHeight(site.body,n[0],n[1],n[2],null,1)),site.floats)
function menuOrder(p,order){
  if(launchLanes&&order.site)p.siteLane=true
  p.order=order
  p.keys.clear()
  p.pressed.clear()
  p.dx=p.dy=p.lookLeft=0
}

export function control(p,msg) {
  if (!msg || typeof msg!=='object') return
  if(typeof msg.level==='boolean'&&p.autoLevel!==msg.level){p.autoLevel=msg.level;p.release=0}
  if (msg.reset===true) {
    p.resetRequested=true
    return
  }
  if(binoculars.enabled)msg=binoculars.input(p,msg)
  if (msg.pause===true) {
    p.keys.clear()
    p.pressed.clear()
    p.dx=p.dy=p.lookLeft=0
    return
  }
  if (Array.isArray(msg.keys)) {
    // Both edges of a quick tap can arrive in the same socket read.
    const keys=new Set(msg.keys.slice(0,20))
    for (const key of keys) if (!p.keys.has(key)) p.pressed.add(key)
    p.keys=keys
  }
  const dx=Number.isFinite(msg.dx) ? msg.dx : 0
  const dy=Number.isFinite(msg.dy) ? msg.dy : 0
  if (dx || dy) {
    p.dx=clamp(p.dx+dx,-Math.PI,Math.PI)
    p.dy=clamp(p.dy+dy,-Math.PI,Math.PI)
    // Distribute a pointer sample over its capture interval. Coalesced
    // packets can carry a little motion forward, bounded to two 60 Hz
    // frames. One-shot look commands retain their immediate response.
    p.lookLeft=Number.isFinite(msg.lookMs)
      ? Math.min(.032,p.lookLeft+clamp(msg.lookMs,8,25)*.001) : 0
  }
  // The final endpoint can arrive on pointer release with no new delta.
  // A positive slice retains the combined-axis turn, even for one tick.
  if(msg.lookEdge===true&&p.lookLeft>.001)p.lookLeft=.001
  if(((retired&2)&&msg.fleet)||((retired&1)&&msg.town==='nearest'))return
  if(detailed&&flotilla.menu(p,msg))return
  if(newSites.enabled&&msg.site){
    const entry=newSites.find(msg.site)
    // An itinerary may name an existing woodland landing. Normal menu visits rotate through daylight sites.
    const spot=entry?.id==='birch-wood'&&Number.isInteger(msg.spot)&&msg.spot>=0&&msg.spot<entry.days?.length?entry.days[msg.spot]:null
    const site=spot?{...entry,eye:spot.eye.map(v=>v*1e-6),aim:spot.aim.map(v=>v*1e-6)}:newSites.sunny(entry,p.instrumentTime,p)
    if(detailed&&site)menuOrder(p,{dest:site.body,low:true,town:true,site})
    return
  }
  if(detailed&&msg.town==='nearest'&&Number.isInteger(msg.dest)&&bodies[msg.dest]?.towns){
    p.order={dest:msg.dest,low:true,town:true}
    p.keys.clear()
    p.pressed.clear()
    p.dx=p.dy=p.lookLeft=0
    return
  }
  if(rides.ready&&detailed&&msg.terminal==='climber'){
    if(!p.aboard)menuOrder(p,rides.order())
    return
  }
  if(detailed&&msg.terminal){
    const request=tether.request(msg.terminal)
    if(request){p.order=request;p.keys.clear();p.pressed.clear();p.dx=p.dy=p.lookLeft=0}
    return
  }
  if(msg.carrier===1&&bodies[5]?.carrier){
    menuOrder(p,{dest:5,low:true,carrier:true})
    return
  }
  if(detailed&&msg.horizon===1&&bodies[5]?.horizon){
    p.order={horizon:true}
    p.keys.clear()
    p.pressed.clear()
    p.dx=p.dy=p.lookLeft=0
    return
  }
  if(portsClosed&&(msg.settlement!=null||msg.habitat!=null))return
  if(detailed&&district(msg.settlement?.world)&&Number.isSafeInteger(msg.settlement.site)&&
     msg.settlement.site>=0&&msg.settlement.site<district(msg.settlement.world).sites.length){
    menuOrder(p,{habitat:msg.settlement.site,works:msg.settlement.world})
    return
  }
  if(detailed&&continentalChart&&msg.settlement?.world===0&&Number.isSafeInteger(msg.settlement.site)&&
     msg.settlement.site>=0&&msg.settlement.site<havenSites.length){
    menuOrder(p,{habitat:msg.settlement.site,coast:true})
    return
  }
  if(detailed&&msg.settlement?.world===1&&Number.isSafeInteger(msg.settlement.site)&&
     msg.settlement.site>=0&&msg.settlement.site<urbanPorts.length){
    menuOrder(p,{habitat:msg.settlement.site})
    return
  }
  if(detailed&&Number.isSafeInteger(msg.habitat)&&msg.habitat>=0&&msg.habitat<habitatNames.length){
    p.order={habitat:msg.habitat}
    p.keys.clear()
    p.pressed.clear()
    p.dx=p.dy=p.lookLeft=0
    return
  }
  const selectBinary=currentSwarm&&msg.kestrel===1
  const ring=msg.ring===1 && !!bodies[1].rings
  const river=detailed&&!ring&&(msg.lake===1&&continentalChart?'lake':msg.cave===1&&passages.length?'cave':msg.forest===1?'forest':msg.shore===1?'shore':msg.river===1&&bodies[0].river)
  const land=!!river||(detailed&&Number.isInteger(msg.land)&&!!bodies[msg.land]?.descent)
  const skyway=compact&&travel&&detailed&&!ring&&!land&&(msg.skyway==='conjunction'||msg.skyway==='moonrise')?msg.skyway:null
  const aurora=skyway||(detailed&&!ring&&!land&&msg.aurora===1)
  const low=!ring && (land||aurora||Number.isInteger(msg.surface))
  const dest=ring ? 1 : river ? 0 : skyway ? (skyway==='moonrise'?2:0) : aurora ? 4 : land ? msg.land : low ? msg.surface : msg.jump
  const destination=selectBinary?binary:Number.isInteger(dest)&&!bodies[dest]?.reference&&bodies[dest]
  if (destination || Number.isSafeInteger(msg.follow) && msg.follow>0 && msg.follow!==p.id) {
    // At most one path solve per simulation tick, even for repeated input.
    p.order=selectBinary?{binary:true}:destination ? {dest,low,ring,river,aurora,land:land&&!ring} : {follow:msg.follow}
    p.keys.clear()
    p.pressed.clear()
    p.dx=p.dy=p.lookLeft=0
  }
}

// Terminal-to-terminal transfers should not execute a planetary lift,
// an orbit and a second landing. Try the common chart first. The route
// planner takes over when this chord falls behind a planet.
function directTerminal(p,key,others){
  const body=bodies[tether.request(key).dest]
  const a={body,terminal:key,ticket:p.ticket}
  pickup(p,a,p.instrumentTime,others)
  const pose=tether.guide(key,deckSlot(p,a),p.instrumentTime,a)
  if(!pose||!clearChord(p.pos,pose.eye,bodies))return false
  p.plan=a
  p.following=p.escort=null
  p.mode='approach'
  p.velocity=ZERO
  return true
}
function approachTerminal(p,key,body,dt,a=p.plan,others=[]){
  pickup(p,a,p.instrumentTime,others)
  const pose=a.town??tether.guide(key,deckSlot(p,a),p.instrumentTime,a)
  if(!pose){if(!a.attached&&(a.wait=(a.wait||0)+dt)>4)detach(p);return}
  a.wait=0
  if(a.attached){
    // Transport the rider's entire head frame with the floor. A change of
    // grade may pitch the camera, but the animated window aim never does.
    const n=pose.up,axis=cross(a.deckUp,n),s=length(axis)
    if(s>1e-12){
      const r=mul(axis,1/s),angle=Math.atan2(s,dot(a.deckUp,n))
      orient(p,spin(p.forward,r,angle),spin(p.up,r,angle))
      if(a.deckHeading)a.deckHeading=spin(a.deckHeading,r,angle)
    }
    if(a.deckHeading&&pose.heading){
      const yaw=Math.atan2(dot(n,cross(a.deckHeading,pose.heading)),dot(a.deckHeading,pose.heading))
      if(Math.abs(yaw)>1e-12)orient(p,spin(p.forward,n,yaw),spin(p.up,n,yaw))
    }
    a.deckUp=n
    a.deckHeading=pose.heading
    a.ready=pose.deck?.ready
    if(!a.ingress){
      p.pos=pose.eye
      return pose
    }
  }
  const target=pose.deck&&!a.ingress?.crossing?boarding(p,a,pose,others):visitStreet(p,a,pose)
  if(!target&&!pose.deck){detach(p);return}
  if(!target)return
  if(pose.deck&&pose.deck.tag!=null){
    const g=a.ingress
    const frame=walkIn(p,a,pose,dt,others)
    if(!frame)return
    p.pos=frame.eye
    if(frame.forward&&!g?.look)orient(p,frame.forward,frame.up)
    if(frame.done){
      p.mode=key==='climber'?'cabin':'rail'
      p.velocity=ZERO
      a.berth=null
      if(g?.cancel){
        p.passenger=a
        detach(p)
      }
    }
    return pose
  }
  if(!a.start){
    Object.assign(a,approach(p,target,a.street?.span),{time:0})
    if(a.street!==undefined)a.rise=0
    if(p.siteLane&&a.town?.site&&!a.town.beside&&others.some(q=>q!==p&&q.slot>p.slot&&
      (q.landedSite===a.town.site||q.town?.site===a.town.site)))
      a.column=sideLane(target.up,p.slot,sub(target.eye,target.aim))
  }
  const t=clamp((a.time+=dt)/a.duration)
  const {eye,forward,up}=sightline(a,target,t)
  p.pos=pose.deck?rendezvous(a,target,eye):a.town?.glide?calmView.glide(a.town,eye):a.town?arriveTown(a,eye):a.street?crossStreet(a.street,a,t):eye
  orient(p,forward,up)
  if(a.column){
    const h=dot(sub(eye,target.eye),target.up)
    const lane=along(target.eye,target.up,h)
    const stage=(a.time-a.duration)/ASIDE
    const width=1-smooth(stage)
    p.pos=mix(eye,along(lane,a.column,width),smooth((.003-h)/.0019))
    if(stage<1){
      // Rotate the guided sightline by the parallax of the berth offset.
      const ideal=sub(target.aim,eye),shifted=sub(target.aim,p.pos)
      const normal=cross(ideal,shifted),s=length(normal)
      if(s>1.e-16){
        const axis=mul(normal,1/s),angle=Math.atan2(s,dot(ideal,shifted))
        orient(p,spin(forward,axis,angle),spin(up,axis,angle))
      }
      return
    }
  }
  if(t===1&&(!a.street||a.street.index===a.street.path.length-1)){
    p.velocity=ZERO
    if(key==='climber'||tether.riding(key)){
      p.mode=key==='climber'?'cabin':'rail'
      a.attached=true
      a.deckUp=pose.up
      a.deckHeading=pose.heading
      if(a.berth){
        a.u=a.berth.u;a.v=a.berth.v;a.tag=a.berth.tag
        a.berth=null
      }
      return pose
    }else{
      p.mode=a.town?'habitat':'terminal'
      if(a.town?.site)p.landedSite=a.town.site
      if(a.town?.lane)p.townBerth={body:a.town.body,eye:a.town.eye}
      p.plan=p.terminal=p.town=null
    }
  }
}

function automatic(p,dt,others) {
  const a=p.plan
  if(a.castoff)return disembark(p,dt)
  if(a.yard)return leaveYard(p,dt)
  if(a.landing)return leaveLanding(p,dt)
  if(a.terminal||a.town)return approachTerminal(p,a.terminal,a.body,dt,a,others)
  if(a.transit){
    horizon.move(p,a,dt)
    if(travel&&a.back&&!p.plan)p.outer=false
    return
  }
  if(a.dock&&!a.path)return dockView(p,a,dt)
  if(a.habitat!=null&&!a.lift&&!a.path)return arrivePort(p,a,dt,others)
  if(p.mode==='descent')return a.storm?flyEye(p,a,dt):settle(p,dt)
  if(a.storm&&!a.path)return crossCrown(p,a,dt,others)
  if(a.lift){
    if(curve.enabled&&curved(p,a.lift))return
    if(rise(p,a.lift,dt)){
      navigate(p,a.body,a.low,a.ring,a.river,a.aurora,a.habitat,a.carrier)
      p.plan.land=a.land
      if(a.followAfter)p.plan.followAfter=a.followAfter
    }
    return
  }
  const {body,axis,radius,low}=a
  if (p.mode==='approach') {
    a.time+=dt
    const t=clamp(a.time/a.duration)
    const dist=t
    const path=a.path
    while (a.index<path.length-1 && path[a.index+1].at<=dist) a.index++
    const l=path[a.index], r=path[a.index+1]
    const k=r ? clamp((dist-l.at)/(r.at-l.at)) : 0
    p.pos=r ? mix(l.pos,r.pos,k) : l.pos
    const down=unit(sub(a.dock?.carrier?convoyHull.pos:body.pos,p.pos))
    const entry=smooth(a.time/Math.min(1.65,a.duration*.68))
    const {turn,yaw,pitch,roll}=a.aim
    const up=unit(tangent(r ? mix(l.up,r.up,k) : l.up,down),perpendicular(down))
    if(a.aim.horizon)faceHorizon(p,a.aim.horizon,mul(down,-1),up,t)
    else{
      orient(p,down,spin(up,down,roll*smooth(t)))
      if (entry<1) {
        const axis=unit(along(mul(p.up,yaw),p.right,pitch))
        orient(p,spin(down,axis,turn*(entry-1)),spin(p.up,axis,turn*(entry-1)))
      }
      if(a.giant&&t>.53){
        const {axis,tilt}=a.giant,turn=tilt*smooth((t-.53)/.47)
        orient(p,spin(p.forward,axis,turn),spin(p.up,axis,turn))
      }else if (a.skim && t>.53) steer(p,0,-(a.polar?Math.PI/2+a.polar.pitch:Math.atan2(1,.30))*smooth((t-.53)/.47),0)
    }
    if (a.course && t>.51) {
      const {axis,angleToCourse}=a.course
      const turn=angleToCourse*smooth((t-.51)/.49)
      orient(p,spin(p.forward,axis,turn),spin(p.up,axis,turn))
    }
    // On a midflight redirect preserve incoming velocity, then blend it
    // away while turning. Limit the displacement to the local free radius.
    // Camera aim follows the planned turn, independent of the short drift.
    if(a.carry&&a.time<.68){
      const u=a.time/.68,w=a.time*(1-u)**3*(1+3*u)
      const room=freeRadius(p.pos,p)
      if(room>0)p.pos=along(p.pos,a.carry,w*room/Math.hypot(room,w*length(a.carry)))
    }
    if (t===1) {
      if(body===horizon.gate){if(travel)p.outer=true;horizon.crossing(p);return}
      if(a.polar){detach(p);return}
      if(p.town){p.plan={body,town:p.town};return}
      if(p.terminal){p.plan={body,terminal:p.terminal,ticket:p.ticket};return}
      if(a.dock){a.time=0;a.path=null;return}
      // This local route ends on the real crown camera. The distant
      // arrival still follows the complete outer-to-inner reveal.
      if(a.storm&&!a.giant&&!a.aim.horizon||a.habitat!=null){
        a.time=0;a.duration=2.55;a.path=null
        return
      }
      p.mode=body===binary ? 'kestrel' : a.course ? 'ring' : low ? 'surface' : 'orbit'
      if(a.course)p.beltSide=a.course.side
      a.path=null
      if(a.land)descend(p,body,others,a.survey)
    }
  } else {
    if(detailed&&a.course)return ride(p,a,dt)
    const rate=body===binary ? .038 : a.course ? .021 : body.kind==='station' ? (low ? .115 : .065) : low ? .045 : .032
    // The flyby ends at rest. Acquire the ordinary orbit speed without
    // an immediate displacement of hundreds of kilometres per second.
    let elapsed=dt
    if(a.aim?.horizon&&(a.coast??0)<.72){
      const integral=x=>x>=1?x-.5:x*x*x*(1-.5*x)
      const from=a.coast??0
      a.coast=from+dt
      elapsed=.72*(integral(a.coast/.72)-integral(from/.72))
    }
    const angle=rate*elapsed
    a.normal=spin(a.normal,axis,angle)
    p.pos=along(body.pos,a.normal,radius)
    orient(p,spin(p.forward,axis,angle),spin(p.up,axis,angle))
    // At manual takeover use the orbit's instantaneous tangent velocity.
    // Its eased start is the derivative of the integral above. A camera
    // displacement can instead include a final approach or contact step.
    if(detailed&&body.descent&&(p.mode==='surface'||p.mode==='orbit')){
      const speed=a.aim?.horizon?smooth((a.coast??0)/.72):1
      a.orbitVelocity=mul(cross(axis,a.normal),radius*rate*speed)
    }
  }
}

function steer(p,yaw,pitch,roll) {
  if (yaw) orient(p,spin(p.forward,p.up,yaw),p.up)
  if (pitch) orient(p,spin(p.forward,p.right,pitch),spin(p.up,p.right,pitch))
  if (roll) orient(p,p.forward,spin(p.up,p.forward,roll))
}

// Rotate about the combined body-space angular velocity. A held diagonal
// turn follows the same arc independent of the number of simulation slices.
function turn(p,yaw,pitch,roll) {
  const radians=Math.hypot(yaw,pitch,roll)
  if (!radians) return
  const axis=mul(along(along(mul(p.up,yaw),p.right,pitch),p.forward,roll),1/radians)
  orient(p,spin(p.forward,axis,radians),spin(p.up,axis,radians))
}

// The terrain is continuous into the sub-centimetre range. Treating every
// grain of it as a new camera floor produces wheel-like impacts. Integrate
// only the altitude component of a critically damped suspension against a
// short forward footprint. Keep free flight for aim, thrust and takeoff.
function suspend(p,body,from,velocity,dt,skim,blocked){
  const origin=sub(from,body.pos),after=sub(p.pos,body.pos)
  const n=unit(after),up=unit(origin)
  const horizontal=tangent(p.velocity,n)
  const advance=Math.max(1.e-6,length(horizontal))
  const z=length(origin)-body.radius
  const next=length(after)-body.radius
  const v=dot(velocity,up)
  let here=0,h=ground(body,after);if(h>next){here=next-.0178;h=ground(body,after,here)}   // the land is over his head: he is in a hall, a cave or a covered way
  // A critically damped spring trails a steady slope by 2 / omega.
  // Compensate that delay during a level pass. Use the same three
  // samples and keep them local when boosting close to the terrain.
  const omega=11.5
  let horizon=Math.min(.215,4.e-6/advance)
  if(skim)horizon=Math.max(horizon,Math.min(2/omega,16.e-6/advance))
  const probe=t=>{
    const n=along(after,horizontal,t*horizon)
    if(body.id<2||body.id>4)return ground(body,n,here)
    const bed=here?surfaceHeight(body.id,...n,null,here):surfaceHeight(body.id,...n)
    const limit=z-eyeClearance+.026e-6+Math.min(.267e-6,advance*t*horizon*.659)
    if(rooms&&roomFloor(body.id,...n)!==null)return bed
    return Math.max(bed,Math.min(limit,outcropHeight(body,n,bed)))
  }
  const a=probe(.32),b=probe(.69),c=probe(1)
  let target=eyeClearance+Math.max(
    h+.15e-6,
    (h*.19+a*.27+b*.30+c*.24)+.305e-6,
    a+.14e-6,b+.065e-6,c-.09e-6)
  // Against a small ledge, lateral contact may already have removed
  // the velocity used by the forward suspension. Look briefly down the
  // intended track. Lift only to the actual lip and leave cliffs alone.
  if(skim&&blocked){
    const axis=tangent(skim,n)
    let rim=h
    for(const step of [.015,.071,.32,.82]){
      const r=along(after,axis,step*1.e-6)
      const rock=outcropHeight(body,r,h)
      rim=Math.max(rim,rock)
      if(rim>h+1.25e-6)break
    }
    if(rim>h&&rim<=h+1.25e-6)target=Math.max(target,rim+eyeClearance+.104e-6)
  }
  const gap=z-target
  const exp=Math.exp(-omega*dt)
  const change=v+omega*gap
  const y=target+(gap+change*dt)*exp
  if(y<=next)return
  const spring=(v-omega*dt*change)*exp
  p.pos=along(p.pos,n,y-next)
  p.velocity=along(horizontal,n,spring)
}

// Limit inbound speed by remaining clearance, including boosted long
// steps. Exponential braking composes over time steps and leaves the
// tangential flight and climb controls independent. A tangent ray never
// enters the protected shell. The final hull check handles steep slopes.
function brakeDive(p,body,from,dt,fast){
  const radial=sub(from,body.pos),move=sub(p.pos,from)
  let normal=unit(radial),sink=-dot(move,normal)
  if(sink<=0)return
  const solid=body.descent==='ground',gap=Math.max(0,solid?p.agl-eyeClearance:p.alt-stormFloor)      // over the clouds the storm floor holds him
  const fraction=-Math.expm1(-(fast?11.2:5.7)*dt)
  const floor=(fast?16e-6:3.7e-6)*dt
  let allowed=gap*fraction+floor
  // On a long tick the ground can be hundreds of metres higher at the
  // other end of the move. Resolve only the component closing against
  // that slope. A tangential pass or retreat never pays for a field probe.
  if(solid&&p.autoLevel!==false&&gap>6e-6&&gap<.048){
    const side=along(move,normal,sink),run=length(side)
    if(sink>.005*run&&run>Math.max(.4e-6,gap*.06)){
      const end=add(radial,move),base=length(radial)-body.radius-p.agl
      const rise=surfaceHeight(body.id,...end,null,length(end)-body.radius-.0178)-base
      if(rise>0){
        const slope=unit(along(normal,side,-rise/(run*run)))
        allowed*=dot(normal,slope)
        normal=slope
        sink=-dot(move,normal)
      }
    }
  }
  if(sink<=allowed*.84)return
  const closest=length(tangent(radial,unit(move)))
  const miss=closest-body.radius
  const engage=1-smooth((miss-.021)/.29)
  if(!engage)return
  const residual=.16*allowed
  const bound=allowed-residual*Math.exp(-Math.max(0,sink-.84*allowed)/residual)
  p.pos=along(p.pos,normal,(sink-bound)*engage)
  const rate=dot(p.velocity,normal)
  if(rate<0)p.velocity=along(p.velocity,normal,Math.max(0,-rate-bound/dt)*engage)
}

// An assisted turn lives in the local tangent frame. Transport the
// heading as the pilot moves, but never rotate the nose to face a preset
// direction. The two sides of the debris sheet share one vertical while
// crossing it. Flipping "up" at zero height prevents all crossings.
function guidance(p,dt,roll){
  if(roll)p.release=1.35
  else p.release=Math.max(0,(p.release||0)-dt)
  if(!detailed)return null
  const floor=p.passenger??(p.plan?.attached?p.plan:null)
  if(floor)return {normal:floor.deckUp,assist:p.autoLevel===false?0:1-smooth(p.release/.37)}
  // The elevator shares one line between two gravity wells. Follow its
  // axes through the midpoint instead of rolling over there or rotating
  // a parallel heading into the wire as the underlying planet curves.
  if(!p.plan&&tether.near(p)){
    p.cableSide??=p.near===2?-1:1
    return {normal:mul(tether.up,p.cableSide),assist:p.autoLevel===false?0:1-smooth(p.release/.37)}
  }
  p.cableSide=null
  let body=bodies[p.near],normal=null,w=0,frame=0,ring=0,axis
  if(body&&body.descent&&p.alt<1.38*body.radius){
    const reach=1.38-p.alt/body.radius
    w=smooth(reach/1.07)
    // Roll recovery may be gentle even when the frame needs to move
    // exactly with the local vertical. Leaving a fraction of each turn
    // behind converts sustained forward thrust into an outward spiral.
    frame=smooth(reach/.38)
    normal=unit(sub(p.pos,body.pos))
  }
  if(bodies[1].rings&&here(p,1)){
    const f=ringFrame(p.pos)
    ring=smooth((2.3-Math.abs(f.h))/1.66)*smooth(1-f.off/1.53)
    if(ring>0&&newSites.enabled)ring*=1-(newSites.calm(p.pos,bodies,id=>here(p,id))?.still??0)
    if(ring>0){
      p.beltSide??=Math.abs(f.h)>1e-7?(f.h<0?-1:1):(dot(p.up,ringPole)<0?-1:1)
      axis=mul(ringPole,p.beltSide)
      normal=normal?unit(mix(normal,axis,ring),axis):axis
      w=Math.max(w,ring)
    }else p.beltSide=null
  }
  if(!(w>0))return null
  const active=p.autoLevel===false?0:1-smooth(p.release/.37)
  return {normal,weight:w,assist:w*active,transport:(ring?w:frame)*active*(1-ring),body,ring}
}
function guideTurn(p,a,yaw,pitch){
  const n=a.normal
  // Rotate around gravity, then about the tangent heading. Looking up
  // cannot accidentally tuck the nose under the ship and invert the axes.
  if(yaw){
    const axis=unit(mix(p.up,n,a.assist),n)
    orient(p,spin(p.forward,axis,yaw),spin(p.up,axis,yaw))
  }
  if(pitch){
    const right=cross(n,p.forward)
    const flat=length(right)
    const side=flat<1e-5?p.right:mul(right,1/flat)
    const axis=unit(mix(p.right,side,a.assist*smooth(flat/.09)),side)
    const elevation=Math.asin(clamp(dot(n,p.forward),-1,1))
    const cap=Math.PI/2-.006
    const limited=clamp(pitch,Math.min(0,elevation-cap),Math.max(0,elevation+cap))
    const angle=pitch+(limited-pitch)*a.assist
    orient(p,spin(p.forward,axis,angle),spin(p.up,axis,angle))
  }
}
function level(p,a,dt){
  if(!a?.assist||p.following||(p.plan&&!p.plan.attached&&!['horizon','surface','orbit','ring','habitat'].includes(p.mode)))return
  const f=p.forward,n=a.normal
  const right=dot(p.right,n),up=dot(p.up,n)
  // The horizon is undefined at zenith and nadir. Reduce the torque
  // there so a straight dive cannot trigger a half-turn.
  const blend=a.assist*smooth((Math.hypot(right,up)-.035)/.19)
  if(blend<1e-9)return
  let error=Math.atan2(-right,up)
  if(Math.abs(error)>3.10&&p.recoverSign)error=Math.abs(error)*p.recoverSign
  else if(Math.abs(error)>.15)p.recoverSign=Math.sign(error)
  const max=2.15*dt*blend*(a.ease??1)
  const correction=clamp(error*-Math.expm1(-dt*6.35*blend),-max,max)
  if(Math.abs(correction)>1e-11)orient(p,f,spin(p.up,f,correction))
}
function transport(p,guide,start){
  if(!guide?.transport||!guide.body?.descent)return
  const {body}=guide
  const old=sub(start,body.pos),next=sub(p.pos,body.pos)
  const radial=unit(old),out=unit(next)
  const delta=cross(radial,out),s=length(delta)
  if(s<1.e-13)return
  const axis=mul(delta,1/s),chord=Math.atan2(s,dot(radial,out))
  // Integrate the commanded tangent distance as an arc. For a changing
  // radius, integrate 1/r along the radial step. Contact still sees the
  // entire move, and a radial thrust remains free to leave the frame.
  const change=dot(sub(next,old),radial)
  const radius=length(old),end=length(next),t=guide.transport
  const arc=change<=-radius?chord:s*end*(change?Math.log1p(change/radius)/change:1/radius)
  const angle=arc*t,turn=(arc-chord)*t,curve=(radius+change-end)*t
  p.pos=Math.abs(turn)<1.e-13?along(p.pos,out,curve):along(body.pos,spin(out,axis,turn),end+curve)
  orient(p,spin(p.forward,axis,angle),spin(p.up,axis,angle))
  p.velocity=spin(p.velocity,axis,angle)
}

// Full boost reaches 300 Mm/s in the compact system. The small offset
// from the HUD unit boundary prevents flapping on variable time steps.
// The AU map spans roughly a thousand times the distance. The separate
// Nadir passage keeps its existing cruise range along the entire route.
const manualLimit=compact?300:300000
const outerCruise=.057*length(horizon.nadir.pos)
function manual(p,dt,x,y,z,fast,guide) {
  const cloud=detailed&&p.near===1&&p.alt<.6
  // Inside the storm, the vertical controls follow local gravity even
  // when looking straight down the shaft. Forward remains camera-relative.
  const ring=detailed&&bodies[1].rings&&p.near===1?ringFrame(p.pos):null
  const calm=newSites.enabled?newSites.calm(p.pos,bodies,id=>here(p,id)):null
  if(ring&&calm)ring.weight*=1-calm.still
  const vertical=guide?.assist?unit(mix(p.up,guide.normal,guide.assist),guide.normal):
    cloud?unit(sub(p.pos,bodies[1].pos)):p.up
  const thrust=add(along(mul(p.right,x),vertical,y),mul(p.forward,z))
  const direction=unit(thrust,ZERO)
  // A corrective tap on a different axis starts with the same authority
  // as a tap from rest. Keep the throttle through held-camera turns
  // and diagonal steering. A deliberate reversal sheds the old thrust.
  const prior=p.thrustInput
  if(detailed&&p.autoLevel!==false&&prior&&prior[0]*x+prior[1]*y+prior[2]*z<=0)
    p.thrustTime=p.boostTime=0
  p.thrustInput=x||y||z?[x,y,z]:null
  let gap=p.alt
  if(bodies[1].rings&&here(p,1)) {
    const rel=sub(p.pos,bodies[1].pos)
    const plane=Math.abs(dot(rel,ringPole))
    const radius=length(tangent(rel,ringPole))
    const margin=Math.max(0,19-radius,radius-35,plane-.52)
    gap=Math.min(gap,.22+margin*1.6)
  }
  const terrain=!!bodies[p.near].descent
  // Leave the local response unchanged. Beyond it, increasing speed in
  // proportion to the growing distance would feed back without limit.
  const room=manualLimit/4.8-19
  const extra=travel&&!p.outer&&gap>32?room*Math.tanh(1.12*(gap-32)/room):0
  const cruise=Math.min(19+extra,.55+2.55*Math.max(0,gap))
  let speed=terrain?Math.min(cruise,FOOT+RISE*Math.max(0,p.agl)):cruise
  // Far from everything the way out ends softly, between 500 and 900 Mm from the nearest world. All other directions stay free.
  if(travel&&!p.outer&&gap>500){
    const out=dot(direction,unit(sub(p.pos,bodies[p.near].reference?binary.pos:bodies[p.near].pos)))
    speed*=1-smooth((gap-500)/400)*smooth(out/.3)
  }
  if(!reference&&detailed&&p.autoLevel!==false&&p.near===5&&gap>.36&&speed<15){
    // The local wheel is tiny on the scale of a wide flyby. Its closest
    // point along the commanded ray determines whether to slow down.
    const to=sub(meridianCentre,p.pos)
    const pass=length(along(to,direction,-Math.max(0,dot(to,direction))))
    speed=Math.max(speed,15*smooth((pass-.36)/1.4)*smooth((gap-.36)/.88))
  }
  if(cloud){
    const local=.00068+.78*Math.max(stormFloor,p.alt)
    speed=local+(speed-local)*smooth((p.alt-.16)/.44)
  }
  if(ring&&ring.off<.72){
    const limit=Math.hypot(40e-6,.98*ring.h)+1.6*ring.off
    speed=Math.min(speed,limit)
    if(length(p.velocity)>5*speed)p.velocity=mul(unit(p.velocity),5*speed)
  }
  if(currentSwarm&&here(p,5)){
    const r=sub(p.pos,binary.pos),d=length(r)
    if(d<5){
      // Only brake for a trajectory that actually enters the binary.
      // The former spherical speed limit could catch an unrelated home
      // departure and also let a booster step over the entire system.
      const closest=v=>{
        const q=dot(r,v)
        if(q>=0)return d
        return length(along(r,v,-q/Math.max(1e-28,dot(v,v))))
      }
      const lane=Math.min(closest(thrust),closest(p.velocity))
      const escape=smooth((lane-.029)/.017)
      if(escape<1){
        const gap=d<.084?swarmGap(p):.026
        const approach=Math.max(0,d-.031)
        const local=.000082+.56*Math.max(0,gap)+approach*(.65+2.25*smooth(approach/.11))
        speed=Math.min(speed,local+(speed-local)*escape)
        if(length(p.velocity)>5*speed)p.velocity=mul(unit(p.velocity),5*speed)
      }
    }
  }
  if(p.autoLevel===false||!detailed){
    if(detailed&&(p.near===1||p.near===0||district(p.near)))speed=localSpeed(p,speed)
    if(!reference&&p.near===5&&p.alt<.36)speed=stationSpeed(p,speed)
    if(tether.enabled)speed=tether.limit(p,speed)
  }
  if(detailed&&(!travel||p.outer))speed=Math.min(horizon.speed(p,speed),outerCruise)
  // Apply the same ceiling to any momentum already in flight at handoff.
  const ceiling=travel&&!p.outer?(gap>20?Math.min(manualLimit,5*speed):manualLimit):4.8*outerCruise
  if(length(p.velocity)>ceiling)p.velocity=mul(unit(p.velocity),ceiling)
  if(calm){
    speed=Math.min(speed,calm.speed)
    if(length(p.velocity)>8*speed)p.velocity=mul(unit(p.velocity),8*speed)
  }
  if(ease.enabled)speed=Math.min(speed,ease.limit(p.pos,bodies,direction,fast,id=>here(p,id),speed,y!==0))
  if(ringPace.enabled)speed=Math.min(speed,ringPace.limit(p,direction))
  if(deckPace){if(terrain&&!p.outer)speed=paceOver(p,speed,fast,dt);else{paced.delete(p);floors.delete(p)}}
  let {target,rate}=detailed?drive(p,bodies,direction,speed,fast,y<0,dt):
    {target:mul(direction,speed*(fast?4.8:1)),rate:x||y||z?6.2:10}
  // A slow guided pass can have very high local cruise authority.
  // Grow the new thrust continuously from the measured running speed.
  // Preserve deliberate braking, collision steering and a free release.
  const start=p.takeover
  if(start){
    const v=length(target),initial=Math.max(2e-6,1.3*start.v)
    if(v>initial&&dot(target,direction)>.999*v){
      const blend=smooth((start.age+.5*dt)/.145)
      target=mul(target,(initial/v)**(1-blend))
    }
    p.takeover=start.age+dt>=.145?null:{...start,age:start.age+dt}
  }
  if(x||y||z){
    p.thrustTime+=dt
    if(fast)p.boostTime+=dt
  }
  if(terrain&&p.agl<.06&&length(p.velocity)>8*speed)p.velocity=mul(unit(p.velocity),8*speed)
  const before=p.pos,incoming=p.velocity
  const vehicles=detailed&&approachVehicles(p,target,dt,fast)
  accelerate(p,vehicles?.target??target,rate,dt,detailed&&p.autoLevel!==false&&direction)
  transport(p,guide,before)
  if(terrain)
    brakeDive(p,bodies[p.near],before,dt,fast)
  if(ring?.weight>0){
    // Flight controls stay relative to the moving particles in a low pass.
    const delta=ring.weight*ringRate(ring.r)*dt
    const center=bodies[1].pos
    p.pos=add(center,spin(sub(p.pos,center),ringPole,delta))
    orient(p,spin(p.forward,ringPole,delta),spin(p.up,ringPole,delta))
  }
  const intended=p.pos
  if(terrain&&p.near>=2&&p.near<=4&&p.agl<.0008&&!(rooms&&roomAt(p.near,sub(p.pos,bodies[p.near].pos))))slideOutcrops(p,before,bodies[p.near],dt)
  if(terrain&&!cloud&&p.agl<.000005&&bodies[p.near].descent==='ground'&&
      (x||y||z||p.velocity!==ZERO)){
    const skim=guide?.assist>.99&&!y&&(x||z)&&Math.abs(dot(guide.normal,direction))<.08
    suspend(p,bodies[p.near],before,incoming,dt,skim?direction:null,intended!==p.pos)
  }
  // slideTrunks bounds the tallest leaders and the complete movement step.
  if(terrain&&p.near===0)slideTrunks(p,before,bodies[0].pos,dt)
  // Sub-metre velocity accumulated over many ticks is real movement
  // beside a hull. Only discard sub-millimetre residual drift.
  if (length(p.velocity)<(detailed?1e-9:1e-6)) p.velocity=ZERO
  return vehicles?.field
}

// Take manual control at the velocity of the last visible flight step.
// Bound the coasting distance to a fraction of the open room. The
// normal throttle, approach assistance and collision checks still run.
const softTake=process.env.PERI_CIV_SOFT_TAKE==='1',SOFT=1.6   // seconds until the trip's clock stands still; with "back" held sooner
// The pilot takes over: the trip itself goes on as a companion nobody sees. True: nothing else has to be done about his speed.
function carryOn(p){
  const a=p.plan
  if(!softTake||!a?.body?.descent||!(p.speed>0)||p.passenger||p.platform||p.ride||p.outer||p.following||
    a.lift?.street||a.lift?.blocked||a.lift?.passage||a.lift?.siteExit||a.habitat!=null||
    a.fleet||p.fleetOrder||a.attached||p.terminal||a.terminal||a.ingress||a.castoff||a.landing||a.transit||a.yard)return false
  p.glide={trip:{...p,keys:new Set(),pressed:new Set(),order:null,dx:0,dy:0,lookLeft:0,glide:null,takeover:null,speed:p.speed/(p.calm?.k>0?p.calm.k:1)},age:0,back:0,
    // A guided view (calm.mjs) also has a slower clock and its own turning. Both go on from where they are.
    clock:p.calm?.k>0?p.calm.k:1,turn:p.calm?.f?[...p.calm.w]:null,sector:p.sector,
    speed:p.speed/(p.calm?.k>0?p.calm.k:1),first:p.speed/(p.calm?.k>0?p.calm.k:1)}
  p.velocity=ZERO;p.takeover={v:0,age:0};p.calm=null
  return true
}
// Whoever flies a new order, rides, walks or follows has no companion any more; nor has one who was away for a second (restart, another server).
const alone=p=>!!(p.plan||p.order||p.ride||p.passenger||p.platform||p.following||p.outer||p.mode!=='manual')
// One step of the companion on its slowing clock. Returns how far that carries the pilot, in the pilot's own frame.
function glideOn(p,dt,others,time,z){
  const c=p.glide,q=c.trip;c.at=time
  c.back=clamp(c.back+(z<0?dt:-dt)/.25)
  const pace=1+.9*smooth(c.back),w=1-smooth((c.age+.5*dt*pace)/SOFT);c.age+=dt*pace
  if(c.age>=SOFT||w<1e-5){p.glide=null;return null}
  // Lower than the trip would be: it carries him only as far as his own height allows. So he nears the ground no faster, in proportion, than the trip does.
  const low=q.agl>0?clamp(p.agl/q.agl):1,sector=q.sector
  let was={pos:q.pos,forward:q.forward,up:q.up}
  // The trip may still be gathering speed. He wanted to stop: its gathering dies away within .4 s instead of breaking off, and before twice the speed he took over at.
  const v=Math.max(1e-15,q.speed),dies=(1-smooth(c.age/.4))*clamp(2-c.speed/c.first)
  fly(q,dt*w*c.clock*Math.min(1,c.speed/v),others.filter(o=>o!==p),time)
  if(q.speed>v)c.speed=Math.min(2*c.first,c.speed*(q.speed/v)**dies)
  let now=q
  if(sector!==p.sector)was=cameraSpace(bodies,p.sector,time-dt*(p.clockPace??1)).peer(was,sector)
  if(q.sector!==p.sector)now=cameraSpace(bodies,p.sector,time).peer({pos:q.pos,forward:q.forward,up:q.up},q.sector)
  if(!q.plan)p.glide=null
  if(c.sector!==p.sector){c.turn&&=ZERO;c.sector=p.sector}
  const axis=c.turn??cross(was.forward,now.forward),s=length(axis)
  if(s>1e-12){const n=mul(axis,1/s),a=c.turn?s*dt*w:Math.atan2(s,dot(was.forward,now.forward));orient(p,spin(p.forward,n,a),spin(p.up,n,a))}
  return mul(sub(now.pos,was.pos),low)
}
function releaseFlight(p,thrust=false){
  const a=p.plan
  if(!a?.body?.descent||!p.shutter||!(p.speed>0)||p.passenger||p.platform||p.ride||
    a.lift?.street||a.lift?.blocked||a.lift?.passage||a.lift?.siteExit||a.habitat!=null||
    a.fleet||p.fleetOrder||a.attached||p.terminal||a.terminal||a.ingress||a.castoff||
    a.landing||a.transit||a.yard||a.orbitVelocity||a.course?.velocity||p.following)return
  let v=mul(p.shutter,1e-6)
  if(p.near===1&&bodies[1].rings){
    const ring=ringFrame(p.pos)
    if(ring.weight)v=along(v,cross(ringPole,ring.origin),-ringRate(ring.r)*ring.weight)
  }
  const berth=a.town??p.town
  let free=p.agl-(p.near===1?stormFloor:p.near===5?.5*shipGap:eyeClearance)
  if(berth?.eye&&here(p,berth.body))free=Math.min(free,length(sub(berth.eye,p.pos)))
  const speed=length(v)
  if(!(speed>0&&free>0)){p.velocity=ZERO;return}
  // A launch or a high tangent pass does not close on the floor. Retain
  // more of its speed than on a dive. Hold back the final inward motion.
  const body=bodies[p.near],n=unit(sub(p.pos,body.pos)),radial=dot(v,n)/speed
  const clear=body.descent==='ground'?smooth((free-.018)/.05):0
  const open=Math.max(clear*smooth((radial+.7)/.6),smooth((radial-.05)/.75))
  const rate=p.autoLevel===false?1.4:2.4+.98*open
  p.velocity=mul(v,Math.min(1,rate*free/speed))
  if(thrust)p.takeover={v:length(p.velocity),age:0}
}

function detach(p) {
  p.terminal=p.ticket=null
  p.town=null
  p.following=p.escort=p.plan=null
  p.mode='manual'
}

function join(p,id,others) {
  let leader=others.find(q=>q.id===id)
  if (!leader) return
  const visited=new Set([p.id])
  while(leader) {
    if (visited.has(leader.id)) return
    visited.add(leader.id)
    if (!leader.following) break
    leader=others.find(q=>q.id===leader.following) || (p.id===leader.following ? p : null)
  }
  const q=others.find(o=>o.id===id)
  if(travel&&p.sector!==q.sector){
    const lift=takeoff(p),body=bodies[q.near]
    if(lift){p.plan={body,lift};p.following=p.escort=null;p.mode='approach';p.velocity=ZERO}
    else navigate(p,body,false,false)
    p.plan.followAfter=id
    return
  }
  let slot=0
  while(others.some(q=>q.following===id && q.escort?.slot===slot)) slot++
  const urban=detailed&&sameStreet(p,q)
  p.escort={slot,lift:urban?null:takeoff(p),speed:0,urban}
  p.following=id
  p.plan=null
  p.mode='rendezvous'
  p.velocity=ZERO
}

// Keep formation behind and beside the leader. On a low pass the camera
// stays above the leader's tangent plane to preserve line of sight.
function escortGoal(leader,slot) {
  if(detailed&&inPort(leader.pos))return escortBerth(leader,slot)
  const flank=slot%2?-1:1,row=slot>>1
  let offset=along(mul(leader.forward,-(39+31*row)*1e-6),leader.right,flank*(15+row*6)*1e-6)
  offset=along(offset,leader.up,(8+(row%3)*3)*1e-6)
  const body=bodies[leader.near]
  if(body?.descent&&leader.agl<.0004){
    const n=unit(sub(leader.pos,body.pos))
    const forward=unit(tangent(leader.forward,n),perpendicular(n))
    const right=cross(n,forward)
    offset=along(along(mul(right,flank*(15+row*6)*1e-6),forward,-(39+31*row)*1e-6),n,12e-6)
  }
  return add(leader.pos,offset)
}

function escort(p,dt,others) {
  const leader=others.find(q=>q.id===p.following)
  if (!leader) return detach(p)
  const seat=p.escort
  if(detailed&&sameStreet(p,leader)){
    seat.urban=true
    seat.lift=null
    followStreet(p,leader,seat,others,dt)
    return faceLeader(p,leader,seat,dt)
  }
  if(seat.urban){
    seat.urban=false;seat.street=seat.previous=null
    seat.pace=seat.speed=0
    seat.lift=takeoff(p)
    p.mode='rendezvous'
  }
  if(seat.lift){
    if(rise(p,seat.lift,dt))seat.lift=null
    return
  }
  const goal=escortGoal(leader,seat.slot)
  const d=length(sub(goal,p.pos))
  if (d>5 && p.mode==='formation') p.mode='rendezvous'
  if (p.mode==='rendezvous') {
    // Replan against the current position. This also handles a leader who
    // has just reset, changed course or flown behind a planet.
    const path=[p.pos,goal]
    for (const b of bodies) {
      if(!here(p,b.id))continue
      for (let i=1;i<path.length;) {
        const arc=avoid(path[i-1],path[i],b,.24*b.radius)
        path.splice(i,1,...arc)
        i+=arc.length
      }
    }
    // Close large gaps with bounded acceleration. Reevaluate the braking
    // distance using the leader's speed, even when it turns around.
    const cruise=Math.min(90,Math.max(.000065,d*3.1+leader.speed*1.12))
    const brake=leader.speed+Math.sqrt(150*d)
    const next=Math.min(cruise,brake,seat.speed+dt*110)
    let remaining=dt*(seat.speed+next)*.5
    seat.speed=next
    for (let i=1;i<path.length;i++) {
      const dist=length(sub(path[i],p.pos))
      if (remaining<dist) {
        p.pos=mix(p.pos,path[i],remaining/dist)
        break
      }
      p.pos=path[i]
      remaining-=dist
    }
    if (length(sub(goal,p.pos))<45e-6) p.mode='formation'
  } else {
    const motion=seat.last ? sub(leader.pos,seat.last) : ZERO
    p.pos=mix(add(p.pos,motion),goal,1-Math.exp(-dt*8))
  }
  faceLeader(p,leader,seat,dt)
}
function faceLeader(p,leader,seat,dt){
  seat.last=leader.pos
  const aim=unit(sub(leader.pos,p.pos))
  const target=seat.urban?aim:unit(along(aim,leader.right,seat.slot%2 ? -.19 : .19))
  const pole=unit(cross(p.forward,target),p.up)
  const ramp=seat.urban?smooth((seat.pan=(seat.pan??0)+dt)/.28):1
  const swing=ramp*Math.min((seat.urban?2.36:2.6)*dt,angle(p.forward,target)*(1-Math.exp(-dt*12)))
  orient(p,spin(p.forward,pole,swing),spin(p.up,pole,swing))
  if(seat.urban&&p.autoLevel!==false)return
  const error=Math.atan2(dot(cross(p.up,leader.up),p.forward),dot(p.up,leader.up))
  steer(p,0,0,clamp(error*(1-Math.exp(-dt*6)),-dt*1.8,dt*1.8))
}

function clear(p,pos,r,from,velocity) {
  // A fast boost can traverse a ship in a single simulation step. Project
  // the remainder of an incoming segment onto its first contact plane.
  if (from && velocity) {
    const start=sub(from,pos), towards=dot(start,velocity)
    if (towards<0) {
      const speed2=dot(velocity,velocity)
      const disc=towards*towards-speed2*(dot(start,start)-r*r)
      if (disc>0) {
        const t=Math.max(0,(-towards-Math.sqrt(disc))/speed2)
        if (t<=1) {
          const hit=along(from,velocity,t)
          const normal=unit(sub(hit,pos),p.right)
          p.pos=along(hit,tangent(velocity,normal),1-t)
          p.velocity=tangent(p.velocity,normal)
        }
      }
    }
  }
  const delta=sub(p.pos,pos)
  if (dot(delta,delta)>=r*r) return
  const n=unit(delta,p.right)
  p.pos=along(pos,n,r)
  if (dot(n,p.velocity)<0) p.velocity=tangent(p.velocity,n)
}

// The endpoint sphere cannot see a crest between two exposed low
// points. Traverse the chord in time order. Narrow intervals at grade
// use the physical terrain, river and fractured rock contact function.
// The search is independent of the camera cone and rendering distance.
// From a room under the ground a step never leads into the rock beside or above it
function keepRoom(p,old){
  const b=bodies[p.near];if(p.pos===old||b?.descent!=='ground')return
  const rel=sub(p.pos,b.pos);if(roomAt(b.id,rel)||!roomAt(b.id,sub(old,b.pos)))return
  const h=length(rel)-b.radius
  if(h>=landHeight(b.id,rel[0],rel[1],rel[2],null,0)+eyeClearance)return
  // Along the rock as far as that stays in the room: under the crown level or a little down, beside a wall up or down; else he stays where he was
  const step=sub(p.pos,old),up=unit(rel),rise=dot(step,up),flat=along(step,up,-rise),run=length(flat),speed=p.velocity
  const ways=[[flat,tangent(speed,up)],[along(flat,up,-.1*run),tangent(speed,up)],[mul(up,rise),mul(up,dot(speed,up))]]
  const way=ways.find(w=>length(w[0])>1e-12&&roomAt(b.id,sub(add(old,w[0]),b.pos)))
  p.pos=way?add(old,way[0]):old;p.velocity=way?way[1]:ZERO
}
function sweepGround(p,from,b,planned){
  if(p.pos===from||p.agl<1.6e-6)return
  const motion=sub(p.pos,from),span=length(motion)
  // Repeated low-speed corrections can add up to a real movement.
  // Retain every step down to the same 0.1 µm floor as the rock cast.
  if(span<1e-13||span<p.agl*.38&&(b.id===0||p.agl>.001))return
  const base=sub(from,b.pos)
  // The planet is bounded by the 17,800 m terrain clamp plus the
  // outermost fractured columns. Reject an entire high flyby at once.
  const nearest=clamp(-dot(base,motion)/(span*span))
  if(length(along(base,motion,nearest))>b.radius+.0198)return
  const end=sub(p.pos,b.pos)
  const altitude=length(end)-b.radius
  const last=altitude-ground(b,end,altitude-.0178)
  const obstruction=rooms&&roomAt(b.id,end)?1:outcropSweep(b,base,motion,Math.min(p.agl,last)*1e6)
  const column=(t,exact=false)=>{
    const r=along(base,motion,t),h=length(r)-b.radius
    return h-(exact?ground(b,r,h-.0178):surfaceHeight(b.id,...r,null,h-.0178))
  }
  // The bed changes continuously along the chord. Split according to
  // the smaller of the two known clearances and look near-side first.
  // The clipped outcrop solve above handles the separate hard edges.
  const limit=1.33e-6
  let a=0,stop=1
  const blocked=(lo,hi,left,right,depth)=>{
    const size=(hi-lo)*span
    const clearance=Math.min(left,right)
    let spacing=Math.max(.55e-6,.89*clearance)
    // At low clearance a rounded summit can lie between two supported
    // poses. Tighten the bed probes as the remaining eye margin shrinks.
    // The projected rock cast independently covers sharp discontinuities.
    if(b.id>=2)spacing=Math.min(spacing,Math.max(.075e-6,1.65*(clearance-limit)))
    if(depth===0||size<spacing){
      if(right>=limit)return false
      a=lo;stop=hi
      return true
    }
    const mid=(lo+hi)*.5,gap=column(mid)
    if(blocked(lo,mid,left,gap,depth-1))return true
    return blocked(mid,hi,gap,right,depth-1)
  }
  const bedHit=blocked(0,1,p.agl,last,b.id>=2?7:6)
  if(!bedHit&&obstruction>=1)return
  // On a smooth crest, follow a short rise instead of losing an entire
  // frame of forward motion to a few centimetres of suspension travel.
  // Keep the hard clip for explicit vertical thrust and all rock hits.
  if(b.id>=2&&bedHit&&obstruction>=1&&span<25.e-6&&p.mode==='manual'&&
      p.autoLevel!==false&&!p.release&&p.thrustInput?.[1]===0&&
      Math.abs(dot(p.forward,unit(base)))<.27&&Math.min(p.agl,last)>1.84e-6){
    const parts=Math.ceil(span/.16e-6)
    const demand=t=>(limit+.034e-6-column(t))/t
    const cap=Math.min(.31e-6,.13*span)
    let lift=demand(stop)
    for(let i=1;i<parts&&lift<cap;i++)lift=Math.max(lift,demand(i/parts))
    if(lift>0&&lift<cap){
      const raised=along(p.pos,unit(end),lift)
      if(outcropSweep(b,base,sub(raised,from),Math.min(p.agl,last)*1e6)>=1){
        p.pos=raised
        return
      }
    }
  }
  if(obstruction<stop){
    if(a>=obstruction)a=0
    stop=obstruction
  }
  // Refine from the safe side, preserving a hard standing clearance
  // and a short allowance for the running suspension.
  for(let i=0;i<10&&span*(stop-a)>.002e-6;i++){
    const t=(a+stop)*.5,h=column(t,true)
    if(h<eyeClearance)stop=t
    else a=t
  }
  // Keep the eye away from a vertical face. A supporting column alone
  // can leave the lens a millimetre from the edge of an overhang. Use
  // the actual impact position to infer the normal, then leave room for
  // a 24 cm forward hull. Never push the pilot behind the starting point.
  const impact=along(base,motion,a)
  if(obstruction<1)a=Math.max(0,a-.24e-6/span)
  const before=column(a,true)
  const rel=along(base,motion,a),up=unit(rel)
  // A wall consumes forward travel. If the forward hull already
  // touches it, the pilot can still climb along the exterior face.
  let lift=eyeClearance-before
  if(obstruction<1&&p.mode==='manual'){
    // The endpoint may have been projected on top of a tall rock.
    // Retain only the rise already commanded before that projection.
    const climb=Math.min(dot(motion,up),dot(sub(planned,from),up))
    lift=Math.max(lift,(1-a)*climb)
  }
  p.pos=along(from,motion,a)
  if(lift>0)p.pos=along(p.pos,up,lift)
  const side=unit(tangent(motion,up),p.forward)
  const across=cross(up,side)
  const eps=Math.min(.09e-6,.04*span)
  const sample=(n,k)=>ground(b,along(impact,n,k),altitude-.0178)
  const rise=Math.max(eps*.23,sample(side,eps)-sample(side,-eps))
  const bank=sample(across,eps)-sample(across,-eps)
  const contact=unit(along(along(mul(up,2*eps),side,-rise),across,-bank))
  const rate=dot(p.velocity,contact)
  if(rate<0)p.velocity=along(p.velocity,contact,-rate)
}

// Whoever is carried up a slope by the ground goes no faster than he wants to: the whole step counts, the climb included.
// Without this a walk against a steep face lifted the eye by a metre in one step.
function climbPace(p,from,b,want){
  if(p.agl>4e-6||length(sub(p.pos,from))<=want+.02e-6)return
  const a=sub(from,b.pos),move=sub(p.pos,from),height=length(a)
  if(length(sub(p.pos,b.pos))<=height)return
  const at=t=>{
    const q=along(a,move,t),h=length(q),floor=b.radius+ground(b,q,h-b.radius-.0178)+eyeClearance
    return add(b.pos,h<floor?mul(q,floor/h):q)
  }
  let lo=0,hi=1,best=from
  for(let i=0;i<7;i++){
    const t=(lo+hi)/2,q=at(t)
    if(length(sub(q,from))<=want+.02e-6){lo=t;best=q}else hi=t
  }
  p.pos=best
}

// Only the terrain floor is authoritative here. The cave atlas adds
// walls above that floor, so a valid traveller below a roof stays put.
function restoreSupport(p){
  const b=bodies[p.near]
  if(b?.descent!=='ground'||!here(p,b.id))return false
  const rel=sub(p.pos,b.pos),alt=length(rel)-b.radius
  if(alt>.0198)return false
  const floor=ground(b,rel,alt-.0178)+eyeClearance
  if(alt+1e-12>=floor)return false
  clear(p,b.pos,b.radius+floor)
  return true
}

// An occupied arrival marker is a fixed offset above an assigned street.
// Re-evaluate the original column without using the nearest city as a
// substitute. Retired addresses release to ordinary terrain support.
function restoreTown(p){
  const approach=p.plan?.town,seat=p.townBerth
  const visit=approach??p.town
  const current=old=>{
    if(old.site)return old
    const b=bodies[old.body],axis=unit(sub(old.eye,b.pos))
    const row=sameTown(b,axis)
    return row?townVisit(row,unit(sub(row.eye,b.pos)),p.slot):null
  }
  if(visit){
    const target=current(visit)
    if(!target){
      if(approach)detach(p)
      p.town=null
      if(approach&&Math.floor(p.outfit?.[0])===2)p.outfit=null
    }else if(length(sub(target.eye,visit.eye))>1.e-12){
      p.town=target
      if(approach){
        const a=p.plan
        a.town=target
        if(a.start){
          const {eye}=sightline(a,target,clamp(a.time/a.duration))
          p.pos=arriveTown(a,eye)
          instruments(p,p.instrumentTime)
        }
      }
    }
  }
  if(!seat||seat.body!==p.near||p.outer||p.ride||p.passenger||p.platform||!here(p,seat.body))return
  const lift=p.plan?.lift??p.escort?.lift
  if(lift){
    // After leaving the roof, the launch origin remains in the radial
    // profile even when the pilot is already beyond the 28 m court.
    if(lift.body.id!==seat.body||lift.street||lift.passage||lift.blocked)return
    const origin=along(lift.body.pos,lift.normal,lift.radius+lift.start)
    if(length(sub(origin,seat.eye))>28.e-6)return
  }else if(p.plan||!townVisitor(p))return
  const target=current(seat)
  if(!target){
    p.townBerth=null
    if(p.mode==='habitat')p.mode='manual'
    if(Math.floor(p.outfit?.[0])===2)p.outfit=null
    return
  }
  if(length(sub(target.eye,seat.eye))<1.e-12)return
  // Rebind an assigned berth exactly. A pilot who has moved away is
  // free, and the same physical check below decides whether to move.
  const assigned=!lift&&length(sub(p.pos,seat.eye))<=1.e-10
  p.townBerth=assigned||lift?{body:seat.body,eye:target.eye}:null
  if(assigned)p.pos=target.eye
}

// A vertical cast can miss a wall. Check each contact across its
// own normal so an unobstructed eye resting on the face stays put.
function crossesFace(body,eye){
  const hit={needNormal:true},crossing={}
  for(const axis of [X,Y,Z])for(const sign of [-1,1]){
    if(clearDistrict(body,eye,along(eye,axis,sign*1.e-9),hit)||hit.fraction>1.e-6)continue
    // Cross 12 µm to each side, matching the ordinary street slide.
    // The midpoint permits the native solver's 2 µm tolerance.
    const a=along(eye,hit.normal,12.e-12),b=along(eye,hit.normal,-12.e-12)
    if(!clearDistrict(body,a,b,crossing)&&crossing.fraction<.4)return true
  }
  return false
}

// At a deck edge the native contact can report the adjoining wall's
// horizontal normal even on a flat face. Preserve this tangency if a
// 3 µm move in either vertical direction clears the entire eye.
function occupiedEye(id,eye){
  if(!crossesFace(id,eye))return false
  const up=unit(sub(eye,bodies[id].pos))
  return crossesFace(id,along(eye,up,3.e-12))&&crossesFace(id,along(eye,up,-3.e-12))
}

// An older stand may have left a saved pilot inside a current bole.
// Reject the move if its fitted eye would enter a wall or a hollow.
function restoreBole(p,body,occupied){
  const radius=length(sub(p.pos,body.pos))
  const pos=restoreTreeEye(p,body.pos,eye=>{
    const v=sub(eye,body.pos),r=length(v)
    let minimum=body.radius+ground(body,v,r-body.radius-.0178)+eyeClearance
    if(occupied)minimum=Math.max(minimum,radius)
    if(r<minimum)eye=along(body.pos,unit(v),minimum+1.e-10)
    if(!clearDistrict(body.id,p.pos,eye,{})||occupiedEye(body.id,eye))return null
    if(occupied)for(const peer of occupied){
      if(peer.sector===p.sector&&peer.outer===p.outer&&length(sub(eye,peer.pos))<spacing)return null
    }
    return eye
  })
  if(!pos)return false
  p.pos=pos
  const lift=p.plan?.lift??p.escort?.lift
  if(lift?.body?.id===body.id&&!lift.street&&!lift.passage&&!lift.blocked){
    // A lateral correction changes the radial used on the next launch step.
    lift.normal=unit(sub(pos,body.pos))
    lift.radius+=length(sub(pos,body.pos))-radius
  }
  return true
}

// Reconcile the saved observer before the first exposure. Only an actual
// support owns its passenger's height. Clothing and prior camera mode are
// independent of whether the current eye is clear in this world.
export function restoreIceContact(p){
  // The held first exposure after reclaiming a seat skips simulation.
  // Discard any earlier movement until its first real tick.
  siteLegs.delete(p)
  if(!detailed)return
  if(rides.wake(p)||p.ride||p.passenger||p.platform||p.plan?.attached||p.plan?.ingress?.supported)return
  if(p.townBerth||p.plan?.town||p.town)restoreTown(p)
  const id=p.near
  if(!(id===0||id===2||id===3||id===4)||!here(p,id)||p.outer)return
  const body=bodies[id],rel=sub(p.pos,body.pos),alt=length(rel)-body.radius
  if(alt>=1.7)return
  const bed=ground(body,rel,alt-.0178),floor=bed+eyeClearance
  const raised=alt+1.e-12<floor||alt<.039&&occupiedEye(id,p.pos)
  if(raised){
    restoreHeight(p,body,alt,Math.max(alt,floor))
  }
  const moved=id===0&&alt-bed<72.e-6&&restoreBole(p,body)
  if(!raised&&!moved&&Math.abs(alt-bed-p.agl)<=1.e-12)return
  instruments(p,p.instrumentTime)
}

// Only the two ports on this axis had elevated municipal streets.
// The invisible transfer path is no longer a valid departure surface.
function releaseMunicipal(p){
  const id=p.near,flag=id===0?16:id===2?32:0
  if(!(retired&flag)||p.outer||p.passenger||p.platform||p.ride)return false
  const [x,y,z]=tether.toLocal(p.pos)
  // Same exclusion ball as the paired capital chart. The smaller
  // towns outside it and all installed site endpoints retain their plans.
  if(Math.hypot(x,y-(id===2?tether.span:0),z)>=128000)return false
  let freed=false
  for(const a of [p.plan,p.escort]){
    if(a?.lift?.body?.id!==id||!a.lift.street?.municipal)continue
    a.lift=takeoff(p)
    freed=true
  }
  if(p.landedSite||p.plan?.town?.site||p.town?.site||p.townBerth||
     p.plan?.terminal||p.terminal||p.ticket||p.plan?.ingress||p.plan?.attached)return freed
  const walking=Math.floor(p.outfit?.[0])===2
  // On completion the approach removes its key and keeps only 'terminal'.
  if(!freed&&(p.mode==='terminal'||p.plan?.street||p.plan?.cityEye)){
    detach(p)
    p.velocity=ZERO
    p.speed=p.dx=p.dy=p.lookLeft=0
    freed=true
  }
  if(walking)p.outfit=null
  return freed||walking
}

// Move only along this observer's radial. Intersect the actual district
// from outside so the new eye cannot finish inside a second roof.
function restoreHeight(p,body,alt,height){
  const n=unit(sub(p.pos,body.pos)),top=.041,hit={}
  const sky=along(body.pos,n,body.radius+top)
  const aim=along(body.pos,n,body.radius+height)
  if(height<top&&!clearDistrict(body.id,sky,aim,hit))
    height+=(top-height)*(1-hit.fraction)+.02e-6
  if(body.id===0&&height<.03)
    height+=caveRise(along(body.pos,n,body.radius+height),body,n)
  clear(p,body.pos,body.radius+height)
  const lift=p.plan?.lift??p.escort?.lift
  if(lift?.body?.id===body.id&&!lift.street&&!lift.passage&&!lift.blocked)
    lift.radius+=height-alt
}

// Two former addresses can land on the same roof. Reserve unchanged
// eyes first, then recover the rest in seat order before any are visible.
// A request can still be inside a pending exit and reach p.order many
// seconds after the checkpoint was restored. Keep the existing exit path
// and release to manual only once its own last move has completed.
function restoredOrder(o){
  if(!o)return o
  if(reference&&(o.dest===5||o.carrier))return null
  if(((retired&1)&&o.town&&!o.site)||((retired&2)&&o.fleet)||((retired&4)&&o.habitat!=null))return null
  if(tether.retired?.(o.terminal)||tether.retired?.(o.ticket?.terminal)){
    const key=o.terminal??o.ticket?.terminal
    if(!(retired&16)||!['estuary','gantry','flyover','quaywall','skyrail','skywalk','avenue','platform'].includes(key))return null
    const site=newSites.find('ocean-capital')
    return site?{dest:site.body,low:true,town:true,site}:null
  }
  if(o.site?.id==='ocean-capital'&&!newSites.find('ocean-capital'))return tether.request('estuary')
  return o
}
function releaseRetiredTransit(p){
  if(!(retired&112))return
  const lost=o=>tether.retired(o?.terminal)||tether.retired(o?.ticket?.terminal)
  if(lost(p.order))p.order=restoredOrder(p.order)
  const inactive=tether.lineOnly||(retired&(p.near===2?32:16))
  const drop=lost(p)||lost(p.plan)||lost(p.passenger)||
    (inactive&&(p.platform||p.passenger||p.plan?.attached||p.plan?.ingress))||
    (tether.lineOnly&&(p.plan?.landing||p.mode==='rail'||p.mode==='cabin'))
  if(!drop)return
  // Keep the free eye and gaze at the last support. A newer non-transit
  // destination survives, including an order held for the opening door.
  p.order??=restoredOrder(p.plan?.landing?.order)??null
  p.passenger=p.platform=null
  if(p.foot?.[0]<0)p.foot=null
  detach(p)
  p.velocity=ZERO
  p.speed=p.dx=p.dy=p.lookLeft=0
  if(p.forward&&p.pos)transitSuit(p,p.pos,0)
}
function restoreQueuedFlight(p){
  releaseRetiredTransit(p)
  const a=p.plan
  if(a?.transit&&a.resume)a.resume=restoredOrder(a.resume)
  const leg=a?.yard??a?.landing??a?.castoff
  if(!leg?.order)return
  const old=leg.order,next=restoredOrder(old)
  if(a.castoff&&(retired&2)){
    // The departure hull itself is gone. Keep a newer pilot choice.
    if(!p.order||p.order===old)p.order=next
    return
  }
  if(next===old)return
  leg.order=next??{releaseRetired:true}
  if(p.order===old||(leg.done&&(!p.order||!restoredOrder(p.order))))p.order=leg.order
}

// Release stale queued destinations before normal terrain restoration.
// An installed CIV site also uses the town route and keeps its endpoint.
function restoreRetired(p){
  if(reference){
    if(p.order?.dest===5||p.order?.carrier)p.order=null
    if(p.plan?.body===bodies[5]||p.plan?.body?.kind==='station'||p.plan?.dock||p.plan?.yard||p.mode==='station'){
      const onward=p.order??restoredOrder(p.plan?.yard?.order)
      detach(p)
      p.order=onward
      p.velocity=ZERO
    }
  }
  if(retired&1){
    if(p.order?.town&&!p.order.site)p.order=null
    if(p.townBerth&&!p.landedSite&&!p.town?.site&&!p.plan?.town?.site){
      p.townBerth=null
      if(p.mode==='habitat')p.mode='manual'
      if(Math.floor(p.outfit?.[0])===2)p.outfit=null
    }
  }
  if(retired&2){
    if(p.order?.fleet)p.order=null
    if(p.ride||p.plan?.fleet||p.plan?.castoff||(p.mode==='formation'&&p.following==null)){
      detach(p)
      p.velocity=ZERO
      p.speed=p.dx=p.dy=p.lookLeft=0
    }
    flotilla.reset(p)
  }
}
// An old public landing has no town, lift or CIV site identifier.
function releasePorts(p){
  if(p.order?.habitat!=null)p.order=null
  const landed=p.mode==='habitat'&&!p.landedSite&&!p.townBerth&&!p.town&&!p.plan?.town
  const freed=!!(p.foot||p.escort?.urban||landed||p.plan?.habitat!=null)
  p.foot=null
  if(landed||p.plan?.habitat!=null){
    detach(p)
    p.velocity=ZERO
    p.speed=p.dx=p.dy=p.lookLeft=0
  }
  if(p.escort?.urban){
    const seat=p.escort
    seat.urban=false;seat.street=seat.previous=null
    seat.pace=seat.speed=0
    seat.lift=takeoff(p)
    p.mode='rendezvous'
  }
  // An outbound trip can already have an unrelated destination. Replace
  // only the vanished under-canopy exit, leaving municipal walks intact.
  for(const a of [p.plan,p.escort]){
    if(a?.lift?.street&&!a.lift.street.municipal)a.lift=takeoff(p)
  }
  return freed
}
// Height over the ground and its paving at a point near this pilot, metres from the planet's middle
export function heightAt(p,at){const b=bodies[p.near],r=mul(at,1e-6),alt=length(r)-b.radius,q={...p,pos:add(b.pos,r),alt};if(!b.descent||alt>=1.7)return alt*1e6;q.agl=alt-ground(b,r,alt-.0178);return (detailed&&b.id===0?caveGap(q,b):q.agl)*1e6}
// the same for many points of one question: the pilot is copied once
export function heights(p){let q=null;const f=at=>{q??={...p};const b=bodies[q.near],r=mul(at,1e-6),alt=length(r)-b.radius;if(!b.descent||alt>=1.7)return alt*1e6;q.pos=add(b.pos,r);q.alt=alt;q.agl=alt-ground(b,r,alt-.0178);return (detailed&&b.id===0?caveGap(q,b):q.agl)*1e6}
  // is the ground under this point the surface of the sea, a lake or a river (and not land that a town has filled up or dug out there)? Only Pelagos has open water; its mean sea lies at 7790 m of the height scale
  f.wet=at=>{const b=bodies[p.near];if(b.id!==0||!b.descent)return false;const i={},h=surfaceHeight(0,at[0]*1e-6,at[1]*1e-6,at[2]*1e-6,i,0)*1e6;return h<=7790.05||Math.abs(h-(i.alt??0))<.05&&(i.wet>.5||i.lakeDepth>.1)}
  return f}
export function restoreFlights(group){
  const fixed=[],moved=[],released=[]
  for(const p of group){
    // A previous gateway may have been guiding the camera. Preserve the
    // current leg but release its look state before planning another trip.
    if(!calmView.enabled&&p.calm)p.calm=null
    const seated=!!(p.passenger||p.platform||p.plan?.attached||p.plan?.ingress?.supported)
    if(rides.wake(p)){fixed.push(p);continue}                    // still in his seat: nothing may move him or let him go (aboard.mjs)
    const freed=releaseMunicipal(p)
    restoreQueuedFlight(p)
    const leftTransit=seated&&!(p.passenger||p.platform||p.plan?.attached||p.plan?.ingress?.supported)
    const from=p.pos,seat=p.townBerth
    const releasedPort=portsClosed&&releasePorts(p)
    if(retired)restoreRetired(p)
    restoreIceContact(p)
    if(restoreTrunk(p))instruments(p,p.instrumentTime)
    civSetDown(p,bodies,heights(p),group,1/30,true)               // always. Inside something new, too narrow for him, shut in or without his floor: he stands still until tick() has his answer
    if(seat&&!p.townBerth)released.push(p)
    if(freed||leftTransit||releasedPort||length(sub(p.pos,from))>1.e-10)moved.push(p)
    else fixed.push(p)
  }
  moved.sort((a,b)=>a.slot-b.slot||a.id-b.id)
  for(const p of moved){
    const body=bodies[p.near],n=unit(sub(p.pos,body.pos))
    // Each positive step exits at least one full hull for good. A
    // suit can become a ship again as it rises out of the street.
    for(let i=0;i<fixed.length;i++){
      const radius=space(p)
      let rise=0
      for(const q of fixed){
        if(p.sector!==q.sector||p.outer!==q.outer)continue
        const d=sub(p.pos,q.pos),r2=dot(d,d)
        if(r2>=spacing*spacing||r2>=(.5*(radius+space(q)))**2)continue
        const h=dot(n,d)
        rise=Math.max(rise,Math.sqrt(h*h+spacing*spacing-r2)-h)
      }
      if(!(rise>0))break
      const alt=length(sub(p.pos,body.pos))-body.radius
      restoreHeight(p,body,alt,alt+rise+.02e-6)
      if(body.id===0&&p.agl+rise<72.e-6)restoreBole(p,body,fixed)
      instruments(p,p.instrumentTime)
    }
    fixed.push(p)
  }
  // An older flight may have started climbing through another visitor
  // before the transfer. Rejoin the same ascent from a clear bearing.
  if(group.length>1)for(const p of group){
    const lift=p.plan?.lift
    if((launchLanes||p.siteLane)&&p.town?.site&&lift?.normal&&!lift.blocked&&!lift.passage&&!lift.street&&!lift.siteExit&&
      occupiedColumn(p,lift.normal,group)){const exit=sideStep(p,lift.normal,group);if(exit)lift.siteExit=exit}
  }
  // Visitors released from a retired column can still be beside a wall.
  // Show their street profile on the first frame, before the next tick.
  for(const p of released)if(!p.outfit&&!p.foot)
    townSuit(p,p.pos,0,bodies,tether.near(p))
}

// Projecting a ship out of a second hull can move it back into the first.
// In a crowd, resolve the nearest simultaneous contacts along the encounter
// plane. A tiny outward bias avoids repeating an exact contact next tick.
function swarmGap(p){
  let limit=.026
  for(const rock of currentSwarm())limit=Math.min(limit,length(sub(rock.pos,p.pos))-rock.radius*1.08)
  return limit
}
function crossesSwarm(from,to){
  const a=sub(from,binary.pos),v=sub(to,from)
  const nearest=along(a,v,clamp(-dot(a,v)/Math.max(1e-24,dot(v,v))))
  return dot(nearest,nearest)<.084*.084
}
function separate(p,others) {
  const r=spacing+1e-8
  for(let pass=0;pass<6;pass++){
    const q=others.find(q=>q!==p&&length(sub(q.pos,p.pos))<spacing-1e-9)
    if(!q)return
    clear(p,q.pos,r)
    const b=others.find(b=>b!==p&&b!==q&&length(sub(b.pos,p.pos))<spacing)
    if(!b)continue
    const axis=unit(sub(b.pos,q.pos))
    const center=mix(b.pos,q.pos,.5)
    const radius=Math.sqrt(Math.max(0,r*r-dot(sub(q.pos,center),sub(q.pos,center))))
    const out=unit(tangent(sub(p.pos,center),axis),perpendicular(axis))
    p.pos=along(center,out,radius)
  }
}

// A ship-to-ship correction must never knock a transfer flight down
// into the mountains. If it would, find the nearest free place on a
// plane tangent to the planned route. A sphere intersects this plane in
// a disk. The closest point outside all disks is either a radial
// projection to one rim or the intersection of two rims.
function recoverTransfer(p,goal,others) {
  for(const body of bodies){
    if(!here(p,body.id))continue
    if(!body.descent)continue
    const radius=body.radius+clearance
    const v=sub(p.pos,body.pos)
    if(dot(v,v)>=radius*radius)continue
    const original=sub(goal,body.pos),d=length(original)
    if(d<radius)continue
    const n=unit(original),x=perpendicular(n),y=cross(n,x)
    const disks=[]
    for(const peer of others){
      if(peer===p)continue
      const rel=sub(peer.pos,goal),z=dot(rel,n)
      const r2=(spacing+1e-8)**2-z*z
      if(r2>0)disks.push({x:dot(rel,x),y:dot(rel,y),r:Math.sqrt(r2)})
    }
    let best=Infinity
    function offer(u,v){
      const size=u*u+v*v
      if(size>=best||disks.some(q=>(q.x-u)**2+(q.y-v)**2<q.r*q.r-1e-12))return
      p.pos=along(along(goal,x,u),y,v)
      best=size
    }
    offer(0,0)
    for(const [i,a] of disks.entries()){
      const len=Math.hypot(a.x,a.y)
      if(len<1e-10)offer(a.r,0)
      else offer(a.x*(1-a.r/len),a.y*(1-a.r/len))
      for(let j=0;j<i;j++){
        const b=disks[j],s=b.x-a.x,t=b.y-a.y
        const dist=Math.hypot(s,t)
        if(dist<1e-12||dist>a.r+b.r||dist<Math.abs(a.r-b.r))continue
        const u=(dist*dist+a.r*a.r-b.r*b.r)/(2*dist)
        const h=Math.sqrt(Math.max(0,a.r*a.r-u*u))
        offer(a.x+(s*u-t*h)/dist,a.y+(t*u+s*h)/dist)
        offer(a.x+(s*u+t*h)/dist,a.y+(t*u-s*h)/dist)
      }
    }
  }
}

// A solver sweeps the same neighbour several times. Reuse its exact
// envelope through other projections until the position, chart or
// approach changes. Deck and transfer flags always take effect first.
// A pair leaving a station together may still be shoulder to shoulder
// at the chart boundary. Keep their physical silhouette until both
// hulls have room. Check both ends of a tick since one pilot can have
// moved already, while the other is still at the previous instant.
function transitTag(q){
  const tag=Math.floor(q.outfit?.[0]??0)
  return tag===4||tag===6||tag===8?tag:0
}
function closeFlight(p,old,dt,others){
  const tag=transitTag(p)
  if(!tag||p.ride||outer(p))return false
  for(const q of others){
    if(q===p||q.sector!==p.sector)continue
    const gap=spacing+1.e-6
    if(length(sub(p.pos,q.pos))>gap&&length(sub(old,q.pos))>gap)continue
    return wearSuit(p,old,dt,tag,tag===6?mul(tether.up,-1):tether.up,false)
  }
  return false
}
const envelopes=new WeakMap()
function space(q){
  if(q.plan?.attached||q.plan?.landing||q.plan?.berth?.near||q.passenger||q.platform)return .39e-6
  if(q.escort?.urban||townVisitor(q))return 1.6e-6
  if(transitTag(q)&&!q.ride)return 1.8e-6
  const active=tether.active(q)
  const city=q.plan?.habitat!=null&&q.mode==='approach'?q.plan.body?.id:null
  const pos=q.pos,x=pos[0],y=pos[1],z=pos[2]
  const cached=envelopes.get(q)
  if(cached&&cached.x===x&&cached.y===y&&cached.z===z&&cached.active===active&&cached.city===city)return cached.value
  const value=active&&tether.near(q)?1.8e-6:
    city===0&&inHaven(pos,.004)||city===1&&inPort(pos)||city>=2&&siteAt(pos,.004)?.id===city
      ? Math.min(spacing,1.6e-6):townSpacing(q,localSpacing(pos,spacing))
  if(cached){
    cached.x=x;cached.y=y;cached.z=z;cached.active=active;cached.city=city;cached.value=value
  }else envelopes.set(q,{x,y,z,active,city,value})
  return value
}

// Binoculars move after the ship, once per tick, from plain fields and dt.
const steer1=(f=>curve.enabled?curve.guide(f,(site,t)=>newSites.choose?newSites.choose(site,bodies[site.body],t):site,(p,o)=>p.ride||outer(p)?null:curvePlan(p,o.view??siteVisit(o.site,p.slot)),(p,others)=>p.mode==='habitat'&&occupiedColumn(p,unit(sub(p.pos,bodies[p.near].pos)),others,1),orbitView):f)(calmView.enabled?calmView.steady(fly,{bodies,visit:siteVisit,space:(id,t)=>cameraSpace(bodies,id,t),domain,choose:newSites.choose}):fly)
// PERI_CIV_OUT_THROUGH=1: is somebody who holds Space in vain really shut in? A ghost of his tries it, alone and by the same rules (civ-course.mjs, civTrials).
function ghostAt(p,at,u){
  const b=bodies[p.near],g=spawn(999,[]),pos=add(b.pos,mul(at,1e-6)),forward=unit(sub(p.forward,mul(u,dot(p.forward,u))))
  return Object.assign(g,{mode:'manual',plan:null,order:null,landedSite:null,ride:null,sector:p.sector,near:p.near,pos,forward,right:unit(cross(u,forward)),up:u,alt:length(sub(pos,b.pos))-b.radius,agl:p.agl,velocity:[0,0,0],speed:0,thrustTime:0,thrustScale:0,boostTime:0,autoLevel:p.autoLevel})
}
const steer2=rides.ready?rides.steer(steer1,{instruments,old:()=>tether.request('climber')}):steer1
const gateTram=bridgeFor({body:bodies[0],here,space,civAt,structures:bridgeWalls})
// A step that fails or ends without numbers is not taken, whatever made it: he stays where he was, his journey ends, and he goes on by hand. If the next step
// fails too, he starts anew. Without this an error in one player's step ended the game for everybody.
const failed=new WeakSet()
export function tick(p,dt,others=[],time=worldSecond(performance.now()*.001)) {
  const {sector,near,outer}=p,[pos,forward,up,right]=[p.pos,p.forward,p.up,p.right].map(v=>v.slice())
  let why='it ends without numbers'
  try{move(p,dt,others,time);if(binoculars.sound(p)){failed.delete(p);return}}catch(e){why=e.stack}
  console.error('STEP not taken. Mode',p.mode,'at',bodies[near]?.name,'plan',Object.keys(p.plan??{}).join(' '),why)
  Object.assign(p,{pos,forward,up,right,sector,near,outer,velocity:ZERO,motion:ZERO,shutter:ZERO,speed:0,order:null,fleetOrder:null,ride:null,passenger:null,platform:null,calm:null,peek:null,glide:null,takeover:null,went:null,gains:null})
  detach(p)
  binoculars.reset(p)
  if(failed.has(p)||!binoculars.sound(p))home(p,others)
  else instruments(p,time)
  failed.add(p)
}
function move(p,dt,others,time) {
  if(civSetDown(p,bodies,heights(p),others,dt))instruments(p,time)      // whoever begins to steer by hand here and is at rest, or came back after a restart
  const held=civHeld(p),pos=p.pos,sector=p.sector,near=p.near
  const gatePosition=p.pos.slice()
  step(p,dt,others,time)
  if(held&&civHeld(p)&&p.sector===sector&&p.near===near){p.pos=pos;p.velocity=[0,0,0];p.speed=0;instruments(p,time)}      // he may look about, but neither falls nor is drawn away
  if(gateTram&&gateTram.protect(p,gatePosition,sector,dt,others,time))instruments(p,time)
  civTrials(p,bodies,(at,u)=>ghostAt(p,at,u),(g,s)=>steer1(g,s,[],time),others,at=>{const b=bodies[p.near],r=mul(at,1e-6),alt=length(r)-b.radius,q={...p,pos:add(b.pos,r),alt};if(!b.descent||alt>=1.7)return alt*1e6;q.agl=alt-ground(b,r,alt-.0178);return (detailed&&b.id===0?caveGap(q,b):q.agl)*1e6})
}
function step(p,dt,others,time) {
  if(lanes)giveLane(p,others)
  if(!binoculars.enabled){
    const result=steer2(p,dt,others,time)
    giantLens(p,dt)
    return result
  }
  const sector=p.sector,charts=[]
  const chart=id=>charts[id]??=cameraSpace(bodies,id,time)
  const carry=(point,from,to)=>from==null||to==null||from===to?point:
    chart(to).peer({pos:point,forward:ZERO,up:ZERO},from).pos
  steer2(p,dt,others,time)
  giantLens(p,dt)
  if(p.gaze&&sector!=null&&p.sector!=null&&sector!==p.sector){
    const q=chart(p.sector).peer({pos:p.pos,forward:p.gaze,up:p.gazeUp},sector)
    p.gaze=q.forward;p.gazeUp=q.up
  }
  binoculars.step(p,dt,{
    bodies:()=>p.sector==null?bodies:chart(p.sector).bodies,
    toBody:(id,point)=>carry(point,p.sector,p.sector==null?null:domain(id)),
    fromBody:(id,point)=>carry(point,p.sector==null?null:domain(id),p.sector),
    // Terrain only for the planet we are at. Others count as smooth. Range 1 leaves out small rivers: exact ones cost up to 0.8 s at a new place.
    height:detailed?(id,n)=>here(p,id)&&bodies[id]?.descent==='ground'?surfaceHeight(id,n[0],n[1],n[2],null,1):0:null,
    vertical:()=>{
      const b=bodies[p.near]
      return p.autoLevel!==false&&b?.descent&&here(p,b.id)&&p.alt<.4*b.radius?unit(sub(p.pos,b.pos)):null
    }
  })
}
// Check the relative chord against site travellers already advanced at
// this instant. Testing only the two final positions misses fast crossings.
const siteLegs=new WeakMap()
const siteSweep=process.env.PERI_SITE_SWEEP==='1'
// When the supported sides of several flight paths conflict, alternating
// plane projections can finish with an endpoint or a crossing still inside
// another ship. Recheck the whole relative chord on a bounded set of sides.
function clearDeparture(p,others,from,sector,time,dt){
  if(p.passenger||p.platform||p.ride||p.outer||p.near!==0&&p.near!==2)return
  const flights=[]
  for(const q of others){
    if(q===p||q.sector!==sector)continue
    const leg=siteLegs.get(q)
    // An advancing pilot still to come checks the two paths on its own
    // turn. Parked, interrupted and already flown trajectories are fixed.
    if(leg&&leg.time<time&&time-leg.time<=Math.max(.011112,dt*1.001)&&q.siteLane&&q.mode==='approach'&&
      q.plan&&!q.order&&!q.resetRequested&&!q.dx&&!q.dy&&!q.keys.size&&!q.pressed.size)continue
    const start=leg?.time===time&&leg.sector===sector?leg.from:q.pos
    flights.push([sub(from,start),q.pos])
  }
  function nearest(a,v){
    const t=clamp(-dot(a,v)/Math.max(1.e-24,dot(v,v)))
    return length(along(a,v,t))
  }
  function clears(goal,margin){
    for(const [a,end] of flights){
      const v=sub(sub(goal,end),a)
      if(nearest(a,v)<Math.min(length(a),margin)-1.e-12)return false
    }
    return true
  }
  if(clears(p.pos,shipGap))return
  // Stay well outside any surface or terminal approach. The steepest
  // correction is 256 metres, and never bypasses the cable contact.
  const path=sub(p.pos,from)
  for(const b of bodies)if(here(p,b.id)&&!b.reference&&nearest(sub(from,b.pos),path)<b.radius+.1)return
  const check=protectPassage&&tether.active(p)
  for(let d=.125e-6;d<=256e-6;d*=2){
    for(const axis of [X,Y,Z]){
      for(const shift of [d,-d]){
        const goal=along(p.pos,axis,shift)
        if(!clears(goal,shipGap+.004e-6))continue
        if(check&&hitTrunk(tether.toLocal(from),tether.toLocal(goal),12))continue
        p.pos=goal
        return
      }
    }
  }
}
// Several ships climbing in one column can be pushed to and fro without end.
// Then take the step nearest to the intended one, on the same way, that keeps
// the distance to every other ship all along this instant.
function keepApart(p,others,from,goal,sector,time,dt){
  const way=sub(goal,from)
  const clear=f=>others.every(q=>{
    if(q===p||q.sector!==sector)return true
    const leg=siteLegs.get(q)
    if(leg&&leg.time<time&&time-leg.time<=(siteSweep?Math.max(.011112,dt*1.001):.011112)&&q.siteLane&&(q.plan?.trip||q.plan?.curve)&&!q.order&&!q.resetRequested&&
      !q.dx&&!q.dy&&!q.keys.size&&!q.pressed.size)return true
    const start=leg?.time===time&&leg.sector===sector?leg.from:q.pos
    const a=sub(from,start),v=sub(along(from,way,f),q.pos),d=sub(v,a)
    return length(along(a,d,clamp(-dot(a,d)/Math.max(1.e-24,dot(d,d)))))>=Math.min(length(a),shipGap+.001e-6)
  })
  for(let i=0;i<=40;i++)for(const f of i?[1-i/40,1+i/40]:[1])if(clear(f))return along(from,way,f)
  return null
}
// PERI_CIV_PEER_SWEEP=1: ships move one after the other, so at my turn a neighbour on a menu trip still stands where he was before this step.
// Flying past that old place is no contact if he is long gone at that moment. The correction is left out only if nothing speaks against it:
// every ship it would act on is on the smooth route, has still to move and checks both ways and both places on his own turn (passSite, curveApart);
// he is over 100 m up, where nothing can end his route within the step (curveEnds is for starts under trees), so he does leave his old place; and
// my way keeps the distance from his if he goes on as in the last step, half as far or half as far again. The real ways of those who have moved
// must be clear too. One doubt, and the whole step is settled as without the switch. Towards ships flown by hand nothing changes.
const peerSweep=process.env.PERI_CIV_PEER_SWEEP==='1'
function goneBy(p,others,from,sector,dt,time,clearanceFor){
  if(p.ride||p.platform||p.passenger||p.outer||p.sector!==sector)return false
  const way=sub(p.pos,from),least=(a,v)=>length(along(a,v,clamp(-dot(a,v)/Math.max(1.e-24,dot(v,v)))))
  let left=0
  for(const q of others){
    if(q===p)continue
    if(q.sector!==sector)return false
    const safe=clearanceFor(q)
    if(!safe)continue
    const leg=siteLegs.get(q),a=sub(from,q.pos)
    if(leg?.time===time&&leg.sector===sector){
      const b=sub(from,leg.from)
      if(least(b,sub(sub(p.pos,q.pos),b))<safe+.004e-6)return false
    }
    if(least(a,way)>=safe+1e-9)continue
    if(!leg||leg.sector!==sector||leg.time>=time||time-leg.time>(siteSweep?Math.max(.011112,dt*1.001):.011112)||!q.siteLane||!q.plan?.curve||
      q.order||q.resetRequested||q.dx||q.dy||q.keys.size||q.pressed.size||q.ride||q.platform||q.passenger||q.plan.attached||!q.motion||!(q.agl>.1e-3))return false
    if(length(a)<safe)return false
    if(p.glide){
      // Still nearly as fast as he is: half or one and a half of his step says nothing here. His planned way tells his next place exactly.
      const next=curve.peek(q,bodies,dt,time)
      if(!next||least(a,sub(way,sub(next,q.pos)))<safe+.004e-6)return false
    }else for(const share of [.5,1,1.5])if(least(a,along(way,q.motion,-dt*share))<safe+.004e-6)return false
    left++
  }
  if(left)curve.why.gone=(curve.why.gone??0)+1
  return left>0
}
// PERI_CIV_HAND_CROSS=1: the corrections for a pilot flying by hand push him away from one neighbour after the other. Among eight or more ships
// that can end in a place that is not clear at all, and he kept it. Now his step is looked at once more as a whole, against the real ways of those
// who have moved and the places of those who have not. Only if it is not clear, he takes the clear place nearest to the one he steered for: beside
// it, or on the same way but not as far. Not moving at all is always clear if those before him kept clear of him, so there is always an answer.
const handCross=process.env.PERI_CIV_HAND_CROSS==='1'
// The same look once more at the very end of the step, because the ground or a wall can slide him back towards a neighbour (crossLast). Not at the
// ring: there the engine has its own answer and lets ships that are walled in come closer on purpose, down to 12 m, so that nobody stays held.
function crossNear(p,others,from,reach,sector,time,clearanceFor){
  const near=[]
  for(const q of others){
    if(q===p||q.sector!==sector)continue
    const safe=clearanceFor(q);if(!safe)continue
    const leg=siteLegs.get(q),start=leg?.time===time&&leg.sector===sector?leg.from:q.pos,a=sub(from,start)
    if(length(a)>reach+length(sub(q.pos,start))+safe)continue
    near.push({a,pos:q.pos,least:Math.min(safe-1e-12,length(a)-1e-12),safe})
  }
  return near
}
const crossFree=(near,pos)=>near.every(q=>{
  const b=sub(pos,q.pos),v=sub(b,q.a)
  return length(along(q.a,v,clamp(-dot(q.a,v)/Math.max(1.e-24,dot(v,v)))))>=q.least
})
function crossLast(p,others,from,sector,time,clearanceFor){
  const near=crossNear(p,others,from,length(sub(p.pos,from))+.1e-3,sector,time,clearanceFor)
  if(crossFree(near,p.pos))return
  // No place between is known to be free of walls. Where he stood is free of both.
  for(const q of near){const b=sub(p.pos,q.pos);if(length(b)>1e-12&&dot(b,p.velocity)<0)p.velocity=tangent(p.velocity,unit(b))}
  p.pos=from
}
function crossClear(p,others,from,planned,sector,time,clearanceFor){
  const way=sub(planned,from),near=crossNear(p,others,from,length(way)+length(sub(p.pos,from))+.3e-3,sector,time,clearanceFor),clear=pos=>crossFree(near,pos)
  if(clear(p.pos))return
  let best=null,far=Infinity
  const look=pos=>{const d=length(sub(pos,planned));if(d<far&&clear(pos)){far=d;best=pos}}
  for(let i=0;i<=32&&!best;i++)look(along(from,way,1-i/32))
  if(length(way)>1e-12){
    const axis=unit(way),x=perpendicular(axis),y=cross(axis,x)
    for(let ring=1;ring<=8&&ring*15e-6<far;ring++)for(let k=0;k<12;k++){
      const c=Math.cos(k*Math.PI/6)*ring*15e-6,d=Math.sin(k*Math.PI/6)*ring*15e-6
      look(along(along(planned,x,c),y,d))
    }
  }
  if(!best)return
  p.pos=best
  // his speed stays, but not towards anybody he now touches
  for(const q of near){const b=sub(best,q.pos);if(length(b)<q.safe+.1e-6&&dot(b,p.velocity)<0)p.velocity=tangent(p.velocity,unit(b))}
}
function passSite(p,others,from,sector,dt,time,free=null){
  if(p.sector!==sector)return
  const intended=p.pos
  for(let k=0;k<512;k++){
    const prior=p.pos
    for(const q of others){
      const other=siteLegs.get(q)
      if(q===p||q.sector!==sector)continue
      // A pilot who just took control can carry motion across the path
      // already flown by a neighbour. Compare both moving chords. The
      // usual clear() still handles stationary neighbours and deck riders.
      if(free&&(other?.time!==time||other.sector!==sector||other.from===q.pos||
        q.ride||q.platform||q.passenger||q.plan?.attached))continue
      const limit=free?free(q):shipGap
      if(!limit)continue
      // A ship still due to sail on this tick can advance kilometres.
      // Let that pilot check both actual trajectories on its own turn.
      // A parked observer or an interrupted trip still owns its position.
      if(other&&other.time<time&&time-other.time<=(siteSweep?Math.max(.011112,dt*1.001):.011112)&&q.siteLane&&(q.plan?.trip||q.plan?.curve)&&!q.order&&!q.resetRequested&&
        !q.dx&&!q.dy&&!q.keys.size&&!q.pressed.size)continue
      const start=other?.time===time&&other.sector===sector?other.from:q.pos
      const a=sub(from,start),b=sub(p.pos,q.pos),v=sub(b,a)
      const closing=-dot(a,v)
      if(closing<=0)continue
      const t=clamp(closing/Math.max(1.e-24,dot(v,v)))
      if(length(along(a,v,t))>=limit+.004e-6)continue
      const gap=length(a)
      if(gap<1.e-12)continue
      let n=unit(b,unit(a))
      if(dot(n,a)<limit+.004e-6){
        const radial=mul(a,1/gap),side=unit(tangent(v,radial),perpendicular(radial))
        const x=Math.min(1,(limit+.004e-6)/gap)
        n=along(mul(radial,x),side,Math.sqrt(Math.max(0,1-x*x)))
      }
      const offset=limit+.005e-6-dot(n,b)
      if(offset>0)p.pos=along(p.pos,n,offset)
    }
    if(prior===p.pos)break
    if(k===511&&siteSweep&&!free&&p.siteLane&&p.mode==='approach')clearDeparture(p,others,from,sector,time,dt)
    if(k===511&&freeSide&&!free)p.pos=keepApart(p,others,from,intended,sector,time,dt)??p.pos
  }
  if(p.pos!==intended){
    p.motion=mul(sub(p.pos,from),1/dt)
    p.shutter=mul(p.motion,1e6)
    p.speed=length(p.motion)
  }
}
// Every ship on a trip flies in a lane of its own, so whoever brakes, breaks off or turns has nobody on his line.
// The lane is a number, given once at the start: the lowest one that no other ship holds. Lane 0 is the plain line,
// so a ship flying alone flies as ever. The offset stands square to the plane of start, goal and the body's centre:
// it is square to the flight everywhere, also straight up and straight down, and it opens and closes over the first
// and the last kilometres. Where a wall is in the way the next free lane is taken.
const lanes=process.env.PERI_CIV_LANES==='1',laneStep=200e-6,laneBand=1500e-6,laneRamp=8e-3
let laneCrew=[]
// The berths of one place lie up to 640 m beside each other, so plain lines wander within a band round the common plane. The lanes begin outside it.
const laneAt=k=>(k&1?1:-1)*(laneBand+Math.ceil(k/2)*laneStep)
const laneSeen=new WeakMap(),laneEnd=place=>place?{id:place.id,body:place.body,n:unit(sub(siteVisit(place,0).entry,bodies[place.body].pos))}:null
function giveLane(p,others){
  laneCrew=others
  if(p.lane!=null&&!p.order&&!p.plan){
    // Where he stands now is where the next trip begins: with the side of the ring that was picked for him.
    p.laneHome=p.laneGoal?.id===p.landedSite?p.laneGoal:null
    delete p.lane;delete p.laneFrom;delete p.lanePlane;delete p.laneGoal
  }
  if(p.lane==null&&p.order){
    const held=new Set(others.filter(q=>q!==p&&q.lane!=null).map(q=>q.lane))
    let k=0;while(held.has(k))k++
    p.lane=k
    p.laneFrom=p.landedSite?p.laneHome?.id===p.landedSite?p.laneHome:laneEnd(newSites.find(p.landedSite)):null
  }
  if(p.order?.site?.eye&&p.order.site!==laneSeen.get(p)){laneSeen.set(p,p.order.site);p.laneGoal=laneEnd(p.order.site)}
}
function laneNormal(from,to){
  const a=unit(from),c=cross(a,unit(to))
  let n=length(c)>1e-7?unit(c):unit(tangent(Math.abs(a[1])<.9?[0,1,0]:[1,0,0],a))
  // Both directions of one trip share the same side, so ships that meet keep apart too.
  const s=n.find(x=>Math.abs(x)>1e-3)
  return s<0?mul(n,-1):n
}
// The plane of the first berths at both ends is the same for everybody on this trip. Whoever comes from elsewhere takes his own ends.
function lanePlane(p,route,body){
  const own=[route[0],route.at(-1)].map(r=>sub(r.pos,body.pos)),near=(v,n)=>length(sub(unit(v),n))*body.radius<2e-3
  const end=p.laneGoal?.id===p.town?.site&&p.laneGoal.body===body.id?p.laneGoal.n:null,a=p.laneFrom?.body===body.id&&near(own[0],p.laneFrom.n)?p.laneFrom.n:own[0]
  let n=laneNormal(a,end&&near(own[1],end)?end:own[1])
  // Whoever turns round or gets a new order on the same line keeps his plane, or he would cross the lanes of the others.
  const kept=p.lanePlane
  if(kept?.body===body.id&&Math.abs(dot(kept.n,n))>.9998)n=kept.n
  else p.lanePlane={body:body.id,n}
  return n
}
function shiftRoute(route,body,n,k){
  const run=[0];for(let i=1;i<route.length;i++)run.push(run[i-1]+length(sub(route[i].pos,route[i-1].pos)))
  const whole=run.at(-1),ramp=Math.min(laneRamp,whole/3),off=laneAt(k)
  // Over ground a lane opens between 20 and 28 km up, above every mountain, so no ground has to be looked up for it.
  const high=v=>body.descent==='ground'?smooth(clamp((length(v)-body.radius-.02)/laneRamp)):1
  return route.map((r,i)=>{
    if(!i||i===route.length-1)return r
    const v=sub(r.pos,body.pos),open=high(v)*smooth(clamp(run[i]/ramp))*smooth(clamp((whole-run[i])/ramp))
    return open?{...r,pos:along(r.pos,n,(off-dot(v,n))*open)}:r
  })
}
function laneFree(route,body,plain,shifted){                                // looks only at the pieces that a lane moves (shifted) or only at those that none moves
  for(let i=1;i<route.length;i++){
    if((route[i]!==plain[i]||route[i-1]!==plain[i-1])!==shifted)continue
    const a=sub(route[i-1].pos,body.pos),b=sub(route[i].pos,body.pos),way=sub(b,a),d=length(way)
    if(d>1e-12&&(wallsAt(body.id,mul(a,1e6))||wallsAt(body.id,mul(b,1e6)))&&wallAhead(mul(a,1e6),body.id,mul(way,1/d),d*1e6)!==null)return false
  }
  return true
}
function laneRoute(p,route,body){
  // Flights to a planet without a place spread by themselves: every ship has a goal and a plane of its own there.
  if(!lanes||!p.lane||!p.town?.site||route.length<4)return route
  const n=lanePlane(p,route,body)
  const held=new Set(laneCrew.filter(q=>q!==p&&q.lane!=null).map(q=>q.lane))
  // A wall beside a piece that no lane moves stands in the way of all of them: seen once, not for every lane.
  if(!laneFree(shiftRoute(route,body,n,p.lane),body,route,false))return route
  for(let k=p.lane;k<64;k++){
    if(k!==p.lane&&held.has(k))continue
    const next=shiftRoute(route,body,n,k)
    if(laneFree(next,body,route,true)){p.lane=k;return next}
  }
  return route
}
function fly(p,dt,others,time) {
  if(p.landedSite&&p.mode!=='habitat')p.landedSite=null
  if(streams)streams.watch(time,courseSun)
  p.instrumentTime=time
  if (p.resetRequested) {
    p.resetRequested=false
    home(p,others)
  }
  if (!(dt>0 && Number.isFinite(dt))) return
  dt=Math.min(.1,dt)
  if(civWalk)civWalk(p,bodies,dt)
  // An old survey can predate today's grade. Restore support before
  // measuring motion so a corrected berth never becomes a launch.
  // Inside a signed chart, keep the original eye as the start of one
  // continuous sweep. The ordinary floor pass below proposes the rise,
  // then the hull and peer checks constrain that complete movement.
  const settling=detailed&&p.agl<0&&guardedRise&&p.mode==='manual'&&!p.plan&&
    !p.ride&&!p.passenger&&!p.platform&&!p.outer&&bodies[p.near].descent==='ground'&&
    here(p,p.near)&&civAt(p.near,mul(sub(p.pos,bodies[p.near].pos),1e6))
  if(detailed&&p.agl<0&&!settling&&restoreSupport(p))instruments(p,time)
  if(p.order?.releaseRetired){
    p.order=null
    detach(p)
    p.velocity=ZERO
  }
  if(travel&&p.following&&!p.order&&others.some(q=>q.id===p.following&&q.sector!==p.sector))p.order={follow:p.following}
  // A visitor can depart for open space just as another crosses its path.
  // Keep the measured beginning of that same physics step for both parties.
  if(p.siteLane&&!p.order&&!p.plan)delete p.siteLane
  if(launchLanes&&(p.order?.site||p.landedSite&&p.order||p.town?.site||p.plan?.town?.site||p.plan?.yard?.order?.site))p.siteLane=true
  const nearby=others.length&&newSites.enabled&&(launchLanes||p.siteLane||others.some(q=>q.siteLane))
  if(nearby)siteLegs.set(p,{time,sector:p.sector,from:p.pos})
  if(p.siteLane&&p.landedSite&&p.order&&others.length)leaveColumn(p,others)
  // Keep the latest request while the passenger clears the sill and
  // walks onto the apron. Start the new route at that supported pose.
  const aboard=p.passenger??(p.plan?.attached?p.plan:null)
  // Follow means meeting a rider through a real stop. Aim for their
  // particular vehicle and floor, even if another car arrives first.
  const companion=p.order?p.order.follow:p.following
  if(detailed&&companion){
    const leader=others.find(q=>q.id===companion)
    const ticket=ticketFor(p,leader)
    const request=ticket&&tether.request(ticket.terminal)
    if(request)p.order=together(p,leader)?null:{...request,ticket}
  }
  if(aboard&&p.order){
    if(!p.order.ticket&&p.order.terminal===aboard.terminal)p.order=null
    else if(!aboard.ingress&&!aboard.queued&&!aboard.crossing){
      // Take the same route as a passenger who pressed Space. An
      // order never removes a person through the moving car's wall.
      p.passenger=aboard
      detach(p)
      p.velocity=ZERO
      aboard.queued=aboard.transfer=true
    }
  }
  const disembarking=p.order?.siteExit||p.passenger?.queued||p.passenger?.crossing||p.platform?.steps?.length||aboard?.ingress||
    p.order&&departingPlate(p,others)
  if(p.order&&p.plan?.landing?.slip&&p.plan.landing.done)detach(p)
  if(p.order&&(p.plan?.castoff?.done||p.plan?.yard?.done||p.plan?.landing?.done))detach(p)
  else if(p.order&&!p.ride&&!disembarking&&tether.near(p)){
    const o=p.order
    const peer=o.follow?others.find(q=>q.id===o.follow):null
    const id=o.dest??o.works??(o.habitat!=null?(o.coast?0:1):o.binary?5:peer?.near??p.near)
    const body=o.horizon?horizon.gate:o.binary?binary:bodies[id]
    const preview=()=>peer&&here(p,id)?peer.pos:
      navigate({...p,terminal:o.terminal,town:null,fleetOrder:o.fleet},body,o.low||o.habitat!=null,o.ring,o.river,o.aurora,o.habitat,o.carrier,true)
    if(leavingLanding(p,o,body,time,others,dt,preview))p.order=null
  }
  else if(p.order&&(p.ride||!reference&&p.sector===5&&!p.outer&&length(sub(p.pos,meridianCentre))<.0059)){
    const o=p.order
    const peer=o.follow?others.find(q=>q.id===o.follow):null
    if(o.follow&&!peer)p.order=null
    else{
      const id=o.dest??o.works??(o.habitat!=null?(o.coast?0:1):o.binary?5:peer?.near??p.near)
      const body=o.horizon?horizon.gate:o.binary?binary:bodies[id]
      const start={...p,terminal:o.terminal,town:o.site?siteVisit(o.site,p.slot):o.town?town(nearestTown(id,p.pos)):null,fleetOrder:o.fleet}
      const target=peer&&here(p,id)?peer.pos:
        navigate(start,body,o.low||o.habitat!=null,o.ring,o.river,o.aurora,o.habitat,o.carrier,true)
      if(p.ride?leaving(p,o,body,target):leavingYard(p,o,body,target,time-dt)){
        // Keep the advertised illuminated bearing through a moving
        // departure. Replanning the approach should not move the goal.
        if(p.plan&&o.binary&&here(p,body.id)){
          const offset=sub(target,body.pos)
          p.plan.normal=o.bearing=unit(offset)
          p.plan.radius=length(offset)
        }
        p.order=null
      }
    }
  }
  if (p.order&&!disembarking&&!(curve.enabled&&!p.ride&&!outer(p)&&curve.again(p,bodies))) {
    p.platform=p.passenger=null
    p.terminal=p.order.terminal??null
    p.ticket=p.order.ticket??null
    p.town=null
    if(travel)p.fleetOrder=p.order.fleet??null
    const {follow,dest,low,ring,land,river,aurora,carrier}=p.order
    if(p.order.site)p.town=siteVisit(p.order.site,p.slot)
    if(p.order.straight&&p.town)p.town.straight=true
    else if(p.order.town){
      // Resolve against the live destination chart. Keep this one surveyed
      // court fixed throughout the lift, sector crossing and final descent.
      const start=here(p,dest)?p.pos:cameraSpace(bodies,domain(dest),time).peer(p,p.sector).pos
      const id=nearestTown(dest,start)
      const view=id&&town(id)
      if(view?.body===dest){
        // A survey from an earlier terrain build can be underground.
        // Preserve the requested planet pass if its street is no longer safe.
        const body=bodies[dest],radial=sub(view.eye,body.pos)
        const height=length(radial)-body.radius
        if(height>eyeClearance&&height>=ground(body,radial,height-.0178)+eyeClearance)
          p.town=townVisit(view,unit(radial),p.slot)
      }
    }
    if(p.order.view&&curve.done(p.order))p.town=p.order.view                 // a planet's arrival point, once its curve is there
    const flies=curve.enabled&&(p.order.site||p.town?.end)&&curved(p,takeoff(p))
    if(!flies&&p.town?.end)p.town=null                                        // no curve: today's trip
    if(flies){
      // One curve from here to the place.
    }else if(flotilla.enabled&&flotilla.order(p,p.order,bodies,time)){
      // Already in the same inertial group.
    }else if(p.order.horizon){
      if(outer(p))horizon.crossing(p)
      else{
        const lift=takeoff(p)
        if(lift){p.plan={body:horizon.gate,lift};p.following=p.escort=null;p.mode='approach';p.velocity=ZERO}
        else navigate(p,horizon.gate,false,false)
      }
    }else if(detailed&&outer(p)&&!p.order.reentry&&(!follow||!others.some(q=>q.id===follow&&outer(q)))){
      horizon.crossing(p,{...p.order,reentry:true})
    }else if(p.terminal&&!outer(p)&&here(p,0)&&directTerminal(p,p.terminal,others)){
      // Already on the same side of the horizon as the terminal.
    }else if(p.order.habitat!=null){
      const habitat=p.order.habitat,body=bodies[p.order.works??(p.order.coast?0:1)]
      const local=here(p,body.id)&&(p.order.works?siteAt(p.pos)?.id===body.id:
        p.order.coast?inHaven(p.pos):inPort(p.pos)&&!inHaven(p.pos)&&!siteAt(p.pos))
      const lift=local?null:takeoff(p)
      if(local||lift){
        p.plan={habitat,body,lift,low:true}
        p.following=p.escort=null
        p.mode='approach'
        p.velocity=ZERO
      }else navigate(p,body,true,false,false,false,habitat)
    }else if(p.order.binary){
      const lift=takeoff(p)
      if(lift){p.plan={body:binary,lift};p.following=p.escort=null;p.mode='approach';p.velocity=ZERO}
      else navigate(p,binary,false,false)
    }else if (follow) join(p,follow,others)
    else if(land&&dest===1&&p.plan?.storm&&p.mode!=='surface')p.plan.land=true
    else if(land&&dest===1&&p.plan?.storm&&p.plan.giant&&p.mode==='surface')descend(p,bodies[1],others)
    else if(land&&!river&&dest===p.near&&p.alt<.36&&(dest!==1||p.plan?.storm||
      dot(sub(p.pos,bodies[1].pos),stormEye)>0&&stormRadius(sub(p.pos,bodies[1].pos))<1.5))descend(p,bodies[dest],others)
    else {
      const lift=takeoff(p)
      // A local surface flyby needs no outbound interplanetary lift.
      // Keep street, cave, transport and special mission corridors intact.
      const direct=detailed&&low&&dest===p.near&&bodies[dest].descent&&
        !ring&&!river&&!aurora&&!carrier&&!land&&!p.terminal&&!p.town&&!p.fleetOrder&&
        !lift?.blocked&&!lift?.passage&&!lift?.street
      const departure=direct?(lift??{start:Math.max(p.agl,eyeClearance),normal:unit(sub(p.pos,bodies[dest].pos))}):null
      if(lift&&!departure){
        p.plan={body:bodies[dest],lift,low,ring,river,aurora,carrier,...(p.order.pass&&{pass:p.order.pass})}
        p.following=p.escort=null
        p.mode='approach'
        p.velocity=ZERO
      }else navigate(p,bodies[dest],low,ring,river,aurora,undefined,carrier,false,departure)
      p.plan.land=land
    }
    p.order=null
  }
  const key=k=>Number(p.keys.has(k)||p.pressed.has(k))
  const x=key('KeyD')-key('KeyA'), z=key('KeyW')-key('KeyS')
  const y=key('Space')-Math.max(key('KeyC'),key('ControlLeft'),key('ControlRight'))
  if(disembarking&&(x||z||y<0))p.order=null
  if(!p.order&&aboard?.transfer&&!aboard.crossing){
    aboard.transfer=aboard.queued=false
    aboard.end=null
  }
  const timed=p.lookLeft>0
  const fraction=p.lookLeft<=dt+1e-10 ? 1 : dt/p.lookLeft
  const dx=p.dx*fraction, dy=p.dy*fraction
  p.dx-=dx
  p.dy-=dy
  p.lookLeft=fraction===1 ? 0 : p.lookLeft-dt
  const yaw=dx+(key('ArrowRight')-key('ArrowLeft'))*dt*1.45
  const pitch=dy+(key('ArrowDown')-key('ArrowUp'))*dt*1.35
  const roll=(key('KeyQ')-key('KeyE'))*dt*1.5
  const fast=key('ShiftLeft')||key('ShiftRight')
  if(p.takeover&&(!(x||y||z)||p.plan||p.order))p.takeover=null
  if(!(x||y||z))p.thrustTime=p.boostTime=0
  if(!fast)p.boostTime=0
  p.pressed.clear()
  if(p.order?.siteExit&&(y||roll))p.order=null                                // looking round does not end it
  const crossing=p.plan?.ingress
  if(crossing?.crossing&&crossing.step>=(crossing.r-(p.plan.terminal==='climber'?3.1:0))&&(x||y||z)){
    p.plan.ingress=null
    p.plan.berth=null
  }
  if(crossing?.crossing&&p.plan?.ingress&&(x||y||z)){
    crossing.cancel=true
  }else if(crossing?.staged&&!(x||y||z)&&(yaw||pitch||roll)){
    crossing.look=true
  }else if(x||y||z){
    // Take the controls immediately and keep the floor. A boosted
    // launch uses the nearest pressurised gate, even in deep space.
    const deck=p.passenger??(p.plan?.attached?p.plan:null)
    if(deck){
      p.passenger=deck
      if(deck.terminal==='climber'&&fast&&z>0&&y>=0&&!deck.crossing)deck.queued=true
      p.velocity=ZERO
    }else if(p.plan?.course?.velocity)p.velocity=p.plan.course.velocity
    else if(p.plan?.orbitVelocity)p.velocity=p.plan.orbitVelocity
    else if(!carryOn(p))releaseFlight(p,true)
    detach(p)
  }else if((p.mode==='approach'||p.mode==='descent'||p.following)&&(yaw||pitch||roll)){
    if(!carryOn(p))releaseFlight(p)
    detach(p)
  }
  const all=others;if(p.glide&&(alone(p)||Math.abs(time-(p.glide.at??time))>1))p.glide=null
  if(p.plan?.curve){curveStep(p,p.plan.curve,dt,time,others);return}
  if(p.plan?.trip){
    const a=p.plan
    const from=p.pos,sector=p.sector
    const arrived=sail(p,bodies,a.trip,dt,time,protectPassage)
    if(p.siteLane&&others.length)passSite(p,others,from,sector,dt,time)
    instruments(p,time)
    if(arrived){
      p.motion=p.shutter=ZERO
      if(a.followAfter){
        p.plan=null;p.mode='manual';p.order={follow:a.followAfter}
      }else if(p.terminal&&here(p,0)&&directTerminal(p,p.terminal,others)){
        // Continue straight to the live passenger deck on this chart.
      }else{
        navigate(p,a.body,a.low,a.ring,a.river,a.aurora,a.habitat,a.carrier)
        p.plan.land=a.land
      }
    }
    return
  }
  if(travel){
    if(reframe(p,bodies,time))instruments(p,time)
    others=others.filter(q=>q.sector===p.sector)
  }
  if(p.ride){
    flotilla.rotate(p,time)
    others=flotilla.neighbors(p,others,time)
  }
  const onward=p.glide?glideOn(p,dt,all,time,z):null
  const old=p.pos,exit=p.order?.siteExit,site=exit||p.town?.site||p.plan?.town?.site||p.plan?.yard?.order?.site
  let deck,vehicles
  if(exit){
    if(leaveSide(p,exit,dt))delete p.order.siteExit
  }else if(p.passenger)deck=approachTerminal(p,p.passenger.terminal,p.passenger.body,dt,p.passenger)
  else if(p.plan?.fleet)flotilla.guide(p,time)
  else if (p.plan){
    deck=automatic(p,dt,others)
    if(p.plan?.curve){curveStep(p,p.plan.curve,dt,time,others);return}
  }
  else if (p.following) escort(p,dt,others)
  if(p.fleetOrder)flotilla.after(p,time)
  const guide=p.ride||p.plan?.fleet||p.plan?.terminal&&!p.plan.attached?null:ringUp.guide(p,guidance(p,dt,roll))
  if(guide?.assist&&(yaw||pitch)&&!roll)guideTurn(p,guide,yaw,pitch)
  else if (timed || !(dx||dy)) turn(p,yaw,pitch,roll)
  else steer(p,yaw,pitch,roll)
  level(p,guide,dt)
  if(p.plan?.attached&&!p.plan.ingress&&deck?.deck&&(others.some(q=>q!==p)||p.plan.u!=null))
    walkDeck(p,p.plan,deck,dt,0,0,0,false,others)
  if(!exit&&!p.plan&&!p.following){
    if(p.passenger){
      if(deck&&walkDeck(p,p.passenger,deck,dt,x,y,z,fast,others)){
        if(deck.deck.lift)p.cableSide=1
        p.platform=dismount(p,p.passenger,deck.deck,others)
        rememberPlate(p,deck)
        p.passenger=null
        p.velocity=ZERO
      }
    }else if(p.ride)flotilla.steer(p,dt,x,y,z,fast)
    else if(p.platform&&!(x||y||z)&&p.velocity===ZERO){
      if(p.platform.release&&!p.platform.steps?.length)leavePlate(p,dt)
      else walkOff(p,dt)
    }
    else {
      if(p.platform)p.platform.steps=null
      vehicles=manual(p,dt,x,y,z,fast,guide)
      if(onward)p.pos=add(p.pos,onward)
    }
  }
  const sweep=p.mode==='manual' && (p.velocity!==ZERO||!!onward)
  const outbound=p.siteLane&&p.plan?.yard?.order?.site
  const planned=p.pos,steered=p.velocity,crossFrom=p.sector
  if(p.plan?.berth?.near&&others.length)others=carriedPeers(p,others)
  const radius=space(p)
  const local=radius<spacing
  // The deck supplies the contact normal. Never use an aircraft's
  // larger separation sphere to push a walker off a supported floor.
  // A departing pilot grows back to flying clearance as the gap opens.
  const planted=q=>q.plan?.attached||q.passenger||q.aboard||(q.platform&&q.velocity===ZERO)
  const standing=planted(p)
  const clearanceFor=q=>{
    const supported=planted(q)
    if(together(p,q)||standing&&!supported)return 0
    let size=.5*(radius+space(q))
    // One of them is walled in and the other's distance covers the only way out: they may come closer, slowly and never in a jump
    if(ringRoom&&(p.wedge?.open||q.wedge?.open))size=Math.min(size,Math.max(12e-6,length(sub(old,q.pos))-(p.wedge?.open?3e-6*dt:0)))
    return supported&&!standing?Math.min(size,Math.max(.39e-6,length(sub(old,q.pos)))):size
  }
  const gone=peerSweep&&nearby&&sweep&&!local&&goneBy(p,others,old,p.sector,dt,time,clearanceFor)
  if(!gone)for(const other of others)if(other!==p){
    const safe=clearanceFor(other)
    if(safe)clear(p,other.pos,safe,old,(sweep||outbound)&&sub(p.pos,old))
  }
  if(local&&detailed&&others.length>1&&inPort(p.pos)){
    // Alternate contact projections only while the latter is displacing
    // the camera. A wall projection alone creates a new position object.
    for(let i=0;i<24;i++){
      if(p.plan?.quay&&p.pos!==planned)clearPort(p,planned)
      const before=p.pos
      for(const q of others)if(q!==p){
        const safe=clearanceFor(q)
        if(safe)clear(p,q.pos,safe+1e-10)
      }
      if(before===p.pos||length(sub(before,p.pos))<1e-11)break
    }
  }
  if(!gone&&detailed&&others.length>1&&!local&&!others.some(q=>space(q)<spacing))separate(p,others)
  if(detailed&&p.pos!==planned&&p.mode==='approach'&&!p.plan?.lift&&!p.plan?.fleet&&!p.plan?.terminal&&!local)
    recoverTransfer(p,planned,others)
  // The earlier traveller can nudge a parked neighbour. Account for
  // both motions before the relative chord is accepted.
  if(nearby&&(p.siteLane&&(site||p.plan||p.order)||p.landedSite&&p.pos!==old&&others.some(q=>q.siteLane)))
    passSite(p,others,old,p.sector,dt,time)
  else if(nearby&&sweep&&p.pos!==old&&!p.ride&&!p.platform&&!p.passenger)
    passSite(p,others,old,p.sector,dt,time,clearanceFor)
  if(handCross&&nearby&&sweep&&!local&&!p.siteLane&&!p.plan&&!p.ride&&!p.platform&&!p.passenger&&p.pos!==old&&!gone)crossClear(p,others,old,planned,p.sector,time,clearanceFor)
  if(currentSwarm&&here(p,5)&&crossesSwarm(old,p.pos)){
    const motion=sweep&&sub(p.pos,old)
    for(const rock of currentSwarm()){
      const r=rock.radius*1.08+.000074
      if(motion||length(sub(rock.pos,p.pos))<r)clear(p,rock.pos,r,old,motion&&sub(p.pos,old))
    }
  }
  if(rooms&&detailed)keepRoom(p,old)
  for (const b of bodies){
    if(!here(p,b.id))continue
    if(b.reference)continue
    if(b.kind==='station'){
      if(!p.plan)clearStation(p,old,time,dt)
      continue
    }
    let margin=clearance
    if(b.descent){
      const radial=sub(p.pos,b.pos)
      if(length(radial)<b.radius+.5)margin=b.id===1?stormFloor:ground(b,radial,length(radial)-b.radius-.0178)+eyeClearance
      // Escort steering follows the leader with a short lag. Keep the
      // transfer buffer while the leader rounds the far side of a planet.
      if(p.mode==='rendezvous'&&!p.escort?.lift&&p.following&&p.escort?.last&&length(sub(p.pos,p.escort.last))>.06)margin=Math.max(margin,clearance)
    }
    const attempted=p.pos
    clear(p,b.pos,b.radius+margin,old,sweep && sub(p.pos,old))
    // A swept collision or a tangential slide may land on a different
    // mountain from the originally requested endpoint. Evaluate the same
    // terrain field as the instruments at the actual contact direction.
    if(b.descent==='ground'&&attempted!==p.pos){
      const rel=sub(p.pos,b.pos),alt=length(rel)-b.radius
      if(alt<.05){
        const floor=ground(b,rel,alt-.0178)+eyeClearance
        if(alt<floor)clear(p,b.pos,b.radius+floor)
      }
    }
  }
  const walking=thresholds&&detailed&&p.mode==='manual'&&!p.plan&&!p.ride&&!p.passenger&&!p.platform&&!p.outer&&
    p.near===0&&p.agl<.0198&&thresholds.nearby(0,...sub(old,bodies[0].pos))&&nearWalk(thresholds,p,bodies[0],old)
  if(rooms&&detailed)keepRoom(p,old)
  if(detailed&&!p.plan&&!p.ride&&!p.passenger&&!p.platform&&bodies[p.near]?.descent==='ground'){
    sweepGround(p,old,bodies[p.near],planned)
    if(sweep)climbPace(p,old,bodies[p.near],Math.max(length(steered)*dt,length(sub(planned,old)),onward?length(onward):0))
  }
  const supported=p.pos
  if(detailed&&p.near===0&&slideCaves(p,old,bodies[0])&&p.plan)detach(p)
  if(p.ride&&!p.plan)flotilla.protect(p,old)
  else if(flotilla.enabled&&detailed)flotilla.crossing(p,old,dt,time)
  if(detailed&&!p.plan)clearPort(p,old)
  if(vehicles)slideVehicles(p,old,dt,vehicles)
  // The ring's walls can slide a ship back towards a neighbour it has just been
  // cleared from. Clear and slide again; if there is no place for both, it stays.
  if(p.wedge?.open&&!others.some(q=>q!==p&&length(sub(q.pos,p.pos))<.5*(radius+space(q))))p.wedge=null
  if(ringRoom&&vehicles?.lift&&others.some(q=>q!==p)){
    const tight=at=>others.some(q=>q!==p&&length(sub(q.pos,at))<clearanceFor(q)-1e-9)
    if(tight(p.pos)){
      for(let i=0;i<3&&tight(p.pos);i++){
        for(const q of others)if(q!==p){const safe=clearanceFor(q);if(safe)clear(p,q.pos,safe+1e-10)}
        slideVehicles(p,old,dt,vehicles)
      }
      const least=at=>Math.min(...others.filter(q=>q!==p).map(q=>length(sub(q.pos,at))))
      if(tight(p.pos)&&least(old)>least(p.pos)){
        // Wedged between wall and neighbour: glide the way that keeps clear of both, as far as the pilot steers that way
        const step=sub(planned,old),ways=ringWays.map(w=>[dot(w,step),w]).filter(w=>w[0]>.05*length(step)).sort((a,b)=>b[0]-a[0])
        let free=false
        for(const [far,w] of ways){
          p.pos=along(old,w,far);p.velocity=steered
          slideVehicles(p,old,dt,vehicles)
          if(!tight(p.pos)&&dot(sub(p.pos,old),step)>.3*far*far){p.velocity=mul(w,Math.max(0,dot(steered,w)));free=true;break}
        }
        if(!free){
          p.pos=old;p.velocity=ZERO
          if(!p.wedge||length(sub(p.wedge.at,old))>1e-6)p.wedge={at:old,time,open:p.wedge?.open}
          else if(time-p.wedge.time>.7)p.wedge.open=true
        }
      }
    }
  }
  // Attached riders use the moving floor and its own spacing through
  // the final step and reversal, even without a surveyed tram stop.
  const onPlatform=p.plan?.attached||p.plan?.stop&&p.plan.ingress?.supported
  const street=detailed&&!p.ride&&!p.passenger&&!p.platform&&!onPlatform
  if(street&&slideTown(p,old,others)&&p.plan)detach(p)
  // A cave or wall can redirect the last contact to a different slope.
  if(detailed&&p.pos!==supported&&restoreSupport(p)&&street){
    // At a sloped foundation, projecting onto the hillside can carry
    // the pilot back into a footing. The last clear pose is a safe
    // limit when the two surfaces leave no passage between them.
    for(let i=0;i<3&&slideTown(p,old,others);i++){
      if(p.plan)detach(p)
      if(!restoreSupport(p))break
      if(i===2)p.pos=old
    }
  }
  if(detailed&&local&&(p.mode==='manual'||p.escort?.urban))guardStreet(p,old,others,dt)
  if(guardHull&&detailed&&!(wayBack&&wayBack(p,old,bodies[p.near],dt,guardHull,others,clearanceFor,
    q=>{const b=bodies[p.near],r=sub(q,b.pos),h=length(r)-b.radius;return b.descent==='ground'?h-ground(b,r,h-.0178):h},
    q=>{const leg=siteLegs.get(q);return leg?.time===time&&leg.sector===p.sector?leg.from:q.pos}))){
    const requested=p.pos
    const held=guardHull(p,old,bodies[p.near],dt)
    // Only retry a step the hull actually redirected. A stop at a peer
    // or an unrelated surface must stay in force.
    if(held&&sideFree&&p.pos!==requested)sideFree(p,old,bodies[p.near],dt,guardHull)
    if(held&&cohort&&thresholds&&others.length){
      if(!nearby)siteLegs.set(p,{time,sector:p.sector,from:old})
      const prior=p.pos
      clearCohort(thresholds,p,bodies[p.near],old,dt,time,others,siteLegs,clearanceFor)
      if(prior!==p.pos&&p.pos!==old){
        const aimed=p.pos
        guardHull(p,old,bodies[p.near],dt)
        if(aimed!==p.pos){p.pos=old;p.velocity=ZERO}
      }
    }
  }
  if(detailed){
    activity(p,old,dt)
    if(!atCounter(p,old,dt)&&!townSuit(p,old,dt,bodies,tether.near(p))&&!transitSuit(p,old,dt)&&!closeFlight(p,old,dt,others))p.outfit=null
  }
  if(p.platform&&length(sub(p.pos,p.platform.pos))>.06e-6)p.platform=null
  if(detailed&&outer(p))clear(p,horizon.nadir.pos,horizon.safety,old,sweep&&sub(p.pos,old))
  if(civStand){const before=p.pos;civStand(p,bodies)
    if(sinkSwept&&detailed&&p.pos!==before&&p.pos!==old&&length(sub(p.pos,bodies[p.near].pos))<length(sub(old,bodies[p.near].pos)))guardHull(p,old,bodies[p.near],dt)}
  if(noWedge&&street&&!p.plan&&p.pos!==old&&p.agl<4e-6)wedgeStop(p,old,bodies[p.near],dt)
  // PERI_CIV_SPACE_OUT=1: Space alone always leads out. Whoever holds it and does not
  // rise for .7 s, under a slab or in a crack, is no longer held by the seams of the
  // ground. The keys of this very step decide; other people still hold him.
  const onlySpace=spaceOut&&p.keys.has('Space')&&!['KeyW','KeyA','KeyS','KeyD','KeyC','ControlLeft','ControlRight'].some(k=>p.keys.has(k))
  if(spaceOut&&!onlySpace)p.penned=0
  const letOut=onlySpace&&p.penned>.7
  if(walking&&letOut){
    if(cohort&&others.length){
      const held=p.pos
      if(!nearby)siteLegs.set(p,{time,sector:p.sector,from:old})
      clearCohort(thresholds,p,bodies[p.near],old,dt,time,others,siteLegs,clearanceFor)
      if(held!==p.pos&&length(sub(p.pos,old))<1e-10)p.velocity=ZERO
    }
  }else if(walking){
    crossThreshold(thresholds,p,bodies[p.near],old,dt,others,clearanceFor)
    underpass(thresholds,p,bodies[p.near],old,dt)
    if(cohort&&others.length){
      checkSeams(thresholds,p,bodies[p.near],old,dt)
      const held=p.pos
      if(!nearby)siteLegs.set(p,{time,sector:p.sector,from:old})
      clearCohort(thresholds,p,bodies[p.near],old,dt,time,others,siteLegs,clearanceFor)
      if(held!==p.pos)checkSeams(thresholds,p,bodies[p.near],old)
    }else checkSeams(thresholds,p,bodies[p.near],old,dt)
    // An earlier brake or terrain sweep may have returned the whole
    // requested move. Do not retain thrust that could burst on reversal.
    if(length(sub(p.pos,old))<1e-10&&length(p.velocity)>5e-7)p.velocity=ZERO
  }
  if(onlySpace&&walking&&!letOut){
    const o=bodies[p.near].pos
    p.penned=length(sub(p.pos,o))-length(sub(old,o))<.002e-6?(p.penned??0)+dt:0
  }
  if(handCross&&nearby&&sweep&&!(ringRoom&&vehicles?.lift)&&p.mode==='manual'&&!walking&&!p.siteLane&&!p.plan&&!p.ride&&!p.platform&&!p.passenger&&p.sector===crossFrom&&p.pos!==old&&!gone)crossLast(p,others,old,p.sector,time,clearanceFor)
  let delta=sub(p.pos,old)
  if(settling&&p.mode==='manual'){
    // A height correction is not thrust. Only expose the part of the
    // step the current pilot velocity could have produced.
    const distance=length(delta),travelled=length(p.velocity)*dt+(onward?length(onward):0)
    if(distance>travelled)delta=mul(delta,travelled/distance)
  }
  if(detailed&&p.mode==='approach')p.motion=mul(delta,1/dt)
  p.shutter=mul(delta,1e6/dt)
  p.speed=length(delta)/dt
  instruments(p,time)
}
// The first look at the forest after a server start takes 0.14 to 0.46 s, the first one at each further place up to 0.02 s, every later one 0.0003 s.
// So all places are looked at once while the server starts, before anyone is on it, and each spot where somebody may arrive gets its free place: up to 0.1 s for one in a wood.
if(curve.enabled){
  let ids=(process.env.PERI_SITES??'').split(',')
  if(ids[0]==='all')newSites.serve('/sites.json',{setHeader(){},end(s){ids=JSON.parse(s).map(s=>s.id)}})
  for(const s of ids.map(id=>newSites.find(id)))if(s?.body===0)try{trunksNear(mul(s.eye,1e6),8);if(!s.door)for(const o of newSites.atEach(s))siteVisit(o,0)}catch{}
}
if(curve.enabled)curve.warm(()=>{const p=spawn(1);instruments(p,20000);return p},(process.env.PERI_SITES??'').split(',').map(id=>newSites.find(id)).filter(Boolean).map(site=>siteVisit(site,0)),bodies,(id,n)=>id===1?0:surfaceHeight(id,n[0],n[1],n[2],null,1))
