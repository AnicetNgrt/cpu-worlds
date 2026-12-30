// Positive ranges identify a suit outside a fixed service frame.
// Halting at the last phase keeps a planted rider's feet still.
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
export function wearSuit(p,old,dt,tag,up,grounded){
  const u=cross(Math.abs(up[1])<.82?[0,1,0]:[1,0,0],up)
  const scale=1/Math.hypot(...u)
  const east=u.map(v=>v*scale),south=cross(east,up)
  const motion=p.pos.map((v,i)=>(v-old[i])*1e6)
  const dx=dot(motion,east),dz=dot(motion,south)
  const distance=Math.hypot(dx,dz)
  const pace=distance/Math.max(.0001,dt)
  const moving=grounded&&pace>=.039&&pace<=19
  const speed=moving?Math.min(3.21,pace):0
  const stride=Math.max(.85,Math.min(1.48,.57+.57*speed))
  const previous=p.outfit?.[0]??0
  const cycle=previous<0?Math.max(0,(-previous%1-.25)*2):previous%1
  const phase=(cycle+(moving?distance/stride:0))%1
  const x=moving?dx:dot(p.forward,east),z=moving?dz:dot(p.forward,south)
  const heading=x*x+z*z>1.e-10?Math.atan2(x,z):previous>=tag&&previous<=tag+1?p.outfit[2]:0
  p.outfit=[tag+phase,speed,heading]
  return true
}
