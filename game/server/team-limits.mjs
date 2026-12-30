import {acceptsProof} from './bank-frame-state.mjs'
import {standbyHelpers} from './bank-render-routing.mjs'
// How many machines may draw for ONE player: his own minimum and maximum, 1 to 128, from the menu of the page (web/flight.js, bindMachines).
// cfg.vmChoice: true switches it on. Off (default): limitTeams gives null, mayDraw always true, nobody is told anything, every decision is the one made without this file.
// On, and the player has chosen nothing: his pictures are made exactly as without it; only the machines whose pixels were used are counted and told to his page.
// Nothing from the page is trusted: two whole numbers in range or it is ignored; the newest wish is taken when a picture is ordered, at most every 150 ms.
import {helpers as physicalHelpers} from './helpers.mjs'      // machines that only help with pieces: never in a strip's pool, so they are added here
export const TOP=128
const asleep=(n,t)=>n.supply?.until>t&&!n.supply.needed
const players=new Map()        // player number (view.me) -> what is known about him; c = his connection
let on=false
const whole=x=>Number.isInteger(x)&&x>=1&&x<=TOP
/** The page's message {vms:[min,max]} or {vms:0} (no choice, but the page has the controls). */
export function machineWish(c,x){
  if(x===0)c.vms={wish:null}
  // The page repeats a choice it cannot be sure of (after a handover that was called off): the same pair again is no new wish.
  else if(Array.isArray(x)&&x.length===2&&whole(x[0])&&whole(x[1])&&x[0]<=x[1]&&!(c.vms?.wish?.[0]===x[0]&&c.vms.wish[1]===x[1]))c.vms={wish:[x[0],x[1]]}
}
function known(c,t){
  let q=players.get(c.p.id);if(!q||q.c!==c)players.set(c.p.id,q={c,wish:null,at:-1e9,ids:null,drew:new Set(),last:null,lost:null,have:0,seen:t})
  return q
}
/** May this machine draw for this player? Asked by share.mjs for every helper. */
export const mayDraw=(who,n)=>{if(!on)return true;const l=players.get(who)?.ids;return l?l.has(n.id):!calledBack(n.id)}
// Machines a player's minimum has brought back although they rest: only for the players who asked for them, and only pieces, never a strip of their own.
export const calledBack=id=>{if(on)for(const q of players.values())if(q.back?.has(id))return true;return false}
/** Is this player's page still open and not paused? undefined = not known here (cfg.vmChoice off). */
export const here=who=>{if(!on)return undefined;const c=players.get(who)?.c;return !!c&&c.socket.readyState===1&&!c.pause}
/** Fewer machines than strips: polygons need one machine for each strip, so this player's pictures are drawn in strips. */
export const tooFew=who=>on&&!!players.get(who)?.few
// With automatic limits a worker may own a second strip. Keep tooFew()
// true so the scheduler sends its foreign work only with the first strip.
export const shareShortTeam=who=>on&&!!players.get(who)?.shortTeam
/** The player's own minimum, 1 = none chosen. */
export const least=who=>on&&players.get(who)?.wish?.[0]||1
// Compare accepted numbers, not message identity. Resends leave the same history.
export function teamChoice(who){
  const q=on&&players.get(who),x=q?.wish??q?.auto
  return x?x[0]*(TOP+1)+x[1]:0
}
/** The player changed his choice within the last 3 s: machines that are new to him get their part of the picture at once. */
export const newTeam=who=>on&&performance.now()-(players.get(who)?.turned??-1e9)<3000
/** One strip of a picture has gone to the player's page: these machines' pieces are in it. The number changes when the last strip of the picture is out. */
export function shown(who,run,frame,index,count,ids){
  const q=on&&players.get(who);if(!q)return
  const m=q.made??=new Map(),k=run+' '+frame,f=m.get(k)??m.set(k,{at:new Set(),ids:new Set()}).get(k)
  f.at.add(index);if(ids)for(const id of ids)f.ids.add(id);else f.unknown=true      // null: not known who drew it, then this picture gives no number
  if(f.at.size>=count){for(const o of m.keys()){m.delete(o);if(o===k)break}if(f.unknown)q.lost??=performance.now();else{q.newest=f.ids;q.lost=null}}      // older ones that never got whole go with it
  else if(m.size>8)m.delete(m.keys().next().value)
}
/** Whole pictures (JPEG): the pixels of this machine were used. */
export function drew(who,id){if(on)players.get(who)?.drew.add(id)}
const swift=n=>(n.cores||1)*(n.partPace??1)      // measured: partPace falls where a machine takes longer than its share of the picture
// cfg.shareRows.poly.autoMost: every player who has chosen nothing gets at most that many machines, never fewer than his strips. The page is told of it as the automatic limit, not as a choice.
function automatic(cfg,t){
  const N=cfg.shareRows?.poly?.autoMost;let active=0;if(whole(N))for(const q of players.values())if(t-q.seen<3000)active++
  for(const q of players.values()){
    q.alone=active===1;const n=!q.wish&&t-q.seen<3000?Math.min(TOP,Math.max(N,q.strips??0)):0
    if(n===(q.auto?.[1]??0))continue
    q.auto=n?[1,n]:null;q.out=null;q.slow=null;if(q.wish)continue
    q.turned=performance.now();if(!n){q.ids=null;q.back=null;q.few=false;q.c.vmFloor=undefined}else q.few=false
  }
}
// The slowest of his machines goes for a clearly faster one: rarely and one at a time, so the layout does not jump.
function exchange(q,c,all,most,t){
  if(!q.ids||t-(q.changed??-1e9)<5000)return
  if(q.out&&all.filter(n=>!q.out.has(n.id)).length<most)q.out=null
  const strips=new Set(c.tiles?.parts?.map(p=>p.node?.id));let worst=null,best=null
  for(const n of all)if(q.ids.has(n.id)){if(!strips.has(n.id)&&(!worst||swift(n)<swift(worst)))worst=n}else if(!q.out?.has(n.id)&&(!best||swift(n)>swift(best)))best=n
  if(!worst||!best||swift(best)<1.5*swift(worst)){q.slow=null;return}
  if(q.slow?.id!==worst.id){q.slow={id:worst.id,at:t};return}
  if(t-q.slow.at<3000)return
  (q.out??=new Set()).add(worst.id);q.ids.delete(worst.id);q.ids.add(best.id);q.slow=null;q.changed=t;q.changes=(q.changes??0)+1
}
/** Once for every round of orders, before anything is decided. null = switched off. */
// all: also the machines that rest or whose way is slow. there: every connected one.
export function limitTeams(pilots,pool,cfg,t,all=pool,there=null){
  const helpers=standbyHelpers(physicalHelpers)
  on=cfg.vmChoice===true;if(!on)return null
  const own=cfg.shareRows?.not??[],able=pool.filter(n=>!own.includes(n.id)),usable=able.length?able:pool      // the gateway's own machine only if there is no other
  const crew=helpers.size?[...helpers.values()].filter(n=>n.shares&&!n.sock.destroyed&&!n.syncing&&!own.includes(n.id)&&!(n.skipUntil>t)):[]
  // Helpers whose program has another mark than most strip machines get no piece now: connected, but not available.
  const marks_=new Map();if(crew.length)for(const n of usable)if(n.print)marks_.set(n.print,(marks_.get(n.print)??0)+1);const mark_=[...marks_].sort((a,b)=>b[1]-a[1])[0]?.[0],fit=mark_?crew.filter(n=>!n.print||n.print===mark_):crew
  for(const c of pilots){
    const q=known(c,t),wish=c.vms?.wish??null;q.seen=t
    if(wish!==q.wish&&t-q.at>=150){q.wish=wish;q.at=t;q.turned=performance.now();if(!wish){q.ids=null;q.back=null;q.few=false;c.vmFloor=undefined}}
    {const l=q.newest??(q.drew.size?q.drew:null);if(l){q.last=l.size;if(l===q.drew)q.lost=null;let k=0;for(const g of [there??all,helpers.values()])for(const n of g)if(l.has(n.id))k+=n.cores||0;q.vcpu=k}q.newest=null;q.drew=new Set()};q.have=usable.length+fit.length;q.able=[...usable,...fit].map(n=>n.id);if(there)q.connected=there.filter(n=>!own.includes(n.id)).length+[...helpers.values()].filter(n=>!n.sock.destroyed).length;q.strips=c.tiles?.count??0
    if(q.wish)q.few=Math.min(q.wish[1],usable.length)<q.strips
  }
  automatic(cfg,t)
  return {pick,wide,has:c=>{const q=players.get(c.p.id);return !!(q?.wish??q?.auto)}}
  // The player's machines for this picture, out of those the gateway would give him anyway (base): whoever drew for him stays, then those with the fewest other players and orders.
  function pick(c,base){
    const q=players.get(c.p.id),wish=q?.wish??q?.auto;if(!wish)return base
    const auto=!q.wish&&q.alone,quick=n=>auto?swift(n)/1e3:0      // his own choice: exactly as before
    const marks=new Map();if(crew.length)for(const n of base)if(n.print&&usable.includes(n))marks.set(n.print,(marks.get(n.print)??0)+1)
    const mark=[...marks].sort((a,b)=>b[1]-a[1])[0]?.[0],mates=mark?crew.filter(n=>!n.print||n.print===mark):crew      // helpers with another program get no pieces in his pictures (share.mjs): never counted among his machines
    if(auto)exchange(q,c,[...base.filter(n=>usable.includes(n)),...mates.filter(n=>!asleep(n,t))],wish[1],t);const out=auto&&q.out?.size?q.out:null
    const list=base.filter(n=>usable.includes(n)&&!out?.has(n.id)),from=list.length?list:base,most=Math.min(wish[1],from.length)
    const others=new Map();for(const o of players.values())if(o!==q&&o.ids&&t-o.seen<3000)for(const id of o.ids)others.set(id,(others.get(id)??0)+1)
    const strips=new Set(c.tiles?.parts?.map(p=>p.node.id)),prints=new Map();for(const n of from)if(n.print)prints.set(n.print,(prints.get(n.print)??0)+1)
    const main=[...prints].sort((a,b)=>b[1]-a[1])[0]?.[0],value=n=>(q.ids?.has(n.id)?8:0)+(strips.has(n.id)?4:0)-2*(others.get(n.id)??0)-(n.jobs.size?1:0)+(main&&n.print===main?32:0)+quick(n)
    const team=most<from.length?from.map(n=>[value(n),n]).sort((a,b)=>b[0]-a[0]||a[1].id-b[1].id).slice(0,most).map(x=>x[1]):from,ids=new Set(team.map(n=>n.id))
    // Fewer than his minimum: the resting and slow-path machines come back, the least burdened first. Also those supply.mjs keeps in the pool although they rest: share.mjs would leave them out. A machine that comes back starts with the speed its host leaves it; from then on its own times count.
    const add=mates.length?mates.filter(n=>!asleep(n,t)&&!out?.has(n.id)).map(n=>[(q.ids?.has(n.id)?8:0)-2*(others.get(n.id)??0)+quick(n),n]).sort((a,b)=>b[0]-a[0]||a[1].id-b[1].id).slice(0,Math.max(0,wish[1]-team.length)).map(x=>x[1]):[];for(const n of add)ids.add(n.id)
    const rests=n=>n.supply?.until>t&&!n.supply.needed,lack=wish[0]-add.length-team.filter(n=>!rests(n)).length,more=lack>0?[...team.filter(rests),...all.filter(n=>!ids.has(n.id)&&!own.includes(n.id)&&!from.includes(n)),...mates.filter(n=>asleep(n,t))].map(n=>[n.supply?.until>t?n.supply.mean:0,n]).sort((a,b)=>a[0]-b[0]||a[1].id-b[1].id).slice(0,lack):[],back=new Set(more.map(x=>x[1].id))
    for(const [stolen,n] of more){ids.add(n.id);if(stolen&&!q.back?.has(n.id))n.partPace=Math.max(.3,(n.partPace??1)*(1-stolen))}
    if(ids.size>wish[1])for(const n of team.filter(n=>rests(n)&&!back.has(n.id)).sort((a,b)=>b.supply.mean-a.supply.mean)){if(ids.size<=wish[1])break;ids.delete(n.id)}
    q.back=back
    q.ids=ids;q.few=team.length<q.strips
    q.shortTeam=auto&&q.strips===12&&team.length>=8&&q.few&&team.every(n=>n.shares&&acceptsProof(n)&&n.print===team[0].print)
    // The minimum never takes from another player: with several of them drawing, at most an even share.
    let active=0;for(const o of players.values())if(t-o.seen<3000)active++
    c.vmFloor=Math.max(1,Math.min(wish[0],team.length,active>1?Math.floor(usable.length/active):TOP))
    if(!q.few&&cfg.shareRows?.poly?.part)c.vmFloor=Math.max(c.vmFloor,Math.min(q.strips,team.length))      // polygons want one strip on each machine
    return base.filter(n=>ids.has(n.id))
  }
  // Second machines for a late strip: never outside the team of a player who has chosen.
  function wide(items,list){return list?.filter(n=>items.every(x=>mayDraw(x.c.p.id,n)))}
}
// ---- Whose machine is it? With several players drawing in polygons every strip machine belongs to one of them (step20-homes). A strip blocks its machine until the last piece from elsewhere is in:
// if A waited in one player's strip for B, and B in another player's strip for A, both would stand still until the patience is over. With one player nothing here happens.
const homes=new Map(),lots=new Map()       // machine -> player; player -> {c, seen, list: machines he may have, need: thread-ms of his picture, w: his part of all, turn}
let costOf_=()=>null,parted=-1e9
/** share.mjs tells what a player's picture costs (thread-ms). */
export const costBy=f=>{costOf_=f}
/** The player this strip machine belongs to; undefined = only one player, or it belongs to nobody. */
export const homeOf=id=>lots.size>1?homes.get(id):undefined
/** A player's part of all machines, 1 = an even share. The machines without strips are dealt by it too. */
export const partOf=who=>lots.size>1?(lots.get(who)?.w??1):1
let company_=false
/** Have there ever been several players? From then on a machine can hold several strips, also for a while after the others left. */
export const company=()=>company_
const drawing_=(e,t)=>e.c.tiles?.live&&!e.c.pause&&e.c.socket?.readyState===1&&t-e.seen<6000
// Something of another player is still on this machine or waits for it: a strip put there now would wait behind it.
function taken(n,who){
  if(n.partNext&&n.partNext.part?.who!==who||n.partNow&&n.partNow.who!==who)return true
  for(const j of n.jobs.values())if(j.owners?.some(w=>w!==who))return true
  return false
}
/** The machines for this player's strips; null = as without this (one player). allowed = all he may have. */
export function ownMachines(c,allowed,cfg,t){
  try{return own_(c,allowed,cfg,t)}catch(e){if(!(faults_++))console.error('Own machines:',e?.stack??e);return null}      // an error here must never stop the pictures: then as without it
}
let faults_=0
function own_(c,allowed,cfg,t){
  if(!cfg.shareRows?.poly?.part||!c.tiles||c.side||c.owner||!allowed.length)return null
  const who=c.p.id,before=lots.size;let e=lots.get(who);if(!e)lots.set(who,e={w:1,need:0,turn:true});let left=false
  e.c=c;e.seen=t;e.list=allowed.filter(n=>!cfg.shareRows.not?.includes(n.id));if(!e.list.length)e.list=allowed
  for(const [k,x] of lots)if(k!==who&&!drawing_(x,t)){lots.delete(k);left=true;for(const [n,w] of homes)if(w===k)homes.delete(n)}
  // A previous picture can win on another machine while its original order stays in the queue.
  // The head has had the same 1.5 s as rescue.again allows. Do not add a new picture there
  // when another permitted strip machine is making progress. Keep the assigned homes.
  // A machine that is out of work (n.probe) holds no strip either, as long as there are enough others for one strip each: the slowest go first.
  const had=allowed.length,idle=allowed.filter(n=>n.probe).sort((a,b)=>(b.probe.far??99)-(a.probe.far??99)).slice(0,Math.max(0,had-(c.tiles.parts?.length??had)));if(idle.length)allowed=allowed.filter(n=>!idle.includes(n))
  const live=company_||lots.size>1?allowed.filter(n=>{const j=n.jobs.values().next().value;return !j||!(t-(j.begun??j.start)>1500)}):allowed
  if(lots.size<2){homes.clear();e.w=1;return live.length&&live.length<had?live:null}
  if(live.length)allowed=live
  company_=true;divide(t,left||lots.size!==before)
  const own=allowed.filter(n=>homes.get(n.id)===who)
  if(!own.length){const l=[...allowed].sort((a,b)=>a.id-b.id);return [l[[...lots.keys()].sort((a,b)=>a-b).indexOf(who)%l.length]]}      // more players than machines: one machine for all his strips
  return own
}
function divide(t,anew){
  const L=[...lots.entries()].sort((a,b)=>a[0]-b[0]),all=new Map();for(const [,e] of L)for(const n of e.list)if(!n.sock.destroyed&&!n.syncing&&(!asleep(n,t)||calledBack(n.id)))all.set(n.id,n)
  const N=all.size,can=new Map(L.map(([w,e])=>[w,new Set(e.list.map(n=>n.id))]))
  // By need: then all pictures take about the same time. Nobody gets less than half of an even share, however cheap his picture is.
  if(anew||t-parted>=2000){parted=t
    for(const [w,e] of L){const v=costOf_(w);if(v>0)e.need=e.need&&!anew?.7*e.need+.3*v:v}
    const known=L.map(([,e])=>e.need).filter(v=>v>0),mean=known.length?known.reduce((a,b)=>a+b)/known.length:1,x=L.map(([,e])=>e.need||mean),sum=x.reduce((a,b)=>a+b),k=L.length
    let y=x.map(v=>Math.max(.5,k*v/sum));for(let i=0;i<8;i++){const over=y.reduce((a,b)=>a+b)-k,big=y.reduce((a,v)=>a+Math.max(0,v-.5),0);if(over<1e-6||big<1e-6)break;y=y.map(v=>Math.max(.5,v-over*Math.max(0,v-.5)/big))}
    L.forEach(([,e],i)=>{if(anew||Math.abs(y[i]-e.w)>.15*e.w)e.w=y[i]})}
  const want=new Map();{let rest=N;const s=L.reduce((a,[,e])=>a+e.w,0),r=L.map(([w,e])=>{const v=N*e.w/s,cap=can.get(w).size,q=Math.min(cap,Math.max(N>=L.length?1:0,Math.floor(v)));rest-=q;return [w,q,v-q,cap]});while(rest>0){const b=r.filter(z=>z[1]<z[3]).sort((a,b)=>b[2]-a[2]||a[0]-b[0])[0];if(!b)break;b[1]++;b[2]--;rest--}while(rest<0){const b=r.filter(z=>z[1]>1).sort((a,b)=>b[1]-a[1])[0];if(!b)break;b[1]--;rest++}for(const [w,q] of r)want.set(w,q)}
  const has=new Map(L.map(([w])=>[w,0])),strips=new Map(L.map(([w,e])=>[w,new Set(e.c.tiles.parts.map(p=>p.node?.id))]));for(const [id,w] of homes)if(all.has(id)){if(can.get(w)?.has(id))has.set(w,has.get(w)+1);else homes.delete(id)}
  const short=w=>want.get(w)-has.get(w)
  for(const n of [...all.values()].filter(n=>!homes.has(n.id)).sort((a,b)=>a.id-b.id)){      // new or back without a home: to whoever lacks most, a machine that holds his strip first
    let b=null,v=-1/0;for(const [w] of L)if(can.get(w).has(n.id)){const x=short(w)+(strips.get(w).has(n.id)?.5:0);if(x>v){v=x;b=w}}if(b!==null){homes.set(n.id,b);has.set(b,has.get(b)+1)}}
  // A machine that only rests keeps its home, so a small difference stays; a new player, somebody without any machine or a clear difference is put right at once.
  const bear=anew?0:Math.floor(.15*N/L.length)
  for(let i=0;i<N;i++){const to=L.map(([w])=>w).sort((a,b)=>short(b)-short(a)||a-b)[0];if(!(short(to)>bear||has.get(to)===0&&want.get(to)>0))break
    let m=null,v=-1/0;for(const [id,w] of homes)if(w!==to&&all.has(id)&&can.get(to).has(id)&&has.get(w)>1){const x=(taken(all.get(id),to)?0:20)+10*Math.min(3,-short(w))+(strips.get(to).has(id)?2:0)-(strips.get(w).has(id)?3:0);if(short(w)<0||has.get(to)===0){if(x>v){v=x;m=id}}}
    if(m===null)break;const w=homes.get(m);homes.set(m,to);has.set(w,has.get(w)-1);has.set(to,has.get(to)+1);moved_++}
}
let moved_=0
/** For the tests and the health page. */
export const homesNow=()=>({players:lots.size,moved:moved_,faults:faults_,parts:Object.fromEntries([...lots].map(([w,e])=>[w,[[...homes.values()].filter(x=>x===w).length,+e.w.toFixed(2),Math.round(e.need)]]))})
/** Every 250 ms: tells the page what is so, only when it changed. Off: the page hides the controls again. */
export function tellMachines(pilots,cfg){
  on=cfg.vmChoice===true
  if(!on){players.clear();for(const c of pilots)if(c.vmsTold){c.vmsTold='';c.vmFloor=undefined;say(c,'{"machines":0}')}return}
  for(const [id,q] of players)if(!pilots.has(q.c))players.delete(id)
  for(const c of pilots)if(c.vms&&!c.pause){
    const q=players.get(c.p.id),m=JSON.stringify({machines:{top:TOP,have:q?.able?new Set([...q.able,...(q.back??[])]).size:0,connected:q?.connected??q?.have??0,drew:q?.last??0,known:!!q&&q.last!==null&&!(q.lost!==null&&performance.now()-q.lost>1000),vcpu:q?.vcpu??0,strips:q?.strips??0,set:q?.wish??null,...(q?.auto&&!q.wish?{auto:q.auto}:{})}})
    if(m!==c.vmsTold&&say(c,m))c.vmsTold=m
  }
}
function say(c,m){if(c.socket.readyState!==1||c.socket.bufferedAmount>65536)return false;c.socket.send(m);return true}
