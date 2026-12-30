// polys.mjs   which machine draws which part of the picture, as polygons of equal expected time. Pure calculation: no network, no clock.
// heat: Float32Array W*H, thread-ms per cell (cells of CELL px). machines: [{id,speed,home:[x,y]}], home in picture pixels: where the machine would like to be
// (an owner of a video strip: its strip; a helper: where it was last time). The picture is cut by straight lines again and again: each cut gives both sides exactly the
// time their machines can take on, so all parts are convex polygons and the sums are equal to within one cell.
export const CELL=16,W=120,H=68
const ANGLES=[0,.39,-.39,.79,-.79,1.18,-1.18,1.5708]                      // direction of the cut's normal: 0 = upright cut
const BINS=512
function clip(P,nx,ny,d,side){                                             // the part of a convex polygon with side*(n.p-d)<=0
  const out=[],n=P.length>>1
  for(let i=0;i<n;i++){
    const ax=P[2*i],ay=P[2*i+1],j=(i+1)%n,bx=P[2*j],by=P[2*j+1],fa=side*(ax*nx+ay*ny-d),fb=side*(bx*nx+by*ny-d)
    if(fa<=0)out.push(ax,ay)
    if(fa<0&&fb>0||fa>0&&fb<0){const k=fa/(fa-fb);out.push(ax+k*(bx-ax),ay+k*(by-ay))}
  }
  return out
}
const area=P=>{let s=0;const n=P.length>>1;for(let i=0;i<n;i++){const j=(i+1)%n;s+=P[2*i]*P[2*j+1]-P[2*j]*P[2*i+1]}return Math.abs(s)/2}
const round_=P=>{let s=0;const n=P.length>>1;for(let i=0;i<n;i++){const j=(i+1)%n;s+=Math.hypot(P[2*j]-P[2*i],P[2*j+1]-P[2*i+1])}return s}
/** Returns {who:Int16Array(W*H) index into machines, areas:[{points,ms}]}: ms = expected time of the machine for its part. */
export function split(heat,machines){
  const who=new Int16Array(W*H),areas=machines.map(()=>null),all=new Int32Array(W*H);for(let i=0;i<all.length;i++)all[i]=i
  const bin=new Float64Array(BINS)
  const cut=(cells,P,set)=>{
    let sum=0;for(let i=0;i<cells.length;i++)sum+=heat[cells[i]]
    if(set.length===1){for(let i=0;i<cells.length;i++)who[cells[i]]=set[0];areas[set[0]]={points:P.map(x=>Math.round(x)),ms:sum/machines[set[0]].speed,work:sum};return}
    let best=null
    for(const a of ANGLES){
      const nx=Math.cos(a),ny=Math.sin(a);let lo=Infinity,hi=-Infinity
      for(let i=0;i<P.length;i+=2){const q=P[i]*nx+P[i+1]*ny;if(q<lo)lo=q;if(q>hi)hi=q}
      const line=[...set].sort((p,q)=>machines[p].home[0]*nx+machines[p].home[1]*ny-machines[q].home[0]*nx-machines[q].home[1]*ny),half=line.length>>1
      const A=line.slice(0,half),B=line.slice(half),sa=A.reduce((s,m)=>s+machines[m].speed,0),sb=B.reduce((s,m)=>s+machines[m].speed,0),want=sum*sa/(sa+sb)
      bin.fill(0);const k=BINS/(hi-lo+1e-6)
      for(let i=0;i<cells.length;i++){const c=cells[i],q=((c%W+.5)*nx+((c/W|0)+.5)*ny)*CELL;bin[Math.min(BINS-1,Math.max(0,(q-lo)*k|0))]+=heat[c]}
      let s=0,b=0;while(b<BINS-1&&s+bin[b]<want)s+=bin[b++]
      const d=lo+(b+(bin[b]?Math.min(1,(want-s)/bin[b]):.5))/k,PA=clip(P,nx,ny,d,1),PB=clip(P,nx,ny,d,-1);if(PA.length<6||PB.length<6)continue
      // compact parts, and machines close to where they want to be
      let far=0;for(const m of A)far+=Math.max(0,machines[m].home[0]*nx+machines[m].home[1]*ny-d);for(const m of B)far+=Math.max(0,d-machines[m].home[0]*nx-machines[m].home[1]*ny)
      const shape=round_(PA)**2/Math.max(1,area(PA)*half)+round_(PB)**2/Math.max(1,area(PB)*(line.length-half)),price=shape+.05*far/set.length
      if(!best||price<best.price)best={price,nx,ny,d,A,B,PA,PB}
    }
    if(!best){const h=set.length>>1;const n=cells.length>>1;cut(cells.slice(0,n),P,set.slice(0,h));cut(cells.slice(n),P,set.slice(h));return}
    const L=[],R=[];for(let i=0;i<cells.length;i++){const c=cells[i];(((c%W+.5)*best.nx+((c/W|0)+.5)*best.ny)*CELL<=best.d?L:R).push(c)}
    cut(L,best.PA,best.A);cut(R,best.PB,best.B)
  }
  cut(all,[0,0,1920,0,1920,1080,0,1080],machines.map((_,i)=>i))
  return {who,areas}
}
/** How long the picture would take now with an earlier split: the slowest machine, ms. */
export function slowest(who,heat,machines){const t=new Float64Array(machines.length);for(let i=0;i<who.length;i++)t[who[i]]+=heat[i];let m=0;for(let i=0;i<t.length;i++)m=Math.max(m,t[i]/machines[i].speed);return m}
/** The smallest number of machines that reaches the wanted time per picture (60 a second), else the one after which one more brings under 2 %. work: thread-ms, speeds: fastest first. */
export function howMany(work,speeds,least,o={}){
  const want=o.want??1000/60,way=o.way??20;let sum=0,best=least,ms=Infinity;const at=[]
  for(let n=1;n<=speeds.length;n++){sum+=speeds[n-1];const t=work/sum+(n>least?way:o.own??8);at.push(t);if(n<least)continue
    if(n===least||t<ms*.98){ms=t;best=n}
    if(t<=want)return {n,ms:t}}
  return {n:best,ms}
}

/** A machine that owns a video strip can only draw inside that strip (it takes no other tiles until it is through). So: every owner keeps the top of its strip, as much as it
 *  can draw in the time T; everything below goes to the free machines, cut by slanted lines into parts of equal time. T is the smallest time in which the whole picture fits.
 *  strips: [{m,x0,x1}] with m an index into machines; the machines no strip names are free. o.way: ms a free machine needs before its first tile. */
// The projection of a cell onto a helper cut depends only on the tilt.
// Keep just the last lattice. Filtering in projected order preserves
// the original raster order of ties and every prefix sum.
let fitted
function fitProjection(tilt){
  if(fitted&&fitted.tilt===tilt)return fitted
  const p=Float64Array.from({length:W*H},(_,i)=>
    ((i%W)+.5)*CELL+tilt*(((i/W|0)+.5)*CELL-540))
  const order=Uint16Array.from(p.keys()).sort((a,b)=>p[a]-p[b]||a-b)
  return fitted={tilt,p,order}
}
export function fit(heat,strips,machines,o={}){
  const way=o.way??25,tilt=o.tilt??.18,own=new Set(strips.map(s=>s.m)),free=machines.map((_,i)=>i).filter(i=>!own.has(i)),who=new Int16Array(W*H).fill(-1),areas=machines.map(()=>null)
  const cell=(c,r)=>r*W+c,sum=strips.map(s=>{let t=0;s.c0=Math.max(0,Math.ceil(s.x0/CELL-.5));s.c1=Math.min(W,Math.ceil(s.x1/CELL-.5));for(let r=0;r<H;r++)for(let c=s.c0;c<s.c1;c++)t+=heat[cell(c,r)];return t})
  const all=sum.reduce((a,b)=>a+b,0),hands=free.reduce((a,m)=>a+machines[m].speed,0)
  // An owner of two strips has its time only once: it is spread over them by their work.
  const mine=new Map();strips.forEach((s,i)=>mine.set(s.m,(mine.get(s.m)??0)+sum[i]))
  const room=T=>{let t=Math.max(0,T-way)*hands;for(const [m,w] of mine)t+=Math.min(w,T*machines[m].speed);return t}
  let lo=0,hi=0;for(const [m,w] of mine)hi=Math.max(hi,w/machines[m].speed);if(free.length)for(let i=0;i<40;i++){const T=(lo+hi)/2;room(T)>=all?hi=T:lo=T}
  const T=hi,order=strips.map((_,i)=>i).sort((a,b)=>strips[a].x0-strips[b].x0),keep=strips.map((s,i)=>sum[i]*Math.min(1,T*machines[s.m].speed/Math.max(1e-6,mine.get(s.m))))
  const flat=strips.map((s,i)=>{if(keep[i]>=sum[i]-1e-6)return H*CELL;let t=0;for(let r=0;r<H;r++){let q=0;for(let c=s.c0;c<s.c1;c++)q+=heat[cell(c,r)];if(t+q>=keep[i])return (r+(keep[i]-t)/Math.max(1e-9,q))*CELL;t+=q}return H*CELL})
  const sky=[],height=new Float64Array(W*H);let left=0                                                    // the lower edge of the owners' parts, from left to right
  order.forEach((i,k)=>{
    const s=strips[i],a=order[k-1],b=order[k+1],xc=(s.x0+s.x1)/2;let slope=0
    if(flat[i]<1080){const l=a===undefined?flat[i]:Math.min(1080,flat[a]),r=b===undefined?flat[i]:Math.min(1080,flat[b]);slope=Math.max(-.6,Math.min(.6,(r-l)/(2*(s.x1-s.x0))))}
    let y=1080
    if(flat[i]<1080){                                                      // the same slope for the whole strip, moved until the owner's sum is right
      const l=[]
      for(let r=0;r<H;r++)for(let c=s.c0;c<s.c1;c++){
        const id=cell(c,r)
        height[id]=(r+.5)*CELL-slope*((c+.5)*CELL-xc)
        l.push(id)
      }
      if(slope!==0)l.sort((p,q)=>height[p]-height[q])
      let t=0,j=0
      while(j<l.length&&t+heat[l[j]]/2<keep[i])t+=heat[l[j++]]
      for(let n=0;n<l.length;n++){who[l[n]]=n<j?s.m:-2;if(n>=j)left+=heat[l[n]]}
      y=j?height[l[Math.min(j,l.length-1)]]-CELL/2:0
    }else for(let r=0;r<H;r++)for(let c=s.c0;c<s.c1;c++)who[cell(c,r)]=s.m
    const at=x=>Math.max(0,Math.min(1080,y+slope*(x-xc))),yl=at(s.x0),yr=at(s.x1);sky.push([s.x0,yl],[s.x1,yr])
    const P=[s.x0,0,s.x1,0,s.x1,yr,s.x0,yl].map(Math.round),old=areas[s.m];if(!old||keep[i]>old.work)areas[s.m]={points:P,ms:0,work:keep[i]}
  })
  if(free.length&&left>0){
    const projected=fitProjection(tilt),l=[]
    for(let i=0;i<projected.order.length;i++){
      const index=projected.order[i]
      if(who[index]===-2)l.push(index)
    }
    const line=[...free].sort((a,b)=>machines[a].home[0]-machines[b].home[0])
    let j=0,t=0,done=0
    const cuts=[-Infinity]
    line.forEach((m,k)=>{
      done+=left*machines[m].speed/hands
      while(j<l.length&&(k===line.length-1||t+heat[l[j]]/2<done)){
        who[l[j]]=m
        t+=heat[l[j++]]
      }
      cuts.push(k===line.length-1||j>=l.length?Infinity:projected.p[l[j]]-CELL/2)
    })
    const side=c=>x=>x+tilt*(1080-540)-c
    line.forEach((m,k)=>{                                                    // the part below the sky between two slanted lines, as one outline
      const A=cuts[k],B=cuts[k+1],P=[],inside=([x,y])=>{const u=x+tilt*(y-540);return u>=A&&u<=B};if(!(B>A)){areas[m]=null;return}
      const hit=c=>{for(let i=0;i+1<sky.length;i++){const [x,y]=sky[i],[u,v]=sky[i+1],f=x+tilt*(y-540)-c,g=u+tilt*(v-540)-c;if(f<=0&&g>0){const q=f/(f-g);return [x+q*(u-x),y+q*(v-y)]}}return null}
      const a=A===-Infinity?null:hit(A),b=B===Infinity?null:hit(B);if(a)P.push(a);for(const s of sky)if(inside(s))P.push(s);if(b)P.push(b)
      const foot=(c,e)=>Number.isFinite(c)?Math.max(0,Math.min(1920,c-tilt*540)):e;P.push([foot(B,1920),1080],[foot(A,0),1080])
      areas[m]={points:P.flat().map(Math.round),ms:0,work:0}
    })
  }
  for(let i=0;i<who.length;i++)if(who[i]===-2||who[i]===-1)who[i]=strips.length?strips[0].m:0
  const T_=new Float64Array(machines.length);for(let i=0;i<who.length;i++)T_[who[i]]+=heat[i]
  areas.forEach((a,m)=>{a??=areas[m]={points:[],ms:0,work:0};a.work=T_[m];a.ms=T_[m]/machines[m].speed+(own.has(m)?0:way)})
  return {who,areas,T}
}

/** Like fit(), but without straight cuts: the parts are put together from the very pieces the machines draw (at most 128 x 32 pixels) and grow around the heat, so their outlines
 *  have as many corners as they need. Owners stay inside their strip; the free machines share everything else. homes: where each free machine had its part last time. */
export function grow(heat,strips,machines,o={}){
  const way=o.way??25,own=new Set(strips.map(s=>s.m)),free=machines.map((_,i)=>i).filter(i=>!own.has(i)),N=machines.length,at=new Int16Array(W*H).fill(-1),L=[]
  strips.forEach((s,k)=>{for(let y=0;y<1080;y+=32)for(let c=s.x0>>7;c<<7<s.x1;c++){
    const x=Math.max(s.x0,c<<7),e=Math.min(s.x1,c+1<<7),h=Math.min(32,1080-y),t={x,y,w:e-x,h,m:s.m,k,work:0,who:-1,near:null,cx:x+(e-x)/2,cy:y+h/2};let n=0
    for(let r=y/CELL;r<(y+h)/CELL&&r<H;r++)for(let q=x/CELL|0;q<e/CELL;q++){const part=Math.min(1,(y+h)/CELL-r);t.work+=heat[r*W+q]*part;at[r*W+q]=L.length;n+=part}
    t.hot=Math.log(t.work/Math.max(1,n)+.05);L.push(t)}})
  const n=L.length;for(let i=0;i<n;i++)L[i].near=[]
  const link=(a,b)=>{if(a>=0&&b>=0&&a!==b&&!L[a].near.includes(b)){L[a].near.push(b);L[b].near.push(a)}}
  for(let r=0;r<H;r++)for(let c=0;c<W;c++){if(c+1<W)link(at[r*W+c],at[r*W+c+1]);if(r+1<H)link(at[r*W+c],at[(r+1)*W+c])}
  // The best time T the whole picture can take, and what each machine should get.
  const sum=new Float64Array(N);let all=0;for(const t of L){sum[t.m]+=t.work;all+=t.work}
  const hands=free.reduce((a,m)=>a+machines[m].speed,0);let lo=0,hi=0;for(const m of own)hi=Math.max(hi,sum[m]/machines[m].speed)
  if(free.length)for(let i=0;i<40;i++){const T=(lo+hi)/2;let t=Math.max(0,T-way)*hands;for(const m of own)t+=Math.min(sum[m],T*machines[m].speed);t>=all?hi=T:lo=T}
  const T=hi,goal=new Float64Array(N);let left=0;for(const m of own){goal[m]=Math.min(sum[m],T*machines[m].speed);left+=sum[m]-goal[m]}for(const m of free)goal[m]=Math.max(1e-6,left*machines[m].speed/hands)
  const got=new Float64Array(N),mid=machines.map(()=>null)
  // First guess where the free machines stand: under the owners' share, spread by heat, each close to its last place.
  if(free.length&&left>1e-6){
    const run=new Float64Array(N),rest=[];for(const t of L){if(run[t.m]+t.work/2<goal[t.m])run[t.m]+=t.work;else rest.push(t)}
    rest.sort((a,b)=>a.cx-b.cx||a.cy-b.cy);const line=[...free].sort((a,b)=>machines[a].home[0]-machines[b].home[0]);let k=0,q=0,x=0,y=0,w=0,done=0
    const per=rest.reduce((a,t)=>a+t.work,0)
    for(const t of rest){x+=t.cx*t.work;y+=t.cy*t.work;w+=t.work;q+=t.work;if(k<line.length&&q>=per*(k+1)/line.length-1e-9){mid[line[k++]]=[x/Math.max(1e-9,w),y/Math.max(1e-9,w)];x=y=w=0}}
    for(;k<line.length;k++)mid[line[k]]=[960,900]
    if(o.keep!==false)for(const m of free){const h=machines[m].home;if(h[2])mid[m]=[.5*mid[m][0]+.5*h[0],.5*mid[m][1]+.5*h[1]]}
  }
  const passes=o.passes??2
  for(let pass=0;pass<passes;pass++){
    for(const t of L)t.who=-1;got.fill(0)
    const edge=machines.map(()=>new Set()),mean=new Float64Array(N),size=new Float64Array(N)
    const take=(m,i)=>{const t=L[i];t.who=m;got[m]+=t.work;const a=t.w*t.h;mean[m]=(mean[m]*size[m]+t.hot*a)/(size[m]+a);size[m]+=a;for(const e of edge)e.delete(i);for(const j of t.near)if(L[j].who<0&&(!own.has(m)||L[j].m===m))edge[m].add(j)}
    for(let k=0;k<strips.length;k++){const m=strips[k].m;if(goal[m]>0){const i=L.findIndex(t=>t.k===k&&t.who<0);if(i>=0)take(m,i)}}
    for(const m of free){if(!mid[m])continue;let b=-1,d=1e18;for(let i=0;i<n;i++)if(L[i].who<0){const q=(L[i].cx-mid[m][0])**2+(L[i].cy-mid[m][1])**2;if(q<d){d=q;b=i}}if(b>=0)take(m,b)}
    const open=new Set([...own,...free.filter(m=>mid[m])])
    while(open.size){
      let m=-1,f=1e9;for(const q of open){const v=got[q]/Math.max(1e-6,goal[q]);if(v<f){f=v;m=q}}
      if(f>=1){break}
      const E=edge[m];if(!E.size){open.delete(m);continue}
      let best=-1,price=1e18;const c=own.has(m)?[(strips.find(s=>s.m===m).x0+strips.find(s=>s.m===m).x1)/2,0]:mid[m],room=goal[m]-got[m]
      for(const i of E){const t=L[i];let mates=0;for(const j of t.near)if(L[j].who===m)mates++
        const v=Math.hypot(t.cx-c[0],own.has(m)?t.cy:t.cy-c[1])/90+.8*Math.abs(t.hot-mean[m])-.9*mates+(t.work>1.6*room?3:0);if(v<price){price=v;best=i}}
      take(m,best)
    }
    // What nobody reached goes to the neighbour with the least work, from the edge inwards.
    for(let again=true;again;){again=false;for(let i=0;i<n;i++)if(L[i].who<0){let b=-1,f=1e18;for(const j of L[i].near){const m=L[j].who;if(m<0||own.has(m)&&L[i].m!==m)continue;const v=(got[m]+L[i].work)/Math.max(1e-6,goal[m]);if(v<f){f=v;b=m}}if(b>=0){L[i].who=b;got[b]+=L[i].work;again=true}}}
    for(const t of L)if(t.who<0){t.who=t.m;got[t.m]+=t.work}
    // Trade tiles at the borders: from the machine that would be last to a neighbour that has time.
    const time=(m,w)=>w/machines[m].speed+(own.has(m)?0:way)
    for(let k=0;k<(o.trades??240);k++){
      const order=[...Array(N).keys()].sort((a,b)=>time(b,got[b])-time(a,got[a]));let moved=false
      for(const a of order.slice(0,6)){
        const now_=time(a,got[a]);let bi=-1,bm=-1,gain=.15
        for(let i=0;i<n;i++){const t=L[i];if(t.who!==a||!(t.work>0))continue
          for(const j of t.near){const b=L[j].who;if(b===a||own.has(b)&&t.m!==b)continue
            const g=now_-Math.max(time(a,got[a]-t.work),time(b,got[b]+t.work));let mates=0;for(const q of t.near)mates+=L[q].who===b?1:L[q].who===a?-1:0
            if(g>.15&&g+.4*mates>gain){gain=g+.4*mates;bi=i;bm=b}}}
        if(bi>=0){const t=L[bi];got[a]-=t.work;got[bm]+=t.work;t.who=bm;moved=true;break}
      }
      if(!moved)break
    }
    if(pass+1<passes)for(const m of free){let x=0,y=0,w=0;for(const t of L)if(t.who===m){const q=t.work+1e-6;x+=t.cx*q;y+=t.cy*q;w+=q}if(w)mid[m]=[x/w,y/w]}
  }
  const who=new Int16Array(W*H);for(let i=0;i<who.length;i++)who[i]=at[i]>=0?L[at[i]].who:strips[0]?.m??0
  const areas=[];for(let m=0;m<N;m++){const l=outline(who,m),ms=got[m]/machines[m].speed+(own.has(m)?0:way);if(!l.length)areas.push({m,points:[],ms:0,work:0});l.forEach((points,i)=>areas.push({m,points,ms:i?null:ms,work:i?0:got[m]}))}
  return {who,areas,T,most:Math.max(...machines.map((_,m)=>got[m]?got[m]/machines[m].speed+(own.has(m)?0:way):0)),mid,tiles:L}
}
// The outer borders of all cells of one machine, corner by corner, the largest first.
export function outline(who,m,cells=null){
  const from=new Map(),is=(c,r)=>c>=0&&r>=0&&c<W&&r<H&&who[r*W+c]===m,key=(x,y)=>y*(W+1)+x,put=(a,b,c,d)=>{const k=key(a,b),l=from.get(k);if(l)l.push([c,d]);else from.set(k,[[c,d]])}
  function visit(c,r){
    if(!is(c,r-1))put(c,r,c+1,r)
    if(!is(c+1,r))put(c+1,r,c+1,r+1)
    if(!is(c,r+1))put(c+1,r+1,c,r+1)
    if(!is(c-1,r))put(c,r+1,c,r)
  }
  if(cells){
    for(const i of cells)visit(i%W,i/W|0)
  }else{
    for(let i=0;i<who.length;i++)if(who[i]===m)visit(i%W,i/W|0)
  }
  const out=[]
  while(from.size){
    const k=from.keys().next().value;let x=k%(W+1),y=k/(W+1)|0,dx=0,dy=0;const P=[]
    for(;;){const l=from.get(key(x,y));if(!l)break
      // at a point where two parts touch only with their corners, turn right: they stay two shapes
      let i=0;if(l.length>1){const turn=([c,d])=>dx*(d-y)-dy*(c-x);if(turn(l[1])>turn(l[0]))i=1}
      const [c,d]=l.splice(i,1)[0];if(!l.length)from.delete(key(x,y));if(c-x!==dx||d-y!==dy)P.push(x*CELL,Math.min(1080,y*CELL));dx=c-x;dy=d-y;x=c;y=d}
    let a=0;for(let i=0;i<P.length;i+=2){const j=(i+2)%P.length;a+=P[i]*P[j+1]-P[j]*P[i+1]}
    if(a>0)out.push([a,P])
  }
  return out.sort((a,b)=>b[0]-a[0]).map(x=>x[1])
}

/** How many free machines are worth it: the fewest (at least `least`) with which the picture takes at most 3 % longer than with all of them, or under o.goal ms. */
export function enough(load,own,free,least,o={}){
  const way=o.way??25,time=k=>{let h=0;for(let i=0;i<k;i++)h+=free[i];let lo=0,hi=0,all=0;load.forEach((w,i)=>{hi=Math.max(hi,w/own[i]);all+=w})
    for(let i=0;i<22;i++){const T=(lo+hi)/2;let t=Math.max(0,T-way)*h;load.forEach((w,j)=>{t+=Math.min(w,T*own[j])});t>=all?hi=T:lo=T}return hi}
  const top=Math.max(o.goal??16,1.03*time(free.length));let a=Math.min(least,free.length),b=free.length
  while(a<b){const m=a+b>>1;time(m)<=top?b=m:a=m+1}
  return a
}

/** The straight cuts of fit(), then the outline follows the heat piece by piece (at most 128 x 32 pixels, what the machines draw), judged by what carrying it out costs: a helper gets one
 *  order per strip, each with its way, and no order ends before its dearest piece. Keeps whatever makes the last machine finish earlier. */
export function settle(heat,strips,machines,o={}){
  const way=o.way??25,step=o.step===16||o.step===8?o.step:32,small=(o.small??8)*32/step,N=machines.length,K=strips.length,base=o.balance===true?null:fit(heat,strips,machines,o),own=new Int16Array(N).fill(-1),at=new Int16Array(W*H).fill(-1),L=[]
  // Moving a tile changes its machine, never its strip. The tiles of
  // one strip are contiguous even when an owner has several strips.
  const boundary=new Int32Array(K+1)
  strips.forEach((s,k)=>{own[s.m]=k})
  strips.forEach((s,k)=>{boundary[k]=L.length;for(let y=0;y<1080;y+=step)for(let c=s.x0>>7;c<<7<s.x1;c++){
    const x=Math.max(s.x0,c<<7),e=Math.min(s.x1,c+1<<7),h=Math.min(step,1080-y);let w=0;const n=L.length
    for(let r=y/CELL|0;r<(y+h)/CELL&&r<H;r++)for(let q=x/CELL|0;q<e/CELL;q++){w+=heat[r*W+q]*(Math.min(y+h,r*CELL+CELL)-Math.max(y,r*CELL))/CELL*(base===null?(Math.min(e,(q+1)*CELL)-Math.max(x,q*CELL))/CELL:1);at[r*W+q]=n}
    let who=base===null?s.m:base.who[Math.min(H-1,(y+h/2)/CELL|0)*W+Math.min(W-1,(x+(e-x)/2)/CELL|0)];if(own[who]>=0&&who!==s.m)who=s.m
    L.push({k,m:s.m,w,who,near:[],i:n})}})
  boundary[K]=L.length
  if(base===null)return balance(strips,machines,o,step,L,boundary,at,own)
  const n=L.length,link=(a,b)=>{if(a>=0&&b>=0&&a!==b&&!L[a].near.includes(b)){L[a].near.push(b);L[b].near.push(a)}}
  for(let r=0;r<H;r++)for(let c=0;c<W;c++){if(c+1<W)link(at[r*W+c],at[r*W+c+1]);if(r+1<H)link(at[r*W+c],at[(r+1)*W+c])}
  // sum, dearest piece and number of pieces of every order (machine x strip)
  const sum=new Float64Array(N*K),top=new Float64Array(N*K),num=new Int16Array(N*K),time=new Float64Array(N)
  const order=(m,k,w,t)=>Math.max(t,w/machines[m].speed+.3*t)
  const total=m=>{let a=0;if(own[m]>=0){let w=0,t=0;for(let k=0;k<K;k++){w+=sum[m*K+k];t=Math.max(t,top[m*K+k])}return order(m,0,w,t)}for(let k=0;k<K;k++)if(num[m*K+k])a+=way+order(m,k,sum[m*K+k],top[m*K+k]);return a}
  const dear=(m,k,skip=-1)=>{let t=0;for(let i=boundary[k];i<boundary[k+1];i++)if(i!==skip&&L[i].who===m&&L[i].w>t)t=L[i].w;return t}
  const move=(i,b)=>{const t=L[i],a=t.who,x=a*K+t.k,y=b*K+t.k;t.who=b;sum[x]-=t.w;num[x]--;if(top[x]<=t.w)top[x]=dear(a,t.k);if(!num[x])sum[x]=0;sum[y]+=t.w;num[y]++;top[y]=Math.max(top[y],t.w);time[a]=total(a);time[b]=total(b)}
  for(const t of L){const y=t.who*K+t.k;sum[y]+=t.w;num[y]++;top[y]=Math.max(top[y],t.w)}
  // An order below `small` pieces is not worth its way: to the machine with the most pieces of that strip below its own share, else back to the owner.
  for(let k=0;k<K;k++)for(let m=0;m<N;m++)if(own[m]<0&&num[m*K+k]&&num[m*K+k]<small){let b=strips[k].m,c=small-1;for(let q=0;q<N;q++)if(q!==m&&own[q]<0&&num[q*K+k]>c){c=num[q*K+k];b=q}for(let i=boundary[k];i<boundary[k+1];i++)if(L[i].who===m)move(i,b)}
  for(let m=0;m<N;m++)time[m]=total(m)
  const less=(m,t,i)=>{const x=m*K+t.k,w=sum[x],p=top[x],c=num[x];sum[x]-=t.w;num[x]--;if(p<=t.w)top[x]=dear(m,t.k,i);const r=total(m);sum[x]=w;top[x]=p;num[x]=c;return r}
  const more=(m,t)=>{const y=m*K+t.k,w=sum[y],p=top[y];sum[y]+=t.w;top[y]=Math.max(p,t.w);num[y]++;const r=total(m);sum[y]=w;top[y]=p;num[y]--;return r}
  // Never longer than `cap` ms: every cut on the way is a valid one, so stopping early only costs quality.
  let steps=0,stuck=new Uint8Array(N),mark=new Int32Array(N).fill(-1),turn=0;const begun=performance.now(),cap=o.cap??8
  for(;steps<(o.trades??160)&&performance.now()-begun<cap;steps++){
    let a=-1;for(let m=0;m<N;m++)if(!stuck[m]&&(a<0||time[m]>time[a]))a=m
    if(a<0||time[a]<.55*base.T)break
    let bi=-1,bm=-1,gain=.05
    for(let i=0;i<n;i++){const t=L[i];turn++;if(t.who!==a||!(t.w>0)||own[a]<0&&num[a*K+t.k]<=small)continue
      const now=less(a,t,i);if(time[a]-now<=.02)continue
      const offer=b=>{if(b===a||own[b]>=0&&b!==t.m||own[b]<0&&num[b*K+t.k]<small-1&&num[b*K+t.k]===0)return;const g=time[a]-Math.max(now,more(b,t));if(g<=.05)return;let mates=0;for(const j of t.near)mates+=L[j].who===b?1:L[j].who===a?-1:0;if(g+.12*mates>gain){gain=g+.12*mates;bi=i;bm=b}}
      for(const j of t.near){const b=L[j].who;if(b!==a&&mark[b]!==turn){mark[b]=turn;offer(b)}}}
    if(bi<0){stuck[a]=1;if(own[a]>=0||++steps>400)continue;continue}
    move(bi,bm);stuck.fill(0)
  }
  const who=new Int16Array(W*H);for(let i=0;i<who.length;i++)who[i]=at[i]>=0?L[at[i]].who:strips[0]?.m??0
  const areas=borders(who,N,time)
  const mid=machines.map((x,m)=>{if(own[m]>=0)return null;let a=0,b=0,c=0;const l=base.areas[m]?.points??[];for(let j=0;j<l.length;j+=2){a+=l[j];b+=l[j+1];c++}return c?[a/c,b/c]:null})
  return {who,areas,T:Math.max(...time),most:Math.max(...time),ideal:base.T,mid,tiles:L,steps}
}

// ---- areas   which machine draws which part of the picture: first the areas of like cost are found as they lie, then the work is divided among the machines along them.
// Pure calculation: no network, no clock. Unlike polys.mjs a helping machine's part knows no video strips (it gets one order for its whole part, see share.mjs).
// Unit: 128 x 32 pixels on the grid of the whole picture, 15 x 34 of them; the smallest thing a machine draws in one go.
export const UX=15,UY=34,UN=UX*UY
const PER=128/CELL,ROW=32/CELL

/** Expected thread-ms of every unit, from the heat per cell: each value is held against its neighbours, so that one odd measurement does not make an area of its own. */
export function unitsOf(heat){
  const raw=new Float64Array(UN),out=new Float64Array(UN)
  for(let r=0;r<H;r++)for(let c=0;c<W;c++)raw[(r/ROW|0)*UX+(c/PER|0)]+=heat[r*W+c]*(r===H-1?.5:1)
  const lg=raw.map(x=>Math.log(x+.05)),ky=[.35,.8,1,.8,.35],kx=[.3,1,.3]
  let a=0,b=0
  for(let y=0;y<UY;y++)for(let x=0;x<UX;x++){let s=0,n=0
    for(let j=-2;j<=2;j++)for(let i=-1;i<=1;i++){const u=x+i,v=y+j;if(u<0||v<0||u>=UX||v>=UY)continue
      // a neighbour of quite another cost belongs to another area and hardly counts: edges between areas stay sharp
      const d=lg[v*UX+u]-lg[y*UX+x],k=ky[j+2]*kx[i+1]*(i||j?1/(1+(d/.9)**2):1);s+=k*lg[v*UX+u];n+=k}
    out[y*UX+x]=Math.exp(s/n)-.05;a+=raw[y*UX+x];b+=out[y*UX+x]}
  const k=b>0?a/b:1;for(let i=0;i<UN;i++)out[i]=Math.max(1e-4,out[i]*k)
  return out
}
/** Areas: touching units of like cost, grown together (weakest border first). Returns the area number of every unit. */
export function regions(w,o={}){
  const lg=w.map(x=>Math.log(x+.05)),up=new Int16Array(UN),size=new Int16Array(UN).fill(1),inner=new Float64Array(UN),E=[],k=o.like??1.1;for(let i=0;i<UN;i++)up[i]=i
  const root=i=>{while(up[i]!==i)i=up[i]=up[up[i]];return i}
  for(let y=0;y<UY;y++)for(let x=0;x<UX;x++){const i=y*UX+x;if(x+1<UX)E.push([Math.abs(lg[i]-lg[i+1]),i,i+1]);if(y+1<UY)E.push([Math.abs(lg[i]-lg[i+UX]),i,i+UX])}
  E.sort((a,b)=>a[0]-b[0])
  const join=(a,b,d)=>{if(size[a]<size[b])[a,b]=[b,a];up[b]=a;size[a]+=size[b];inner[a]=Math.max(inner[a],inner[b],d)}
  for(const [d,i,j] of E){const a=root(i),b=root(j);if(a!==b&&d<=Math.min(inner[a]+k/size[a],inner[b]+k/size[b]))join(a,b,d)}
  for(const [d,i,j] of E){const a=root(i),b=root(j);if(a!==b&&Math.min(size[a],size[b])<(o.crumb??6))join(a,b,d)}
  const id=new Map(),out=new Int16Array(UN);for(let i=0;i<UN;i++){const r=root(i);if(!id.has(r))id.set(r,id.size);out[i]=id.get(r)}
  return out
}
// How long a machine takes for units of the summed cost w with the dearest one t, on its threads.
const spell=(w,t,speed)=>Math.max(t,w/speed+.3*t)

/** strips: [{m,x0,x1,front}] m = the owner (index into machines), front = what it surely draws itself (Set of piece numbers of its strip, as seen last time) or null: then its dearest 16.
 *  machines: [{speed,home}]. Returns {who (cells), unit (units -> machine or -1 = its strips' owners), areas, T, most, region, cost}. */
export function areas(heat,strips,machines,o={}){
  const way=o.way??25,N=machines.length,own=new Set(strips.map(s=>s.m)),free=machines.map((_,i)=>i).filter(i=>!own.has(i)),cost=unitsOf(heat),region=regions(cost,o),unit=new Int16Array(UN).fill(-1)
  // Pieces: a unit cut at the strips' borders, numbered as the owner numbers them.
  const P=[],of=Array.from({length:UN},()=>[])
  strips.forEach((s,k)=>{const l=[];for(let y=0;y<UY;y++)for(let c=s.x0>>7;c<<7<s.x1;c++){const x=Math.max(s.x0,c<<7),e=Math.min(s.x1,c+1<<7),i=y*UX+c,p={k,m:s.m,i,n:l.length,w:cost[i]*(e-x)/128,mine:false};l.push(p);of[i].push(p);P.push(p)}
    if(s.front?.size)for(const p of l)p.mine=s.front.has(p.n)
    else [...l].sort((a,b)=>b.w-a.w).slice(0,o.front??16).forEach(p=>{p.mine=true})
    s.pieces=l})
  const has=new Float64Array(N),sum=new Float64Array(N);let all=0;for(const p of P){sum[p.m]+=p.w;all+=p.w;if(p.mine)has[p.m]+=p.w}
  const hands=free.reduce((a,m)=>a+machines[m].speed,0)
  // T: the shortest time in which everything fits, owners at least with what they surely draw, helpers after their way.
  let lo=0,hi=0;for(const m of own)hi=Math.max(hi,sum[m]/machines[m].speed)
  if(hands)for(let q=0;q<30;q++){const T=(lo+hi)/2;let t=Math.max(0,T-way)*hands;for(const m of own)t+=Math.min(sum[m],Math.max(has[m],T*machines[m].speed));t>=all?hi=T:lo=T}
  const T=hi
  if(hands){
    // The owners fill up to T with the cheapest of their strip; a unit half in their hands first, because a helper always draws whole units.
    for(const s of strips){const goal=T*machines[s.m].speed,l=s.pieces.filter(p=>!p.mine).sort((a,b)=>{const u=of[a.i].some(p=>p.mine),v=of[b.i].some(p=>p.mine);return u!==v?v-u:cost[a.i]-cost[b.i]||a.n-b.n})
      for(const p of l)if(has[s.m]+p.w<=goal){p.mine=true;has[s.m]+=p.w}}
    const G=[];for(let i=0;i<UN;i++)if(of[i].some(p=>!p.mine))G.push(i)
    divide(G,[...free],{cost,region,machines,unit})
    trade(unit,free,{cost,machines,way,trades:o.trades??120})
  }
  const time=new Float64Array(N),top=new Float64Array(N);const load=new Float64Array(N)
  for(let i=0;i<UN;i++)if(unit[i]>=0){load[unit[i]]+=cost[i];top[unit[i]]=Math.max(top[unit[i]],cost[i])}
  for(const p of P)if(unit[p.i]<0||p.mine){load[p.m]+=p.w;top[p.m]=Math.max(top[p.m],p.w)}
  for(let m=0;m<N;m++)time[m]=load[m]?spell(load[m],top[m],machines[m].speed)+(own.has(m)?0:way):0
  const who=new Int16Array(W*H);for(const p of P){const s=strips[p.k],c0=(p.i%UX)*PER,x0=Math.max(s.x0/CELL,c0),x1=Math.min(s.x1/CELL,c0+PER),y=(p.i/UX|0)*ROW,m=p.mine||unit[p.i]<0?p.m:unit[p.i];for(let r=y;r<y+ROW&&r<H;r++)for(let c=x0|0;c<x1;c++)who[r*W+c]=m}
  const shapes=borders(who,N,time,load)
  const sx=new Float64Array(N),sy=new Float64Array(N),count=new Uint16Array(N)
  for(let i=0;i<UN;i++)if(unit[i]>=0){
    const m=unit[i]
    sx[m]+=(i%UX+.5)*128
    sy[m]+=((i/UX|0)+.5)*32
    count[m]++
  }
  const mid=machines.map((_,m)=>own.has(m)||!count[m]?null:[sx[m]/count[m],sy[m]/count[m]])
  return {who,unit,areas:shapes,T,ideal:T,most:Math.max(...time),region,cost,mid}
}
// Tracing the union of grid squares needs at most two exits at a corner
// per machine. Record edges in raster order, then consume them in that
// same order. At diagonal contacts prefer the right turn, as in outline().
function borders(who,N,time,load=null){
  const pitch=W+1,V=pitch*(H+1),first=new Uint16Array(V),second=new Uint16Array(V),keys=new Uint16Array(V)
  const cells=new Int16Array(W*H),start=new Int16Array(N).fill(-1)
  for(let i=who.length-1;i>=0;i--){
    const m=who[i]
    cells[i]=start[m]
    start[m]=i
  }
  const shapes=[]
  let size=0
  function put(k,d){
    if(first[k])second[k]=d+1
    else{keys[size++]=k;first[k]=d+1}
  }
  for(let m=0;m<N;m++){
    size=0
    for(let i=start[m];i>=0;i=cells[i]){
      const x=i%W,k=i+(i/W|0)
      if(i<W||who[i-W]!==m)put(k,k+1)
      if(x===W-1||who[i+1]!==m)put(k+1,k+1+pitch)
      if(i>=who.length-W||who[i+W]!==m)put(k+pitch+1,k+pitch)
      if(!x||who[i-1]!==m)put(k+pitch,k)
    }
    const parts=[]
    for(let j=0;j<size;){
      let k=keys[j],dx=0,dy=0
      if(!first[k]){j++;continue}
      const p=[]
      while(first[k]){
        let dst=first[k]-1
        const alt=second[k]-1,x=k%pitch,y=k/pitch|0
        if(alt>=0){
          if(dx*((alt/pitch|0)-(dst/pitch|0))>dy*(alt%pitch-dst%pitch))dst=alt
          else first[k]=alt+1
          second[k]=0
        }else first[k]=0
        const u=dst%pitch-x,v=(dst/pitch|0)-y
        if(dx!==u||dy!==v)p.push(x*CELL,Math.min(1080,y*CELL))
        dx=u;dy=v;k=dst
      }
      let area=0
      for(let h=0;h<p.length;h+=2){
        const z=h+2===p.length?0:h+2
        area+=p[h]*p[z+1]-p[z]*p[h+1]
      }
      if(area>0)parts.push({area,p})
    }
    if(!load&&!parts.length)shapes.push({m,points:[],ms:0,work:0})
    parts.sort((a,b)=>b.area-a.area)
    for(let i=0;i<parts.length;i++)shapes.push({m,points:parts[i].p,ms:i?null:time[m],work:load&&!i?load[m]:0})
  }
  return shapes
}
// Units among machines: cut in two again and again, each side with the work its machines can take on. The cut may lie anywhere near the even one and in eight directions;
// it goes where it separates areas instead of cutting through one.
// All eight projections act on the same 15 x 34 lattice. Rank the units
// once, with the original index tie break, then filter those orders at
// each recursion. Keep the order of every floating point sum unchanged.
let directions
function projectionOrders(){
  return directions??=Array.from({length:8},(_,a)=>{
    const nx=Math.cos(a*Math.PI/8),ny=Math.sin(a*Math.PI/8)
    const q=Array.from({length:UN},(_,i)=>(i%UX+.5)*128*nx+((i/UX|0)+.5)*32*ny)
    const order=Uint16Array.from(q.keys()).sort((i,j)=>q[i]-q[j]||i-j)
    return {nx,ny,order}
  })
}
function divide(G,set,e,orders=projectionOrders()){
  const {cost,region,machines,unit}=e
  if(set.length===1||!G.length){for(const i of G)unit[i]=set[0];return}
  const inside=new Uint8Array(UN)
  let sum=0,best=null
  for(const i of G){inside[i]=1;sum+=cost[i]}
  const h=set.length>>1,play=.5*sum/set.length,mean=sum/set.length
  const lines=[]
  for(let a=0;a<8;a++){
    const {nx,ny,order}=orders[a]
    const l=new Uint16Array(G.length)
    let len=0
    for(let k=0;k<order.length;k++){const i=order[k];if(inside[i])l[len++]=i}
    lines.push({nx,ny,order:l})
    const line=[...set].sort((p,r)=>machines[p].home[0]*nx+machines[p].home[1]*ny-machines[r].home[0]*nx-machines[r].home[1]*ny)
    let sa=0,sb=0
    for(let k=0;k<h;k++)sa+=machines[line[k]].speed
    for(let k=h;k<line.length;k++)sb+=machines[line[k]].speed
    const want=sum*sa/(sa+sb)
    // 0 is outside, 1 on the right, 2 on the left. Neighbours are
    // visited in the original west, east, north, south order.
    let s=0,cut=0
    for(let j=0;j<l.length-1;j++){
      const i=l[j];s+=cost[i];inside[i]=2
      if(i%UX>0&&inside[i-1])cut+=(region[i-1]===region[i]?1:.2)*(inside[i-1]===2?-1:1)
      if(i%UX<UX-1&&inside[i+1])cut+=(region[i+1]===region[i]?1:.2)*(inside[i+1]===2?-1:1)
      if(i>=UX&&inside[i-UX])cut+=(region[i-UX]===region[i]?4:.8)*(inside[i-UX]===2?-1:1)
      if(i+UX<UN&&inside[i+UX])cut+=(region[i+UX]===region[i]?4:.8)*(inside[i+UX]===2?-1:1)
      if(Math.abs(s-want)>play)continue
      const price=cut/24+4*Math.abs(s-want)/mean
      if(!best||price<best.price)best={price,j,l,line}
    }
    for(const i of G)inside[i]=1
  }
  if(!best){
    let s=0,j=0
    while(j<G.length-1&&s+cost[G[j]]/2<sum*h/set.length)s+=cost[G[j++]]
    best={j:j-1,l:G,line:set}
  }
  const {l,j,line}=best
  divide(l.slice(0,j+1),line.slice(0,h),e,lines)
  divide(l.slice(j+1),line.slice(h),e,lines)
}
// Units at the borders go from the machine that would be last to a neighbour that has time; the shape stays whole where it can.
// Each list is kept in ascending unit order so ties match the raster scan.
function trade(unit,free,{cost,machines,way,trades}){
  const N=machines.length,sum=new Float64Array(N),available=new Uint8Array(N),time=new Float64Array(N)
  const head=new Int16Array(N).fill(-1),next=new Int16Array(UN),tail=new Int16Array(N).fill(-1)
  for(const m of free)available[m]=1
  for(let i=0;i<UN;i++)if(unit[i]>=0){
    const m=unit[i]
    sum[m]+=cost[i]
    if(head[m]<0)head[m]=i
    else next[tail[m]]=i
    tail[m]=i
    next[i]=-1
  }
  function update(m){
    let high=0
    for(let i=head[m];i>=0;i=next[i])if(cost[i]>high)high=cost[i]
    time[m]=sum[m]>1e-9?way+spell(sum[m],high,machines[m].speed):0
  }
  for(const m of free)update(m)
  const stuck=new Uint8Array(N),neighbours=new Int16Array(5)
  for(let k=0;k<trades;k++){
    let a=-1,idle=-1
    for(const m of free){
      if(!stuck[m]&&(a<0||time[m]>time[a]))a=m
      if(idle<0&&!sum[m])idle=m
    }
    if(a<0)break
    let bi=-1,bm=-1,previous=-1,gain=.2,prior=-1
    for(let i=head[a];i>=0;prior=i,i=next[i]){
      let n=0
      if(i%UX)neighbours[n++]=unit[i-1]
      if(i%UX<UX-1)neighbours[n++]=unit[i+1]
      if(i>=UX)neighbours[n++]=unit[i-UX]
      if(i+UX<UN)neighbours[n++]=unit[i+UX]
      neighbours[n]=idle
      for(let j=0;j<=n;j++){
        const b=neighbours[j]
        if(b<0||a===b||!available[b])continue
        const after=way+(sum[b]+cost[i])/machines[b].speed+.3*cost[i]
        const g=Math.min(time[a]-after,cost[i]/machines[a].speed)
        if(g<=.2)continue
        let mates=0
        for(let l=0;l<n;l++)mates+=neighbours[l]===b?1:neighbours[l]===a?-1:0
        // Duplicate neighbours compute the same score. Strict comparison
        // keeps the first such candidate, with no intermediate list or Set.
        if(g+.25*mates>gain){gain=g+.25*mates;bi=i;bm=b;previous=prior}
      }
    }
    if(bi<0){stuck[a]=1;continue}
    if(previous<0)head[a]=next[bi]
    else next[previous]=next[bi]
    let at=head[bm],before=-1
    while(at>=0&&at<bi){before=at;at=next[at]}
    if(before<0)head[bm]=bi
    else next[before]=bi
    next[bi]=at
    unit[bi]=bm
    sum[a]-=cost[bi];sum[bm]+=cost[bi]
    update(a);update(bm);stuck.fill(0)
  }
}

// An order pays its return path once. Each native task then occupies
// one thread. Use the actual core count if known. Legacy speed inputs
// are in equivalents of one reference core. The clocks are ephemeral.
class Threads {
  constructor(n,trip) {
    this.speed=Number.isFinite(n.speed)?Math.max(.01,n.speed):1
    this.path=trip
    const width=Math.max(1,Math.min(256,Math.round(n.cores>0?n.cores:this.speed)))
    this.slot=new Float64Array(width).fill(trip)
    this.unit=width/this.speed
    this.first=0
    this.load=0
    this.end=this.n=0
  }
  accept(w){
    const c=this.slot
    c[this.first]+=w*this.unit
    this.load+=w
    this.end=Math.max(this.end,c[this.first],this.path+this.load/this.speed)
    let low=0
    for(let i=1;i<c.length;i++)if(c[i]<c[low])low=i
    this.first=low
    this.n++
  }
}
function travel(n,way){
  return Math.max(0,Number.isFinite(n.way)?n.way:Number.isFinite(way)?way:25)
}

// A tile belongs to one native strip even where two video strips
// overlap. The grid for the map is only a projection. orders[k].due
// is authoritative, also for the two 8-row tasks within a map cell.
function balance(strips,machines,o,step,L,boundary,at,own){
  const N=machines.length,K=strips.length
  const lines=strips.map(s=>[s.m]),free=[]
  const work=new Float64Array(K),count=new Int32Array(K)
  const full=new Float64Array(N),rate=new Float64Array(N),debt=new Float64Array(N)
  const ready=machines.map(n=>Math.max(0,Number.isFinite(n.ready)?n.ready:0))
  const cpu=machines.map((n,m)=>new Threads(n,ready[m]+(own[m]>=0?0:travel(n,o.way))))
  for(let m=0;m<N;m++)if(own[m]<0)free.push(m)
  else{rate[m]=cpu[m].speed;debt[m]=ready[m]*rate[m]}
  let all=0
  for(const t of L){
    work[t.k]+=t.w
    if(t.w>0)count[t.k]++
    full[t.m]+=t.w
    all+=t.w
  }
  // Estimate the cost of one equal share to order the idle machines.
  const share=all/Math.max(1,N)
  free.sort((a,b)=>cpu[a].path+share/cpu[a].speed-(cpu[b].path+share/cpu[b].speed)||a-b)
  // Water filling with a release time per helper. At deadline d an
  // owner can draw d*speed. A helper can draw (d-path)*speed. Give
  // the next helper to the latest owner, then to its busiest strip.
  // Never send a helper across two strips and pay two return trips.
  const offered=new Float64Array(K),paid=new Float64Array(K)
  for(const a of free){
    const {speed}=cpu[a]
    let best=-1,late=-1,room=0
    for(let k=0;k<K;k++){
      const m=strips[k].m,T=(full[m]+debt[m])/rate[m]
      // A helper cannot start before this strip's owner can offer work.
      const path=cpu[a].path+Math.max(0,ready[m]-ready[a])
      if(T<=path||T<late||lines[k].length>=count[k])continue
      const left=work[k]+paid[k]-T*offered[k]
      if(left>0&&(T>late||left>room)){best=k;late=T;room=left}
    }
    if(best<0)continue
    const m=strips[best].m
    const path=cpu[a].path+Math.max(0,ready[m]-ready[a])
    cpu[a].path=path
    cpu[a].slot.fill(path)
    lines[best].push(a)
    offered[best]+=speed;paid[best]+=speed*path
    rate[m]+=speed;debt[m]+=speed*path
  }
  const orders=[],cx=new Float64Array(N),cy=new Float64Array(N),cuts=[]
  let steps=0,ideal=0,floor=0,split=null
  for(let k=0;k<K;k++){
    const s=strips[k],a=boundary[k],b=boundary[k+1],home=s.m,g=lines[k]
    const due=new Int16Array(b-a),jobs=L.slice(a,b)
    const target=(full[home]+debt[home])/rate[home]
    ideal=Math.max(ideal,target)
    jobs.sort((x,y)=>y.w-x.w||x.i-y.i)
    const columns=((s.x1+127)>>7)-(s.x0>>7)
    // Among choices that finish within budget prefer contiguous bands
    // of equal work. A hot spot can break a band along the native edges.
    const center=new Float64Array(g.length)
    let off=0
    for(let i=0;i<g.length;i++){
      const c=cpu[g[i]],cap=Math.max(0,(target-c.path)*c.speed)
      center[i]=off+cap*.5
      off+=cap
    }
    const half=new Float64Array(b-a)
    for(let i=a,s=0;i<b;i++){half[i-a]=s+L[i].w/2;s+=L[i].w}
    let given=0
    for(const t of jobs){
      const j=t.i-a
      let pick=home,near=Infinity,single=Infinity,score=Infinity
      for(let index=0;index<g.length;index++){
        const m=g[index],c=cpu[m]
        const dt=t.w*c.unit,load=c.path+(c.load+t.w)/c.speed
        single=Math.min(single,c.path+dt)
        if(m!==home&&(c.n>=64||!t.w))continue
        const finish=c.slot[c.first]+dt
        const e=Math.max(finish,load,target),dist=Math.abs(half[j]-center[index])
        if(e<score||e===score&&dist<near){pick=m;near=dist;score=e}
      }
      const col=(s.x0>>7)+j%columns,y=(j/columns|0)*step
      const x=Math.max(s.x0,col<<7),e=Math.min(s.x1,col+1<<7),h=Math.min(1080-y,step)
      if(single>target||single>floor){
        const piece={strip:k,tile:j,x,y,w:e-x,h,ms:single}
        if(single>target)cuts.push(piece)
        if(single>floor){floor=single;split=piece}
      }
      cpu[pick].accept(t.w)
      t.who=due[j]=pick
      if(pick!==home){cx[pick]+=(x+e)/2;cy[pick]+=y+h/2;given++}
      steps+=g.length
    }
    orders.push({x0:s.x0,x1:s.x1,home,due,given})
  }
  const who=new Int16Array(W*H),time=cpu.map(c=>c.end)
  for(let i=0;i<who.length;i++)who[i]=at[i]>=0?L[at[i]].who:strips[0]?.m??0
  const areas=borders(who,N,time),T=Math.max(0,...time)
  const mid=cpu.map((c,m)=>own[m]>=0||!c.n?null:[cx[m]/c.n,cy[m]/c.n])
  return {who,areas,T,most:T,ideal,mid,tiles:L,steps,orders,floor,split,cuts,time}
}
