// surround.mjs   a WIDE COARSE PICTURE behind the sharp one: same place, moment and direction, but 75 degrees to each side instead of 44, so that the edge of a turning view is never empty.
// The machines meter the light by the direction of the camera (iris.hpp): the same direction gives the same brightness. A machine that owes nothing draws one band of it and codes it as JPEG; the
// gateway passes it to the page as it came. Two more of the same size look 120 degrees to the left and to the right of it: together they close the circle, so a turn meets nothing unknown in its first second.
// While turning the wide one is renewed about five times a second; standing or walking straight on, the time goes to the two others, the oldest first. A few machines are set apart for it.
import {coarseDraw} from './pool.mjs'
import {wideTeam,emptied,alike} from './share.mjs'
export const W=768,H=432,TAN=2.16,BANDS=8,SIDES=[0,1,-1]      // bands n: 0 to 7 the wide one, 8 to 15 left, 16 to 23 right
const ROWS=H/BANDS,OVER=2,QUALITY=90,FRESH=400,FIRST=250,EVERY=10,APART=2*Math.PI/3
const ms=()=>performance.now()
export const stats={pictures:0,orders:0,sent:0,bytes:0,lost:0,twice:0,old:0,replaced:0,joined:0,left:0,unlike:0,silent:0,bandMs:0,machineMs:0,ownMs:0}
const players=new Map()      // c -> {v: the newest sharp picture's view, at, crew: the machines set apart, sides, open: the pictures being drawn, ready: those that wait for the line}
let cfg_=()=>null,clock=null
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2],cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]],unit=a=>{const l=Math.hypot(...a)||1;return a.map(x=>x/l)}
const spin=(v,k,a)=>{const c=Math.cos(a),s=Math.sin(a),d=dot(k,v)*(1-c),x=cross(k,v);return [0,1,2].map(i=>v[i]*c+x[i]*s+k[i]*d)}
const far=(a,b)=>Math.hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2])
// The axis a turn goes round: the vertical where the horizon is held level (near: the world he is at; in a habitat it shows in how the camera itself turned), else the camera's own up.
function axisOf(s,v,near){
  const fits=n=>Math.abs(dot(n,v.right))<.03&&dot(n,v.up)>.2
  if(v.sector==null&&near?.pos){const n=unit([0,1,2].map(i=>v.pos[i]-near.pos[i]));if(Math.abs(dot(n,v.right))<.01&&dot(n,v.up)>.2)return n}
  const o=s.v;if(o!==v&&(v.mode==='habitat'||v.sector!=null)){const x=['right','up','forward'].reduce((a,k)=>{const q=cross(o[k],v[k]);return a.map((y,i)=>y+q[i])},[0,0,0]);if(Math.hypot(...x)/2>.01){let n=unit(x);if(dot(n,v.up)<0)n=n.map(y=>-y);if(fits(n))s.axis=n}}
  return s.axis&&fits(s.axis)?s.axis:v.up
}
/** Every camera a sharp picture is ordered for. Gives it back unchanged. */
export function seen(c,v,settings,near=null){
  if(!c.surround||!v?.forward)return v
  cfg_=settings;const t=ms();let s=players.get(c);if(!s)players.set(c,s={v,at:t,turned:-1e9,went:-1e9,speed:0,crew:new Map(),looked:-1e9,enough:t,most:1,axis:null,k:v.up,sides:null,from:SIDES.map(()=>-1e9),last:SIDES.map(()=>-1),open:[],ready:[]})
  if(far(s.v.forward,v.forward)>.005)s.turned=t
  // Metres a second, evened out; more than 40 m between two pictures at less than that speed twice over is a jump to another place (one unit is 1000 km).
  const way=1e6*far(s.v.pos,v.pos),gone=Math.max(20,t-s.at);let jump=false
  if(way>.02)s.went=t
  if(s.v!==v){if(way>40&&way>2*s.speed*gone/1e3){jump=true;s.speed=way/gone*1e3}else s.speed=s.speed*.6+.4*way/gone*1e3}
  s.k=axisOf(s,v,near)
  // The two others look away from one fixed direction, not from the turning one: what they show stays right while he turns. A new direction once he has turned on by 30 degrees and stopped, or is elsewhere.
  const o=s.sides,other=jump||!!o&&(o.sector!==v.sector||o.mode!==v.mode||o.place!==v.place);if(!o||far(o.forward,v.forward)>.5&&t-s.turned>250||other){s.sides={forward:v.forward,up:v.up,right:v.right,k:s.k,sector:v.sector,mode:v.mode,place:v.place};for(let k=other?0:1;k<SIDES.length;k++)s.from[k]=-1e9;if(other){s.open=[];s.ready=[]}}      // elsewhere the page knows nothing: all three at once, and what is still being drawn of the old place blocks nothing
  s.v=v;s.at=t;clock??=setInterval(look,EVERY);return v
}
function look(){
  const from=ms()
  for(const [c,s] of players){
    if(c.socket.readyState!==1){everyone(s);players.delete(c);continue}
    try{turn(c,s,ms())}catch(e){stats.faults=(stats.faults??0)+1;if(stats.faults<4)console.error('Surround:',e)}
  }
  stats.ownMs+=ms()-from
  if(!players.size){clearInterval(clock);clock=null}
}
// The machines set apart for this player's wide pictures. The planner of the pieces does not see them (share.mjs, may), so no piece ever waits behind a band; and a band is only ordered from a machine whose
// every order for pieces has come to its own end line: live's program silently drops the pieces it is still drawing when a band arrives. Few, by what the bands take: at most PART of his machines, at least one.
const PART=.07,STAY=3000,COME=1000,LOST=3000,REST=60000
function crew(s,who,t,need){
  if(t-s.looked>250||s.crew.size<Math.min(need,s.most)){
    if(t-s.looked<50)return;s.looked=t;const all=wideTeam(who,s.crew);if(!all)return;s.most=Math.max(1,Math.round(PART*all.of));const n=Math.min(s.most,need)
    for(const [m,x] of s.crew)if(m.aside!==who||m.sock.destroyed||!all.able.has(m)||!x.ready&&t-x.from>COME)leave(s,m)
    if(s.crew.size<n){for(const m of all.free){if(s.crew.size>=n)break;if(m.asideNot>t)continue;m.aside=who;s.crew.set(m,{from:t,ready:false});stats.joined++}s.enough=t}
    else if(s.crew.size===n)s.enough=t
    else if(t-s.enough>STAY){for(const [m] of s.crew)if(!m.jobs.size){leave(s,m);break}s.enough=t-STAY+500}
  }
}
function leave(s,m){if(!s.crew.delete(m))return;m.aside=undefined;stats.left++}
function everyone(s){for(const m of [...s.crew.keys()])leave(s,m)}
function turn(c,s,t){
  // A finished picture goes out as soon as nothing of a sharp one waits on the line, all its bands together: the page gives them one brightness.
  if(s.ready.length&&!c.socket.bufferedAmount){const l=s.ready.shift();c.socket.cork?.();for(const m of l){stats.sent++;stats.bytes+=m.length;c.socket.send(m,{binary:true,compress:false})}c.socket.uncork?.()}
  // A band that takes far longer than the others usually do goes to a second machine as well, whoever answers first counts; the slow one is not taken again for a minute. Else one slow machine holds up every direction.
  for(const r of s.open)for(const o of r.outs)if(!o.twice&&t-o.at>Math.max(300,2.5*(stats.bandMs||FIRST))){o.twice=true;stats.twice++;r.todo.unshift(o.row);r.all=0;o.node.asideNot=t+REST;leave(s,o.node)}
  for(const r of s.open)if(r.all&&t-r.all>2*(stats.bandMs||FIRST))close(c,s,r)      // everything is ordered and long overdue: what is there goes, a late band after it
  // Through binoculars the picture is narrow and turning is slow: the wide one is of no use there. A paused player gets no pictures at all.
  if(c.pause||t-s.at>FRESH||s.v.zoom>1.01){if(t-s.at>2000||c.pause||s.v.zoom>1.01)everyone(s);return}
  const turning=t-s.turned<400,walking=t-s.went<600,one=stats.bandMs||FIRST
  // How old a picture may get, ms: turning, the wide one comes first; else the circle. On the way the two sides are renewed after about 6 m, for the page forgets a direction after 12 m. What is due the most goes first.
  const wide=turning?200:1000,side=Math.max(350,Math.min(turning?4000:2000,walking?6000/Math.max(s.speed,.1):1e9))
  crew(s,c.p.id,t,s.from.some(x=>x<0)?BANDS*SIDES.length:Math.ceil(1.15*BANDS*(1/wide+(SIDES.length-1)/side)*one))
  for(const [m,x] of s.crew){
    if(m.aside!==c.p.id){leave(s,m);continue}      // a strip went to it: it belongs to the sharp picture again (share.mjs, ordered)
    if(!emptied(m)){x.ready=x.ready&&m.jobs.size>0;continue}
    x.ready=true;if(!alike(c.p.id,m)){stats.unlike++;continue}
    // The bands of a picture already begun first; else a new picture, for the direction that is due the most and is not being drawn.
    let r=s.open.find(r=>r.todo.length)
    if(!r){let k=-1,most=1;for(let i=0;i<SIDES.length;i++){const d=(t-s.from[i])/(i?side:wide);if(d>=most&&s.from[i]!==s.at&&!s.open.some(r=>r.k===i)){most=d;k=i}}if(k<0)break;r=begin(s,k)}
    order(c,s,r,r.todo.shift(),m,t)
  }
}
function begin(s,k){
  let v=s.v;if(k){const o=s.sides,q=x=>spin(x,o.k,SIDES[k]*APART);v={...v,forward:q(o.forward),up:q(o.up),right:q(o.right)}}
  const r={k,v,meter:s.v,todo:Array.from({length:BANDS},(_,i)=>i),out:0,outs:new Set(),done:new Set(),got:[],all:0};s.from[k]=s.at;s.open.push(r);stats.pictures++;return r
}
function close(c,s,r){
  const i=s.open.indexOf(r);if(i>=0)s.open.splice(i,1)
  const l=r.got;r.got=[];const v=r.v,now=s.v;if(!l.length||c.socket.readyState!==1||c.pause)return
  if(v.sector!==now.sector||v.mode!==now.mode||v.following!==now.following||v.place!==now.place||v.deck!==now.deck||v.frame<s.last[r.k]){stats.old++;return}
  s.last[r.k]=v.frame;s.ready.push(l);while(s.ready.length>SIDES.length){s.ready.shift();stats.replaced++}
}
function order(c,s,r,row,node,t){
  const v=r.v,y=Math.max(0,row*ROWS-OVER),rows=Math.min(H,(row+1)*ROWS+OVER)-y,m=r.meter;let over=false
  const o={row,node,at:t,twice:false};r.outs.add(o);r.out++;if(!r.todo.length)r.all=t;stats.orders++
  // Nothing for LOST ms: the band goes to another machine, this one is not taken again for a minute. It stays busy for everybody until it answers; pool.mjs closes the line of a silent one.
  const back=()=>{over=true;clearTimeout(clock_);r.outs.delete(o);r.out--;if(!o.twice&&!r.done.has(row)){r.all=0;if(s.open.includes(r))r.todo.push(row)}leave(s,node)}
  const clock_=setTimeout(()=>{node.asideNot=ms()+REST;stats.silent++;back()},LOST)
  coarseDraw(node,{...v,w:W,h:H,tanHalf:TAN,meter:{forward:m.forward,right:m.right,tanHalf:m.tanHalf,w:m.w,h:m.h},peers:v.peers??[]},{worker:node.id,view:0,y,h:rows},{...cfg_(),quality:QUALITY}).then(stat=>{
    if(over)return;clearTimeout(clock_);const from=ms();r.outs.delete(o);r.out--;stats.bandMs=stats.bandMs?.9*stats.bandMs+.1*stat.ms:stat.ms;stats.machineMs+=stat.ms
    if(r.done.has(row))return;r.done.add(row);{const i=r.todo.indexOf(row);if(i>=0){r.todo.splice(i,1);if(!r.todo.length)r.all=from}}
    const head=Buffer.from(JSON.stringify({surround:1,n:r.k*BANDS+row,frame:v.frame,t:v.t,w:W,h:H,y,rows,codec:'jpeg',mode:v.mode,sector:v.sector,deck:v.deck,following:v.following,place:v.place,pos:v.pos,forward:v.forward,up:v.up,right:v.right,tanHalf:TAN})),len=Buffer.allocUnsafe(4)
    len.writeUInt32LE(head.length);r.got.push(Buffer.concat([len,head,stat.data]));if(r.done.size===BANDS||!s.open.includes(r))close(c,s,r);stats.ownMs+=ms()-from
  },e=>{if(over)return
    // guard.mjs: this band is missing in this picture, the others go out; its machine stays
    if(e?.message==='Spot held back'){over=true;clearTimeout(clock_);r.outs.delete(o);r.out--;r.done.add(row);stats.held=(stats.held??0)+1;if(r.done.size===BANDS&&s.open.includes(r))close(c,s,r);return}
    stats.lost++;back()})
}
