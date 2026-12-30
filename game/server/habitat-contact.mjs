// Collision broad phase for a person-sized, vertical support volume with
// 33 cm radial clearance and eyes 1.77 m above the soles. Direction vectors
// and major hull dimensions come from the same C++ build as rendered solids.
import {hulls as solenne} from './habitat-walls.mjs'
import {hulls as reach} from './habitat-quays.mjs'
import {hulls as ravel} from './habitat-bulkheads.mjs'
export function region(a,{offset=.77,radius=.33,half=.67}={}){
const margin=offset+radius+half
let root
const norm=Math.hypot
function index(){
  const columns=a.length/24
  const items=Array.from({length:columns},(_,k)=>{
    const i=24*k
    const radius=j=>Math.abs(a[i+6+j])*a[i+3]+Math.abs(a[i+9+j])*a[i+4]+Math.abs(a[i+12+j])*a[i+5]
    return {i,ex:radius(0),ey:radius(1),ez:radius(2)}
  })
  function partition(begin,end){
    let x=1e9,y=1e9,z=1e9,X=-1e9,Y=-1e9,Z=-1e9
    for(let k=begin;k<end;k++){
      const {i,ex,ey,ez}=items[k]
      x=Math.min(x,a[i]-ex);X=Math.max(X,a[i]+ex)
      y=Math.min(y,a[i+1]-ey);Y=Math.max(Y,a[i+1]+ey)
      z=Math.min(z,a[i+2]-ez);Z=Math.max(Z,a[i+2]+ez)
    }
    const node={x,y,z,X,Y,Z,left:null,right:null,list:null}
    if(end-begin>8){
      const axis=Y-y>Math.max(X-x,Z-z)?1:X-x>Z-z?0:2
      const sorted=items.slice(begin,end).sort((u,v)=>a[u.i+axis]-a[v.i+axis])
      for(let j=begin;j<end;j++)items[j]=sorted[j-begin]
      const middle=(begin+end)>>1
      node.left=partition(begin,middle)
      node.right=partition(middle,end)
    }else node.list=items.slice(begin,end).map(k=>k.i)
    return node
  }
  return root=partition(0,columns)
}
function test(i,p,hit,rider){
  const u=p[0]-a[i],v=p[1]-a[i+1]-(rider?offset:0),w=p[2]-a[i+2]
  const x=a[i+6]*u+a[i+7]*v+a[i+8]*w
  const y=a[i+9]*u+a[i+10]*v+a[i+11]*w
  const z=a[i+12]*u+a[i+13]*v+a[i+14]*w
  const h=a[i+3],j=a[i+4],k=a[i+5],kind=a[i+15]
  // The three pairs of box faces are unit vectors in this frame.
  // Retain X, Y, Z as the tie order for a contact on an edge.
  if(kind===0){
    const dx=Math.abs(x)-h-(rider?radius+half*Math.abs(a[i+7]):0)
    const dy=Math.abs(y)-j-(rider?radius+half*Math.abs(a[i+10]):0)
    const dz=Math.abs(z)-k-(rider?radius+half*Math.abs(a[i+13]):0)
    const best=Math.max(dx,dy,dz)
    if(hit){
      const axis=dx===best?6:dy===best?9:12
      const direction=(axis===6?x:axis===9?y:z)<0?-1:1
      hit[0]=direction*a[i+axis]
      hit[1]=direction*a[i+axis+1]
      hit[2]=direction*a[i+axis+2]
      hit[3]=i/24
    }
    return best
  }
  let best=-Infinity,cx=0,cy=0,cz=0
  function plane(fx,fy,fz,d){
    const value=(fx*x+fy*y+fz*z-d)
    const py=a[i+7]*fx+a[i+10]*fy+a[i+13]*fz
    const inv=1/Math.sqrt(fx*fx+fy*fy+fz*fz)
    const limit=value*inv-(rider?radius+half*Math.abs(py)*inv:0)
    if(limit>best){
      best=limit
      if(hit){
        cx=(a[i+6]*fx+a[i+9]*fy+a[i+12]*fz)*inv
        cy=py*inv
        cz=(a[i+8]*fx+a[i+11]*fy+a[i+14]*fz)*inv
      }
    }
  }
  const Y=y<0?-1:1
  if(kind===1||kind===2){
    if(kind===1)plane(0,Y,0,j)
    const lengthSq=x*x/(h*h)+(kind===2?y*y/(j*j):0)+z*z/(k*k)
    if(lengthSq<1e-14)plane(1,0,0,h)
    else plane(x/(h*h),kind===2?y/(j*j):0,z/(k*k),Math.sqrt(lengthSq))
  }else{
    plane(0,Y,0,j)
    const width=a[i+16],depth=a[i+17],slope=a[i+18],pitch=a[i+19]
    const ox=a[i+20],oz=a[i+21],bevel=a[i+22],change=a[i+23]
    // The clipping planes agree with Surface::hull, including tilted sides.
    for(let sx=-1;sx<=1;sx+=2){
      plane(sx/h,-(slope+sx*ox)/j,0,width)
      plane(0,-(pitch+sx*oz)/j,sx/k,depth)
      for(let sz=-1;sz<=1;sz+=2)
        plane(sx/h,-(slope+pitch+sx*ox+sz*oz-change)/j,sz/k,width+depth-bevel)
    }
  }
  if(hit){hit[0]=cx;hit[1]=cy;hit[2]=cz;hit[3]=i/24}
  return best
}
function near(p,limit,rider,hit=null){
  const x=p[0],y=p[1],z=p[2],offset=rider?margin:0
  const buffer=hit?[0,0,0,0]:null
  function measure(b){
    const w=offset+Math.max(0,limit)
    if(x<b.x-w||x>b.X+w||y<b.y-w||y>b.Y+w||z<b.z-w||z>b.Z+w)return
    if(b.list){
      for(const i of b.list){
        const d=test(i,p,buffer,rider)
        if(d<limit){
          limit=d
          if(hit)for(let k=0;k<4;k++)hit[k]=buffer[k]
        }
      }
    }else{measure(b.left);measure(b.right)}
  }
  measure(root??index())
  return limit
}
function localGap(point,rider=false,hit=null,limit=3800){
  const range=Math.max(1,norm(...point)-4320)
  return range>512?range:near(point,limit,rider,hit)
}
// Certify a proposed camera shortcut against the same expanded convex
// hulls used for manual motion. At each probe test() gives a separating
// support plane. Skip the entire open half-space in one step. Unresolved
// grazing contacts keep the surveyed route, never an unchecked shortcut.
function clearSegment(start,end,contact=null){
  const d=end.map((x,i)=>x-start[i]),hit=[0,0,0,0],point=[0,0,0]
  function visit(b){
    let lo=0,hi=contact?.fraction??1
    for(let i=0;i<3;i++){
      const s=start[i],v=d[i],a=(i===0?b.x:i===1?b.y:b.z)-margin,z=(i===0?b.X:i===1?b.Y:b.Z)+margin
      if(Math.abs(v)<1e-12){
        if(s<a||s>z)return true
      }else{
        lo=Math.max(lo,((v>0?a:z)-s)/v)
        hi=Math.min(hi,((v>0?z:a)-s)/v)
        if(lo>hi)return true
      }
    }
    if(!b.list)return visit(b.left)&&visit(b.right)
    for(const i of b.list){
      let u=lo
      for(let j=0;j<10;j++){
        for(let k=0;k<3;k++)point[k]=start[k]+u*d[k]
        const gap=test(i,point,hit,true)
        const speed=-(hit[0]*d[0]+hit[1]*d[1]+hit[2]*d[2])
        if(gap<=1e-6){
          // A route may begin or finish with feet touching the deck.
          // Admit a separating support plane only when the whole chord
          // stays on its clear side, within 20 micrometres of rounding.
          if(!contact){
            if(gap>=-.00002&&(1-u)*speed<=.00002)break
            return false
          }
          // A foot resting on a floor is free to move across or away
          // from it. Only a closing plane can constrain a velocity.
          if(speed>1e-8&&u<(contact.fraction??1)){
            contact.fraction=u
            contact.normal=hit.slice(0,3)
          }
          break
        }
        if(speed<=0||gap>(hi-u)*speed+1e-6)break
        if(j===9&&!contact)return false
        u+=gap/speed
      }
    }
    return true
  }
  return visit(root??index())&&!contact?.normal
}
function moveInCity(before,target,project){
  const delta=before.map((v,k)=>target[k]-v)
  const movement=norm(...delta)
  if(near(target,movement+2,true)>movement+.011)return target
  const steps=Math.max(1,Math.min(192,Math.ceil(movement/.23)))
  const increment=delta.map(v=>v/steps)
  const point=before.slice(),normal=[0,0,0,0]
  for(let i=0;i<steps;i++){
    for(let k=0;k<3;k++)point[k]+=increment[k]
    for(let repeat=0;repeat<6;repeat++){
      const gap=near(point,.01,true,normal)
      if(gap>-.000012)break
      const [x,y,z]=normal
      point[0]-=x*gap;point[1]-=y*gap;point[2]-=z*gap
      project(x,y,z,increment)
    }
  }
  return point
}
// First-flight route solving must not build the city tree in a live
// simulation tick. Start the detailed server with all three indices ready.
if(process.env.SURFACE==='1')index()
return {localGap,moveInCity,clearSegment}
}
export const {localGap,moveInCity,clearSegment}=region(solenne)
export const {localGap:havenGap,moveInCity:moveInHaven,clearSegment:clearHaven}=region(reach)
export const {localGap:ravelGap,moveInCity:moveInRavel,clearSegment:clearRavel}=region(ravel)
