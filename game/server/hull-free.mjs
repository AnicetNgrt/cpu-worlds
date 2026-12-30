// PERI_CIV_HULL_FREE=1: retry blocked walking steps under low roofs without crossing a wall. Without the switch this file does nothing.
// How they got caught (23 December, sledge town, 5 of 100 ships): nose first into a gap lower than a standing person. No key moved them, Space neither; only R and the menu.
// 1. In a low gap the ground pushes the pilot up to standing height, the roof over him refuses it, and the hull guard (civ-hull.mjs) gives back the whole step, the sideways part as well: no key moves him.
// Then the step he asked for is tried again without the push, level and at walking pace, through the same guard. It leads through nothing: what the guard refuses stays refused.
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
export const sideFree=process.env.PERI_CIV_HULL_FREE==='1'?(p,old,body,dt,guard)=>{
  const k=p.thrustInput;if(!k||!k[0]&&!k[2])return
  const d=[p.pos[0]-old[0],p.pos[1]-old[1],p.pos[2]-old[2]];if(dot(d,d)>1e-20)return            // he moved more than .1 mm
  const x=[old[0]-body.pos[0],old[1]-body.pos[1],old[2]-body.pos[2]],l=Math.sqrt(dot(x,x)),u=[x[0]/l,x[1]/l,x[2]/l]
  let w=[0,1,2].map(i=>p.right[i]*k[0]+p.forward[i]*k[2]);const e=dot(w,u);w=w.map((v,i)=>v-e*u[i]);const s=Math.sqrt(dot(w,w));if(s<.1)return
  const step=1.5e-6*dt/s,held=p.pos;p.pos=[old[0]+w[0]*step,old[1]+w[1]*step,old[2]+w[2]*step];guard(p,old,body,dt)
  const n=[p.pos[0]-old[0],p.pos[1]-old[1],p.pos[2]-old[2]];if(dot(n,n)<1e-20)p.pos=held
}:null
