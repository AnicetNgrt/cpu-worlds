// One curve for the whole trip to a menu place. PERI_CURVE=1; without it nothing here runs.
// No legs: position and view are smooth functions of one clock from the first step to the last, for any start and any place.
//   Beside the start the way is straight up, beside the place straight down on it; how far, grows and shrinks as an exponential of an eased clock,
//   so the ground moves through the picture at an even pace. In between the direction from the planet's centre turns, only while high up.
//   To another planet both ends are such ways, each turned to the side that faces the other planet, and the one passes over into the other.
//   A planet beside the way pushes the curve aside, early and softly.
//   The view turns from where the player looks to the place, and stays on it. At the end that is the arrival view by itself.
// p.plan.curve holds plain values only, so a pilot can be handed to the next server; tables are made from them again.
import {domain,position,forward,inverse} from './ephemeris.mjs'
import * as tether from './tether.mjs'
import {Worker,isMainThread,parentPort,workerData} from 'node:worker_threads'
export const enabled=true                                                   // no switch: without this part a hand on the mouse ended the trips
const ONESIDE=process.env.PERI_CURVE_SIDE==='1'
const DEG=Math.PI/180,RATE=36*DEG,ACC=50*DEG,N=200,LONGEST=14.9,FIRST=80*DEG,SEEN=1.65,LIMIT=80,SOFT=48,SLICE=4,INSIDE=24*DEG,WIDE=3.5
// Seconds a pilot is at least within so many metres of the place before he stands there: as long as on today's trip, so that the machines
// that draw a city get no less time for it than now. PERI_CURVE_NEAR=0: as short as the view allows.
const CLOSE=process.env.PERI_CURVE_NEAR==='0'?[]:[[60000,5],[8000,3.3],[1000,2.6]]
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2],mul=(a,k)=>[a[0]*k,a[1]*k,a[2]*k],add=(a,b,k=1)=>[a[0]+b[0]*k,a[1]+b[1]*k,a[2]+b[2]*k]
const cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]],len=a=>Math.hypot(a[0],a[1],a[2]),unit=a=>mul(a,1/len(a))
const clamp=(x,a=0,b=1)=>Math.max(a,Math.min(b,x)),mix=(a,b,t)=>add(mul(a,1-t),b,t),angle=(a,b)=>Math.atan2(len(cross(a,b)),dot(a,b))
const spin=(v,n,t)=>{const c=Math.cos(t);return add(add(mul(v,c),cross(n,v),Math.sin(t)),n,dot(n,v)*(1-c))}
const side=a=>unit(cross(a,Math.abs(a[1])>.85?[1,0,0]:[0,1,0]))
const turn=(a,b,about)=>{const x=cross(a,b);return len(x)>1e-9?unit(x):dot(a,b)>0?null:about??side(a)}
const slerp=(a,b,t,about)=>{const n=turn(a,b,about);return n?unit(spin(a,n,angle(a,b)*t)):a}
const carry=(u,a,b)=>{const n=turn(a,b,u);return n?spin(u,n,angle(a,b)):u}
const S=t=>{t=clamp(t);return t*t*t*(t*(6*t-15)+10)}
// Eased clock: speeds up during the share a, slows down during the share b, even in between. Twice smooth.
const R=t=>{t=clamp(t);return t*t*t*(1-t/2)}                            // integral of 3t^2-2t^3
const ease=(t,a,b)=>{if(t<=0)return 0;if(t>=1)return 1;const full=1-(a+b)/2;return (t<a?a*R(t/a):t<=1-b?a/2+t-a:full-b*R((1-t)/b))/full}
// Even cubic B-spline through a table; its ends are repeated, so it starts and stops at rest.
function read(tab,x){
  const n=tab.length-1,i=Math.floor(x=clamp(x,0,n)),f=x-i,at=k=>tab[clamp(k,0,n)],g=1-f
  const w=[g*g*g/6,(3*f*f*f-6*f*f+4)/6,(3*g*g*g-6*g*g+4)/6,f*f*f/6],v=[0,1,2,3].map(k=>at(i-1+k))
  return typeof v[0]==='number'?v.reduce((s,q,k)=>s+q*w[k],0):v.reduce((s,q,k)=>add(s,q,w[k]),[0,0,0])
}
const frame0=(id,t)=>{const q=position(domain(id),t);return {c:q.center,l:q.local}}
// For planning: the same from a few moments of the trip, with straight lines between them. Both ends of every comparison use the same.
function sky(){
  const kept=new Map()
  return (id,t,pace)=>{
    id=domain(id);const gap=.125,x=t/gap,i=Math.floor(x),f=x-i,at=k=>{const n=id+' '+k;let q=kept.get(n);if(!q)kept.set(n,q=frame0(id,k*gap));return q}
    const a=at(i),b=at(i+1);return {c:mix(a.c,b.c,f),l:a.l.map((v,k)=>unit(mix(v,b.l[k],f)))}
  }
}
const out=(f,p)=>add(f.c,forward(f.l,p)),into=(f,p)=>inverse(f.l,add(p,f.c,-1))

// ---- the way. Metres, in the axes of the start's (A) or the goal's (B) planet, measured from that chart's own planet.
const d0=(c,t)=>c.l0*Math.expm1(c.k0*ease(t/c.up,.3,.4)),d1=(c,t)=>c.l1*Math.sinh(c.k1*ease((c.T-t)/c.down,c.soft,.3))
const over=(c,t)=>ease((t-c.m0)/(c.m1-c.m0),.36,.36)
// An end that has no way up (the pilot is far out already) turns by the clock alone.
const high=(d,c,end)=>{const free=end?c.free1:c.free0;if(free<0)return 1;const q=Math.max(0,d-free);return (q/(q+(end?c.wide1:c.wide0)))**2}
function table(c){                                                       // how far the direction has turned: only high up, both ends
  const make=f=>{const v=[0];for(let i=1;i<=N;i++)v.push(v[i-1]+f((i-.5)/N*c.T));const all=v[N]||1;return v.map(x=>x/all)}
  const still=t=>(c.free0<0?S(t/c.T*3):1)*(c.free1<0?S((c.T-t)/c.T*3):1)
  if(c.same)return {q:make(t=>high(d0(c,t),c,0)*high(d1(c,t),c,1)*still(t))}
  return {q:make(t=>high(d0(c,t),c,0)*(1-over(c,t))*(c.free0<0?S(t/c.T*4):1))}
}
// ---- the elevator. It stands in the axes of planet 0 (chart 0). For every 2,048 m of height: how far it reaches from its middle line, spokes, ring and all.
// Taken from the same shape as the picture and the contacts, once, when the server starts. A server without the trunk has the bare cable there: reach 0.
const STRIP=2048,BELOW=4,AWAY=1500                                       // AWAY: metres the way keeps from it. More than all lanes of visitors side by side
let reach=null,known=null,solid=null
if(enabled&&tether.enabled){
  const n=Math.ceil(tether.span/STRIP)+2*BELOW,raw=new Float64Array(n),bin=y=>clamp(BELOW+Math.floor(y/STRIP),0,n-1)
  const wider=()=>raw.map((v,i)=>Math.max(v,raw[i-1]??0,raw[i+1]??0))
  if(!tether.trunk)reach=raw
  else known=Promise.all([import('./trunk-shape.mjs'),import('./trunk-contact.mjs')]).then(([m,k])=>{
    m.geometry((a,b,x,z,p,q,r,d,i,j,cos=0,sin=0,h=0)=>{
      const w=Math.max(r,d),lies=cos||sin,low=lies?h-w:a,top=lies?h+w:b,far=lies?Math.max(Math.abs(a),Math.abs(b))+w:Math.max(Math.hypot(x,z)+r,Math.hypot(p,q)+d)
      for(let k=bin(low);k<=bin(top);k++)raw[k]=Math.max(raw[k],far)
    },undefined,k.piers>0?k.piers:false)
    reach=wider();solid=k.contact
  })
}
// The stretch from a to b in the elevator's own metres: where it comes nearest to being inside. lack > 0: too close, by so many metres.
function grazes(a,b){
  const low=Math.min(a[1],b[1]),top=Math.max(a[1],b[1]);if(top<-STRIP*BELOW||low>STRIP*(reach.length-BELOW))return null
  const dx=b[0]-a[0],dy=b[1]-a[1],dz=b[2]-a[2],flat=dx*dx+dz*dz;let best=null
  const n=reach.length,from=clamp(BELOW+Math.floor(low/STRIP),0,n-1),to=clamp(BELOW+Math.floor(top/STRIP),0,n-1)
  for(let k=from;k<=to;k++){
    let u=0,v=1;if(Math.abs(dy)>1e-6){const p=((k-BELOW)*STRIP-a[1])/dy,q=((k-BELOW+1)*STRIP-a[1])/dy;u=clamp(Math.min(p,q));v=clamp(Math.max(p,q))}
    const t=flat?clamp(-(a[0]*dx+a[2]*dz)/flat,u,v):u,x=a[0]+dx*t,z=a[2]+dz*t,lack=reach[k]+AWAY-Math.hypot(x,z)
    if(!best||lack>best.lack)best={lack,t,x,z,r:reach[k]+AWAY}
  }
  return best
}
// The whole way against it: the worst place, or null. Finer where it is near.
const beside=(c,tab,frame,t)=>{const A=frame(c.from,at(c,t)),B=c.same?A:frame(c.to,at(c,t));return tether.toLocal(add(HOME,into(c.from===0?A:B,place(c,tab,t,A,B)),1e-6))}
// Places inside the ring (NEAR: so near to their height it is the ring that counts): there the exact shape decides, 12 m free.
const NEAR=14000,within=e=>solid&&Math.hypot(e[0],e[2])>2e4&&(grazes(e,e)?.lack??-1)>0
function* touches(c,tab,frame,inner){
  const own=t=>beside(c,tab,frame,t)
  let was=own(0),bad=null
  for(let i=1;i<=240;i++){
    if(i%30===0)yield 1
    const t=(i-1)/240*c.T,h=c.T/240,next=own(t+h),g=grazes(was,next)
    if(g&&g.lack>-4000){
      let a=was
      for(let k=1;k<=6;k++){const b=k===6?next:own(t+h*k/6),q=grazes(a,b)
        if(q&&q.lack>0&&inner.some(e=>Math.abs((a[1]+b[1])/2-e[1])<NEAR)&&Math.hypot(q.x,q.z)<47500){if(solid(a,b,12))return {shut:true,at:t+h*k/6,a:own(t+h*k/6)};a=b;continue}
        if(q&&q.lack>0&&(!bad||q.lack>bad.lack))bad={...q,at:t+h*(k-1+q.t)/6,v:add(b,a,-1)};a=b}
    }
    was=next
  }
  return bad
}
let HOME=[0,0,0]
const near0=c=>c.r0<c.R0*.5                                              // the start is a station: a detour begins soon, but only as the station falls behind
const fade=u=>u<1?(1-u)**4*(1+4*u):0
// A lane of its own (c.lanes, metres aside): it opens over the first 20 km of the way up and closes over the last 20 km of the way down,
// square to the way up and down and to the line between the two. As a part of the way it is looked at for ground, walls and elevator like all of it.
const LANE=300,OPEN=20000
const laneShare=(c,t)=>(c.top0>3*OPEN?S(d0(c,t)/OPEN):S(t/c.T*4))*(c.top1>3*OPEN?S(d1(c,t)/OPEN):S((c.T-t)/c.T*4))
function laneSide(c,t,A,B){
  const pick=(n,d)=>{const x=cross(n,d),q=unit(len(x)>.01?x:cross(n,Math.abs(n[1])<.9?[0,1,0]:[1,0,0])),s=q.find(v=>Math.abs(v)>1e-3);return s<0?mul(q,-1):q}
  if(c.same)return forward(A.l,pick(c.n0,c.n1))
  const a=forward(A.l,c.n0),b=forward(B.l,c.n1),d=unit(add(out(B,add(c.toC,c.n1,c.r1)),out(A,add(c.fromC,c.n0,c.r0)),-1)),p=pick(a,d);let q=pick(b,d);if(dot(p,q)<0)q=mul(q,-1)
  const w=over(c,t);return unit(add(mul(p,1-w),q,w))
}
function place(c,tab,t,A,B){                                             // among the stars
  const w=over(c,t),x=t/c.T*N,a=c.r0+d0(c,t),b=c.r1+d1(c,t)
  let p
  if(c.same)p=out(A,add(c.fromC,slerp(c.n0,c.n1,read(tab.q,x),c.about),a+(b-a)*w))
  else{
    const u=w<1?out(A,add(c.fromC,slerp(c.n0,c.f0,read(tab.q,x)),a)):null,v=w>0?out(B,add(c.toC,c.n1,b)):null
    if(!v||!u)p=v??u
    else{
      // Round the goal's planet, never through it: its distance shrinks from the one to the other, evenly for the eye near either planet; the side changes later, beside the goal.
      const h=out(B,c.toC),x=add(u,h,-1),y=add(v,h,-1),rx=len(x),ry=len(y),k=Math.max(.02,Math.min(.5,a/rx)),g=Math.max(.02,Math.min(.5,ry/rx)),L=v=>Math.log(v/(1-v)),q=L(k)+(L(1-g)-L(k))*w,free=1-g-k,z=free>1e-6?clamp((1/(1+Math.exp(-q))-k)/free):w       // both far out (k=g=.5): then z is w
      // Opposite the goal there is no nearer side: then by way of a direction chosen once with the plan (oneSide).
      if(c.mid){const s=z**1.5,X=unit(x),Y=unit(y),M=forward(B.l,c.mid);p=add(h,slerp(slerp(X,M,s),slerp(M,Y,s),s),rx+(ry-rx)*z)}
      else p=add(h,slerp(unit(x),unit(y),z**1.5),rx+(ry-rx)*z)
    }
  }
  if(c.push.length){                                                      // only out in space, never beside the start's or the goal's planet
    const gone=len(add(p,out(A,c.fromC),-1)),f=(near0(c)?S(gone/(300*c.r0)):S(gone/(5*c.R0)-.3))*S(len(add(p,out(B,c.toC),-1))/(5*c.R1)-.3)
    if(f)for(const h of c.push)p=add(p,h.by,f*S(1-Math.abs(t-h.at)/h.wide))
  }
  if(c.bow){const X=c.from===0?A:B;for(const h of c.bow){const f=S(1-Math.abs(t-h.at)/h.wide);if(f)p=add(p,forward(X.l,h.by),f)}}      // round the elevator
  if(c.lanes){const f=laneShare(c,t);if(f)p=add(p,laneSide(c,t,A,B),f*c.lanes)}
  const k=c.speed&&fade(t/1.4)*t                                          // what the pilot was doing dies away
  if(k)p=add(p,forward(A.l,c.speed),c.room>0?k*c.room/Math.hypot(c.room,k*len(c.speed)):0)
  if(c.slip&&w<1)p=add(p,forward(A.l,c.slip),1-w)
  return p
}
const at=(c,t)=>c.clock+c.pace*t
// Does the way pass opposite the goal, as seen from the middle of the goal's planet? Then the short side changes there within a few steps and the planet leaps in the picture.
// Only such a way goes by way of a direction in the planet's axes that is chosen here once: of six round the goal's side the one that turns most evenly.
function leap(way,mid){                                                   // the most the planet turns from one sample to the next, beyond what it does shortly before and after
  const a=[];let p0=null;for(const {X,Y,l,s} of way){let p;if(mid){const M=forward(l,mid);p=slerp(slerp(X,M,s),slerp(M,Y,s),s)}else p=slerp(X,Y,s);if(p0)a.push(angle(p0,p)/DEG);p0=p}
  let bad=0;for(let i=0;i<a.length;i++)bad=Math.max(bad,a[i]-Math.max(a[i-8]??0,a[i+8]??0)+a[i]*.05)
  return bad
}
function* oneSide(c,tab,frame){
  c.mid=undefined;const way=[];let most=0
  const spot=t=>{const A=frame(c.from,at(c,t)),B=frame(c.to,at(c,t)),h=out(B,c.toC),v=add(out(A,add(c.fromC,slerp(c.n0,c.f0,read(tab.q,t/c.T*N)),c.r0+d0(c,t))),h,-1)
    const X=unit(v),Y=forward(B.l,c.n1),rx=len(v),ry=c.r1+d1(c,t),r=c.r0+d0(c,t),w=over(c,t)
    const k=Math.max(.02,Math.min(.5,r/rx)),g=Math.max(.02,Math.min(.5,ry/rx)),L=v=>Math.log(v/(1-v)),free=1-g-k,z=free>1e-6?clamp((1/(1+Math.exp(-L(k)-(L(1-g)-L(k))*w))-k)/free):w
    return{X,Y,l:B.l,s:z**1.5}}
  for(let i=1;i<120;i++){if(i%60===0)yield 7;const {X,Y}=spot(c.m0+(c.m1-c.m0)*i/120);most=Math.max(most,angle(X,Y))}
  if(most<60*DEG)return
  for(let i=1;i<480;i++){if(i%60===0)yield 7;way.push(spot(c.m0+(c.m1-c.m0)*i/480))}
  let best=leap(way);if(best<1.2)return
  let from=null,to=c.n1,least=9;for(const {X,Y,l} of way){const a=angle(X,Y);if(a<least){least=a;from=inverse(l,X)}}
  const half=slerp(from,to,.5);for(let j=0;j<6;j++){yield 7;const mid=unit(spin(half,to,j*Math.PI/3)),bad=leap(way,mid);if(bad<best){best=bad;c.mid=mid}}
}
// ---- the view, as one table over the whole trip: forward and up in the axes of A before the middle of the passage, of B after it.
function* look(c,tab,frame){
  const f=[],up=[],F0=frame(c.from,at(c,0),c.pace),first=forward(F0.l,c.f)
  const goal=[]
  for(let i=0;i<=N;i++){const t=i/N*c.T,A=frame(c.from,at(c,t),c.pace),B=c.same?A:frame(c.to,at(c,t),c.pace);goal.push(unit(add(out(B,c.aim),place(c,tab,t,A,B),-1)));if(i%50===49)yield 2}
  // Turn once, straight to where the place will be when the turn is done, not after it while it still moves. The shortest such turn within the limits.
  // Is the place outside the picture at the start, this turn alone may be faster, so that it comes into the picture within SEEN seconds.
  const need=a=>{
    const calm=Math.max(1.2,1.38*a/RATE,Math.sqrt(8.3*a/ACC));if(a<INSIDE||c.mode===3)return calm
    let x=1;while(x>.3&&ease(x-.02,.25,.3)>1-INSIDE/a)x-=.02
    return Math.min(calm,Math.max(SEEN/x,1.38*a/FIRST))
  }
  let long=1.2
  const mark=()=>Math.round((angle(first,goal[0])<INSIDE||c.mode===3?long:Math.min(long,2))/c.T*N)       // out of the picture: to where it is after two seconds, then with it
  while(long<c.T*.8&&need(angle(first,goal[mark()]))>long)long+=.05
  const about=turn(first,goal[mark()],forward(F0.l,c.u)),end=mark(),soft=.35/c.T*N
  const later=i=>{const x=(end-i)/soft;return i+soft*(x>30?x:Math.log1p(Math.exp(x)))},aim=x=>{const i=Math.min(N-1,Math.floor(x));return unit(mix(goal[i],goal[i+1],Math.min(1,x-i)))}
  for(let i=0;i<=N;i++)f.push(slerp(first,aim(Math.min(N,later(i))),ease(i/N*c.T/long,.25,.3),about))
  yield 3;c.first=long;yield* smooth(f,c,goal)
  // The head: carried along from the start, and carried back from the arrival. Both differ by one angle, which is taken out over the trip.
  up.push(forward(F0.l,c.u));for(let i=1;i<=N;i++)up.push(carry(up[i-1],f[i-1],f[i]))
  const E=frame(c.to,at(c,c.T),c.pace),last=forward(E.l,c.head),roll=Math.atan2(dot(cross(up[N],last),f[N]),dot(up[N],last))
  const turned=[]
  for(let i=0;i<=N;i++){const t=i/N;turned.push(spin(up[i],f[i],roll*ease((t-.06)/.74,.4,.4)))}
  yield 4
  const side=id=>{const q=Array.from({length:N+1},(_,i)=>frame(id,at(c,i/N*c.T),c.pace).l);return [f,turned].map(v=>v.map((x,i)=>inverse(q[i],x)))}
  const [fa,ua]=side(c.from),[fb,ub]=c.same?[fa,ua]:side(c.to)
  return {fa,ua,fb,ub}
}
// The softest track beside the wished one: least change of turning over the whole trip, at rest at both ends (a smoothing spline). It departs from the
// wish only as far as the limits of turning need it, and never so far that the place would leave the picture in the last third.
function* smooth(f,c,goal){
  const h=c.T/N,wish=f.slice(),n=N-3
  const turned=angle(wish[0],wish[Math.min(N,Math.ceil(c.first/h))])/DEG,fast=1.38*turned/c.first,push=8.3*turned/c.first**2,late=Math.round(N*.64),strain=f=>{let r=0,t=0,w;const see=(x,i)=>{if(x>r){r=x;t=i*h}};for(let i=1;i<=N;i++){const v=mul(cross(f[i-1],f[i]),1/h);const q=i*h<c.first+1.2;see(len(v)/((q?Math.max(37.5,fast*1.04):37.5)*DEG),i);if(w)see(len(add(v,w,-1))/h/((q?Math.max(56,push*1.1):56)*DEG),i);w=v;if(i>=late)see(angle(f[i],goal[i])/(25*DEG),0)}return [r,t]}
  let best=null
  // Flat numbers only: this is the dearest part of a plan. How far a corner in the first turn may be cut is limited, or the turn would come late.
  const W=new Float64Array(3*(N+1)),d=new Float64Array(n),e=new Float64Array(n),g=new Float64Array(n),x=new Float64Array(3*n),k=new Float64Array(n),blend=new Float64Array(n),most=[.25,.5,9,9][c.mode??0]
  for(let i=0;i<=N;i++)for(let a=0;a<3;a++)W[3*i+a]=wish[i][a]
  for(let i=0;i<n;i++)blend[i]=1-S(((i+2)*h-c.first)/1.2)
  const edge=[[-2,-1],[-1,4],[1,4],[2,-1]]
  for(const s of [.12,.25,.4,.55,.7,.85,1,1.2,1.4,1.7]){                    // seconds over which it may cut a corner
    const near=Math.min(s,most)-s,y=Array(N+1)
    for(let i=0;i<n;i++){                                                  // factors of the band 1 -4 6+k -4 1
      const q=h/(s+near*blend[i]);k[i]=q*q*q*q
      g[i]=i>1?1/d[i-2]:0;e[i]=i>0?(-4-(i>1?g[i]*d[i-2]*e[i-1]:0))/d[i-1]:0
      d[i]=6+k[i]-(i>0?e[i]*e[i]*d[i-1]:0)-(i>1?g[i]*g[i]*d[i-2]:0)
      for(let a=0;a<3;a++){
        let v=W[3*(i+2)+a]*k[i]
        if(i<2||i>n-3)for(const [o,m] of edge){const at=i+2+o;if(at<2)v+=W[a]*m;else if(at>N-2)v+=W[3*N+a]*m}
        if(i>0)v-=x[3*(i-1)+a]*e[i];if(i>1)v-=x[3*(i-2)+a]*g[i];x[3*i+a]=v
      }
    }
    for(let i=n-1;i>=0;i--)for(let a=0;a<3;a++){let v=x[3*i+a]/d[i];if(i+1<n)v-=x[3*(i+1)+a]*e[i+1];if(i+2<n)v-=x[3*(i+2)+a]*g[i+2];x[3*i+a]=v}
    y[0]=y[1]=wish[0];y[N-1]=y[N]=wish[N];for(let i=0;i<n;i++)y[i+2]=unit([x[3*i],x[3*i+1],x[3*i+2]])
    const [now,t]=strain(y);if(!best||now<best.now)best={now,y,t};if(now<=1)break;yield 5
  }
  c.strain=best.now;c.hard=best.t;for(let i=0;i<=N;i++)f[i]=best.y[i]
}
// How long the plan at hand has taken so far, all its pieces together.
let used=0,since=0
const cost=()=>used+performance.now()-since
export const why={last:'',force:false,stopped:0,slice:0,slices:0,chunk:{},asked:0,slow:[]}                                     // why the last trip was refused; force is for tests
const cache=new WeakMap()
function tables(c,frame=sky()){let q=cache.get(c);if(!q){q=table(c);Object.assign(q,drain(look(c,q,frame)));cache.set(c,q)}return q}
function* tablesSoft(c,frame){let q=cache.get(c);if(!q){q=table(c);yield 6;Object.assign(q,yield* look(c,q,frame));cache.set(c,q)}return q}
// A generator hands back a number where it may rest, or a list of places whose height it has to know.
const answer=(v,ground)=>Array.isArray(v)?v.map(a=>ground(a.b,a.n)):undefined
const drain=(g,ground)=>{let r=g.next();while(!r.done)r=g.next(answer(r.value,ground));return r.value}

// ---- start. visit: arrival as from sites.mjs. room: free metres around the pilot. Returns the plan's part, or null
export function* plan(p,visit,bodies,time,pace,room,ground){
  const from=p.sector??0,to=domain(visit.body),near=bodies[p.near],goal=bodies[visit.body],m=(x,o)=>mul(add(x,o,-1),1e6)
  const fromC=m(near.pos,bodies[from].pos),toC=m(goal.pos,bodies[to].pos),off=m(p.pos,near.pos),end=m(visit.eye,goal.pos)
  const c={site:visit.site,near:p.near,goal:visit.body,from,to,same:near===goal&&from===to,clock:time,pace,fromC,toC,n0:unit(off),n1:unit(end),r0:len(off),r1:len(end),
    aim:m(visit.aim,bodies[to].pos),f:p.forward.slice(),u:p.up.slice(),head:visit.up.slice(),t:0,push:[],about:null}
  if(p.lane)c.lanes=(p.lane&1?1:-1)*Math.ceil(p.lane/2)*LANE
  const F=unit(add(c.aim,add(toC,end),-1));c.head=unit(add(c.head,F,-dot(c.head,F)))
  const v=len(p.motion??[0,0,0])>0&&p.speed>1e-6?mul(p.velocity&&len(p.velocity)?p.velocity:p.motion,1e6):null
  c.speed=v&&len(v)>1?v:null;c.room=room*1e6
  c.l1=clamp(len(add(c.aim,add(toC,end),-1))*.7,40,80000);c.l0=clamp(Math.max(p.agl*1e6*1.5,18),18,60000)
  const R0=Math.max(3e6,near.radius*1e6),R1=goal.radius*1e6                // a station counts as a small planet, else the start is a jump
  c.R0=R0;c.R1=R1
  if(c.same){
    const a=angle(c.n0,c.n1),way=a*R0,top=clamp(way*.42,Math.min(30000,way+6000),.75*R0)
    const roof=Math.max(R0+top,Math.min(c.r0,R0*1.75),c.r1+Math.min(top,R0*.2));c.top0=Math.max(0,roof-c.r0);c.top1=Math.max(0,roof-c.r1)
    if(way<60)c.top0=c.top1=0
    c.free=Math.min(20000,.12*top);c.wide0=c.wide1=Math.min(.12*R0,.5*top);c.lane=.3+2.4*a/Math.PI
  }else{
    const h0=out(frame0(from,time),fromC),h1=out(frame0(to,time),toC),gap=len(add(h0,h1,-1))
    c.top0=Math.max(0,Math.min(1.9*R0,.34*gap)-(c.r0-0));c.top1=Math.max(R1*.2,Math.min(2.3*R1,.4*gap)-c.r1)
    if(c.top0<60000&&p.agl<.02)c.top0=Math.max(c.top0,Math.min(.5*R0,.3*(gap-c.r0-R1)))
    c.free=20000;c.wide0=.12*R0;c.wide1=.12*R1;c.far=gap>6e7;c.lane=clamp(2.1+.4*Math.log(gap/3e7),2.1,3.4)
  }
  c.free0=c.top0<c.free*3?-1:c.free;c.free1=c.top1<c.free*3?-1:c.free;delete c.free
  // Without a way up the turn begins at once. That is right far out in space and for a few metres, never beside the ground: then today's trip flies.
  if(!why.force&&c.free0<0&&p.agl<.02&&!(c.same&&!c.top0&&!c.top1)){why.last='no way up';return null}
  const inring=(chart,o,v)=>chart===0&&tether.enabled&&reach&&within(tether.toLocal(add(bodies[0].pos,add(o,v),1e-6))),in0=inring(from,fromC,off),in1=inring(to,toC,end)
  if(in0)c.l0=Math.min(c.l0,1500)
  c.k0=Math.log1p(c.top0/c.l0);c.k1=Math.asinh(c.top1/c.l1)
  // The last swing, from the place below to the place ahead, gets the time it needs.
  const swing=angle(mul(c.n1,-1),F);c.last=clamp(swing/DEG/26,1.4,3.4)+(in1?1.2:0)
  c.up=.7+c.k0/3.8;c.down=.4+c.k1/3.1+c.last*.5
  const slow=()=>cost()>SOFT*share,dead=()=>cost()>LIMIT*share&&!why.force,heaven=sky(),frame=(id,t)=>heaven(id,t,pace)
  const set=()=>{
    c.soft=Math.min(.62,c.last/c.down)
    c.T=Math.max(c.up*.7+c.down*.82+c.lane,2.6);if(c.T>LONGEST){const k=LONGEST/c.T;c.up*=k;c.down*=k;c.T=LONGEST}
    // The passage from one way to the other ends while the second is still high up.
    c.m0=c.up*.62;c.m1=c.T-c.down*.55;if(c.m1<c.m0+1.4){const q=(c.m0+c.m1)/2;c.m0=Math.max(0,q-.7);c.m1=c.m0+1.4}
    if(!c.same){
      c.m0=(c.top0?c.up*.54:.1+(c.late??0))+(c.wait??0);let rest=c.down;while(rest>.1&&d1({...c,T:c.down},c.down-rest)>.3*c.R1)rest-=.05
      c.T=c.m0+c.lane+rest;if(c.T>LONGEST){c.lane=Math.max(1.6,c.lane-(c.T-LONGEST));c.T=c.m0+c.lane+rest}
      c.m1=c.m0+c.lane
    }
    c.half=(c.m0+c.m1)/2
    if(!c.same&&!c.f0){
      // The sides that face each other, at the hour of the passage.
      const t=at(c,c.half),P=frame(from,t),Q=from===to?P:frame(to,t),x=out(P,fromC),y=out(Q,toC),d=unit(add(y,x,-1))
      c.f0=inverse(P.l,d);c.late=!near0(c)?1.9*Math.max(0,angle(c.n0,c.f0)-.6)/Math.PI:0
    }
  }
  set();if(c.late&&!c.top0)set()
  // As long beside the place as on today's trip (CLOSE), measured on the way itself. Of a ship or a capital seen from tens of kilometres away only the
  // distances of that size count.
  const wide=len(add(c.aim,add(toC,end),-1)),marks=CLOSE.filter(([far])=>far>wide*.5&&c.top1>far)
  for(let i=0,more=0;marks.length&&i<12&&more<4.5&&c.T<LONGEST-.05&&!slow();i++){
    const tab=table(c),goal=t=>out(frame(to,at(c,t)),add(toC,end)),off=t=>{const A=frame(from,at(c,t));return len(add(place(c,tab,t,A,c.same?A:frame(to,at(c,t))),goal(t),-1))}
    let lack=0,s=0;for(const [far,long] of [...marks].reverse()){while(s<c.T&&s<long&&off(c.T-s)<=far)s+=.05;lack=Math.max(lack,long-s)}
    if(lack<.06)break
    if(c.l1>8000){c.l1=Math.max(8000,c.l1*.75);c.k1=Math.asinh(c.top1/c.l1)}      // seen from far away: it also has to slow down closer to the place
    const d=Math.min(4.5-more,Math.max(.12,lack*(c.l1>8000?.4:1.1)));more+=d;c.down+=d;c.last+=d*.7;set();yield 10
  }
  const others=[0,1,2,3,4].filter(i=>i!==p.near&&i!==visit.body).map(i=>({i,c:m(bodies[i].pos,bodies[domain(i)].pos),r:bodies[i].radius*1e6*(domain(i)===from||domain(i)===to?1.5:WIDE)}))
  const bend=function*(){
    c.push=[];if(c.round){c.round=null;c.bow=null}
    const tab=table(c)
    if(ONESIDE&&!c.same)yield* oneSide(c,tab,frame)
    let left=null
    for(let n=0;n<16&&!dead();n++){
      if(n===6){if(from&&to||!left||len(left.q)>1.02e6*bodies[left.o.i].radius)return;c.push=[];c.round=[];c.bow=[...c.bow??[],...c.round]}
      let bad=null;const was=[]
      yield 7
      for(let i=1;i<80;i++){
        if(i%20===0)yield 8
        const t=i/80*c.T,A=frame(from,at(c,t)),B=c.same?A:frame(to,at(c,t)),e=place(c,tab,t,A,B)
        for(const o of others){
          const here=add(e,out(frame(o.i,at(c,t)),o.c),-1),q=was[o.i]?closest(was[o.i],here):here,lack=1-len(q)/o.r;was[o.i]=here
          if(lack>.004&&(!bad||lack>bad.lack))bad={lack,t,q,o,e}
        }
      }
      left=bad;if(!bad)return
      const wide=Math.min(bad.t,c.T-bad.t,3.2);if(wide<.5)return            // it starts or ends there: nothing to go round
      // Aside means across the way, else the curve would only slow down in front of the planet.
      const u=bad.t-.05,v=unit(add(bad.e,place(c,tab,u,frame(from,at(c,u)),frame(to,at(c,u))),-1));let n1=add(bad.q,v,-dot(bad.q,v));n1=len(n1)>1e-3*bad.o.r?unit(n1):side(v)
      const b=dot(bad.q,n1),need=Math.sqrt(Math.max(0,b*b+bad.o.r**2-dot(bad.q,bad.q)))-b
      if(c.round){const h={at:bad.t,wide,by:inverse((from===0?frame(from,at(c,bad.t)):frame(to,at(c,bad.t))).l,mul(n1,need*1.06))};c.round.push(h);c.bow.push(h)}
      else c.push.push({at:bad.t,wide,by:mul(n1,need*1.06)})
    }
  }
  // Round the elevator: aside, out of its middle line, across the way.
  HOME=bodies[0].pos
  const rope=tether.enabled&&(from===0||to===0)
  if(rope&&!reach){why.last='elevator not known yet';return null}
  const skirt=function*(){
    c.bow=c.round?.length?[...c.round]:null;c.stuck=false;if(!rope)return
    const tab=table(c),inner=[]
    // In and out of the ring through its open middle, well clear of the rim over the place.
    for(const end of [0,1]){
      const e=beside(c,tab,frame,end?c.T:0);if((end?to:from)!==0||!within(e))continue
      inner.push(e);let t=end?c.T:0,b=e;const h=end?-.02:.02
      while(t>=0&&t<=c.T&&Math.abs(b[1]-e[1])<5800)b=beside(c,tab,frame,t+=h)
      const wide=end?c.T-t:t,r=Math.hypot(b[0],b[2]),by=41000-r;if(wide<.35||wide>c.T*.6)continue
      ;(c.bow??=[]).push({at:t,wide,by:add(mul(tether.x,b[0]/r*by),tether.z,b[2]/r*by)})
    }
    for(let n=0;n<7;n++){
      const bad=yield* touches(c,tab,frame,inner);if(!bad)return
      if(bad.shut){why.at=[bad.at,c.T,...bad.a.map(Math.round),c.bow];break}
      const wide=Math.min(bad.at,c.T-bad.at,2.8);if(n===6||wide<.35||dead()){why.at=[bad.at,c.T,bad.lack,bad.x,bad.z,'n',n];break}
      const v=unit(bad.v);let q=add([bad.x,0,bad.z],v,-(bad.x*v[0]+bad.z*v[2]));q=[q[0],0,q[2]]
      const n1=len(q)>50?unit(q):Math.hypot(v[0],v[2])>1e-6?unit([-v[2],0,v[0]]):[1,0,0],b=bad.x*n1[0]+bad.z*n1[2]
      const by=(Math.sqrt(Math.max(0,b*b+bad.r**2-bad.x**2-bad.z**2))-b)*1.05+50
      ;(c.bow??=[]).push({at:bad.at,wide,by:add(mul(tether.x,n1[0]*by),tether.z,n1[2]*by)})
    }
    c.stuck=true
  }
  const lay=function*(){if(!c.same||c.push.length)yield* bend();yield* skirt()}
  if(!c.same||others.some(o=>domain(o.i)===from))yield* bend()
  yield* skirt()
  // Where the way would come too close to the ground beside the start, the climb goes higher before the turn away.
  // ('?': not looked at yet. If the time is short before the first look, the plan as it is in the end is looked at below, never none.)
  let low='?';for(let n=0;n<4&&!slow()&&(low=yield* clear(c,table(c),frame,bodies,ground,dead));n++){if(c.same){c.lane+=.3;c.top0*=1.3;c.top1*=1.3;c.k0=Math.log1p(c.top0/c.l0);c.k1=Math.asinh(c.top1/c.l1)}else c.wait=(c.wait??0)+.3;set();yield* lay()}
  // If the view cannot follow within its limits the whole trip takes longer.
  let same=!low;const most=Math.min(LONGEST,c.T+(c.far||visit.view?4:.9))
  for(let n=0;n<6;n++){
    cache.delete(c);yield* tablesSoft(c,heaven);if(c.strain<=1.03||c.T>=most-.01||slow())break       // never holds up the server: a plan that is not good by then is refused
    const more=Math.min(most-c.T,Math.max(.15,c.T*.3*Math.min(1,c.strain-1)))
    if(c.hard<c.m1+.4)c.lane+=more;else{c.last*=1+more/c.down;c.down+=more}      // where it is needed: on the passage or in the descent
    set();same=false;yield* lay()
  }
  // How the first turn goes: 0 quick and exact, 1 and 2 quick but rounded, 3 calm. A quick one that leaves too little time for the rest gives way to the next.
  why.tried=[[c.strain,c.hard,c.T]];let best=c.strain;for(let mode=1;mode<4&&best>1.3&&cost()<(SOFT+8)*share;mode++){
    const was=c.mode??0;c.mode=mode;cache.delete(c);yield* tablesSoft(c,heaven);why.tried.push([c.strain,c.hard,c.T]);if(c.strain<best)best=c.strain;else{c.mode=was;cache.delete(c);yield* tablesSoft(c,heaven)}
  }
  why.last=c.stuck?'elevator':c.strain>1.35?'view '+c.strain.toFixed(2):dead()?'time':same?'':yield* clear(c,yield* tablesSoft(c,heaven),frame,bodies,ground,dead)
  why.cost=+cost().toFixed(1)
  if(why.last&&!why.force)return null
  // Every comparison with NaN is false, so no limit above would notice one.
  {const q=yield* tablesSoft(c,heaven);if(![q.fa,q.ua,q.fb,q.ub].every(v=>v.every(x=>x.every(Number.isFinite)))){why.last='number';return null}}
  return c
}
// The same without a break, for tests and for the start of the server.
export function begin(...a){const w=[used,since];used=0;since=performance.now();try{return drain(plan(...a),a[6])}finally{[used,since]=w}}
// The planning runs beside the server's loop, in a thread with this same file. It gets plain numbers and sends plain numbers. When it has to know the
// height of the ground it asks, and the loop answers: a server's ground is much too large to have twice.
const jobs=new WeakMap(),open_=new Map()
let each=.05,free=0                                                          // seconds a plan takes here, and when the thread was last free
let share=1                                                                  // of the time a plan may take; more than 1 only in the thread
let thread=null,count=0,broken=0
function start(){
  if(thread||broken>2)return thread
  thread=new Worker(new URL('./curve.mjs',import.meta.url),{workerData:{curve:true}});thread.unref()
  const lost=e=>{if(!thread)return;thread=null;broken++;why.last='thread '+(e?.message??e);for(const j of open_.values()){j.done=true;j.result=null}open_.clear()}     // then these trips fly as today
  thread.on('error',lost);thread.on('exit',lost)
  thread.on('message',m=>{
    const a=performance.now(),j=open_.get(m.id);if(!j)return
    if(m.asks){
      // A few at a time: no pass of the loop gives more than about half a millisecond to them, one single height excepted.
      const h=[],go=()=>{const a=performance.now();do{const b=performance.now(),q=m.asks[h.length];h.push(j.ground(q.b,q.n));const d=performance.now()-b;why.asked++;if(d>1)why.slow.push(+d.toFixed(1)+' b'+q.b)}while(h.length<m.asks.length&&performance.now()-a<.5)
        why.slice=Math.max(why.slice,performance.now()-a);if(h.length<m.asks.length)setImmediate(go);else thread?.postMessage({id:m.id,heights:h})}
      if(m.asks.length)go();return
    }
    {each+=.3*(Math.min(1,(a-Math.max(j.sent,free))/1e3)-each);free=a;open_.delete(m.id);j.done=true;j.result=m.plan;if(m.plan)cache.set(m.plan,m.tables);Object.assign(why,m.why)}
    const took=performance.now()-a;why.slice=Math.max(why.slice,took);why.slices++
  })
  return thread
}
// key: his order or his trip. make: what the plan needs, or null if there is nothing to plan.
// Returns undefined while it is not ready, then the plan, or null for today's flight.
export function ready(key,time,make){
  let j=jobs.get(key);if(j)return j.done&&!(j.due>time)?(j.open=true,j.result):undefined
  const a=make();j={done:!a,result:null,ground:a?.ground,due:a?.lead?time+a.lead:0};jobs.set(key,j);if(!a)return null
  if(INLINE){j.done=true;j.result=begin(a.p,a.visit,a.bodies,a.time,a.pace,a.room,a.ground);return j.result}
  if(!start()){j.done=true;return null}
  const {ground,...rest}=a;j.sent=performance.now();open_.set(j.id=++count,j);thread.postMessage({id:j.id,...rest})
}
// For programs that never let other work in between two steps (tests): plan at once.
const INLINE=process.env.PERI_CURVE_INLINE==='1'
if(!isMainThread&&workerData?.curve){
  const waits=new Map(),queue=[]
  let busy=false
  const run=async()=>{
    if(busy)return;busy=true
    if(known)await known
    while(queue.length){
      const m=queue.shift();let c=null
      try{
        share=Math.max(1,3/(1+queue.length/3));used=0;since=performance.now();const g=plan(m.p,m.visit,m.bodies,m.time,m.pace,m.room,true);let r=g.next()
        while(!r.done){
          if(!Array.isArray(r.value)){r=g.next();continue}
          used+=performance.now()-since;parentPort.postMessage({id:m.id,asks:r.value.map(({b,n})=>({b,n}))})
          const h=await new Promise(f=>waits.set(m.id,f));since=performance.now();r=g.next(h)
        }
        c=r.value
      }catch(e){why.last='error '+e.message}
      parentPort.postMessage({id:m.id,plan:c,tables:c?tables(c):null,why:{last:why.last,cost:why.cost,tried:why.tried,at:why.at}})
    }
    busy=false
  }
  parentPort.on('message',m=>{if(m.heights){const f=waits.get(m.id);waits.delete(m.id);f?.(m.heights)}else{queue.push(m);run()}})
}
// What a plan needs of the pilot and the world, as plain values.
const moves=p=>{const v=p.velocity&&len(p.velocity)?p.velocity:p.motion??[0,0,0];return p.went&&p.speed>1e-4&&(p.speed>.0015||len(v)<.1*p.speed)&&Math.abs(len(p.went)-p.speed)<.2*p.speed?p.went:v}
const astray=(c,b)=>Math.max(3000,.02*Math.abs(c.r0-b.radius*1e6))
// Whoever has let go of the keys brakes by himself. Seconds until he is slow enough for the free room around him (twice that room a second): before that the curve would stop him dead.
const calm=(p,room)=>{const w=p.went,a=p.gains;if(!w||!a||p.plan||!(p.speed>2e-5))return 0;const d=dot(a,w)/dot(w,w)*a[3];return d<-.02&&len(w)>2*room?Math.log(len(w)/Math.max(2e-6,2*room))/Math.log(1-d)*a[3]:0}
// Seconds ahead for whoever moves faster than 1.5 km/s; nobody whose way there would go down by more than a third of his height.
const lead=(p,bodies,room)=>{const w=p.went;if(INLINE||!w||!(len(w)>.0015||calm(p,room)))return 0;const s=Math.min(1.2,Math.max(1.4*each*(open_.size+1)+.03,calm(p,room)));return -dot(coast(p,s).go,unit(add(p.pos,bodies[p.near].pos,-1)))>.3*p.agl?0:s}
// Where he is and how fast he goes in s seconds. Whoever lets go of the keys loses the same share of his speed in every step, whoever speeds up does so to twice his speed at most, whoever circles goes on turning.
const coast=(p,s)=>{
  const w=p.went,a=p.gains;if(!a)return {go:mul(w,s),v:w}
  const d=dot(a,w)/dot(w,w),q=add(a,w,-d),h=a[3],most=Math.min(s,len(w)/Math.max(1e-30,len(q)));let far=s,left=1
  if(d*h<-1e-4){const r=1/(1-d*h);left=r**(s/h);far=h*r*(1-left)/(1-r)}else if(d>0){const m=Math.min(1,d*s);left=1+m;far=s*(1+m/2)}
  return {go:add(mul(w,far),q,most*most/2),v:add(mul(w,left),q,most)}
}
export const need=(p,visit,bodies,time,pace,room,ground,s=lead(p,bodies,room),run=s?coast(p,s):null)=>({p:{sector:p.sector,near:p.near,pos:s?add(p.pos,run.go):p.pos,forward:p.forward,up:p.up,...(s||moves(p)===p.went?{motion:s?run.v:p.went,velocity:null}:{motion:p.motion,velocity:p.velocity}),speed:p.speed,agl:p.agl,lane:p.lane},
  visit:{site:visit.site,body:visit.body,eye:visit.eye,aim:visit.aim,up:visit.up,view:!!visit.end},lead:s,bodies:bodies.map(b=>({id:b.id,pos:b.pos,radius:b.radius})),time,pace,room,ground})
export const done=key=>{const j=jobs.get(key);return j?.done&&(!j.due||j.open)}
export const pending=()=>open_.size
if(enabled&&isMainThread&&!INLINE)start()                               // there before the first player
// The same limits as in adjust, without changing anything. A finished plan that misses them is thrown away by again(), and the order waits for a new one.
const AGAIN=process.env.PERI_CIV_PLAN_AGAIN==='1'
function fits(p,c,bodies){
  if((p.sector??0)!==c.from||p.near!==c.near)return false
  const by=add(mul(add(p.pos,bodies[c.near].pos,-1),1e6),c.n0,-c.r0),d=len(by),up=Math.abs(dot(by,c.n0)),wide=Math.sqrt(Math.max(0,d*d-up*up)),pace=c.speed?len(c.speed):0
  return !(calm(p,c.room*1e-6)>.03)&&!(up>Math.max(20,Math.min(3000,Math.abs(c.r0-bodies[c.near].radius*1e6)*.1),pace*.6)||wide>Math.max(1,Math.min(astray(c,bodies[c.near]),pace*.6)))&&angle(c.f,p.forward)<=.3
}
export function again(p,bodies){
  const o=p.order,j=enabled&&!INLINE&&(o?.site||o?.view)&&!o.straight&&!o.siteExit?jobs.get(o):null
  if(!j?.done||!AGAIN&&!j.due&&!(j.result&&calm(p,j.result.room*1e-6)>.03)||j.due&&!j.open||!j.result||fits(p,j.result,bodies)||(o.again??0)>2)return false
  o.again=(o.again??0)+1;jobs.delete(o);why.again=(why.again??0)+1;return true
}
// The pilot may have moved while his curve was planned. The difference dies away on the way out, as a push by a tree does. false: too much, plan again.
export function adjust(p,c,bodies){
  if((p.sector??0)!==c.from||p.near!==c.near)return false
  const off=mul(add(p.pos,bodies[c.near].pos,-1),1e6),by=add(off,c.n0,-c.r0),d=len(by)
  // Upwards it may be a tenth of the height. Sideways only what he flew himself: whoever has stepped aside for others must stay aside, or two would share one way.
  const up=Math.abs(dot(by,c.n0)),wide=Math.sqrt(Math.max(0,d*d-up*up)),pace=c.speed?len(c.speed):0
  if(up>Math.max(20,Math.min(3000,Math.abs(c.r0-bodies[c.near].radius*1e6)*.1),pace*.6)||wide>Math.max(1,Math.min(astray(c,bodies[c.near]),pace*.6)))return false
  if(d>1e-4)c.slip=add(c.slip??[0,0,0],by)
  const v=p.speed>1e-6?mul(moves(p),1e6):null;c.speed=v&&len(v)>1?v:null
  const n=turn(c.f,p.forward),a=angle(c.f,p.forward);if(a>.3)return false
  if(n&&a>1e-5)c.fix={n,by:a,t:0}
  return true
}
// While the server starts, before anyone is on it: a few plans to nowhere, so that the first player's plan is as quick as the later ones.
export function warm(pilot,visits,bodies,ground){
  if(known&&!reach){known.then(()=>warm(pilot,visits,bodies,ground));return}
  const from=performance.now(),force=why.force
  try{why.force=true;for(let n=0;n<4&&performance.now()-from<1500;n++)for(const v of visits)begin(pilot(),v,bodies,20000+n*97,1,.05,ground)}catch{}
  why.force=force;why.last=''
}
const closest=(a,b)=>{const d=add(b,a,-1),l=dot(d,d);return l?add(a,d,clamp(-dot(a,d)/l)):a}      // the point of a stretch that is nearest to the middle
// The whole way, against the ground; returns where it is too low, or ''. Beside its ends it is straight up; elsewhere it keeps a fifth of the way to the nearer end, 60 m to 60 km.
let walls=null
if(enabled&&process.env.PERI_CIV_NEAR)import('./civ-course.mjs').then(m=>{walls=m}).catch(()=>{})      // a server without them has no such walls
const FREE=150                                                           // metres kept from them in the open: more than the lanes of visitors side by side
// The stretch from a to b, metres from the middle of planet `body`. open: not right beside the start or the goal, where the place itself says how near.
function hits(body,a,b,open){
  for(const o of walls.civCities()){
    if(o.body!==body||len(add(closest(add(a,o.origin,-1),add(b,o.origin,-1)),[0,0,0]))>8e4)continue
    const way=len(add(b,a,-1)),n=Math.max(1,Math.ceil(way/8000)),d=way?mul(add(b,a,-1),1/way):[0,1,0]
    for(let i=0;i<n;i++){
      const q=add(a,d,way*i/n);if(way&&(walls.civWay(q,body,d,way/n)??Infinity)<way/n)return true
      if(open&&(walls.civGap(q,body,FREE)?.gap??FREE)<FREE)return true
    }
  }
  return false
}
function* clear(c,tab,frame,bodies,ground,dead){
  const was=[],prior=[],asks=[]
  for(let i=1;i<240;i++){
    if(i%16===0)yield 9
    if(dead?.())return 'time'
    const t=i/240*c.T,A=frame(c.from,at(c,t)),B=c.same?A:frame(c.to,at(c,t)),e=place(c,tab,t,A,B),room=Math.min(d0(c,t),d1(c,t))
    for(const b of bodies){
      const o=mul(add(b.pos,bodies[domain(b.id)].pos,-1),1e6),F=frame(b.id,at(c,t)),here=add(into(F,e),o,-1),q=was[b.id]?closest(was[b.id],here):here,r=len(q),h=r-b.radius*1e6;was[b.id]=here
      if(b.id>4){                                                          // the station is no ground: never nearer to it than the start is, or than half its size
        if(r<.95*Math.min(b.id===c.near?c.r0:Infinity,b.radius*1.5e6))return `body ${b.id} at ${t.toFixed(2)} s, ${(r/1e3).toFixed(1)} km from its middle`
        continue
      }
      if(walls){const old=prior[b.id];prior[b.id]=here;if(old&&h<200000&&hits(b.id,old,here,room>=3000))return `hull by ${b.id} at ${t.toFixed(2)} of ${c.T.toFixed(2)} s`}
      if(h>90000)continue
      // Terrain is asked only where it is not known already: not right above either end, and not above every mountain.
      const aside=n=>r*Math.sqrt(Math.max(0,2-2*dot(q,n)/r))>300,ask=ground&&b.id!==1&&h-Math.max(600,Math.min(60000,room*.2))<19000&&room>=3000&&!(b.id===c.near&&!aside(c.n0))&&!(b.id===c.goal&&!aside(c.n1))
      const least=room<3000?-1:Math.max(60,Math.min(60000,room*.2)),say=()=>`ground of ${b.id} at ${t.toFixed(2)} of ${c.T.toFixed(2)} s, ${(h/1e3).toFixed(1)} km`
      if(ask)asks.push({b:b.id,n:mul(q,1/r),h:h-least,say});else if(h<least)return say()
    }
  }
  if(asks.length){const g=yield asks;for(let k=0;k<asks.length;k++)if(asks[k].h<g[k]*1e6)return asks[k].say()}
  return ''
}
// One step. Returns true on arrival. bodies: the server's, in megametres; each chart's own planet does not move in it.
// Where a ship on this trip will be after its next step. Changes nothing.
export function peek(q,bodies,dt,time){
  const c=q.plan.curve,{t,fix}=c,g={pos:q.pos,sector:q.sector}
  try{step(g,c,bodies,dt,time)}finally{c.t=t;c.fix=fix}
  return g.sector===q.sector?g.pos:null
}
export function step(p,c,bodies,dt,time){
  const tab=tables(c),was=c.t<c.half||c.same?c.from:c.to;c.t=Math.min(c.T,c.t+dt)
  const t=c.t,A=frame0(c.from,time),B=c.same?A:frame0(c.to,time),late=!c.same&&t>=c.half,G=late?B:A,id=late?c.to:c.from,home=bodies[id].pos,x=t/c.T*N
  let eye
  if(late&&over(c,t)===1&&!(c.lanes&&laneShare(c,t))&&!c.push.some(h=>Math.abs(t-h.at)<h.wide)&&!c.bow?.some(h=>Math.abs(t-h.at)<h.wide))eye=add(c.toC,c.n1,c.r1+d1(c,t))      // near the place without the detour over the stars
  else eye=into(G,place(c,tab,t,A,B))
  if(t===c.T)eye=add(c.toC,c.n1,c.r1)
  const next=add(home,eye,1e-6),old=p.sector===id?p.pos:add(home,into(G,out(frame0(p.sector,time),mul(add(p.pos,bodies[p.sector].pos,-1),1e6))),1e-6)
  let f=unit(read(late?tab.fb:tab.fa,x)),u=read(late?tab.ub:tab.ua,x)
  if(late&&was!==id){                                                    // a change of the day's speed in mid-trip shows here: taken out slowly
    const g=unit(inverse(B.l,forward(A.l,read(tab.fa,x)))),n=turn(f,g);c.fix=n&&angle(f,g)>1e-4?{n,by:angle(f,g),t}:null
  }
  if(c.fix){const k=c.fix.by*(1-S((t-c.fix.t)/Math.min(2.5,c.T-c.fix.t)));f=spin(f,c.fix.n,k);u=spin(u,c.fix.n,k)}
  // The player looks round: added to the guided view, and given back after a while without a move.
  if(c.yaw||c.pitch){f=spin(f,u=unit(add(u,f,-dot(u,f))),c.yaw);const r=unit(cross(u,f));f=spin(f,r,c.pitch);u=spin(u,r,c.pitch)}
  p.right=unit(cross(u,f));p.forward=f=unit(f);p.up=cross(f,p.right)
  const speed=mul(add(next,old,-1),1/Math.max(1e-7,dt))
  p.pos=next;p.sector=id;p.motion=speed;p.shutter=mul(speed,1e6);p.speed=len(speed)
  return t===c.T
}
// Whose plane counts: 0 beside the start, 1 beside the goal, softly from the one to the other during the passage high up.
export const passage=c=>over(c,c.t)
// A push from outside (a tree) moves the rest of the way out of the start.
export function slip(c,by){c.slip=add(c.slip??[0,0,0],by,1e6)}

// ---- around the server's own step: mouse, finger and arrow keys look round and no longer end the trip.
const LOOK=['ArrowLeft','ArrowRight','ArrowUp','ArrowDown']
export function guide(fly,choose,make,aside,view){
  let viewed=NaN,late=false                                                           // one arrival point of a planet trip in one step of the server; whoever comes second waits a step
  const after=(p,dt,bound)=>{
    const over=!p.plan&&!p.order,turned=k=>{let f=spin(p.forward,p.up,k.yaw);const s=unit(cross(p.up,f));f=spin(f,s,k.pitch);p.right=s;p.forward=f=unit(f);p.up=cross(f,s)}
    if(over&&p.peek&&(p.peek.yaw||p.peek.pitch))turned(p.peek)                       // he takes over, or stands on the ground: he keeps the view he has
    if(p.plan?.curve||over)p.peek=null
    else if(!p.peek&&bound&&p.plan&&!p.order&&(p.mode==='approach'||p.mode==='descent'))p.peek={yaw:0,pitch:0,idle:0,back:0,f:null,u:null}
    const k=p.peek;if(!k)return
    k.f=p.forward;k.u=p.up;k.r=p.right
    if(p.mode!=='approach'&&p.mode!=='descent'){                         // he is there: the view swings back, softly, at 60 degrees a second at most
      k.yaw=Math.atan2(Math.sin(k.yaw),Math.cos(k.yaw));const a=Math.hypot(k.yaw,k.pitch);if(a<1e-4){p.peek=null;return}
      k.out=Math.min(1,(k.out||0)+2*dt);const e=1-Math.min(1,k.out*Math.min(1.05,3*a)*dt/a);k.yaw*=e;k.pitch*=e
    }
    if(k.yaw||k.pitch)turned(k)
  }
  return function(p,dt,others,time){
    if(view&&p.order&&!p.order.site&&p.order.view===undefined&&dt>0&&!p.resetRequested){if(viewed===time&&!INLINE)late=true;else{viewed=time;p.order.view=view(p,p.order)??null}}
    if(choose&&p.order?.site&&!p.order.chosen){p.order.site=choose(p.order.site,time);p.order.chosen=true}
    p.clockPace=p.clockWas!=null&&dt>0?clamp((time-p.clockWas)/dt,0,60):1;p.clockWas=time
    const was=p.pos,sector=p.sector,bound=p.order&&!p.order.follow&&!p.order.ticket&&!p.order.fleet&&!p.ride||p.plan?.curve,guided=p.mode==='approach'||p.mode==='descent'
    if(p.peek&&(p.resetRequested||p.plan?.curve||!p.plan&&!p.order))p.peek=null
    const c=p.plan?.curve??(p.peek&&guided?p.peek:undefined);let keys=null,rest=null
    if(c&&dt>0){
      const key=k=>Number(p.keys.has(k)||p.pressed.has(k)),part=p.lookLeft<=dt+1e-10?1:dt/p.lookLeft
      let yaw=p.dx*part,pitch=p.dy*part;if(part<1)rest=[p.dx-yaw,p.dy-pitch,p.lookLeft-dt];p.dx=p.dy=p.lookLeft=0      // what is left belongs to the next step, not to the pilot's own steering
      yaw+=(key('ArrowRight')-key('ArrowLeft'))*dt*1.45;pitch+=(key('ArrowDown')-key('ArrowUp'))*dt*1.35
      if(LOOK.some(k=>key(k))){keys=p.keys;p.keys=new Set([...keys].filter(k=>!LOOK.includes(k)));for(const k of LOOK)p.pressed.delete(k)}
      if(yaw||pitch){c.yaw=(c.yaw||0)+yaw;c.pitch=clamp((c.pitch||0)+pitch,-1.45,1.45);c.idle=0;c.back=0}
      else if(c.yaw||c.pitch){
        c.idle+=dt
        if(c.idle>1.6){c.back=Math.min(1.1,c.back+dt*.9);const k=Math.exp(-c.back*dt*1.6);c.yaw=Math.atan2(Math.sin(c.yaw),Math.cos(c.yaw))*k;c.pitch*=k;if(Math.abs(c.yaw)+Math.abs(c.pitch)<1e-6)c.yaw=c.pitch=0}
      }
    }
    // An order waits until its curve is planned, a tenth of a second or so; the pilot goes on as he was. Whoever has waited longest is next.
    const o=p.order;let waits=null;if(late){late=false;waits=o;p.order=null}
    if(dt>0&&(o?.site||o?.view)&&!o.straight&&!o.siteExit&&!p.resetRequested){
      // (null: he has to step aside first. Then the order goes through and the curve is planned from where he stands afterwards.)
      if(!done(o)&&aside?.(p,others)){}
      else if(ready(o,time,()=>make(p,o))===undefined){
        o.waits??=time;if(time-o.waits>1.5)o.straight=true;else{waits=o;p.order=null}
      }else delete o.waits
    }
    if(p.peek?.f&&dt>0){p.forward=p.peek.f;p.up=p.peek.u;p.right=p.peek.r??unit(cross(p.up,p.forward))}
    if(!c&&dt>0&&(p.order?.view||bound&&p.order)){
      if(p.dx||p.dy){rest=[p.dx,p.dy,p.lookLeft];p.dx=p.dy=p.lookLeft=0}
      if(LOOK.some(k=>p.keys.has(k)||p.pressed.has(k))){keys=p.keys;p.keys=new Set([...keys].filter(k=>!LOOK.includes(k)));for(const k of LOOK)p.pressed.delete(k)}
    }
    try{return fly(p,dt,others,time)}finally{if(dt>0){const w=p.went;p.went=!p.plan?.curve&&p.sector===sector?mul(add(p.pos,was,-1),1/dt):null;p.gains=w&&p.went?[...mul(add(p.went,w,-1),1/dt),dt]:null;after(p,dt,bound)}if(rest){p.dx+=rest[0];p.dy+=rest[1];p.lookLeft=rest[2]}if(keys)p.keys=keys;if(waits)p.order=waits}
  }
}
