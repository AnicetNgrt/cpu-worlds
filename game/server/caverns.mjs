import {solid} from './plate-store.mjs'
import {incision} from './incision.mjs'
import {readFileSync,statSync} from "node:fs"
const nx=144,ny=88,nz=112,slice=nx*nz,volume=ny*slice,datum=19
const add=(a,b,t=1)=>a.map((v,k)=>v+b[k]*t)
const scale=(a,w)=>a.map(x=>x*w)
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const unit=a=>scale(a,1/Math.sqrt(Math.max(1.e-16,dot(a,a))))
const clamp=(a,b,c)=>Math.min(c,Math.max(b,a))
const mix=(a,b,t)=>a+(b-a)*t
function install(path){
  if(path===undefined){
    if(!solid||!incision)return null
    path="maps/caves.pcv"
    if(!statSync(path,{throwIfNoEntry:false})?.isFile())return null
  }else if(!path)return null
  const stat=statSync(path)
  if(!stat.isFile()||stat.size<128||stat.size>1024*1024*1024||stat.size%8)
    throw Error("invalid PERI_VOIDS file")
  const raw=readFileSync(path)
  const data=new Uint32Array(raw.buffer,raw.byteOffset,raw.length/4)
  const [signature,schema,version,models,x,y,z,floor,cells,,checksum,count,stride]=data
  if(signature!==0x31564350||schema!==1||version!==8201||models<1||models>96||x!==nx||y!==ny||z!==nz||
     data[13]!==solid?.check||data[14]!==incision?.check||floor!==datum||cells!==volume||count<1||count>100000||stride!==16||data.length!==32+models*volume+32*count)
    throw Error("invalid PERI_VOIDS envelope")
  let check=0x811c9dc5
  for(let i=32;i<data.length;i++)check=Math.imul(check^data[i],0x01000193)
  if((check>>>0)!==checksum)throw Error('invalid PERI_VOIDS payload')
  const rows=new Float64Array(raw.buffer,raw.byteOffset+128+4*models*volume,16*count)
  const sites=[]
  for(let i=0;i<count;i++){
    const [x,y,z,ax,ay,az,bx,by,bz,cx,cy,cz,dx,dz,step,index]=rows.subarray(16*i,16*i+16)
    const p=[x,y,z],a=[ax,ay,az],b=[bx,by,bz],c=[cx,cy,cz]
    if(Math.abs(dot(a,b))>=2e-6||Math.abs(dot(b,c))>=2e-6||Math.abs(dot(a,c))>=2e-6||
       Math.abs(dot(p,b)-10009000)>=3100||Math.abs(dot(p,a))>=.001||Math.abs(dot(p,c))>=.001||
       ![a,b,c].every(t=>Math.abs(dot(t,t)-1)<2e-6)||!p.every(v=>Math.abs(v)<1e8)||
       !(step>.2&&step<9&&Math.abs(dx)<.55&&Math.abs(dz)<.55&&Number.isInteger(index)&&index>=0&&index<models))
      throw Error("invalid PERI_VOIDS location")
    sites.push({id:0,slot:i,p,a,b,c,dx,dz,step,index,weight:add(add(b,a,-dx),c,-dz),base:32+volume*index})
  }
  const first=new Int32Array(16384).fill(-1),next=new Int32Array(count)
  for(let i=0;i<count;i++){
    const k=clamp(Math.floor((sites[i].b[0]+1)*8192),0,16383)
    next[i]=first[k];first[k]=i
  }
  return {version,models,checksum,sites,data,first,next,order:sites.slice().sort((a,b)=>a.p[0]-b.p[0])}
}
export const voids=install(process.env.PERI_VOIDS)
// Match the native stand filter including a spreading mature crown.
// A root on a dark cave floor or beneath the roof cannot host a tree.
export function caveSoil(dir){
  if(!voids)return true
  const {first,next,sites,data}=voids
  const cell=clamp(Math.floor((dir[0]+1)*8192),0,16383)
  for(let k=Math.max(0,cell-1);k<=Math.min(16383,cell+1);k++)
    for(let i=first[k];i>=0;i=next[i]){
      const q=sites[i],v=scale(add(dir,q.b,-1),10009000),radius=94*q.step+9
      if(dot(v,v)>radius*radius)continue
      const x=Math.floor(.5*nx+dot(v,q.a)/q.step),z=Math.floor(.5*nz+dot(v,q.c)/q.step)
      if(x<0||x>=nx||z<0||z>=nz)continue
      const base=q.base+z*nx+x
      const radiusQ=(.92+5.73/q.step)*256
      for(let y=datum-4;y<ny;y+=2)if((data[base+y*slice]&65535)-32768<radiusQ)return false
    }
  return true
}

// All positions are in metres relative to the planet centre, matching
// trunksNear and the moving surface controller.
function startIndex(x){
  const list=voids.order
  let a=0,b=list.length
  while(a<b){
    const c=(a+b)>>1
    if(list[c].p[0]<x)a=c+1
    else b=c
  }
  return a
}
export function caveAt(id,eye,range=600){
  if(!voids||id!==0)return null
  const list=voids.order
  let chosen=null,best=range*range
  for(let i=startIndex(eye[0]-range);i<list.length;i++){
    const q=list[i]
    if(q.p[0]>eye[0]+range)break
    const a=eye[0]-q.p[0],x=a*a
    if(x>=best)continue
    const b=eye[1]-q.p[1],c=eye[2]-q.p[2],d=x+b*b+c*c
    if(d<best){best=d;chosen=q}
  }
  return chosen
}
export function localCave(q,eye){
  const v=add(eye,q.p,-1)
  return [dot(v,q.a)/q.step+.5*(nx-1),dot(v,q.weight)/q.step+datum,dot(v,q.c)/q.step+.5*(nz-1)]
}
export function cavePoint(q,x,y,z){
  const u=(x-.5*(nx-1))*q.step,w=(z-.5*(nz-1))*q.step,v=(y-datum)*q.step+q.dx*u+q.dz*w
  return add(add(add(q.p,q.a,u),q.b,v),q.c,w)
}
export function fieldCave(q,x,y,z,normal){
  if(x<0||x>nx-1||y<0||y>ny-1||z<0||z>nz-1)return Infinity
  const i=Math.min(x|0,nx-2),j=Math.min(y|0,ny-2),k=Math.min(z|0,nz-2)
  const base=q.base+i+j*slice+k*nx
  const words=voids.data
  const u=x-i,v=y-j,w=z-k
  const a=words[base]&65535,b=words[base+1]&65535,c=words[base+nx]&65535,d=words[base+nx+1]&65535
  const e=words[base+slice]&65535,f=words[base+slice+1]&65535,g=words[base+slice+nx]&65535,h=words[base+slice+nx+1]&65535
  const r0=mix(a,b,u),r1=mix(c,d,u),r2=mix(e,f,u),r3=mix(g,h,u)
  const p0=mix(r0,r1,w),p1=mix(r2,r3,w)
  if(normal){
    const dx=mix(mix(b-a,d-c,w),mix(f-e,h-g,w),v),dy=p1-p0,dz=mix(r1-r0,r3-r2,v)
    const grad=unit(add(add(scale(q.a,dx),q.weight,dy),q.c,dz))
    normal[0]=grad[0];normal[1]=grad[1];normal[2]=grad[2]
  }
  return (mix(p0,p1,v)/256-128)*q.step
}
export function caveColumn(id,eye){
  const q=caveAt(id,eye)
  if(!q)return null
  const [x,y,z]=localCave(q,eye)
  if(x<1||x>nx-2||z<1||z>nz-2)return null
  const normal=[]
  const distance=fieldCave(q,x,y,z,normal)
  function stop(direction){
    if(y<0&&direction<0||y>ny-1&&direction>0)return Infinity
    let pos=clamp(y,0,ny-1),last=fieldCave(q,x,pos,z)
    if(last<=0)return 0
    for(let i=1;i<ny+1;i++){
      const now=direction>0?Math.floor(pos)+1:Math.ceil(pos)-1
      if(now<0||now>=ny)break
      const val=fieldCave(q,x,now,z)
      if(val<=0)return direction*(mix(pos,now,last/(last-val))-y)*q.step
      pos=now;last=val
    }
    return Infinity
  }
  const floor=stop(-1),ceiling=stop(1)
  return {floor,ceiling,distance,normal,slot:q.slot}
}
// The continuous filter inside one voxel is a cubic along a segment.
// Test both endpoints and the interior minimum before refining the first
// crossing. Evaluate in doubles so a millimetre move near a wall stays
// continuous even after a very long approach from above the atmosphere.
function firstRoot(q,i,j,k,x,y,z,u,v,w,offset){
  const base=q.base+i+j*slice+k*nx
  const words=voids.data
  const a=words[base]&65535,b=words[base+1]&65535,c=words[base+slice]&65535,d=words[base+nx]&65535
  const e=words[base+slice+1]&65535,f=words[base+nx+1]&65535,g=words[base+slice+nx]&65535,h=words[base+slice+nx+1]&65535
  if(Math.min(a,b,c,d,e,f,g,h)>offset)return Infinity
  const dx=b-a,dy=c-a,dz=d-a,xy=a-b-c+e,xz=a-b-d+f,yz=a-c-d+g,xyz=h-e-f-g+b+c+d-a
  const fxy=xy+xyz*z,fxz=xz+xyz*y,fyz=yz+xyz*x
  const gx=dx+y*fxy+z*xz
  const gy=dy+x*fxy+z*yz
  const gz=dz+x*fxz+y*yz
  const c0=a-offset+x*gx+y*(dy+z*yz)+z*dz
  if(c0<=1e-8)return 0
  const c1=gx*u+gy*v+gz*w,c2=u*(v*fxy+w*fxz)+v*w*fyz,c3=u*v*w*xyz
  let lo=0,hi=1,value=c0+c1+c2+c3
  const disc=c2*c2-3*c3*c1
  if(disc>0){
    const root=Math.sqrt(disc)
    const t=c2>0?-c1/(root+c2):(root-c2)/(3*c3)
    if(t>0&&t<1){
      const f=c0+t*(c1+t*(c2+t*c3))
      if(f<=1e-8){hi=t;value=f}
    }
  }
  if(value>1e-8)return Infinity
  for(let i=0;i<27;i++){
    const t=(lo+hi)*.5
    if(c0+t*(c1+t*(c2+t*c3))>0)lo=t
    else hi=t
  }
  return hi
}
function sweepOne(q,a,b,radius,dv,lim){
  const p=localCave(q,a),d=add(localCave(q,b),p,-1)
  let t=0
  for(let i=0;i<3;i++){
    const limit=i===0?nx-1:i===1?ny-1:nz-1
    if(Math.abs(d[i])<1e-14){if(p[i]<0||p[i]>limit)return null;continue}
    const left=-p[i]/d[i],right=(limit-p[i])/d[i]
    t=Math.max(t,Math.min(left,right))
    lim=Math.min(lim,Math.max(left,right))
  }
  if(t>lim)return null
  const pos=[nx-2,ny-2,nz-2],edge=[Infinity,Infinity,Infinity],advance=[Infinity,Infinity,Infinity]
  const offset=32768+radius*(256/q.step)
  for(let i=0;i<3;i++){
    pos[i]=clamp(Math.floor(p[i]+t*d[i]),0,pos[i])
    if(Math.abs(d[i])>=1e-14){
      edge[i]=(pos[i]+(d[i]>0?1:0)-p[i])/d[i]
      advance[i]=1/Math.abs(d[i])
    }
  }
  for(let n=0;n<nx+ny+nz&&t<=lim;n++){
    const at=Math.max(t,Math.min(lim,edge[0],edge[1],edge[2]))
    const span=at-t
    const i=pos[0],j=pos[1],k=pos[2]
    if(i<0||i>nx-2||j<0||j>ny-2||k<0||k>nz-2)return null
    const x=clamp(p[0]+d[0]*t-i,0,1),y=clamp(p[1]+d[1]*t-j,0,1),z=clamp(p[2]+d[2]*t-k,0,1)
    const alpha=firstRoot(q,i,j,k,x,y,z,d[0]*span,d[1]*span,d[2]*span,offset)
    if(alpha<=1){
      t+=span*alpha
      const normal=[]
      const gap=fieldCave(q,clamp(p[0]+d[0]*t,0,nx-1),clamp(p[1]+d[1]*t,0,ny-1),
                          clamp(p[2]+d[2]*t,0,nz-1),normal)-radius
      return {t,point:add(a,dv,t),normal,gap,slot:q.slot}
    }
    if(at>=lim)return null
    for(let i=0;i<3;i++)if(edge[i]<=at){
      pos[i]+=d[i]>0?1:-1
      edge[i]+=advance[i]
    }
    t=at
  }
  return null
}
export function sweepCave(id,a,b,radius=0){
  if(!voids||id!==0)return null
  const pad=1536+radius
  let best=null,lo=Math.min(a[0],b[0])-pad,hi=Math.max(a[0],b[0])+pad
  const list=voids.order
  const x=b[0]-a[0],y=b[1]-a[1],z=b[2]-a[2]
  const inv=1/Math.max(1e-24,x*x+y*y+z*z)
  for(let i=startIndex(lo);i<list.length;i++){
    const q=list[i]
    if(q.p[0]>hi)break
    const dx=q.p[0]-a[0],dy=q.p[1]-a[1],dz=q.p[2]-a[2]
    const t=clamp((dx*x+dy*y+dz*z)*inv,0,1)
    const dist=(dx-x*t)**2+(dy-y*t)**2+(dz-z*t)**2
    if(dist>(q.step*158+radius)**2)continue
    const hit=sweepOne(q,a,b,radius,[x,y,z],best?best.t:1)
    if(hit&&(!best||hit.t<best.t))best=hit
  }
  return best
}
