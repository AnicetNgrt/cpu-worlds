// The ring city of the elevator lies half way between Pelagos and its moon. PERI_RING_UP=1; without it nothing here acts.
// Around it (150 km) a ship keeps the side it came upright on: otherwise the steering help rolls it over to the up of whichever body is nearer.
// Inside it the ground is the hull, and up is the way to its axis.
// guide(): the levelling help of a ship flown by hand. Full inside the ring, fading out over the rims, the hull and towards the trunk.
import {active,toLocal,up as line,x,z} from './tether.mjs'
export const enabled=process.env.PERI_RING_UP==='1'
const MID=8837000,soft=t=>{t=Math.max(0,Math.min(1,t));return t*t*(3-2*t)}
export function inside(p){
  if(!enabled||p.plan||!active(p))return null
  const [a,b,c]=toLocal(p.pos),h=Math.abs(b-MID);if(!(h<30000))return null
  const r=Math.hypot(a,c);if(r<20000||r>56000)return null
  const w=soft((r-20000)/18000)*soft((56000-r)/9000)*soft((30000-h)/21000)
  return w>0?{w,up:x.map((v,i)=>-(v*a+z[i]*c)/r)}:null
}
const along=v=>v[0]*line[0]+v[1]*line[1]+v[2]*line[2]
function side(p,g){
  if(!enabled)return g
  if(!p.plan&&active(p)){
    const [a,b,c]=toLocal(p.pos)
    if(Math.hypot(a,b-MID,c)<150000){
      const s=p.ringSide??=along(p.up)<0?-1:1
      return g?.normal&&s*along(g.normal)<0?{...g,normal:g.normal.map(v=>-v)}:g
    }
  }
  p.ringSide=null
  return g
}
export function guide(p,base){
  const g=side(p,base)
  const q=inside(p);if(!q)return g
  const t=Math.max(0,Math.min(1,(p.release||0)/.37)),hold=p.autoLevel===false?0:1-t*t*(3-2*t),was=g?.assist??0
  const share=hold>0?Math.min(1,was/hold)*(1-q.w):0,v=q.up.map((u,i)=>u*q.w+(g?.normal?.[i]??0)*share),l=Math.hypot(...v)
  const out={...g,normal:l>1e-6?v.map(u=>u/l):q.up,assist:was+(hold-was)*q.w,ease:1-.7*q.w}     // ease: the roll takes its time, about 37 degrees a second
  if(g?.transport)out.transport=g.transport*(1-q.w)
  return out
}
