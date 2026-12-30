// Check the smoothed camera trajectory, including the space *between* its
// knots. Relative motion here uses the latest physical velocity at 40x.
// A conservative allowance covers the local acceleration before the next
// flight command. The live collision pass still uses actual positions.
const ease=x=>x<=0?0:x>=1?1:x*x*(3-2*x)
const zero=[0,0,0]
export function steerDebris(route,rocks,duration,center){
  if(route.length<3||!rocks.length)return 0
  const last=route.length-1,delta=duration/last
  const bands=[]
  for(let i=1;i<=last;i++){
    const a=route[i-1].pos,b=route[i].pos
    const x=a[0]-center[0],y=a[1]-center[1],z=a[2]-center[2]
    const u=b[0]-a[0],v=b[1]-a[1],w=b[2]-a[2]
    const t=Math.max(0,Math.min(1,-(x*u+y*v+z*w)/(u*u+v*v+w*w+1e-27)))
    if((x+t*u)**2+(y+t*v)**2+(z+t*w)**2<.088**2)bands.push(i)
  }
  if(!bands.length)return 0
  let bends=0
  for(let pass=0;pass<4;pass++){
    let count=0
    for(const rock of rocks){
      const o=rock.pos,r=rock.radius*1.08+.000074
      const speed=rock.travel||zero
      const vx=speed[0]*delta,vy=speed[1]*delta,vz=speed[2]*delta
      let min=Infinity,at=-1,x,y,z
      for(const i of bands){
        const a=route[i-1].pos,b=route[i].pos
        const dx=(a[0]-o[0])-vx*(i-1),dy=(a[1]-o[1])-vy*(i-1),dz=(a[2]-o[2])-vz*(i-1)
        const u=(b[0]-a[0])-vx,v=(b[1]-a[1])-vy,w=(b[2]-a[2])-vz
        const t=Math.max(0,Math.min(1,-(dx*u+dy*v+dz*w)/(u*u+v*v+w*w+1e-27)))
        const px=dx+t*u,py=dy+t*v,pz=dz+t*w,d=px*px+py*py+pz*pz
        if(d<min){
          min=d;at=i-1+t;x=px;y=py;z=pz
          if(d<1e-26){x=-v;y=u;z=0;if(x*x+y*y<1e-30)x=1}
        }
      }
      // Never change a destination, even when replanning on contact.
      const distance=Math.sqrt(min)
      const reach=r+.000084+.0000016*(at*delta)**2
      if(distance>=reach||at<=.15||last-at<=.15)continue
      const amount=(reach-distance+.000064)/Math.hypot(x,y,z)
      const span=Math.min(.215/delta,at,last-at)
      for(let j=Math.max(1,Math.floor(at-span));j<=Math.min(last-1,Math.ceil(at+span));j++){
        const d=amount*ease(1-Math.abs(j-at)/span)
        const a=route[j].pos
        route[j].pos=[a[0]+x*d,a[1]+y*d,a[2]+z*d]
      }
      count++
    }
    bends+=count
    if(!count)break
  }
  return bends
}
