// quickstep.mjs = mixstep.mjs with the same result: fine costs come as one Float64Array, the old lists are only priced when a machine joins (exact/mkquick.py; cfg.poly.quick).
// One pure frame step for an entire picture. No clocks, global caches or I/O.
// Coordinates are integer pixels. Costs are in thread-ms. Elapsed times,
// paths and makespans are in ms. Jobs are aligned to the native 32 x 8 grid.
import {advance} from './quicktree.mjs'
const W=60,H=135,N=W*H
const bound=(a,l,h)=>Math.max(l,Math.min(h,a))
// pieces as Float64Array(N): the work of every 32 x 8 cell, the fee is options.extra. Same arithmetic as below for a list of single cells with blend 1.
function fineObservations(previous,work,opt){
  const before=previous?.heat?.length===N?previous.heat:null,raw=new Float64Array(N),fees=new Float64Array(N).fill(opt.extra??0)
  if(work.length!==N||opt.prior||(opt.blend??.27)!==1||!(Number.isFinite(opt.extra??0)&&(opt.extra??0)>=0))throw RangeError('fine cells')
  for(let i=0;i<N;i++){
    const v=work[i];if(!(Number.isFinite(v)&&v>=0))throw RangeError('piece timing')
    const known=before?before[i]:0
    raw[i]=known>0?known*(v/known):v
  }
  return {raw,heat:raw,fees}
}
// options.top (cfg.poly.top): no piece longer than this share of its machine's drawing time, however good the planned end already is. 0 or unset = no limit
let TOP=0

// ---- piece lists in flat, reused arrays. Same pieces, same order, same additions in the same order as loads / assignLoads / refine / cover / cost / queues above.
const CAP=N*10,pool=()=>({n:0,x:new Uint8Array(CAP),y:new Uint8Array(CAP),w:new Uint8Array(CAP),h:new Uint8Array(CAP),work:new Float64Array(CAP),extra:new Float64Array(CAP),ms:new Float64Array(CAP)})
const POOLS=[pool(),pool(),pool()],EXTRA=new Float64Array(17),LEAF=new Int32Array(N),OWNER=new Int16Array(N)
const LISTS=[new Int32Array(N),new Int32Array(N),new Int32Array(N),new Int32Array(N),new Int32Array(N),new Int32Array(N)],TMP=new Int32Array(N),THREAD=new Float64Array(256)
function feeTable(fee){let plus=0;for(let k=1;k<=16;k++){plus+=fee;EXTRA[k]=plus/k}}
function job(P,F,x,y,w,h){
  let c=0;for(let r=y;r<y+h;r++)for(let j=W*r+x,e=j+w;j<e;j++)c+=F[j]
  const i=P.n++,z=EXTRA[w*h];P.x[i]=x;P.y[i]=y;P.w[i]=w;P.h[i]=h;P.work[i]=c;P.extra[i]=z;P.ms[i]=c+z;return i
}
// dearest first, then y, then x: a total order, so every way of sorting gives the same list
function order(P,l,n){
  const M=P.ms,Y=P.y,X=P.x
  for(let s=0;s<n;s+=8){const e=Math.min(n,s+8);for(let i=s+1;i<e;i++){const a=l[i],v=M[a];let j=i-1;for(;j>=s;j--){const b=l[j],u=M[b];if(u>v||u===v&&(Y[b]<Y[a]||Y[b]===Y[a]&&X[b]<X[a]))break;l[j+1]=b}l[j+1]=a}}
  let a=l,b=TMP
  for(let k=8;k<n;k*=2){
    for(let s=0;s<n;s+=2*k){const m=Math.min(n,s+k),e=Math.min(n,s+2*k);let i=s,j=m,o=s
      while(i<m&&j<e){const p=a[i],q=a[j],u=M[p],v=M[q];if(u>v||u===v&&(Y[p]<Y[q]||Y[p]===Y[q]&&X[p]<X[q])){b[o++]=p;i++}else{b[o++]=q;j++}}
      while(i<m)b[o++]=a[i++];while(j<e)b[o++]=a[j++]}
    const t=a;a=b;b=t}
  if(a!==l)for(let i=0;i<n;i++)l[i]=a[i]
}
// A piece of one cell goes out in four bands, each to another thread, dearest first (worker.cpp, LONE-PIECES); all larger ones are one thread's work.
// options.band: the share of the longest band; 1 = this program has no such split.
const BANDS=[.31,.25,.23,.21]
let BAND=1
function drawn(P,l,n,cores){
  order(P,l,n);const k=Math.max(1,Math.min(BAND<1?4*n:n,Math.round(cores))),T=THREAD,M=P.ms;for(let i=0;i<k;i++)T[i]=0
  let end=0;for(let i=0;i<n;i++){const p=l[i],one=BAND<1&&P.w[p]===1&&P.h[p]===1;for(let b=0;b<(one?4:1);b++){let m=0,t=T[0];for(let j=1;j<k;j++)if(T[j]<t){t=T[j];m=j}t+=one?M[p]*BANDS[b]:M[p];T[m]=t;if(t>end)end=t}}return end
}
function finer(P,F,l,n,out,budget){
  let o=0,changed=false
  for(let q=0;q<n;q++){const i=l[q],x=P.x[i],y=P.y[i],w=P.w[i],h=P.h[i]
    if(w===1&&h===1||P.work[i]+P.extra[i]<=budget){out[o++]=i;continue}
    const at=P.n,side=w>=h;let a,b;if(side){const s=w>>1;a=job(P,F,x,y,s,h);b=job(P,F,x+s,y,w-s,h)}else{const s=h>>1;a=job(P,F,x,y,w,s);b=job(P,F,x,y+s,w,h-s)}
    if(w>1&&h>1){let c,d;if(!side){const s=w>>1;c=job(P,F,x,y,s,h);d=job(P,F,x+s,y,w-s,h)}else{const s=h>>1;c=job(P,F,x,y,w,s);d=job(P,F,x,y+s,w,h-s)}
      if(Math.max(P.ms[c],P.ms[d])+1e-8<Math.max(P.ms[a],P.ms[b])){a=c;b=d}else P.n=at+2}
    out[o++]=a;out[o++]=b;changed=true}
  return changed?o:-1
}
// The pieces of a layout, in cells of 32 x 8. Read by the other version of this step too (a reload can switch between them): iterating gives the same places in pixels.
class Flat{
  constructor(n){this.n=n;this.x=new Uint8Array(n);this.y=new Uint8Array(n);this.w=new Uint8Array(n);this.h=new Uint8Array(n);this.m=new Int16Array(n)}
  *[Symbol.iterator](){for(let i=0;i<this.n;i++)yield {x:this.x[i]*32,y:this.y[i]*8,w:this.w[i]*32,h:this.h[i]*8}}
  map(){return this}                    // share.mjs renames the machines in every piece; here the owner is a place in the list, not a name
}
let CN=0,CP=null,CF=null,CA=null
function takeFlat(x,y,w,h){
  const A=CA,i=y*W+x,j=i+(h-1)*W,a=A[i],b=A[i+w-1],c=A[j],d=A[j+w-1]
  if(a===b&&b===c&&c===d){LEAF[CN]=job(CP,CF,x,y,w,h);OWNER[CN++]=a;return}
  const l=(a===c)+(b===d),r=(a===b)+(c===d)
  if(w>1&&(h===1||l>r||l===r&&w>=h)){const s=w>>1;takeFlat(x,y,s,h);takeFlat(x+s,y,w-s,h)}
  else{const s=h>>1;takeFlat(x,y,w,s);takeFlat(x,y+s,w,h-s)}
}
function queuesFlat(slot,pieces,atoms,areas,F){
  const P=POOLS[slot],k=areas.length;P.n=0;CN=0
  if(pieces instanceof Flat)for(let i=0;i<pieces.n;i++){const x=pieces.x[i],y=pieces.y[i];LEAF[CN]=job(P,F,x,y,pieces.w[i],pieces.h[i]);OWNER[CN++]=atoms[W*y+x]}
  else if(pieces)for(const p of pieces){const x=p.x/32,y=p.y/8;LEAF[CN]=job(P,F,x,y,p.w/32,p.h/8);OWNER[CN++]=atoms[W*y+x]}
  else{CP=P;CF=F;CA=atoms;for(let y=0;y<H;y+=4)for(let x=0;x<W;x+=4)takeFlat(x,y,4,Math.min(4,H-y))}
  const from=new Int32Array(k+1);for(let i=0;i<CN;i++)from[OWNER[i]+1]++;for(let i=0;i<k;i++)from[i+1]+=from[i]
  const put=from.slice(),all=LISTS[5];for(let i=0;i<CN;i++)all[put[OWNER[i]]++]=LEAF[i]
  let max=0,min=Infinity,fee=0,count=0;const cells=new Array(k)
  const chosen=areas.map(a=>{
    const cores=a.cores,m=a.m,n0=from[m+1]-from[m];if(!n0)throw Error('empty job list')
    let turn=0,l=LISTS[0],n=n0,best,bestN=n;for(let i=0;i<n;i++)l[i]=all[from[m]+i]
    let ms=drawn(P,l,n,cores);best=l
    if(!pieces){
      let total=0;for(let i=0;i<n;i++)total+=P.ms[l[i]]
      const ideal=total/cores,free=()=>{for(let i=0;i<4;i++)if(LISTS[i]!==l&&LISTS[i]!==best)return LISTS[i]}
      if(TOP>0){for(;;){let over=false;for(let i=0;i<n;i++)if(P.ms[l[i]]>TOP*ideal){over=true;break}if(!over)break;const o=LISTS[l===LISTS[0]?1:0],z=finer(P,F,l,n,o,TOP*ideal);if(z<0)break;l=o;n=z}best=l;bestN=n;ms=drawn(P,l,n,cores)}
      for(let s=0;s<4;s++){
        if(ms<=ideal+1e-6)break
        const o=free(),z=finer(P,F,l,n,o,Math.max(.000001,Math.min(ms,ideal)*(.76/(1<<s))));if(z<0)break
        l=o;n=z;let bill=0;for(let i=0;i<n;i++)bill+=P.ms[l[i]]
        if(bill/cores>=ms-1e-6)break
        const t=drawn(P,l,n,cores);if(t<ms-1e-6){ms=t;best=l;bestN=n}
      }
    }
    const end=a.way+ms*a.cores/a.speed;min=Math.min(min,end);max=Math.max(max,end);count+=bestN
    let work=0,extra=0,top=0;for(let i=0;i<bestN;i++){const p=best[i];work+=P.work[p];extra+=P.extra[p];if(P.ms[p]>top)top=P.ms[p]}
    fee+=extra;cells[m]=best.slice(0,bestN);return {...a,work,extra,top,ms:end,pieces:bestN}
  })
  return {atoms,areas:chosen,cells,count,fee,max,min,spread:max-min,P}
}
function better(a,b){
  // Within timer precision prefer the earlier borders. Rejoin superfluous
  // expensive pieces if their removal does not change the finish appreciably.
  if(a.max<b.max-.08)return true
  if(a.max>b.max+1e-6)return false
  if(a.spread<b.spread-.08)return true
  return a.spread<=b.spread+1e-6&&a.count<b.count
}
// Inputs [x,y,w,h,work,extra], or objects with the same fields. work
// excludes overhead. A received {ms,extra} includes it. If individual
// extras are omitted, options.extra applies per task. Each entry must
// have its own disjoint extent. The list must cover 1920 by 1080.
export function advanceMixed(previous,pieces,machines,options={}){
  TOP=options.top||0;BAND=options.band??1;const measure=fineObservations(previous,pieces,options),{heat,raw,fees}=measure
  const seed=new Float64Array(N)
  let work=0,feeFloor=0,hot=0
  for(let i=0;i<N;i++){
    work+=heat[i];hot=Math.max(hot,heat[i]+fees[i])
    const lower=fees[i]/(i>=W*(H-3)?12:16)
    feeFloor+=lower
    seed[i]=heat[i]+(previous?.parts?Math.max(lower,fees[i]/previous.parts[i]):lower)
  }
  let prior
  if(previous){
    // Use the physical completion estimate of the exact old job list when
    // inferring a rate. Never attribute a change of scene to the CPU.
    const had=new Set(previous.areas.map(a=>a.id)),joins=machines.some(m=>!had.has(m.id)||m.ms>0)
    const areas=options.prior||options.assumeForecast||!joins?previous.areas:
      (feeTable(options.extra??0),queuesFlat(0,previous.pieces,previous.atoms,previous.areas,raw).areas)
    prior={width:1920,height:1080,layout:'32x8',who:previous.atoms,heat:previous.heat,tree:previous.tree,areas}
  }
  // The tree knows single cells only: there the longest band among all threads weighs as much as the whole cell among BAND of them.
  const plan=advance(prior,seed,machines.map(m=>({...m,cores:Math.max(1,Math.ceil(m.cores*BAND))})),{dx:32,dy:8,blend:1,way:options.way,learn:options.learn,exchange:options.exchange,threads:false,allowHold:false})
  plan.areas=plan.areas.map((a,i)=>({...a,cores:machines[a.m??i].cores}))
  if(options.fine)throw RangeError('fine is not part of the quick step')
  feeTable(options.extra??0);let selected=queuesFlat(0,null,plan.who,plan.areas,heat),tree=plan.tree,held=false
  const index=new Map(machines.map((m,i)=>[m.id,i]))
  if(previous&&previous.areas.length===machines.length&&previous.areas.every(a=>index.has(a.id))){
    const old=new Map(previous.areas.map(a=>[a.id,a]))
    const mapping=previous.areas.map(a=>index.get(a.id))
    const areas=plan.areas.map(a=>({...a,points:old.get(a.id).points.slice(),count:old.get(a.id).count}))
    const atoms=new Int16Array(N)
    let equal=true
    for(let i=0;i<N;i++){atoms[i]=mapping[previous.atoms[i]];if(atoms[i]!==plan.who[i])equal=false}
    const keep=queuesFlat(1,previous.pieces,atoms,areas,heat)
    let stable=keep
    if(!equal){
      const recut=queuesFlat(2,null,atoms,areas,heat)
      if(better(recut,keep))stable=recut
    }
    if(!better(selected,stable)){selected=stable;held=true;tree=previous.tree}
  }
  const {areas,atoms,cells,fee,max,min,spread}=selected
  const P=selected.P,count=selected.count,jobs=new Flat(count),parts=new Uint8Array(N),who=jobs.m;let at=0
  for(const a of areas){const l=cells[a.m],m=a.m;for(let q=0;q<l.length;q++){
    const i=l[q],x=P.x[i],y=P.y[i],w=P.w[i],h=P.h[i],size=w*h
    jobs.x[at]=x;jobs.y[at]=y;jobs.w[at]=w;jobs.h[at]=h;who[at++]=m
    for(let r=y;r<y+h;r++)for(let j=r*W+x,e=j+w;j<e;j++)parts[j]=size
  }}
  let speed=0,delay=0,path=0,hard=Infinity
  for(const m of areas){
    speed+=m.speed;delay+=m.speed*m.way;path=Math.max(path,m.way)
    hard=Math.min(hard,m.way+BAND*hot*m.cores/m.speed)
  }
  const floor=Math.max(hard,path,(work+delay+feeFloor)/speed)
  return {width:1920,height:1080,tree,heat,areas,who,pieces:jobs,atoms,parts,work,fee,max,min,spread,floor,hard,held}
}
