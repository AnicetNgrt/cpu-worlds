// partition.mjs   one convex polygon per machine over the whole picture, all with the same expected time. Pure calculation: no network, no clock.
// The polygons are the cells of a power diagram: machine i owns every point p for which |p-site_i|^2 - weight_i is smallest. So there are never gaps or overlaps,
// every part is convex, and moving the weights moves only the borders. After every picture: heat learns, weights take Newton steps until every machine has its share,
// sites drift to the middle of their part so that the parts stay compact. State is kept from picture to picture: nothing starts anew.
export const CELL=16,W=120,H=68,WIDE=1920,HIGH=1080
const CX=Float64Array.from({length:W*H},(_,i)=>(i%W+.5)*CELL),CY=Float64Array.from({length:W*H},(_,i)=>Math.min(HIGH-4,((i/W|0)+.5)*CELL))

// ---- heat that learns: every cell keeps the logarithm of its cost and how sure it is of it. New figures move it less the surer it is; a changed picture makes it unsure again.
export function newHeat(){return {log:new Float64Array(W*H),sure:new Float64Array(W*H),out:new Float64Array(W*H).fill(1),n:0}}
/** seen: thread-ms per cell of the last picture, NaN where nothing was measured. moved: 0 = camera at rest, 1 = quite another view. */
export function learn(h,seen,moved=0,o={}){
  const most=o.memory??24,keep=Math.max(0,1-moved)
  for(let i=0;i<seen.length;i++){
    h.sure[i]*=keep;const v=seen[i];if(!(v>=0))continue
    const l=Math.log(v+1e-3),n=h.sure[i]=Math.min(most,h.sure[i]+1);h.log[i]+=(l-h.log[i])/n
  }
  h.n++;return smooth(h)
}
// A cell nobody is sure of yet follows its neighbours; a sure one stands for itself. Edges between dear and cheap areas stay.
function smooth(h){
  const {log,sure,out}=h
  for(let y=0;y<H;y++)for(let x=0;x<W;x++){
    const i=y*W+x;let s=0,n=0
    for(let v=-1;v<=1;v++)for(let u=-1;u<=1;u++){const a=x+u,b=y+v;if(a<0||b<0||a>=W||b>=H)continue;const j=b*W+a,d=log[j]-log[i],k=(u||v?.35/(1+d*d):1)*(sure[j]+.05);s+=k*log[j];n+=k}
    out[i]=Math.max(1e-4,Math.exp(s/n))
  }
  return out
}

// ---- the layout
function clip(P,a,b,c){                                                     // the part of the polygon with a*x+b*y<=c; each corner carries whose border begins there
  const out=[],n=P.length
  for(let i=0;i<n;i++){const p=P[i],q=P[(i+1)%n],f=a*p[0]+b*p[1]-c,g=a*q[0]+b*q[1]-c
    if(f<=0){if(g<=0)out.push(p);else{out.push(p);const k=f/(f-g);out.push([p[0]+k*(q[0]-p[0]),p[1]+k*(q[1]-p[1]),-2])}}
    else if(g<=0){const k=f/(f-g);out.push([p[0]+k*(q[0]-p[0]),p[1]+k*(q[1]-p[1]),p[2]])}}
  return out
}
/** Exact outline of every part: [[x,y,neighbour across the border that begins here (-1 = edge of the picture)],...]. */
export function polygons(s){
  const N=s.x.length,all=[]
  for(let i=0;i<N;i++){
    let P=[[0,0,-1],[WIDE,0,-1],[WIDE,HIGH,-1],[0,HIGH,-1]]
    const near=[...Array(N).keys()].filter(j=>j!==i).sort((a,b)=>((s.x[a]-s.x[i])**2+(s.y[a]-s.y[i])**2)-((s.x[b]-s.x[i])**2+(s.y[b]-s.y[i])**2))
    for(const j of near){const a=2*(s.x[j]-s.x[i]),b=2*(s.y[j]-s.y[i]),c=s.x[j]**2+s.y[j]**2-s.w[j]-s.x[i]**2-s.y[i]**2+s.w[i];P=clip(P,a,b,c);for(const p of P)if(p[2]===-2)p[2]=j;if(P.length<3){P=[];break}}
    all.push(P)
  }
  return all
}
export function assign(s,who=new Int16Array(W*H)){
  const N=s.x.length;for(let c=0;c<who.length;c++){let m=0,d=Infinity;const x=CX[c],y=CY[c];for(let i=0;i<N;i++){const u=x-s.x[i],v=y-s.y[i],q=u*u+v*v-s.w[i];if(q<d){d=q;m=i}}who[c]=m}
  return who
}
// Whole pieces: what a machine really draws, 128 x 32 pixels each, 15 x 34 of them. A piece belongs to the polygon its middle lies in.
export let PX=15,PY=34,PN=510,PW=128,PH=32
let UXC,UYC
/** Size of a piece in pixels: 128, 64 or 32 wide, 32 or 16 high. The same for the whole program. */
export function pieceSize(w,h){PW=w;PH=h;PX=WIDE/w;PY=Math.ceil(HIGH/h);PN=PX*PY;UXC=Float64Array.from({length:PN},(_,u)=>(u%PX+.5)*w);UYC=Float64Array.from({length:PN},(_,u)=>Math.min(HIGH-h/4,((u/PX|0)+.5)*h))}
pieceSize(128,32)
export function pieces(heat){const h=new Float64Array(PN),a=PW/CELL,b=PH/CELL;for(let c=0;c<heat.length;c++)h[((c/W|0)/b|0)*PX+((c%W)/a|0)]+=heat[c];return h}
/** Rectangles of different size, dear areas cut small: 128 x 32 is halved until it costs no more than `most` thread-ms or is 32 x 8. Near the border of two machines a quarter of
 *  that already counts, so the real edge follows the polygon. borders: x positions (strips of the picture) no rectangle may cross. Costs come from the learned heat.
 *  Returns {n,x,y,w,h: Int32, cx,cy,c: Float64, code}. */
export function cut(heat,s,most,o={}){
  const X=[],Y=[],V=[],G=[],C=[],N=s?.x.length??0,borders=o.borders??[],rows=o.rows??[],near=o.near??.25
  const cost=(x,y,w,h)=>{let t=0;const x1=(x+w)/CELL,part=h<CELL?h/CELL:1;for(let r=y/CELL|0;r<Math.min(H,Math.ceil((y+h)/CELL));r++)for(let c=x/CELL;c<x1;c++)t+=heat[r*W+c];return t*part}
  const at=(x,y)=>{let m=0,d=Infinity;for(let i=0;i<N;i++){const a=x-s.x[i],b=y-s.y[i],q=a*a+b*b-s.w[i];if(q<d){d=q;m=i}}return m}
  const mixed=(x,y,w,h)=>{if(N<2)return false;const a=at(x+4,y+4);return at(x+w-4,y+4)!==a||at(x+4,y+h-4)!==a||at(x+w-4,y+h-4)!==a}
  const go=(x,y,w,h)=>{
    if(y>=HIGH)return
    const t=cost(x,y,w,h)
    if(w>32&&borders.some(b=>b>x&&b<x+w)){go(x,y,w/2,h);go(x+w/2,y,w/2,h);return}
    if(h>8&&rows.some(b=>b>y&&b<y+h)){go(x,y,w,h/2);go(x,y+h/2,w,h/2);return}
    if((w>32||h>8)&&(t>most||t>most*near&&mixed(x,y,w,h))){if(w>2*h||h===8){go(x,y,w/2,h);go(x+w/2,y,w/2,h)}else{go(x,y,w,h/2);go(x,y+h/2,w,h/2)}return}
    X.push(x);Y.push(y);V.push(w);G.push(h);C.push(t)
  }
  for(let y=0;y<HIGH;y+=32)for(let x=0;x<WIDE;x+=128)go(x,y,128,32)
  const n=X.length,x=Int32Array.from(X),y=Int32Array.from(Y),w=Int32Array.from(V),h=Int32Array.from(G)
  return {n,x,y,w,h,c:Float64Array.from(C),cx:Float64Array.from(X,(a,i)=>a+V[i]/2),cy:Float64Array.from(Y,(a,i)=>(a+Math.min(HIGH,a+G[i]))/2),code:Uint32Array.from(X,(a,i)=>(0x800000|(G[i]/8-1)<<16|(V[i]/32-1)<<14|(Y[i]/8)<<6|a/32)>>>0)}
}
/** The same rectangles with the costs of another measurement. */
export function recost(R,heat){const c=new Float64Array(R.n);for(let i=0;i<R.n;i++){const h=R.h[i],part=h<CELL?h/CELL:1;let t=0;for(let r=R.y[i]/CELL|0;r<Math.min(H,Math.ceil((R.y[i]+h)/CELL));r++)for(let k=R.x[i]/CELL;k<(R.x[i]+R.w[i])/CELL;k++)t+=heat[r*W+k];c[i]=t*part}return {...R,c}}
/** The rectangle of a code: [x,y,w,rows]. */
export const rectOf=c=>{const x=32*(c&63),y=8*(c>>6&255),w=32*((c>>14&3)+1),h=8*((c>>16&3)+1);return [x,y,w,Math.min(h,HIGH-y)]}
function pieceLoads(s,h,R){
  if(R){const N=s.x.length,l=new Float64Array(N),mx=new Float64Array(N),my=new Float64Array(N),top=new Float64Array(N),who=s.unit?.length===R.n?s.unit:s.unit=new Int16Array(R.n)
    for(let u=0;u<R.n;u++){let m=0,d=Infinity;const x=R.cx[u],y=R.cy[u],v=R.c[u];for(let i=0;i<N;i++){const a=x-s.x[i],b=y-s.y[i],q=a*a+b*b-s.w[i];if(q<d){d=q;m=i}}who[u]=m;l[m]+=v;mx[m]+=v*x;my[m]+=v*y;if(v>top[m])top[m]=v}
    return {l,mx,my,top}}
  const N=s.x.length,l=new Float64Array(N),mx=new Float64Array(N),my=new Float64Array(N),top=new Float64Array(N),who=s.unit?.length===PN?s.unit:s.unit=new Int16Array(PN)
  for(let u=0;u<PN;u++){let m=0,d=Infinity;const x=UXC[u],y=UYC[u];for(let i=0;i<N;i++){const a=x-s.x[i],b=y-s.y[i],q=a*a+b*b-s.w[i];if(q<d){d=q;m=i}}who[u]=m;l[m]+=h[u];mx[m]+=h[u]*x;my[m]+=h[u]*y;if(h[u]>top[m])top[m]=h[u]}
  return {l,mx,my,top}
}
// eight threads at most work on eight pieces at once: never faster than the dearest piece, and at the end some threads stand idle
const spell=(l,top,speed,threads=8)=>Math.max(top*threads/speed,l/speed+.3*top*threads/speed*(1-1/threads))
function loads(s,heat){const who=assign(s,s.who),l=new Float64Array(s.x.length),mx=new Float64Array(l.length),my=new Float64Array(l.length);for(let c=0;c<who.length;c++){const i=who[c],h=heat[c];l[i]+=h;mx[i]+=h*CX[c];my[i]+=h*CY[c]}return {l,mx,my}}
/** First sites: spread by heat, one after the other each where the most unserved heat lies. */
export function start(heat,n){
  const s={x:new Float64Array(n),y:new Float64Array(n),w:new Float64Array(n),who:new Int16Array(W*H)},rest=Float64Array.from(heat);let all=0;for(const h of heat)all+=h
  // recursive halving by heat gives n groups of equal heat; their middles are the sites
  const cut=(cells,from,k)=>{
    if(k===1){let x=0,y=0,w=0;for(const c of cells){x+=heat[c]*CX[c];y+=heat[c]*CY[c];w+=heat[c]}s.x[from]=x/w;s.y[from]=y/w;return}
    let a=1e9,b=-1e9,c=1e9,d=-1e9,t=0;for(const i of cells){a=Math.min(a,CX[i]);b=Math.max(b,CX[i]);c=Math.min(c,CY[i]);d=Math.max(d,CY[i]);t+=heat[i]}
    const A=b-a>d-c?CX:CY,l=cells.sort((p,q)=>A[p]-A[q]||p-q),h=k>>1;let q=0,j=0;while(j<l.length-1&&q<t*h/k)q+=heat[l[j++]]
    cut(l.slice(0,Math.max(1,j)),from,h);cut(l.slice(Math.max(1,j)),from+h,k-h)
  }
  cut([...rest.keys()],0,n);return s
}
/** Moves the borders of s towards the same time for every machine, counted in whole pieces. speed: threads x pace per machine; extra: ms a machine loses on the way.
 *  Returns {ms per machine, max, spread, ideal, steps}. Never gives a worse layout than it got. s.unit = machine of every piece. */
export function balance(s,heat,speed,o={}){
  const N=s.x.length,extra=o.extra??new Float64Array(N),R=o.rects,h=R?R.c:pieces(heat);let all=0,hands=0,lost=0,dear=0;for(const x of h){all+=x;dear=Math.max(dear,x)}for(let i=0;i<N;i++){hands+=speed[i];lost+=speed[i]*extra[i]}
  const T=(all+lost)/hands,goal=Float64Array.from(speed,(v,i)=>Math.max(.05*all/N,v*(T-extra[i])));let best=null,steps=0,idle=0
  const time=r=>{let m=0,k=Infinity;const t=Float64Array.from(r.l,(x,i)=>spell(x,r.top[i],speed[i])+extra[i]);for(const x of t){m=Math.max(m,x);k=Math.min(k,x)}return {ms:t,max:m,spread:m-k}}
  // smallest maximum first, then smallest spread
  const look=()=>{const r=pieceLoads(s,h,R),t=time(r),v=t.max+.15*t.spread;if(!best||v<best.v-1e-9){best={...t,v,x:s.x.slice(),y:s.y.slice(),w:s.w.slice()};idle=0}else idle++;return {...r,...t}}
  let now=look();const first={max:now.max,spread:now.spread}
  for(;steps<(o.steps??12)&&idle<(o.patience??8);steps++){
    const drift=o.drift??.25;for(let i=0;i<N;i++)if(now.l[i]>0){s.x[i]+=drift*(now.mx[i]/now.l[i]-s.x[i]);s.y[i]+=drift*(now.my[i]/now.l[i]-s.y[i])}
    const P=polygons(s),r=pieceLoads(s,h,R),t=time(r).ms,D=new Float64Array(N),E=Array.from({length:N},()=>[]);let mean=0;for(const x of t)mean+=x/N
    for(let i=0;i<N;i++)for(let k=0;k<P[i].length;k++){const p=P[i][k],q=P[i][(k+1)%P[i].length],b=p[2];if(b<0)continue
      const L=Math.hypot(q[0]-p[0],q[1]-p[1]),d=Math.max(8,Math.hypot(s.x[b]-s.x[i],s.y[b]-s.y[i]));let z=0;for(const f of [.17,.5,.83]){const x=p[0]+f*(q[0]-p[0]),y=p[1]+f*(q[1]-p[1]);z+=R?heat[Math.min(H-1,y/CELL|0)*W+Math.min(W-1,x/CELL|0)]*(PW*PH)/(3*CELL*CELL):h[Math.min(PY-1,y/PH|0)*PX+Math.min(PX-1,x/PW|0)]/3}
      const g=.5*L*z/(PW*PH)/(2*d);D[i]+=g;E[i].push([b,g]);D[b]+=g;E[b].push([i,g])}
    // what is missing is counted in time: a machine held up by one dear piece gives the others away
    const want=Float64Array.from(t,(x,i)=>(mean-x)*speed[i]),dw=new Float64Array(N);for(let k=0;k<40;k++)for(let i=0;i<N;i++){let b=want[i];for(const [j,g] of E[i])b+=g*dw[j];dw[i]=b/(D[i]+1e-9+1e-3*D[i])}
    let far=Infinity;for(let i=0;i<N;i++)for(const [j] of E[i]){const d2=(s.x[j]-s.x[i])**2+(s.y[j]-s.y[i])**2,z=Math.abs(dw[i]-dw[j]);if(z>0)far=Math.min(far,.5*d2/z)}
    const k=Math.min(o.pace??.7,far);let m=0;for(let i=0;i<N;i++){if(D[i]>0)s.w[i]+=k*dw[i];else s.w[i]+=2e3;m+=s.w[i]/N}for(let i=0;i<N;i++)s.w[i]-=m
    now=look()
  }
  s.x=best.x;s.y=best.y;s.w=best.w;pieceLoads(s,h,R)
  return {ms:best.ms,max:best.max,spread:best.spread,ideal:Math.max(T,Math.min(...speed.map(v=>dear*8/v))),first,steps}
}
/** How long every machine would take for this heat with the layout as it is: {ms, max, spread}. */
export function judge(s,heat,speed,R){const r=pieceLoads(s,R?R.c:pieces(heat),R),l=r.l;let m=0,k=Infinity;const ms=Float64Array.from(l,(x,i)=>spell(x,r.top[i],speed[i]));for(const x of ms){m=Math.max(m,x);k=Math.min(k,x)}return {ms,max:m,spread:m-k}}
/** Another number of machines: the dearest part is halved for every new one; for one less, the lightest part goes and its neighbours grow into its place. */
export function resize(s,heat,n){
  let N=s.x.length;const speed=()=>new Float64Array(N).fill(1),set=(x,y,w)=>{s.x=Float64Array.from(x);s.y=Float64Array.from(y);s.w=Float64Array.from(w);N=s.x.length}
  const cells=()=>{assign(s,s.who)};
  while(N<n){cells();const l=judge(s,heat,speed()).ms;let m=0;for(let i=1;i<N;i++)if(l[i]>l[m])m=i;let xx=0,yy=0,h=0;for(let c=0;c<s.who.length;c++)if(s.who[c]===m){xx+=heat[c]*(CX[c]-s.x[m])**2;yy+=heat[c]*(CY[c]-s.y[m])**2;h+=heat[c]}
    const d=.6*Math.sqrt(Math.max(xx,yy)/Math.max(h,1e-9))+4,u=xx>=yy?d:0,v=xx>=yy?0:d,x=[...s.x,s.x[m]+u],y=[...s.y,s.y[m]+v],w=[...s.w,s.w[m]];x[m]-=u;y[m]-=v;set(x,y,w)}
  while(N>n){const l=judge(s,heat,speed()).ms;let m=0;for(let i=1;i<N;i++)if(l[i]<l[m])m=i;const cut=a=>[...a].filter((_,i)=>i!==m);set(cut(s.x),cut(s.y),cut(s.w))}
  return s
}
