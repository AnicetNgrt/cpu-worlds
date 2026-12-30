// PERI_RING_PACE=1: by hand near the ring city of the elevator, speed follows the distance to the nearest part of it, so that nobody shoots past.
// A ship that moves away from it may go up to four times as fast, so that leaving stays quick.
// Without the switch nothing here acts. It only ever lowers the speed; Shift multiplies it as everywhere else.
// The ring in metres round its own axis, as the server's solid ring (trunk-shape.mjs) has it: hull 45 to 46.14 km out, a lip on each side 42.1 to 46.7 km out, the trunk.
// The eight harbour piers and the ribs outside the hull exist only in the day version of the elevator: they count only while the solid ring has them too.
import {active,toLocal,x,up,z} from './tether.mjs'
import * as solid from './trunk-contact.mjs'
import {width} from './trunk-shape.mjs'
import {shape,ringRoom} from './ring-shape.mjs'
export const enabled=process.env.PERI_RING_PACE==='1'
export const piers=solid.extent>50000
const MID=8837000,out=(v,a,b)=>Math.max(a-v,0,v-b)
const PIERS=[[65,55600],[105,52300],[125,57100],[165,53500],[225,54300],[285,56500],[305,51900],[345,55100]].map(([g,end])=>[Math.cos(g*Math.PI/180),Math.sin(g*Math.PI/180),end])
export function room(a,h,c){
  const r=Math.hypot(a,c),w=1.05*width(MID+h)
  // Between the strands of the trunk a ship keeps the pace it has 300 m away from them.
  let d=Math.min(shape?ringRoom(a,h,c):Math.hypot(out(r,45000,46140),out(h,-4500,4500)),Math.hypot(out(r,42100,46700),out(Math.abs(h),4500,4900)),r>w?r-w:Math.min(w-r,300))
  if(piers&&r>40000){
    d=Math.min(d,Math.hypot(out(r,46000,47000),out(h,-5200,5200)))
    for(const [u,w,end] of PIERS)d=Math.min(d,Math.hypot(out(a*u+c*w,46000,end),out(c*u-a*w,-700,700),out(h,-900,4850)))
  }
  return d
}
// Game units a second, or Infinity where the ring is far away.
const dot=(p,q)=>p[0]*q[0]+p[1]*q[1]+p[2]*q[2],STEP=100
export function limit(p,way){
  if(!enabled||!active(p))return Infinity
  const [a,b,c]=toLocal(p.pos),h=b-MID
  if(Math.abs(h)>200000||Math.hypot(a,c)>250000)return Infinity
  const d=room(a,h,c),off=Math.max(0,Math.min(1,(room(a+STEP*dot(way,x),h+STEP*dot(way,up),c+STEP*dot(way,z))-d)/STEP))
  return (80+.6*d)*(1+3*off)*1e-6
}
