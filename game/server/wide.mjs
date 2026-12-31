// A WIDE COARSE PICTURE behind the sharp one: same place, moment and direction, but 75 degrees to each side instead of 44, so that the edge
// of a turning view is never empty. The VMs meter the light by the direction of the camera: the same direction gives the same brightness.
// Two more of the same size look 120 degrees to the left and to the right of it: together they close the circle, so a turn meets nothing unknown in its first second.
// While turning the wide one is renewed about five times a second. Standing or walking straight on, the time goes to the two others.
const W=768,H=432,TAN=2.16,SIDES=[0,1,-1],APART=2*Math.PI/3,LOST=3000
const ms=()=>performance.now()
const players=new Map() // connection -> what is known of its turning, and when each direction was asked for last
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2],cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]],unit=a=>{const l=Math.hypot(...a)||1;return a.map(x=>x/l)}
const spin=(v,k,a)=>{const c=Math.cos(a),s=Math.sin(a),d=dot(k,v)*(1-c),x=cross(k,v);return [0,1,2].map(i=>v[i]*c+x[i]*s+k[i]*d)}
const far=(a,b)=>Math.hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2])
const elsewhere=(a,b)=>a.sector!==b.sector||a.mode!==b.mode||a.place!==b.place
// The axis a turn goes round: the vertical where the horizon is held level (near: the world he is at; in a habitat it shows in how the camera itself turned), else the camera's own up.
function axisOf(s,v,near){
  const fits=n=>Math.abs(dot(n,v.right))<.03&&dot(n,v.up)>.2
  if(v.sector==null&&near?.pos){const n=unit([0,1,2].map(i=>v.pos[i]-near.pos[i]));if(Math.abs(dot(n,v.right))<.01&&dot(n,v.up)>.2)return n}
  const o=s.v
  if(o!==v&&(v.mode==='habitat'||v.sector!=null)){
    const x=['right','up','forward'].reduce((a,k)=>{const q=cross(o[k],v[k]);return a.map((y,i)=>y+q[i])},[0,0,0])
    if(Math.hypot(...x)/2>.01){let n=unit(x);if(dot(n,v.up)<0)n=n.map(y=>-y);if(fits(n))s.axis=n}
  }
  return s.axis&&fits(s.axis)?s.axis:v.up
}
/** Every view of the sharp picture. */
export function look(c,v,near=null){
  const t=ms()
  let s=players.get(c)
  if(!s)players.set(c,s={v,at:t,turned:-1e9,went:-1e9,speed:0,axis:null,sides:null,asked:SIDES.map(()=>-1e9),open:new Map(),last:SIDES.map(()=>0),number:0})
  s.now=v
  const gone=t-s.at
  if(s.v!==v&&gone<50&&!elsewhere(s.v,v))return // a turn shows only over some time
  if(far(s.v.forward,v.forward)>.005)s.turned=t
  // Metres a second, evened out; more than 40 m at less than that speed twice over is a jump to another place (one unit is 1000 km).
  const way=1e6*far(s.v.pos,v.pos),pace=1e3*way/Math.max(20,gone);let jump=false
  if(way>.02)s.went=t
  if(s.v!==v){if(way>40&&pace>2*s.speed){jump=true;s.speed=pace}else s.speed=s.speed*.6+.4*pace}
  const k=axisOf(s,v,near),o=s.sides,other=jump||!!o&&elsewhere(o,v)
  // The two others look away from one fixed direction, not from the turning one: what they show stays right while he turns.
  // A new direction once he has turned on by 30 degrees and stopped, or is elsewhere: there the page knows nothing, all three at once.
  if(!o||far(o.forward,v.forward)>.5&&t-s.turned>250||other){
    s.sides={forward:v.forward,up:v.up,right:v.right,k,sector:v.sector,mode:v.mode,place:v.place}
    for(let i=other?0:1;i<SIDES.length;i++)s.asked[i]=-1e9
    if(other)s.open.clear()
  }
  s.v=v;s.at=t
}
/** The wide views that are due: [[1 to 3, view]...]. */
export function wide(c){
  const s=players.get(c),t=ms(),due=[]
  // Through binoculars the picture is narrow and turning is slow: the wide one is of no use there.
  if(!s||c.pause||s.now.zoom>1.01)return due
  const v=s.now,turning=t-s.turned<400,walking=t-s.went<600
  // How old a picture may get, ms: turning, the wide one comes first; else the circle. On the way the two sides are renewed after about 6 m, for the page forgets a direction after 12 m.
  const age=turning?200:1000,side=Math.max(350,Math.min(turning?4000:2000,walking?6000/Math.max(s.speed,.1):1e9))
  for(const [i,where] of SIDES.entries()){
    if(t-s.asked[i]<(i?side:age)||s.open.has(i+1)&&t-s.asked[i]<LOST)continue
    let w=v
    if(i){const o=s.sides,q=x=>spin(x,o.k,where*APART);w={...v,forward:q(o.forward),up:q(o.up),right:q(o.right)}}
    w={...w,number:++s.number,w:W,h:H,tanHalf:TAN,meter:{forward:v.forward,right:v.right,tanHalf:v.tanHalf,w:v.w,h:v.h},peers:v.peers??[]}
    s.asked[i]=t;s.open.set(i+1,w);due.push([i+1,w])
  }
  return due
}
/** Wide picture k is there. Of another place or mode than now it is of no use. */
wide.came=(c,k,number,data)=>{
  const s=players.get(c),v=s?.open.get(k)
  if(!v||v.number!==number)return
  s.open.delete(k)
  const n=s.now
  if(elsewhere(v,n)||v.following!==n.following||v.deck!==n.deck||c.pause||c.socket.readyState!==1||c.socket.bufferedAmount>5e5)return
  // The page takes a number once: these stand between the last sharp picture and the next.
  const frame=c.frame+(1+number%1e6)/2e6
  const head=Buffer.from(JSON.stringify({surround:1,n:8*(k-1),frame,t:v.t,w:W,h:H,y:0,rows:H,codec:'jpeg',mode:v.mode,sector:v.sector,deck:v.deck,following:v.following,place:v.place,pos:v.pos,forward:v.forward,up:v.up,right:v.right,tanHalf:TAN})),size=Buffer.allocUnsafe(4)
  size.writeUInt32LE(head.length)
  c.socket.send(Buffer.concat([size,head,data]),{binary:true,compress:false})
}
export const forget=c=>players.delete(c)
