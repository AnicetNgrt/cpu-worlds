// PERI_CIV_RING_SHAPE=FILE: the ring city of the elevator as it is drawn, instead of one smooth drum. FILE comes out of the ring's own source (make-table.py).
// Each of the 360 segments is a grid of cells along the ring and across the land; a cell holds the solid pieces of its column as distances from the axis.
// Unset, missing or damaged file: null, and the drum of trunk-shape.mjs stays. Metres; the axis is y, the ring's middle lies at MID.
import {readFileSync} from 'node:fs'
const LOW=41900,WIDE=4500,TAU=2*Math.PI,{floor,ceil,min,max,hypot,abs,atan2,sqrt}=Math
export const MID=8837000
export const shape=(()=>{
  const file=process.env.PERI_CIV_RING_SHAPE;if(!file)return null
  try{
    const b=readFileSync(file),h=new Uint32Array(b.buffer.slice(b.byteOffset,b.byteOffset+24))
    const [name,version,nx,nz,grids,pieces]=h,cells=grids*nx*nz,size=24+720+4*(cells+1)+4*pieces
    if(name!==0x474e4952||version!==1||b.length!==size)throw Error('not a ring table')
    const cut=(a,n)=>b.buffer.slice(b.byteOffset+a,b.byteOffset+a+n)
    const s={nx,nz,of:new Uint16Array(cut(24,720)),first:new Uint32Array(cut(744,4*(cells+1))),run:new Uint16Array(cut(744+4*(cells+1),4*pieces)),around:360*nx,deep:2*WIDE/nz}
    if(s.first[cells]!==pieces||s.of.some(g=>g>=grids))throw Error('damaged ring table')
    s.top=0;for(let i=1;i<s.run.length;i+=2)if(s.run[i]>s.top)s.top=s.run[i]
    s.top=LOW+s.top/8;return s
  }catch(e){console.error('The ring keeps its plain drum:',e.message);return null}
})()
const S=shape
// where the pieces of a cell begin: i runs round the ring, j across the land
const cell=(i,j)=>{i-=floor(i/S.around)*S.around;const seg=floor(i/S.nx);return (S.of[seg]*S.nz+j)*S.nx+i-seg*S.nx}
function solidAt(i,j,r){
  if(j<0||j>=S.nz)return false
  const c=cell(i,j);for(let k=S.first[c];k<S.first[c+1];k++)if(r>LOW+S.run[2*k]/8&&r<LOW+S.run[2*k+1]/8)return true
  return false
}
const turned=(a,r,t,h)=>{const c=Math.cos(a),s=Math.sin(a);return [c*r-s*t,h,s*r+c*t]}
// PERI_CIV_RING_EXACT=FILE (needs PERI_CIV_RING_SHAPE too): the ring's bodies themselves, as they are drawn (pack-ring.cpp, slim-test.cpp), for a ship's own hull. The cells above then only serve wide clearances and the speed limit.
// Unset, missing or damaged file: null, and the cells stay.
export const exact=await(async()=>{
  const file=process.env.PERI_CIV_RING_EXACT;if(!file||!S)return null
  try{return (await import('./structures.mjs')).structures(file)}catch(e){console.error('The ring keeps its cells:',e.message);return null}
})()
export const WAYS=[];for(const x of [-1,0,1])for(const y of [-1,0,1])for(const z of [-1,0,1])if(x||y||z){const l=hypot(x,y,z);WAYS.push([x/l,y/l,z/l])}
const LOOK=Array.from({length:200},(_,i)=>{const y=1-(2*i+1)/200,r=sqrt(1-y*y),a=i*2.399963229728653;return [r*Math.cos(a),y,r*Math.sin(a)]})
// Nothing between two places?
export function reach(a,b){const d=[b[0]-a[0],b[1]-a[1],b[2]-a[2]],l=hypot(...d);return l<1e-9||!exact.course([a[0],a[1]-MID,a[2]],{hull:[[0,0,0,.02]],margin:0}).predict(d.map(v=>v/l),l,1)}
// Room for a ship, and a straight way into the open: 3 km without meeting anything
export function openAt(p,pad=.68){
  const q=[p[0],p[1]-MID,p[2]],c=exact.nearest(q,pad);if(c&&c.gap<pad-1e-4)return false
  const s=exact.course(q,{hull:[[0,0,0,min(pad,.68)]],margin:0});return LOOK.some(d=>!s.predict(d,3000,1))
}
function meetExact(a,b,pad,limit){
  pad=max(pad,.02)                                                      // a ball of no size meets nothing
  const h0=a[1]-MID,h1=b[1]-MID;if(min(h0,h1)>5200+pad||max(h0,h1)<-5200-pad)return
  const dx=b[0]-a[0],dy=b[1]-a[1],dz=b[2]-a[2],dd=dx*dx+dz*dz,u=dd?max(0,min(1,-(a[0]*dx+a[2]*dz)/dd)):0
  if(hypot(a[0]+u*dx,a[2]+u*dz)>S.top+400+pad||max(hypot(a[0],a[2]),hypot(b[0],b[2]))<41000-pad)return
  const p=[a[0],h0,a[2]],c=exact.nearest(p,pad)
  if(c&&c.gap<pad-1e-5){
    if(c.gap>1e-5&&hypot(...c.normal)>.5)return {t:0,depth:pad-c.gap,n:c.normal}
    // The middle lies in solid matter: the nearest free place in any direction
    for(let d=.7;d<900;d*=1.3)for(const w of WAYS){const g=exact.nearest([p[0]+w[0]*d,p[1]+w[1]*d,p[2]+w[2]*d],pad);if(!g||g.gap>=pad)return {t:0,depth:d,n:w}}
  }
  const l=hypot(dx,dy,dz);if(l<1e-9)return
  const hit=exact.course(p,{hull:[[0,0,0,pad]],margin:0}).predict([dx/l,dy/l,dz/l],l*limit,1)
  if(hit&&hit.distance<=l*limit)return {t:hit.distance/l,depth:0,n:hit.normal}
}
// A ball of radius pad from a to b (x, y, z in metres, y along the axis from the chart's own zero): the first piece it meets, as trunk-contact.mjs wants it: {t, depth, n}.
export function meetRing(a,b,pad,limit=1){
  if(exact&&pad<=4)return meetExact(a,b,pad,limit)
  const h0=a[1]-MID,h1=b[1]-MID;if(min(h0,h1)>WIDE+pad||max(h0,h1)<-WIDE-pad)return
  const dx=b[0]-a[0],dz=b[2]-a[2],dd=dx*dx+dz*dz,u=dd?max(0,min(1,-(a[0]*dx+a[2]*dz)/dd)):0
  if(hypot(a[0]+u*dx,a[2]+u*dz)>S.top+pad||max(hypot(a[0],a[2]),hypot(b[0],b[2]))<LOW-pad)return
  // Only the part of the way inside the ring's box, in pieces of at most 64 m: over that length the curve of the ring is worth 1 cm.
  let from=0,to=limit;const slab=(p,d,lo,hi)=>{if(d===0){if(p<lo||p>hi)to=-1;return}const q=(lo-p)/d,w=(hi-p)/d;from=max(from,min(q,w));to=min(to,max(q,w))}
  slab(h0,h1-h0,-WIDE-pad,WIDE+pad);{const R=S.top+pad,A=dd,B=a[0]*dx+a[2]*dz,C=a[0]*a[0]+a[2]*a[2]-R*R;if(A>0){const D=B*B-A*C;if(D<=0)return;const q=sqrt(D);from=max(from,(-B-q)/A);to=min(to,(-B+q)/A)}else if(C>0)return}
  if(!(to>=from))return
  const whole=hypot(dx,h1-h0,dz),n=max(1,ceil((to-from)*whole/64)),step=(to-from)/n
  for(let m=0;m<n;m++){
    const t0=from+m*step,t1=t0+step,x0=a[0]+t0*dx,z0=a[2]+t0*dz,x1=a[0]+t1*dx,z1=a[2]+t1*dz
    const r0=hypot(x0,z0),r1=hypot(x1,z1);if(min(r0,r1)>S.top+pad||max(r0,r1)<LOW-pad)continue
    let p0=atan2(z0,x0);if(p0<0)p0+=TAU;let turn=atan2(x0*z1-z0*x1,x0*x1+z0*z1)
    const R=(r0+r1)/2,wide=R*TAU/S.around,s0=p0*R,ds=turn*R,y0=a[1]+t0*(b[1]-a[1])-MID,dy=step*(b[1]-a[1]),dr=r1-r0
    const i0=floor((min(s0,s0+ds)-pad)/wide),i1=floor((max(s0,s0+ds)+pad)/wide),j0=max(0,floor((min(y0,y0+dy)-pad+WIDE)/S.deep)),j1=min(S.nz-1,floor((max(y0,y0+dy)+pad+WIDE)/S.deep))
    let best=null
    for(let j=j0;j<=j1;j++)for(let i=i0;i<=i1;i++){
      const c=cell(i,j);for(let k=S.first[c];k<S.first[c+1];k++){
        const lo=LOW+S.run[2*k]/8,hi=LOW+S.run[2*k+1]/8
        if(min(r0,r1)>hi+pad||max(r0,r1)<lo-pad)continue
        const P=[r0,s0,y0],V=[dr,ds,dy],A=[lo-pad,i*wide-pad,-WIDE+j*S.deep-pad],B=[hi+pad,(i+1)*wide+pad,-WIDE+(j+1)*S.deep+pad]
        let near=-1,far=1,face=-1
        for(let q=0;q<3&&near<=far;q++){
          if(V[q]===0){if(P[q]<=A[q]||P[q]>=B[q])near=2;continue}
          const e=(A[q]-P[q])/V[q],f=(B[q]-P[q])/V[q],g=min(e,f),l=max(e,f)
          if(g>near){near=g;face=q}
          if(l<far)far=l
        }
        if(near>far||far<=0||near>1)continue
        if(near<0){                                                    // begins inside this piece: the shortest way out that does not lead into the next one
          const r=r0;let depth=hi+pad-r,axis=0,sign=1;if(r-lo+pad<depth){depth=r-lo+pad;sign=-1}
          for(const [q,w,i2,j2] of [[1,-1,i-1,j],[1,1,i+1,j],[2,-1,i,j-1],[2,1,i,j+1]]){const d=w<0?P[q]-A[q]:B[q]-P[q];if(d<depth&&!solidAt(i2,j2,r)){depth=d;axis=q;sign=w}}
          if(!best||best.t>0||depth>best.depth)best={t:0,depth,axis,sign};continue
        }
        if(best&&near>=best.t)continue
        // Two pieces side by side: rounding may put a gliding ship a hair under the next one's face. That is still the face it glides on.
        let axis=face,sign=V[face]>0?-1:1;if(axis!==0){const r=r0+near*dr;if(hi+pad-r<.02){axis=0;sign=1}else if(r-lo+pad<.02){axis=0;sign=-1}}
        best={t:near,depth:0,axis,sign}
      }
    }
    if(best){const g=p0+best.t*turn,e=best.sign;return {t:t0+best.t*step,depth:best.depth,n:best.axis===0?turned(g,e,0,0):best.axis===1?turned(g,0,e,0):[0,e,0]}}
  }
}
// How far is the nearest piece? For the speed limit near the ring (ring-pace.mjs): exact to about a cell within 400 m, further out from the outline of whole segments, which changes by no more than 1 m a metre.
const COARSE=8,NEAR=400
const far=S&&(()=>{
  const nx=S.nx/COARSE,nz=ceil(S.nz/COARSE),grids=S.first.length-1,G=(grids/(S.nx*S.nz)),lo=new Float32Array(G*nx*nz).fill(1e9),hi=new Float32Array(G*nx*nz).fill(-1e9)
  for(let g=0;g<G;g++)for(let j=0;j<S.nz;j++)for(let i=0;i<S.nx;i++){const c=(g*S.nz+j)*S.nx+i,q=(g*nz+floor(j/COARSE))*nx+floor(i/COARSE);for(let k=S.first[c];k<S.first[c+1];k++){lo[q]=min(lo[q],LOW+S.run[2*k]/8);hi[q]=max(hi[q],LOW+S.run[2*k+1]/8)}}
  const top=Array.from({length:360},(_,s)=>{let m=0;for(let q=S.of[s]*nx*nz;q<(S.of[s]+1)*nx*nz;q++)m=max(m,hi[q]);return m}),even=top.map((_,s)=>{let m=0;for(let d=-6;d<=6;d++)m=max(m,top[(s+d+360)%360]-max(0,abs(d)-1)*785);return m})
  return {nx,nz,lo,hi,even}
})()
export function ringRoom(a,h,c){
  const r=hypot(a,c);let p=atan2(c,a);if(p<0)p+=TAU
  const deg=p/TAU*360,s=min(359,floor(deg)),u=deg-s,top=max(LOW,far.even[s]*(1-abs(u-.5))+far.even[(s+(u<.5?359:1))%360]*abs(u-.5))
  const edge=hypot(max(LOW-r,0,r-top),max(0,abs(h)-WIDE));if(edge>NEAR)return edge
  const wide=r*TAU/(360*far.nx),deep=COARSE*S.deep,x=deg*far.nx,z=(h+WIDE)/deep,di=ceil(NEAR/wide),dj=ceil(NEAR/deep);let best=NEAR
  for(let j=max(0,floor(z)-dj);j<=min(far.nz-1,floor(z)+dj);j++){const dz=max(0,j-z,z-j-1)*deep;if(dz>=best)continue
    for(let k=-di;k<=di;k++){const i=floor(x)+k,dx=max(0,i-x,x-i-1)*wide;if(dx>=best)continue
      const w=(i+360*far.nx)%(360*far.nx),seg=floor(w/far.nx),q=(S.of[seg]*far.nz+j)*far.nx+w-seg*far.nx
      const d=hypot(dx,dz,max(0,far.lo[q]-r,r-far.hi[q]));if(d<best)best=d}}
  return best
}
