// The elevator car as numbers: timetable, place, turn, door, room. Port of civ-cable-ride.hpp and trunk.hpp (agent "cable" keeps
// both; test/ride-same.py compares). Metres and the player's seconds, in the elevator's own axes: the same x, up, z and zero as tether.mjs.
import {readFileSync,existsSync} from 'node:fs'
import {join as joinRideAsset} from 'node:path'
import * as tether from './tether.mjs'
import {shape as ringShape,exact as ringWalls} from './ring-shape.mjs'
import * as trunk from './trunk-contact.mjs'
import {Room} from './room.mjs'
const {PI,sin,cos,exp,min,max,hypot,atan2}=Math
const clamp=(v,a,b)=>min(b,max(a,v))

// trunk.hpp: the bundle's width and the six lanes
const S={cruise:900,mantle:1500,mantleOver:900e3,foot:500,footOver:40e3,top:9942102.08,knot:260e3,part:1060,partOver:60e3,ring:8846e3,open:9500,openOver:34e3}
const rope=h=>S.cruise+S.mantle*exp(-h/S.mantleOver)+S.foot*exp(-h/S.footOver)
function width(h){const d=(h-S.ring)/S.openOver,e=max(0,S.top-S.knot-h);return rope(h)+S.part*exp(-e/S.partOver)+S.open*exp(-d*d)}
const gap=[0,1,3,4,6,7]
export const lanes=6
// From next16 on the drawing has the lanes on the other side of the axis (z reversed); the solid trunk says which one is in.
const turn=trunk.piers>0?-1:1
const laneAngle=lane=>turn*2*PI*(gap[lane]+.5)/9
function laneOff(h){const q=clamp((h-(S.top-S.knot))/60e3,0,1),u=q*q*(3-2*q);return 80+width(h)*(1-u)+.42*rope(h)*u}

// Stops {seconds, height, speed or -1}: monotone cubic through every key, never backwards
class Timetable{
  constructor(k,turn0,turn1){
    Object.assign(this,{k,turn0,turn1});const n=k.length,v=this.v=[],step=i=>k[i+1][0]-k[i][0],rise=i=>(k[i+1][1]-k[i][1])/step(i)
    for(let i=0;i<n;i++){let q=k[i][2]
      if(q<0){const a=2*step(i)+step(i-1),b=step(i)+2*step(i-1),l=rise(i-1),r=rise(i);q=l*r>0?(a+b)/(a/l+b/r):0}
      if(i)q=min(q,3*rise(i-1));if(i+1<n)q=min(q,3*rise(i));v[i]=q}
  }
  get end(){return this.k.at(-1)[0]}
  height(t){const {k,v}=this;let i=0;while(i+2<k.length&&t>=k[i+1][0])i++;const s=k[i+1][0]-k[i][0],u=clamp((t-k[i][0])/s,0,1)
    return k[i][1]+(k[i+1][1]-k[i][1])*u*u*(3-2*u)+s*(v[i]*u*(1-u)*(1-u)-v[i+1]*u*u*(1-u))}
  roll(t){const q=clamp((t-this.turn0)/(this.turn1-this.turn0),0,1);return PI*q*q*q*(q*(6*q-15)+10)}
}
const last=S.top-15.5e3
const full=new Timetable([[0,12e3,0],[6,12.03e3,-1],[12,12.35e3,-1],[24,14.3e3,-1],[42,25e3,-1],[62,90e3,-1],[84,420e3,-1],[104,1000e3,5200],[136,3600e3,-1],[166,7900e3,-1],[180,8790e3,-1],[188,8842e3,-1],[192,8845.7e3,-1],[196,8846e3,0],[224,8846e3,0],[228,8846.3e3,-1],[232,8850e3,-1],[240,8902e3,-1],[256,9500e3,-1],[272,9860e3,-1],[284,last-6e3,-1],[291,last-250,-1],[296,last,0]],200,220)
function glide(k,h1,rate=.65,first=5){
  const [t0,h0]=k.at(-1),D=h1-h0,off=t=>first*(exp(rate*t)-1-rate*t);let T=Math.log(D/2/first)/rate;for(let i=0;i<40;i++)T-=(off(T)-D/2)/(first*rate*(exp(rate*T)-1))
  const n=Math.ceil(T);for(let i=1;i<=n;i++)k.push([t0+T*i/n,h0+off(T*i/n),-1]);for(let i=n-1;i>0;i--)k.push([t0+2*T-T*i/n,h1-off(T*i/n),-1]);k.push([t0+2*T,h1,0])
}
const short=(()=>{const k=[[0,12e3,0]];glide(k,S.ring);const a=k.at(-1)[0];k.push([a+8,k.at(-1)[1],0]);glide(k,last);return new Timetable(k,a+.5,a+7.5)})()
export const tables={full,short}

// The car. It rolls over about the axis that points away from the trunk, so its arms stay on the rails. side x up = out.
export function placed(lane,h,roll){
  const a=laneAngle(lane),r=laneOff(h),c=cos(roll),q=sin(roll),side=[sin(a),0,-cos(a)]
  return {at:[r*cos(a)-turn*70*sin(a),h,r*sin(a)+turn*70*cos(a)],side:[side[0]*c,q,side[2]*c],up:[-side[0]*q,c,-side[2]*q],out:[cos(a),0,sin(a)]}
}
// The room with everything in it: cabins.bin, made by tools/cabin.py from the solids and passengers of civ-cable-car.hpp
const file=(process.env.PERI_CIV_RIDE_ROOT?joinRideAsset(process.env.PERI_CIV_RIDE_ROOT,'cabins.bin'):new URL('./cabins.bin',import.meta.url)),rooms=new Map()
if(existsSync(file)){const raw=readFileSync(file);for(let i=0;i<raw.length;){const type=raw.readInt32LE(i),seed=raw.readInt32LE(i+4),n=raw.readInt32LE(i+8),far=new Float32Array(n*n);i+=16;for(let k=0;k<n*n;k++)far[k]=raw[i+k]*.005;i+=n*n;rooms.set(type+'.'+seed,new Room({x0:-21.2,z0:-21.2,cell:.1,nx:n,nz:n,far}))}}
// Free seats of each car, made with the car's own form: type seed eye(3) stand(2) yaw
const chairs=(process.env.PERI_CIV_RIDE_ROOT?joinRideAsset(process.env.PERI_CIV_RIDE_ROOT,'seats.txt'):new URL('./seats.txt',import.meta.url)),seats=new Map()
if(existsSync(chairs))for(const l of readFileSync(chairs,'utf8').split('\n')){if(!l||l[0]==='#')continue;const [t,s,x,y,z,a,b,yaw]=l.split(' ').map(Number),id=t+'.'+s;if(!seats.has(id))seats.set(id,[]);seats.get(id).push({eye:[x,y,z],stand:[a,b],yaw})}
const roomOf=c=>rooms.get(c.type+'.'+c.seed)
// Worked out beforehand by tools/cabin-ways.mjs: the way to the door from every place (a search takes 0.1 s, too long for one tick) and the film's corners
const ready=(process.env.PERI_CIV_RIDE_ROOT?joinRideAsset(process.env.PERI_CIV_RIDE_ROOT,'cabin-ways.bin'):new URL('./cabin-ways.bin',import.meta.url)),films=new Map()
if(existsSync(ready)){const raw=readFileSync(ready),n=raw.readInt32LE(0),head=JSON.parse(raw.toString('utf8',4,4+n));let i=4+n;for(const q of head){const room=rooms.get(q.id);if(room&&room.nx*room.nz===q.size){room.known={goal:q.goal,next:raw.subarray(i,i+q.size)};films.set(q.id,q.film)}i+=q.size}}
const cues=[[0,2.5,15,1.62,2.75,.10],[.05,2.2,17.6,1.62,2.35,.25],[.12,1.1,18.4,1.62,.9,-.18],[.22,.5,17.6,1.62,.30,-.32],[.34,-.2,16.2,1.25,-.10,-.42],[.55,-.9,17.8,1.62,-1.3,.55],[.64,-.5,17.8,1.62,-.7,.10],[.78,-.2,18.4,1.62,-.2,-.25],[1,.4,18.4,1.62,.45,-.30]]
// The film's way through one car: from the door to each of its places in turn, round chairs and people. Made once a car, then only read.
export function filmOf(c){
  const id=c.type+'.'+c.seed;let q=films.get(id);if(q)return q
  const room=roomOf(c),b=PI/panes[c.type],stops=[[0,[17.8*sin(b),17.8*cos(b)],1.62,PI+b,0],...cues.slice(3).map(([s,a,r,e,yaw,pitch])=>[s,[r*sin(a),r*cos(a)],e,yaw,pitch])]
  for(let i=1;i<stops.length;i++){const n=room.near(...stops[i][1]);stops[i][1]=room.node(n)}
  q=stops.map((v,i)=>{if(!i)return {...v,way:null};const way=room.way(stops[i-1][1],v[1])??[stops[i-1][1],v[1]],s=[0];for(let k=1;k<way.length;k++)s.push(s[k-1]+hypot(way[k][0]-way[k-1][0],way[k][1]-way[k-1][1]));return {...v,way,s}})
  films.set(id,q);return q
}
function film(c,t,end){
  const q=filmOf(c),s=clamp(t/end,0,1);let i=1;while(i+1<q.length&&s>=q[i][0])i++
  const a=q[i-1],b=q[i],u=clamp((s-a[0])/(b[0]-a[0]),0,1),w=u*u*u*(u*(6*u-15)+10),l=b.s.at(-1)*w;let k=1;while(k+1<b.s.length&&b.s[k]<l)k++
  const v=b.s[k]>b.s[k-1]?(l-b.s[k-1])/(b.s[k]-b.s[k-1]):1,p=b.way[k-1],r=b.way[k],mix=(x,y)=>x+(y-x)*w
  return {eye:[p[0]+(r[0]-p[0])*v,mix(a[2],b[2]),p[1]+(r[1]-p[1])*v],yaw:mix(a[3],b[3]),pitch:mix(a[4],b[4])}
}
const panes=[26,34,20]                                   // lounge, benches, dining car
// The hall at the lower stop, docked to the car's door: RingHall of civ-cable-stop.hpp with its front open (|u| < 3). Its axes are the car's, turned by
// half a pane: u along the wall, up, r outwards. hall.bin is read out of its solids and people by tools/hall.cpp. It stands still, like the car that waits there.
const plan=(process.env.PERI_CIV_RIDE_ROOT?joinRideAsset(process.env.PERI_CIV_RIDE_ROOT,'hall.bin'):new URL('./hall.bin',import.meta.url)),toDoor=[0,1.62,23.5],mouth=[0,1.62,31],air=[0,1.62,46]
const floorOf=goal=>{const raw=readFileSync(plan),nx=raw.readInt32LE(0),nz=raw.readInt32LE(4),far=new Float32Array(nx*nz);for(let k=0;k<nx*nz;k++)far[k]=raw[20+k]*.005
  const room=new Room({x0:raw.readFloatLE(8),z0:raw.readFloatLE(12),cell:Math.fround(raw.readFloatLE(16)),nx,nz,far}),q=room.near(goal[0],goal[2]);room.known={goal:q,next:Room.steps(room,q)};return room}
const floors=existsSync(plan)?{door:floorOf(toDoor),mouth:floorOf(mouth)}:null
function hall(c){
  if(!floors||c.type)return null                          // drawn for the lounge car only
  const f=placed(c.lane,tables[c.table].height(0),0),b=PI/26,s=sin(b),q=cos(b)
  return {at:f.at,side:f.side.map((v,i)=>v*q-f.out[i]*s),up:f.up,out:f.side.map((v,i)=>v*s+f.out[i]*q),room:floors.door,out_:floors.mouth,door:toDoor,mouth,air}
}
export function door(type=0){const b=PI/panes[type],at=r=>[r*sin(b),1.62,r*cos(b)];return [at(23.5),at(20.6),at(17.8)]}

export const car={
  kind:'cable',world:0,sector:0,waits:true,run:6,enter:5,enabled:tether.enabled&&rooms.size===9&&films.size===9,
  // A lane that nobody else rides in or is on his way to; null while all six are taken, because two cars in one lane could meet.
  // The same lane and kind always give the same car (id, seed), so the renderer can keep its finished room.
  start(wish={},taken=[]){
    const lane=[0,1,2,3,4,5].find(n=>!taken.some(c=>c?.lane===n)),type=[0,1,2].includes(wish.type)?wish.type:0
    return lane===undefined?null:{id:type*lanes+lane,lane,table:wish.table==='short'?'short':'full',type,seed:1+lane%3,way:'up'}
  },
  valid:c=>!!c&&Number.isInteger(c.lane)&&c.lane>=0&&c.lane<lanes&&!!tables[c.table]&&[0,1,2].includes(c.type),
  end:c=>tables[c.table].end,
  pose(c,clock){const q=tables[c.table];return placed(c.lane,q.height(clock),q.roll(clock))},
  // For the renderer: which car, how high, how far rolled over
  wire(c,clock){const q=tables[c.table];return {lane:c.lane,type:c.type,seed:c.seed,height:q.height(clock),roll:q.roll(clock)}},
  toWorld:tether.toGlobal,
  turn:([a,b,c])=>[0,1,2].map(i=>tether.x[i]*a+tether.up[i]*b+tether.z[i]*c),
  door:c=>door(c.type),room:roomOf,hall,seats:c=>seats.get(c.type+'.'+c.seed)??[],
  // Not while the car rolls over: the platform outside doesn't turn with it
  next(c,clock){return exits(c).find(e=>e.to>=clock)??null},
  view:(c,clock)=>film(c,clock,tables[c.table].end)
}
const ring=!tether.lineOnly&&!!ringShape&&!!ringWalls
function exits(c){const q=tables[c.table],stop=q===full?196:q.turn0-.5,go=q===full?224:q.turn1+.5
  // The retired line and a missing collision hall both rule out a ring stop.
  return [...(ring?[{name:'Ring city',from:stop,to:q.turn0},{name:'Ring city',from:q.turn1,to:go}]:[]),{name:'Caldera',from:q.end,to:Infinity}]}
