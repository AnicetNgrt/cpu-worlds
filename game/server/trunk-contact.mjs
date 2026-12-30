// Contacts for the detailed Pelagos/Cinder elevator. The installation selects
// the same structure as the renderer. The older moving cable remains independent.
import {readFileSync,existsSync} from 'node:fs'
import {pathToFileURL,fileURLToPath} from 'node:url'
import {createRequire} from 'node:module'
import {retired} from './retirement.mjs'
import {geometry,lines,sections,car} from './trunk-shape.mjs'
import {shape,exact,WAYS,reach as joined,openAt,meetRing,MID} from './ring-shape.mjs'

const {abs,floor,hypot,sqrt,min,max}=Math
const settings=(()=>{
  if(!process.argv[1]||pathToFileURL(process.argv[1]).href!==new URL('./main.mjs',import.meta.url).href)return
  const path=new URL('../config.json',import.meta.url)
  if(existsSync(path)){const cfg=JSON.parse(readFileSync(path,'utf8'));return {...cfg.renderOptions,CIV_CABLE_FREE:cfg.cableFree===true?1:0,CIV_CABLE_PATH:cfg.trunkPath===true?1:0}}
})()
const option=k=>settings?settings['CIV_CABLE'+k]:process.env['PERI_CIV_CABLE'+k]
export const active=!!(retired&64)&&Number(option(''))===1
export const protectTransfers=active&&Number(option('_PATH'))===1
// The drawing's own bodies, one after the other: y0 y1 h (float64), x0 z0 x1 z1 r0 r1 b0 b1 c s flat 0 (float32). The first 64 letters name the list they come from.
const listFile=new URL('./trunk-bodies.bin',import.meta.url)
export const listed=active&&Number(option('_LIST'))===1&&(()=>{try{
  const raw=readFileSync(listFile),n=(raw.length-64)/72,view=new DataView(raw.buffer,raw.byteOffset+64)
  if(n<1||n%1||!/^[0-9a-f]{64}$/.test(raw.toString('latin1',0,64)))throw Error('not a list of bodies')
  for(let o=0;o<n*72;o+=72)if(!(view.getFloat64(o+8,true)>view.getFloat64(o,true))||!Number.isFinite(view.getFloat32(o+48,true)))throw Error('body '+o/72+' is broken')
  return true}catch(e){console.error('trunk-contact: trunk-bodies.bin left out, the formulas of before are used: '+e.message);return false}})()
export const bodies=listed?emit=>{
  const raw=readFileSync(listFile),view=new DataView(raw.buffer,raw.byteOffset+64,raw.length-64)
  for(let o=0;o<view.byteLength;o+=72){
    const f=k=>view.getFloat32(o+24+4*k,true)
    emit(view.getFloat64(o,true),view.getFloat64(o+8,true),f(0),f(1),f(2),f(3),f(4),f(5),f(6),f(7),f(8),f(9),view.getFloat64(o+16,true),f(10))
  }
}:geometry
// How far out the list goes: harbours stand farther from the axis than the hull does. Nothing beyond `outer` stops a ship.
const farthest=listed?(()=>{let far=0;bodies((a,b,x,z,p,q,r,d,i,j,c=0,s=0,h=0,flat=0)=>{const w=max(r,d);far=max(far,(c||s)&&!flat?hypot(max(abs(a),abs(b)),max(abs(x),abs(p))+w):max(hypot(x,z),flat?0:hypot(p,q))+w)});return far+40})():0
// How far from the axis anything solid can lie, with a little room
export const outer=max(farthest,shape?max(47050,shape.top+40):47050)
// Room kept round a ship outside the city side. The plain drum needed 12 m to cover what it does not show.
export const room=shape?3:12
// With the ring's bodies themselves a ship comes as close there as in a town
// The list holds the drawn bodies themselves, so the same holds along the whole elevator: harbours have streets and doors
export const roomAt=p=>listed||exact&&abs(p[1]-MID)<5400?.68:room
const trains=Number(option('_CARS')??1)!==0
const free=Number(option('_FREE'))===1
const strip=2048
const bin=y=>max(0,min(4860,4+floor(y/strip)))
const bands=[]
const partitions=[]
const reach=new Float64Array(4861)
const sum=(a,b,k)=>[a[0]+b[0]*k,a[1]+b[1]*k,a[2]+b[2]*k]
const sub=(a,b)=>sum(a,b,-1)
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const across=(x,y,z,c,s)=>c||s?[-s*x+c*y,z,c*x+s*y]:[x,y,z]
function section(a,b,x,z,p,q,r,d,i=0,j=0,c=0,s=0,h=0){
  const u=(p-x)/(b-a),v=(q-z)/(b-a),w=(d-r)/(b-a),l=(j-i)/(b-a)
  const lean=hypot(u,v)
  return {a,b,x,z,r,i,c,s,h,u,v,w,l,outer:hypot(1,lean+abs(w)),bore:hypot(1,lean+abs(l))}
}
// A house with flat faces: half its length and width along (c, s) and across it.
function house(a,b,x,z,r,c,s,flat){
  const L=r*Math.cos(flat),W=r*Math.sin(flat),e=13,X=abs(c)*L+abs(s)*W+e,Z=abs(s)*L+abs(c)*W+e
  const g={a,b,x,z,r,c,s,L,W,flat,x0:x-X,x1:x+X,z0:z-Z,z1:z+Z,y0:a-e,y1:b+e,first:bin(a-e)},far=hypot(x,z)+r+e
  for(let k=g.first;k<=bin(g.y1);k++){bands[k].push(g);reach[k]=max(reach[k],far)}
}
function castHouse(g,origin,d,limit,pad){
  const {c,s}=g,x=origin[0]-g.x,z=origin[2]-g.z
  const at=[c*x+s*z,origin[1]-(g.a+g.b)/2,c*z-s*x],to=[c*d[0]+s*d[2],d[1],c*d[2]-s*d[0]],half=[g.L+pad,(g.b-g.a)/2+pad,g.W+pad]
  let low=-Infinity,high=limit,axis=0
  for(let k=0;k<3;k++){
    if(to[k]===0){if(abs(at[k])>half[k])return;continue}
    const u=(-half[k]-at[k])/to[k],v=(half[k]-at[k])/to[k],t=min(u,v)
    if(t>low){low=t;axis=k}
    high=min(high,max(u,v))
    if(high<low)return
  }
  if(high<0)return
  let depth=0,n=[0,0,0]
  if(low<0){                                  // already inside: out by the nearest face
    low=0;depth=Infinity
    for(let k=0;k<3;k++){const v=half[k]-abs(at[k]);if(v<depth){depth=v;axis=k}}
    n[axis]=at[axis]<0?-1:1
  }else n[axis]=to[axis]>0?-1:1
  return {t:low,depth:max(0,depth),n:[c*n[0]-s*n[2],n[1],s*n[0]+c*n[2]]}
}
// CIV_CABLE_STRANDS=1 (tests: PERI_CIV_CABLE_STRANDS=1): terraces, stairs, pipes and tanks on the strands. They follow from the drawing's own rule (strands.node with strands.bin beside this file), cell by cell,
// and only the cells near somebody are worked out and kept. Without the switch, or if one of the two files is missing or of another kind, nothing changes; the log says so.
const strands=listed&&Number(option('_STRANDS'))===1&&(()=>{try{
  const m=createRequire(import.meta.url)('./strands.node');m.load(fileURLToPath(new URL('./strands.bin',import.meta.url)));console.log('trunk-contact: strands '+m.key());return m
}catch(e){console.error('trunk-contact: strands left out: '+e.message);return null}})()
const cells=new Map(),KEEP=768
function cellBodies(id){
  let list=cells.get(id);if(list){cells.delete(id);cells.set(id,list);return list}
  list=[];const raw=strands.solidsIn(id),view=new DataView(raw)
  for(let o=0;o+72<=raw.byteLength;o+=72){const f=k=>view.getFloat32(o+24+4*k,true);const g=piece(view.getFloat64(o,true),view.getFloat64(o+8,true),f(0),f(1),f(2),f(3),f(4),f(5),f(6),f(7),f(8),f(9),view.getFloat64(o+16,true),f(10));if(g)list.push(g)}
  cells.set(id,list);if(cells.size>KEEP)cells.delete(cells.keys().next().value)
  return list
}
// One body as the contact below reads it, with the box round it
function piece(a,b,x,z,p,q,r,d,i,j,c,s,h,flat){
  if(!(b>a))return null
  if(flat){const L=r*Math.cos(flat),W=r*Math.sin(flat),e=13,X=abs(c)*L+abs(s)*W+e,Z=abs(s)*L+abs(c)*W+e;return {a,b,x,z,r,c,s,L,W,flat,x0:x-X,x1:x+X,z0:z-Z,z1:z+Z,y0:a-e,y1:b+e}}
  const g=section(a,b,x,z,p,q,r,d,i,j,c,s,h),A=across(x,a,z,c,s),B=across(p,b,q,c,s);A[1]+=h;B[1]+=h
  const e=13*(1+2*g.outer)+max(r,d),v=c||s?e:13
  g.x0=min(A[0],B[0])-e;g.x1=max(A[0],B[0])+e;g.z0=min(A[2],B[2])-e;g.z1=max(A[2],B[2])+e;g.y0=min(A[1],B[1])-v;g.y1=max(A[1],B[1])+v
  return g
}
export const strandLoad={cells,on:!!strands}                             // for tests
if(active){
  for(let i=0;i<4861;i++)bands.push([])
  bodies((a,b,x,z,p,q,r,d,i,j,c=0,s=0,h=0,flat=0)=>{
    if(flat){house(a,b,x,z,r,c,s,flat);return}
    // The drawn ring takes the place of the plain drum
    if(shape&&a===MID-4500&&b===MID+4500&&r===46140)return
    const g=section(a,b,x,z,p,q,r,d,i,j,c,s,h)
    // The two plain rim discs: their drawn form is in the ring's own bodies, with its gap and building site
    g.rim=!!exact&&r===46700&&i===42100
    const A=across(x,a,z,c,s),B=across(p,b,q,c,s)
    A[1]+=h;B[1]+=h
    // Include the inflated cap and the maximum radial support of its slope.
    const extra=13*(1+2*g.outer),e=extra+max(r,d)
    g.x0=min(A[0],B[0])-e;g.x1=max(A[0],B[0])+e
    g.z0=min(A[2],B[2])-e;g.z1=max(A[2],B[2])+e
    const vertical=c||s?e:13
    g.y0=min(A[1],B[1])-vertical;g.y1=max(A[1],B[1])+vertical
    g.first=bin(g.y0)
    const far=max(hypot(A[0],A[2])+r,hypot(B[0],B[2])+d)+extra
    for(let k=g.first;k<=bin(g.y1);k++){
      bands[k].push(g)
      reach[k]=max(reach[k],far)
    }
  },Number(option('_SEED')??61))
  if(shape)for(let k=bin(MID-4600);k<=bin(MID+4600);k++)reach[k]=max(reach[k],shape.top+40)
  // Routes and far ships ask only how far out anything stands: the strands' parts count there too
  if(strands)for(let k=0;k<4861;k++){const y=(k-4)*strip;let far=0;for(let v=0;v<=strip;v+=64)far=max(far,strands.reachAt(y+v));if(far>0)reach[k]=max(reach[k],far+40)}
  // The wheel has thousands of short ribs in a few vertical bands.
  // Neighbouring ribs share a small footprint, so skip whole groups.
  for(const band of bands){
    if(band.length<192){partitions.push(null);continue}
    const groups=[]
    for(let i=0;i<band.length;i+=48){
      let x0=Infinity,z0=Infinity,x1=-Infinity,z1=-Infinity
      for(let j=i;j<min(i+48,band.length);j++){
        const g=band[j]
        x0=min(x0,g.x0);x1=max(x1,g.x1)
        z0=min(z0,g.z0);z1=max(z1,g.z1)
      }
      groups.push({x0,x1,z0,z1})
    }
    partitions.push(groups)
  }
}

// The finite interval cut by two parallel caps is convex. Entering the
// outer wall takes the falling root. Leaving a hollow bore takes the
// rising root. Use the conjugate to preserve short contacts on long rays.
function cast(g,origin,d,limit,pad){
  if(g.flat)return castHouse(g,origin,d,limit,pad)
  const {a,b,x,z,r,i,c,s,h,u,v,w,l}=g
  const spoke=c||s
  const Y=spoke?origin[0]*c+origin[2]*s:origin[1]
  const H=spoke?d[0]*c+d[2]*s:d[1]
  let low=0,high=limit
  if(H!==0){
    const t=(a-pad-Y)/H,q=(b+pad-Y)/H
    low=max(0,min(t,q));high=min(limit,max(t,q))
    if(high<low)return
  }else if(Y<a-pad||Y>b+pad)return
  const X=spoke?-origin[0]*s+origin[2]*c:origin[0]
  const Z=spoke?origin[1]-h:origin[2]
  const dx=(spoke?-d[0]*s+d[2]*c:d[0])-u*H
  const dz=(spoke?d[1]:d[2])-v*H
  const x0=X-x-u*(Y-a)+low*dx,z0=Z-z-v*(Y-a)+low*dz
  const R=r+w*(Y-a+low*H)+pad*g.outer
  const I=i?i+l*(Y-a+low*H)-pad*g.bore:0
  const length=x0*x0+z0*z0
  const inside=I>0&&length<I*I
  const side=inside?-1:1,base=inside?I:R,slope=inside?l:w
  let t=0,depth=0,cap=0
  if(inside||length>R*R){
    const dr=H*slope,A=dx*dx+dz*dz-dr*dr
    const B=x0*dx+z0*dz-dr*base,C=length-base*base
    if(side*B>=0&&side*A>=0)return
    const disc=B*B-A*C
    if(disc<0)return
    const k=side*sqrt(disc)
    t=side*B<0?C/(-B+k):(-B-k)/A
    if(!(t>=0&&t<=high-low))return
  }else if(low>0)cap=H>0?-1:1
  else{
    // A saved flight can start in a newly installed structure. Find
    // the nearest exit of the current piece in its own chart.
    const rho=sqrt(length)
    let nx=rho?x0/rho:1,nz=rho?z0/rho:0
    const center=nx*u+nz*v
    let ny=-center-w
    depth=(R-rho)/hypot(1,ny)
    if(I>0&&(rho-I)/hypot(1,center+l)<depth){
      ny=center+l;nx=-nx;nz=-nz;depth=(rho-I)/hypot(1,ny)
    }
    const before=Y-a+pad,after=b-Y+pad
    if(min(before,after)<depth){
      depth=min(before,after);cap=before<after?-1:1
    }else{
      const k=1/hypot(1,ny)
      return {t:0,depth,n:across(nx*k,ny*k,nz*k,c,s)}
    }
  }
  if(cap)return {t:low,depth,n:across(0,cap,0,c,s)}
  const px=x0+t*dx,pz=z0+t*dz,k=side/max(1e-14,hypot(px,pz))
  const nx=px*k,nz=pz*k,ny=-nx*u-nz*v-side*slope
  const scale=1/hypot(1,ny)
  return {t:low+t,depth:0,n:across(nx*scale,ny*scale,nz*scale,c,s)}
}

// Inside the elevator 1.55 m are kept round a player. Beside the parts of the strands it is the .68 m of all other places, otherwise nobody fits through gaps under 3.1 m there.
export const roomBeside=p=>strands&&hypot(p[0],p[2])>=200&&strands.cellsNear(p[0],p[1],p[2],8).length?.68:undefined
// CIV_CABLE_STRANDS_OUT=1 (tests: PERI_CIV_CABLE_STRANDS_OUT=1). Between the parts of the strands there are pockets nobody can leave. Who holds Space alone for a second and gets nowhere
// is looked at: straight ways of 22 m in 120 directions, then a search in steps of .5 m, slanting ones too, for a body thinner than he is. If that ends before it comes 20 m away, he is shut in, and he passes
// the strands' parts until he stands free again. If a thin body gets out but he still holds Space alone in the same place after 10 s, a search in steps of .8 m with his real size decides.
// Nobody else ever passes them; the trunk itself and the ring stay solid for everybody. At most 2 long or 36 short looks a tick for one person, and none after .4 ms.
const wayOut=!!strands&&Number(option('_STRANDS_OUT'))===1
let loose=false
const held=new WeakMap(),SIDES=[];for(const x of [-1,0,1])for(const y of [-1,0,1])for(const z of [-1,0,1])if((x||y||z)&&!(x&&y&&z))SIDES.push([x,y,z]);const LAST=SIDES.length,ROUND=Array.from({length:120},(_,k)=>{const y=1-(2*k+1)/120,a=k*2.399963,q=Math.sqrt(1-y*y);return [q*Math.cos(a),y,q*Math.sin(a)]})
Object.assign(strandLoad,{out:wayOut,asked:0,shut:0,why:[0,0,0]})            // for tests: looked at, let out, of these: thin search ended, full search ended, full search cut off
const begin=(s,k)=>Object.assign(s,{k,ray:0,met:new Set(['0,0,0']),open:[[0,0,0,0]],d:LAST,seen:0})
function look(s,pad){                                                        // true: shut in; false: there is a way; undefined: not known yet
  const t0=performance.now()
  if(!s.k&&s.ray<ROUND.length){for(let n=0;n<2&&performance.now()-t0<.4&&s.ray<ROUND.length;n++)if(!contact(s.at,sum(s.at,ROUND[s.ray++],22),pad))return false;return}
  const ball=s.k?pad:pad*.68,STEP=s.k?.8:.5
  for(let n=0;n<36&&performance.now()-t0<.4;n++){
    if(s.d===LAST){
      if(!s.open.length){strandLoad.why[s.k]++;return true}
      let b=0;for(let k=1;k<s.open.length;k++)if(s.open[k][3]>s.open[b][3])b=k
      s.c=s.open[b];s.open[b]=s.open[s.open.length-1];s.open.pop();s.d=0
      if(s.c[3]>=20)return false
      if(++s.seen>(s.k?5000:2500)){if(s.k)strandLoad.why[2]++;return !!s.k}
    }
    const w=SIDES[s.d++],c=[s.c[0]+w[0],s.c[1]+w[1],s.c[2]+w[2]],key=c.join();if(s.met.has(key)){n--;continue}
    if(contact(sum(s.at,s.c,STEP),sum(s.at,c,STEP),ball))continue
    s.met.add(key);s.open.push([c[0],c[1],c[2],STEP*hypot(c[0],c[1],c[2])])
  }
}
export function passing(p,at,pad,dt){
  if(!wayOut||pad>4||hypot(at[0],at[2])<200)return false
  const s=held.get(p),keys=p.keys,wants=keys?.has?.('Space')&&!['KeyW','KeyA','KeyS','KeyD','KeyC','ControlLeft','ControlRight'].some(k=>keys.has(k))
  if(s?.out){
    if((!wants||hypot(...sub(at,s.at))>2)&&!contact(at,at,pad)){held.delete(p);return false}
    return true
  }
  if(!wants){if(s)held.delete(p);return false}
  if(!s||hypot(...sub(at,s.at))>.5){held.set(p,{at,t:0,k:-1});return false}
  s.t+=dt;if(s.t<1||s.way&&(s.k||s.t<10))return false
  if(s.k<0){strandLoad.asked++;begin(s,0)}else if(s.way){s.way=false;begin(s,1)}
  const r=look(s,max(.1,pad-.03));if(r===undefined)return false
  s.met=null;s.open=null
  if(!r){s.way=true;return false}
  s.out=true;strandLoad.shut++;return true
}
export function sweepFor(p,a,b,velocity,pad,dt){
  loose=passing(p,a,pad,dt)
  try{return sweep(a,b,velocity,pad)}finally{loose=false}
}
export function contact(a,b,pad=.68){
  if(!active)return
  const y=min(a[1],b[1]),Y=max(a[1],b[1])
  if(y>9942200||Y< -6300)return
  const x=min(a[0],b[0]),X=max(a[0],b[0]),z=min(a[2],b[2]),Z=max(a[2],b[2])
  const wide=shape||listed?outer+pad:47000
  if(x>wide||X< -wide||z>wide||Z< -wide)return
  const d=sub(b,a),lo=bin(y),hi=bin(Y)
  let first
  const u=max(0,min(1,-(a[0]*d[0]+a[2]*d[2])/max(1e-18,d[0]*d[0]+d[2]*d[2])))
  const radial=(a[0]+u*d[0])**2+(a[2]+u*d[2])**2
  for(let k=lo;k<=hi;k++){
    if(radial>reach[k]*reach[k])continue
    const items=bands[k],groups=partitions[k]
    for(let j=0;j<items.length;j++){
      if(groups&&j%48===0){
        const b=groups[j/48]
        if(b.x0>X||b.x1<x||b.z0>Z||b.z1<z){j+=47;continue}
      }
      const g=items[j]
      if(g.rim&&pad<=4)continue
      if(k>lo&&k!==g.first||g.y0>Y||g.y1<y||g.x0>X||g.x1<x||g.z0>Z||g.z1<z)continue
      const hit=cast(g,a,d,first?.t??1,pad)
      if(hit&&(!first||hit.t<first.t||hit.t===0&&hit.depth>first.depth))first=hit
    }
  }
  if(strands&&!loose){
    // In steps of 32 m along the way (longer ones only for ways of over 13 km); the first piece of the way that meets something decides
    const long=hypot(d[0],d[1],d[2]),n=max(1,min(400,Math.ceil(long/32))),seen=n>1?new Set():null
    for(let j=0;j<n;j++){
      if(first&&first.t<j/n)break
      const m=sum(a,d,(j+.5)/n);if(m[0]*m[0]+m[2]*m[2]>(max(reach[bin(m[1]-long/n)],reach[bin(m[1]+long/n)])+long/n)**2)continue
      for(const id of strands.cellsNear(m[0],m[1],m[2],long/n/2+pad+1)){
        if(seen){if(seen.has(id))continue;seen.add(id)}
        for(const g of cellBodies(id)){
          if(g.y0>Y||g.y1<y||g.x0>X||g.x1<x||g.z0>Z||g.z1<z)continue
          const hit=cast(g,a,d,first?.t??1,pad)
          if(hit&&(!first||hit.t<first.t||hit.t===0&&hit.depth>first.depth))first=hit
        }
      }
    }
  }
  if(shape){
    const hit=meetRing(a,b,pad,first?.t??1)
    if(hit&&(!first||hit.t<first.t||hit.t===0&&hit.depth>first.depth))first=hit
  }
  return first
}

// Clear the change from the narrow historical wire to the larger model.
// Near a seam several pieces can overlap. A radial ray is certain to
// reach clear space outside the finite 46.7 km structures.
// Somebody who stands freely, only closer than the room kept round him (it changes from place to place), is not moved: up to 6 km went people for it. He keeps the room he has.
const slim=(pos,pad)=>{if(listed&&pad>.3&&contact(pos,pos,pad))for(const k of [.75,.5,.35])if(!contact(pos,pos,pad*k))return pad*k;return pad}
export function release(pos,pad=.68){
  pad=slim(pos,pad)
  if(!active||!contact(pos,pos,pad))return pos
  let p=pos
  for(let j=0;j<12;j++){
    const hit=contact(p,p,pad)
    if(!hit)return p
    p=sum(p,hit.n,hit.depth+.002)
  }
  // Between two bodies closer together than the ship is wide: first a place it can reach without passing through anything
  if(exact&&pad<=4&&abs(pos[1]-MID)<5400)for(let d=.2;d<30;d*=1.25)for(const w of WAYS){
    const q=sum(pos,w,d)
    if(!contact(q,q,pad)&&joined(pos,q))return q
  }
  if(exact&&pad<=4&&abs(pos[1]-MID)<5400){const q=nearestOpen(pos,pad);if(q)return q}
  const r=hypot(pos[0],pos[2])
  const dir=r>1e-7?[pos[0]/r,0,pos[2]/r]:[1,0,0]
  for(let d=.125;d<120000;d*=1.33){
    p=sum(pos,dir,d)
    // In the drawn ring the city side or a way along the hull can be much nearer than the outer hull
    if(shape&&d<900&&contact(p,p,pad))for(const [v,k] of [[dir,-d],[[0,1,0],d],[[0,1,0],-d],[[-dir[2],0,dir[0]],d],[[-dir[2],0,dir[0]],-d]]){
      const q=sum(pos,v,k)
      if(!contact(q,q,pad))return q
    }
    if(!contact(p,p,pad)){
      let hi=d,lo=0
      for(let j=0;j<22;j++){
        const mid=(lo+hi)*.5
        if(contact(sum(pos,dir,mid),sum(pos,dir,mid),pad))lo=mid
        else hi=mid
      }
      return sum(pos,dir,hi)
    }
  }
  return p
}

function nearestOpen(pos,pad){
  for(let d=1;d<2500;d*=1.2)for(const w of WAYS){const q=sum(pos,w,d);if(!contact(q,q,pad)&&openAt(q,pad))return q}
}
// For flights taken over from a server without these bodies: also out of a closed room that has only now got its walls
export function settle(pos,pad){
  const p=release(pos,pad),r=hypot(p[0],p[2])
  if(!exact||pad>4||abs(p[1]-MID)>5400||r<41000||r>outer||openAt(p,pad))return p
  return nearestOpen(p,pad)??p
}

export function sweep(a,b,velocity,pad=.68){
  pad=slim(a,pad)
  let p=a,dest=b,v=velocity,last=a
  for(let i=0;i<7;i++){
    const hit=contact(p,dest,pad)
    if(!hit)return dest===b?undefined:{pos:dest,velocity:v}
    // Rounding between the two frames can leave a resting ship a nanometre
    // inside. It then met the same wall at time zero in every step and never
    // left. Clear that too, by a few millimetres and never by more than 0.1 m.
    if(hit.depth>1e-5||free&&hit.t===0){
      const clear=release(p,pad)
      // Gliding along a seam it can end a few millimetres inside the second body. The way out may then be the
      // next open place, a hundred metres off and behind a wall: during a step it waits at its last clear point.
      if(exact&&i&&hypot(...sub(clear,p))>1)return {pos:last,velocity:[0,0,0]}
      if(hit.depth>1e-5||hypot(...sub(clear,p))<.1){
        if(!i)last=clear
        dest=sum(dest,sub(clear,p),1)
        p=clear
        continue
      }
    }
    const d=sub(dest,p),s=max(0,hit.t-.002/max(.002,hypot(...d)))
    p=sum(p,d,s)
    const vx=dot(v,hit.n)
    if(vx<0)v=sum(v,hit.n,-vx)
    dest=sum(dest,hit.n,max(0,-dot(sub(dest,p),hit.n))+.0001)
  }
  return {pos:p,velocity:v}
}

// Keep flying pilots off an approaching car without applying its
// interplanetary velocity to them. Rows closing on a pilot are observed
// before arrival. A car changing ends is never swept across the span.
const nextPhase=(lane,coach,h)=>{
  const q=(h-lane.lo)/(lane.hi-lane.lo)
  const k=Math.log1p(max(0,min(q,1-q))*(Math.exp(7.2)-1)*2)/14.4
  const phase=(q<.5?k:1-k)-coach.base
  return phase*900*lane.sign
}
export function traffic(p,time,dt,pad){
  if(!active||!trains||p[1]<11900||p[1]>9926700||abs(p[0])>11000||abs(p[2])>11000)return
  let best
  for(const lane of lines){
    if(p[1]<lane.lo-80||p[1]>lane.hi+80)continue
    const side=lane.c*p[2]-lane.s*p[0]-lane.e
    if(abs(side)>25+pad)continue
    for(const coach of lane.coaches){
      const bottom=max(lane.lo,p[1]-53*coach.scale-pad),top=min(lane.hi,p[1]+40*coach.scale+pad)
      if(bottom>top)continue
      const start=nextPhase(lane,coach,lane.sign>0?bottom:top)
      const end=nextPhase(lane,coach,lane.sign>0?top:bottom)
      const cycle=Math.ceil((time-dt-end)/900)
      const eta=start+cycle*900-time
      if(eta>1.5||end+cycle*900<time-dt)continue
      const center=nextPhase(lane,coach,max(lane.lo,min(lane.hi,p[1])))+cycle*900
      const at=eta>0?center:min(end+cycle*900,max(start+cycle*900,time))
      const [x,y,z]=car(lane,coach,at)
      const dx=p[0]-x,dz=p[2]-z,r=hypot(dx,dz)
      if(r>=23+pad)continue
      let radius=22+pad
      if(eta<=0&&time<=end+cycle*900){
        radius=0
        for(const [a,b,u,v]of sections){
          const h=(p[1]-y)/coach.scale
          if(h<a-pad||h>b+pad)continue
          radius=max(radius,u+max(0,min(1,(h-a)/(b-a)))*(v-u)+pad)
        }
      }
      const s=min(1,max(0,1-eta/1.5))
      const shift=(radius+.03)*s*s*(3-2*s)-r
      if(shift>0&&(!best||best.distance<shift)){
        const n=r>1e-5?[dx/r,0,dz/r]:[lane.c,0,lane.s]
        best={distance:shift,pos:sum(p,n,shift)}
      }
    }
  }
  return best?.pos
}

// Prove a corridor for every integration step. The controller samples
// the smoothed course at 90 Hz, and a tick can span up to nine of its
// intervals. Every possible intermediate chord lies in the convex hull
// of the neighbouring samples. A supporting plane through the
// closest point on the longer chord gives a conservative radial test.
function unsafe(q){
  const end=q.length-1
  for(let i=0;i<end;i+=5){
    const last=min(end,i+14)
    const a=q[i],b=q[last],dx=b[0]-a[0],dz=b[2]-a[2]
    let low=a[1],high=a[1]
    for(let k=i+1;k<=last;k++){
      low=min(low,q[k][1]);high=max(high,q[k][1])
    }
    if(low>9942200||high< -6300)continue
    let radius=0
    for(let k=bin(low),j=bin(high);k<=j;k++)radius=max(radius,reach[k])
    const u=max(0,min(1,-(a[0]*dx+a[2]*dz)/max(1e-12,dx*dx+dz*dz)))
    const x=a[0]+u*dx,z=a[2]+u*dz,r=hypot(x,z)
    let clear=r>radius
    for(let k=i;clear&&k<=last;k++)clear=x*q[k][0]+z*q[k][2]>r*radius
    if(!clear)return i
  }
  return -1
}

// Do not reroute a flight already clear of the actual structure. For a
// crossing, add the smallest smooth lateral bow that proves safe. End
// points and their derivatives and the original timetable are retained.
const routeRound=process.env.PERI_CIV_ROUTE_ROUND==='1'
// A taut string from the last free point before the elevator to the first one behind it, round a circle of radius R.
// Near the elevator the steps stay short enough that several of them together still pass outside. So that nobody flies much faster elsewhere,
// the trip gets up to a second longer.
function roundTrunk(q,R){
  let end=q.length-1
  const wide=250000,r=q.map(p=>hypot(p[0],p[2])),inside=i=>r[i]<R-1&&q[i][1]>-6300&&q[i][1]<9942200
  let a=0;while(a<=end&&!inside(a))a++
  let b=end;while(b>=0&&!inside(b))b--
  if(a>end){
    // No sample inside, but a step between two of them passes through
    let at=-1,low=R
    for(let i=1;i<=end;i++){const d=routeAxis([q[i-1],q[i]]);if(d<low){low=d;at=i}}
    if(at<0)return null
    a=at;b=at-1
  }
  let p=a-1;while(p>0&&r[p]<wide)p--
  let k=b+1;while(k<end&&r[k]<wide)k++
  if(p<0||k>end||r[p]<R-1||r[k]<R-1)return null
  const A=q[p],B=q[k],from=Math.atan2(A[2],A[0]),to=Math.atan2(B[2],B[0]),pa=Math.acos(min(1,R/r[p])),pb=Math.acos(min(1,R/r[k]))
  const ways=[1,-1].map(d=>[d,((d*(to-from))%(2*Math.PI)+2*Math.PI)%(2*Math.PI)-pa-pb]).filter(w=>w[1]>0).sort((x,y)=>x[1]-y[1])
  if(!ways.length)return null
  const [d,arc]=ways[0],mid=[A],n=max(2,Math.ceil(arc/.03))
  for(let i=0;i<=n;i++){const w=from+d*(pa+arc*i/n);mid.push([R*Math.cos(w),0,R*Math.sin(w)])}
  mid.push(B)
  const flat=[0];for(let i=1;i<mid.length;i++)flat.push(flat[i-1]+hypot(mid[i][0]-mid[i-1][0],mid[i][2]-mid[i-1][2]))
  const way=[...q.slice(0,p),...mid.map((m,i)=>[m[0],A[1]+(B[1]-A[1])*flat[i]/flat.at(-1),m[2]]),...q.slice(k+1)]
  const run=[0];for(let i=1;i<way.length;i++)run.push(run[i-1]+hypot(way[i][0]-way[i-1][0],way[i][1]-way[i-1][1],way[i][2]-way[i-1][2]))
  const whole=run.at(-1),pace=q.map((x,i)=>i?hypot(x[0]-q[i-1][0],x[1]-q[i-1][1],x[2]-q[i-1][2]):0)
  const spot=x=>{let lo=0,hi=way.length-1;while(hi-lo>1){const m=lo+hi>>1;if(run[m]<=x)lo=m;else hi=m}const u=run[hi]>run[lo]?min(1,max(0,(x-run[lo])/(run[hi]-run[lo]))):0;return way[lo].map((v,j)=>v+(way[hi][j]-v)*u)}
  // How far one step may go, by the distance from the elevator
  const cap=x=>{const v=spot(x),h=hypot(v[0],v[2]);return v[1]>1e7+2e5?1e12:4200+.06*max(0,h-1.1*R)}
  let at=null
  const lay=f=>{
    // Forwards with the growing limit of the place just left, backwards from the end the same, so slowing down is as gentle as speeding up
    const ahead=[0],back=[whole]
    for(let i=1;i<=end;i++)ahead.push(min(whole,ahead[i-1]+min(f*pace[i],cap(ahead[i-1]))))
    for(let i=end;i>0;i--)back.push(max(0,back.at(-1)-min(f*pace[i],cap(back.at(-1)))))
    back.reverse();return [ahead,back]
  }
  const gap=f=>{const [x,y]=lay(f);let g=Infinity,j=0;for(let i=0;i<=end;i++){const e=y[i]-x[i];if(e<g){g=e;j=i}}return [g,j,x,y]}
  // Extra steps where the elevator is passed, until the pace elsewhere is at most a twentieth higher
  const slow=pace.findIndex((v,i)=>i>=max(1,min(a,b))),usual=pace[min(end,max(1,slow))]
  let hi=1.05
  while(gap(hi)[0]>0){
    if(pace.length>q.length+90)return null
    pace.splice(min(a,b)+1,0,...Array(6).fill(usual));end+=6
  }
  let lo=.5
  // The pace that lets the way from the start and the way back from the end meet
  for(let i=0;i<14;i++){const m=(lo+hi)/2;if(gap(m)[0]>0)lo=m;else hi=m}
  const [,j,x,y]=gap(hi);at=x.map((v,i)=>i<=j?v:y[i])
  for(let i=1;i<=end;i++)at[i]=max(at[i],at[i-1])
  const next=at.map(spot);next[0]=q[0];next[end]=q.at(-1)
  return next
}
// Who stands beside the elevator when he leaves had the whole way round, up to 100 km, put into his first step.
const routeEase=process.env.PERI_CIV_ROUTE_EASE==='1'
let routeOld=false
// Closest distance to the elevator's axis over its height.
function routeAxis(q){
  let r=Infinity
  for(let i=1;i<q.length;i++){
    const a=q[i-1],b=q[i];if(max(a[1],b[1])< -6300||min(a[1],b[1])>9942200)continue
    const x=b[0]-a[0],z=b[2]-a[2],w=x*x+z*z,u=w?max(0,min(1,-(a[0]*x+a[2]*z)/w)):0
    r=min(r,hypot(a[0]+u*x,a[2]+u*z))
  }
  return r
}
// Over one, two and three steps, because the server cuts its frames differently: change of the way (m) and bend (degrees, ways over 500 m).
function routeRough(q){
  const all=[]
  for(const n of [1,2,3]){
    let most=0,bend=0,x=0,y=0,z=0,l=0
    for(let first=0;first<n;first++){
      x=y=z=l=0
      for(let i=first+n;i<q.length;i+=n){
        const a=q[i-n],b=q[i],u=b[0]-a[0],v=b[1]-a[1],w=b[2]-a[2],m=hypot(u,v,w)
        most=max(most,hypot(u-x,v-y,w-z))
        if(l>500&&m>500)bend=max(bend,Math.acos(max(-1,min(1,(u*x+v*y+w*z)/l/m)))*57.3)
        x=u;y=v;z=w;l=m
      }
    }
    all.push(most,bend+.5)
  }
  return all
}
const smoother=(q,was)=>routeRough(q).every((v,k)=>k%2?v-.5<=was[k]:v<=was[k])
export function divert(route,toLocal,toGlobal,transfer=null){
  const q=route.map(p=>toLocal(p.pos)),end=q.length-1
  const first=unsafe(q)
  if(first<0)return false
  let lo=end,hi=-1
  for(let i=first;i<end;i++){
    // Local route knots can span several updates. The orbit predictor
    // samples at 90 Hz, so even a chord straddling a knot spans at most two.
    const j=min(end,i+(transfer?2:9))
    if(contact(q[i],q[i+1],12)||contact(q[i],q[j],12)){
      lo=min(lo,i)
      hi=j
    }
  }
  if(hi<0)return false
  const a=q[max(0,lo-6)],b=q[min(end,hi+6)]
  let dx=b[0]-a[0],dz=b[2]-a[2]
  if(hypot(dx,dz)<.1){dx=-a[2];dz=a[0]}
  const phase=Math.atan2(dx,-dz)+(a[2]*dx<a[0]*dz?Math.PI:0)
  const ease=transfer?.ease??(t=>t>=1?1:t*t*(3-2*t))
  if(routeEase&&!routeOld&&!transfer&&min(lo,end-hi)<45){
    // What the way of before does is the measure: no step may change more, and it may come no closer to the elevator.
    const old=route.map(p=>({...p}));routeOld=true
    let found;try{found=divert(old,toLocal,toGlobal)}finally{routeOld=false}
    const was=found?old.map(p=>toLocal(p.pos)):null
    // The widest opening that is free wins; straight away from the elevator is tried first.
    const out=[q[0],q[end]].map(p=>Math.atan2(p[2],p[0])),turns=[...(lo<=end-hi?out:out.reverse()),...Array.from({length:12},(_,k)=>phase+k*Math.PI/6)]
    const far=was?routeAxis(was)-1:0,most=was?routeRough(was):null,eased=q.map(p=>[...p]),from=5*Math.floor(max(0,lo-10)/5),upto=min(end,hi+20)
    for(const open of [90,60,40,24,12]){
      const rise=max(lo,min(open,end/3)),fall=max(end-hi,min(open,end/3))
      const share=q.map((_,i)=>ease(min(i/rise,(end-i)/fall)))
      for(const size of [900,1800,3400,5800,9200,15000,28000,52000,69000,100000])for(const turn of turns){
        const x=size*Math.cos(turn),z=size*Math.sin(turn)
        // Most fail right at the elevator: that part first. Its windows are the same ones, or shorter, so what fails here fails as a whole too.
        for(let i=max(1,from);i<=upto&&i<end;i++){eased[i][0]=q[i][0]+share[i]*x;eased[i][2]=q[i][2]+share[i]*z}
        if(unsafe(eased.slice(from,upto+1))>=0)continue
        for(let i=1;i<end;i++){eased[i][0]=q[i][0]+share[i]*x;eased[i][2]=q[i][2]+share[i]*z}
        if(unsafe(eased)>=0||routeAxis(eased)<far||most&&!smoother(eased,most))continue
        for(let i=1;i<end;i++)route[i].pos=toGlobal(eased[i])
        return true
      }
    }
  }
  // The old way leaps at the start or the end, or there is none at all
  const lay=next=>{
    const last=route[end],n=next.length-1
    for(let i=1;i<n;i++)route[i]={at:i/n,pos:toGlobal(next[i])}
    route[n]={...last,at:1};route.extra=(n-end)/90
    return true
  }
  const round=()=>{
    for(const R of [62000,58000,54000]){
      const next=roundTrunk(q,R);if(!next||unsafe(next)>=0)continue
      return lay(next)
    }
    return false
  }
  if(routeRound&&!routeOld&&!transfer&&min(lo,end-hi)<45){
    const old=route.map(p=>({...p}));routeOld=true
    let found;try{found=divert(old,toLocal,toGlobal)}finally{routeOld=false}
    if(found){
      const was=old.map(p=>toLocal(p.pos)),R=min(62000,routeAxis(was)+60),next=roundTrunk(q,R)
      if(next&&unsafe(next)<0&&routeAxis(next)>=routeAxis(was)-1&&smoother(next,routeRough(was))){
        return lay(next)
      }
    }
  }
  const weight=q.map((_,i)=>ease(min(i/max(1,lo),(end-i)/max(1,end-hi))))
  const alt=q.map(p=>[...p])
  for(const size of [900,1800,3400,5800,9200,15000,28000,52000,69000,100000]){
    for(const angle of [0,.54,-.54,1.15,-1.15,Math.PI]){
      const x=size*Math.cos(phase+angle),z=size*Math.sin(phase+angle)
      for(let i=1;i<end;i++){
        alt[i][0]=q[i][0]+weight[i]*x
        alt[i][2]=q[i][2]+weight[i]*z
      }
      if(unsafe(alt)>=0)continue
      if(transfer){
        transfer.rise=max(1,lo)
        transfer.fall=max(1,end-hi)
        transfer.side=[x,0,z]
      }else for(let i=1;i<end;i++)route[i].pos=toGlobal(alt[i])
      return true
    }
  }
  return routeRound&&!routeOld&&!transfer?round():false
}
