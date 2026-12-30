// quicktree.mjs = mixtree.mjs without the comparison plan that allowHold=false never uses (exact/mkquick.py; cfg.poly.quick).
// Whole-picture partition. No I/O, shared state, random numbers or time.
// A cut is one chord shared by the two children. Arbitrary convex cells
// are retained as floating-point coordinates through the entire tree.
const clamp=(x,a,b)=>Math.max(a,Math.min(x,b))
const eps=1e-8
function halves(p,nx,ny,d) {
  const a=[],b=[]
  for(let i=0,j=p.length-2;i<p.length;j=i,i+=2){
    const x=p[j],y=p[j+1],u=p[i],v=p[i+1]
    let f=x*nx+y*ny-d,g=u*nx+v*ny-d
    if(Math.abs(f)<eps)f=0
    if(Math.abs(g)<eps)g=0
    if(f*g<0){
      const t=f/(f-g),s=x+(u-x)*t,r=y+(v-y)*t
      a.push(s,r);b.push(s,r)
    }
    if(g<=0)a.push(u,v)
    if(g>=0)b.push(u,v)
  }
  return [a,b]
}
function normal(p,k){
  // Use the long dimension with a deterministic tilt to keep the cells
  // compact without locking the whole picture to an axis-aligned grid.
  let x=0,y=0
  for(let j=0;j<p.length;j+=2){x+=p[j];y+=p[j+1]}
  x*=2/p.length;y*=2/p.length
  let a=0,b=0,c=0
  for(let j=0;j<p.length;j+=2){
    const u=p[j]-x,v=p[j+1]-y
    a+=u*u;b+=v*v;c+=u*v
  }
  return .5*Math.atan2(2*c,a-b)+(k%2?1:-1)*(.18+.19*(k*.61803398875%1))
}
// Weighted rank selection. The two sides need at least one sample for
// each of their leaves. Do not divide ties between different owners.
function divide(q,i,j,na,nb,p,angle,goal,sa,sb){
  const {idx,z,x,y,weight,counts,sums}=q
  let nx=Math.cos(angle),ny=Math.sin(angle)
  for(let test=-1;test<p.length/2;test++){
    let lo=Infinity,hi=-Infinity
    // A vertex pivot repairs a tenth side. The two children can then
    // each have at most the parent's number of corners, since one end
    // is an existing vertex and at least one other vertex is removed.
    const pivot=test>=0,ax=pivot?p[2*test]:0,ay=pivot?p[2*test+1]:0
    const next=(test+1)%(p.length/2),base=pivot?Math.atan2(p[2*next+1]-ay,p[2*next]-ax):0
    for(let k=i;k<j;k++){
      const m=idx[k]
      let u
      if(pivot){u=Math.atan2(y[m]-ay,x[m]-ax)-base;if(u<0)u+=2*Math.PI}
      else u=nx*x[m]+ny*y[m]
      z[m]=u
      if(u<lo)lo=u
      if(u>hi)hi=u
    }
    if(!(hi-lo>1e-10))continue
    const scale=127/(hi-lo)
    sums.fill(0);counts.fill(0)
    for(let k=i;k<j;k++){
      const m=idx[k],h=(z[m]-lo)*scale|0
      sums[h]+=weight[m];counts[h]++
    }
    let h=0,pre=0,have=0
    while(h<127){
      const n=have+counts[h],v=pre+sums[h]
      if(n>j-i-nb||n>=na&&v>=goal)break
      have=n;pre=v;h++
    }
    const group=[]
    let l=-Infinity,r=Infinity
    for(let k=i;k<j;k++){
      const m=idx[k],u=z[m],bin=(u-lo)*scale|0
      if(bin===h)group.push(m)
      else if(bin<h&&u>l)l=u
      else if(bin>h&&u<r)r=u
    }
    group.sort((a,b)=>z[a]-z[b])
    let cut=NaN,best=Infinity,count=0
    for(let k=0;k<=group.length;k++){
      const u=k<group.length?z[group[k]]:r,n=have+k
      if(n>=na&&n<=j-i-nb&&u-l>1e-10){
        const err=Math.max((pre-goal)/sa,(goal-pre)/sb)
        if(err<best){best=err;cut=(l+u)*.5;count=n}
      }
      if(k<group.length){l=u;pre+=weight[group[k]]}
    }
    if(!Number.isFinite(cut))continue
    let d=cut
    if(pivot){
      nx=-Math.sin(base+cut);ny=Math.cos(base+cut)
      d=nx*ax+ny*ay
    }
    const [a,b]=halves(p,nx,ny,d)
    if(a.length>18||b.length>18||a.length<6||b.length<6)continue
    let m=i
    for(let k=i;k<j;k++){
      const t=idx[k]
      if(z[t]<cut){idx[k]=idx[m];idx[m++]=t}
    }
    if(m-i!==count)throw Error('partition rank')
    return {a,b,m,pivot}
  }
  throw RangeError('Need distinct piece centres within both children')
}
function score(areas){
  let max=0,min=Infinity
  for(const a of areas){if(a.ms>max)max=a.ms;if(a.ms<min)min=a.ms}
  return {max,min,spread:max-min}
}
// Remove one leaf by splicing its sibling into the old branch. A new
// machine divides an existing busy leaf. All other normals survive.
function layout(old,ids,machines){
  function prune(t){
    if(!t)return null
    if(!t.left)return ids.has(t.id)?{id:t.id,load:old.areas[oldMap.get(t.id)].work}:null
    const l=prune(t.left),r=prune(t.right)
    return l&&r?{angle:t.angle,left:l,right:r}:l||r
  }
  function leaves(t,out=[]){
    if(t.left){leaves(t.left,out);leaves(t.right,out)}
    else out.push(t)
    return out
  }
  function count(t){
    t.n=1;t.depth=0
    if(t.left){
      t.n=count(t.left)+count(t.right)
      t.depth=1+Math.max(t.left.depth,t.right.depth)
    }
    return t.n
  }
  function build(a,b){
    if(b-a===1)return {id:machines[a].id}
    const m=(a+b)>>1
    return {left:build(a,m),right:build(m,b)}
  }
  const oldMap=new Map(old?.areas.map((a,i)=>[a.id,i]))
  let t=prune(old?.tree)
  if(t){
    const l=leaves(t)
    for(const a of machines)if(!oldMap.has(a.id)){
      let k=0
      for(let j=1;j<l.length;j++)if(l[j].load>l[k].load)k=j
      const u=l[k],load=u.load/2
      u.left={id:u.id,load};u.right={id:a.id,load}
      delete u.id;delete u.load
      l[k]=u.left;l.push(u.right)
    }
    count(t)
  }
  if(!t||t.depth>Math.max(3,Math.ceil(Math.log2(machines.length))+2)){
    t=build(0,machines.length);count(t)
  }
  return t
}
function copyTree(t){
  return t.left?{angle:t.angle,left:copyTree(t.left),right:copyTree(t.right),n:t.n}:{id:t.id,n:1}
}
const duration=(m,a)=>m.way+Math.max(a.work,a.top*m.cores)/m.speed
// Model the order of the expensive jobs on physical threads. In
// particular, nine equally heavy tasks on eight cores require two
// rounds. Inferring machine speed from their sum alone creates a
// fictitious slowdown which changes sides after every redraw.
function schedule(plan,weight){
  const {areas,who}=plan
  const queues=areas.map(()=>[])
  for(let i=0;i<weight.length;i++)queues[who[i]].push(weight[i])
  for(const a of areas){
    const l=queues[a.m],threads=Math.max(1,Math.min(l.length,Math.round(a.cores)))
    if(threads===1||threads>=l.length||a.top===0)continue
    const load=new Float64Array(threads)
    l.sort((a,b)=>b-a)
    let last=0,id=0
    for(const w of l){
      const t=load[id]+=w
      if(t>last)last=t
      id=0
      for(let j=1;j<threads;j++)if(load[j]<load[id])id=j
    }
    a.ms=a.way+last*a.cores/a.speed
  }
  return Object.assign(plan,score(areas))
}
function evaluate(areas,who,weight,tree){
  const result=areas.map(a=>({...a,count:0,work:0,top:0}))
  for(let i=0;i<who.length;i++){
    const a=result[who[i]]
    a.work+=weight[i];a.top=Math.max(a.top,weight[i]);a.count++
  }
  for(const a of result)a.ms=duration(a,a)
  return {areas:result,who,tree,...score(result)}
}
// The previous plan and the new plan must be costed on the SAME latest
// observations. A sub-timer change between equal alternatives is noise.
function prefer(a,b,tolerance){
  return !b||a.max<b.max-tolerance||
    (a.max<=b.max+1e-8&&a.spread<b.spread-tolerance)
}
function transpose(tree,x,y){
  if(tree.left){
    transpose(tree.left,x,y);transpose(tree.right,x,y)
  }else if(tree.id===x)tree.id=y
  else if(tree.id===y)tree.id=x
}
// A polygon containing one very hot indivisible task may stay late no
// matter how far its borders move. Exchange its machine with one from
// a cool region, then recut the tree. Never keep a worse complete plan.
function exchange(plan,floor,eps){
  const heavy=plan.areas.reduce((a,b)=>a.ms>b.ms?a:b)
  if(heavy.ms<floor+eps)return
  const peak=heavy.way+heavy.top*heavy.cores/heavy.speed
  if(peak<floor+eps)return
  let best=peak-eps,other
  for(const a of plan.areas)if(a!==heavy){
    const end=Math.max(heavy.way+a.top*heavy.cores/heavy.speed,
                       a.way+heavy.top*a.cores/a.speed)
    if(end<best){best=end;other=a}
  }
  if(!other)return
  const tree=copyTree(plan.tree)
  transpose(tree,heavy.id,other.id)
  return tree
}
// At the last fork a one-sample motion can save an entire round of
// eight threads. Try the nearest distinct cuts on this chord before
// exchanging a machine. Each candidate is scheduled in decreasing cost.
function fitPair(q,i,j,p,u,v,cut,angle) {
  const {idx,z,actual:w}=q,{m}=cut
  if(j-i>480||j-i<3||cut.pivot)return cut
  let sum=0,peak=0
  for(let k=i;k<j;k++){const a=w[idx[k]];sum+=a;peak=Math.max(peak,a)}
  const goal=(sum+u.way*u.speed+v.way*v.speed)/(u.speed+v.speed)
  if(peak<.25*(goal-Math.max(u.way,v.way))*Math.min(u.speed/u.cores,v.speed/v.cores))return cut
  const nu=Math.round(u.cores),nv=Math.round(v.cores)
  const l=new Float64Array(nu),r=new Float64Array(nv)
  const nx=Math.cos(angle),ny=Math.sin(angle)
  const order=Array.from(idx.subarray(i,j)).sort((a,b)=>w[b]-w[a])
  const limits=order.map(k=>z[k]).sort((a,b)=>a-b)
  let best=Infinity,spread=Infinity,choice=cut
  for(let step=0;step<9;step++){
    const h=m-i+(step%2?(step+1)/2:-step/2)
    if(h===0||h<1||h>=limits.length||limits[h]-limits[h-1]<1e-8)continue
    const d=(limits[h]+limits[h-1])*.5
    l.fill(0);r.fill(0)
    let L=0,R=0
    for(const k of order){
      const a=z[k]<d?l:r
      let g=0
      for(let m=1;m<a.length;m++)if(a[m]<a[g])g=m
      const t=a[g]+=w[k]
      if(a===l)L=Math.max(L,t);else R=Math.max(R,t)
    }
    const aa=u.way+L*u.cores/u.speed,bb=v.way+R*v.cores/v.speed
    const e=Math.max(aa,bb),s=Math.abs(aa-bb)
    if(e>best-1e-7&&(e>best+1e-8||s>=spread-1e-7))continue
    if(step){
      const [a,b]=halves(p,nx,ny,d)
      if(a.length>18||b.length>18||a.length<6||b.length<6)continue
      choice={a,b,m:i+h,d}
    }
    best=e;spread=s
  }
  if(choice!==cut){
    let h=i
    for(let k=i;k<j;k++)if(z[idx[k]]<choice.d){
      const t=idx[k];idx[k]=idx[h];idx[h++]=t
    }
    if(h!==choice.m)throw Error('pair rank')
  }
  return choice
}

function cutPlan(q,tree,ids,machines){
  const {idx,weight,width,height,actual}=q,n=idx.length
  const areas=machines.map(a=>({...a,work:0,top:0,count:0,ms:0,points:null}))
  const who=new Int16Array(n)
  function budget(t){
    if(t.left){
      budget(t.left);budget(t.right)
      t.speed=t.left.speed+t.right.speed;t.delay=t.left.delay+t.right.delay
    }else{
      const a=areas[ids.get(t.id)]
      t.speed=a.speed;t.delay=a.way*a.speed
    }
  }
  function grow(t,i,j,p,key){
    if(!t.left){
      const m=ids.get(t.id),r=areas[m];r.points=p;r.count=j-i
      for(let k=i;k<j;k++){
        const s=idx[k];who[s]=m;r.work+=actual[s];r.top=Math.max(r.top,actual[s])
      }
      r.ms=duration(r,r)
      return
    }
    let w=0
    for(let k=i;k<j;k++)w+=weight[idx[k]]
    const a=t.left,b=t.right
    // Equal predicted finish time on the two sides, including the
    // fixed cost paid by each machine before drawing can finish.
    const goal=clamp(a.speed*(w+t.delay)/t.speed-a.delay,0,w)
    const angle=t.angle??normal(p,key)
    let cut
    for(let tries=0;tries<3&&!cut;tries++){
      try{
        t.angle=angle+tries*.237987157
        cut=divide(q,i,j,a.n,b.n,p,t.angle,goal,a.speed,b.speed)
      }catch(e){if(tries===2||!(e instanceof RangeError))throw e}
    }
    if(a.n===1&&b.n===1)cut=fitPair(q,i,j,p,areas[ids.get(a.id)],areas[ids.get(b.id)],cut,t.angle)
    grow(a,i,cut.m,cut.a,key*2)
    grow(b,cut.m,j,cut.b,key*2+1)
  }
  budget(tree);grow(tree,0,n,[0,0,width,0,width,height,0,height],1)
  return {who,areas,tree,...score(areas)}
}

// Previous is the last result or null. Times must correspond to this
// previous assignment by stable machine id. Heat is thread-ms per piece.
// Use blend=1 with externally smoothed heat. Supply options.prior to
// carry previous heat forward into a moving camera's coordinates.
// options.seen can provide the raw PREVIOUS work before camera motion.
// Bounds for explicit pieces are [left,top,width,height] in screen pixels.
export function advance(previous,heat,machines,options={}){
  const width=options.width??1920,height=options.height??1080
  const dx=options.dx??options.cell??16,dy=options.dy??options.cell??16
  const cols=Math.ceil(width/dx),n=machines.length,N=heat.length,pieces=options.pieces
  if(n<1||n>128||N<n||N!==(pieces?pieces.length:cols*Math.ceil(height/dy)))throw RangeError('partition dimensions')
  const ids=new Map(machines.map((a,i)=>[a.id,i]))
  if(ids.size!==n)throw RangeError('duplicate machine')
  const label=options.layout??(pieces?pieces:dx+'x'+dy)
  const same=previous?.width===width&&previous.height===height&&previous.who.length===N&&previous.layout===label
  const old=new Map(previous?.areas.map(a=>[a.id,a]))
  const prior=options.prior??(same?previous.heat:null)
  const blend=prior?.length===N?clamp(options.blend??.27,0,1):1
  const idx=new Int32Array(N),x=new Float64Array(N),y=new Float64Array(N),z=new Float64Array(N),weight=new Float64Array(N)
  let total=0,peak=0,top=0
  for(let j=0;j<N;j++){
    idx[j]=j
    if(pieces){
      const u=pieces[j]
      x[j]=u[0]+u[2]/2;y[j]=u[1]+u[3]/2
    }else{
      const a=j%cols*dx,b=(j/cols|0)*dy
      x[j]=a+Math.min(width-a,dx)/2;y[j]=b+Math.min(height-b,dy)/2
    }
    const before=prior?.[j]
    const t=!(heat[j]>=0&&Number.isFinite(heat[j]))?(before??1):
      blend===1||!Number.isFinite(before)?heat[j]:before+blend*(heat[j]-before)
    if(!(t>=0&&Number.isFinite(t)))throw RangeError('bad heat')
    total+=t;weight[j]=t
    if(t>peak){peak=t;top=j}
  }
  // An all-zero report is still a valid image with a real area.
  const rank=total===0?new Float64Array(N).fill(1):weight
  const q={x,y,z,idx,width,height,weight:rank,actual:weight,counts:new Int32Array(128),sums:new Float64Array(128)}
  const last=same&&options.seen?.length===N?options.seen:null
  const timetable=(a,w)=>options.threads===false?a:schedule(a,w)
  const observed=last?timetable(evaluate(previous.areas,previous.who,last,previous.tree),last).areas:null
  let cap=0,delay=0,hard=Infinity,far=0
  const areas=machines.map((m,i)=>{
    const a=old.get(m.id),way=m.way??options.way??25
    const cores=m.cores??8,base=m.speed??cores
    if(!(cores>0&&base>0&&way>=0&&Number.isFinite(cores+base+way)))throw RangeError('bad machine')
    let rate=a?.rate??1
    const ref=observed?.[a?.m]?.ms??a?.ms
    if(a&&m.ms>0&&Number.isFinite(m.ms)&&Number.isFinite(ref)&&ref-a.way>1){
      const r=clamp((ref-a.way)/Math.max(.5,m.ms-a.way),.25,4)
      if(Math.abs(r-1)>.006)rate=clamp(rate*Math.pow(r,options.learn??.32),.125,8)
    }
    const speed=base*rate
    cap+=speed;delay+=speed*way;hard=Math.min(hard,way+peak*cores/speed);far=Math.max(far,way)
    return {id:m.id,m:i,cores,rate,way,speed}
  })
  const load=(total+delay)/cap,floor=Math.max(load,hard,far)
  const tolerance=options.tolerance??.04
  const tree=layout(same?previous:null,ids,machines)
  let plan=timetable(cutPlan(q,tree,ids,areas),weight),held=false,exchanged=false
  if(options.exchange!==false){
    const other=exchange(plan,floor,.2)
    if(other){
      const next=timetable(cutPlan(q,other,ids,areas),weight)
      if(prefer(next,plan,tolerance)){plan=next;exchanged=true}
    }
  }
  if(options.allowHold!==false&&same&&previous.areas.length===n&&previous.areas.every(a=>ids.has(a.id))){
    const map=previous.areas.map(a=>ids.get(a.id))
    const who=new Int16Array(N)
    for(let i=0;i<N;i++)who[i]=map[previous.who[i]]
    const baseline=timetable(evaluate(areas,who,weight,previous.tree),weight)
    for(const a of baseline.areas)a.points=old.get(a.id).points.slice()
    if(options.allowHold!==false&&!prefer(plan,baseline,tolerance)){
      plan=baseline;plan.tree=copyTree(previous.tree);held=true;exchanged=false
    }
  }
  return {width,height,layout:label,heat:weight,load,floor,hard,top,held,exchanged,...plan}
}
