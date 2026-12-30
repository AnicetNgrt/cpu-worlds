// Target velocity, current velocity and position all use the same local
// chart. A turn leaves some momentum across the pilot's new line of travel.
// Dampen this component separately, keeping thrust along that line intact.
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
export function accelerate(p,target,rate,dt,command){
  const pos=p.pos,v=p.velocity
  const square=dot(target,target)
  if(command&&!dot(command,command))rate=18
  const gain=-Math.expm1(-dt*rate)
  // A wall slide or cable correction can deliberately change the velocity
  // bearing. Preserve that controller's damping throughout its manoeuvre.
  const split=command&&square>1e-26&&dot(command,target)>.999999*Math.sqrt(square)
  const projection=split?dot(v,target)/square:0
  const side=split?-Math.expm1(-dt*14):gain
  const step=gain/rate
  const slide=split?side/14-step:0
  const next=[0,0,0],velocity=[0,0,0]
  for(let i=0;i<3;i++){
    const across=v[i]-target[i]*projection
    next[i]=pos[i]+target[i]*dt+(v[i]-target[i])*step+across*slide
    velocity[i]=v[i]+(target[i]-v[i])*gain+across*(gain-side)
  }
  p.pos=next
  p.velocity=velocity
}
