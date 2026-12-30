// Rotation-only late presentation. All visible samples are part of one
// expanded, server-rendered perspective image. This code cannot generate
// translation, light, geometry, hidden pixels, or a new counted frame.
;(()=>{
'use strict'
const EPS=1e-10
const unit=[1,0,0,0]
function add(q,pitch,yaw){
  const n=Math.hypot(pitch,yaw)
  if(n<EPS)return q
  const s=Math.sin(n*.5)/n,a=pitch*s,b=yaw*s,c=Math.cos(n*.5)
  const [w,x,y,z]=q
  return [w*c-x*a-y*b,w*a+x*c-z*b,w*b+y*c+z*a,z*c+x*b-y*a]
}
// Columns of the target camera expressed in the source camera basis.
function basis(q,scale=1){
  const [w,x,y,z]=q
  const m=Math.hypot(x,y,z),angle=Math.atan2(m,w)*scale
  const sin=m>EPS?Math.sin(angle)/m:0
  const a=x*sin,b=y*sin,c=z*sin,t=Math.cos(angle)
  return [1-2*(b*b+c*c),2*(a*b+c*t),2*(a*c-b*t),
          2*(a*b-c*t),1-2*(a*a+c*c),2*(b*c+a*t),
          2*(a*c+b*t),2*(b*c-a*t),1-2*(a*a+b*b)]
}
// Inverse-projected rectangle. The homography is monotone along every
// visible line segment, so the four corner constraints suffice.
function covers(b,W,H,x,y){
  for(const u of [-x,x])for(const v of [-y,y]){
    const z=u*b[2]+v*b[5]+b[8]
    if(!(z>0&&Math.abs(u*b[0]+v*b[3]+b[6])<=W*z&&Math.abs(u*b[1]+v*b[4]+b[7])<=H*z))return false
  }
  return true
}
function solve(q,f,w,h){
  const scale=Math.max(w/1920,h/1080)
  const focus=f.h*scale/(2*f.tanHalf)
  // Two source pixels for filtering and one layout pixel for raster rounding.
  const pad=2+1/scale
  const W=(f.w*.5-pad)*scale/focus,H=(f.h*.5-pad)*scale/focus
  const x=w/(2*focus),y=h/(2*focus)
  let gain=1,b=basis(q)
  if(!covers(b,W,H,x,y)){
    let a=0,z=1
    for(let i=0;i<16;++i){
      const t=(a+z)*.5
      if(covers(basis(q,t),W,H,x,y))a=t
      else z=t
    }
    b=basis(q,gain=a)
  }
  // CSS has a downward Y axis. Preserve the optical center and use the
  // *same* focal length on each side. No magnification for an idle view.
  const matrix=[b[0],-b[3],0,b[6]/focus,-b[1],b[4],0,-b[7]/focus,0,0,1,0,focus*b[2],-focus*b[5],0,b[8]]
  return {b,gain,matrix,focus,scale}
}
function facing(f,b){
  const rotate=k=>[0,1,2].map(j=>f.right[j]*b[k]+f.up[j]*b[k+1]+f.forward[j]*b[k+2])
  return {...f,w:1920,h:1080,tanHalf:f.tanHalf*(1080/f.h),right:rotate(0),up:rotate(3),forward:rotate(6)}
}
function controller(){
  const queue=[]
  let picture=null,layer=null,camera=null,dirty=false,pose=null
  let accepted=0,clipped=0,immediate=0,firstEvent=0,revision=0
  let lastX=0,lastY=0
  const reset=()=>{
    picture=layer=camera=pose=null
    queue.length=0;dirty=false
    firstEvent=lastX=lastY=0
  }
  function input(seq,dx,dy){
    if(!dx&&!dy)return
    queue.push({seq,dx,dy})
    if(queue.length>512)queue.shift()
    dirty=true
  }
  function moved(t){
    if(!firstEvent)firstEvent=t
    dirty=true
  }
  function paint(dx,dy,changed){
    if(!picture||!layer)return false
    if(!dirty&&!changed&&lastX===innerWidth&&lastY===innerHeight)return false
    dirty=false
    const f=picture
    let rot=add(unit,f.guard[1],f.guard[0])
    for(const entry of queue)rot=add(rot,entry.dy,entry.dx)
    rot=add(rot,dy,dx)
    const w=lastX=innerWidth,h=lastY=innerHeight
    const info=solve(rot,f,w,h)
    const {gain,b,matrix,scale}=info
    const width=f.w*scale,height=f.h*scale
    const style=layer.style
    style.left=(w-width)*.5+'px';style.top=(h-height)*.5+'px'
    style.right=style.bottom='auto'
    style.width=width+'px';style.height=height+'px'
    style.transformOrigin='center'
    const turns=Math.hypot(rot[1],rot[2],rot[3])>EPS
    style.transform=turns?'matrix3d('+matrix.join(',')+')':'none'
    camera=facing(f,b)
    const at=performance.now()
    const lag=firstEvent?at-firstEvent:null
    if(turns){accepted++;if(gain<1)clipped++}
    if(lag!==null&&turns)immediate++
    pose={revision:++revision,frame:f.frame,rays:f.w*f.h,gain,turns,at,lag,
      center:[matrix[12]/matrix[15],matrix[13]/matrix[15]],count:queue.length,accepted,clipped,immediate}
    firstEvent=0
    return true
  }
  function display(f,node,dx,dy){
    if(!node||!Array.isArray(f.guard)||f.guard.length!==2||!f.guard.every(Number.isFinite)||
       f.w<=1920||f.h<=1080||!f.forward||!f.right||!f.up){
      picture=layer=camera=pose=null
      while(queue.length&&queue[0].seq<=f.seq)queue.shift()
      return
    }
    picture=f;layer=node
    while(queue.length&&queue[0].seq<=f.seq)queue.shift()
    paint(dx,dy,true)
  }
  return {paint,input,display,moved,reset,camera:f=>f===picture?camera:f,stats:()=>pose}
}
globalThis.periAim=Object.freeze({add,basis,covers,solve,facing,controller})
})()
