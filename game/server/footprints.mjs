// Coarse footprint of possible intersections for cost prediction. This
// is a dispatch hint only. The native integration is always the authority
// for visibility, ring phase, illumination and sub-pixel coverage.
const pole=[-.28,.94,.20]
const magnitude=Math.hypot(...pole)
const normal=pole.map(x=>x/magnitude)
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const sub=(a,b)=>[a[0]-b[0],a[1]-b[1],a[2]-b[2]]
const unit=(d,s)=>Math.max(0,Math.min(1,d/s))
export const features=36
export function footprint(c,nx,ny,target=new Float32Array(nx*ny*features)){
  const {forward,right,up,pos,tanHalf}=c
  const projected=a=>[dot(a,forward),dot(a,right),dot(a,up)]
  const bodies=c.bodies.map(body=>{
    const d=sub(body.pos,pos),r=body.radius,R=r+(body.id===1?.214:body.id===2?.007:.155)
    const l=dot(d,d),L=Math.sqrt(l),h=L-r
    const cap=l-Math.min(L-.000001,r)**2
    return {p:projected(d),r,rr:r*r,cap,air:l-R*R,id:body.id,d,L,h,unit:1/Math.max(1.e-6,L)}
  })
  const gas=bodies[1]
  const axis=projected(normal),height=dot(gas.d,normal),radius=Math.sqrt(Math.max(0,gas.L*gas.L-height*height))
  let closest=bodies[0]
  for(const a of bodies)if(a.h<closest.h)closest=a
  let k=0
  for(let y=0;y<ny;y++){
    const v=(1-(2*y+1)/ny)*tanHalf
    for(let x=0;x<nx;x++){
      const u=((2*x+1)/nx-1)*tanHalf*c.w/c.h
      const mul=1/Math.sqrt(1+u*u+v*v)
      const proj=p=>(p[0]+p[1]*u+p[2]*v)*mul
      let nearest=1.e6,id=-1,incidence=0,limb=1.e6,mist=0,gLen=0,gStart=1.e6,gEdge=0,gasHit=0
      for(const b of bodies){
        const t=proj(b.p)
        const q=t*t
        if(t<=0&&b.air>0)continue
        const reach=q-b.air
        const core=q-b.cap
        const entry=core>=0&&t>0?t-Math.sqrt(core):1.e6
        if(reach>0){
          const half=Math.sqrt(reach)
          const a=Math.max(0,t-half)
          const through=Math.max(0,Math.min(entry,t+half)-a)
          if(b.id===1){gLen=through;gStart=a;gEdge=(q-gas.L*gas.L)/b.rr+1;gasHit=+(core>0)}
          else if(b.id!==2&&b.id!==5)mist+=through
        }
        if(entry<nearest){
          nearest=entry
          id=b.id
          incidence=Math.sqrt(core)/b.r
        }
        if(t>0)limb=Math.min(limb,Math.abs(core)/b.rr)
      }
      const nd=proj(axis),plane=height/(Math.abs(nd)>1.e-8?nd:1.e-8)
      const pr2=gas.L*gas.L+plane*(plane-2*proj(gas.p))
      const crossed=plane>=0&&plane<=nearest&&pr2>18.94**2&&pr2<34.98**2
      const h=closest.h
      const low=1-unit(Math.max(0,h),.55)
      const descent=1-unit(Math.max(0,h),.034)
      const solar=proj(closest.p)*closest.unit
      const significant=gStart<nearest+.0001&&gLen>.00001
      // Partially covered tiles are smoothed by averaging these predictions
      // over stratified directions before learning the camera-wide scale.
      for(let j=0;j<6;j++)target[k++]=+(id===j)
      for(let j=0;j<5;j++)target[k++]=closest.id===j?low:0
      target[k++]=+(nearest>1.e5)
      target[k++]=incidence
      target[k++]=Math.log2(1+Math.max(0,nearest)*1.e5)
      target[k++]=Math.min(1,limb)
      target[k++]=Math.min(1,mist*.5)
      target[k++]=low
      target[k++]=descent
      target[k++]=Math.log2(1+Math.max(0,h)*1.e5)
      target[k++]=solar
      target[k++]=Math.abs(solar)
      target[k++]=+significant
      target[k++]=significant?gEdge:0
      target[k++]=significant?gLen:0
      target[k++]=significant?Math.min(7,gStart):0
      target[k++]=significant?gasHit:0
      target[k++]=+crossed
      target[k++]=crossed?Math.abs(nd):0
      target[k++]=crossed?Math.log2(1+plane*1.e6):0
      target[k++]=Math.min(1,Math.abs(height)*100)
      target[k++]=Math.min(1,Math.abs(radius-25))
      target[k++]=Math.min(1,Math.abs(height)*1.e4)
      target[k++]=Math.min(1,Math.abs(nd))
      target[k++]=+((radius<35&&radius>18.8)&&Math.abs(height)<.004)
      target[k++]=Math.min(1,Math.abs(gas.h)/3)
      target[k++]=Math.min(1,Math.max(0,nearest)*100)
    }
  }
  if(k!==target.length)throw Error('Incorrect dispatch footprint')
  return target
}
