// Islands of the warm deep sea for the game server: the same list and the same numbers as render/isles.hpp. Heights in metres over the sea.
// In surface.mjs, right before the last return of surfaceHeight and shoreBed: const i=raiseIsle(nx,ny,nz,sum-7790);if(i.share>0)sum=7790+i.head
import {readFileSync} from 'node:fs'
const imul=Math.imul,X=501125321,Y=1136930381,{sqrt,abs,floor,min,max,cos,sin}=Math
const hash=q=>imul(q^(q>>>15),0x27d4eb2d)/2147483648,sat=x=>max(0,min(1,x)),ease=x=>x*x*(3-2*x),smooth=(a,b,t)=>ease(sat((t-a)/(b-a))),mix=(a,b,t)=>a+(b-a)*t,share=x=>x/(1+x),sq=x=>x*x
export function part(seed,k){let q=imul(seed^imul(k,0x9e3779b9),0x85ebca6b);q^=q>>>13;q=imul(q,0xc2b2ae35);q^=q>>>16;return (q>>>8)/16777216}
const grain=(x,y,salt)=>{const i=floor(x),j=floor(y),u=ease(x-i),v=ease(y-j),p=(imul(i,X)+imul(j,Y)+salt)|0;return mix(mix(hash(p),hash((p+X)|0),u),mix(hash((p+Y)|0),hash((p+X+Y)|0),u),v)}
export function make([x,y,z,R,H,core,seed]){
  const n=1/Math.hypot(x,y,z);x*=n;y*=n;z*=n;const e=1/sqrt(x*x+z*z),ex=z*e,ez=-x*e,s={x,y,z,R,H,core,seed,east:[ex,0,ez],north:[y*ez,z*ex-x*ez,-y*ex],reach:2.2*R+2400,sink:max(3,min(11,2.5+.0013*R)),width:max(110,min(460,.075*R)),shift:min(220,.06*R),pass:60+90*part(seed,50),a:[],b:[],c:[],d:[],px:[],py:[]},T=6.2831853
  {const p=T*part(seed,51),q=T*part(seed,52),off=.30*R*(1-core)*part(seed,53);s.ox=off*cos(p);s.oy=off*sin(p);s.wx=cos(q);s.wy=sin(q)}
  for(let k=0;k<6;k++){const p=T*part(seed,k),q=T*part(seed,k+8);s.a.push(cos(p)*.5/(k+2));s.b.push(sin(p)*.5/(k+2));s.c.push(cos(q)*.5/(k+1));s.d.push(sin(q)*.5/(k+1))}
  for(let k=0;k<3;k++){const p=T*(part(seed,20+k)*.7+k)/3;s.px.push(cos(p));s.py.push(sin(p))}
  return s}
export function ground(s,u,v){
  const n=(size,k)=>grain(u/size,v/size,(imul(s.seed,2654435761)+imul(k,0x3c6ef372))|0),r=sqrt(u*u+v*v+1),c=u/r,t=v/r;let x=c,y=t,ring=0
  for(let k=0;k<5;k++){const a=x*c-y*t;y=x*t+y*c;x=a;ring+=x*s.a[k]+y*s.b[k]}
  const mu=u-s.ox,mv=v-s.oy,mr=sqrt(mu*mu+mv*mv+1),mc=mu/mr,mt=mv/mr;x=mc;y=mt;let hill=mc*s.c[0]+mt*s.d[0]
  for(let k=0;k<5;k++){const a=x*mc-y*mt;y=x*mt+y*mc;x=a;hill+=x*s.c[k+1]+y*s.d[k+1]}
  const bend=n(900,1)+.5*n(310,2)
  const e=r-(s.R*(1+.42*ring)+s.shift*bend),edge=s.R*s.core*(1+.42*hill)+.6*s.shift*(n(700,3)+.5*n(230,4)+.10*n(90,34)),d=s.core>0?edge-mr:-1e6
  const throat=s.pass*(1+1.1*sat(abs(e+.55*s.width)/(.8*s.width)));let open=0;for(let k=0;k<3;k++)if(c*s.px[k]+t*s.py[k]>0)open=max(open,smooth(throat,.15*throat,abs((c*s.py[k]-t*s.px[k])*r+70*bend)))
  const inner=max(0,-e-s.width+48*n(190,25)+17*n(55,26)),away=max(0,-d),in_=share(sq(inner/(26*s.sink))),off=share(sq(away/(20*s.sink))),quiet=share(inner/(10*s.sink))
  let h=-.8*sat(away/30)-s.sink*in_*off
  const calm=quiet*sat(away*.02)*sat(inner*.01),bar=smooth(.40,.66,grain((u*s.wx+v*s.wy+260*bend)/1150,(v*s.wx-u*s.wy+420*bend)/330,(s.seed+77)|0)+.17*n(120,23)+.08*n(37,24))*sat(quiet*3*sat(inner*.01))
  h=mix(h,.80+.5*n(90,5),bar);const shoal=h
  if(calm>0){const a=.8*u+.6*v,b=.8*v-.6*u,round=(size,k)=>{const salt=(imul(s.seed,2654435761)+imul(k,0x3c6ef372))|0;return .74*(grain(u/size,v/size,salt)+grain(a/size,b/size,(salt+77)|0))}
    h+=max(0,-1.1-h)*min(.9,sat(calm*2)*(1.3*smooth(.2,.95,round(38,6))*smooth(-.1,.55,n(260,17))+.7*smooth(.2,.9,round(15,18))*smooth(-.05,.6,n(170,19))))}
  const over=max(0,e-70);if(e>0)h=-.8-.06*e-.75*over*over/(over+60)+.5*n(26,7)*sat(e*.05)
  if(e>-90&&e<220){const comb=s.R/31,end=n(130,29),wind=(15*n(83,27)+6*n(29,28))/r,cc=c-t*wind,ct=t+c*wind,force=.25+.75*smooth(-.6,.7,c*s.wx+t*s.wy+.7*n(420,30))
    const zone=smooth(-44,14,e+34*end)*smooth(165,70,e+60*end),cut=(k,o,q)=>smooth(.25,1,1-abs(2.2*grain(cc*comb*k+o,ct*comb*k+o,(s.seed+q)|0)));h-=2.1*zone*force*sat(cut(1,31,91)+.45*cut(2.7,11,92))}
  h+=.35*sq(sat(1-sq((e+18)/26)))
  const q=(-e-.6*s.width)/(.42*s.width);h+=5.4*sq(sat(1-q*q))*smooth(-.16,.16,n(1400,8)+.45*n(420,9))
  const gate=open*smooth(-s.width-420,-s.width-20,e)*smooth(160,40,e);h=mix(h,min(h,-3-.7*s.sink),gate)
  if(d>0){const up=sat((d/max(1,edge)-.10)/.90),dome=.7*ease(up)+.3*up*(2-up),bow=.35*n(700,3),K=s.seed%2?3.1:4.3,spur=1-abs(2*grain(mc*K+bow+17,mt*K+bow+9,(s.seed+5)|0)),out=smooth(.10,.45,mr/max(1,edge)),big=s.R*s.core,r1=sq(1-abs(1.5*n(.62*big,10)+.4*bow)),r2=sq(1-abs(1.6*n(.27*big,11)))*sat(r1*1.5),r3=sq(1-abs(1.6*n(.115*big,14)))*sat(r2*1.6),r4=(1-abs(1.6*n(.05*big,15)))*sat(r3*1.6)
    const fan=3.6,wind=(34*n(170,31)+13*n(61,32))/mr,cc=mc-mt*wind,ct=mt+mc*wind,line=abs(2*grain(cc*fan+.6*bow+53,ct*fan+.6*bow+53,(s.seed+61)|0))*mr/(2*fan),vale=smooth(30+.22*d,5+.05*d,line)*smooth(.80,.45,up),mouth=1+1.6*sq(sat(1-d/45)),creek=smooth(9*mouth,3.5*mouth,line)*smooth(260,90,d)
    const land_=2.4*share(d/(25+16*n(260,33)))+.012*min(d,400)+1.45*s.H*dome*(.20+.42*r1+.22*r2+.10*r3+.045*r4+.16*(spur-.5)*out)+1.3*n(60,12)*smooth(60,200,d)+.22*n(14,13)*smooth(20,80,d),beach=max(land_-.62*vale*max(0,land_-1.6-.02*d),shoal);h=mix(beach,min(beach,-.45),creek)}
  return {h,w:smooth(500+.8*s.R+1500,500,e)}}
let all=[];const cells=new Map(),key=(x,y,z)=>`${floor(x*200)},${floor(y*200)},${floor(z*200)}`
export function loadIsles(path){all=[];cells.clear();for(const l of readFileSync(path,'utf8').split('\n')){const q=l.trim().split(/\s+/).map(Number);if(l[0]==='#'||q.length<7||!q.every(Number.isFinite))continue;const s=make(q);all.push(s)
  const m=s.reach*1e-7;for(let i=floor((s.x-m)*200);i<=floor((s.x+m)*200);i++)for(let j=floor((s.y-m)*200);j<=floor((s.y+m)*200);j++)for(let k=floor((s.z-m)*200);k<=floor((s.z+m)*200);k++){const id=`${i},${j},${k}`;(cells.get(id)??cells.set(id,[]).get(id)).push(s)}}return all}
if(process.env.PERI_ISLES)loadIsles(process.env.PERI_ISLES)
export function raiseIsle(nx,ny,nz,head){
  if(!all.length)return {head,share:0};const q=1/Math.hypot(nx,ny,nz);nx*=q;ny*=q;nz*=q;let got=0
  for(const s of cells.get(key(nx,ny,nz))??[]){const a=(nx-s.x)*1e7,b=(ny-s.y)*1e7,c=(nz-s.z)*1e7;if(a*a+b*b+c*c>=s.reach*s.reach)continue
    const g=ground(s,s.east[0]*a+s.east[2]*c,s.north[0]*a+s.north[1]*b+s.north[2]*c);if(g.w>0){head=mix(head,g.h,g.w);got=max(got,g.w)}}
  return {head,share:got}}
