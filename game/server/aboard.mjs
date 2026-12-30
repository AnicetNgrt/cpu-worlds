// Riding inside anything that moves. One rider's state is p.aboard: plain numbers only.
// A maker hands in one object without any state of its own (cable-car.mjs: a car of one's own; gondola.mjs: a line with a timetable):
//   kind, world, sector   what it is, the body and the flight chart it belongs to
//   run                   metres straight out from the door (or from the waiting point) that are free
//   start(wish,taken)     a vehicle for this rider: a small plain object, or null;  valid(car)
//   pose(car,clock,time)  {at,side,up,out} in the maker's own axes, metres, side x up = out; or null
//   toWorld(point), turn(direction)   from those axes to the flight chart (1 = 1000 km)
//   door(car,clock)       three eye points in the vehicle's axes: outside, on the sill, inside
//   next(car,clock)       {name,from,to} on the clock: the stop he is in, or the next one; or null
//   room(car)             the floor to walk on, with everything that stands on it (room.mjs)
//   hall(car)             optional, waits:true: {at,side,up,out,room,out_,door,mouth,air} the hall he starts from, in the maker's axes; points in its own
//   seats(car)            [{eye:[x,y,z],stand:[x,z],yaw}] free seats, optional
//   view(car,clock)       {eye,yaw,pitch} the film camera until the rider takes over, optional
// Two sorts:
//   waits:true    his own car: it leaves when he is inside and stands still at a stop while he gets off;  end(car) length of the ride
//   waits:false   a line everybody sees: it keeps its timetable. He waits on the platform until a car opens its doors.
//     now()                 the timetable's clock, seconds, the same for everybody
//     place(car)            {at,side,up,out,eye} the waiting point on the platform, in the maker's axes
//     call(car,clock)       number of a car that stands there with open doors for some seconds more, or -1; it becomes car.n
// Clock and all speeds here count the PLAYER's seconds: at 30x time speed a ride is the same ride.
import {car as cable} from './cable-car.mjs'
import {BODY} from './room.mjs'
export const enabled=true
const kinds=new Map()
export const define=v=>kinds.set(v.kind,v)
for(const v of [cable])if(v.enabled)define(v)

const {PI,min,max,hypot}=Math,ZERO=[0,0,0]
const WALK=1.5,BRISK=3,TURN=1.2,REACH=30,SIT=1.24,STAND=1.62,STEP=3.5
const clamp=(v,a,b)=>min(b,max(a,v)),ease=u=>{u=clamp(u,0,1);return u*u*u*(u*(6*u-15)+10)}
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2],sub=(a,b)=>a.map((v,i)=>v-b[i]),mix=(a,b,u)=>a.map((v,i)=>v+(b[i]-v)*u),len=v=>hypot(...v)
const cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]],unit=v=>{const l=len(v);return v.map(x=>x/l)}
const wrap=a=>a-2*PI*Math.round(a/(2*PI)),fine=v=>v.every(Number.isFinite)
const ahead=(yaw,pitch)=>[Math.sin(yaw)*Math.cos(pitch),Math.sin(pitch),Math.cos(yaw)*Math.cos(pitch)]
const facing=v=>[Math.atan2(v[0],v[2]),Math.asin(clamp(v[1]/len(v),-1,1))]

// A vehicle or a platform in the flight chart: a point and three directions, or null
function chart(v,q){
  if(!q||![q.at,q.side,q.up,q.out].every(fine))return null
  return {at:v.toWorld(q.at),side:v.turn(q.side),up:v.turn(q.up),out:v.turn(q.out)}
}
const frame=(v,car,clock,time)=>chart(v,v.pose(car,clock,time))
const turned=(f,d)=>[0,1,2].map(i=>f.side[i]*d[0]+f.up[i]*d[1]+f.out[i]*d[2])
const world=(f,e)=>{const d=turned(f,e);return f.at.map((v,i)=>v+d[i]*1e-6)}
const inside=(f,d)=>[dot(d,f.side),dot(d,f.up),dot(d,f.out)]
const local=(f,pos)=>inside(f,sub(pos,f.at)).map(x=>x*1e6)

// What the browser may ask for: a kind and a few wishes. The vehicle itself is chosen here.
export function request(wish){
  const v=enabled&&wish&&typeof wish.kind==='string'?kinds.get(wish.kind):null
  return v?{kind:v.kind,wish:{table:wish.table,type:wish.type,line:wish.line,stop:wish.stop},car:v.start(wish)}:null
}
// Once, when the way there begins: a vehicle that no other rider has, or a waiting point
export function hold(p,board,others=[]){
  const v=kinds.get(board?.kind);if(!v)return false
  const taken=others.filter(q=>q!==p&&q.id!==p.id).map(q=>q.aboard??q.boarding).filter(b=>b?.kind===v.kind).map(b=>b.car)
  const car=v.start(board.wish,taken);if(!car){board.car=null;return false}   // all taken: no door to go to
  board.car=car;p.boarding={kind:v.kind,car};return true
}
// The camera path's goal, for now or for any later moment. No side effects.
export function door(board,time,rate=1){
  const v=kinds.get(board?.kind);if(!v||!v.valid(board.car))return null
  if(!v.waits){                                         // the waiting point: it stands still, and there is no hurry
    const q=v.place(board.car),f=chart(v,q);return f?{world:v.world,sector:v.sector,pos:world(f,q.eye),up:f.up,ahead:f.out,focus:world(f,[0,1.4,8]),run:v.run,velocity:ZERO,open:Infinity}:null
  }
  const h=v.hall?.(board.car),g=h&&chart(v,h)
  // In front of the hall's open side, looking in
  if(g)return {world:v.world,sector:v.sector,pos:world(g,h.air),up:g.up,ahead:g.out.map(x=>-x),focus:world(g,h.door),run:v.run,velocity:ZERO,open:Infinity}
  const f=frame(v,board.car,0,time);if(!f)return null
  const [from,sill]=v.door(board.car)
  return {world:v.world,sector:v.sector,pos:world(f,from),up:f.up,ahead:unit(turned(f,sub(sill,from))),focus:f.at,run:v.run,velocity:ZERO,open:Infinity}
}
// The path has arrived: from here on the rider belongs to the vehicle or to its platform. False if he isn't there.
export function board(p,order,time){
  const v=kinds.get(order?.kind);if(!enabled||!v||!v.valid(order.car)||p.outer||p.sector!==v.sector)return false
  const spot=v.waits?null:v.place(order.car),h=v.waits?v.hall?.(order.car):null,f=h?chart(v,h):spot?chart(v,spot):frame(v,order.car,0,time);if(!f)return false
  const start=local(f,p.pos),gate=h?[h.air,h.mouth]:spot?[spot.eye]:v.door(order.car)
  if(len(sub(start,gate[0]))>REACH)return false
  const look=spot?[0,0]:facing(sub(gate[1],gate[0]))
  p.aboard={kind:v.kind,car:order.car,clock:spot?v.now():0,rate:1,pace:0,phase:h?'hall':spot?'wait':'in',s:0,path:h?[start,h.mouth]:spot?[start,spot.eye]:[start,...gate.slice(1)],eye:start,yaw:look[0],pitch:look[1],
    from:{ahead:inside(f,p.forward),up:inside(f,p.up)},turn:0,move:[0,0],own:false,sits:false,seat:-1,leave:false,was:[],frame:f,lost:0,stay:0}
  p.boarding=null;p.order=p.plan=p.following=p.escort=p.platform=p.passenger=p.terminal=p.ticket=p.town=null
  p.mode='cabin';p.velocity=ZERO;p.pressed.clear();p.dx=p.dy=p.lookLeft=0
  return true
}
// For the renderer: which car, where on its way, and how many times faster than its timetable it moves (0 while it stands).
// Known from the moment the way there begins ('wait'), so that its room can be made in time.
export function car(p){
  const a=p.aboard,b=p.boarding
  return a?{kind:a.kind,...a.car,clock:a.clock,pace:a.pace,phase:a.phase}:b?{kind:b.kind,...b.car,clock:0,pace:0,phase:'wait'}:null
}

const span=path=>path.slice(1).reduce((s,q,i)=>s+len(sub(q,path[i])),0)
function along(path,s){for(let i=1;i<path.length;i++){const l=len(sub(path[i],path[i-1]));if(s<=l||i===path.length-1)return l?mix(path[i-1],path[i],min(1,s/l)):path[i];s-=l}return path.at(-1)}
// A walk along points with a soft start and end. True once it is done.
function stroll(a,dt,pace,least=0){
  const all=span(a.path),T=max(.4,least,1.5*all/pace);a.s=min(1,a.s+dt/T);a.eye=along(a.path,all*a.s*a.s*(3-2*a.s));return a.s>=1
}
// Round everything that stands in the room. The eye rises to standing height within the first metre.
function walk(a,room,to){
  const way=room?.way([a.eye[0],a.eye[2]],[to[0],to[2]])??[[a.eye[0],a.eye[2]],[to[0],to[2]]],low=a.eye[1]
  let s=0;a.path=way.map(([x,z],i)=>{if(i)s+=hypot(x-way[i-1][0],z-way[i-1][1]);return [x,i===way.length-1?to[1]:low+(STAND-low)*min(1,s),z]});a.path[0]=a.eye.slice();a.s=0
}
// Whoever broke off half on a seat or while leaving one stands in the bench: first to the nearest free floor
function free(a,room){
  if(!room||room.clear(a.eye[0],a.eye[2])>=BODY-.01)return
  const n=room.near(a.eye[0],a.eye[2]);if(n<0)return
  const [u,w]=room.node(n);a.path=[a.eye,[u,STAND,w]];a.s=0;a.move=[0,0]
}
function release(p,why){
  if(why)console.warn('Ride ended:',why)
  p.aboard=null;p.mode='manual';p.velocity=ZERO
}

// One tick for a rider. Always leaves a finite eye inside the vehicle, on its sill, at its door or on its platform.
export function ride(p,dt,time,others=[]){
  const a=p.aboard,v=kinds.get(a.kind)
  if(!v||!v.valid(a.car))return release(p,'unknown vehicle')
  const key=k=>Number(p.keys.has(k)||p.pressed.has(k)),hit=k=>key(k)&&!a.was.includes(k)
  // The same reading of the mouse as in flight: a pointer sample is spread over its own time
  const part=p.lookLeft<=dt+1e-10?1:dt/p.lookLeft,dx=p.dx*part,dy=p.dy*part;p.dx-=dx;p.dy-=dy;p.lookLeft=part===1?0:p.lookLeft-dt
  const yaw=dx+(key('ArrowRight')-key('ArrowLeft'))*dt*1.45,pitch=dy+(key('ArrowDown')-key('ArrowUp'))*dt*1.35
  const x=key('KeyD')-key('KeyA'),z=key('KeyW')-key('KeyS'),fast=key('ShiftLeft')||key('ShiftRight')
  const ask=hit('Space'),sit=hit('KeyC')||hit('ControlLeft')||hit('ControlRight')
  const anew=['KeyW','KeyA','KeyS','KeyD'].some(hit)       // a walking key newly pressed, not one still held
  a.was=['Space','KeyC','ControlLeft','ControlRight','KeyW','KeyA','KeyS','KeyD'].filter(k=>p.keys.has(k));p.pressed.clear()
  // Outside. Whoever still holds a walking key would shoot off at flight speed: he stands until it is up, then flight begins
  if(a.phase==='done'){
    p.velocity=p.motion=p.shutter=ZERO;p.speed=0;a.pace=0;p.dx=p.dy=p.lookLeft=0;p.pressed.clear()
    if(p.order||!p.keys.size)release(p)
    return
  }
  const began=a.clock,gate=a.phase==='wait'?null:v.door(a.car,a.clock)
  if(yaw||pitch){if(!a.own&&a.phase==='ride')a.sits=a.eye[1]<1.43;a.own=true;   // whom the film left sitting stays seated when he looks around
    a.yaw=wrap(a.yaw+yaw);a.pitch=clamp(a.pitch-pitch,-1.5,1.5);a.look=null}
  if(!v.waits){                                          // the common clock; small differences are caught up unseen
    const late=v.now()-a.clock-dt;a.clock+=dt+(Math.abs(late)>2?late:clamp(late,-.03*dt,.03*dt))
  }

  if(a.phase==='hall'){                                  // the hall at the lower stop: his car waits until he goes through its door
    const h=v.hall(a.car),room=h.room;a.turn=min(1,a.turn+dt)
    if(p.order&&!a.leave){a.leave=true;a.own=true;a.goal=-1;a.path=null}      // chose another place: out through the open side
    if(anew&&a.leave){a.leave=false;p.order=null;a.path=null}
    if(ask&&!a.leave){a.own=true;a.goal=a.goal===1?-1:1;a.path=null}          // Space: to the car, once more: stay
    if((x||z)&&a.eye[2]<=h.mouth[2]+.01){a.own=true;a.goal=-1;if(!a.leave)a.path=null}
    if(yaw||pitch)a.own=true
    a.stay=a.path||a.own?0:a.stay+dt;if(a.stay>2.5&&a.goal!==1){a.goal=1}     // whoever only watches is led on by the film
    const aim=a.leave?h.mouth:h.door
    if(a.path){
      const done=stroll(a,dt,a.leave?min(8,max(BRISK,span(a.path)/6)):a.eye[2]>h.mouth[2]?5:WALK*1.2)
      if(!a.own||a.leave||a.goal===1){const [y,t]=[a.leave?0:PI,0],d=wrap(y-a.yaw);if(!(yaw||pitch)){a.yaw=wrap(a.yaw+clamp(2*d,-1,1)*dt);a.pitch+=clamp(t-a.pitch,-.5*dt,.5*dt)}}
      if(done){a.path=null;if(a.leave&&a.eye[2]>=h.air[2]-.01){a.phase='done';a.hallOut=true}}
    }else if(a.leave){
      if(a.eye[2]>=h.mouth[2]-.05&&Math.abs(a.eye[0])<2.5){a.path=[a.eye,h.air];a.s=0}else walk(a,h.out_,h.mouth)
    }else if(a.goal===1&&hypot(a.eye[0]-aim[0],a.eye[2]-aim[2])>.3)walk(a,room,aim)
    else if(!x&&!z&&hypot(...a.move)<1e-3)a.move=[0,0]
    else{
      const l=hypot(x,z)||1,pace=fast?BRISK:WALK,s=Math.sin(a.yaw),c=Math.cos(a.yaw),k=1-Math.exp(-9*dt),goal=[(x*c+z*s)*pace/l,(z*c-x*s)*pace/l]
      a.move=a.move.map((m,i)=>m+(goal[i]-m)*k);const [ex,ez]=room.slide(a.eye[0],a.eye[2],a.move[0]*dt,a.move[1]*dt);a.eye=[ex,STAND,ez]
      if(ez>32.3&&a.move[1]>0){a.leave=true;a.goal=-1}                         // walked out of the open side
    }
    if(a.phase==='hall'&&!a.leave&&!a.path&&hypot(a.eye[0]-h.door[0],a.eye[2]-h.door[2])<1&&(a.goal===1||a.move[1]<-.2)){
      const f=frame(v,a.car,0,time),from=a.frame,d=ahead(a.yaw,a.pitch)
      if(f){const [y,t]=facing(inside(f,turned(from,d))),g=v.door(a.car,0);a.eye=local(f,p.pos);a.yaw=y;a.pitch=t;a.frame=f;a.turn=1;a.phase='in';a.s=0;a.own=false;a.goal=-1;a.move=[0,0];a.stay=0;a.path=[a.eye,g[1],g[2]];a.look=[y,facing(sub(g[1],g[0]))[0]]}
    }
  }else if(a.phase==='wait'){                                  // on the platform, until a car opens its doors
    a.turn=min(1,a.turn+dt);if(a.s<1)stroll(a,dt,WALK)
    if(ask||p.order||x||z){a.phase='done'}
    else if(a.s>=1){
      const n=v.call(a.car,a.clock)
      if(n>=0){
        const from=a.frame,d=ahead(a.yaw,a.pitch);a.car={...a.car,n}
        const f=frame(v,a.car,a.clock,time)
        if(f){const [y,t]=facing(inside(f,turned(from,d))),g=v.door(a.car,a.clock);a.eye=local(f,p.pos);a.yaw=y;a.pitch=t;a.frame=f;a.turn=1;a.phase='in';a.s=0;a.path=len(sub(a.eye,g[0]))>.6?[a.eye,...g]:[a.eye,g[1],g[2]];a.look=[y,facing(sub(g[1],g[0]))[0]]}
        else a.car={...a.car,n:-1}
      }
    }
  }else if(a.phase==='in'){                              // through the door; the keys rest, looking is free
    a.turn=min(1,a.turn+dt);if(a.look)a.yaw=a.look[0]+wrap(a.look[1]-a.look[0])*ease(a.s*1.4)
    if(stroll(a,dt,v.enter??WALK,a.look?min(4.5,2.5*Math.abs(wrap(a.look[1]-a.look[0]))):0)){a.phase='ride';a.path=null;a.look=null}
  }else if(a.phase==='out'){
    if(a.look)a.yaw=a.look[0]+wrap(a.look[1]-a.look[0])*ease(a.s*1.6)
    if(stroll(a,dt,WALK,a.look?min(v.waits?6:3,2.9*Math.abs(wrap(a.look[1]-a.look[0]))):0))a.phase='done'
  }else{
    const room=v.room?.(a.car),end=v.waits?v.end(a.car):Infinity
    // Space or a new wish in the menu: to the door, and off at the next stop. Walking takes it back.
    const before=a.leave;if(ask){a.leave=!a.leave;if(!a.leave){a.path=null;free(a,room)}}
    if(p.order)a.leave=true
    if(anew&&a.leave&&!ask){a.leave=false;p.order=null;a.path=null;a.stay=0;free(a,room)}
    if(a.leave)a.own=true                                // whoever has walked to the door doesn't jump back into the film
    const next=v.next(a.car,a.clock),here=next&&a.clock>=next.from-1e-9&&a.clock<=next.to-(v.waits?-1e-9:STEP)
    if(v.waits){
      // A new destination can't wait three minutes: the car hurries to the next stop and slows down before it
      const left=next?max(0,next.from-a.clock):0,wish=p.order&&a.leave?clamp(left/4,1,16):1
      a.rate+=clamp(wish-a.rate,-a.rate*2*dt,a.rate*1.2*dt);if(wish===1&&Math.abs(a.rate-1)<.02)a.rate=1
      let clock=min(end,a.clock+dt*a.rate)
      if(a.leave&&next){
        if(clock>=next.from)clock=max(a.clock,next.from)   // never past the stop, however long one tick is
        if(here)clock=a.clock                              // it stands until he is out
      }
      a.clock=clock
      if(a.clock>=end&&!a.leave&&(a.stay+=dt)>8)a.leave=true   // the end of the line
    }else if(p.order&&(!next||next.from-a.clock>30))return release(p)   // a line can't hurry for one rider: his journey begins where he sits
    const film=!a.own&&!a.leave&&v.view?.(a.car,a.clock)
    if(a.leave){
      a.move=[0,0];a.sits=false;a.seat=-1;a.goal=-1;if(!before)a.path=null      // no old way to a seat goes on
      // On the way to the door the view turns to it, a radian a second at most, unless he is looking round himself
      a.calm=yaw||pitch?0:(a.calm??1)+dt
      if(a.calm>.5){const d=wrap(facing(sub(gate[0],gate[1]))[0]-a.yaw);a.yaw=wrap(a.yaw+clamp(2*d,-1,1)*dt)}
      if(len(sub(a.eye,gate[2]))>=.05){
        if(!a.path)walk(a,room,gate[2])
        stroll(a,dt,span(a.path)>12?BRISK:WALK)
      }else if(here){a.phase='out';a.path=[a.eye,gate[1],gate[0]];a.s=0;a.look=[a.yaw,facing(sub(gate[0],gate[1]))[0]]}
    }else if(film){a.path=null;a.eye=film.eye;a.yaw=wrap(film.yaw);a.pitch=film.pitch}
    else if(a.seat>=0||a.goal>=0){                      // to a free seat, on it, and up again
      const list=v.seats(a.car),q=list[max(a.seat,a.goal??-1)]
      // Over the last metre and a half, and on the seat until it is done, he turns to look the way the seat faces, unless he looks round himself
      if(yaw||pitch)a.face=false;if(q&&a.face&&hypot(q.eye[0]-a.eye[0],q.eye[2]-a.eye[2])<1.5){const d=wrap(q.yaw-a.yaw);a.yaw=wrap(a.yaw+clamp(3*d,-1.2,1.2)*dt);if(a.seat>=0&&Math.abs(d)<.02)a.face=false}
      if(!q||(x||z||sit)&&a.seat>=0){                    // up: to the standing point in front of it
        a.goal=-1;a.seat=-1;a.sits=false;if(q){a.path=[a.eye,[q.stand[0],STAND,q.stand[1]]];a.s=0}
      }else if(a.goal>=0){
        if(anew){a.goal=-1;a.path=null;free(a,room)}
        else if(stroll(a,dt,WALK)){a.seat=a.goal;a.goal=-1;a.sits=true;a.path=null}
      }
    }else if(a.path){if(stroll(a,dt,WALK))a.path=null}   // still getting up
    else{
      if(sit){
        a.own=true;const list=v.seats?.(a.car)??[],busy=others.filter(q=>q!==p&&q.aboard?.kind===a.kind&&q.aboard.car.n===a.car.n&&q.aboard.car.line===a.car.line).map(q=>max(q.aboard.seat??-1,q.aboard.goal??-1))
        let best=-1,low=2.2;if(!a.sits)list.forEach((q,i)=>{const d=hypot(q.stand[0]-a.eye[0],q.stand[1]-a.eye[2]);if(d<low&&!busy.includes(i)){low=d;best=i}})
        if(best>=0){const q=list[best];walk(a,room,[q.stand[0],STAND,q.stand[1]]);a.path.push(q.eye);a.goal=best;a.face=true;a.move=[0,0]}
        else a.sits=!a.sits
      }
      if(!a.path)free(a,room)
      if(!a.path){
        if(x||z)a.own=true
        const l=hypot(x,z)||1,pace=(fast?BRISK:WALK),s=Math.sin(a.yaw),c=Math.cos(a.yaw),k=1-Math.exp(-9*dt)
        const goal=[(x*c+z*s)*pace/l,(z*c-x*s)*pace/l];a.move=a.move.map((m,i)=>m+(goal[i]-m)*k);if(!x&&!z&&hypot(...a.move)<1e-3)a.move=[0,0]
        const [ex,ez]=a.move[0]||a.move[1]?room.slide(a.eye[0],a.eye[2],a.move[0]*dt,a.move[1]*dt):[a.eye[0],a.eye[2]]
        a.eye=[ex,a.eye[1]+clamp(((a.sits?SIT:STAND)-a.eye[1])*(1-Math.exp(-5*dt)),-.8*dt,.8*dt),ez]
      }
    }
  }
  a.pace=(a.clock-began)/dt
  // Where that is in the world. Without a valid place the last one holds: never open space.
  const f=a.phase==='wait'||a.phase==='hall'||a.hallOut||a.phase==='done'&&!(a.car.n>=0)&&!v.waits?a.frame:frame(v,a.car,a.clock,time)
  if(f){a.frame=f;a.lost=0}
  else if((a.lost+=dt)>5)return release(p,a.kind+' has no place any more')
  const old=p.pos,g=a.frame;p.pos=world(g,a.eye)
  let to=ahead(a.yaw,a.pitch),up=[0,1,0]
  if(a.turn<1){const u=ease(a.turn);to=unit(mix(a.from.ahead,to,u));up=mix(a.from.up,up,u)}
  p.forward=unit(turned(g,to));p.right=unit(cross(turned(g,up),p.forward));p.up=cross(p.forward,p.right)
  const step=sub(p.pos,old);p.velocity=ZERO;p.motion=ZERO;p.shutter=step.map(q=>q*1e6/dt);p.speed=len(step)/dt
  if(a.phase==='done'&&(p.order||!p.keys.size))release(p)
}

// ---- The way there is an ordinary trip to a place whose arrival point is the car's door; from there on ride() has the pilot.
export const ready=enabled&&kinds.size>0
const DOOR='elevator-car-'
export const order=()=>({dest:0,low:true,town:true,board:{kind:'cable',wish:{}}})
function doorSite(b,time){
  const d=door(b,time);if(!d)return null
  return {id:DOOR+b.car.lane,body:d.world,door:{eye:d.pos,aim:d.focus,up:d.up},floats:true,radius:30}
}
// The arrival as the town route wants it, exactly at this rider's own door: no berths above each other
export function visit(s,body){
  const {eye,aim,up}=s.door,off=len(sub(eye,body.pos))
  return {id:s.id,site:s.id,body:body.id,eye,aim,up,entry:eye,route:off+.012}
}
// On waking after a restart: does he still sit where he sat? Then nobody may set him down or push him aside: a metre throws him out of the car.
// If his ride is over, or this release has no such car or has it elsewhere, he is an ordinary pilot from here on and goes through the usual set-down.
export function wake(p){
  const a=p.aboard;if(!a)return false
  try{
    const v=ready&&kinds.get(a.kind),q=v&&v.valid(a.car)&&p.sector===v.sector&&!p.outer&&a.phase!=='done'&&a.frame&&fine(a.eye)?a.phase==='hall'?chart(v,v.hall?.(a.car)):a.phase==='wait'?chart(v,v.place(a.car)):frame(v,a.car,a.clock,0):null
    // The same place and the same directions as before the restart, to 5 cm at the seat, and he himself on it
    if(q&&len(sub(world(q,a.eye),p.pos))<5e-8&&len(sub(q.up,a.frame.up))<1e-3&&len(sub(q.out,a.frame.out))<1e-3)return true
  }catch{}
  p.aboard=null;if(p.mode==='cabin')p.mode='manual';p.velocity=p.motion=p.shutter=ZERO;p.speed=0
  return false
}
export function steer(fly,{instruments,old}){
  return function(p,dt,others,time){
    if(p.resetRequested)p.aboard=p.boarding=null
    // A server without the ride lets its pilot fly on and keeps this state unread. Whoever is no longer where his seat was has left the car.
    if(p.aboard&&(p.sector!==0||!p.aboard.frame||len(sub(world(p.aboard.frame,p.aboard.eye),p.pos))>1e-6)){p.aboard=null;if(p.mode==='cabin')p.mode='manual'}
    if(p.aboard){if(dt>0){ride(p,min(.1,dt),time,others);instruments(p,time)}return}
    if(p.order?.board&&(!p.order.site||!p.boarding&&String(p.order.site.id).startsWith(DOOR))){
      p.order.site=null
      // All six lanes taken, or no door: today's car
      if(hold(p,p.order.board,others))p.order.site=doorSite(p.order.board,time)
      if(!p.order.site){p.boarding=null;p.order=old()}
    }
    fly(p,dt,others,time)
    if(!p.boarding)return
    const at=DOOR+p.boarding.car.lane
    if(p.landedSite===at&&p.mode==='habitat'&&!p.order&&!p.plan){
      const b=p.boarding;if(board(p,b,time))p.landedSite=null;else p.boarding=null
    }else if(![p.order,p.plan?.yard?.order,p.plan?.landing?.order].some(o=>o?.site?.id===at)&&p.town?.site!==at&&p.plan?.town?.site!==at)p.boarding=null       // he flew off or chose something else
  }
}
// Everybody's cars for one picture: the viewer's own first. Null while nobody rides.
export function cars(p,clients){
  const list=[]
  for(const q of [p,...clients.map(c=>c.p).filter(q=>q!==p)]){
    const a=q.aboard??q.boarding;if(!a?.car||a.kind!=='cable'||a.phase==='done')continue
    list.push({...kinds.get('cable').wire(a.car,q.aboard?a.clock:0),own:q===p,waiting:!q.aboard})
  }
  return list.length?list:null
}
