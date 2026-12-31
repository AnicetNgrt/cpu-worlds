// Our buildings for the flight assistance of server733. Off unless PERI_CIV_NEAR names .near files, separated by `:`; PERI_CIV_WALK_BODY are the planets they stand on (numbers in `bodies`), in the same order, one number for all or separated by `:`.
// A city is read when somebody flies by hand within 50 km of it (in a thread of its own, about 1 ms per MB; until it is there, nothing stops anybody. PERI_CIV_WAIT=1, for tests: the tick waits for it) and let go after 10 minutes without anybody there.
// PERI_CIV_RANGE: how near, in km from the city's origin, a city is read and counts; one number for all or one per file, separated by `:`; 50 if not given. For cities wider than that.
// PERI_CIV_WALK_DECK=1 (one for all or one per file, `:`): these are ships. Whoever is over a deck stands with his eye 1.85 m over it, whoever is in solid matter is moved to the nearest free air, and only Space passes upwards through things.
// One line in assist.mjs, drive(), after the two approachWorld lines, so that it sees thrust and motion as they will be flown:
//     if(civGuard)target=civGuard(p,bodies,boost,target,dt)
//
// A pilot whose turn it is: look along the wanted course; remember the wall found there; take the wanted velocity nearest to the pilot's that respects every wall found so far; look again.
// So between two walls the ship slides along the edge where they meet instead of stopping. If the third look still finds something, the velocity is made shorter.
// A pilot whose turn it is not: the walls remembered from last time still count, and he may only move inside the space those looks proved free. When that runs out he gets slower.
// Work per round (all pilots once) is limited in units counted by the query, not in time, so that every server gives the same flight. About one unit is one body looked at or one step.
import {openSync,readSync,closeSync,fstatSync,readFileSync,existsSync} from 'node:fs'
import {createHash} from 'node:crypto'
import {join} from 'node:path'
import {structures,fetching,fetched} from './structures.mjs'
import {ways} from './ways.mjs'
const files=(process.env.PERI_CIV_NEAR??'').split(':').filter(Boolean),bodyOf=(process.env.PERI_CIV_WALK_BODY||'0').split(':').map(Number),WORK=Number(process.env.PERI_CIV_WORK??25000)
const NEAR=50e3,rangeOf=(process.env.PERI_CIV_RANGE||'50').split(':').map(v=>Number(v)*1000||NEAR),IDLE=6e5,WAIT=process.env.PERI_CIV_WAIT==='1',deckOf=(process.env.PERI_CIV_WALK_DECK||'0').split(':').map(v=>v==='1')
// PERI_CIV_NEAR_OF: the folders of the places that are drawn (with place.txt and craft/), in the order of PERI_CIV_NEAR, separated by `:`. FILE.of beside every file names what it was made from, a line `sha256  name` each; anything else drawn there, and the file is left out: better no wall than one nobody sees. Not set: no check.
const drawn=(process.env.PERI_CIV_NEAR_OF??'').split(':').filter(Boolean)
function same(file,i){
  if(!drawn.length)return
  if(!drawn[i])throw Error('PERI_CIV_NEAR_OF names no folder for it')
  const lines=readFileSync(file+'.of','utf8').split('\n').filter(Boolean);if(!lines.length)throw Error('empty list '+file+'.of')
  for(const l of lines){const [sum,name]=l.trim().split(/\s+/),now=createHash('sha256').update(readFileSync(join(drawn[i],name))).digest('hex');if(now!==sum)throw Error('made from another '+name+' ('+sum.slice(0,8)+', drawn: '+now.slice(0,8)+')')}
}
// ways.mjs: points of the place's own walk list, `x y z` a line, metres from the planet's middle, for whoever must be set down there, one entry a file of walls. The entry is known by the file's length and the sum of its first and last 64 KB. A file without an entry: none
// A town with a seat brings them in a file beside its walls (places/seat).
function waysOf(file){let f;try{
  if(existsSync(file+'.ways'))return readFileSync(file+'.ways','utf8').trim().split('\n').map(l=>l.split(' ').map(Number))
  f=openSync(file,'r');const n=fstatSync(f).size,E=65536,k=Math.min(E,n),b=new Uint8Array(2*k);readSync(f,b,0,k,0);readSync(f,b,k,k,n-k)
  const mark=n+'-'+createHash('sha256').update(b).digest('hex').slice(0,16),e=Object.values(ways).find(e=>e.mark===mark)
  return e?e.at.split('\n').map(l=>l.split(' ').map(Number)).filter(v=>v.length===3&&v.every(Number.isFinite)):[]
}catch{return []}finally{if(f!==undefined)closeSync(f)}}
const cities=files.map((file,i)=>{try{                                    // only the head of the file: where the city stands
  const b=new Uint8Array(48),f=openSync(file,'r');try{readSync(f,b,0,48,0)}finally{closeSync(f)}
  if(!['CIVNEAR1','CIVNEAR2'].includes(String.fromCharCode(...b.subarray(0,8))))throw Error('not a city file: '+file)
  same(file,i)
  return {file,body:bodyOf[i]??bodyOf[0],range:rangeOf[i]??rangeOf[0],deck:deckOf[i]??deckOf[0],origin:[...new Float64Array(b.buffer.slice(24,48))],city:null,used:0,ways:waysOf(file)}
}catch(e){console.error('civ-course: '+file+' left out: '+e.message);return null}}).filter(Boolean)       // a missing file must not stop the server
// PERI_CIV_EARLY=1: every file is read when the server starts, in its own thread, and stays: whoever arrives finds the walls there, and no step ever waits for them.
const EARLY=process.env.PERI_CIV_EARLY==='1'
export const NEIGHBOURS=true
if(EARLY&&!WAIT)for(const c of cities){
  try{c.job=fetching(c.file)}catch(e){c.bad=true;console.error('no walls from '+c.file+': '+e.message);continue}
  const look=setInterval(()=>{if(c.city||c.bad){clearInterval(look);return}
    try{if(c.job&&fetched(c.job)){c.city=structures(c.job);c.job=null;clearInterval(look)}}catch(e){c.bad=true;c.job=null;clearInterval(look);console.error('no walls from '+c.file+': '+e.message)}},50);look.unref()
}
if(cities.length&&!EARLY)setInterval(()=>{const t=Date.now();for(const c of cities)if(c.city&&t-c.used>IDLE)c.city=null},6e4).unref()
export const civCities=()=>cities.map(c=>({file:c.file,body:c.body,origin:c.origin,bytes:c.city?.bytes??0}))
// The city that matters for somebody at `at` (metres from the middle of planet `body`), read in if need be; null: none within its range. Where two overlap, the one whose range is used up least
export function civAt(body,at){
  let best=null,least=1;for(const c of cities)if(c.body===body){const d=size([at[0]-c.origin[0],at[1]-c.origin[1],at[2]-c.origin[2]])/c.range;if(d<least){least=d;best=c}}
  if(!best)return null
  const main=wallsOf(best);if(!NEIGHBOURS)return main
  let more=null;for(const c of cities)if(c!==best&&c.body===body&&size([at[0]-c.origin[0],at[1]-c.origin[1],at[2]-c.origin[2]])<c.range){const w=wallsOf(c);if(w&&size([at[0]-w.middle[0],at[1]-w.middle[1],at[2]-w.middle[2]])<w.radius+BESIDE)(more??=[]).push(w)}
  return more?joined(main?[main,...more]:more):main
}
// Contacts include places that touch or lie in one another. Who is within BESIDE metres of a second place meets the walls of both: the nearest surface of all counts.
const BESIDE=1500,unions=new Map
function joined(list){
  if(list.length===1)return list[0]
  const key=list.map(c=>c.key??=++joined.last).join();let u=unions.get(key);if(u)return u
  const least=(p,q)=>!p?q:!q||p.gap<=q.gap?p:q,first=(p,q)=>!p?q:!q||p.distance<=q.distance?p:q
  u={deck:list.some(c=>c.deck),bytes:list.reduce((n,c)=>n+c.bytes,0),origin:list[0].origin,middle:list[0].middle,radius:Math.max(...list.map(c=>size([0,1,2].map(i=>c.middle[i]-list[0].middle[i]))+c.radius)),
    nearest(p,reach){let best=null;for(const c of list)best=least(best,c.nearest(p,reach));return best},
    course(at,shape){const all=list.map(c=>c.course(at,shape));return {movers:null,work:0,
      predict(dir,horizon,wanted){let best=null;this.work=0;all.forEach((c,i)=>{c.movers=i?null:this.movers;best=first(best,c.predict(dir,horizon,wanted));this.work+=c.work});return best},
      clearance(reach){return Math.min(...all.map(c=>c.clearance(reach)))}}}}
  unions.set(key,u);return u
}
joined.last=0
// The walls of one place, read in if need be; null: not there yet
function wallsOf(best){
  best.used=Date.now()
  if(!best.city&&!best.bad)try{
    if(WAIT)best.city=structures(best.file)
    else{best.job??=fetching(best.file);if(fetched(best.job)){best.city=structures(best.job);best.job=null}}
  }catch(e){best.bad=true;best.job=null;console.error('no walls from '+best.file+': '+e.message)}       // a broken file must not stop the server
  if(best.city)best.city.deck=best.deck
  return best.city
}
// For the speed limit: `at` metres from the middle of planet `body`. The nearest surface {gap, normal} within `reach`, and the way free along the unit vector `dir`, at most `far`; null: no surface there, or no city of ours read in
export const civGap=(at,body,reach)=>{const h=civAt(body,at)?.nearest(at,reach);return h?{gap:h.gap,normal:h.normal}:null}
export const civWay=(at,body,dir,far)=>civAt(body,at)?.course(at,{hull:[[0,0,0,.65]],margin:.2}).predict(dir,far,1)?.distance??null
const FOOT={hull:[[0,0,0,.65]],margin:.2},SHIP={hull:[[0,0,0,2]],margin:1}
// Close over the ground the land of the server carries the ship (eye at 1.85 m), and a ball of 2 m would lie in its own paving and see nothing but that.
// So near the ground the hull is raised just clear of it: as wide against walls as before. steep: up part of the ground's normal, 1 = level.
const REST=.12,LOW=4                                                    // under 4 m over the ground the pilot is somebody in a suit, not a ship: lanes of 2 m let him through
export function civRaised(hull,agl,at,steep=1){
  if(!(agl<LOW))return hull
  const l=Math.sqrt(at[0]*at[0]+at[1]*at[1]+at[2]*at[2]),u=[at[0]/l,at[1]/l,at[2]/l];let low=0
  for(const b of hull)low=Math.max(low,b[3]/steep-b[0]*u[0]-b[1]*u[1]-b[2]*u[2])
  const lift=low+REST-agl;return lift>0?hull.map(b=>[b[0]+u[0]*lift,b[1]+u[1]*lift,b[2]+u[2]*lift,b[3]]):hull
}
// The ship takes only the room there is: 2 m and 1 m to spare in the open, down to a person of .65 m between walls. So nobody is ever caught because his hull is larger than the lane he is in.
const fits=[];for(let i=0;i<=54;i++){const r=.65+i*.025;fits.push(r)}
function fit(city,at){
  const g=city.nearest(at,3.1)?.gap??3.1,r=fits[Math.max(0,Math.min(54,Math.floor((g-.85)/.025)))]
  return {hull:[[0,0,0,r]],margin:Math.max(.2,Math.min(1,g-r))}
}
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2],size=a=>Math.sqrt(dot(a,a))
let movers=()=>null
export function civMovers(f){movers=f}                                // f(p) -> [{id,at,velocity,r}] near this pilot, metres from the planet's middle

// The velocity nearest to v with n.v >= -most for every wall (metres and seconds). Dykstra's projection; a few walls, no query.
function within(v,walls,most){
  if(!walls.length)return v
  let x=[...v];const left=walls.map(()=>0)
  for(let turn=0;turn<24;turn++){let moved=0
    for(let i=0;i<walls.length;i++){const n=walls[i].n,was=left[i],need=Math.max(0,-most(walls[i])-(dot(x,n)-was)),add=need-was;left[i]=need;if(add){x[0]+=n[0]*add;x[1]+=n[1]*add;x[2]+=n[2]*add;moved=Math.max(moved,Math.abs(add))}}
    if(moved<1e-4)break}
  return x
}
// PERI_CIV_GUIDE=1: a ship on its way to a wall is led past it, if a small turn is enough. Only the course is bent, by at most 20 degrees and never at once; speed, view and controls stay the pilot's.
// Not on foot, not under 12 m/s, not near the ground, not with the assistance off, and not when no small turn opens the way: whoever wants to go to that wall gets there.
const GUIDE=process.env.PERI_CIV_GUIDE==='1',LEAN=[Math.tan(8*Math.PI/180),Math.tan(20*Math.PI/180)]
const lean=(d,s)=>{const v=[d[0]+s[0],d[1]+s[1],d[2]+s[2]],l=size(v);return [v[0]/l,v[1]/l,v[2]/l]}
// the turn that is wanted now, as a sideways vector (length = tangent of the angle), and what the search cost
function search(q,d,l,at,last,cost){
  const reach=Math.min(1500,4*l),h=q.predict(d,reach,l);cost(q.work);if(!h)return null
  const way=h.distance;if(way<.4*l)return last                          // too late to turn: the brake has it
  const up=size(at),u=[at[0]/up,at[1]/up,at[2]/up],flat=k=>{const e=dot(k,d),v=[k[0]-e*d[0],k[1]-e*d[1],k[2]-e*d[2]],s=size(v);return s>.05?[v[0]/s,v[1]/s,v[2]/s]:null}
  const side=flat(h.normal),right=flat([u[1]*d[2]-u[2]*d[1],u[2]*d[0]-u[0]*d[2],u[0]*d[1]-u[1]*d[0]]),above=flat(u),was=last&&flat(last),ways=[]
  for(const s of [was,side,right,right&&[-right[0],-right[1],-right[2]],above])if(s&&!ways.some(w=>dot(w,s)>.94))ways.push(s)      // the side already taken first: no swaying
  for(const k of LEAN)for(const s of ways){const t=[s[0]*k,s[1]*k,s[2]*k],g=q.predict(lean(d,t),reach,l);cost(q.work);if(!g||g.distance>1.6*way&&g.distance>1.5*l)return t}
  return null
}
// Metres from the eye down to the next drawn floor, up to 40; Infinity: none there
const SOLE={hull:[[0,0,0,.3]],margin:0}
export function civOver(body,at){
  const city=civAt(body,at);if(!city)return Infinity
  const l=Math.hypot(at[0],at[1],at[2]),u=[-at[0]/l,-at[1]/l,-at[2]/l],h=city.course(at,SOLE).predict(u,40,1)
  return h&&h.distance<40&&-(h.normal[0]*u[0]+h.normal[1]*u[1]+h.normal[2]*u[2])>.5?h.distance+.3:Infinity
}
// Ships only. Over a deck: the velocity that brings the eye to 1.85 m over it and never lower, as long as there is head room. In solid matter: straight to the nearest free air.
const EYE=1.85,THIN={hull:[[0,0,0,.05]],margin:0},AROUND=[];for(let x=-1;x<2;x++)for(let y=-1;y<2;y++)for(let z=-1;z<2;z++)if(x||y||z){const l=Math.hypot(x,y,z);AROUND.push([x/l,y/l,z/l])}
function outOf(city,at,u){                                              // the nearest of 26 directions, rings growing by half; up first where two are equal
  const ways=AROUND.slice().sort((a,b)=>dot(b,u)-dot(a,u))
  for(let d=.7;d<400;d*=1.5)for(const w of [u,...ways]){const q=[at[0]+w[0]*d,at[1]+w[1]*d,at[2]+w[2]*d];spent+=10;if((city.nearest(q,.9)?.gap??1)>.75)return q}
  return null
}
// PERI_CIV_OUT_THROUGH=1: whoever is moved out of solid matter goes all the way to the free place. Before, the hull guard stopped him in the first gap he
// passed, a window niche behind its glass, and nothing led out of there. And whoever holds Space without getting 2.5 m away, where no way out on foot is found, is moved to the nearest free place with open sky (60 m) over it: a room behind the window would only be the next pocket.
const through=process.env.PERI_CIV_OUT_THROUGH==='1'
export const civMovedOut=p=>through&&!ghosts.has(p)&&!!mind.get(p)?.out
// Is there a way out on foot? He is not moved before somebody has tried it: ghosts nobody sees or meets start where he stands and walk and jump about by the same rules as every pilot (flight.mjs), up to 16 steps of theirs, half a millisecond at most, in each step of his. Where two led ghosts got stuck the way is searched anew without that spot.
// One gets 12 m away, or 3 m and has open sky (60 m) over him: there is a way, and he stays. None does: shut in. The verdict counts as long as he stays within 6 m (the way back leads him about in there) and has no open sky over him, also when he lets go of Space in between.
const GH=16,GS=30,GN=8,GT=1/30,SHARE=.5,ghosts=new WeakSet();let away={round:[],now:0,spent:0},turnOf=null,asked=0
const CELL=.4,cross3=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]],unitOf=v=>{const l=size(v)||1;return [v[0]/l,v[1]/l,v[2]/l]}
// The room round him as cells of GRID metres, joined where a point 2.5 cm thick passes between the walls and over the ground; the short ways that lead away from him first
const GRID=.25,MOST=20000,LED=12,POINT={hull:[[0,0,0,.025]],margin:0},WAYS=[[1,0,0],[-1,0,0],[0,1,0],[0,-1,0],[0,0,1],[0,0,-1],[1,1,0],[1,-1,0],[-1,1,0],[-1,-1,0]]
function flood(t){const e=unitOf(cross3(t.u,Math.abs(t.u[2])<.9?[0,0,1]:[1,0,0])),n=cross3(t.u,e);return {e,n,dirs:WAYS.map(([x,y,z])=>{const v=[0,1,2].map(i=>x*e[i]+y*n[i]+z*t.u[i]),l=size(v);return {step:[x,y,z],w:v.map(q=>q/l),l:l*(t.grid??GRID)}}),list:[{at:t.at,k:[0,0,0],from:-1,len:0}],seen:new Set(['0,0,0']),turns:[[0]]}}
// the next cell: short way so far, far from the start; bins of 25 cm, first in, first out
const take=f=>{for(let b=0;b<f.turns.length;b++){const q=f.turns[b];if(q&&q.length>(q.done??=0))return q[q.done++]}return -1}
const give=(f,k,len,d)=>{const b=Math.max(0,Math.round((len*.6-d+12.5)/.25));(f.turns[b]??=[]).push(k)}
function spread(t,height){const f=t.flood,me=f.list.length>MOST?-1:take(f),q=f.list[me];if(!q){f.path=null;f.full=f.list.length>MOST;return}
  const d=size([q.at[0]-t.at[0],q.at[1]-t.at[1],q.at[2]-t.at[2]]),c=civAt(t.body,q.at)?.course(q.at,t.ball??POINT);if(!c){f.path=[t.at,q.at];return}
  if(d>12||d>3&&!c.predict(t.u,60,1)){const w=[];for(let k=me;k>=0;k=f.list[k].from)w.push(f.list[k].at);f.path=w.reverse();return}
  for(const o of f.dirs){const k=[q.k[0]+o.step[0],q.k[1]+o.step[1],q.k[2]+o.step[2]],id=k.join();if(f.seen.has(id))continue
    const h=c.predict(o.w,o.l,1);if(h&&h.distance<o.l)continue
    const at=[q.at[0]+o.w[0]*o.l,q.at[1]+o.w[1]*o.l,q.at[2]+o.w[2]*o.l];if(height(at)<.3||t.bans?.some(b=>size([at[0]-b[0],at[1]-b[1],at[2]-b[2]])<.3))continue
    f.seen.add(id);const len=q.len+o.l;give(f,f.list.length,len,size([at[0]-t.at[0],at[1]-t.at[1],at[2]-t.at[2]]));f.list.push({at,k,from:me,len})}
}
function follow(t,make,step,c){
  if(!t.f){t.f=make(t.at,t.u);ghosts.add(t.f);t.m=0;t.w=0}
  const g=t.f,path=t.flood.path,at=[(g.pos[0]-c[0])*1e6,(g.pos[1]-c[1])*1e6,(g.pos[2]-c[2])*1e6],u=unitOf(at),way=a=>[a[0]-at[0],a[1]-at[1],a[2]-at[2]],end=()=>{mind.delete(g);t.f=null;t.led=(t.led??0)+1;if(t.led%2===0){const b=path[Math.min(t.w+1,path.length-1)];if(size([b[0]-t.at[0],b[1]-t.at[1],b[2]-t.at[2]])<.31)t.led=LED;else{(t.bans??=[]).push(b);t.before=t.flood;t.flood=flood(t)}}}
  if(t.m%3===0){
    const d=size(way(t.at));let free=d>12;const q=civAt(t.body,at)?.course(at,POINT);if(!free&&d>3)free=!!q&&!q.predict(u,60,1);if(free){t.shut=false;return}
    if(!q){t.shut=false;return}
    const far=1+(t.led??0)%2*3;for(let k=Math.min(path.length-1,t.w+far);k>t.w;k--){const v=way(path[k]),l=size(v);if(l<.05||!(q.predict([v[0]/l,v[1]/l,v[2]/l],l,1)?.distance<l)){t.w=k;break}}
    const v=way(path[t.w]),r=dot(v,u),h=[v[0]-r*u[0],v[1]-r*u[1],v[2]-r*u[2]],l=size(h),speed=1e6*size(g.velocity),keys=[]
    if(l>.03){const f=[h[0]/l,h[1]/l,h[2]/l];g.forward=f;g.up=u;g.right=cross3(u,f);if(speed<Math.max(.6,l*5))keys.push('KeyW')}
    if(r>.12)keys.push('Space');else if(r<-.25)keys.push('KeyC');g.keys=new Set(keys)}
  step(g,GT);t.steps++;if(++t.m>=12/GT)end()
}
export function civTrials(p,bodies,make,step,others,height){                           // after his own step; make(at,u) -> a ghost there, step(ghost,dt)
  rules.set(p,{make,step})
  const t=through?mind.get(p)?.trial:null;if(t?.shut){const m=mind.get(p),c=bodies[t.body].pos;m.height=height;m.crowd=others.filter(q=>q!==p&&q.near===t.body).map(q=>[(q.pos[0]-c[0])*1e6,(q.pos[1]-c[1])*1e6,(q.pos[2]-c[2])*1e6])}if(!t||t.shut!==null)return
  if(turnOf!==t){if(turnOf&&turnOf.shut===null&&asked++<2*others.length+4)return;turnOf=t}asked=0;t.ran=1   // one trial at a time on the whole server
  const began=performance.now(),mine={round,now,spent},load={...civLoad};({round,now,spent}=away);const c=bodies[t.body].pos,luck=()=>(t.seed=(t.seed*16807)%2147483647)/2147483647
  try{for(let i=0;i<GH&&t.shut===null&&(i===0||performance.now()-began<SHARE);i++){
    if(!t.flood)t.flood=flood(t)
    if(t.flood.path===undefined){spread(t,height);if(t.flood.path===null&&t.before){t.flood=t.before;t.led=LED}continue}                 // 1. where could a point go from here? 2. his ghosts follow the way found, by his own rules; 3. ghosts that try about
    if(t.flood.path&&(t.led??0)<LED){follow(t,make,step,c);continue}
    if(!t.g){t.g=make(t.at,t.u);ghosts.add(t.g);t.n=0;t.count++}
    const g=t.g,at=[(g.pos[0]-c[0])*1e6,(g.pos[1]-c[1])*1e6,(g.pos[2]-c[2])*1e6],l=size(at),u=[at[0]/l,at[1]/l,at[2]/l]
    if(t.n%Math.round(1/GT)===0){                                       // every second: note the place, then go on from the place tried least often, in a direction not tried there yet
      const d=size([at[0]-t.at[0],at[1]-t.at[1],at[2]-t.at[2]]);let free=d>12
      if(!free&&d>3){const q=civAt(t.body,at)?.course(at,THIN);free=!!q&&!q.predict(u,60,1)}
      if(free){t.shut=false;break}
      const key=at.map((v,i)=>Math.round((v-t.at[i])/CELL)).join();t.cells??=new Map();if(!t.cells.has(key))t.cells.set(key,{at,u,d,n:0})
      if(t.count%2===1){                                                     // every other ghost simply walks on, as a player does who tries everything
        const r=[luck()-.5,luck()-.5,luck()-.5],k=dot(r,u),f=unitOf([r[0]-k*u[0],r[1]-k*u[1],r[2]-k*u[2]]);g.forward=f;g.up=u;g.right=cross3(u,f)
        g.keys=new Set(luck()<.35?(luck()<.5?['KeyW','Space']:['Space']):['KeyW'])
      }else{
      let b=null;for(const q of t.cells.values())if(!b||q.n<b.n||q.n===b.n&&q.d>b.d)b=q
      const k=b.n++,a=2.39996*k+(t.turn??=luck()*6.283),e=unitOf(cross3(b.u,Math.abs(b.u[2])<.9?[0,0,1]:[1,0,0])),h=cross3(b.u,e),f=e.map((v,i)=>v*Math.cos(a)+h[i]*Math.sin(a))
      mind.delete(g);const w=t.g=make(b.at,b.u);ghosts.add(w);w.forward=f;w.up=b.u;w.right=cross3(b.u,f)
      const z=luck();w.keys=new Set(z<.35?['KeyW','Space']:z<.45?['Space']:['KeyW'])}}
    step(t.g,GT);t.steps++
    if(++t.n>=GS/GT){mind.delete(t.g);t.g=null;if(t.count>=(t.flood.path===null&&!t.flood.full?2:GN))t.shut=true}
  }}finally{away={round,now,spent};({round,now,spent}=mine);Object.assign(civLoad,load)}
}
// The nearest open place to stand: ground or a floor under his feet and round them, nothing within .55 m of his head, open sky over him, nobody within 2.5 m. One ring of 74 directions a step,
// so that no single step pays for the whole search. 0: go on in the next step; null: nothing within 400 m
const RAYS=[];for(let x=-2;x<3;x++)for(let y=-2;y<3;y++)for(let z=-2;z<3;z++)if(x||y||z){const l=Math.hypot(x,y,z),w=[x/l,y/l,z/l];if(!RAYS.some(v=>dot(v,w)>.999))RAYS.push(w)}
function standing(city,m,q,u){                                            // his eye place on the floor below q, or null
  const c=city.course(q,THIN),down=c.predict([-u[0],-u[1],-u[2]],60,1);spent+=c.work
  const soil=m.height?.(q)??Infinity,f=Math.min(soil,down?down.distance+.05:Infinity);if(!(f>.05&&f<60)||down&&down.distance+.05<=soil&&dot(down.normal,u)<.7)return null
  return {f,at:[q[0]-u[0]*(f-EYE-.01),q[1]-u[1]*(f-EYE-.01),q[2]-u[2]*(f-EYE-.01)]}
}
function openSky(city,m,at,u){
  const d=m.ring=(m.ring??.56)*1.25;if(d>400||m.best&&d>m.best.d){const b=m.best;m.ring=null;m.best=null;return b?b.at:null}
  const e=unitOf(cross3(u,Math.abs(u[2])<.9?[0,0,1]:[1,0,0])),n=cross3(u,e)
  for(const w of RAYS){const s=standing(city,m,[at[0]+w[0]*d,at[1]+w[1]*d,at[2]+w[2]*d],u);if(!s)continue
    const a=s.at,far=size([a[0]-at[0],a[1]-at[1],a[2]-at[2]]);if(far<.6||m.best&&far>=m.best.d||(city.nearest(a,.55)?.gap??1)<.54)continue
    if(m.crowd?.some(q=>size([q[0]-a[0],q[1]-a[1],q[2]-a[2]])<2.5))continue
    const c=city.course(a,THIN),h=c.predict(u,60,1);spent+=c.work;if(h&&h.distance<60)continue
    if([[.4,0],[-.4,0],[0,.4],[0,-.4]].some(([x,y])=>{const g=standing(city,m,[a[0]+e[0]*x+n[0]*y,a[1]+e[1]*x+n[1]*y,a[2]+e[2]*x+n[2]*y],u);return !g||g.f>EYE+.8}))continue
    m.best={d:far,at:a}}
  return 0
}
// PERI_CIV_JOIN=1: a saved player comes back into a place whose solid parts may have changed. Before the first picture and without any key: whoever is inside something, is shut in so
// that not even a point 5 cm wide gets out, or walked and has no floor within 2.45 m any more, is set to the nearest open place to stand. Everybody else stays exactly where he was.
const joins=true      // always: nobody may be left inside something new
export function civFault(body,at,height,walker,most=60){                    // null, 'inside', 'shut in' or 'no floor'
  const city=civAt(body,at);if(!city)return null
  const u=unitOf(at),near=city.nearest(at,.7);if(near&&near.gap<.02&&size(near.normal)<.5)return 'inside'
  const c=city.course(at,THIN)
  if(near&&c.predict(u,60,1)){const t={at,u,body},t0=performance.now();t.flood=flood(t);while(t.flood.path===undefined&&performance.now()-t0<most)spread(t,height);if(t.flood.path===null&&!t.flood.full)return 'shut in'}
  if(walker&&!(height(at)<2.45)&&!c.predict([-u[0],-u[1],-u[2]],2.45,1)&&c.predict([-u[0],-u[1],-u[2]],400,1))return 'no floor'
  return null
}
// The nearest place to stand on his own level: at most 3 m up, metres up or down count four times, so never the roof next door. Room for the head, nobody within 2.5 m, a way out (open sky, or a point gets out),
// and in two directions at least he can walk 3 m on without a step over half a metre: not on a crate, a wall or a small roof. null: nothing within 60 m, he stays where he is.
function sameLevel(city,body,m,at,u){
  const e=unitOf(cross3(u,Math.abs(u[2])<.9?[0,0,1]:[1,0,0])),n=cross3(u,e),dirs=[0,1,2,3,4,5,6,7].map(k=>{const x=Math.cos(k*Math.PI/4),y=Math.sin(k*Math.PI/4);return [0,1,2].map(i=>x*e[i]+y*n[i])});let best=null
  for(let d=.4;d<60&&(!best||d<best.d);d*=1.18)for(const w of [...RAYS,...dirs]){const s=standing(city,m,[at[0]+w[0]*d,at[1]+w[1]*d,at[2]+w[2]*d],u);if(!s)continue
    const a=s.at,v=[a[0]-at[0],a[1]-at[1],a[2]-at[2]],up=dot(v,u),flat=Math.sqrt(Math.max(0,dot(v,v)-up*up)),far=flat+4*Math.abs(up);if(up>3||flat>60||best&&far>=best.d||(city.nearest(a,.55)?.gap??1)<.5)continue
    if(m.crowd?.some(q=>size([q[0]-a[0],q[1]-a[1],q[2]-a[2]])<2.5))continue
    const c=city.course(a,THIN);let ways=0;for(const g of dirs){if(ways>1)break;const h=c.predict(g,3,1);if(h&&h.distance<3)continue;if([1,2,3].every(k=>{const t=standing(city,m,[a[0]+g[0]*k,a[1]+g[1]*k,a[2]+g[2]*k],u);return t&&Math.abs(t.f-EYE)<.5}))ways++}
    if(ways<2)continue
    if(c.predict(u,60,1)){const t={at:a,u,body},t0=performance.now();t.flood=flood(t);while(t.flood.path===undefined&&performance.now()-t0<20)spread(t,m.height);if(!t.flood.path)continue}
    best={d:far,at:a}}
  return best?.at??null
}
// Nobody stays inside a wall: where his own level has no room within 60 m, the nearest open floor or ground within 400 m takes him; without one the nearest clear air with open sky, where he floats as
// everybody does. PERI_CIV_JOIN_NEAR=1: only the 60 m, as before.
const joinFar=process.env.PERI_CIV_JOIN_NEAR!=='1'
function farther(...a){const g=fartherOn(...a);let r;do r=g.next();while(!r.done);return r.value}
function* fartherOn(city,m,at,u){
  const f={...m,ring:null,best:null};let q=0;for(let i=0;i<40&&q===0;i++){q=openSky(city,f,at,u);yield 'far ring'}if(q)return q
  for(let d=.8;d<1500;d*=1.15)for(const w of RAYS){yield 'far air';const a=[at[0]+w[0]*d,at[1]+w[1]*d,at[2]+w[2]*d]
    if((city.nearest(a,1)?.gap??1)<.9||(m.height?.(a)??Infinity)<2||m.crowd.some(q=>size([q[0]-a[0],q[1]-a[1],q[2]-a[2]])<2.5)||city.course(a,THIN).predict(unitOf(a),60,1))continue
    return a}
  return null
}
export function civJoin(p,bodies,height,others){
  if(!joins||p.mode!=='manual'||p.plan||p.ride||p.passenger||p.platform||p.outer||!bodies[p.near])return null
  const c=bodies[p.near].pos,at=[0,1,2].map(i=>(p.pos[i]-c[i])*1e6),city=civAt(p.near,at);if(!city)return null
  const why=civFault(p.near,at,height,p.civFloor===true||Math.floor(p.outfit?.[0])===2);if(!why)return null
  const m={height,crowd:others.filter(q=>q!==p&&q.near===p.near).map(q=>[0,1,2].map(i=>(q.pos[i]-c[i])*1e6))},u=unitOf(at),under=why==='no floor'?standing(city,m,at,u)?.at:null,q=under&&!civFault(p.near,under,height,false)&&!m.crowd.some(o=>size([o[0]-under[0],o[1]-under[1],o[2]-under[2]])<2.5)?under:sameLevel(city,p.near,m,under??at,u)??(joinFar&&why!=='no floor'?farther(city,m,at,u):null);if(!q)return null
  p.pos=[0,1,2].map(i=>c[i]+q[i]*1e-6);p.velocity=[0,0,0];p.speed=0
  return {why,far:size([q[0]-at[0],q[1]-at[1],q[2]-at[2]])}
}
// WHERE THE SERVER SETS SOMEBODY DOWN there must be room for his own ball and a way out for it. One rule for log-in, saved places, landing and every exit, asked once each time he begins to steer by hand and is at rest.
// Whoever sits, rides, is carried or flies is never asked and never moved. At most civPlaces.share of the main thread's time goes into it, one question at a time on the whole server, 1.5 ms at most in one go.
const ROOM=.65,BODY={hull:[[0,0,0,.645]],margin:0},NEARBY=6,STEPS=8000,BRAKE=60,PATIENCE=4500,PUSHED=2000,SOON=2000,LAST=5000,downs=new WeakMap()
export const civPlaces={share:.01,rush:.04,stuck:.03,brakes:0,steps:0,waits:[],asked:0,fine:0,riding:0,late:0,soon:{},after:0,again:0,where:'',slow:[],moved:{},left:{},far:0,most:0,over:0,ms:0,calls:0,held:0,pushed:0,pushedFree:0,stuckTried:0,stuckLeft:0,stuckMoved:0,stuckMs:[],stuckSteps:0,stuckS:[],known:[],took:[],list:[]}
const note=(l,v)=>{l.push(v);if(l.length>500)l.shift()}
// answers found for a spot (25 cm), for the next one who is set down there
const found=new Map(),spotOf=(body,at)=>body+':'+at.map(x=>Math.round(x*4)).join()
civPlaces.forget=()=>found.clear()      // only the tests ask for it
const keep=(id,to,from)=>{if(found.size>=500)found.delete(found.keys().next().value);found.set(id,{to,from})}
const sees=(city,a,b)=>{const v=between(b,a),l=size(v);if(l<.002)return true;const h=city.course(a,POINT).predict(v.map(x=>x/l),l,1);return !(h&&h.distance<l)}
// where the others are at this moment, and the places just promised to somebody who has not taken his step yet
const promised=new Set(),crowdOf=(p,others,c)=>{const l=others.filter(q=>q!==p&&q.near===p.near).map(q=>[0,1,2].map(i=>(q.pos[i]-c[i])*1e6)),t=performance.now(),me=downs.get(p);for(const s of promised)if(t-s.seen>60000){drop(s);s.by=false}else if(s!==me&&s.near===p.near&&s.job?.answer?.at&&typeof s.job.answer==='object'&&t-s.seen<2000)l.push(s.job.answer.at);return l}
const between=(a,b)=>[a[0]-b[0],a[1]-b[1],a[2]-b[2]],tally=(o,k)=>{o[k]=(o[k]??0)+1}
// a way out for the ball of t (radius t.r, or his own), 12 m away or 3 m and open sky over it. First in steps of 1 m: a way found is a proof at every step, and 200 cubic metres for the middle of his ball are no trap. Then in steps of .5 m, where every cell
// that is too close to a wall is moved to the middle between the walls round it, half a metre at most: so a door as narrow as his ball is found wherever it lies between the steps and however it is turned. Only a search that has looked at every cell says no
const MANY=2600
// the middle between the walls near q: the ball of radius r is pushed off the nearest face until nothing touches it, less each time, for it may lie between two
function centred(city,q,r){let at=q;for(let k=0,e=.008;k<16;k++,e*=.6){const n=city.nearest(at,r+.02);if(!n||n.gap>=r-.0005)return at;if(size(n.normal)<.5)return null
    const d=r+e-n.gap;at=at.map((x,i)=>x+n.normal[i]*d);if(size(between(at,q))>.5)return null}
  return null}
const clear=(city,a,b,ball)=>{const v=between(b,a),l=size(v);if(l<.002)return true;const h=city.course(a,ball).predict(v.map(x=>x/l),l,1);return !(h&&h.distance<l)}
// from a to b as he would push himself through: 10 cm at a time towards b, off whatever he touches; each of these steps is free for the ball
function* slides(city,a,b,r,ball){let at=a,left=size(between(b,a));for(let k=0,slow=0;k<40;k++){yield 'slide';const v=between(b,at),l=size(v);if(l<.03)return true
    const s=Math.min(.1,l),q=centred(city,at.map((x,i)=>x+v[i]/l*s),r);if(!q||!clear(city,at,q,ball))return false;at=q;const d=size(between(b,at));if(d>left-.01){if(++slow>6)return false}else{slow=0;left=d}}
  return false}
const wayTo=(f,k)=>{const w=[];for(let i=k;i>=0&&w.length<200;i=f.list[i].from)w.push(f.list[i].at);return w.reverse()}
function* leads(t,height){
  const r=t.r??ROOM,ball=t.r?{hull:[[0,0,0,r-.005]],margin:0}:BODY
  for(const grid of [1,r<.3?.25:.5]){t.grid=grid;const f=t.flood=flood(t),wide=grid<1;let k
    while((k=take(f))>=0){const q=f.list[k];yield 'way';if(k&&height(q.at)<.3)continue
      const d=size(between(q.at,t.at)),c=t.city.course(q.at,ball);if(d>12||d>3&&!c.predict(t.u,60,1)){t.way=wayTo(f,k);return true}
      if(f.list.length>(wide?MANY:200)){t.way=wayTo(f,k);return true}
      for(const o of f.dirs){const w=[q.k[0]+o.step[0],q.k[1]+o.step[1],q.k[2]+o.step[2]],id=w.join();if(f.seen.has(id))continue
        let at;if(wide){const raw=[0,1,2].map(i=>t.at[i]+(w[0]*f.e[i]+w[1]*f.n[i]+w[2]*t.u[i])*grid);at=centred(t.city,raw,r);if(!at)continue
          if(!clear(t.city,q.at,at,ball)){if(!(yield* slides(t.city,q.at,at,r,ball)))continue}}
        else{const h=c.predict(o.w,o.l,1);if(h&&h.distance<o.l)continue;at=[q.at[0]+o.w[0]*o.l,q.at[1]+o.w[1]*o.l,q.at[2]+o.w[2]*o.l]}
        const len=q.len+o.l;f.seen.add(id);give(f,f.list.length,len,size(between(at,t.at)));f.list.push({at,k:w,from:k,len})}}}
  return false
}
// the cells a thin line reaches from `at` within `far` metres, nearest first, one by one: never through a wall. high: at most so far above or below him
function* reached(city,body,at,u,m,far,grid,most,high){
  const f=flood({at,u,body,grid}),cells=f.list
  for(let k=0;k<cells.length&&cells.length<most;k++){const q=cells[k],r=city.course(q.at,POINT);if(k&&m.height(q.at)<.3)continue
    yield q
    for(const o of f.dirs){const w=[q.k[0]+o.step[0],q.k[1]+o.step[1],q.k[2]+o.step[2]],id=w.join();if(f.seen.has(id))continue
      const a=[q.at[0]+o.w[0]*o.l,q.at[1]+o.w[1]*o.l,q.at[2]+o.w[2]*o.l],v=between(a,at);if(size(v)>far||Math.abs(dot(v,u))>high)continue
      const h=r.predict(o.w,o.l,1);if(h&&h.distance<o.l)continue
      f.seen.add(id);cells.push({at:a,k:w,from:k,len:0,prev:q})}}
}
// has the way to this cell a floor under it all along? So never over the gap between two roofs or balconies
function* trodden(city,m,q,u){for(let c=q;c.prev;c=c.prev){yield 'tread';if(m.height(c.at)<3.6)continue;const h=city.course(c.at,THIN).predict([-u[0],-u[1],-u[2]],3.6,1);if(!h||h.distance>=3.6)return false}return true}
// the nearest of these cells where he can stand (or float, if he floats) with room for his ball and a way out. right(place): is this floor allowed?
function* chosen(city,body,cells,at,u,m,floats,right,tread=false,o=null){
  const dead=[],shut=[],tried=new Set(),columns=new Set();let floods=0,foot=null
  for(const q of cells){yield 'cell';const col=floats?null:q.k[0]+','+q.k[1];if(col&&columns.has(col))continue;const s=floats?{at:q.at,f:0}:standing(city,m,q.at,u);yield 'stand';if(!s||!right(s))continue
    if(col)columns.add(col)
    const id=s.at.map((x,i)=>Math.round((x-at[i])*4)).join();if(tried.has(id))continue;tried.add(id)
    const v=between(s.at,q.at),l=size(v);if(l>.01){const h=city.course(q.at,POINT).predict(v.map(x=>x/l),l,1);if(h&&h.distance<l)continue}
    if((city.nearest(s.at,ROOM+.03)?.gap??1)<ROOM+.01||m.crowd.some(o=>size(between(o,s.at))<2.5))continue
    if(!floats&&!footing(city,m,s.at,u)||tread&&!(yield* trodden(city,m,q,u)))continue
    if(shut.some(t=>{const d=between(s.at,t.at),f=t.flood,k=[dot(d,f.e),dot(d,f.n),dot(d,u)].map(x=>Math.round(x/t.grid));return AROUND.some(w=>f.seen.has(k.map((x,i)=>x+Math.sign(w[i])).join()))}))continue      // the same closed corner as before
    yield
    if(++floods>8)return foot
    const t={at:s.at,u,city};if(!(yield* leads(t,m.height))){shut.push(t);continue}
    if(floats&&city.course(s.at,BODY).predict(u,60,1)){if(o)o.second??=s.at;const b=foot?null:standing(city,m,s.at,u);if(b&&b.f<12&&(yield* onFoot(city,m,b.at,u,dead)))foot=s.at;continue}
    if(o)o.second??=s.at;if(!tread||(yield* leaves(city,m,s.at,u,dead)))return s.at}      // room, but no way on foot: only if there is nothing better
  return foot
}
// can he walk 12 m away from here on his feet, no step higher or deeper than .6 m, with his own ball? First in steps of .8 m, then .25 m, so that a door out of line with the steps is found too. Only a search that has looked at everything says no; dead: where such a search has been
function* onFoot(city,m,at,u,dead=null){
  const e=unitOf(cross3(u,Math.abs(u[2])<.9?[0,0,1]:[1,0,0])),n=cross3(u,e)
  for(const [g,most] of [[.8,300],[.25,2500]]){const list=[{at,k:[0,0],d:0}],known=new Set(['0,0']),seen=[at];let steps=0
    while(list.length&&steps++<most){let i=0;for(let k=1;k<list.length;k++)if(list[k].d>list[i].d)i=k;const q=list[i],c=city.course(q.at,BODY);list[i]=list.at(-1);list.pop();yield 'foot'
      for(const [x,y] of [[1,0],[0,1],[-1,0],[0,-1]]){const k=[q.k[0]+x,q.k[1]+y],id=k.join();if(known.has(id))continue
        const w=[0,1,2].map(j=>x*e[j]+y*n[j]),h=c.predict(w,g,1);if(h&&h.distance<g)continue
        const s=standing(city,m,[0,1,2].map(j=>q.at[j]+w[j]*g),u);yield 'foot';if(!s||Math.abs(s.f-EYE)>.6)continue
        const d=size(between(s.at,at));if(d>12)return true;known.add(id);seen.push(s.at);list.push({at:s.at,k,d})}}
    if(list.length&&g<.8)return !!dead                                           // not decided: only for the choice of a place that counts as a way
    if(!list.length&&g<.8&&dead)dead.push(...seen)}
  return false
}
// a place for somebody who has to be moved: can he get away from it on his feet, or up because nothing is above him? A window or a hole that only a flying ball passes is no way out
function* leaves(city,m,at,u,dead){if(!city.course(at,BODY).predict(u,60,1))return true;if(dead.some(q=>size(between(q,at))<.3))return false;return yield* onFoot(city,m,at,u,dead)}
// ground under his feet, not the edge of a wall: of four points 30 cm round him none may lie more than .8 m (deep) deeper
function footing(city,m,at,u,deep=.8){const e=unitOf(cross3(u,Math.abs(u[2])<.9?[0,0,1]:[1,0,0])),n=cross3(u,e);return [[.3,0],[-.3,0],[0,.3],[0,-.3]].filter(([x,y])=>{const s=standing(city,m,[0,1,2].map(j=>at[j]+e[j]*x+n[j]*y),u);return !s||s.f>EYE+deep}).length<1}
// the nearest ground or paving of the town under open sky, never a roof, from which he can walk away: within 60 m, else the nearest street of the town within 400 m
export function* civStreet(city,body,at,u,m){
  const far=m.far??400,down=[-u[0],-u[1],-u[2]];let tries=0;for(let d=.7;d<far;d*=1.25){const ring=[];for(const w of RAYS){const s=standing(city,m,[at[0]+w[0]*d,at[1]+w[1]*d,at[2]+w[2]*d],u);yield 'ring';if(s&&m.height(s.at)<2.45)ring.push({at:s.at,d:size(between(s.at,at))})}
    ring.sort((a,b)=>a.d-b.d);for(const q of ring){if(q.d>far||(city.nearest(q.at,ROOM+.03)?.gap??1)<ROOM+.01||m.crowd.some(o=>size(between(o,q.at))<(m.apart??2.5)))continue
      const h=city.course(q.at,THIN).predict(u,60,1);yield;if(h&&h.distance<60||!footing(city,m,q.at,u,.3)||m.height.wet?.(q.at)&&!city.course(q.at,THIN).predict(down,EYE+.4,1))continue      // nor the top of a garden wall, the rim of a quay or the water itself
      if(++tries>40)return null
      if((yield* leads({at:q.at,u,city},m.height))&&(yield* onFoot(city,m,q.at,u)))return {at:q.at,how:q.d<60?'open sky':'street of the town'}}}
  return null
}
// the place he is in: the one whose walls civAt gives him
const placeAt=(body,at)=>{let best=null,least=1;for(const c of cities)if(c.body===body){const d=size(between(at,c.origin))/c.range;if(d<least){least=d;best=c}}return best}
// does w lie in the closed room that was just searched (t)?
const inShut=(t,w)=>{const f=t?.flood;if(!f)return false;const d=between(w,t.at),k=[dot(d,f.e),dot(d,f.n),dot(d,t.u)].map(x=>Math.round(x/t.grid));return f.seen.has(k.join())||AROUND.some(q=>f.seen.has(k.map((x,i)=>x+Math.sign(q[i])).join()))}
// the nearest known good point within 60 m with room for his ball and nobody within 2.5 m: no search, a few microseconds a point
export function civKnown(body,at,crowd,shut,apart=2.5,own=null){      // own: the points of this place only, however far
  const list=[];for(const c of cities)if(own?c===own:c.body===body)for(const w of c.ways){const d=size(between(w,at));if(own||d<=60)list.push([d,w])}
  list.sort((a,b)=>a[0]-b[0]);let asked=0;for(const [,w] of list){if(inShut(shut,w)||crowd.some(o=>size(between(o,w))<apart))continue
    if((civAt(body,w)?.nearest(w,ROOM+.03)?.gap??1)>=ROOM)return w;if(++asked>60)break}
  return null
}
// for somebody who has stood in a gap for 2 s in play: the last place he walked on himself or the nearest way point at about his height (else the nearest one), whichever is nearer, at most 60 m away
function soonest(s,body,at,u,crowd,shut){
  const free=w=>!inShut(shut,w)&&(civAt(body,w)?.nearest(w,ROOM+.03)?.gap??1)>=ROOM&&!crowd.some(o=>size(between(o,w))<2.5)
  const g=s.good?.body===body?size(between(s.good.at,at)):99,good=g<=60&&free(s.good.at)?{at:s.good.at,how:'last good place'}:null,list=[];for(const c of cities)if(c.body===body)for(const w of c.ways){const v=between(w,at),d=size(v);if(d<=60)list.push([d+(Math.abs(dot(v,u))>3?1000:0),w])}
  list.sort((a,b)=>a[0]-b[0]);for(const [,w] of list.slice(0,60))if(free(w))return good&&g<=size(between(w,at))?good:{at:w,how:'way point'}
  return good
}
// the entrance of his own place, never of another one: the first point of its walk list, or the nearest free one to it. For whoever has no known place within 60 m
function entrance(body,at,crowd,height){
  let own=placeAt(body,at);if(own&&!own.ways.length){own=null;let near=300;for(const c of cities)if(c.body===body)for(const w of c.ways){const d=size(between(w,at));if(d<near){near=d;own=c}}}
  if(!own)return null;const best={c:own};const e=best.c.ways[0],list=best.c.ways.map(w=>[size(between(w,e)),w]).sort((a,b)=>a[0]-b[0])
  const free=(w,crowded)=>(civAt(body,w)?.nearest(w,ROOM+.03)?.gap??1)>=ROOM&&(crowded||!crowd.some(o=>size(between(o,w))<2.5))
  for(const [,w] of list.slice(0,60))if(free(w))return {at:w,how:'entrance'}
  // all of them taken: beside the entrance, on the same height, seen from it; at the worst on the entrance itself. Nobody is left in a gap because somebody else stands there
  const u=unitOf(e),x=Math.abs(u[1])<.9?[u[2],0,-u[0]]:[0,-u[2],u[1]],l=size(x),a=x.map(v=>v/l),b=[u[1]*a[2]-u[2]*a[1],u[2]*a[0]-u[0]*a[2],u[0]*a[1]-u[1]*a[0]]
  for(const r of [3,6,9])for(let k=0;k<12;k++){const c=Math.cos(k*Math.PI/6),q=Math.sin(k*Math.PI/6),d=[0,1,2].map(i=>a[i]*c+b[i]*q),w=[0,1,2].map(i=>e[i]+d[i]*r),city=civAt(body,e);if(!free(w)||city?.course(e,THIN).predict(d,r,1))continue;const g=Math.min(height(w),city?.course(w,THIN).predict(u.map(v=>-v),4,1)?.distance??9);if(g>1&&g<2.6)return {at:w,how:'entrance'}}
  if(free(e,true))return {at:e,how:'entrance'}
  return null
}
const known_=(body,at,crowd,height,shut)=>{const w=civKnown(body,at,crowd,shut);return w?{at:w,how:'way point'}:entrance(body,at,crowd,height)}
function* placing(city,body,at,u,m,o){                                           // o: whole, at the restart; walker, he stood on a floor; fast, he flies. -> 'fine' or {why,how,at}
  if(o.sky){o.why=o.sky;const q=yield* fartherOn(city,m,at,u);return {why:o.sky,how:q?'far floor or clear air':null,at:q}}      // the very last resort at the restart, see below
  if(o.whole&&plain(city,at,u,o,m.height))return 'fine'
  yield 'plain'
  if(o.stuck){const g=city.nearest(at,3)?.gap??3;if(g>=.02&&((yield* tried_(o,at))||(yield* habit(o,at))||(yield* keys_(o,at))>1)){civPlaces.stuckLeft++;return 'fine'}
    if(o.first)return {why:'narrow',how:null,at:null}
    const t={at,u,city,...(g<ROOM?{r:Math.max(.03,g-.02)}:{})},tried=[],off=2.5+3*(o.before??0);let best=null,most=0,level=null
    if(g>=.02&&(yield* leads(t,m.height)))for(const q of t.way){if(tried.length>7)break
      if(size(between(q,at))<off||tried.some(w=>size(between(w,q))<.7)||(city.nearest(q,ROOM+.03)?.gap??1)<ROOM||m.height(q)<.3||m.crowd.some(w=>size(between(w,q))<2.5))continue
      tried.push(q);const n=yield* roam(o.rules,q,unitOf(q),true);if(n>2){if(yield* tried_(o,q,at))return {why:'narrow',how:'way out',at:q};level??=q}if(n>most){most=n;best=q}}
    if(level)return {why:'narrow',how:'way out, other keys',at:level}
    const w=civKnown(body,at,m.crowd);if(w&&size(between(w,at))<60)return {why:'narrow',how:'way point',at:w}
    return best?{why:'narrow',how:'best of the way',at:best}:{why:'narrow',how:null,at:null}}
  const near=city.nearest(at,3),inside=!!near&&near.gap<.02&&size(near.normal)<.5,down=[-u[0],-u[1],-u[2]];let why=null,start=at
  if(inside){why='inside';start=null;for(let d=.3;d<NEARBY&&!start;d*=1.3)for(const w of RAYS){const q=[at[0]+w[0]*d,at[1]+w[1]*d,at[2]+w[2]*d];if((city.nearest(q,.2)?.gap??1)>.1&&!(m.height(q)<.3)){start=q;break}yield 'inside'}}
  else if(o.fast)return 'fine'
  else if(o.walker&&!(m.height(at)<2.45)){const c=city.course(at,THIN);if(!c.predict(down,2.45,1)&&c.predict(down,400,1))why='no floor'}
  if(!why){if(!near)return 'fine';if(near.gap<ROOM){if(o.pushed){const t={at,u,city,r:Math.max(.03,near.gap-.02)};if(yield* leads(t,m.height))return 'fine';o.shut=t}why='narrow'}else{const t={at,u,city};if(yield* leads(t,m.height))return 'fine';o.shut=t;why='shut in'}}      // who has room and any way out for his ball is never moved: a lift, a ladder or a stair may be his way
  o.why=why
  // the last resort, for whoever was shoved more than five times in a minute and stands in a gap again: the nearest way point within 60 m, else the nearest ground or paving under open sky within 60 m that he can walk away from, else the nearest way point of his own place however far, or its entrance; first so far from everybody (24.5 m) that the game has no reason to shove him any more
  if(o.last)for(const apart of [24.5,2.5]){const w=civKnown(body,at,m.crowd,o.shut,apart);if(w)return {why,how:'last resort',at:w}
    const q=yield* civStreet(city,body,at,u,{height:m.height,get crowd(){return m.crowd},apart,far:60});if(q)return {why,how:'last resort',at:q.at}}
  if(o.last){const own=placeAt(body,at),w=own?.ways.length?civKnown(body,at,m.crowd,o.shut,2.5,own):null,e=w??entrance(body,at,m.crowd,m.height)?.at;if(e)return {why,how:'last resort',at:e}}
  {const kept=found.get(spotOf(body,at)),to=kept?.to;if(to&&sees(city,at,kept.from)&&(city.nearest(to,ROOM+.03)?.gap??1)>=ROOM&&!m.crowd.some(q=>size(between(q,to))<2.5)){civPlaces.again++;return {why,how:'same floor',at:to}}}
  if(start){
    const own=why==='inside'||why==='no floor'?null:standing(city,m,at,u),ground=why==='no floor'?null:own??standing(city,m,start,u),tread=!!ground&&ground.f<3.6&&!(own&&own.f>EYE+1),floats=!!own&&own.f>EYE+1,level=dot(at,u)-(own&&!floats?own.f:EYE)
    const right=s=>size(between(s.at,at))<=NEARBY&&(floats||Math.abs(dot(s.at,u)-EYE-level)<=.6)
    // 1. his own floor, a few metres at most: never a fall, never the room above
    const a=(yield* chosen(city,body,reached(city,body,start,u,m,1.5,.25,250,.8),at,u,m,floats,right,tread,o))||(yield* chosen(city,body,reached(city,body,start,u,m,NEARBY,.5,2600,floats?NEARBY:1),at,u,m,floats,right,tread,o));if(a)return {why,how:'same floor',at:a}
    // 2. only at the restart, when his place itself is gone, and where the place names no way points: the nearest ground or paving that a line through free air reaches from there
    if(o.whole&&why!=='narrow'&&!civKnown(body,at,m.crowd)&&!placeAt(body,at)?.ways.length){const b=yield* chosen(city,body,reached(city,body,start,u,m,60,1,1500,60),at,u,m,false,s=>m.height(s.at)<2.45);if(b&&(yield* onFoot(city,m,b,u)))return {why,how:'known way',at:b}}}
  // 3. only at the restart, for one in solid matter or walled in: the nearest ground or paving under open sky from which he can walk away
  if(o.whole&&(why==='inside'||why==='shut in')){const w=known_(body,at,m.crowd,m.height,o.shut);if(w)return {why,...w};const q=yield* civStreet(city,body,at,u,m);if(q)return {why,...q}}
  return {why,how:null,at:null}
}
// who tries to get away and does not: after STUCK seconds of pushing within AWAY metres his own walkers try it. rules: a pilot's last step made for ghosts (civTrials)
const STUCK=5,AWAY=2,rules=new WeakMap()
const pushes=(p,u)=>{const k=c=>p.keys?.has(c)?1:0,f=k('KeyW')-k('KeyS'),r=k('KeyD')-k('KeyA');if(!f&&!r)return k('Space')?u:null;const v=[0,1,2].map(i=>p.forward[i]*f+p.right[i]*r),h=dot(v,u),e=v.map((x,i)=>x-u[i]*h),l=size(e);return l>.1?e.map(x=>x/l):null}
// in how many of 8 directions does a walker get 2.5 m away in 2 s? Counted up to 3. level: over the ground, falling does not count. 'slide' keeps these steps out of the count that ends a search
// one walker holds these keys for so many seconds: does he get 2.5 m away? level: over the ground, falling does not count. 'slide' keeps his steps out of the count that ends a search
const ghostStep=(by,g)=>{const mine={round,now,spent},load={...civLoad};({round,now,spent}=away);try{by.step(g,by.h)}finally{away={round,now,spent};({round,now,spent}=mine);Object.assign(civLoad,load)}}
const ghostOf=(by,at,u,me)=>{const g=by.make(at,u);ghosts.add(g);g.forward=[...me.forward];g.up=[...me.up];g.right=[...me.right];return g}
function* walk(by,g,from,keys,secs,u=null){g.keys=new Set(keys);let far=0,since=0
  for(let t=0;t<secs;t+=by.h){ghostStep(by,g);civPlaces.stuckSteps++;yield 'slide';const v=[0,1,2].map(j=>(g.pos[j]-from[j])*1e6),h=u?dot(v,u):0,d=Math.sqrt(Math.max(0,dot(v,v)-h*h));if(d>2.5)return true;if(d>far+.03){far=d;since=t}else if(t-since>.5)return false}
  return false}
// does one of the keys he has tried himself lead him away, looking as he looks now? hole: and not back there
function* tried_(o,at,hole=null){if(!o.rules)return true;for(const keys of o.me.sets){const g=ghostOf(o.rules,at,unitOf(at),o.me),from=g.pos.slice(),out=yield* walk(o.rules,g,from,keys,3)
    mind.delete(g);if(out&&!(hole&&size([0,1,2].map(j=>(g.pos[j]-from[j])*1e6+at[j]-hole[j]))<2.5))return true}
  return false}
// his own last ten seconds once more, from here
function* habit(o,at){const g=ghostOf(o.rules,at,unitOf(at),o.me),from=g.pos.slice();let out=false;for(const [k,t] of o.me.seq){out=yield* walk(o.rules,g,from,k.split(','),t);if(out)break}
  mind.delete(g);return out}
// how many of his five keys lead him away? Counted up to 2
function* keys_(o,at){let n=0;for(const k of ['KeyS','Space','KeyA','KeyD','KeyW']){if(o.me.sets.some(q=>q.length===1&&q[0]===k))continue;const g=ghostOf(o.rules,at,unitOf(at),o.me);if(yield* walk(o.rules,g,g.pos.slice(),[k],3))n++;mind.delete(g);if(n>1)break}
  return n}
// in how many of 8 level directions does W lead 2.5 m on in 2 s? Counted up to 3
function* roam(by,at,u,level){let n=0;if(!by)return 3;const e=unitOf(cross3(u,Math.abs(u[2])<.9?[0,0,1]:[1,0,0])),b=cross3(u,e)
  for(let k=0;k<8&&n<3;k++){const a=(k*3%8)*Math.PI/4,f=e.map((x,i)=>x*Math.cos(a)+b[i]*Math.sin(a)),g=ghostOf(by,at,u,{forward:f,up:u,right:cross3(u,f)});if(yield* walk(by,g,g.pos.slice(),['KeyW'],2,level?u:null))n++;mind.delete(g)}
  return n}
const ridden=p=>p.mode!=='manual'||p.plan||p.ride||p.passenger||p.platform||p.outer||p.order?.siteExit
const STEER=['KeyW','KeyA','KeyS','KeyD'],queue=new Set();const SLICE=1.5
let credit=SLICE,paid=0,timer=null
// One slice of 1.5 ms at most for the question that has taken least work so far (1, 2, 4 .. ms; the older one first), players who stand still for it before all others. The time adds up to at most civPlaces.share of the
// main thread, to civPlaces.stuck while somebody stands badly, and to civPlaces.rush as long as somebody stands still for his answer. Called by a timer that only runs while there is a question, and by the players' own steps.
// What a slice took too long is paid back, but three slices at most: a pause of the machine inside one of them (70 ms) held up everybody's question for 7 s
function slice(){
  const t0=performance.now();let s=null,least=Infinity,rate=civPlaces.share
  for(const q of queue){if(t0-q.seen>500){if(t0-q.seen>60000){drop(q);q.by=false}continue}if(q.alone){const k=1000;if(k<least){least=k;s=q}continue}rate=Math.max(rate,q.hold?civPlaces.rush:q.job.o.why||q.job.o.stuck?civPlaces.stuck:0);const k=(q.hold?q.job.o.why?50:0:100)+(q.job.o.pushed&&!q.job.o.why&&!q.job.o.stuck?50:0)+Math.ceil(Math.log2(Math.max(1,q.job.ms)));if(k<least){least=k;s=q}}      // who only leans on a wall comes after those who have just arrived
  credit=Math.min(SLICE,credit+(t0-paid)*rate);paid=t0;if(!s||credit<SLICE)return
  const share=credit,kept=spent,j=s.job;let r,ms=0,was=0,one=0,at='';try{do{was=ms;r=j.run.next();if(r.value!=='slide')j.steps++;ms=performance.now()-t0;if(ms-was>one){one=ms-was;j.worst=j.steps;at=typeof r.value==='string'?r.value:'end'}}while(!r.done&&ms<share&&j.steps<STEPS)}catch(e){console.error('civ-course: set down: '+e.message);drop(s);return}finally{spent=kept}
  civPlaces.ms+=ms;civPlaces.calls++;j.ms+=ms;credit-=ms;civPlaces.debt=Math.min(civPlaces.debt??0,credit);credit=Math.max(-3*SLICE,credit);civPlaces.most=Math.max(civPlaces.most,ms);if(ms-SLICE>civPlaces.over){civPlaces.over=ms-SLICE;civPlaces.where=at+' '+one.toFixed(2)+' ms'}
  if(!s.alone&&!j.told&&(j.o.why||r.done&&r.value==='fine')){j.told=true;note(civPlaces.known,{kind:j.o.whole?'restart':j.o.pushed?'pushed':'set down',s:(performance.now()-j.came)/1000,ms:j.ms,why:j.o.why??'fine',share:civPlaces.share})}
  if(ms>SLICE+1){civPlaces.slow.push([t0,ms,at,one,j.worst]);if(civPlaces.slow.length>200)civPlaces.slow.shift()}
  if(r.done&&j.o.stuck){note(civPlaces.stuckMs,j.ms);note(civPlaces.stuckS,(performance.now()-j.came)/1000)}
  if(r.done){j.answer=r.value;queue.delete(s);if(!s.alone&&r.value?.how)promised.add(s);if(r.value?.how==='same floor')keep(j.id,r.value.at,j.from);if(s.alone)civPlaces.after++}else if(j.steps>=STEPS){j.answer='late';queue.delete(s)}                     // the end of a search is a number of steps, never the clock: the same place gives the same answer on every machine
  else if(j.ms>j.brake){j.brake+=BRAKE;civPlaces.brakes++}                      // a hard one: counted, and others go first; it goes on from here in its next turn
  civPlaces.steps=Math.max(civPlaces.steps,j.steps)
}
const wake=()=>{timer??=setInterval(()=>{if(queue.size)slice();else{clearInterval(timer);timer=null}},3).unref()}
const drop=s=>{promised.delete(s);s.job=null;s.ask=false;queue.delete(s);if(s.hold){if(s.since)civPlaces.waits.push(performance.now()-s.since);if(civPlaces.waits.length>500)civPlaces.waits.shift();s.hold=false}}
// At the restart nobody is moved at once. Whoever is plainly free goes on; everybody else stands still where he is (civHeld) until his answer is there
export const civHeld=p=>!!downs.get(p)?.hold&&!ridden(p)
export const civAsking=p=>!!(downs.get(p)?.job||downs.get(p)?.ask)
function plain(city,at,u,o,height){
  const near=city.nearest(at,3);if(near&&near.gap<.02&&size(near.normal)<.5)return false;if(o.fast)return true
  if(o.walker&&!(height(at)<2.45)&&!city.course(at,THIN).predict([-u[0],-u[1],-u[2]],2.45,1))return false
  return !near||near.gap>=ROOM&&!city.course(at,BODY).predict(u,60,1)
}
// height(at): metres over the ground and its paving. whole: he comes back after a restart. Returns {why,how,far} if he was moved, or null
export function civSetDown(p,bodies,height,others,dt,whole=false){
  let s=downs.get(p);if(!s)downs.set(p,s={by:false,at:null,near:null,slow:false,ask:false,job:null,hold:false,since:0,seen:0});s.seen=performance.now();if(s.hold&&!whole)s.since||=s.seen
  if(ridden(p)||!bodies[p.near]||!cities.some(c=>c.body===p.near)){s.by=false;s.last=0;if(s.job||s.ask)drop(s);return null}
  const c=bodies[p.near].pos,at=[(p.pos[0]-c[0])*1e6,(p.pos[1]-c[1])*1e6,(p.pos[2]-c[2])*1e6],same=s.by&&s.near===p.near,way=same?size(between(at,s.at)):0,gone=s.dt??dt,slow=same&&way<10*gone      // the way since the last question was made in the step before, and steps are not equally long
  const own=1e6*size(p.velocity??[0,0,0]),self=way<1.2*gone*Math.max(own,s.own??0)+.005
  // shoved: a metre and more in one step from rest, not by his own speed (the server keeps people apart, often right after they were set down). At most five a minute for one person, those during a search included, so that nobody is sent to and fro
  // The next one after these five is the last resort, once a minute; it is used up when it moves him; when nothing is found it is asked again after 10 s at the earliest. It is meant for this shove only: 5 s later, or once something carries him, it is forgotten
  s.shoves=(s.shoves??[]).filter(t=>s.seen-t<60000);const counted=()=>{if(s.shoves.length<5){s.shoves.push(s.seen);return true}if(s.seen-(s.lastAt??-1e9)<60000)return false;s.last=s.seen;return true}
  // carried: for a tenth of a second the same way at about the same speed, faster than 10 m/s and not by his own speed. An open question ends with that, however soon after he was set down. People pushed apart, even 24 m in one step or twice the same way, are not carried: they are asked where they come to rest. Steps under 3 ms (the rest of a tick) say nothing about speed
  if(!same||slow)s.run=null;else if(gone>.003){const v=between(at,s.at).map(x=>x/gone),o=s.run,like=(a,b)=>{const l=size(a),m=size(b);return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]>.8*l*m&&l<2*m&&m<2*l};s.run=self?null:{v,t:o&&like(v,o.v)?o.t+gone:0}}
  const carried=!!s.run&&s.run.t>.1
  const shoved=same&&way>1&&way<=20&&s.slow&&!self&&counted()
  const begins=!same||way>20&&s.slow||shoved&&!s.hold                                             // put here from rest. A lift, ship or vehicle that takes him along was moving in the step before, or moves on in the next one
  s.dt=dt;let go=whole;s.by=true;s.near=p.near;s.at=at;if(!whole)if(begins){drop(s);s.ask=true;s.begin=s.seen}else if(s.ask){s.ask=false;if(slow)go=true;else if(carried){s.unread=false;civPlaces.riding++}else if(s.unread||s.seen-s.begin<3000&&self||s.seen-s.begin<1000)s.ask=true;else civPlaces.riding++}      // his own speed after an exit: the question waits until he is slow. What carries him along does not count; one jolt does (people set down on one another are pushed apart, up to 6 m in a step): the question stays open for a second and is asked where he comes to rest
  s.slow=slow;s.own=own
  // the last good place: on a floor, with room for his ball, reached by walking 3 m or more since he was set down. Asked twice a second
  if(begins)s.walked=0;else s.walked+=Math.min(way,1)
  if(!whole&&!s.job&&!s.ask&&s.walked>3&&s.seen-(s.look??0)>500){s.look=s.seen;const city=civAt(p.near,at);if(city&&height(at)<2.45&&(city.nearest(at,ROOM+.03)?.gap??1)>=ROOM)s.good={body:p.near,at}}
  const crowd=()=>crowdOf(p,others,c)
  const make=(whole,o,old)=>{promised.delete(s);delete o.shut;s.job={id:spotOf(p.near,at),begun:old?.begun??s.seen,came:old?.came??(o.pushed||whole?s.seen:s.begin??s.seen),told:old?.told,from:at,ms:0,whole,answer:undefined,steps:0,worst:0,brake:BRAKE,tries:(old?.tries??0)+1,o,run:placing(civAt(p.near,at),p.near,at,unitOf(at),{height,get crowd(){return crowd()}},o)};queue.add(s);wake()}
  if(go){s.unread=false;if(civAt(p.near,at)){const o={whole,walker:whole&&(p.civFloor===true||Math.floor(p.outfit?.[0])===2),fast:whole&&1e6*size(p.velocity)>10,last:!!s.last&&s.seen-s.last<5000};s.last=0;civPlaces.asked++
    if(o.fast){const n=civAt(p.near,at).nearest(at,.5);if(!n||n.gap>=.02||size(n.normal)>=.5){civPlaces.fine++;return null}}
    if(whole){s.hold=true;s.since=0;civPlaces.held++;s.slow=true}
    make(whole,o)}
    else{const q=placeAt(p.near,at);if(q&&!q.city&&!q.bad){s.ask=s.unread=true;if(whole)s.slow=true}}}      // his walls are not read in yet: the question waits for them
  // whoever holds a movement key (forward, back, left, right) and is not half a metre further after 2 s is asked about too: he is moved only if there is no way out. Standing still is never a reason
  if(!whole){const push=STEER.some(k=>p.keys?.has(k))||!!p.keys?.has('Space');if(push)s.leaned=s.seen;if(!push||s.job||s.ask||begins)s.push=null;else if(!s.push||size(between(at,s.push.at))>.5)s.push={at,t:s.seen}
    else if(s.seen-s.push.t>PUSHED&&!(s.told&&s.seen-s.told.t<20000&&size(between(at,s.told.at))<.5)&&civAt(p.near,at)){s.push=null;civPlaces.pushed++;make(false,{whole:false,walker:false,fast:false,pushed:true})}}
  // counted from where the pushing began, not step by step: who shifts to and fro is still there
  if(!whole){const w=s.stay,d=pushes(p,unitOf(at));if(begins||w&&(w.body!==p.near||size(between(at,w.at))>AWAY||s.seen-w.last>10000))s.stay=null
    if(d&&!begins){const w=s.stay??={at,body:p.near,t:0,ways:[],sets:new Map(),seq:[],last:s.seen,not:0,n:0};w.t+=dt;{const k=[...STEER,'Space'].filter(k=>p.keys?.has(k)).join();if(w.sets.has(k)||w.sets.size<12)w.sets.set(k,(w.sets.get(k)??0)+dt);const e=w.seq.at(-1);if(e?.[0]===k)e[1]+=dt;else w.seq.push([k,dt]);let all=0;for(const q of w.seq)all+=q[1];while(w.seq.length>1&&all-w.seq[0][1]>10)all-=w.seq.shift()[1];while(w.seq.length>60)w.seq.shift();if(w.seq[0][1]>10)w.seq[0][1]=10}w.last=s.seen;const q=w.ways.find(q=>dot(q.d,d)>.7);if(q)q.t+=dt;else if(w.ways.length<8)w.ways.push({d,t:dt})
      if(w.t>STUCK&&s.seen>w.not&&!s.ask&&!s.job?.o.stuck&&!s.job?.o.why&&w.ways.filter(q=>q.t>1).length>1&&civAt(p.near,at)){if(s.job)drop(s);s.push=null;w.not=s.seen+(++w.n<11?2000:20000);civPlaces.stuckTried++;make(false,{whole:false,walker:false,fast:false,pushed:true,stuck:true,first:!w.sure,before:(s.sets??[]).filter(q=>s.seen-q.t<60000&&q.body===p.near&&size(between(q.at,at))<3).length,me:{seq:w.seq.map(q=>[...q]),forward:[...p.forward],up:[...p.up],right:[...p.right],sets:[...w.sets].filter(q=>q[1]>1).map(q=>q[0].split(','))},rules:rules.has(p)?{...rules.get(p),h:Math.max(1/90,Math.min(GT,dt))}:null})}}}
  if(!s.job||whole)return null
  const off=size(between(at,s.job.from))
  // pushed: he got half a metre on after all, so nobody holds him; or he has let go for half a second: who stands still is not moved
  if(s.job.o.pushed&&(off>(s.job.o.stuck?AWAY:.5)||s.seen-(s.leaned??0)>500)){drop(s);return null}
  // he stepped aside while it was searched and has room now: asked again from here, and whoever has room and a way out stays
  if(!s.hold&&s.job.o.why==='narrow'&&off>.05&&(civAt(p.near,at)?.nearest(at,ROOM+.03)?.gap??1)>=ROOM){const j=s.job;make(false,{whole:false,walker:false,fast:false,pushed:j.o.pushed},j);return null}
  if(off>(s.job.o.stuck?AWAY:1)){const j=s.job
    if(s.hold){make(j.whole,{...j.o,why:undefined,second:undefined},j);return null}                // the restart itself has raised him: asked again from there
    if(off>20||!slow||!p.keys?.size&&!self||!civAt(p.near,at)||j.o.why&&j.o.why!=='shut in'){const jolt=off<=20&&!slow&&!self&&!carried&&!j.o.pushed&&(shoved||counted());drop(s);if(jolt){s.ask=true;s.begin=s.seen}return null}      // he walks already, or something takes him along. Thrown aside in one step (faster than 10 m/s): asked again where he comes to rest
    if(!j.o.why){if(j.answer===undefined)slice();if(!s.job||!s.job.o.why||s.job.answer==='fine'||s.job.answer==='late'){if(s.job&&s.job.answer!==undefined)drop(s);return null}}       // he walks while it is not known whether there is a way out: the question goes on
    if(off>12||!sees(civAt(p.near,at),at,j.from)){make(false,{...j.o,whole:false,why:undefined,second:undefined},{...j});return null}}      // shut in where he began, and no longer to be seen from there: asked again from here
  if(s.job.answer===undefined)slice()
  if(!s.job)return null
  if(s.job.o.stuck&&typeof s.job.answer==='object'&&s.stay){const w=s.stay,o=s.job.o
    if(o.first){w.sure=true;w.not=Math.max(s.seen+100,s.job.came+5000);drop(s);return null}
    if(!w.anew&&dot(p.forward,o.me.forward)<.94){w.anew=true;w.not=s.seen+500;drop(s);return null}
    w.rest??=s.seen;if(way>.5*gone&&s.seen-w.rest<1500)return null}
  // whoever is set on for the fourth time within a minute from the same place goes to the entrance: nobody goes round in circles
  const loops=()=>{const t=s.seen;s.sets=(s.sets??[]).filter(q=>t-q.t<60000);const n=s.sets.filter(q=>q.body===p.near&&size(between(q.at,at))<3).length;s.sets.push({t,at,body:p.near});if(n<3)return null;const w=entrance(p.near,at,crowd(),height);if(w)civPlaces.loops=(civPlaces.loops??0)+1;return w}
  const count=(why,how,far,came,kind)=>{if(kind==='stuck'){civPlaces.stuckMoved++;s.stay=null};const town=String(placeAt(p.near,at)?.file??'').split('/').at(-1).replace('.near2','');note(civPlaces.took,{kind,s:(performance.now()-came)/1000,share:civPlaces.share});note(civPlaces.list,{town,at:at.map(Math.round),kind,why,how,far:+far.toFixed(1)});console.log(`set down again: ${town} at ${at.map(Math.round).join(' ')} (${kind}, ${why}), ${far.toFixed(1)} m on (${how})`)}
  const jump=(w,why,came,kind)=>{const far=size(between(w.at,at));p.pos=[0,1,2].map(i=>c[i]+w.at[i]*1e-6);p.velocity=[0,0,0];p.speed=0;s.at=w.at;mind.delete(p);tally(civPlaces.soon,w.how);tally(civPlaces.moved,why+' > '+w.how);civPlaces.far=Math.max(civPlaces.far,far);count(why,w.how,far,came,kind);return {why,how:w.how,far}}
  // in play nobody stays in a gap: after 2 s a known place, after 5 s the entrance. The search goes on without him
  if(s.job.answer===undefined&&!s.hold&&s.job.o.why){const t=s.seen-s.job.begun,w=t>SOON&&!s.job.asked&&!s.job.o.last?soonest(s,p.near,at,unitOf(at),crowd(),s.job.o.shut):t>LAST?entrance(p.near,at,crowd(),height):null;if(t>SOON)s.job.asked=true
    if(w){const j=s.job;drop(s);if(j.o.last)s.lastAt=s.seen;let n=0;for(const q of queue)n+=!!q.alone;if(n<20)queue.add({job:j,alone:true,seen:Infinity,hold:false});return jump((j.o.last?null:loops())??w,j.o.why,j.came,j.o.stuck?'stuck':j.o.pushed?'pushed':'set down')}}
  if(s.job.answer===undefined){if(!s.hold||s.seen-s.since<(s.job.o.sky?3:1)*PATIENCE)return null;if(!s.job.o.why){civPlaces.waits.push(s.seen-s.since);s.hold=false;s.since=0;return null}s.job.answer='late'}
  // somebody has come to stand there since the search began: searched again with him in it, three times at most, then a known place
  {const j=s.job,w=j.answer;if(typeof w==='object'&&w.at&&crowd().some(o=>size(between(o,w.at))<2.4)){if(j.tries<4||s.seen-j.begun<SOON){make(j.whole,{...j.o,why:undefined,second:undefined},j);return null}j.answer={why:w.why,how:null,at:null}}}
  const back=s.job.whole,known=s.job.o.why,second=s.job.o.second,tries=s.job.tries,came=s.job.came,shut=s.job.o.shut,pushed=s.job.o.pushed,kind=back?'restart':s.job.o.stuck?'stuck':pushed?'pushed':'set down',last=s.job.o.last,sky=s.job.o.sky;let answer=s.job.answer;if(last&&answer!=='fine')s.lastAt=s.seen-50000;drop(s);if(pushed)s.told={at,t:s.seen}      // the same wall is not asked about again for 20 s
  // nobody stands still longer than this: the nearest known good point of the place instead of a longer search; so too when nothing was found or the work was too much
  if(back&&known&&(answer==='late'||!answer.at&&answer!=='fine')){civPlaces.late+=answer==='late';const w=known_(p.near,at,crowd(),height,shut);answer=w?{why:known,...w}:{why:known,how:null,at:null}}
  if(answer==='late'){civPlaces.late++;if(!known)return null;answer={why:known,how:null,at:null}}
  if(answer==='fine'){civPlaces.fine++;if(pushed)civPlaces.pushedFree++;return null}
  const {why,how,at:to}=answer;if(!to){const w=soonest(s,p.near,at,unitOf(at),crowd(),shut)??entrance(p.near,at,crowd(),height);if(w){if(last)s.lastAt=s.seen;return jump((last?null:loops())??w,why,came,kind)}if(second){if(crowd().some(o=>size(between(o,second))<2.4)&&tries<8){make(false,{whole:false,walker:false,fast:false,pushed},{tries,begun:s.seen,came,told:true});return null}if(last)s.lastAt=s.seen;return jump({at:second,how:'same floor, no way on foot'},why,came,kind)}
    // only at the restart, and only when there is no place on his floor, no way point, no entrance and no open ground or street: the nearest open floor within 400 m, else the nearest clear air with open sky, where he floats as everybody does. He stands still until then
    if(back&&!sky&&why!=='no floor'){make(true,{whole:true,walker:false,fast:false,sky:why,why},{tries:0,begun:s.seen,came,told:true});s.hold=true;s.since=s.seen;return null}
    tally(civPlaces.left,why);return null}   // nothing free near by and the place names no points: he stays, and is counted
  if(last)s.lastAt=s.seen
  if(how!=='last resort'){const w=loops();if(w)return jump(w,why,came,kind)}      // the last resort is far from everybody, the entrance is not
  const far=size(between(to,at));p.pos=[0,1,2].map(i=>c[i]+to[i]*1e-6);p.velocity=[0,0,0];p.speed=0;s.at=to;mind.delete(p);      // like new: the way out of the wall he stood in must not draw him off his new place
  tally(civPlaces.moved,why+' > '+how);civPlaces.far=Math.max(civPlaces.far,far)
  count(why,how,far,came,kind);return {why,how,far}
}
function onDeck(city,p,m,at,x,y,dt){
  const l=size(at),u=[at[0]/l,at[1]/l,at[2]/l],near=city.nearest(at,2.5);spent+=10
  const ghost=through&&ghosts.has(p),far=a=>size([at[0]-a[0],at[1]-a[1],at[2]-a[2]])
  if(through&&!ghost){
    if(m.trial&&!m.forced&&far(m.trial.at)>6)m.trial=null
    if(p.keys?.has('Space')){
      if(!m.hold||far(m.hold)>2.5){m.hold=at;m.kept=0;if(!m.forced)m.ring=m.best=null}else m.kept+=dt
      if(!m.forced){m.out=null
        if(m.kept>.7&&near&&!m.trial)m.trial={at,u,body:p.near,g:null,n:0,count:0,steps:0,seed:9,shut:null,ran:0}
        if(m.kept>.7&&m.trial?.shut&&!m.ring){const c=city.course(at,THIN),h=c.predict(u,60,1);spent+=c.work;if(!h)m.trial=null}      // open sky over him: he has come out by himself
        if(m.kept>.7&&m.trial?.shut&&far(m.trial.at)>1){m.trial=null;m.ring=m.best=null}      // the answer belongs to another spot: ask again here
        if(m.kept>.7&&m.trial?.shut&&m.height){const q=openSky(city,m,at,u);if(q!==0)m.kept=0;if(q){m.out=q;m.forced=true}}}
    }else{m.hold=null;m.ring=null;if(m.forced){m.out=null;m.forced=false}}}
  if(p.keys?.has('Space')){if(!through||ghost)m.out=null}
  else if(!m.out&&near&&near.gap<.02&&size(near.normal)<.5)m.out=outOf(city,at,u)
  if(!m.out)m.forced=false
  if(m.out){const e=[m.out[0]-at[0],m.out[1]-at[1],m.out[2]-at[2]],d=size(e)
    if(d<.05||(near?.gap??1)>.7&&!m.forced){m.out=null;m.forced=false}
    else{const v=Math.min(d*8,Math.max(6,2*d))/d,w=[e[0]*v,e[1]*v,e[2]*v];return [w,w]}}
  if(joins)p.civFloor=false
  if(!near)return [x,y]
  const q=city.course(at,THIN),down=q.predict([-u[0],-u[1],-u[2]],2.45,1);spent+=q.work
  if(!down||dot(down.normal,u)<.5)return [x,y]
  const d=down.distance+.05,over=q.predict(u,Math.max(.1,EYE-d)+.75,1);if(joins)p.civFloor=Math.abs(d-EYE)<.4      // he stands on a deck: kept with him, so that a later gateway knows when his floor is gone
  spent+=q.work;if(over)return [x,y]     // no head room: he goes as he likes
  const least=d<EYE?Math.min(5,(EYE-d)*7):-(d-EYE)/(8*Math.max(dt,1e-4)),raise=v=>{const s=dot(v,u);return s<least?[v[0]+u[0]*(least-s),v[1]+u[1]*(least-s),v[2]+u[2]*(least-s)]:v}
  return [raise(x),raise(y)]
}
const NET=+(process.env.PERI_CIV_NET??.5)
const mind=new WeakMap();let round=[],now=0,spent=0
export const civLoose=p=>(mind.get(p)?.loose??0)>0
export const civLean=p=>mind.get(p)?.lean??[0,0,0]                    // for tests: how far his course is bent just now
export const civLoad={rounds:0,work:0,most:0,held:0,looked:0}         // for the instruments
function begin(){                                                    // a new round: who may look? Near a wall and fast first, and whoever has waited long
  civLoad.rounds++;civLoad.work+=spent;civLoad.most=Math.max(civLoad.most,spent);now++;spent=0
  const list=round.map(m=>m);round=[];for(const m of list)m.score=(1+m.age)*(m.speed+2)/(m.near+1)
  // The first always gets his turn, however much he costs, and one who does not fit leaves the room to the next: otherwise a costly ship would stop all others
  list.sort((a,b)=>b.score-a.score);let sum=0;for(const m of list){const go=!sum||sum+m.cost<=.8*WORK;if(go)sum+=m.cost;if(m.turn!==-1)m.turn=go?now:0}
}
function guard(p,bodies,fast,target,dt){
  const body=p.near;if(!cities.some(c=>c.body===body))return target
  const c=bodies[body].pos,at=[(p.pos[0]-c[0])*1e6,(p.pos[1]-c[1])*1e6,(p.pos[2]-c[2])*1e6]      // the server counts in Mm
  const city=civAt(body,at);if(!city){mind.delete(p);return target}
  const pace=1e6*Math.max(size(target),size(p.velocity)),off=size([at[0]-city.middle[0],at[1]-city.middle[1],at[2]-city.middle[2]])-city.radius-20
  if(off>Math.min(15000,1.45*pace)+12){mind.delete(p);return target}      // too far away for any contact: no query, no trace
  let m=mind.get(p);if(!m){m={age:0,cost:200,near:0,speed:0,score:0,turn:-1,round:0,walls:[],free:[],at,spot:at,still:0,low:size(at),pressed:0,loose:0};mind.set(p,m)}
  if(m.round===now)begin();m.round=now;round.push(m)
  const wish=[target[0]*1e6,target[1]*1e6,target[2]*1e6],own=[p.velocity[0]*1e6,p.velocity[1]*1e6,p.velocity[2]*1e6]
  const a=.5+fast*1.6,b=1.12+fast*1.37,brake=1/(8*Math.max(dt,1e-4)),gap=w=>Math.max(0,w.gap+(at[0]-w.at[0])*w.n[0]+(at[1]-w.at[1])*w.n[1]+(at[2]-w.at[2])*w.n[2]),left=w=>(w.inner?2*gap(w):gap(w)+w.margin)*brake,slow=w=>Math.min(a+gap(w)*b,left(w)),brisk=w=>Math.min(1.48*(a+gap(w)*b),left(w))      // left: at most an eighth of the space that is really left, per tick
  let shape,jump;const agl=p.agl*1e6,tight=!p.civHull&&!p.foot&&!(agl<LOW),own_=p.civHull??(tight?m.fit??SHIP:FOOT);shape=p.foot||!(agl<LOW)?own_:{hull:civRaised(own_.hull,agl,at,m.steep),margin:own_.margin};jump=size([at[0]-m.at[0],at[1]-m.at[1],at[2]-m.at[2]])
  if(GUIDE){
    const l=size(wish),can=l>12&&!p.foot&&!(agl<12)&&p.autoLevel!==false,d=can?[wish[0]/l,wish[1]/l,wish[2]/l]:null
    // Whoever steers against it, or steers briskly anywhere, has the ship to himself: for a second after that nothing is bent
    if(can&&m.aim){const t=[d[0]-m.aim[0],d[1]-m.aim[1],d[2]-m.aim[2]],k=size(m.lean??[0,0,0]);if(size(t)>.5*dt||k>.02&&dot(t,m.lean)/k<-.04*dt)m.hands=1;else m.hands=Math.max(0,(m.hands??0)-dt)}m.aim=d
    if(!can||m.hands>0)m.to=null
    else if(m.turn===now||m.turn===-1&&spent<WORK){m.to=search(city.course(at,m.fit??SHIP),d,l,at,m.to,w=>{spent+=w;m.guided=(m.guided??0)+w});civLoad.led=(civLoad.led??0)+(m.to?1:0)}
    // Like a sprung, well damped rudder: it starts from rest and ends at rest, and never turns the course by more than about 25 degrees a second
    const to=m.to??[0,0,0],w=m.hands>0?9:4.5,step=Math.min(dt,.05);m.lean??=[0,0,0];m.sway??=[0,0,0];for(let i=0;i<3;i++)m.sway[i]+=(w*w*(to[i]-m.lean[i])-2*w*m.sway[i])*step
    const pull=size(m.sway),most=m.hands>0?1.2:.44;if(pull>most)for(let i=0;i<3;i++)m.sway[i]*=most/pull;for(let i=0;i<3;i++)m.lean[i]+=m.sway[i]*step
    if(can&&size(m.lean)>1e-3){const e=dot(m.lean,d),s=[m.lean[0]-e*d[0],m.lean[1]-e*d[1],m.lean[2]-e*d[2]],v=lean(d,s);for(let i=0;i<3;i++)wish[i]=v[i]*l;m.bent=true}else m.bent=false
  }
  let x=wish,y=own
  if(m.turn!==-1&&jump>200){m.turn=-1;m.walls=[];m.free=[]}            // put somewhere else: like new
  if(m.turn===-1&&spent>=WORK){if(off>.5*pace)return target;m.at=at}   // new, but the round is full: half a second before our first building he may simply fly on
  if(spent>=WORK||(m.turn!==-1&&m.turn!==now)){                        // not his turn
    civLoad.held++;m.age++;x=within(x,m.walls,slow);y=within(y,m.walls,brisk)
    const e=[at[0]-m.at[0],at[1]-m.at[1],at[2]-m.at[2]],room=m.tight?.05:.4*shape.margin
    const fits=(v,k)=>{const q=[e[0]+v[0]*dt*k,e[1]+v[1]*dt*k,e[2]+v[2]*dt*k];if(size(q)<=room)return true;for(const f of m.free){const s=dot(q,f.d);if(s>=-room&&s<=f.way&&size([q[0]-s*f.d[0],q[1]-s*f.d[1],q[2]-s*f.d[2]])<=room)return true}return false}
    const cut=v=>{if(fits(v,1))return v;let lo=0,hi=1;for(let i=0;i<7;i++){const k=(lo+hi)/2;if(fits(v,k))lo=k;else hi=k}return [v[0]*lo,v[1]*lo,v[2]*lo]}
    x=cut(x);y=cut(y)
  }else{
    if(tight)shape=m.fit=fit(city,at);
    civLoad.looked++;const q=city.course(at,shape);q.movers=movers(p);const walls=[],free=[];let cost=0,near
    const look=v=>{const l=size(v);if(l<1e-4)return null;const d=[v[0]/l,v[1]/l,v[2]/l];for(const f of free)if(dot(f.d,d)>.999999)return f.wall
      const reach=Math.min(15000,Math.max(12,1.45*l)),h=q.predict(d,reach,l);cost+=q.work;const wall=h&&{n:h.normal,at,gap:Math.max(0,-(h.distance-1e-3)*dot(d,h.normal)),margin:shape.margin,inner:false};if(wall&&wall.gap<.5*shape.margin)wall.inner=(near??=q.clearance(.01))<0;free.push({d,way:h?h.distance:reach,wall});if(wall)walls.push(wall);return wall}
    const over=(v,w,most)=>-dot(v,w.n)/most(w),short=(v,w,most)=>{const k=over(v,w,most);return k>1?[v[0]/k,v[1]/k,v[2]/k]:v}
    for(let i=0;;i++){const w=look(x);if(!w||over(x,w,slow)<=1.001)break
      if(i===2){x=short(x,w,slow);break}
      // Straight at a wall: stop before it, don't be led away along it (as forecast() does)
      const l=size(x),f=-dot(x,w.n)/l;x=within(wish,walls,slow);if(f>.983){const k=slow(w)/(f*l),t=Math.min(1,(f-.983)/.016);for(let j=0;j<3;j++)x[j]+=(wish[j]*k-x[j])*t}}
    y=within(y,walls,brisk);const w=look(y);if(w)y=short(y,w,brisk)
    spent+=cost;m.cost=.7*(cost+(m.guided??0))+.3*m.cost;m.guided=0;m.walls=walls;m.free=free;m.at=at;m.age=0;m.turn=0
    m.steep=1;if(agl<4){const l=size(at);for(const w of walls){const k=dot(w.n,at)/l;if(k>.7&&w.gap<.5)m.steep=Math.min(m.steep,k)}}     // the slope he rests on, for the next look
    m.near=walls.reduce((g,w)=>Math.min(g,w.gap),100);m.tight=m.near<.6*shape.margin
  }
  // Safety net: who steers for a second and gets nowhere, or wants up and does not rise, may pass upwards through anything: for 1.5 s, and on until nothing is over him any more
  const l=size(at),u=[at[0]/l,at[1]/l,at[2]/l],up=dot(wish,u)>.3&&dot(wish,u)>NET*size(wish)&&(!city.deck||!p.keys||p.keys.has('Space'))      // he really wants up: a ship flying along under a bridge with its nose a little high must not be lifted through it
  if(size([at[0]-m.spot[0],at[1]-m.spot[1],at[2]-m.spot[2]])>.3){m.spot=at;m.still=0}else m.still=size(wish)>.3?m.still+dt:0
  if(!up||l-m.low>.3){m.low=l;m.pressed=0}else{m.pressed+=dt;if(l<m.low)m.low=l}
  if(m.still>1||m.pressed>1)m.loose=1.5
  if(m.loose>0){
    m.loose-=dt;if(m.loose<=0&&(city.course(at,FOOT).predict(u,60,1)||(city.nearest(at,.8)?.gap??1)<.7))m.loose=.2
    if(up){const lift=(v,w)=>{const a=dot(w,u),b=dot(v,u);return a>b?[v[0]+u[0]*(a-b),v[1]+u[1]*(a-b),v[2]+u[2]*(a-b)]:v};x=lift(x,wish);y=lift(y,own)}
  }
  if(city.deck)[x,y]=onDeck(city,p,m,at,x,y,dt)
  m.speed=size(y)
  if(x!==wish||m.bent)target=[x[0]*1e-6,x[1]*1e-6,x[2]*1e-6]
  if(y!==own)p.velocity=[y[0]*1e-6,y[1]*1e-6,y[2]*1e-6]
  return target
}
// PERI_CIV_CLOCK=1, for tests: civLoad.longest and civLoad.sum are milliseconds spent in here
const timed=(...a)=>{const t=performance.now(),r=guard(...a),k=performance.now()-t;civLoad.sum=(civLoad.sum??0)+k;civLoad.longest=Math.max(civLoad.longest??0,k);return r}
export const civGuard=cities.length?(process.env.PERI_CIV_CLOCK==='1'?timed:guard):null
