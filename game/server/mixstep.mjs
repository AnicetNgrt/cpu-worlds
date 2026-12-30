// One pure frame step for an entire picture. No clocks, global caches or I/O.
// Coordinates are integer pixels. Costs are in thread-ms. Elapsed times,
// paths and makespans are in ms. Jobs are aligned to the native 32 x 8 grid.
import {advance} from './mixtree.mjs'
const W=60,H=135,N=W*H
const bound=(a,l,h)=>Math.max(l,Math.min(h,a))
function observations(previous,pieces,opt){
  const before=opt.prior??previous?.heat
  const raw=new Float64Array(N),heat=new Float64Array(N),fees=new Float64Array(N)
  const occupied=new Uint8Array(N),alpha=before?.length===N?bound(opt.blend??.27,0,1):1
  let count=0
  for(const p of pieces){
    const x=(p.x??p[0])/32,y=(p.y??p[1])/8,w=(p.w??p.width??p[2])/32,h=(p.h??p.height??p[3])/8
    if(!Number.isInteger(x)||!Number.isInteger(y)||!Number.isInteger(w)||!Number.isInteger(h)||
       x<0||y<0||w<1||h<1||w>4||h>4||x+w>W||y+h>H)throw RangeError('32 by 8 alignment or extent')
    const extra=p.extra??p[5]??opt.extra??0
    const work=p.work??p[4]??Math.max(0,p.ms-extra)
    if(!(Number.isFinite(extra)&&extra>=0&&Number.isFinite(work)&&work>=0))throw RangeError('piece timing')
    // Keep fine structure in the prior after a coarser observation. Only
    // the integral over the reported rectangle was measured this time.
    let known=0
    if(before&&!opt.uniform)for(let r=y;r<y+h;r++)for(let c=x;c<x+w;c++)known+=before[r*W+c]
    const fraction=known>0?work/known:0,flat=work/(w*h)
    for(let r=y;r<y+h;r++)for(let c=x;c<x+w;c++){
      const index=r*W+c
      if(occupied[index])throw RangeError('duplicate cell')
      occupied[index]=1;count++
      const value=raw[index]=known>0?before[index]*fraction:flat
      heat[index]=alpha===1?value:before[index]+(value-before[index])*alpha
      fees[index]=extra
    }
  }
  if(count!==N)throw RangeError('incomplete picture')
  return {raw,heat,fees}
}
function loads(field,fee,x,y,w,h){
  let cost=0,plus=0
  for(let r=y;r<y+h;r++)for(let j=W*r+x,j1=j+w;j<j1;j++){cost+=field[j];plus+=fee[j]}
  return {x:x*32,y:y*8,w:w*32,h:h*8,work:cost,extra:plus/(w*h),ms:cost+plus/(w*h)}
}
function assignLoads(queue,cores){
  queue.sort((a,b)=>b.ms-a.ms||a.y-b.y||a.x-b.x)
  const threads=new Float64Array(Math.max(1,Math.min(queue.length,Math.round(cores))))
  let end=0
  for(const job of queue){
    let m=0
    for(let i=1;i<threads.length;i++)if(threads[i]<threads[m])m=i
    end=Math.max(end,threads[m]+=job.ms)
  }
  return end
}
function branch(x,y,w,h,field,fees,axis){
  let a,b
  if(axis){
    const l=w>>1
    a=loads(field,fees,x,y,l,h)
    b=loads(field,fees,x+l,y,w-l,h)
  }else{
    const t=h>>1
    a=loads(field,fees,x,y,w,t)
    b=loads(field,fees,x,y+t,w,h-t)
  }
  return [a,b]
}
// Split an expensive task along the most even measured split. Alternative
// thresholds are evaluated with the same overhead and physical thread count.
function refine(q,budget,field,fees){
  const result=[]
  let changed=false
  for(const job of q){
    const {work,extra}=job
    const x=job.x/32,y=job.y/8,w=job.w/32,h=job.h/8
    if((w===1&&h===1)||work+extra<=budget){result.push(job);continue}
    const parts=branch(x,y,w,h,field,fees,w>=h)
    if(w>1&&h>1){
      const alt=branch(x,y,w,h,field,fees,w<h)
      if(Math.max(alt[0].ms,alt[1].ms)+1e-8<Math.max(parts[0].ms,parts[1].ms)){
        parts[0]=alt[0];parts[1]=alt[1]
      }
    }
    result.push(parts[0],parts[1]);changed=true
  }
  return changed?result:null
}
// If all four corner sample centres have the same owner the entire
// rectangle of sample centres is inside that convex polygon. The last
// row has a clipped height of 24. Its children have 8 and 16 rows.
function cover(atoms,n,field,fees){
  const all=Array.from({length:n},()=>[])
  function take(x,y,w,h){
    const i=y*W+x,j=i+(h-1)*W
    const a=atoms[i],b=atoms[i+w-1],c=atoms[j],d=atoms[j+w-1]
    if(a===b&&b===c&&c===d){
      all[a].push(loads(field,fees,x,y,w,h))
      return
    }
    const l=(a===c)+(b===d),r=(a===b)+(c===d)
    if(w>1&&(h===1||l>r||l===r&&w>=h)){
      const s=w>>1
      take(x,y,s,h);take(x+s,y,w-s,h)
    }else{
      const s=h>>1
      take(x,y,w,s);take(x,y+s,w,h-s)
    }
  }
  for(let y=0;y<H;y+=4)for(let x=0;x<W;x+=4)take(x,y,4,Math.min(4,H-y))
  return all
}
// options.top (cfg.poly.top): no piece longer than this share of its machine's drawing time, however good the planned end already is. 0 or unset = no limit
let TOP=0
function cost(owner,start,heat,fees,mode){
  const cores=owner.cores
  let queue=start,best=queue,ms=assignLoads(queue,cores)
  if(mode==='keep')return {best,ms}
  let total=0
  for(const p of start)total+=p.ms
  const ideal=total/cores
  if(TOP>0&&mode==='mix'){for(let z;queue.some(p=>p.ms>TOP*ideal)&&(z=refine(queue,TOP*ideal,heat,fees));)queue=z;best=queue;ms=assignLoads(queue,cores)}
  // Check a spectrum of batch sizes. The first list is the maximal
  // coalescing allowed at each edge. Every extra split is charged.
  for(let k=0;k<4;k++){
    if(mode!=='fine'&&ms<=ideal+1e-6)break
    queue=refine(queue,mode==='fine'?-1:Math.max(.000001,Math.min(ms,ideal)*(.76/(1<<k))),heat,fees)
    if(!queue)break
    let bill=0
    for(const p of queue)bill+=p.ms
    if(mode!=='fine'&&bill/cores>=ms-1e-6)break
    const t=assignLoads(queue,cores)
    if(mode==='fine'||t<ms-1e-6){ms=t;best=queue}
  }
  return {best,ms}
}
function queues(prev,atoms,areas,measure,policy){
  const {heat,fees}=measure,k=areas.length
  let cells
  if(policy==='keep'){
    cells=Array.from({length:k},()=>[])
    for(const p of prev.pieces){
      const x=p.x/32,y=p.y/8
      cells[atoms[W*y+x]].push(loads(heat,fees,x,y,p.w/32,p.h/8))
    }
  }else cells=cover(atoms,k,heat,fees)
  let max=0,min=Infinity,fee=0,count=0
  const chosen=areas.map(a=>{
    const {best,ms}=cost(a,cells[a.m],heat,fees,policy)
    if(!best.length)throw Error('empty job list')
    const end=a.way+ms*a.cores/a.speed
    min=Math.min(min,end);max=Math.max(max,end)
    count+=best.length;cells[a.m]=best
    let work=0,extra=0,top=0
    for(const p of best){work+=p.work;extra+=p.extra;top=Math.max(top,p.ms)}
    fee+=extra
    return {...a,work,extra,top,ms:end,pieces:best.length}
  })
  return {atoms,areas:chosen,cells,count,fee,max,min,spread:max-min}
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
  TOP=options.top||0;const measure=observations(previous,pieces,options),{heat,raw,fees}=measure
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
    const areas=options.prior||options.assumeForecast?previous.areas:
      queues(previous,previous.atoms,previous.areas,{heat:raw,fees},'keep').areas
    prior={width:1920,height:1080,layout:'32x8',who:previous.atoms,heat:previous.heat,tree:previous.tree,areas}
  }
  const plan=advance(prior,seed,machines,{dx:32,dy:8,blend:1,way:options.way,learn:options.learn,exchange:options.exchange,threads:false,allowHold:false})
  const variant=options.fine?'fine':'mix'
  let selected=queues(null,plan.who,plan.areas,measure,variant),tree=plan.tree,held=false
  const index=new Map(machines.map((m,i)=>[m.id,i]))
  if(previous&&previous.areas.length===machines.length&&previous.areas.every(a=>index.has(a.id))){
    const old=new Map(previous.areas.map(a=>[a.id,a]))
    const mapping=previous.areas.map(a=>index.get(a.id))
    const areas=plan.areas.map(a=>({...a,points:old.get(a.id).points.slice(),count:old.get(a.id).count}))
    const atoms=new Int16Array(N)
    let equal=true
    for(let i=0;i<N;i++){atoms[i]=mapping[previous.atoms[i]];if(atoms[i]!==plan.who[i])equal=false}
    const keep=queues(previous,atoms,areas,measure,'keep')
    let stable=keep
    if(!equal){
      const recut=queues(null,atoms,areas,measure,variant)
      if(better(recut,keep))stable=recut
    }
    if(!better(selected,stable)){selected=stable;held=true;tree=previous.tree}
  }
  const {areas,atoms,cells,fee,max,min,spread}=selected
  const jobs=[],parts=new Uint8Array(N)
  for(const a of areas)for(const p of cells[a.m]){
    jobs.push({...p,m:a.m,id:a.id})
    const count=p.w*p.h/256
    for(let r=p.y/8;r<(p.y+p.h)/8;r++)parts.fill(count,r*W+p.x/32,r*W+(p.x+p.w)/32)
  }
  const who=Int16Array.from(jobs,p=>p.m)
  let speed=0,delay=0,path=0,hard=Infinity
  for(const m of areas){
    speed+=m.speed;delay+=m.speed*m.way;path=Math.max(path,m.way)
    hard=Math.min(hard,m.way+hot*m.cores/m.speed)
  }
  const floor=Math.max(hard,path,(work+delay+feeFloor)/speed)
  return {width:1920,height:1080,tree,heat,areas,who,pieces:jobs,atoms,parts,work,fee,max,min,spread,floor,hard,held}
}
