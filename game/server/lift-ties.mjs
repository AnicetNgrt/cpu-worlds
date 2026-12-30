// Support geometry in the material frame of a 192 m bracket or an end
// collar. The projected tubes match lift::View::hoops and anchor.
// The pressure cars pass through the open bore of each large flange.
const {min,max,abs,hypot,sqrt}=Math
const clearance=.162
function assembly(gate,anchor){
  const rods=[]
  function run(a,b,r,inner=0){
    const dx=b[0]-a[0],dy=b[1]-a[1],dz=b[2]-a[2]
    const len=hypot(dx,dy,dz),outer=r+clearance
    rods.push({x:a[0],y:a[1],z:a[2],i:dx/len,j:dy/len,k:dz/len,len,
      rad:outer*outer,hole:max(0,inner-clearance)**2,
      X:min(a[0],b[0])-outer,Y:min(a[1],b[1])-outer,Z:min(a[2],b[2])-outer,
      U:max(a[0],b[0])+outer,V:max(a[1],b[1])+outer,W:max(a[2],b[2])+outer})
  }
  function stack(x,z,y,h,r,inner){run([x,y,z],[x,y+h,z],r,inner)}
  for(const s of [-1,1]){
    const x=9.4*s
    if(anchor){
      stack(x,0,-2.71,3.75,6.79,4.71)
      stack(x,0,-2.81,.54,6.94,4.72)
      stack(x,0,.65,.81,6.19,4.72)
      stack(x,0,-.86,.25,6.93,6.72)
      stack(x,0,-3.28,1.36,1.093)
      stack(x,0,-3.58,.32,.871)
      stack(x,0,-3.86,.30,.469)
      const foot=x-5.67*s
      run([foot,-3,0],[.91*s,-3,0],.68)
      for(const d of [-1,1]){
        run([foot,-3,0],[foot,-1.19,6.12*d],.462)
        run([foot,-3.51,0],[foot,-1.66,6.12*d],.157)
        run([x,-3,5.42*d],[x,-3,6.51*d],.52)
      }
      stack(.91*s,0,-3.67,4.74,.76)
      run([-15,-.45,6.12*s],[15,-.45,6.12*s],.62)
      continue
    }
    const z=5.82*s
    run([-15,0,z],[15,0,z],.37)
    run([-15,-.94,z],[15,-.94,z],.106)
    for(const d of [-1,1]){
      run([0,0,z],[4.07*d,6.6,0],.23)
      run([0,-.94,z],[14.7*d,0,z],.075)
      run([x,0,5.8*d],[x,8,5.4*d],.27)
      for(const j of [-3.6,3.6])stack(x+j,4.4*d,-2.16,4.36,.41)
    }
    stack(x,0,-1.23,2.1,5.83,4.71)
    stack(x,0,-.8,.24,5.98,4.71)
    stack(x,0,.8,.42,5.71,4.71)
    if(!gate)continue
    stack(x,0,-10,8.7,6.7,4.71)
    stack(x,0,-11,1.9,6.92,4.71)
    stack(x,0,-5,.56,6.96,4.71)
    run([x+5.25*s,-7,0],[s*26,-7,0],2.4)
    for(const [a,b,r] of [[-19,26,4.3],[-13,4,4.55],[-8,2,4.51],[7,9,2.9],[16,10,.5],[26,1.2,.72]])stack(24*s,0,a,b,r)
    for(const d of [-1,1]){
      const foot=x+4.02*s
      stack(foot,d*4.02,11.03,1.95,.71)
      stack(foot,d*4.02,12.51,.21,.745)
      run([foot,-7,d*4.02],[24*s,-16,d*3.62],.45)
      run([foot,12,d*4.02],[24*s,-2,d*3.62],.52)
      run([24*s,-7,0],[24*s,-7,18*d],1.6)
      stack(24*s,16*d,-12,16,3.8)
      stack(24*s,16*d,1.5,2,4.1)
    }
  }
  return rods
}
const brackets=assembly(false,false),galleries=assembly(true,false),ends=assembly(false,true)
export function terminalTie(a,b,site){
  const s=site===1?1:-1
  if(max(s*a[1],s*b[1])<58||min(s*a[1],s*b[1])>65)return false
  return ties([a[0],a[1]-63*s,a[2]],[b[0],b[1]-63*s,b[2]],site)
}
export function insideTie(a,type){
  const forms=type===0?brackets:type===3?galleries:ends
  for(const r of forms){
    const x=a[0]-r.x,y=(type===2?-a[1]:a[1])-r.y,z=a[2]-r.z
    const h=x*r.i+y*r.j+z*r.k
    if(h< -clearance||h>r.len+clearance)continue
    const d=max(0,x*x+y*y+z*z-h*h)
    if(d<=r.rad&&d>=r.hole)return true
  }
  return false
}
// Intersect the interval inside the two end caps with the outer tube,
// then subtract the inner interval. This keeps both directions clear
// through the centre and also returns the inward-facing contact normal.
export function ties(a,b,type,hit={}){
  const mirror=type===2?-1:1
  const dx=b[0]-a[0],dy=(b[1]-a[1])*mirror,dz=b[2]-a[2]
  const x=a[0],y=a[1]*mirror,z=a[2]
  const loX=min(x,b[0]),hiX=max(x,b[0]),loY=min(y,y+dy),hiY=max(y,y+dy),loZ=min(z,b[2]),hiZ=max(z,b[2])
  const forms=type===0?brackets:type===3?galleries:ends
  let found=false
  for(const r of forms){
    if(hiX<r.X||loX>r.U||hiZ<r.Z||loZ>r.W||hiY<r.Y||loY>r.V)continue
    const px=x-r.x,py=y-r.y,pz=z-r.z
    const h=px*r.i+py*r.j+pz*r.k,v=dx*r.i+dy*r.j+dz*r.k
    let low=-Infinity,high=hit.fraction??1
    if(abs(v)<1e-12){
      if(h< -clearance||h>r.len+clearance)continue
    }else{
      const p=(-clearance-h)/v,q=(r.len+clearance-h)/v
      low=min(p,q);high=min(high,max(p,q))
      if(low>high||high<0)continue
    }
    const u=px-r.i*h,w=py-r.j*h,s=pz-r.k*h
    const X=dx-r.i*v,Y=dy-r.j*v,Z=dz-r.k*v
    const A=X*X+Y*Y+Z*Z,B=X*u+Y*w+Z*s,C=u*u+w*w+s*s
    let across=-Infinity,inner=false
    if(A<1e-16){
      if(C>r.rad||C<r.hole)continue
    }else{
      const disc=B*B-A*(C-r.rad)
      if(disc<=0)continue
      const root=sqrt(disc)
      across=(-B-root)/A
      high=min(high,(-B+root)/A)
      if(high<0||max(across,low)>high)continue
      if(r.hole){
        const d=B*B-A*(C-r.hole)
        if(d>0){
          const q=sqrt(d),start=(-B-q)/A,end=(-B+q)/A
          const at=max(0,across,low)
          if(at>=start&&at<end){across=end;inner=true}
        }
      }
    }
    const f=max(across,low)
    if(f< -1e-8||f>high||f>=(hit.fraction??1))continue
    let nx,ny,nz
    if(low>across){
      const sign=v>0?-1:1
      nx=r.i*sign;ny=r.j*sign;nz=r.k*sign
    }else{
      const k=(inner?-1:1)/sqrt(inner?r.hole:r.rad)
      nx=(u+f*X)*k;ny=(w+f*Y)*k;nz=(s+f*Z)*k
    }
    if(nx*dx+ny*dy+nz*dz>=-1e-9)continue
    hit.fraction=max(0,f)
    hit.normal=[nx,ny*mirror,nz]
    found=true
  }
  return found
}
