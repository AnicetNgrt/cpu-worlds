import {preparePiece,frameStats,declined,acceptedState,fitsProof} from './bank-frame-state.mjs'
import {sharingNodes} from './bank-render-routing.mjs'
// share.mjs   one piece, several machines, everything through the gateway (cfg.shareRows, off by default; the workers need PERI_SHARE=1).
// An empty machine helps at once with the piece that has the longest rest. The owner decides which rectangles it lets go (it keeps one per thread),
// the helper sends each finished rectangle, the gateway hands it to the owner. The helper is never booked: its own next order goes out as always and ends the help.
// Not while the camera stands still, not with another state of the world (weather, movements) on the helper than the owner had, never for a piece in a queue.
import {performance,monitorEventLoopDelay} from 'node:perf_hooks'
import {both} from './helpers.mjs'
import {shareShortTeam,least,calledBack,mayDraw,tooFew,newTeam,teamChoice,here,homeOf,partOf,costBy,homesNow,company} from './team-limits.mjs'      // cfg.vmChoice: a player's own minimum and maximum
import {areas,UX,UN,outline,fit,settle,enough,CELL,W as GW,H as GH,split,slowest,howMany} from './polys.mjs'
import {freshness} from './jumpheat.mjs'
import {learnTimes,carryHeat,meanEnd} from './heat.mjs'
import {mendMap,soundCosts,soundTime,soundUnits,mending} from './costmend.mjs'
import {CELL as PC,newHeat,learn as learnHeat,start as firstSites,balance as level,resize as sites,polygons as outlines,assign as whoOf,cut as cutHeat,rectOf} from './polypart.mjs'
import {statesFor,drawsSame,drawnBus,undrawnFrom,differs} from './solverbus.mjs'
import {worldSecond} from './clock.mjs'
import {advanceMixed} from './mixstep.mjs'
import {advanceMixed as advanceQuick} from './quickstep.mjs'
import {owes} from './supply.mjs'
import {turned,unpack as openPiece,list as oldViews,pixels as opened,matrix as viewMatrix,shift as viewShift} from './turn.mjs'
import {createRequire} from 'node:module'
import {tellHoles} from './holes.mjs'
import * as guard from './guard.mjs'
import {createHash} from 'node:crypto'
import {readFileSync} from 'node:fs'
let turnAll=null,packPiece=null,packSeen=false;const packRoom=Buffer.allocUnsafeSlow(8192),TURNALL='5df952825fae598d89920262ae42053b564a7f38023d895c68012b99e1711b3e'      // the file's sum is checked first: loading half a file would kill this process, not throw
try{const f=new URL('./turnall.node',import.meta.url),k=createHash('sha256').update(readFileSync(f)).digest('hex');if(k!==TURNALL)throw Error('the file is not the one that belongs here');({turnAll,packPiece}=createRequire(import.meta.url)('./turnall.node'))}catch(e){console.error('turnall.node not loaded, pieces are turned one by one:',e?.message?.split('\n')[0])}
import {appendFile,writeFile,rename,mkdirSync} from 'node:fs'
let tileLog=[]                                                            // only with PERI_TILE_LOG=FILE (lab): one line per strip, when what was handed out and drawn
const MAGIC=0x31524850,WORD=0x31485350,PART=0x40000000,WHO=0xffffff,CLOCK=0xfffffe,CALL=0xfffff0,WANT=1,LANDED=2,BACK=3
const HALF=0x01000000      // in the third word of a finished rectangle and in the name of a landed one: its pixels are 4:2:0, half the bytes (PERI_SHARE_HALF=1 on the machines)
const PACK=0x02000000      // beside HALF only: the same 4:2:0 pixels, packed without loss (PERI_SHARE_PACK=1 on the machines); opaque here, at least one byte and shorter than the plain form
const ms=()=>performance.now(),TILE_LOG=process.env.PERI_TILE_LOG
// A worker that can share offers this name when it connects. Others are never asked: an older program would hang up. It also shows once which program and
// settings it draws with; only machines that agree finish each other's pieces, so a change of version one by one is safe.
export const rowsProtocol='peri-worker-4'
export const sharing={pieces:0,asked:0,empty:0,lists:0,handed:0,passed:0,late:0,back:0,bytes:0,world:0,alone:0,busy:0,braked:0,crowded:0,brakes:0,load:0,
  // How long pieces took: with help, without it because the empty machines were too busy with own players (restMs = from the first refusal on; machines = how many were refused), without it for any other reason.
  took:{helped:{n:0,ms:0},refused:{n:0,ms:0,restMs:0,machines:0},other:{n:0,ms:0}},
  used:{n:0,drawnMs:0,ageMs:0,first:0,wayMs:0},spoilt:{n:0,drawnMs:0,ageMs:0,first:0,wayMs:0}}
const open=new Map()
// Count only valid arrivals with an unchanged receiver. Each time is in ms.
function stripReceived(p,h,now,duration){
  const part=p.part
  if(!part||part!==h.part||part.closed||part.nobody)return
  h.passedAt=p.deliveredAt=now
  part.longestHelp=Math.max(part.longestHelp||0,Math.min(800,duration))
}
// Only a live, single-stream strip can delay a speculative duplicate.
// Ignore other views, completed jobs, stale sockets and unrelated frames.
export function activeStrip(home,v,stream){
  if(!Number.isSafeInteger(stream)||!Number.isSafeInteger(v?.frame)||v.me==null||
     home.sock.destroyed||home.syncing)return null
  for(const [id,job] of home.jobs){
    const p=open.get(id)
    if(p&&p.node===home&&p.job===job&&p.who===v.me&&p.frame===v.frame&&p.stream===stream&&
       !p.other&&p.part&&!p.part.closed&&!p.part.nobody)return p
  }
  return null
}
            // owner's order number -> piece
const clocks=new Map()          // owner's order number -> what each rectangle took on the owner, as the machine sent it
const helps=new Map()           // helper's order number -> help
const usual=new Map()           // video stream -> how long its piece took last time, ms
const alone_=new Map()          // video stream -> how long it would have taken without help, about (cfg.slow)
let cfg=null,nodes=null,number=0x70000000,timer=null
// The gateway's settings as they are NOW, not as they were when the piece was ordered: a machine can be taken out in the middle of a picture (main.mjs sets this once).
let settingsNow=()=>null
export const shareSettings=f=>{settingsNow=f;undrawnFrom(()=>f()?.shareRows)}
// May this machine draw for others? Not one that the masks leave out, that cfg.shareRows.not names (the gateway's own machine), that rests because its host takes processor time, or that was set aside after a failure.
function may(n,t){
  if(n.aside!==undefined)return false      // set apart for the wide coarse picture (surround.mjs)
  const c=settingsNow()??last??{},rows=c.shareRows??cfg
  return (n.helper||!(c.mask?.length&&!c.mask.includes(n.id))&&!(c.regionMask?.length&&!c.regionMask.includes(n.id)))&&!rows?.not?.includes(n.id)&&(!(n.supply?.until>t)||n.supply.needed||calledBack(n.id))&&!(n.skipUntil>t)&&!owes(n,c,t)&&!n.probe
}
// The brake: once the gateway's one thread was at work for more than cfg.load of the last half second, nobody is asked for help; again only after cfg.calm ms in a row below cfg.free.
// Sharing then only gets less, the gateway not slower. cfg.brake:true holds it on (for tests).
let last=null,mark=null,share=0,held=false,easy=0
function loaded(t){
  if(!mark)mark={t,u:performance.eventLoopUtilization()}
  else if(t-mark.t>=500){
    share=performance.eventLoopUtilization(mark.u).utilization;mark={t,u:performance.eventLoopUtilization()};sharing.load=Math.round(100*share)/100
    if(share>(cfg.load??.7)){if(!held)sharing.brakes++;held=true;easy=0}
    else if(held){if(share<(cfg.free??.5))easy||=t;else easy=0;if(easy&&t-easy>=(cfg.calm??3000))held=false}
  }
  return held||cfg.brake===true
}
// Several players at once: the machines without own work are few and belong to the next picture. Two players in the lab: one place gained, the other lost 12 to 16 %.
// So help is only given while at most cfg.players (1) players had pictures drawn within the last cfg.crowd (3000) ms; from the first order of one more on nobody is asked.
const drawnFor=new Map()
function crowded(t){
  for(const p of open.values())if(p.who!==undefined)drawnFor.set(p.who,t)               // whose picture is still being drawn counts, however long it takes
  for(const [who,at] of drawnFor)if(t-at>(cfg.crowd??3000))drawnFor.delete(who)
  return (!company()||!cfg.poly?.part)&&drawnFor.size>(cfg.players??1)      // polygons: for any number of players
}
// Polygons have a limit of their own, cfg.poly.players: with more players drawing, every new picture goes out in the other method (its sharing, its own rescue rule), and polygons come back
// cfg.crowd ms after the last picture of the player too many, and with cfg.poly.calm (ms, off by default) only after that long without him: a player who waits for a late picture orders nothing either
// and must not count as gone. Who has any order open on a machine draws. Pictures already cut stay as they are. Without the setting nothing changes.
// The method belongs to the PICTURE: rescue.mjs asks with the players (who) and the settings (rows) once before the first order of a picture, for the race rule, and every field of it, also a raced
// one, keeps that answer to its end (method). Fields drawn without polygons for this reason are marked "other".
export function parts(who,rows){
  const c=rows??cfg,t=ms(),on=!!c?.poly?.part      // polygons for every player, however many there are and however few machines: team-limits.mjs gives each his own strip machines
  if(seen.size>256)seen.clear();for(const w of who??[])seen.set(w,t)
  if(on){
    for(const n of nodes?.values()??[])for(const j of n.jobs.values())for(const w of j.owners??[])seen.set(w,t)
    // Who has left (page closed, loaded anew, paused) counts no longer, at once, and nobody waits calm ms because of him: that wait is for a player who is still there.
    for(const [w,at] of seen)if(here(w)===false||t-at>(c.crowd??3000))seen.delete(w)
    polygon.together=Math.max(polygon.together??0,seen.size)
  }
  if(who){
    if(method.size>256)method.clear()
    let allowed=false
    for(const w of who){
      const use=on&&(company()||!tooFew(w)||shareShortTeam(w))
      method.set(w,use)
      if(use)allowed=true
    }
    if(who.length&&!allowed)return false
  }
  return on
}
// What a player's picture costs, thread-ms, by the costs learnt from it: the machines are divided by it.
export const teamCost=(who=>{const v_=views_.get(who),h=v_?.calm?v_.settled:v_?.learned;if(!h?.n)return null;const l=h.out;let v=0;for(let i=0;i<l.length;i++)v+=l[i];return v})
export const drawsPolygons=id=>!!cfg?.poly?.part&&method.get(id)!==false      // rest-fit.mjs: strip times say nothing about a layout while polygons share the work out
const seen=new Map(),method=new Map()      // player -> last order; player -> were polygons allowed when his newest picture began
const world=n=>JSON.stringify([n.activeFields??null,drawnBus(n)])
// cfg.shareRows.states (off by default): a helper whose trains and people are up to three steps ahead draws the same picture, it keeps the older states. Weather must be equal.
// Why a machine was refused: only the channels nobody draws in this game differ (closed), or the weather does too. Tries, and each strip once.
function refusal(n,p){
  const w=sharing.why??={closedTries:0,weatherTries:0,closedStrips:0,weatherStrips:0,strips:0},closed=JSON.stringify(n.activeFields??null)===p.fields&&!differs(n,p.bus)
  if(!p.refusedAt){p.refusedAt=true;w.strips++}
  if(closed){w.closedTries++;if(!p.refusedClosed){p.refusedClosed=true;w.closedStrips++}}else{w.weatherTries++;if(!p.refusedWeather){p.refusedWeather=true;w.weatherStrips++}}
}
const same=(n,p)=>{if(!fitsProof(n,p))return false;if(world(n)===p.world){if(JSON.stringify(n.bus??null)!==p.bus)sharing.freed=(sharing.freed??0)+1;return true}const ok=!!p.states&&JSON.stringify(n.activeFields??null)===p.fields&&drawsSame(n,p.states);if(ok)sharing.ahead=(sharing.ahead??0)+1;return ok}
// Membership is not a snapshot. A helper may have advanced along
// with the owner. Compare its state to the first order, not to the
// owner's current state (the requested transit pair may still be held).
const fits_=(n,part)=>same(n,part.first)
// polygon.otherState: strips in another state than their picture's first, by what differs, and how long they took from order to answer (before: each of them was drawn alone).
const stateKind=(p,o)=>p.fields!==o.fields?'weather':differs({bus:JSON.parse(p.bus)},o.bus)?'air':'city'
function stateTook(p){const l=polygon.otherState??={},k=l[p.otherState]??={n:0,ms:0,most:0},t=ms()-p.at;k.n++;k.ms+=t;if(t>k.most)k.most=Math.round(t)}
const note=(id,kind,ticket,data)=>{const b=Buffer.allocUnsafe(24+data.length);[MAGIC,id,0,data.length,WORD,(kind|ticket<<8)>>>0].forEach((x,i)=>b.writeUInt32LE(x>>>0,4*i));data.copy(b,24);return b}
const words=l=>{const b=Buffer.allocUnsafe(4*l.length);l.forEach((x,i)=>b.writeUInt32LE(x>>>0,4*i));return b}

// The share of time a machine spends on orders of its own players, over about the last second (cfg.busyOver ms). Above cfg.busy it is not asked for help, even when it is
// empty at this moment: helping costs extra processor time and must only use what the machine's own players leave.
function own(node,working){
  const t=ms(),keep=Math.exp(-(t-(node.loadAt??t))/(cfg?.busyOver??1000))
  node.ownLoad=(node.ownLoad??0)*keep+(node.working?1-keep:0);node.loadAt=t;node.working=working;return node.ownLoad
}
// World moments (view time t) a machine meets: orders holding several, orders sent while one with another moment is still open there, and the distance in ms. Counts only.
const seen_=sharing.moments={orders:0,mixed:0,beside:0,besideMs:0,most:0},held_=new Map()      // machine -> [[t, order count at sending]]
function moments(node,views){
  if(!views?.length)return;seen_.orders++;const T=new Set(views.map(v=>v?.t).filter(Number.isFinite));if(!T.size)return
  if(T.size>1)seen_.mixed++
  const l=node.jobs.size>1?held_.get(node.id)??[]:[],t=[...T][0],far=l.reduce((m,x)=>Math.max(m,Math.abs(x-t)),0);if(far>0){seen_.beside++;seen_.besideMs+=far*1e3;seen_.most=Math.max(seen_.most,Math.round(far*1e3))}
  l.push(...T);while(l.length>node.jobs.size+T.size)l.shift();held_.set(node.id,l)
}
// ---- for the wide coarse picture (surround.mjs)
/** How many machines may draw for this player (his share of them with several players), which these are, and which of them can be set apart now: without a strip of late, first the helpers, first those with nothing to do. null while no strip of his is open. */
export function wideTeam(who,crew){
  const t=ms();let p=null;for(const x of open.values())if(x.who===who&&(!p||x.at>p.at))p=x;if(!p||p.node.sock.destroyed)return null
  const strips=new Set(),with_=new Set();for(const [w,q] of views_){if(t-q.at<3000)with_.add(w);for(const s of q.strips?.values()??[])if(t-s.at<3000)strips.add(s.id)}
  const able=new Set(),free=[],home=homeOf(p.node.id)!==undefined
  for(const n of nodes.values()){
    const mine=crew.has(n);if(n.sock.destroyed||!n.shares||n.print!==p.node.print||!mine&&!may(n,t)||!mayDraw(who,n)||strips.has(n.id)||homeOf(n.id)!==undefined&&homeOf(n.id)!==who)continue
    able.add(n);if(!mine&&!n.syncing&&!n.jobs.size&&!n.partNext&&!n.help&&!n.queue?.length&&!n.partMute&&(n.partPace??1)>=.6)free.push(n)}
  return {of:(able.size+strips.size)/(home?1:Math.max(1,with_.size)),able,free:free.sort((a,b)=>(b.helper?1:0)-(a.helper?1:0)||(a.partNow?1:0)-(b.partNow?1:0)||b.id-a.id)}
}
/** Has this machine nothing at all in hand, by its own word? */
export const emptied=n=>!n.sock.destroyed&&!n.syncing&&!n.jobs.size&&!n.pieceOrders?.size&&!n.partNow&&!n.partNext&&!n.help&&!n.queue?.length
/** Does it draw the same world as the machines of this player's newest strips? */
export function alike(who,n){let p=null;for(const x of open.values())if(x.who===who&&(!p||x.at>p.at))p=x;return !p||n.print===p.node.print&&JSON.stringify(n.activeFields??null)===p.fields}
/** Called by pool.mjs with every order as it goes out. */
// Whatever goes wrong while the help for an order is planned must never keep the order itself back: pool.mjs sends it right after this, and its 15 s clock already runs. Before, an error here lost
// the field, and when the clock ended it cut off a machine in good health. Now the field goes out without help planned here, and the next layout starts afresh.
export function ordered(all,node,batch,job,packet,settings,views){
  try{orderedNow(all,node,batch,job,packet,settings,views);fillTold(batch)}
  catch(e){
    fillTold(batch);sharing.planFaults=(sharing.planFaults??0)+1;sharing.planFault=String(e?.message).slice(0,80);if(sharing.planFaults<4)console.error('Sharing: planning failed, the field is drawn without it:',e)
    const p=open.get(batch);if(p){p.part=undefined;p.away=undefined;p.self=null;if(node.sock.keptFor===p)speak(p);const q=views_.get(p.who);if(q)q.held=q.seat=q.sites=q.mix=undefined}
  }
}
function orderedNow(all,node,batch,job,packet,settings,views){
  node.aside=undefined      // a strip for a machine set apart for the wide picture: it belongs to the sharp one again, before anything is planned (surround.mjs lets it go)
  if(node.shares){node.ownAt=ms();own(node,true)}                                       // helpers are taken first from the machines that have been without own work the longest

  moments(node,views)
  const c=settings.shareRows
  if(c)for(const v of views??[])if(v?.me!==undefined){drawnFor.set(v.me,ms());seen.set(v.me,ms())}
  if(!c||!node.shares||!node.print||!job.direct||job.direct[0]?.emit||job.tiles.length!==1||packet.readUInt32LE(16)!==103||job.replies||job.replyMode)return
  if(c.still!==true&&views[0].still)return                            // averaging at rest belongs to the owner
  const cohort=sharingNodes(all,node,both)
  if(!cohort)return
  if(cohort instanceof Map && open.size && ![...open.values()].every(item=>cohort.get(item.node.id)===item.node))return
  nodes=cohort;cfg=c;last=settings;sharing.pieces++
  open.set(batch,{frame:views[0]?.frame,gaps:views[0]?.leftOut?.length?views[0].leftOut:null,firsts:views[0]?.firsts,waits:views[0]?.waits,shot:views[0]?.leftOut?views[0].frame:undefined,cam:views[0]?.pos&&views[0].forward&&views[0].up?[views[0].pos,views[0].forward,views[0].up,views[0].tanHalf]:null,who:views[0]?.me,second:worldSecond(views[0]?.t),node,batch,job,filled_:fillFor_===node&&!!node,packet:Buffer.from(packet),at:ms(),stream:job.direct[0].stream,first:!node.jobs.size,world:world(node),bus:JSON.stringify(node.bus??null),fields:JSON.stringify(node.activeFields??null),states:statesFor(node,worldSecond(views[0]?.t)),helpers:new Set(),asks:new Set(),no:new Set(),quiet:0,rate:0,left:null})
  if(c.poly?.part){const p=open.get(batch);const c0=columnViews.get(views[0]);if(c0&&c0.frame===p.frame)p.scope=c0
    else{const grid=pullViews.get(views[0]);if(grid&&grid.frame===p.frame)p.pullScope=grid}
    const info=directViews.get(views[0]);if(info&&info.frame===p.frame)p.direct=info.boxes;p.other=!(method.get(p.who)??parts())}
  if(c.poly){const p=open.get(batch),l=tilesOf(p.packet);if(l.length){p.tiles=l;if(c.poly.areas||c.poly.part)picture(p);if(process.env.PERI_TILE_LOG)p.log=[];strip(p);if(c.poly.part&&p.field&&!crowded(ms())&&!p.other)partStrip(p)}else sharing.poly.whole=(sharing.poly.whole??0)+1}      // an order without a strip size has no tiles to hand out
  if(c.quiet&&!open.get(batch).other)hushStates(open.get(batch))
  timer??=setInterval(calmly(look),c.every??4)
}
/** For the live picture of the load: every rectangle of a finished order as [x,y,w,h,us,machine], or null if the machine does not tell. Call before closed(). */
export function rectangles(batch,node){
  const b=clocks.get(batch),p=open.get(batch),by=p?.by
  if(!b)return null
  const l=[]
  for(let i=0,j=0;i+12<=b.length;i+=12,j++){
    const us=b.readUInt32LE(i+8)
    if(us===OLD)continue
    const x=b.readUInt16LE(i),y=b.readUInt16LE(i+2)
    // Use the same clipped corner as makers(). A zero on the owner clock
    // means the answer came from a helper. Unidentified pixels keep the plan.
    const k=p?.part?(Math.max(x,p.x0??0)|Math.max(y,p.y0??0)<<16)>>>0:j
    const maker=us?node.id:by?.get(k)?.[1]
    if(maker==null)continue
    l.push([x,y,b.readUInt16LE(i+4),b.readUInt16LE(i+6),us||by.get(k)[0],maker])
  }
  return l
}
// The machines whose pieces are in the visible part of this finished strip (not in its padding): for every piece the owner tells whether it drew it (time) or took it over (0). Kept pieces of an older picture count for nobody.
// null = not known: pieces were passed on but the owner told nothing, or it names a piece nobody is noted for. Never guessed.
function makers(p,node,told){
  if(!told?.length||told.length%12)return null
  const v=p.job.tiles[0].visible,l=new Set();let lost=0;const seen=(x,y,w,h)=>!v||x<v.x+v.w&&x+w>v.x&&y<v.y+v.h&&y+h>v.y
  // p.by names a polygon's piece by its corner inside the field (partLanded), so a piece that begins outside is looked up at the field's edge.
  for(let i=0,j=0;i+12<=told.length;i+=12,j++){const us=told.readUInt32LE(i+8),x=told.readUInt16LE(i),y=told.readUInt16LE(i+2);if(us===OLD||!seen(x,y,told.readUInt16LE(i+4),told.readUInt16LE(i+6)))continue
    const id=us?node.id:p.by?.get(p.part?(Math.max(x,p.x0??0)|Math.max(y,p.y0??0)<<16)>>>0:j)?.[1];if(id===undefined)lost++;else l.add(id)}
  if(lost){polygon.unmatched=(polygon.unmatched??0)+1;polygon.unmatchedPieces=(polygon.unmatchedPieces??0)+lost}      // left out, never guessed: the number can be too low by a machine with nothing else in the picture, never too high
  return l.size||!lost?l:null
}
/** The owner's picture is back, or its machine is lost. */
export function closed(batch,node,self=-1){
  const told=clocks.get(batch);clocks.delete(batch);if(told&&open.get(batch)?.tiles)open.get(batch).told=told
  if(node?.shares&&!node.jobs.size)own(node,false)
  const p=open.get(batch);if(!p)return
  if(guard.spots.size){if(p.filled_&&node)guard.filledDone(node,p.field&&[p.field[0],p.field[1],p.field[2]-p.field[0],p.field[3]-p.field[1]],p.cam,ms());else if(node)guard.stripDone(node,p.field&&[p.field[0],p.field[1],p.field[2]-p.field[0],p.field[3]-p.field[1]],p.cam,ms());else if(!p.node.sock.destroyed)guard.gaveUp(p.node)}
  if(node&&p.job.tiles.length===1&&told)for(let i=8;i+4<=told.length;i+=12)if(told.readUInt32LE(i)===OLD){p.job.tiles[0].undrawn=true;break}
  if(node&&p.job.tiles.length===1)Object.defineProperty(p.job.tiles[0],'makers',{value:makers(p,node,told),configurable:true})      // not enumerable: crop() copies the tile into the header for the page
  const twin=o=>o!==p&&o.who===p.who&&o.stream===p.stream&&o.node!==p.node
  // A losing contender can finish after the next picture has started.
  // Its close only settles the other contenders for its own picture.
  if(node){for(const o of open.values())if(twin(o)&&
      (!Number.isSafeInteger(p.frame)||!Number.isSafeInteger(o.frame)||p.frame===o.frame))o.past=true}      // this field is answered: whoever still draws it lost the race, and the next order for it is the next picture's
  else if(p.part&&!p.past&&![...open.values()].some(twin)&&(p.part.lost??=new Set()).add(p.stream)&&cfg?.poly?.forecast){const q=views_.get(p.who);if(q)(q.orphans??=new Set()).add(p.stream)}      // its machine is lost: see partStrip
  speak(p)
  if(node&&p.begun&&p.tiles&&p.log){const q=views_.get(p.who),own=[];if(p.told)for(let i=0;i+12<=p.told.length;i+=12)own.push(Math.round(p.told.readUInt32LE(i+8)/1e3));tileLog.push(JSON.stringify({s:p.stream,x:p.tiles[0][0],n:node.id,at:Math.round(p.at),begun:Math.round(p.begun),took:Math.round(ms()-p.begun),expect:Math.round(q?.next??0),guess:p.tiles.map(t=>q?Math.round(guess(q,t)):0),own,log:p.log.map(e=>e.map(x=>Math.round(x)||x))}));if(tileLog.length>=50){appendFile(process.env.PERI_TILE_LOG,tileLog.join('\n')+'\n',()=>{});tileLog=[]}}
  if(process.env.PERI_TILE_LOG&&p.part&&node){let own=0,most=0,redo=0;if(p.told)for(let i=0;i+12<=p.told.length;i+=12){const u=p.told.readUInt32LE(i+8)/1e3;own+=u;most=Math.max(most,u)}
    (p.part.ownTimes??=[]).push([node.id,Math.round(p.at-p.part.at),Math.round((p.begun??p.at)-p.part.at),Math.round(own),Math.round(most),p.lastFar?Math.round(p.lastFar-p.part.at):-1,Math.round(ms()-p.part.at),p.away?.size??0,p.count??0,Math.round(self),p.stream,p.job.tiles[0].makers?[...p.job.tiles[0].makers]:null]);partMissed(p,node)}
  if(p.part){if(node){splitTold(p,node,self);partTold(p,node);if(!node.jobs.size){const part=p.part;setImmediate(calmly(()=>partRace(node,part)))}}}else if(node&&p.begun&&p.tiles){finished(p,node);reallyDone(p,node)}
  if(node&&p.begun){
    const t=ms(),k=sharing.took[p.served?'helped':p.no.size?'refused':'other'];k.n++;k.ms+=t-p.begun
    if(k===sharing.took.refused){k.restMs+=t-p.noAt;k.machines+=p.no.size}
  }
  if(node&&p.otherState)stateTook(p)
  if(p.kind85!=null&&(!node||!p.part))finish85(p,!node)
  if(node&&node===p.node&&p.part&&!p.past&&!p.job.tiles[0]?.undrawn)
    (p.part.completedStreams??=new Set()).add(p.stream)
  open.delete(batch);cutOver(p.part);if(p.part&&!p.part.nobody)partOut(p.part);halt(p);usual.set(p.stream,ms()-p.at);if(usual.size>4096)usual.clear()
  if(p.begun){alone_.set(p.stream,usualAlone(p.stream,(ms()-p.begun)*(p.served?1.8:1)));if(alone_.size>4096)alone_.clear()}      // a helped piece counts 1.8 times, or help would come and go from picture to picture
  if(!open.size&&timer){clearInterval(timer);timer=null}
}
// The order a machine is drawing now: its oldest one.
const drawing=p=>{for(const id of p.node.jobs.keys())return id===p.batch;return false}
// cfg.slow (ms, off by default): a piece that took that long last time is slow now as well, so help comes after cfg.soon (6) ms and not only after cfg.after.
// cfg.waste (off by default, e.g. .1): while more than this share of the pieces handed out for a player came back too late in the last seconds, his pieces get no early help.
const begin=p=>cfg.slow>0&&(alone_.get(p.stream)??0)>=cfg.slow&&!wasted(p.who)?cfg.soon??6:cfg.after??6
const spent=new Map()            // player -> {good,bad,at}: pieces from helpers that were used or came too late, fading with cfg.wasteOver (4000) ms
function fade(who){const t=ms();let q=spent.get(who);if(!q){if(spent.size>4096)spent.clear();spent.set(who,q={good:0,bad:0,at:t})}const k=Math.exp(-(t-q.at)/(cfg?.wasteOver??4000));q.good*=k;q.bad*=k;q.at=t;return q}
function wasted(who){
  if(!(cfg.waste>0))return false
  const q=fade(who),n=q.good+q.bad;if(n<(cfg.wasteFrom??30)||q.bad<=cfg.waste*n)return false                // too few to tell: help is tried
  sharing.held=(sharing.held??0)+1;return true
}
// With cfg.waste a piece is slow by the middle of its last five times: one single slow one does not mark it.
function usualAlone(stream,took){
  if(!(cfg?.waste>0))return took
  const l=lately.get(stream)??[];if(lately.size>4096)lately.clear();l.push(took);if(l.length>5)l.shift();lately.set(stream,l);return [...l].sort((a,b)=>a-b)[(l.length-1)>>1]
}
const lately=new Map()
// The sharing is help, not the picture: an error in a call from a timer would end the whole gateway (nobody catches it there). It is counted and the next call goes on.
// One guard for each kind of delayed work: the error is counted, its first text kept (sharing.guarded), and everything else goes on.
export const safe=(kind,f)=>(...a)=>{try{return f(...a)}catch(e){const g=(sharing.guarded??={})[kind]??={n:0,first:String(e?.message).slice(0,160)};if(++g.n<4)console.error('Guarded ('+kind+'):',e)}}
const calmly=f=>()=>{try{f()}catch(e){sharing.timerFaults=(sharing.timerFaults??0)+1;sharing.timerFault=String(e?.message).slice(0,80);if(sharing.timerFaults<4)console.error('Sharing: a delayed call failed:',e)}}
const lookAt=safe('look',(batch,p,t)=>{
  if(p.node.sock.destroyed||!p.node.jobs.has(batch)){closed(batch);return}
  if(!p.begun&&drawing(p))p.begun=t
}),tellNow=safe('view',t=>tell(t)),sendNext=safe('partSend',n=>partSend(n))
function look(){
  const t=ms();let ready=null
  for(const [batch,p] of open)lookAt(batch,p,t)
  if(pendingPulls.size)for(const part of pendingPulls)runPull(part)
  if(cfg.poly){tellNow(t);if(cfg.poly.part)for(const n of nodes.values())if(n.partNext)sendNext(n)}      // before the brake: it only stops asking for help, not the view and not orders already made
  if(loaded(t)&&!cfg.poly?.part){sharing.braked++;return}      // with polygons the pieces are given out already: the brake would only hold back what a picture waits for, and above cfg.free it never let go again
  if(crowded(t)){sharing.crowded++;return}
  if(cfg.poly)polygons(t)
  for(;;){
    let best=null,most=cfg.least??25
    for(const p of open.values()){
      if(p.part)continue
      if(cfg.poly?.only&&cfg.poly.draw!==false&&p.tiles&&views_.get(p.who)?.plan)continue      // cfg.poly.only: the plan hands this strip out; asking beside it marks idle machines as taken (3145 of 3187 answers were empty)
      if(p.called||!p.begun||t-p.begun<begin(p)||t<p.quiet||p.helpers.size+p.asks.size>=(cfg.helpers??6))continue
      const age=t-p.begun,guess=Math.max((usual.get(p.stream)??0)-age,age*.5)/(1+p.helpers.size+p.asks.size)
      if(guess>most){most=guess;best=p}
    }
    if(!best)return
    const no=[]
    ready??=[...nodes.values()].filter(n=>!n.jobs.size&&!n.help&&!n.queue?.length&&!n.syncing&&!n.sock.destroyed&&n.shares&&n.print&&may(n,t)&&(own(n,false)<=(cfg.busy??.7)||(sharing.busy++,no.push(n.id),false))).sort((a,b)=>(b.ownAt??0)-(a.ownAt??0))
    if(no.length){best.noAt??=t;for(const id of no)best.no.add(id)}
    if(!ready.length)return
    const n=ready.findLast(x=>x!==best.node&&x.print===best.node.print&&mayDraw(best.who,x))
    if(!n){best.quiet=t+(cfg.pause??20);sharing.alone++;continue}              // empty machines, but none with the same program
    ready.splice(ready.indexOf(n),1)
    if(!same(n,best)){sharing.world++;refusal(n,best);continue}
    ask(best,n)
  }
}
function ask(p,n){
  p.asks.add(n);n.help={p,at:ms(),batch:0,due:[]};sharing.asked++
  raw(p.node.sock,note(p.batch,WANT,n.id,words([(cfg.rows??2)*n.cores])))
}
// cfg.poly.halt (off by default): the strip is whole, so whoever still draws for it stops now instead of finishing pieces nobody waits for. Any message makes a helper look up before
// its next eight rows; this one (BACK, order 0, no pieces) means nothing to the machine otherwise.
function halt(p){if(!cfg?.poly?.halt)return;for(const n of p.helpers)if(n.help?.area&&n.help.batch&&n.help.left&&!n.sock.destroyed&&![...n.help.ps].some(x=>open.has(x.batch))){raw(n.sock,note(0,BACK,0,Buffer.alloc(0)));polygon.halted=(polygon.halted??0)+1;polygon.spared=(polygon.spared??0)+n.help.left}
  for(const n of p.helpers)if(n.help?.p===p&&!n.help.area&&n.help.batch&&n.help.due.length&&!n.sock.destroyed){raw(n.sock,note(0,BACK,0,Buffer.alloc(0)));polygon.halted=(polygon.halted??0)+1;polygon.spared=(polygon.spared??0)+n.help.due.length}}
const free=n=>{if(n.help?.area){for(const p of n.help.ps)p.helpers.delete(n);helps.delete(n.help.batch);n.help=null}else if(n.help){n.help.p.asks.delete(n);n.help.p.helpers.delete(n);if(n.help.batch)helps.delete(n.help.batch);n.help=null};statesOver(n)}
// TEMPORARY, leaves in the closing after the last helper has F2B: these two programs, and only these, draw one picture together. The real mark stays in node.realPrint (counters, solverbus.mjs).
const F2='6644c46c48f8b3840fa660ada3dac1fa',F2B='0246991dac3521dc23584abb4c340039',paired_={};let pairClock=null
// Said a minute after the machines report, once with none and once with some: a pair that never acts (other settings = other marks) is seen in the log.
function pairSay(){pairClock??=setTimeout(safe('pair',()=>{pairClock=null;if(!nodes)return pairSay();const n=[...nodes.values()].filter(x=>x.realPrint===F2B).length;if(paired_[!!n])return;paired_[!!n]=true;console.log(n?`pair line acts: ${n} machines counted as f2`:'pair line does not act: 0 machines counted as f2')}),60000);pairClock.unref?.()}      // nodes: null until the first picture is ordered
// Camera light follows the same helper ticket as the pixels. GLW1 starts
// at the known end of an RGB/I420 plane, never at a magic byte found in it.
// null = plain pixels, false = reject the entire malformed attempt.
function glwRead(data,n,x,y,w,h){
  if(data.length===n)return null
  if(data.length<n+23||data.readUInt32LE(n)!==0x31574c47)return false
  const b=data.subarray(n)
  if(b.readUInt16LE(4)!==x||b.readUInt16LE(6)!==y||b.readUInt16LE(8)!==w||
     b.readUInt16LE(10)!==h||b[15])return false
  const count=b.readUInt16LE(12),cols=((x+w+7)>>3)-(x>>3)
  const cells=cols*(((y+h+7)>>3)-(y>>3)),mask=(cells+7)>>3,sparse=2*count<mask
  const start=16+(sparse?2*count:mask)
  if(!count||count>cells||cells>65535||b[14]!==+sparse||b.length!==start+6*count)return false
  if(sparse){
    let last=-1
    for(let i=16;i<start;i+=2){
      const k=b.readUInt16LE(i)
      if(k<=last||k>=cells)return false
      last=k
    }
  }else{
    if((cells&7)&&(b[start-1]>>(cells&7)))return false
    let bits=0
    for(let i=16;i<start;i++)for(let v=b[i];v;v&=v-1)bits++
    if(bits!==count)return false
  }
  for(let i=start;i<b.length;i+=6)
    if(b[i+3]<64||b[i+3]>160||(b[i]|b[i+1]|b[i+2])<128)return false
  return b
}
// Only the area and two-row slice protocols need to touch individual
// records. Normal helpers forward one verified byte range unchanged.
function glwEach(b,visit){
  const x=b.readUInt16LE(4),y=b.readUInt16LE(6),w=b.readUInt16LE(8),h=b.readUInt16LE(10)
  const count=b.readUInt16LE(12),cols=((x+w+7)>>3)-(x>>3)
  const cells=cols*(((y+h+7)>>3)-(y>>3)),start=b.length-count*6
  let k=0
  for(let i=0;i<count;i++){
    if(b[14])k=b.readUInt16LE(16+2*i)
    else while(k<cells&&!(b[16+(k>>3)]&(1<<(k&7))))k++
    visit((x>>3)+k%cols,(y>>3)+Math.floor(k/cols),b,start+6*i)
    ++k
  }
}
function glwEncode(x,y,w,h,records){
  if(!records?.size)return null
  const cols=((x+w+7)>>3)-(x>>3),cells=cols*(((y+h+7)>>3)-(y>>3))
  const count=records.size,mask=(cells+7)>>3,sparse=2*count<mask,start=16+(sparse?2*count:mask)
  const b=Buffer.alloc(start+6*count)
  b.writeUInt32LE(0x31574c47)
  b.writeUInt16LE(x,4);b.writeUInt16LE(y,6);b.writeUInt16LE(w,8);b.writeUInt16LE(h,10)
  b.writeUInt16LE(count,12);b[14]=+sparse
  let i=0
  for(let k=0;k<cells;k++){
    const a=records.get(k);if(!a)continue
    if(sparse)b.writeUInt16LE(k,16+2*i)
    else b[16+(k>>3)]|=1<<(k&7)
    a.copy(b,start+6*i++)
  }
  return b
}
function glwCrop(b,x,y,w,h){
  if(!b||x===b.readUInt16LE(4)&&w===b.readUInt16LE(8))return b
  const records=new Map(),l=x>>3,t=y>>3,r=(x+w+7)>>3
  glwEach(b,(u,v,p,i)=>{if(u>=l&&u<r)records.set((v-t)*(r-l)+u-l,p.subarray(i,i+6))})
  return glwEncode(x,y,w,h,records)
}
// Four disjoint two-row answers form a single 32 by 8 piece. Combine
// radiance and luminance-weighted centres before quantizing the result.
function glwRows(z,light,x){
  const u=x>>3
  glwEach(light,(a,v,b,i)=>{
    const col=a-u;if(col<0||col>=4)return
    const sums=z.light??=new Float64Array(20),n=col*5,k=2**(b[i+3]-136)
    const r=b[i]*k,g=b[i+1]*k,t=b[i+2]*k,l=(.2126*r+.7152*g+.0722*t)/255
    sums[n]+=r;sums[n+1]+=g;sums[n+2]+=t;sums[n+3]+=l*b[i+4];sums[n+4]+=l*b[i+5]
  })
}
function glwJoined(sums,x,y){
  if(!sums)return null
  const records=new Map(),byte=v=>Math.min(255,Math.floor(v+.5000000001))
  for(let u=0;u<4;u++){
    const i=u*5,r=sums[i],g=sums[i+1],b=sums[i+2],peak=Math.max(r,g,b)
    if(!peak)continue
    const exp=Math.min(32,Math.floor(Math.log2(peak/255.5))+9)
    const scale=2**(8-exp),l=255/(.2126*r+.7152*g+.0722*b)
    records.set(u,Buffer.from([byte(r*scale),byte(g*scale),byte(b*scale),exp+128,
      byte(sums[i+3]*l),byte(sums[i+4]*l)]))
  }
  return glwEncode(x,y,32,8,records)
}
// The film arena can be reused by three generations. Index by the exact
// pixel record. A different place, frame or view may never borrow light.
function glwCurrent(part,f,i){
  return f.glow&&f.part===part&&part.film===f&&f.no===part.no&&
    f.place===part.place&&!f.age[i]&&f.view[i]===part.view?f.glow.get(i):null
}

/** Called with every message of a machine before pool.mjs reads it. True: it belonged to the sharing. */
export function taken(node,packet){
  node.heard=ms()
  const id=packet.readUInt32LE(4),third=packet.readUInt32LE(8)
  if(third===0x40fffffc){
    const p=open.get(id)
    if(p?.node===node){
      const h=helps.get(p.inlineProof)
      closed(id)
      if(!node.jobs.size)own(node,false)
      if(h?.node===node&&h.part===p.part)partOver(h,true)
    }else{
      const h=helps.get(id)
      if(h?.node===node)declined(node,(h.part?.first??h.p)?.job?.frameStamp,packet.readUInt32LE(12))
      releaseHelper(node,id,true)
    }
    return true
  }
  if(third>>>30===1){
    const index=third&0xffffff,h=helps.get(id)
    if(index===WHO&&!id&&packet.length===32){const real=node.realPrint=packet.toString('hex',16,32);node.print=real===F2B?F2:real;pairSay();node.cuts=!!(packet.readUInt32LE(12)&2);const q=sharing.prints??={};if(q[real]||Object.keys(q).length<16)q[real]=(q[real]??0)+1;return true}
    if(index===CLOCK){if(clocks.size>4096)clocks.clear();if(node.jobs.has(id)){let b=Buffer.from(packet.subarray(16)),seat=null;if(b.length>=36&&b.length%12===0&&b.readUInt32LE(b.length-8)===0xffffffff&&!b.readUInt32LE(b.length-4)){const a=b.length-36;seat=[0,4,12,16,24].map(k=>b.readUInt32LE(a+k));b=b.subarray(0,a)}b.seat=seat;b.whole=packet.readUInt32LE(12)/1e3;clocks.set(id,b)}return true}
    if(h?.desk&&h.node===node){sliceLanded(h,index,packet,node);return true}
    if(h?.part&&h.node===node){partLanded(h,index,packet,node);return true}
    if(h?.area&&h.node===node){landed(h,index,packet,node);return true}
    if(h&&h.node===node){                                              // a finished rectangle
      const {p}=h
      if(!h.due.includes(index))return true
      h.due=h.due.filter(j=>j!==index)
      const tile=p.tiles?.[index]
      if(tile&&glwRead(packet.subarray(16),3*tile[2]*tile[3],...tile)===false){
        if(open.get(p.batch)===p&&!p.node.sock.destroyed)raw(p.node.sock,note(p.batch,BACK,node.id,words([index])))
        polygon.wrong++;return true
      }
      // For the report: time in the helper's thread, time since the list went out, and for the first one of a list what the way and the start took (age less drawing).
      const drawn=packet.readUInt32LE(12)/1e3,age=ms()-h.sent,kind=open.has(p.batch)&&!p.node.sock.destroyed?sharing.used:sharing.spoilt
      p.lastFar=ms();p.by??=new Map();p.by.set(index,[Math.round(drawn*1e3),node.id]);kind.n++;kind.drawnMs+=drawn;kind.ageMs+=age;if(!h.first){h.first=true;kind.first++;kind.wayMs+=Math.max(0,age-drawn)}
      p.log?.push(['tile',ms()-p.begun,index,Math.round(drawn),node.id]);if(p.tiles)learn(p,index,drawn,node)
      if(cfg?.waste>0){const q=fade(p.who);if(open.has(p.batch))q.good++;else q.bad++}
      if(open.has(p.batch)&&!p.node.sock.destroyed){{const s=p.node.sock,d=packet.subarray(16),b=Buffer.allocUnsafe(28);[MAGIC,p.batch,0,4+d.length,WORD,(LANDED|node.id<<8)>>>0,index].forEach((x,i)=>b.writeUInt32LE(x>>>0,4*i));s.cork();raw(s,b);raw(s,d);s.uncork()};sharing.passed++;sharing.bytes+=packet.length}
      else sharing.late++
      return true
    }
    if(index===CALL){called(open.get(id),packet);return true}
    const n=nodes?.get(index),p=open.get(id)                          // the owner's list for helper n
    if(!n?.help||n.help.batch||n.help.p.batch!==id){if(p&&packet.length>16){raw(p.node.sock,note(id,BACK,index,packet.subarray(16)));sharing.back++}return true}
    if(!p||packet.length===16||n.jobs.size||n.sock.destroyed||n.syncing||!may(n,ms())||!mayDraw(p.who,n)||crowded(ms())||!same(n,p)){
      if(p&&packet.length>16){raw(p.node.sock,note(id,BACK,index,packet.subarray(16)));sharing.back++}
      if(p&&packet.length===16){p.quiet=ms()+(cfg.pause??20);sharing.empty++}
      free(n);return true
    }
    const list=packet.subarray(16),batch=number=number>=0x7ffffff0?0x70000000:number+1,o=Buffer.concat([p.packet,words([list.length/4]),list])
    o.writeUInt32LE(batch,4);o.writeUInt32LE(105,16)
    const due=[];for(let i=0;i<list.length;i+=4)due.push(list.readUInt32LE(i))
    n.help.sent=ms();n.help.batch=batch;n.help.node=n;n.help.due=due;p.served=true;p.asks.delete(n);p.helpers.add(n);helps.set(batch,n.help);sharing.lists++;sharing.handed+=due.length
    passOrder(n.sock,o,n);return true
  }
  if(third===1)orderEnded(node,id)
  return releaseHelper(node,id,false)
}
function releaseHelper(node,id,lost){
  if(lost)orderEnded(node,id)
  const h=helps.get(id);if(!h||h.node!==node)return false
  if(h.part){partOver(h,lost);return true}
  if(h.area){free(node);giveBack(h.cells.values(),node.id);setImmediate(calmly(look));return true}
  const {p,due}=h;if(p.tiles&&due.length<(h.count??1e9))reallyDone(p,node);free(node)                                          // the helper is through or was called away
  if(open.has(p.batch)){if(due.length){raw(p.node.sock,note(p.batch,BACK,node.id,words(due)));sharing.back++}setImmediate(calmly(look))}
  return true
}
/** A machine is gone. */
export const gone=node=>calmly(()=>goneNow(node))()
// ---- guard.mjs: what was open on a machine that ended by itself goes on alone; what has ended two is held back. why_ (pool.mjs): 'ours' = this server closed the connection.
function lostNow(node){      // guards_ of an order: the tries in it, [codes still out, spots]
  const w=node.sock.why_;if(w!==undefined&&w!=='end'&&w!=='ECONNRESET'&&w!=='EPIPE'){guard.counts.ours++;guard.gaveUp(node);return}
  const l=[],add=(part,c,g)=>l.push({kind:'piece',rect:rectOf(c),cam:part.first?.cam??part.cam,second:part.first?.second,guard:g})
  for(const h of helps.values())if(h.part&&h.node===node)for(const c of h.units)add(h.part,c,h.guards_?.find(g=>g[0].has(c))?.[1])
  for(const p of open.values())if(p.node===node){if(p.cam&&p.field)l.push({kind:'strip',rect:[p.field[0],p.field[1],p.field[2]-p.field[0],p.field[3]-p.field[1]],cam:p.cam,second:p.second,filled:!!p.filled_});if(p.risk_&&p.part?.first)for(const c of p.risk_)add(p.part,c)}
  for(const j of node.jobs?.values()??[])if(j.guard_)for(const i of wholeOf(j.guard_,j.tiles))l.push({...i,second:worldSecond(i.v.t)})
  if(l.length){let n=1;for(const _ of nodes?.values()??[])n++;guard.lost(node,l,n,ms())}
}
let fillFor_=null,fillLost_=false
const fillTold=batch=>{if(fillFor_){fillLost_=!open.get(batch)?.filled_;fillFor_=null}}      // the order never came as far as the sharing: it must not go out as an ordinary one
/** After ordered(), before the order goes out: true = this strip was to be coded from filled pieces and that is not possible (no layout of pieces): do not send it. */
export function fillMissed(batch){
  if(fillLost_){fillLost_=false;guard.counts.fillMissed++;return true}
  const p=open.get(batch);if(!p?.filled_||p.away&&p.fills_)return false
  guard.counts.fillMissed++;guard.gaveUp(p.node);closed(batch);return true
}
function guardFill(p){
  if(open.get(p.batch)!==p||!p.away||p.node.sock.destroyed)return
  const l=[...p.away];p.away.clear();for(const c of l)sendFilled(p,c,plainOf(p.part,c));unload(p.node.sock);guard.counts.filledStrips++;if(!p.later)speak(p)
}
/** Asked before a strip's order goes out (pool.mjs): true = not to this machine now. */
export function stripHeld(node,v,tile){      // a held strip is coded from filled pieces only (guardFill): its machine draws nothing of the scene, and the picture is complete
  if(!guard.spots.size||!v?.pos||!v.forward||!v.up)return false
  const t=ms(),cam=[v.pos,v.forward,v.up,v.tanHalf],l=guard.find('strip',[tile.x??0,tile.y,tile.w??1920,tile.h],cam,t);if(!l.length)return false
  if(!l.some(s=>guard.stopped(s,cam,t))&&guard.mayTry(l,t)){guard.tryOn(l,node,t);return false}
  const ok=l.every(s=>s.n<2||s.fillOk);if(l.some(s=>s.n>1)&&!l.some(s=>s.noFill>t||s.n<2&&guard.trying(s,t)||!ok&&guard.trying(s,t))){fillFor_=node;if(!ok)guard.tryOn(l,node,t);return false}
  guard.counts.heldStrips++;return true
}
// Orders that draw all they show: jpeg strips and the wide coarse picture. They stay out of a held place; what they show is noted for the case that their machine ends.
const wholeOf=(views,tiles)=>tiles.map(x=>{const v=views[x.view],k=1920/(v?.w||1920);return v?.pos&&v.forward&&v.up?{kind:'strip',rect:[(x.x??0)*k,x.y*k,(x.w||v.w||1920)*k,x.h*k],cam:[v.pos,v.forward,v.up,v.tanHalf],v}:null}).filter(Boolean)
export function wholeHeld(node,views,tiles){
  if(!guard.spots.size)return false
  const t=ms(),l=wholeOf(views,tiles);if(l.some(i=>guard.barred(i.rect,i.cam,t))){guard.counts.heldWhole++;return true}
  for(const i of l){const s=guard.find('strip',i.rect,i.cam,t);if(s.length)guard.tryOn(s,node,t)}return false
}
/** All tiles of one picture, before the first of them goes out. */
export const wholeBarred=(views,tiles)=>guard.spots.size>0&&wholeOf(views,tiles).some(i=>guard.barred(i.rect,i.cam,ms()))
export function wholeDone(node,job){if(guard.spots.size)for(const i of wholeOf(job.guard_,job.tiles))guard.stripDone(node,i.rect,i.cam,ms())}
function guardCame(h,code){
  if(!h.guards_)return h.part.guarded?.has(code)?undefined:guard.came('piece',rectOf(code),h.part.first?.cam??h.part.cam,ms())
  for(const g of h.guards_)if(g[0].delete(code)&&!g[0].size)guard.clear(g[1])}
// null: nothing of these is in question. Else {clean, held, ask}: ask = [codes, spots] that one machine may try now.
function guardSplit(part,codes){
  if(!guard.spots.size||part.nobody)return null
  const cam=part.first?.cam??part.cam,t=ms(),clean=[],held=[],by=new Map()
  for(const c of codes){const l=guard.find('piece',rectOf(c),cam,t);if(!l.length){clean.push(c);continue}held.push(c);if(l.some(s=>guard.stopped(s,cam,t)))continue;const a=by.get(l[0]);if(a){a[0].push(c);for(const s of l)a[1].add(s)}else by.set(l[0],[[c],new Set(l)])}
  return held.length?{clean,held,ask:[...by.values()].map(([c,s])=>[c,[...s]])}:null
}
// Pieces in question belong to nobody in this picture. Its strips get what was there before; free machines try them, each spot on one machine.
function guardHold(part,codes){
  const g=part.guarded??=new Set();for(const c of codes)if(!g.has(c)){g.add(c);guard.counts.heldPieces++}
  if(!part.fills||part.closed)for(const p of [...open.values()])if(p.part===part)guardPlain(p)
  if(!part.guardRuns){part.guardRuns=true;for(const d of [0,60,140,250,400])setTimeout(calmly(()=>guardRun(part)),d)}
}
// In a new layout every spot that may be tried goes to ONE of its machines, no machine gets two of them, and none that has a strip: so it is known at once and in one picture who was innocent.
function guardPlan(part){
  const R=part.rects,g=guardSplit(part,Array.from({length:R.n},(_,i)=>R.code[i]));if(!g)return
  const at=new Map();for(let i=0;i<R.n;i++)at.set(R.code[i],i)
  const strip=k=>part.owners?.has(k)||part.expect?.has?.(k)||nodes.get(k)?.jobs.size>0,ids=[...new Set(part.unit)].filter(k=>k>0&&nodes.get(k)&&!strip(k)),taken=new Set(),to=part.guardTo=new Map(),give=[]
  for(const [codes,l] of g.ask){
    if(!guard.mayTry(l,ms()))continue;let k=part.unit[at.get(codes[0])];if(!(k>0)||taken.has(k)||!ids.includes(k))k=ids.find(x=>!taken.has(x));if(k===undefined)break
    taken.add(k);guard.tryOn(l,nodes.get(k),ms());const e={id:k,group:[new Set(codes),l]};for(const c of codes){to.set(c,e);give.push([at.get(c),k])}
  }
  const none=new Set(g.held.filter(c=>!to.has(c)));part.leaveDear?.(none);for(const c of none)part.unit[at.get(c)]=0;for(const [i,k] of give)part.unit[i]=k
  part.workerUnits=null;guardHold(part,g.held)
}
function guardRun(part){
  if(!part.guarded?.size||!guard.spots.size)return;const s=guardSplit(part,part.guarded);if(!s?.ask.length)return
  const free=freeFor(part,ms()).sort((a,b)=>b.cores*(b.partPace??1)-a.cores*(a.partPace??1))
  for(const [codes,l] of s.ask){if(!free.length)return;if(!guard.mayTry(l,ms()))continue;const n=free.shift();n.partNext={part,units:codes,again:true,guards:[[new Set(codes),l]]};partSend(n)}
}
function guardPlain(p){
  const part=p.part;if(!part?.guarded||!p.away||open.get(p.batch)!==p||p.node.sock.destroyed)return
  const l=[...p.away].filter(c=>part.guarded.has(c));if(!l.length)return
  for(const c of l)p.away.delete(c);giveBack([l.map(j=>({p,j}))],CALL);if(!p.away.size&&!p.later)speak(p)
}
// Nothing older is known of the place: the mean colour of the nearest piece that is.
function plainOf(part,code){
  const [x,y,w,h]=rectOf(code)
  let best=null,far=Infinity;for(const f of part.films??[])if(f?.n){filmLook(f);for(const [c,i] of f.map){if(f.form[i]!==HALF&&f.form[i]!==(HALF|PACK)>>>0)continue;const [a,b,u,v]=rectOf(c),d=Math.abs(a+u/2-x-w/2)+Math.abs(b+v/2-y-h/2);if(d<far){far=d;best=[f,i,u,v]}}}
  let [a,b,c]=y<540?[70,136,122]:[50,126,130]      // nothing known at all: a dull sky, a dull ground
  if(best){const [f,i,u,v]=best,q=f.b.subarray(f.at[i],f.at[i+1]),z=f.form[i]===HALF?q:openPiece(q,u,v),mean=(s,e)=>{let m=0;for(let k=s;k<e;k++)m+=z[k];return Math.round(m/(e-s))},N=u*v;if(z?.length===1.5*N){a=mean(0,N);b=mean(N,1.25*N);c=mean(1.25*N,1.5*N)}}
  const N=w*h,data=Buffer.alloc(1.5*N,a);data.fill(b,N,1.25*N);data.fill(c,1.25*N);guard.counts.plain++;return {data,form:HALF,age:1,view:0}
}
function goneNow(node){try{lostNow(node)}catch(e){guard.counts.fault=String(e?.message).slice(0,80)}giveStates(node.sock,'gone');const next=node.partNext;node.partNext=null;if(next&&!next.race)partDrop(next.part,next.units);for(const h of [...helps.values()])if(h.part&&h.node===node)partOver(h,true);node.queue=null;if(node.pend){giveBack([node.pend],CALL);node.pend=null}if(node.help?.area)giveBack(node.help.cells.values(),node.id);free(node);for(const [b,p] of open)if(p.node===node)closed(b)}

// ---- polygons (cfg.shareRows.poly, off by default): every 100 ms the picture is cut into one convex polygon per machine, all with the same expected time (polys.mjs), from
// the time every tile took in the last picture. At the start of a strip the gateway calls in the owner's tiles (WANT), hands each to the machine whose polygon it lies in, and
// gives back (BACK) what the owner draws itself. The video stays in its strips: the owner puts the tiles in and encodes. A tile is at most 128 x 32 pixels (work-grid.hpp).
// ---- areas (cfg.poly.areas, off by default): a helper draws one part of the whole picture, whatever strips it crosses. It gets ONE order that names the full width of the picture;
// the numbers in it count units of 128 x 32 on the whole picture. The gateway cuts every finished unit at the strips' borders and hands each owner its rows.
function picture(p){
  const b=p.packet,v=b.readUInt32LE(764),z=b.readUInt32LE(768);p.pic=p.who+' '+b.toString('latin1',24,760)
  p.wide=b.readUInt32LE(8)===1&&b.readUInt32LE(760)===0&&!(v&4095)&&(z&4095)===1080&&pieceHeight()===32&&p.tiles.at(-1)[0]+p.tiles.at(-1)[2]<=1920
  const x0=v>>>12,y0=v&4095,w=z>>>12,h=z&4095;p.field=b.readUInt32LE(8)===1&&b.readUInt32LE(760)===0&&pieceHeight()===32&&w>0&&h>0&&!(x0%16)&&!(y0%16)&&!(w%16)&&x0+w<=1920&&y0+h<=1080&&(!(h%16)||y0+h===1080)?[x0,y0,x0+w,y0+h]:null
  if(cfg.poly.part){const k=p.field?p.wide?'upright':'fields':'other',c=polygon.shapes??={};c[k]=(c[k]??0)+1}
}
const unitOf=t=>(t[1]>>5)*UX+(t[0]>>7)
// items: [{p,j}] that nobody will draw for the owners after all; each owner hears it once.
/** What the strips this machine has under way still wait for: 'codes' = nothing, every piece is sent and it draws none itself: a next order may follow right behind (the program reads it when it has coded this one).
 * 'closing' = pieces, but half of the picture is there, so in GRACE ms at most it codes. 'draws' = anything else. */
export function stripState(n){
  let state='codes';for(const p of open.values())if(p.node===n){
    if(!p.part||p.part.nobody||!p.part.apart||p.draws||p.later)return 'draws'
    if(p.away?.size){if(p.part.half==null||p.part.closed)return 'draws';state='closing'}}
  return state
}
function giveBack(lists,ticket,finish=false){
  const by=new Map();for(const l of lists)for(const x of l){const a=by.get(x.p);if(a)a.push(x.j);else by.set(x.p,[x.j])}
  for(let [p,l] of by)if(open.has(p.batch)&&!p.node.sock.destroyed){
    if(guard.spots.size&&p.part?.rects){const g=guardSplit(p.part,l);if(g){for(const c of g.held)sendFilled(p,c,plainOf(p.part,c));unload(p.node.sock);l=g.clean;if(!l.length)continue}}      // never drawn by the strip's machine either
    if(p.risk_)for(const c of l)p.risk_.add(c)
    p.draws=true;to(p,note(p.batch,BACK,ticket,words(l)));hand85(p.part,3,l.length);polygon.back+=l.length;sharing.back++}
  // An aborted helper can return the last missing code. Queue every BACK before
  // releasing a socket, since this can start another strip on that same socket.
  if(finish)for(const p of by.keys())if(!p.away.size&&open.get(p.batch)===p&&!p.node.sock.destroyed)speak(p)
}
// One finished unit: every open strip that waits for a part of it gets its columns.
function landed(h,index,packet,node){
  if(h.part){partCells(h,index);if(!h.replay&&h.part.columns.includes(0))(h.part.early??=[]).push({h,u:index,packet:Buffer.from(packet),node})}      // a strip of this picture is still to come: kept for it
  const cell=h.cells.get(index);if(!cell)return;h.cells.delete(index);h.left-=cell.length
  const us=packet.readUInt32LE(12),drawn=us/1e3,age=ms()-h.sent,data=packet.subarray(16);let used=false
  for(const {p,j} of cell){
    const [x,y,w,rows]=p.tiles[j],on=open.get(p.batch)===p&&!p.node.sock.destroyed
    p.lastFar=ms();p.by??=new Map();p.by.set(j,[Math.round(us*w/(h.wide?128:w)),node.id]);p.log?.push(['tile',ms()-p.begun,j,Math.round(drawn),node.id])
    if(!on){sharing.late++;continue}
    used=true;const n=3*w*rows,wide=h.wide?384:3*w,from=h.wide?3*(x&127):0
    const light=glwRead(data,wide*rows,x-from/3,y,wide/3,rows)
    if(light===false){polygon.wrong++;giveBack([[{p,j}]],node.id);continue}
    const cropped=glwCrop(light,x,y,w,rows),bytes=n+(cropped?.length??0)
    const b=Buffer.allocUnsafe(28+bytes);[MAGIC,p.batch,0,4+bytes,WORD,(LANDED|node.id<<8)>>>0,j].forEach((q,i)=>b.writeUInt32LE(q>>>0,4*i))
    if(wide===3*w)data.copy(b,28,0,n);else for(let r=0;r<rows;r++)data.copy(b,28+3*w*r,wide*r+from,wide*r+from+3*w)
    if(cropped)cropped.copy(b,28+n)
    raw(p.node.sock,b);sharing.passed++;sharing.bytes+=bytes
  }
  const kind=used?sharing.used:sharing.spoilt;kind.n++;kind.drawnMs+=drawn;kind.ageMs+=age;if(!h.first){h.first=true;kind.first++;kind.wayMs+=Math.max(0,age-drawn)}
  if(h.part){if(!h.replay)partSeen(h,index,drawn,used);return}
  const q=views_.get(h.who);if(q){const t=h.wide?[(index%UX)*128,(index/UX|0)*32,128,Math.min(32,1080-(index/UX|0)*32)]:cell[0].p.tiles[cell[0].j],was=guess(q,t)
    if(was>.5&&drawn>.5)node.pace=Math.min(2,Math.max(.5,(node.pace??1)*Math.pow(was/drawn,.02)));heatOf(q,t,drawn*(node.pace??1))}
}
// What the owners let go, to the machine whose area it lies in; what the owners draw themselves goes straight back.
function areaCalled(p,l){
  const q=views_.get(p.who),pl=q?.plan,back=[];for(const j of l)(p.gave??=new Set()).add(j)
  if(p.full&&q){(q.front??=new Map()).set(p.tiles[0][0]+' '+p.tiles.length,new Set(p.tiles.map((_,j)=>j).filter(j=>!p.gave.has(j))))}
  for(const j of l){
    const t=p.tiles[j];if(!t){polygon.wrong++;continue}
    const u=unitOf(t),k=pl?.unit?.[u]??-1,m=k>=0?nodes.get(pl.machines[k].id):null
    if(!m||pl.machines[pl.who[cellOf(t)]].id===p.node.id||m===p.node||m.sock.destroyed||m.syncing||m.print!==p.node.print||!may(m,ms())){back.push({p,j});continue}
    if(!same(m,p)){sharing.world++;refusal(m,p);polygon.refused++;back.push({p,j});continue}
    const a=m.pend??=[];if(!a.length)m.pendAt=ms();a.push({p,j});polygon.given++
  }
  if(back.length)giveBack([back],CALL)
}
function areaOrders(t){
  for(const n of nodes.values()){
    if(!n.pend?.length)continue
    n.pend=n.pend.filter(x=>open.has(x.p.batch)&&!x.p.node.sock.destroyed);if(!n.pend.length)continue
    if(n.sock.destroyed||n.syncing||t-n.pendAt>(cfg.poly.stale||400)){giveBack([n.pend],CALL);polygon.stale=(polygon.stale??0)+n.pend.length;n.pend=[];continue}
    if(n.help||n.jobs.size)continue
    const one=n.pend[0].p
    // the other strips of this picture may answer in the next moment: one order for all is worth that wait
    if(t-n.pendAt<(cfg.poly.gather??14)&&[...open.values()].some(p=>p.pic===one.pic&&p!==one&&!p.full&&(!p.begun||t-p.begun<(cfg.poly.gather??14))))continue
    const wide=one.wide,cells=new Map(),ps=new Set(),rest=[]
    for(const x of n.pend){const mine=x.p.pic===one.pic&&(wide?x.p.wide:x.p===one),i=mine?(wide?unitOf(x.p.tiles[x.j]):x.j):-1;if(!mine||!cells.has(i)&&cells.size>=64){rest.push(x);continue}(cells.get(i)??cells.set(i,[]).get(i)).push(x);ps.add(x.p)}
    const bad=[...ps].filter(p=>!same(n,p));if(bad.length){sharing.world++;giveBack([n.pend.filter(x=>bad.includes(x.p))],CALL);n.pend=n.pend.filter(x=>!bad.includes(x.p));continue}
    const q=views_.get(one.who),cost=q?.plan?.cost,list=[...cells.keys()];if(wide&&cost)list.sort((a,b)=>cost[b]-cost[a])          // the dearest first, so that none is left over at the end
    const batch=number=number>=0x7ffffff0?0x70000000:number+1,o=Buffer.concat([one.packet,words([list.length]),words(list)]);o.writeUInt32LE(batch,4);o.writeUInt32LE(105,16)
    if(wide){o.writeUInt32LE(0,764);o.writeUInt32LE((1920<<12|1080)>>>0,768)}
    let left=0;for(const l of cells.values())left+=l.length
    n.help={area:true,wide,who:one.who,p:one,ps,cells,left,at:t,sent:t,batch,node:n,due:[]};helps.set(batch,n.help);for(const p of ps){p.served=true;p.helpers.add(n);p.log?.push(['list',t-p.begun,n.id,list.length])}
    sharing.lists++;sharing.handed+=left;polygon.orders=(polygon.orders??0)+1;polygon.crossed=(polygon.crossed??0)+ps.size;n.pend=rest;n.pendAt=t;passOrder(n.sock,o,n)
  }
}
const views_=new Map()           // player -> {heat,strips,plan,at,home}
export const polygon=sharing.poly={frameState:frameStats,pictures:0,plans:0,kept:0,solveMs:0,solveMost:0,calls:0,called:0,given:0,back:0,stolen:0,refused:0,wrong:0,machines:0}
// Numeric dispatch telemetry. Each layout numbers workers from one again.
// Class at pass: owner, ordinary, race, again, inline, solo, probe.
// The cumulative counters survive eviction. No references in public rows.
const zeros85=n=>Array(n).fill(0),table85=(m,n)=>Array.from({length:m},()=>zeros85(n))
const clock85=polygon.clock85={v:2,seq:0,cut:0,frames:[],orders:table85(7,15),breaks:table85(9,15),
  queue:zeros85(7),end:table85(4,4),other:zeros85(18)},keys85=[]
// Entry 17 is max timer delay (ms, 5 ms resolution) since the previous
// picture started. A pause appears on the following order's row.
const delay85=monitorEventLoopDelay({resolution:5})
delay85.enable()
function start85(part){
  if(!part.due||part.due.size>24){clock85.cut++;return}
  const i=part.seq85=++clock85.seq,k=(i-1)&15
  clock85.frames[k]=[i,Math.round(part.at),0,0,0,0,0,0,0,[],-1,part.due.size,0,-1,0,0,0,Math.round(delay85.max/1e6),part.measureOwn?1:0,part.measureBlock??0,(part.measureBlock||part.measureOwn)&&Number.isSafeInteger(part.frame)?part.frame:0,part.stripOnly?1:0]
  delay85.reset()
  keys85[k]=new WeakMap()
}
function frame85(part){
  const i=part.seq85,f=clock85.frames[(i-1)&15]
  return f?.[0]===i?f:null
}
function bin85(d){return d<25?0:d<100?1:d<250?2:d<600?3:d<1000?4:d<1200?5:6}
function arm85(p,k,t){
  const part=p.part??p.from85,n=p.node,f=frame85(part),c=clock85.orders[k]
  p.kind85=k;p.pass85=t;c[0]++
  if(k){p.size85=p.units.size;c[7]+=p.size85}
  else if(p.repeat85||p.job?.tiles?.[0]?.rescuedFrom!=null)c[12]++
  if(!f)return
  const keys=keys85[(f[0]-1)&15],rows=f[9],d=Math.round(t-part.at)
  let r=keys.get(n)
  if(!r){
    if(rows.length===24){f[12]++;clock85.other[0]++;return}
    const due=part.due?.get(n.id)
    r=[rows.length+1,n.cores||1,Number.isFinite(due)?Math.round(due):-1,-1,-1,-1,-1,-1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,-1,0,0,0,-1,d,-1,-1,0]
    r.push(Number.isSafeInteger(n.id)?n.id:0,Math.round((n.partPace??1)*10000))
    // Slot 36 stays reserved for strip timings. Record factors at dispatch.
    r[37]=Math.round(10000*(n.partUnit??1))
    r[38]=Math.round(n.partLate??0)
    r[39]=n.paceSeen?1:0
    r[40]=n.paceReads??0
    keys.set(n,r);rows.push(r)
  }
  f[2]=d;p.row85=r[0]
  if(!k&&(p.repeat85||p.job?.tiles?.[0]?.rescuedFrom!=null))r[23]++
}
function plan85(s,o,n){
  if(!Buffer.isBuffer(o)||o.length<8)return
  const p=(n?helps:open).get(o.readUInt32LE(4))
  if(!(p?.part?.seq85||p?.from85)||p.node.sock!==s||p.desk||p.kind85!=null)return
  const t=ms()
  arm85(p,n?(p.probe?6:p.solo?5:p.race?2:p.again?3:1):0,t)
  if(!n&&p.inline85){
    const h=helps.get(p.inline85)
    if(h&&h.part===p.part&&h.node===p.node&&h.kind85==null)arm85(h,4,t)
  }
  return p
}
// One stamp per raw write attempt. Waiting behind a strip has its own count.
function write85(s,p){
  if(s.active85){break85(s.active85,6);s.active85=null}
  if(!p||p.done85||p.write85!=null)return
  const t=ms()
  issue85(p,t)
  if(p.kind85)s.active85=p
  else if(p.inline85){
    const h=helps.get(p.inline85)
    if(h&&h.kind85===4&&h.part===p.part&&h.node===p.node)issue85(h,t)
  }
}
function hold85(s,o,p){
  const v=s.write(o),a=s.kept?.at(-1)
  if(a?.[0]===o){
    a.order85=p?new WeakRef(p):true
    if(p){clock85.orders[p.kind85][1]++;p.hold85=true}
  }else if(p)clock85.other[1]++
  return v
}
function issue85(p,t){
  const k=p.kind85,c=clock85.orders[k],part=p.part??p.from85,f=frame85(part)
  p.write85=t;c[2]++
  if(p.hold85)clock85.queue[bin85(t-p.pass85)]++
  if(!f||!p.row85)return
  const r=f[9][p.row85-1],d=f[2]=Math.round(t-part.at)
  if(r[3]<0)r[3]=d
  r[4]=d
  if(k){f[6]++;r[12]++;if(k===2)r[26]++;if(k===3)r[27]++;if(k===4)r[28]++}
  else{f[3]++;r[8]++}
}
// First conflicting write while a standalone helper still owed pieces.
// The write is observed. Whether it actually interrupted drawing is unknown.
function break85(h,k){
  if(!h||h.done85||h.cross85!=null||h.write85==null||!h.units.size)return
  const t=h.cross85=ms(),c=clock85.breaks[k],f=frame85(h.part)
  h.cause85=k;c[0]++;c[1]+=h.units.size;if(h.part.closed)c[2]++
  if(f&&h.row85){
    const r=f[9][h.row85-1]
    f[2]=r[31]=Math.round(t-h.part.at);r[33]=k
  }
}
function finish85(p,lost,own=0,peak=0){
  if(p.kind85==null||p.done85)return
  p.done85=true
  const part=p.part??p.from85,k=p.kind85,c=clock85.orders[k],f=frame85(part),r=f&&p.row85?f[9][p.row85-1]:null
  const t=ms(),d=Math.round(t-part.at)
  c[lost?4:3]++;if(p.write85==null)c[5]++
  if(!f)clock85.other[2]++
  if(r)f[2]=d
  if(!k){
    if(lost){if(r){f[5]++;r[10]++}return}
    const us=Math.round(own*1000),missing=!p.part||!p.told?.length||p.told.length%12
    c[9]+=us;if(missing)c[10]++;if(p.past)c[11]++
    if(r){
      f[4]++;r[9]++;r[7]=d;r[11]+=us;r[21]=Math.max(r[21],Math.round(peak*1000))
      if(missing)r[22]++;if(p.past)r[24]++
      if(p.lastFar)r[25]=Math.max(r[25],Math.round(p.lastFar-part.at))
    }
    return
  }
  const s=p.node.sock,left=p.units.size,n=p.size85-left,us=Math.round((p.sum_??0)*1000),closed=!!part.closed
  if(s.active85===p)s.active85=null
  c[8]+=n;c[9]+=us;c[10]+=left;if(left)c[6]++;if(closed)c[11]++
  if(p.cross85!=null)c[12]++
  if(p.close85)c[13]++
  if(p.pull85)c[14]++
  const E=clock85.end[(lost?2:0)+(closed?1:0)]
  E[0]++;if(left){E[1]++;E[2]+=left}if(p.cross85!=null)E[3]++
  const b=clock85.breaks[p.cause85??0]
  b[3]++;if(left)b[4]++;if(lost)b[5]++;b[6]+=left
  if(p.cross85!=null){const dt=t-p.cross85;b[7]+=Math.round(dt);b[8+bin85(dt)]++}
  if(!r)return
  if(left){f[8]++;r[14]++}else{f[7]++;r[13]++}
  r[15]+=n;r[16]+=us;r[17]+=left;r[20]+=lost?1:0;r[32]=d
  if(k===2)r[18]+=us
  if(k===3)r[19]+=us
  if(p.first85!=null){
    const a=Math.round(p.first85-part.at),z=Math.round(p.lastAt_-part.at)
    if(r[5]<0||a<r[5])r[5]=a
    if(z>r[6])r[6]=z
    if((k===1||k===4)&&z>r[29])r[29]=z
  }
}
// The strip on the machine's own clock, ms after its order: last piece here, whole, coded; coding alone; then the strip before: coded to handed to the kernel;
// round trip, packets resent by the machine so far, the machine's clock at the order (us, 32 bit), bytes, order and arrival on this clock (ms after the picture's start).
function seat85(p,self,b){
  const f=frame85(p.part??p.from85),r=f&&p.row85?f[9][p.row85-1]:null,t=p.job?.tiles?.[0];if(!r||!b)return
  const a=b.seat,x=v=>Number.isFinite(v)?Math.round(v*10)/10:-1
  r[36]=[a?x(a[0]/1e3):-1,x(b.whole),x(self),x(t?.encode),a?x(a[1]/1e3):-1,a?x(a[3]/1e3):-1,a?a[4]:-1,a?a[2]:-1,t?.n??-1,p.write85==null?-1:x(p.write85-p.part.at),x(ms()-p.part.at),p.lastFar?x(p.lastFar-p.part.at):-1]
}
function hand85(part,k,n){
  if(!part?.seq85)return
  clock85.other[k]+=n
  const f=frame85(part)
  if(f){if(k===3)f[14]+=n;if(k===4)f[15]+=n;if(k===5)f[16]+=n}
}
export const phase62=polygon.phase62={
  v:1,errors:0,started:0,complete:0,stale:0,seconds:0,frames:0,lowest:0,empty:0,
  strips:0,races:0,wins:0,age:0,first:0,middle:0,last:0,writes:0,maxBuffer:0,
  gaps:0,gap:0,maxGap:0,g33:0,g66:0,g125:0,g250:0,g500:0,g1000:0,
  cpuN:0,cpu:0,pooled:0,fixed:0,setupMax:0,rawN:0,raw:0,clockN:0,own:0,maxOwn:0,
  helpN:0,help:0,maxHelp:0,tailN:0,entry:0,issue:0,plan:0,rtt:0,service:0,
  assembly:0,write:0,encode:0,phaseN:0,setup:0,tailCPU:0,pending:0,
  spanN:0,preLo:0,preHi:0,postLo:0,postHi:0,farN:0,afterFar:0
}
// The tiles of a strip in the worker's own numbering: rows of 32 from the top, columns at multiples of 128 of the whole picture.
// Rows of a piece: 32, or what the machines were told with PERI_SHARE_FINE (cfg.poly.step 16 or 8). It must be the same on both sides: the numbers count these pieces.
const pieceHeight=()=>cfg?.poly?.step===16||cfg?.poly?.step===8?cfg.poly.step:32,most_=()=>2048/pieceHeight(),few=()=>(cfg.poly.small??8)*32/pieceHeight()
function tilesOf(b){
  const v=b.readUInt32LE(764),q=b.readUInt32LE(768),y=v&4095,x=v>>>12,h=q&4095,w=q>>>12,l=[]
  const step=pieceHeight();for(let r=0;r<h;r+=step)for(let c=x>>7;c<<7<x+w;c++){const a=Math.max(x,c<<7),e=Math.min(x+w,c+1<<7);l.push([a,y+r,e-a,Math.min(step,h-r)])}
  return l
}
const cellOf=([x,y,w,h])=>Math.min(GH-1,(y+h/2)/CELL|0)*GW+Math.min(GW-1,(x+w/2)/CELL|0)
function each(tile,f){const [x,y,w,h]=tile;for(let r=y/CELL|0;r<GH&&r*CELL<y+h;r++)for(let c=x/CELL|0;c<GW&&c*CELL<x+w;c++)f(r*GW+c,(Math.min(x+w,c*CELL+CELL)-Math.max(x,c*CELL))*(Math.min(y+h,r*CELL+CELL)-Math.max(y,r*CELL)))}
const guess=(q,tile)=>{let s=0;each(tile,(c,n)=>{s+=q.heat[c]*n});return s/(CELL*CELL)}                     // thread-ms this tile is expected to take
function strip(p){
  let q=views_.get(p.who);if(!q){if(views_.size>64)views_.clear();views_.set(p.who,q={heat:new Float32Array(GW*GH).fill(1),strips:new Map(),plan:null,home:new Map(),number:0,who:p.who})}
  q.at=ms();const t=p.tiles[0],e=p.tiles.at(-1);{const was=q.strips.get(p.stream);if(!was||was.id!==p.node.id||cfg.poly.balance===true&&(was.x0!==t[0]||was.x1!==e[0]+e[2]))q.dirty=true}q.strips.set(p.stream,{id:p.node.id,x:(t[0]+e[0]+e[2])/2,x0:t[0],x1:e[0]+e[2],y0:t[1],y1:e[1]+e[3],at:q.at});polygon.pictures++
}
// What a tile really took goes over its pixels; the last picture counts most.
function heatOf(q,tile,took){const n=tile[2]*tile[3],d=took*CELL*CELL/n;each(tile,(c,k)=>{const a=(cfg?.poly?.areas?.4:.75)*Math.min(1,k/(CELL*CELL));q.heat[c]+=a*(d-q.heat[c])})}
function learn(p,j,took,node){
  const q=views_.get(p.who),t=p.tiles[j];if(!q||!t){polygon.wrong++;return}
  const was=guess(q,t);if(was>.5&&took>.5)node.pace=Math.min(2,Math.max(.5,(node.pace??1)*Math.pow(was/took,.02)))
  heatOf(q,t,took*(node.pace??1))
}
// The owner's own tiles: with PERI_SHARE_TELL_TILES=1 it says what each took, else its whole time is spread over them as they were expected.
function finished(p,node){
  const q=views_.get(p.who);if(!q)return
  polygon.tiles=(polygon.tiles??0)+p.tiles.length;polygon.moved=(polygon.moved??0)+(p.by?.size??0);q.whole=.96*(q.whole??0)+p.tiles.length;q.other=.96*(q.other??0)+(p.by?.size??0)      // how much of the picture other machines than the strip's owner really drew
  if(p.told){const b=p.told;if(b.length/12!==p.tiles.length)polygon.wrong++
    for(let i=0,j=0;i+12<=b.length;i+=12,j++){const t=p.tiles[j];if(!t||b.readUInt16LE(i)!==t[0]||b.readUInt16LE(i+2)!==t[1]||b.readUInt16LE(i+4)!==t[2]){polygon.wrong++;continue}const us=b.readUInt32LE(i+8);if(us&&cfg.poly?.told!==false)heatOf(q,t,us/1e3*(node.pace??1))}
    if(cfg.poly?.told!==false)return}
  const mine=p.tiles.filter((_,j)=>!p.by?.has(j));let sum=0,top=0;for(const t of mine){const w=guess(q,t);sum+=w;top=Math.max(top,w)}
  // cfg.poly.loop: the plan hears of it when an owner was SLOWER than expected too, also with helpers. Only when the owner itself was last: a strip that waited for a helper's piece says nothing
  // about the owner's own ones. Its time is compared with what its pieces can take at best: the dearest one is drawn by one thread.
  if(cfg.poly?.loop){
    if(!mine.length)return
    const ran=Math.max(1,ms()-p.begun-12),need=Math.max(1,sum/speed(node)+.3*top/(node.pace??1),top/(node.pace??1)),k=Math.min(3,Math.max(.33,ran/need)),last=!p.by?.size||ms()-(p.lastFar??-1e9)>15
    if(k>=1&&!last){polygon.waited=(polygon.waited??0)+1;return}
    for(const t of mine)heatOf(q,t,guess(q,t)*k)
    if(p.by?.size)node.pace=Math.min(2,Math.max(.5,(node.pace??1)*Math.pow(k,-.02)))
    polygon.looped=(polygon.looped??0)+1;polygon.off=.98*(polygon.off??0)+.02*Math.abs(Math.log2(k));return
  }
  const k=Math.min(3,Math.max(.33,node.cores*Math.max(1,ms()-p.begun-12)*(node.pace??1)/Math.max(1,sum)));if(!p.by&&mine.length||k<1)for(const t of mine)heatOf(q,t,guess(q,t)*k)
}
const speed=n=>n.cores*(n.pace??1)
// For the display: when each machine was really through with its part of the newest picture, in ms from the picture's start (all strips of a picture are ordered together).
function reallyDone(p,n){const q=views_.get(p.who);if(!q)return;const l=q.real??=new Map(),r=l.get(n.id),t=ms();if(l.size>300)l.clear();if(r&&Math.abs(r.at-p.at)<30)r.ms=Math.max(r.ms,t-r.at);else l.set(n.id,{at:p.at,ms:t-p.at})}
function plan(q,t){
  const o=cfg.poly,from=performance.now(),owners=new Map();for(const [k,s] of q.strips)if(t-s.at>3000)q.strips.delete(k);else{const n=nodes.get(s.id);if(n&&!n.sock.destroyed)owners.set(s.id,s.x)}
  if(!owners.size)return
  const sample=nodes.get(owners.keys().next().value),others=[...nodes.values()].filter(n=>!owners.has(n.id)&&n.shares&&n.print===sample.print&&!n.sock.destroyed&&!n.syncing&&may(n,t)&&mayDraw(q.who,n)).sort((a,b)=>(q.home.has(b.id)-q.home.has(a.id))||speed(b)-speed(a))
  if(o.fit){                                                              // owners only inside their own strip, free machines share what lies below
    const l=[...owners.keys()],at=new Map(l.map((id,i)=>[id,i])),room=others.filter(n=>!n.jobs.size).slice(0,Math.max(0,(o.most??24)-l.length)),by=new Map()
    for(const x of q.strips.values())if(at.has(x.id)&&!(by.get(x.x0)?.at>x.at))by.set(x.x0,x)
    // As few machines as give the same time, never fewer than o.least, never more than o.most.
    const load=l.map(()=>0);for(const x of by.values()){let s=0;for(let r=0;r<GH;r++)for(let c=x.x0/CELL|0;c<x.x1/CELL&&c<GW;c++)s+=q.heat[r*GW+c];load[at.get(x.id)]+=s}
    const free=room.slice(0,enough(load,l.map(id=>speed(nodes.get(id))),room.map(speed),Math.max(0,(o.least??1)-l.length),o))
    const machines=[...l.map(id=>nodes.get(id)),...free].map((m,i)=>({id:m.id,speed:speed(m),home:owners.has(m.id)?[owners.get(m.id),540]:q.home.get(m.id)??[(i-l.length+.5)*1920/Math.max(1,free.length),800]}))
    if(o.areas)return areaPlan(q,machines,[...by.values()].map(x=>({m:at.get(x.id),x0:x.x0,x1:x.x1})),l.length,from)
    const c=(o.grow?settle:fit)(q.heat,[...by.values()].map(x=>({m:at.get(x.id),x0:x.x0,x1:x.x1})),machines,o);q.plan={...c,machines};q.dirty=false
    if(o.grow)c.mid.forEach((x,i)=>{if(x&&i>=l.length)q.home.set(machines[i].id,[...x,1])})
    else c.areas.forEach((a,i)=>{if(i>=l.length&&a.points.length){let x=0;for(let j=0;j<a.points.length;j+=2)x+=a.points[j];q.home.set(machines[i].id,[2*x/a.points.length,800])}});if(q.home.size>200)q.home.clear()
    const took=performance.now()-from;q.solve=took;q.next=c.T;q.over=c.most?c.most/Math.max(.1,c.ideal??c.T)-1:0;q.least=l.length;q.number++;polygon.plans++;polygon.machines=machines.length;polygon.solveMs+=took;polygon.solveMost=Math.max(polygon.solveMost,took);return
  }
  let work=0;for(const x of q.heat)work+=x
  const line=[...[...owners.keys()].map(id=>nodes.get(id)),...others].slice(0,Math.max(owners.size,o.most??24)),{n,ms:next}=howMany(work,line.map(speed),owners.size,o),use=line.slice(0,n)
  // Helpers start under the hottest columns; later each stays near the part it had.
  const col=new Float64Array(GW);for(let i=0;i<q.heat.length;i++)col[i%GW]+=q.heat[i];const K=n-owners.size;let k=0,run=0;const spots=[];for(let c=0;c<GW&&k<K;c++){run+=col[c];while(k<K&&run>=work*(k+.5)/K){spots.push([c*CELL,k%2?800:280]);k++}}
  k=0;const machines=use.map(m=>({id:m.id,speed:speed(m),home:owners.has(m.id)?[owners.get(m.id),540]:q.home.get(m.id)??spots[k++]??[960,540]}))
  const cutNow=split(q.heat,machines),fresh=slowest(cutNow.who,q.heat,machines),old=q.plan
  const alike=old&&old.machines.length===machines.length&&old.machines.every(m=>machines.some(x=>x.id===m.id))
  polygon.plans++;q.number++
  if(alike&&slowest(old.who,q.heat,old.machines)<=(o.keep??1.08)*fresh){polygon.kept++;const T=new Float64Array(old.machines.length);old.who.forEach((m,i)=>{T[m]+=q.heat[i]});old.areas.forEach((a,i)=>{a.ms=T[i]/old.machines[i].speed})}
  else{q.plan={...cutNow,machines};q.home=new Map(cutNow.areas.map((a,i)=>{let x=0,y=0;const c=a.points.length/2;for(let j=0;j<a.points.length;j+=2){x+=a.points[j]/c;y+=a.points[j+1]/c}return [machines[i].id,[x,y]]}))}
  const took=performance.now()-from;q.solve=took;q.next=next;q.least=owners.size;polygon.machines=n;polygon.solveMs+=took;polygon.solveMost=Math.max(polygon.solveMost,took)
}
// The layout by areas. It stays as long as a new one would not finish the picture clearly earlier (cfg.poly.keep, 1.1): borders do not flicker.
function areaPlan(q,machines,strips,owners,from){
  const o=cfg.poly;for(const s of strips)for(const [k,f] of q.front??[]){const [x,n]=k.split(' ').map(Number);if(x===s.x0&&n===34*(((s.x1+127)>>7)-(s.x0>>7)))s.front=f}
  const c=areas(q.heat,strips,machines,o),old=q.plan,key=machines.map(m=>m.id).join()+strips.map(s=>s.x0+':'+s.m).join()
  if(old?.unit&&old.key===key&&!q.dirty&&slowest(old.who,q.heat,machines)<=(o.keep??1.1)*slowest(c.who,q.heat,machines)){polygon.kept++;old.cost=c.cost;old.machines=machines}
  else{q.plan={...c,machines,key};c.mid.forEach((x,i)=>{if(x)q.home.set(machines[i].id,[...x,1])});if(q.home.size>200)q.home.clear()}
  q.dirty=false;const took=performance.now()-from;q.solve=took;q.next=c.T;q.over=c.most/Math.max(.1,c.T)-1;q.least=owners;q.number++;polygon.plans++;polygon.machines=machines.length;polygon.solveMs+=took;polygon.solveMost=Math.max(polygon.solveMost,took)
}
let planned=-1e9,told_=-1e9,telling=false
// For the user's own page beside the game (cfg.poly.tell: a file in memory): twice a second the newest layout of one player. Figures of machines only, nothing about the player.
function tell(t){
  const to=cfg.poly.tell;if(typeof to!=='string'||!to.startsWith('/dev/shm/peri-live/')||telling||t-told_<500)return
  let who,q;for(const [k,v] of views_)if(t-v.at<3000&&v.plan){who=k;q=v;break}if(!q)return
  told_=t;const {heat,areas,zones,plan}=polyView(who),{drawn,moved,...rest}=plan
  try{mkdirSync('/dev/shm/peri-live',{recursive:true})}catch{}
  const text=JSON.stringify({t:Math.round(t),heat,areas,zones,plan:{...rest,helped:moved/100,draws:drawn?1:0,ready:[...nodes.values()].filter(n=>n.shares&&!n.sock.destroyed).length}})
  telling=true;try{writeFile(to+'.new',text,e=>{if(e)telling=false;else rename(to+'.new',to,()=>{telling=false})})}catch(e){telling=false;throw e}
}
// Pin only this strip's assignments until its CALL comes back. An
// in-flight answer can belong to a different plan from the next frame.
function reserve(p,pl){
  const first=p.tiles[0],last=p.tiles.at(-1)
  if(!first||first[1]!==0||last[1]+last[3]!==1080)return
  const x0=first[0],x1=last[0]+last[2],machines=pl.machines
  const strip=pl.orders.find(b=>b.x0===x0&&b.x1===x1&&b.due.length===p.tiles.length&&machines[b.home].id===p.node.id)
  if(!strip?.given)return
  const team=new Set(strip.due)
  team.delete(strip.home)
  return {strip,team,machines,time:pl.time,left:strip.given,owners:new Set(pl.orders.map(b=>b.home))}
}

// The worker keeps a core reserve and chooses its own drawing order.
// A returned list is often a different subset from the predicted one.
// Keep the intended placement where possible. If the helper is busy,
// idle can give its place to another admitted, compatible machine.
// Do not queue behind a previous picture, or start a second strip on
// the same helper. Any refused index goes straight back to the owner.
function offer(p,packet,n){
  const b=p.book,q=views_.get(p.who),t=ms(),live=settingsNow()??last
  const slots=[],items=[],back=[]
  const opt=live?live.shareRows:cfg
  const ready=opt?.poly?.balance===true&&opt.poly.draw!==false&&!opt.brake&&
      cfg?.poly?.balance===true&&
      !cfg.brake&&!held&&!crowded(t)
  const add=i=>{
    const a=b.machines[i],w=nodes.get(a.id)
    // An owner can cover an absent helper only beyond the estimated
    // finish of its own work AND after its actual job has left the queue.
    if(t-p.begun<(b.owners.has(i)?b.time[i]:a.ready??0))return
    if(!w||w===p.node||w.help||w.queue?.length||w.jobs.size||w.syncing||w.sock.destroyed||!w.shares||w.print!==p.node.print||!may(w,t))return
    if(!same(w,p)){sharing.world++;refusal(w,p);return}
    const way=Number.isFinite(a.way)?Math.max(0,a.way):Math.max(0,cfg.poly.way??25)
    slots.push({i,w,way,speed:Math.max(.01,a.speed),cores:w.cores,due:[],load:0,end:0})
  }
  if(ready&&q){
    for(const i of b.team)add(i)
    if(cfg.poly.idle&&slots.length<b.team.size){
      const was=slots.length
      for(let i=0;i<b.machines.length&&slots.length<b.team.size;i++)if(!b.owners.has(i)&&!b.team.has(i))add(i)
      for(const i of b.owners){if(slots.length>=b.team.size)break;add(i)}
      polygon.replaced=(polygon.replaced??0)+slots.length-was
    }
  }
  for(let i=16;i<packet.length;i+=4){
    const j=packet.readUInt32LE(i),tile=p.tiles[j]
    if(!tile){polygon.wrong++;back.push(j);continue}
    if(!slots.length){back.push(j);continue}
    items.push({j,w:guess(q,tile),to:b.strip.due[j]})
  }
  items.sort((x,y)=>y.w-x.w||x.j-y.j)
  for(const item of items){
    let best=null,last=Infinity,load=Infinity
    for(const a of slots){
      const u=a.way+(a.load+item.w)/a.speed
      const end=Math.max(a.end,a.way+item.w*a.cores/a.speed,u)
      // Preserve the requested polygon whenever this tile still
      // fits the recipient's original finish budget.
      if(a.i===item.to&&end<=b.time[a.i]){best=a;last=end;break}
      if(end<last||end===last&&u<load){best=a;last=end;load=u}
    }
    if(!best){back.push(item.j);continue}
    best.load+=item.w;best.end=last;best.due.push(item.j)
  }
  for(const {w,due} of slots)if(due.length){
    (w.queue??=[]).push({p,due,at:t});polygon.given+=due.length;serve(w)
  }
  if(back.length){raw(p.node.sock,note(p.batch,BACK,CALL,words(back)));polygon.back+=back.length}
  b.left-=n
  if(n<p.want||b.left<=0)p.full=true
}

function polygons(t){
  if(cfg.poly.part){for(const [who,q] of views_)if(t-q.at>60000)views_.delete(who);if(parts()&&![...open.values()].some(p=>p.other))return}      // fields begun without polygons are helped that way to their end
  // at rest nothing is shared: the last layout stays to be seen for a minute
  if(t-planned>=(cfg.poly.every??100)){planned=t;for(const [who,q] of views_)if(t-q.at>60000)views_.delete(who);else if(t-q.at<3000&&(cfg.poly.draw!==false||t-(q.seen??-1e9)<3000))plan(q,t)}
  else if(cfg.poly.fit&&cfg.poly.draw!==false)for(const q of views_.values())if(q.dirty)plan(q,t)      // other owners than in the last picture: a new layout before anything is handed out
  if(cfg.poly.draw===false)return                                        // the plan is only shown (and learned while somebody looks): the early help below draws
  for(const p of open.values()){
    if(p.part||cfg.poly.part&&!p.other)continue                          // cut into polygons: its pieces are given out already, a call would take them away again
    const calls=p.book?Math.max(6,Math.ceil(p.book.strip.given/64)+2):p.called?4:6
    if(!p.tiles||!p.begun||p.calling||(p.calls??0)>=calls||p.full||t-p.begun<(cfg.poly.soon??4)||t<(p.callAfter??0)||!(l=>l?.who||l?.orders||l?.unit)(views_.get(p.who)?.plan))continue      // the polygons' own layout has none of these: wait for the next plan()
    if(cfg.poly.waste!==false&&!p.called&&wasted(p.who)){p.full=true;continue}
    let want=most_()
    const active=views_.get(p.who).plan
    if(cfg.poly.balance===true&&cfg.poly.grow&&cfg.poly.fit&&!cfg.poly.areas&&active.orders){
      // A CALL contains at most 64 indices at every native tile height.
      // Block the older independent request path for this order.
      p.quiet=Infinity
      p.book??=reserve(p,active)
      if(!p.book||!(p.book.left>0)){p.full=true;continue}
      want=Math.min(64,p.book.left)
    }else if(cfg.poly.areas){const pl=views_.get(p.who).plan;if(!pl.unit?.some(k=>k>=0)){p.full=true;continue}want=Math.min(64,p.tiles.length-(p.given??0));if(want<=0){p.full=true;continue}}else if(cfg.poly.fit){const pl=views_.get(p.who).plan;let k=p.tiles.length-(p.given??0);const foreign=j=>pl.machines[pl.who[cellOf(p.tiles[j])]].id!==p.node.id;let first=0;while(first<k&&!foreign(first))first++;want=Math.min(most_(),k-first);if(want<=0){p.full=true;continue}}
    p.want=want;p.calling=true;p.calls=(p.calls??0)+1;polygon.calls++;p.log?.push(['call',ms()-p.begun,want]);raw(p.node.sock,note(p.batch,WANT,CALL,words([want])))
  }
  if(cfg.poly.areas)return areaOrders(t)
  for(const n of nodes.values())if(n.queue?.length)serve(n)
  // Lab only (PERI_TILE_LOG): every 4 ms, why does each waiting list wait, and how many machines could draw it?
  if(process.env.PERI_TILE_LOG){let any=0;for(const n of nodes.values())if(n.queue?.length){any=1;const h=n.help,k=n.syncing?'syncing':n.jobs.size?'own strip':h?(h.batch?(open.has(h.p.batch)?'order, strip open':'order, strip FINISHED'):'asked for rows'):'free';const w=polygon.why??={};w[k]=(w[k]??0)+1}
    if(any){const w=polygon.why;w.ticks=(w.ticks??0)+1;for(const n of nodes.values())if(!n.queue?.length&&!n.jobs.size&&!n.help&&!n.syncing)w[may(n,t)?'idle machines':'idle, may not']=(w[may(n,t)?'idle machines':'idle, may not']??0)+1}}
  // A machine that is through takes half of the longest list that still waits.
  for(const n of nodes.values()){
    if(n.help||n.queue?.length||n.jobs.size||n.syncing||n.sock.destroyed||!n.shares||!may(n,t))continue
    // cfg.poly.idle: whatever still waits is there because its own helper is busy. A machine without work takes it at once, a short list whole; before, only lists of 2 x few() pieces were looked at and the rest lay
    // in the queue (156 ms in the middle, lab 23 Dec) while 9 of 24 machines had nothing to do.
    const all=cfg.poly.idle?1:2*few();let best=null;for(const m of nodes.values())for(const x of m.queue??[])if(open.has(x.p.batch)&&!x.p.node.sock.destroyed&&x.due.length>=all&&x.due.length>(best?.due.length??0)&&n.print===x.p.node.print&&mayDraw(x.p.who,n))best=x
    if(!best)break
    if(!same(n,best.p))continue
    best.due.sort((a,b)=>b-a);n.queue=[{p:best.p,due:best.due.splice(0,best.due.length<2*few()?best.due.length:best.due.length>>1),at:best.at}];polygon.stolen+=n.queue[0].due.length;if(cfg.poly.idle)polygon.idle=(polygon.idle??0)+1;serve(n)
  }
}
// The owner's answer to a call: the tiles it lets go.
function called(p,packet){
  if(!p)return
  p.calling=false;const n=(packet.length-16)/4;if(!n){p.callAfter=ms()+6;if(p.called)p.full=true;return}
  if(p.book){
    p.called=true;p.given=(p.given??0)+n;polygon.called+=n
    p.log?.push(['got',ms()-p.begun,n])
    return offer(p,packet,n)
  }
  p.called=true;p.given=(p.given??0)+n;if(n<(p.want??most_())||cfg.poly.fit&&n<most_())p.full=true;p.log?.push(['got',ms()-p.begun,n])
  polygon.called+=n;if(cfg.poly.areas){const l=[];for(let i=16;i<packet.length;i+=4)l.push(packet.readUInt32LE(i));areaCalled(p,l);if(p.full)areaOrders(ms());return}
  const q=views_.get(p.who),pl=q?.plan,lists=new Map(),back=[]
  for(let i=16;i<packet.length;i+=4){
    const j=packet.readUInt32LE(i),t=p.tiles[j],m=t&&pl?pl.machines[pl.who[cellOf(t)]].id:p.node.id;if(!t)polygon.wrong++
    if(m===p.node.id)back.push(j);else{const l=lists.get(m);if(l)l.push(j);else lists.set(m,[j])}
  }
  // A list costs its way and the wait for its slowest tile: scraps below one tile per thread go to the machine with the most tiles of this strip, or back to the owner.
  if(cfg.poly.worth&&q&&lists.size){
    // cfg.poly.worth (thread-ms, off by default): a list is worth its way by the TIME in it, not by its number of pieces. Before, 16 to 44 pieces called in from the slowest strip all went back to it, because the
    // plan had spread them over helpers with fewer than few() each (lab, 23 Dec: 21 to 38 slowest strips in a flight got no help for that). Small lists go to the one with the least work; if none is
    // worth it alone, all together make one.
    const l=[...lists].filter(([id])=>id!==p.node.id).map(([id,due])=>({id,due,ms:due.reduce((a,j)=>a+guess(q,p.tiles[j]),0)})).sort((a,b)=>b.ms-a.ms),goes=x=>x.ms>=cfg.poly.worth||x.due.length>=few(),keep=l.filter(goes),rest=l.filter(x=>!goes(x));lists.clear()
    if(!keep.length&&rest.length){const one=rest.shift();for(const x of rest.splice(0)){one.due.push(...x.due);one.ms+=x.ms}if(goes(one)){keep.push(one);polygon.joined=(polygon.joined??0)+one.due.length}else{back.push(...one.due);polygon.cheap=(polygon.cheap??0)+one.due.length}}
    for(const x of rest){let to=keep[0];for(const k of keep)if(k.ms<to.ms)to=k;to.due.push(...x.due);to.ms+=x.ms;polygon.scraps=(polygon.scraps??0)+x.due.length}
    for(const k of keep)lists.set(k.id,k.due)
  }else{
  const small=few();let main=null;for(const [id,due] of lists)if(id!==p.node.id&&due.length>(main?.length??small-1)&&!nodes.get(id)?.jobs.size)main=due
  for(const [id,due] of lists)if(due!==main&&due.length<small){lists.delete(id);(main??back).push(...due);polygon.scraps=(polygon.scraps??0)+due.length}
  }
  for(const [id,due] of lists){
    const m=nodes.get(id);if(!m||m.sock.destroyed||m.syncing||m.print!==p.node.print||!may(m,ms())){back.push(...due);continue}
    if(!same(m,p)){sharing.world++;refusal(m,p);polygon.refused+=due.length;back.push(...due);continue}
    (m.queue??=[]).push({p,due,at:ms()});polygon.given+=due.length;serve(m)
  }
  if(back.length){raw(p.node.sock,note(p.batch,BACK,CALL,words(back)));polygon.back+=back.length}
}
function serve(n){
  while(n.queue?.length&&!n.help&&!n.jobs.size&&!n.syncing&&!n.sock.destroyed){
    const {p,due,at}=n.queue.shift();if(!due.length||!open.has(p.batch)||p.node.sock.destroyed)continue
    // cfg.poly.stale (ms, off by default): a list that waited that long is no help any more: the owner takes pieces back after 60 ms at the latest and draws them itself. At once back to it.
    if(cfg.poly.stale&&ms()-at>cfg.poly.stale){raw(p.node.sock,note(p.batch,BACK,CALL,words(due)));polygon.stale=(polygon.stale??0)+due.length;continue}
    if(!mayDraw(p.who,n)||(p.book&&(!may(n,ms())||n.print!==p.node.print||!n.shares))||!same(n,p)){raw(p.node.sock,note(p.batch,BACK,CALL,words(due)));polygon.refused+=due.length;continue}
    if(cfg.poly.fit&&p.tiles){const q=views_.get(p.who);if(q){const w=new Map(due.map(j=>[j,guess(q,p.tiles[j])]));due.sort((a,b)=>w.get(b)-w.get(a))}}else due.sort((a,b)=>b-a)      // the most expensive first, so that none is left over at the end
    p.log?.push(['list',ms()-p.begun,n.id,due.length]);                                              // an owner that is through takes the lowest numbers back first: helpers come from the other end, so nothing is drawn twice
    const batch=number=number>=0x7ffffff0?0x70000000:number+1,o=Buffer.concat([p.packet,words([due.length]),words(due)]);o.writeUInt32LE(batch,4);o.writeUInt32LE(105,16)
    n.help={p,at:ms(),sent:ms(),batch,node:n,due:[...due],count:due.length};p.served=true;p.helpers.add(n);helps.set(batch,n.help);sharing.lists++;sharing.handed+=due.length;passOrder(n.sock,o,n)
  }
}
// ---- partition (cfg.poly.part, off by default; needs workers that know the message ASSIGN): one convex polygon per machine over the whole picture (partition.mjs), whatever strips it crosses.
// The layout is fixed when the first strip of a picture goes out. Every owner hears WITH its order which pieces of its strip it draws and which units elsewhere; machines without a strip get
// one order for their polygon. Nobody is called or asked. What the machines measure moves the borders of the next picture.
let partLog=[]
const ASSIGN=4,CENTRE=Array.from({length:UN},(_,u)=>[(u%UX)*128+64,Math.min(1072,(u/UX|0)*32+16)])
const FINE=cutHeat(new Float64Array(GW*GH).fill(1),null,0)
// The video fields of the last 3 s, each with the machine that encodes it.
const fieldsNow=q=>{const t=ms();return [...q.strips.values()].filter(s=>t-s.at<3000).map(s=>({x0:s.x0,y0:s.y0,x1:s.x1,y1:s.y1,id:s.id}))}
// The cost of every 32 x 8 cell in one flat array, used again for every picture (cfg.poly.quick).
let fineAt=null,fineOut=null
function fineWork(heat){
  if(!fineAt){if(FINE.n!==8100)throw RangeError('fine cells');fineAt=Int32Array.from({length:8100},(_,i)=>((i/60|0)*8/CELL|0)*GW+i%60*32/CELL);fineOut=new Float64Array(8100)}
  for(let i=0;i<fineAt.length;i++){const k=fineAt[i];fineOut[i]=.5*(heat[k]+heat[k+1])}
  return fineOut
}
// The same table of pieces as below, straight from the flat list: cut at the borders of the strips in the same order, the costs added in the same order.
const TX=new Int32Array(8100),TY=new Int32Array(8100),TW=new Int32Array(8100),TH=new Int32Array(8100),TU=new Int32Array(8100),TC=new Float64Array(8100)
function quickTable(c,F,fee,borders,rows){
  const p=c.pieces,A=borders.filter(b=>!(b%32)).map(b=>b/32),B=rows.filter(b=>!(b%8)).map(b=>b/8);let n=0
  const put=(x,y,w,h,m)=>{
    if(w>1)for(let i=0;i<A.length;i++){const b=A[i];if(b>x&&b<x+w){put(x,y,b-x,h,m);put(b,y,x+w-b,h,m);return}}
    if(h>1)for(let i=0;i<B.length;i++){const b=B[i];if(b>y&&b<y+h){put(x,y,w,b-y,m);put(x,b,w,y+h-b,m);return}}
    let t=fee;for(let r=y;r<y+h;r++)for(let k=r*60+x,e=k+w;k<e;k++)t+=F[k];TX[n]=x;TY[n]=y;TW[n]=w;TH[n]=h;TC[n]=t;TU[n++]=m}
  for(let i=0;i<p.n;i++)put(p.x[i],p.y[i],p.w[i],p.h[i],p.m[i])
  const code=new Uint32Array(n),px=(a,k)=>{const o=new Int32Array(n);for(let i=0;i<n;i++)o[i]=a[i]*k;return o}
  for(let i=0;i<n;i++)code[i]=(0x800000|(TH[i]-1)<<16|(TW[i]-1)<<14|TY[i]<<6|TX[i])>>>0
  return {rects:{n,x:px(TX,32),y:px(TY,8),w:px(TW,32),h:px(TH,8),c:TC.slice(0,n),code},unit:TU.slice(0,n)}
}
// floor: the earliest end as mixstep.mjs works it out, with a fee for every piece. least: the same without fees, as judgeLayout measures (it knows none): no layout is judged better than that.
// A piece of 32 x 8 goes out in four bands of two rows, each to another thread (worker.cpp, LONE-PIECES): it holds its machine up only as long as its longest band, up to .31 of it. All larger pieces
// are still one thread's work. quickstep.mjs counts the same.
// Only programs with that split (SPLIT, by their print): for all others BAND is 1 and everything counts as before. Set for every layout anew.
const SPLIT=new Set(['81854499731a5fb7f5a8f4d455a556e7','304f90e7031e2888d3fabdc9f51ed719','70ae0fc1eed2f13f7d84e9fa4bc7bb71','00a8fdc6cb88fdb3102a0ba09ab0e490','a61e881f5b720ceeadf75501add2bd0b','d61ea5812aa5295da30d1a411a717b46','88768ab0c3d8d9ce1f6c6839b3530b47','3180cb9b5e848d716a3da57a373c5a1e','d9e5d10f3b371b06747821719073c79f','ad63ed405822a6a885967b58ade2ec06','3c0da91bbbd27a9430b1986109c2c6ea','ea543384ec89afe82d3733273ed24cd3','14fa70a746344baebcc6d88b3976eb6e','04b22a7d2f4f51f7e49d8517ec89d4b6','24f57524e8223850381a4d868d292f4f','64e7574ed8e93cc3037d4520f3c3d3d0','e603e651867e4094755fc349eb701045','6938f7eaf74cc3c5b1371205836ef6d8','0de7ad682c159da505300eef091202b2','5ee97170b761043cedd9a2116f47ee0f','4d95e98f8d29456fbfaf3c08ad3edd2c','e287ec248f2ba702350ec1cad72511b4','5dff2ac4ad6a45914e4685ba1839e565'])
let BAND=1
const held1=(R,i,v)=>R.w[i]===32&&R.h[i]===8?BAND*v:v
function idealEnd(heat,speed,extra,seat,fee){
  let work=0,hot=0,free=0;for(let r=0;r<135;r++){const k0=(r*8/CELL|0)*GW;for(let c=0;c<60;c++){const v=.5*(heat[k0+2*c]+heat[k0+2*c+1]);work+=v;if(v+fee>hot)hot=v+fee}free+=60*fee/(r>=132?12:16)}
  let all=0,delay=0,path=0,hard=1/0;for(let i=0;i<speed.length;i++){all+=speed[i];delay+=speed[i]*extra[i];path=Math.max(path,extra[i]);hard=Math.min(hard,extra[i]+BAND*hot*seat[i].cores/speed[i])}
  const least=(work+delay)/all;return {floor:Math.max(hard,path,(work+delay+free)/all),least:least>path?least:0}
}
function idsOf(unit,seat){const l=new Int32Array(unit.length);for(let i=0;i<l.length;i++)l[i]=seat[unit[i]].id;return l}
function costOf(R){const m=new Map(),a=R.code,c=R.c;for(let i=0;i<a.length;i++)m.set(a[i],c[i]);return m}
function mixedPlan(q,heat,seat,speed,extra,borders,o,rows=[]){
  const fee=o.fee??.3,part=i=>{const y=FINE.y[i],x=FINE.x[i],k=(y/CELL|0)*GW+x/CELL;return .5*(heat[k]+heat[k+1])}
  const quick=o.quick===true,c=q.mix=(quick?advanceQuick:advanceMixed)(q.mix,quick?fineWork(heat):Array.from({length:FINE.n},(_,i)=>[FINE.x[i],FINE.y[i],32,8,part(i),fee]),seat.map((n,i)=>({id:n.id,cores:n.cores,speed:speed[i],way:extra[i]})),{blend:1,extra:fee,top:o.top,band:BAND})
  const ready=quick?quickTable(c,fineOut,fee,borders,rows):null
  if(ready){const ms=new Float64Array(seat.length),P=[];for(const a of c.areas){ms[a.m]=a.ms;const l=[];for(let j=0;j<a.points.length;j+=2)l.push([a.points[j],a.points[j+1]]);P[a.m]=l}return {...ready,P,r:{ms,max:c.max,spread:c.spread,ideal:c.floor}}}
  const at=new Float64Array(60*135);for(let i=0;i<FINE.n;i++)at[FINE.y[i]/8*60+FINE.x[i]/32]=part(i)
  const X=[],Y=[],V=[],G=[],C=[],U=[],put=(x,y,w,h,m)=>{const b=w>32?borders.find(b=>b>x&&b<x+w&&!(b%32)):undefined;if(b){put(x,y,b-x,h,m);put(b,y,x+w-b,h,m);return}
    const k_=h>8?rows.find(b=>b>y&&b<y+h&&!(b%8)):undefined;if(k_){put(x,y,w,k_-y,m);put(x,k_,w,y+h-k_,m);return}
    let t=fee;for(let r=y/8;r<(y+h)/8;r++)for(let k=x/32;k<(x+w)/32;k++)t+=at[r*60+k];X.push(x);Y.push(y);V.push(w);G.push(h);C.push(t);U.push(m)}
  c.pieces.forEach((a,i)=>put(a.x,a.y,a.w,a.h,c.who[i]))
  const n=X.length,I=l=>Int32Array.from(l),rects={n,x:I(X),y:I(Y),w:I(V),h:I(G),c:Float64Array.from(C),code:Uint32Array.from(X,(x,i)=>(0x800000|(G[i]/8-1)<<16|(V[i]/32-1)<<14|(Y[i]/8)<<6|x/32)>>>0)}
  const ms=new Float64Array(seat.length),P=[];for(const a of c.areas){ms[a.m]=a.ms;const l=[];for(let j=0;j<a.points.length;j+=2)l.push([a.points[j],a.points[j+1]]);P[a.m]=l}
  return {rects,unit:Int32Array.from(U),P,r:{ms,max:c.max,spread:c.spread,ideal:c.floor}}
}
// How far the camera went since the last layout: metres (positions are in 1,000 km) and turn or zoom in rad. The picture number is no help: the world's clock is in it and runs on at rest.
function moved(a,b){if(!a||!b)return null;const d=(u,v)=>Math.hypot(u[0]-v[0],u[1]-v[1],u[2]-v[2]);return [1e6*d(a[0],b[0]),Math.max(d(a[1],b[1]),d(a[2],b[2]),Math.abs(a[3]-b[3]))]}
// What a layout costs on this heat: per machine all its pieces over its speed, never less than its dearest piece on one thread.
function judgeLayout(rects,unit,speed,cores,extra,heat){
  const N=speed.length,load=new Float64Array(N),most=new Float64Array(N),c=new Float64Array(rects.n)
  for(let i=0;i<rects.n;i++){let v=0;const x=rects.x[i],y=rects.y[i],z=x+rects.w[i],d=y+Math.min(rects.h[i],1080-y);for(let r=y/CELL|0;r<GH&&r*CELL<d;r++){const t=(Math.min(d,r*CELL+CELL)-Math.max(y,r*CELL));for(let c=x/CELL|0;c<GW&&c*CELL<z;c++)v+=heat[r*GW+c]*((Math.min(z,c*CELL+CELL)-Math.max(x,c*CELL))*t)/(CELL*CELL)}c[i]=v;const m=unit[i];load[m]+=v;const one=held1(rects,i,v);if(one>most[m])most[m]=one}
  const ms=Float64Array.from(load,(v,m)=>v?Math.max(v/speed[m],most[m]*cores[m]/speed[m])+extra[m]:0);let max=0,min=1/0;for(const v of ms){if(v>max)max=v;if(v<min)min=v}
  return {ms,max,min,c}
}
// Machines of the layout in use that are missing in this picture: only their pieces go to others, dearest first, each to whoever would be through with it first.
// The layout itself is not touched: a machine that comes back gets its old polygon again.
function fillGone(rects,unit,speed,extra,heat){
  const N=speed.length,load=new Float64Array(N),open=[];
  for(let i=0;i<rects.n;i++){let v=0;each([rects.x[i],rects.y[i],rects.w[i],Math.min(rects.h[i],1080-rects.y[i])],(k,a)=>{v+=heat[k]*a/(CELL*CELL)});if(unit[i]<0)open.push([v,i]);else load[unit[i]]+=v}
  open.sort((a,b)=>b[0]-a[0]);for(const [v,i] of open){let b=0,t=1/0;for(let m=0;m<N;m++){const x=(load[m]+v)/speed[m]+extra[m];if(x<t){t=x;b=m}}unit[i]=b;load[b]+=v}
}
// A handful of pieces for a machine that starts late: only four threads work, and the whole picture waits for them. It gets none; the others take them, never itself.
// Null: nobody is in that state, or nobody else has a real share.
function noLone(rects,unit,seat,speed,extra,heat){
  const c=new Int32Array(seat.length);for(const i of unit)if(i>=0)c[i]++
  const lone=seat.map((n,i)=>c[i]>0&&c[i]<8&&(n.partPrep??0)>=50);if(!lone.includes(true)||!c.some(k=>k>=8))return null
  const u=Int32Array.from(unit,i=>i>=0&&lone[i]?-1:i);fillGone(rects,u,speed,Float64Array.from(extra,(v,i)=>c[i]<8&&(seat[i].partPrep??0)>=50?Infinity:v),heat)
  const cores=Float64Array.from(seat,n=>n.cores)
  const a=judgeLayout(rects,u,speed,cores,extra,heat)
  if(a.max>judgeLayout(rects,unit,speed,cores,extra,heat).max+1e-8)return null
  polygon.lonely=(polygon.lonely??0)+1
  return {u,a,lone}
}
// cfg.poly.own: which machine gets which polygon. rows = machines with a field, columns = polygons of the last layout, value = pixels of the polygon inside the machine's own field.
function ownFields(q,p,least){
  const t=ms(),ids=q.seat,at=new Map(ids.map((id,i)=>[id,i])),mine=new Map(),add=(id,b)=>{if(at.has(id)){const l=mine.get(id);if(l)l.push(b);else mine.set(id,[b])}}
  add(p.node.id,p.field);for(const [s,f] of q.strips)if(s!==p.stream&&t-f.at<3000)add(f.id,[f.x0,f.y0,f.x1,f.y1])
  const rows=[...mine.keys()],n=rows.length,N=ids.length,h=q.held,R=h.rects;if(!n)return
  const M=rows.map(()=>new Float64Array(N)),own=rows.map(id=>mine.get(id)),H=h.unit,X=R.x,Y=R.y,V=R.w,G=R.h,col=Int32Array.from(H,k=>at.get(k)??-1)
  for(let u=0;u<R.n;u++){const c=col[u];if(c<0)continue;const x=X[u],y=Y[u],z=x+V[u],d=Math.min(1080,y+G[u])
    for(let k=0;k<n;k++)for(let l=own[k],e=0;e<l.length;e++){const b=l[e];const w=Math.min(z,b[2])-Math.max(x,b[0]),v=Math.min(d,b[3])-Math.max(y,b[1]);if(w>0&&v>0)M[k][c]+=w*v}}
  const sum=w=>w.reduce((a,c,k)=>a+M[k][c],0),now=rows.map(id=>at.get(id))
  const climb=w=>{const free=new Set(ids.keys());for(const c of w)free.delete(c)
    for(let go=true,g=0;go&&g<40;g++){go=false
      for(let i=0;i<n;i++){for(const c of [...free])if(M[i][c]>M[i][w[i]]+1){free.add(w[i]);free.delete(c);w[i]=c;go=true}
        for(let j=0;j<i;j++)if(M[i][w[j]]+M[j][w[i]]>M[i][w[i]]+M[j][w[j]]+1){[w[i],w[j]]=[w[j],w[i]];go=true}}}
    return w}
  const first=[],left=new Set(ids.keys());for(let k=0;k<n;k++){let b=-1;for(const c of left)if(b<0||M[k][c]>M[k][b])b=c;first.push(b);left.delete(b)}
  const a=climb(now.slice()),b=climb(first),best=sum(b)>sum(a)+1?b:a,gain=(sum(best)-sum(now))/2073600
  polygon.own=+(sum(now)/2073600).toFixed(3)
  if(gain<least)return
  // polygon c now belongs to to[c]; machines without a field keep theirs if nobody took it, the others take what is left over
  const to=new Array(N).fill(null),used=new Set();best.forEach((c,k)=>{to[c]=rows[k];used.add(rows[k])})
  ids.forEach((id,c)=>{if(to[c]===null&&!used.has(id)){to[c]=id;used.add(id)}})
  const rest=ids.filter(id=>!used.has(id));for(let c=0;c<N;c++)if(to[c]===null)to[c]=rest.pop()
  const turn=new Map(ids.map((id,c)=>[id,to[c]])),v=id=>turn.get(id)??id
  let mix;if(q.mix){const old=new Map(q.mix.areas.map(a=>[a.id,a])),leaf=k=>k?.left?{...k,left:leaf(k.left),right:leaf(k.right)}:k&&{...k,id:v(k.id)}
    mix={...q.mix,areas:q.mix.areas.map(a=>{const id=v(a.id),m=old.get(id)??a,e={...a,id};for(const k of ['cores','rate','way','speed'])if(k in m)e[k]=m[k];return e}),pieces:q.mix.pieces.map(x=>({...x,id:v(x.id)})),tree:leaf(q.mix.tree)}}
  q.held={...h,unit:h.unit.map(v),ids:h.ids.map(v),P:new Map([...h.P].map(([id,l])=>[v(id),l]))};q.seat=ids.map(v);if(mix)q.mix=mix
  polygon.ownSwaps=(polygon.ownSwaps??0)+1;polygon.own=+(sum(best)/2073600).toFixed(3)
}
// Counts only: why a machine got no polygon in a picture. polygon.left = {reason: times}, polygon.leftBy = {machine: {reason: times}}, polygon.leftOf = machines x pictures. The first reason that holds counts.
function leftOut(list,p,t,{busy,late,mute}){
  const c=settingsNow()??last??{},rows=c.shareRows??cfg,on=new Set(list),all=polygon.left??={},by=polygon.leftBy??={};const few=2*list.length<nodes.size?[]:null;polygon.leftOf=(polygon.leftOf??0)+nodes.size
  for(const n of nodes.values())if(!on.has(n)){
    const w=n.sock.destroyed?'gone':n.syncing?'syncing':!n.shares?'cannot share':n.print!==p.node.print?'other program':!n.helper&&(c.mask?.length&&!c.mask.includes(n.id)||c.regionMask?.length&&!c.regionMask.includes(n.id))?'masked'
      :rows?.not?.includes(n.id)?'named in not':n.supply?.until>t?'rests, host takes time':n.skipUntil>t?'set aside':mute(n)?'owes an old answer':busy(n)?'draws an older field':late(n)?'draws older pieces':list.length>=MOST?'over most':'other world'
    few?.push([n,w]);all[w]=(all[w]??0)+1;const m=by[n.id]??={};m[w]=(m[w]??0)+1
  }
  if(few)fewWhy(list,p,few)
}
// At rest: only the borders of the strips moved. The areas stay with their machines, their pieces are cut at the new borders as well. Too many small pieces by now = a new layout, as before.
function cutAgain(q,key,borders,rows){
  const h=q.held;if(!h||h.key===key)return h
  const X=[],Y=[],V=[],G=[],U=[],R=h.rects,A=borders.filter(b=>!(b%32)),B=rows.filter(b=>!(b%8)),put=(x,y,w,z,u)=>{const a=A.find(b=>b>x&&b<x+w);if(a!==undefined){put(x,y,a-x,z,u);put(a,y,x+w-a,z,u);return}const c=B.find(b=>b>y&&b<y+z);if(c!==undefined){put(x,y,w,c-y,u);put(x,c,w,y+z-c,u);return}X.push(x);Y.push(y);V.push(w);G.push(z);U.push(u)}
  for(let i=0;i<R.n;i++)put(R.x[i],R.y[i],R.w[i],R.h[i],h.unit[i])
  const n=X.length,first=h.first??R.n;if(n>1.4*first+40)return h
  polygon.settleCuts=(polygon.settleCuts??0)+1
  return q.held={...h,key,first,unit:U,rects:{n,x:Int32Array.from(X),y:Int32Array.from(Y),w:Int32Array.from(V),h:Int32Array.from(G),c:new Float64Array(n),code:Uint32Array.from(X,(x,i)=>(0x800000|(G[i]/8-1)<<16|(V[i]/32-1)<<14|(Y[i]/8)<<6|x/32)>>>0)}}
}
// Movement: the long memory of the rest must not slow down learning now.
function awake(R,h){if(R.n)for(let i=0;i<h.sure.length;i++)if(h.sure[i]>24)h.sure[i]=24;R.n=R.wins=R.k=R.m=R.v=0;R.at=undefined}
// How much does the planned end of one and the same layout scatter from picture to picture? Judged on the single picture's costs; the average of k pictures scatters by the root of k less.
function ownedBy(l){const g=new Int32Array(GW*GH).fill(-1),R=l.rects;for(let i=0;i<R.n;i++){const e=R.y[i]+R.h[i]-1>>4,d=R.x[i]+R.w[i]-1>>4;for(let r=R.y[i]>>4;r<=e;r++)for(let c=R.x[i]>>4;c<=d;c++)g[r*GW+c]=l.unit[i]}return g}      // cell -> number of its machine
function scatter(R,q,h,seen){
  const at=new Map(q.held.ids.map((id,i)=>[id,i])),N=at.size,cores=Float64Array.from(q.held.ids,id=>nodes.get(id)?.cores??8),one=new Float64Array(seen.length);let any=false;{const s=seen,o=h.out;for(let i=0;i<s.length;i++){const v=s[i];if(v>=0){one[i]=v;any=true}else one[i]=o[i]}}if(!any)return
  const x=Math.log(judgeLayout(q.held.rects,Int32Array.from(q.held.unit,id=>at.get(id)),Float64Array.from(q.held.ids,(id,i)=>cores[i]*(nodes.get(id)?.partPace??1)),cores,new Float64Array(N),one).max+1e-9),d=x-R.m;R.k++;R.m+=d/R.k;R.v+=d*(x-R.m)
}
function slowPlan(ms,why){const c=polygon.slow??={plans:0,over5:0,over10:0,over20:0,why5:{},why20:{}};c.plans++;if(ms>5){c.over5++;c.why5[why]=(c.why5[why]??0)+1}if(ms>10)c.over10++;if(ms>20){c.over20++;c.why20[why]=(c.why20[why]??0)+1}}
// ---- Several players drawing at once: a machine finishes one order after another, so a layout that counts on a machine of somebody else waits for his picture too, and one made only of the machines
// idle at this very instant can be left with two or three. So every machine has one player: the holder of a strip its strip's player (or players), the others are dealt out so that all have
// the same number, and stay dealt until a player or a machine comes or goes. With one player nothing of this happens.
const MOST=128            // machines for one picture
const dealt=new Map()      // machine without a strip -> player
const dealtTo=new Map();let dealtKey=''      // its last player, for the count; the players and their parts at the last dealing
function several(who,t){
  const all=[who];for(const [w,q] of views_)if(w!==who&&here(w)!==false&&t-(q.at??-1e9)<3000&&[...q.strips.values()].some(s=>t-s.at<3000))all.push(w)
  if(all.length<2){dealt.clear();return null}
  const part_=new Map(all.map(w=>[w,partOf(w)])),has=new Map(all.map(w=>[w,0])),holds=new Map();for(const w of all)for(const s of views_.get(w)?.strips.values()??[])if(t-s.at<3000){let h=holds.get(s.id);if(!h)holds.set(s.id,h=new Set());h.add(w)}
  for(const h of holds.values())for(const w of h)has.set(w,has.get(w)+1/h.size)
  const marks=new Set([...holds.keys()].map(id=>nodes.get(id)?.print).filter(Boolean)),there=[...nodes.values()].filter(n=>!holds.has(n.id)&&n.shares&&(!marks.size||marks.has(n.print))&&!n.sock.destroyed),free=there.filter(n=>may(n,t)),least=n=>{let b=null;for(const w of all)if(mayDraw(w,n)&&(b===null||has.get(w)/part_.get(w)<has.get(b)/part_.get(b)))b=w;return b},give=(n,w)=>{const o=dealtTo.get(n.id);if(o!==undefined&&o!==w)polygon.dealtMoved=(polygon.dealtMoved??0)+1;dealtTo.set(n.id,w);dealt.set(n.id,w);has.set(w,has.get(w)+1)}
  const ids=new Set(there.map(n=>n.id));for(const id of dealt.keys())if(!ids.has(id))dealt.delete(id);const key=[...all].sort((a,b)=>a-b).map(w=>w+':'+part_.get(w).toFixed(2)).join(),bear=key===dealtKey?Math.max(.5,.15*free.length/all.length):.5;dealtKey=key
  const rest=[];for(const n of free){const own=homeOf(n.id);if(has.has(own)&&mayDraw(own,n))dealt.set(n.id,own);const w=dealt.get(n.id);if(has.has(w)&&mayDraw(w,n))has.set(w,has.get(w)+1);else{dealt.delete(n.id);rest.push(n)}}
  for(const n of rest){const w=least(n);if(w!==null)give(n,w)}
  for(const n of free){if(homeOf(n.id)!==undefined)continue;const w=dealt.get(n.id),b=least(n);if(w!==undefined&&b!==null&&(has.get(w)-1)/part_.get(w)>(has.get(b)+bear)/part_.get(b)){has.set(w,has.get(w)-1);give(n,b)}}      // two more than somebody else: one goes over
  polygon.players=Math.max(polygon.players??0,all.length);polygon.homes=homesNow();return {mine:n=>dealt.get(n.id)===who}
}
// How long, by the layouts, a machine is still at work for somebody else (ms).
function others(n,who,t){
  let l=0;const h=n.partNow;if(h&&!h.race&&h.who!==who)l=Math.max(l,h.sent+(h.part.due.get(n.id)??0)-t)
  for(const p of open.values())if(p.node===n&&p.who!==who)l=Math.max(l,p.part?.due?(p.begun??p.at??t)+Math.max(0,...p.part.due.values())-t:60)
  return Math.min(400,Math.max(0,l))
}
// ---- Whole-strip rule: strips that have no order in this picture (their machine still draws the one before). touched: cells of such a strip. none: cells nobody needs, at least 32 pixels from every ordered strip.
function idleCells(p){
  if(!p.gaps)return null
  const touched=new Uint8Array(GW*GH),whole=new Uint8Array(GW*GH),none=new Uint8Array(GW*GH)
  for(const g of p.gaps){
    for(let r=g.y0/CELL|0;r<Math.min(GH,Math.ceil(g.y1/CELL));r++)touched.fill(1,r*GW+(g.x0/CELL|0),r*GW+Math.min(GW,Math.ceil(g.x1/CELL)))
    for(let r=Math.ceil(g.y0/CELL);r<(g.y1>=1080?GH:g.y1/CELL|0);r++)whole.fill(1,r*GW+Math.ceil(g.x0/CELL),r*GW+(g.x1/CELL|0))
  }
  const far=Math.ceil(32/CELL)
  for(let y=0;y<GH;y++)for(let x=0;x<GW;x++){let ok=1;for(let r=Math.max(0,y-far);ok&&r<=Math.min(GH-1,y+far);r++)for(let u=Math.max(0,x-far);u<=Math.min(GW-1,x+far);u++)if(!whole[r*GW+u]){ok=0;break}none[y*GW+x]=ok}
  return {touched,none}
}
function leaveOut(part,idle,seat,speed){
  const R=part.rects,U=part.unit=Int32Array.from(part.unit),off=new Map(),has=new Set();let n=0
  for(let i=0;i<R.n;i++){
    let ok=true;const x1=Math.min(GW,Math.ceil((R.x[i]+R.w[i])/CELL)),y1=Math.min(GH,Math.ceil((R.y[i]+R.h[i])/CELL))
    for(let r=R.y[i]/CELL|0;ok&&r<y1;r++)for(let u=R.x[i]/CELL|0;u<x1;u++)if(!idle.none[r*GW+u]){ok=false;break}
    if(ok){off.set(U[i],(off.get(U[i])??0)+(part.cost.get(R.code[i])??0));U[i]=-1;n++}else has.add(U[i])
  }
  seat.forEach((m,i)=>{const c=off.get(m.id);if(c)part.due.set(m.id,Math.max(0,(part.due.get(m.id)??0)-c/speed[i]))})
  for(let i=0;i<part.columns.length;i++)if(idle.touched[i])part.columns[i]=1
  part.idle=idle
  polygon.leftStrips=(polygon.leftStrips??0)+part.first.gaps.length;polygon.leftPieces=(polygon.leftPieces??0)+n
  // At rest the held layout can leave a machine without any piece: it takes from whoever is latest, as a machine does that is through.
  const free=seat.filter(m=>!has.has(m.id));if(free.length)setTimeout(calmly(()=>{for(const m of free)if(nodes.get(m.id)===m&&!part.owners.has(m.id))partRace(m,part)}),5)
}
// ---- The first picture after a jump: nobody knows its costs yet, and those of the place before are wrong. It is cut into even small pieces and every machine gets some from everywhere, so that nobody gets the dear part alone.
// The rule of filmFor: more than 50 m and 30 times the usual step, or more than 90 degrees at once; the second long step of a flight is speed.
function leapt(q,cam){
  const m=moved(q.cam,cam);if(!m)return false
  const way=q.cam[0].map((v,i)=>cam[0][i]-v),before=q.leapWay,far=m[0]>50&&m[0]>30*(q.leapStep??0),speed=far&&q.leapLast>.5*m[0]&&q.leapLast<2*m[0]&&way.reduce((a,v,i)=>a+v*before[i],0)*1e12>.7*m[0]*q.leapLast;q.leapLast=far?m[0]:0;q.leapWay=way
  if(m[1]>1.415||far&&!speed)return true
  q.leapStep=m[0]<.01?0:speed||q.leapStep===undefined?m[0]:.8*q.leapStep+.2*m[0];return false
}
function spreadOut(speed,borders,rows,quickTurn=false){
  const N=speed.length,w=N<32&&!quickTurn?128:64,h=N<64?32:16,X=[],Y=[],V=[],G=[]
  const add=(x,y,a,b)=>{const i=borders.find(k=>k>x&&k<x+a&&!(k%32));if(i){add(x,y,i-x,b);add(i,y,x+a-i,b);return}
    const j=rows.find(k=>k>y&&k<y+b&&!(k%8));if(j){add(x,y,a,j-y);add(x,j,a,y+b-j);return}X.push(x);Y.push(y);V.push(a);G.push(b)}
  for(let y=0;y<1080;y+=h)for(let x=0;x<1920;x+=w)add(x,y,w,Math.min(h,1080-y))
  const n=X.length,I=l=>Int32Array.from(l),unit=new Int32Array(n),load=new Float64Array(N),gcd=(a,b)=>b?gcd(b,a%b):a;let g=Math.round(n*.618);while(gcd(g,n)>1)g++
  for(let k=0;k<n;k++){const i=k*g%n;let b=0,c=1/0;for(let m=0;m<N;m++){const v=(load[m]+V[i]*G[i])/speed[m];if(v<c-1e-9){c=v;b=m}}unit[i]=b;load[b]+=V[i]*G[i]}
  return {unit,rects:{n,x:I(X),y:I(Y),w:I(V),h:I(G),c:new Float64Array(n),code:Uint32Array.from(X,(x,i)=>(0x800000|(G[i]/8-1)<<16|(V[i]/32-1)<<14|(Y[i]/8)<<6|x/32)>>>0)}}
}
// ---- At rest: which machine has really become slower?
// Its own pieces of one order, thread time against plan, whoever else helped it out. An order that was broken off with work left for all threads: all of them drew the whole time. One without a single piece: as slow as that, at least.
const PACE_KEEP=1/12
// A machine prepares the ground before its first piece, and every thread's first piece holds that waiting. It belongs to the machine and
// the picture, once, not to the place that piece shows. The first piece to arrive tells how long it was (age: since its order, less the
// way); it only counts as waiting if it is far above what this machine's later pieces take. A machine that reports drawing alone
// is left as it is: then the first piece is short, though it came late.
function bareTime(n,part,took,plan,age){
  let w=n.wait_;if(w?.part!==part){if(w?.later>2)n.laterMs=w.sum/w.later;w=n.wait_={part,ms:-1,left:n.cores||1,later:0,sum:0}}
  if(w.ms<0&&age!==undefined){
    const came=Math.max(0,age-Math.min(60,n.partWay??10)),draw=Math.min(plan>0?plan:0,.2*took),least=Math.max(20,3*(n.laterMs??0)),was=n.partPrep??0
    w.ms=Math.min(took,came)>least?Math.min(took,came)-draw:0
    n.partPrep=.5*was+.5*(came>least?Math.min(400,Math.max(0,came-draw)):0)
  }
  if(w.ms>0&&w.left>0&&took>=w.ms){w.left--;return Math.max(.05,took-w.ms)}
  w.later++;w.sum+=took;return took
}
function measuredPace(n,ratio,at=ms()){
  n.partRatio=ratio
  if(!(n.partPace>=.6&&ratio>=.5&&Number.isFinite(ratio))){
    n.quickStart=n.quickLast=undefined
    return
  }
  if(!(at>=n.quickLast&&at-n.quickLast<3000))n.quickStart=at
  n.quickLast=at
}
function paceNote(h,cut){
  if(!h.part.calm)return;const n=h.node,c=n.cores,T=ms()-h.sent-Math.min(60,n.partWay??10);let due=h.due_??0,took=h.took_??0
  if(cut&&T>5&&h.units.size>=c){let w=0;for(const k of h.units)w+=h.part.cost.get(k)??0;due+=.5*c*w/h.units.size;took=c*T}
  else if(cut&&!(took>0)&&T>5){for(const k of h.units)due=Math.max(due,h.part.cost.get(k)??0);took=T}
  if(due>0&&took>3){const plan=(h.part.due.get(n.id)??0)*(n.partPace??1);n.paceNow=Math.log(took/due+(!h.alone&&plan>5?(n.beginLate??0)/plan:0));n.paceDue=h.part.due.get(n.id)??0}
}
// The scatter of all machines in this picture is the measure. For each a sum grows by what it was later than 1.75 times that, never below 0; at 5 it is no chance any more. One or two orders alone are never enough. Its speed is then the mean
// of the orders that made the sum. Who was slowed down here and is quick again gets its speed back in the same way.
// At rest a machine without a piece is not measured: a speed that once fell would stay so, and it would never get a piece again. After three pictures with nothing it gets one test piece, which another machine draws as well and nobody waits for (probeOrders).
// Quick enough: back with the speed measured there. Still slow: the next test after twice the time, at most a minute.
function paceIdle(seat,part,calm){
  for(const n of seat){if(!calm||part?.due?.get(n.id)>0||(n.partPace??1)>=.6){n.idle_=0;n.trial=undefined;continue}n.idle_=(n.idle_??0)+1;if(n.idle_>=3&&!n.probe)n.trial??={next:0,wait:2000}}
}
function trialOver(h){
  const n=h.node;if(h.told_||!n.trial||!(h.sum_>0)||!(h.cost_>0))return;h.told_=true      // no time measured: says nothing, the next test comes anyway
  const x=h.sum_/h.cost_/(silent_.need>0?silent_.need:1)
  if(x<=1.5){n.partPace=Math.max(.6,Math.min(1,1/x));n.partRatio=0;n.paceDown=n.paceUp=undefined;n.paceSlow=false;n.trial=undefined;n.idle_=0;polygon.settleBack=(polygon.settleBack??0)+1}
  else{n.trial.wait=Math.min(60000,2*n.trial.wait);n.trial.next=ms()+n.trial.wait;polygon.settleStill=(polygon.settleStill??0)+1}
}
function paceJudge(q,seat,calm){
  const l=[],D=[];if(!calm){for(const n of seat)n.paceNow=n.paceUp=n.paceDown=n.paceReal=undefined;for(const n of seat)n.paceSeen=false;return l}
  for(const n of seat)n.paceSeen=false
  for(const n of seat)if(n.paceNow!==undefined)D.push(n.paceNow+Math.log(n.partPace??1))
  for(const n of seat)n.paceReads=n.paceNow===undefined?0:D.length
  if(D.length<8){for(const n of seat)n.paceNow=undefined;return l}
  D.sort((a,b)=>a-b);const m=D[D.length>>1],sd=1.48*D.map(d=>Math.abs(d-m)).sort((a,b)=>a-b)[D.length>>1];q.paceSd=q.paceSd?.9*q.paceSd+.1*sd:sd
  const unit=Math.max(.3,q.paceSd),add=(s,e)=>{const u=Math.min(4,e/unit)-1.75;if(!s||s.sum+u<=0)return u>0?{sum:u,n:1,all:e}:undefined;return {sum:s.sum+u,n:s.n+1,all:s.all+e}}
  for(const n of seat){
    if(n.paceNow===undefined)continue;const e=n.paceNow+Math.log(n.partPace??1)-m;n.paceNow=undefined;n.paceSeen=true;if(n.paceDue>0){const v=n.paceDue*Math.exp(e);n.paceReal=n.paceReal?.8*n.paceReal+.2*v:v}
    n.paceDown=add(n.paceDown,e);n.paceUp=n.paceSlow?add(n.paceUp,-e):undefined
    if(n.paceDown?.sum>5){n.partPace=Math.max(.03,(n.partPace??1)*Math.exp(-n.paceDown.all/n.paceDown.n));n.paceDown=n.paceUp=undefined;n.paceSlow=true;n.partRatio=0;l.push(n);polygon.settleSlower=(polygon.settleSlower??0)+1}
    else if(n.paceUp?.sum>5){n.partPace=Math.min(1,(n.partPace??1)*Math.exp(n.paceUp.all/n.paceUp.n));n.paceDown=n.paceUp=undefined;n.paceSlow=n.partPace<.7;n.partRatio=0;polygon.settleQuicker=(polygon.settleQuicker??0)+1}
    else n.partPace=Math.min(1.6,Math.max(.03,(n.partPace??1)*Math.exp(-PACE_KEEP*Math.max(-.8,Math.min(.8,e)))))      // the places' costs settle, a machine's speed stays quick
  }
  // slowest against the middle one, what they really needed (mean of about five pictures): it must fall with the time of the rest
  const k=q.rest?.n;if(k===5||k===20||k===60){const v=seat.map(n=>n.paceReal).filter(x=>x>0).sort((a,b)=>a-b);if(v.length>7){const o=(polygon.paceRest??={})[k]??={n:0,slowest:0,tenth:0};o.n++;o.slowest+=v.at(-1)/v[v.length>>1];o.tenth+=v[Math.floor(.9*v.length)]/v[v.length>>1]}}
  return l
}
// Only its own area shrinks: the cheapest pieces it can still draw in time stay with it, the others go to whoever is through first. All other areas stay as they are.
function shedArea(h,n,seat,place,speed,extra,heat){
  const me=place.get(n.id),u=Int32Array.from(h.unit,id=>place.get(id)??-1),a=judgeLayout(h.rects,u,speed,Float64Array.from(seat,x=>x.cores),extra,heat),mine=[];let load=0,gone=0;const l=[...a.ms].filter((v,i)=>i!==me&&v>0).sort((x,y)=>x-y),end=l[Math.floor(.75*l.length)]??0      // not the slowest: another slowed machine may be that
  for(let i=0;i<u.length;i++)if(u[i]===me)mine.push(i)
  mine.sort((x,y)=>a.c[x]-a.c[y])
  for(const i of mine){const v=a.c[i];if((load+v)/speed[me]+extra[me]<=end&&v*n.cores/speed[me]+extra[me]<=end){load+=v;continue}u[i]=-1;gone++}
  if(!gone)return
  const away=[];for(let i=0;i<u.length;i++)if(u[i]<0&&place.has(h.unit[i]))away.push(i)
  fillGone(h.rects,u,speed,extra,heat);for(const i of away)h.unit[i]=seat[u[i]].id
  h.ids=[...new Set(h.unit)];polygon.settleShed=(polygon.settleShed??0)+1;polygon.settleShedPieces=(polygon.settleShedPieces??0)+gone
}
// At rest one machine can be left with several times the work of the others: its area came from a time when it was quicker, or the picture was still moving, and the layout is kept until a new one wins.
// So whoever ends last gives pieces away, one at a time and the dearest that helps, each to the machine that is through with it first. Only the holder of a piece changes, no border. Taken if the latest end falls by a tenth.
// A machine that already holds a piece beside it takes it first: scattered pieces make every machine prepare the whole picture. Only if that is not enough does anybody take it;
// the layout is loose then, and a new cut that is as even replaces it, at most every 2 s.
function evenOut(h,seat,place,speed,extra,heat){
  const N=seat.length,cores=Float64Array.from(seat,n=>n.cores),u=Int32Array.from(h.unit,id=>place.get(id)??-1),a=judgeLayout(h.rects,u,speed,cores,extra,heat),up=[...a.ms].filter(v=>v>0).sort((x,y)=>x-y),mid=up[up.length>>1]??0
  // even: the end if all who may draw shared everything, machines without a piece included. Many with nothing and the others all alike is not even.
  let sum=0,all=0;for(const v of a.c)sum+=v;for(let m=0;m<N;m++){all+=speed[m];sum+=speed[m]*extra[m]}
  if(up.length<3||(a.max<1.4*mid&&a.max<1.25*sum/all))return
  const own=Array.from({length:N},()=>[]),load=new Float64Array(N),ms=Float64Array.from(a.ms),end=m=>own[m].length?Math.max(load[m],longest(own[m])*cores[m])/speed[m]+extra[m]:0
  const longest=l=>{let t=0;for(const [v,i] of l){if(v<=t)break;t=Math.max(t,held1(h.rects,i,v))}return t}      // dearest first: nothing behind it can be longer
  for(let i=0;i<u.length;i++)if(u[i]>=0){own[u[i]].push([a.c[i],i]);load[u[i]]+=a.c[i]}
  for(const l of own)l.sort((x,y)=>y[0]-x[0])
  const R=h.rects,grid=new Int32Array(8100).fill(-1),beside=new Map(),all_=[...seat.keys()],row=(i,f)=>{const x=R.x[i]>>5,y=R.y[i]>>3,z=x+(R.w[i]>>5),d=Math.min(135,y+(R.h[i]>>3));for(let r=y;r<d;r++)for(let c=x;c<z;c++)f(c,r,x,y,z,d)};for(let i=0;i<u.length;i++)row(i,(c,r)=>{grid[r*60+c]=i})
  const near=i=>{let s=beside.get(i);if(!s){s=new Set();row(i,(c,r,x,y,z,d)=>{if(c===x&&c>0)s.add(grid[r*60+c-1]);if(c===z-1&&c<59)s.add(grid[r*60+c+1]);if(r===y&&r>0)s.add(grid[r*60-60+c]);if(r===d-1&&r<134)s.add(grid[r*60+60+c])});s.delete(-1);beside.set(i,s=[...s])}return s.map(j=>u[j]).filter(m=>m>=0)};let any=false
  const top=own.map(longest);let moves=0;for(;moves<1500;moves++){
    let w=0;for(let m=1;m<N;m++)if(ms[m]>ms[w])w=m
    let k=0,to=-1;for(;k<own[w].length&&to<0;k++){const v=own[w][k][0],one=held1(h.rects,own[w][k][1],v);let e=.98*ms[w];for(const m of any?all_:near(own[w][k][1]))if(m!==w){const x=Math.max(load[m]+v,Math.max(one,top[m])*cores[m])/speed[m]+extra[m];if(x<e){e=x;to=m}}
      if(to>=0||one*cores[w]/speed[w]+extra[w]>.98*ms[w])break}      // its dearest piece alone is that long: nothing else helps
    if(to<0){if(any||Math.max(...ms)<1.25*sum/all)break;any=true;moves--;continue}
    const [x]=own[w].splice(k,1),l=own[to];let p=l.findIndex(y=>y[0]<x[0]);if(p<0)p=l.length;l.splice(p,0,x);load[w]-=x[0];load[to]+=x[0];u[x[1]]=to;top[w]=longest(own[w]);top[to]=longest(l);ms[w]=end(w);ms[to]=end(to)
  }
  const b=judgeLayout(h.rects,u,speed,cores,extra,heat);if(!moves||b.max>.9*a.max)return
  for(let i=0;i<u.length;i++)if(u[i]>=0)h.unit[i]=seat[u[i]].id
  h.ids=[...new Set(h.unit)];if(any)h.loose=true;const c=polygon.evened??={n:0,pieces:0,before:0,after:0};c.n++;c.pieces+=moves;c.before+=a.max;c.after+=b.max
}
// Existing 12-strip dispatch only. The WeakMap neither mutates nor serializes cameras.
const directViews=new WeakMap()
// Retain the actual owner and cut, including unequal-width columns. No wire field.
const columnViews=new WeakMap()
function rememberColumns(jobs){
  let view=null
  const boxes=[]
  for(const [n,list] of jobs)for(const j of list){
    if(j.r.count!==12||j.r.banks||j.r.guard||j.prev||j.cut.half||j.cut.atlas||!j.v||view&&j.v!==view)return
    view=j.v
    const a=j.cut,{x,w}=a,left=a.left??0,right=a.right??0
    if(a.y!==0||a.h!==1080||!Number.isInteger(x)||!Number.isInteger(w)||x%16||w%16||w<32||x<0||x+w>1920||
      !Number.isInteger(left)||!Number.isInteger(right)||left<0||right<0||left>64||right>64||left>x||x+w+right>1920)return
    boxes.push({n,x,w,left,right})
  }
  if(!view||boxes.length!==12)return
  boxes.sort((a,b)=>a.x-b.x)
  let right=0
  for(const b of boxes){if(b.x!==right)return;right=b.x+b.w}
  if(right===1920)columnViews.set(view,{frame:view.frame,boxes})
}
// The interactive cut may contain several different vertical boundaries.
// Keep this map separate. Existing column-only fast paths retain their contract.
const pullViews=new WeakMap()
function rememberPull(jobs){
  pullCounts.mapCalls++
  let view=null,area=0
  const boxes=[],owners=new Set()
  for(const [n,list] of jobs)for(const j of list){
    if((j.r.count!==12&&(pullCounts.mapCount++,true))||(j.r.banks&&(pullCounts.mapBanks++,true))||(j.r.guard&&(pullCounts.mapGuard++,true))||(j.prev&&(pullCounts.mapPrev++,true))||(j.cut.half&&(pullCounts.mapHalf++,true))||(j.cut.atlas&&(pullCounts.mapAtlas++,true))||(!j.v&&(pullCounts.mapEmpty++,true))||
       (view&&j.v!==view&&(pullCounts.mapMixed++,true))||(owners.has(n.id)&&(pullCounts.mapDuplicate++,true)))return
    if(!view&&columnViews.has(j.v))return void pullCounts.mapColumn++
    view=j.v;owners.add(n.id)
    const {x=0,y,w=1920,h,left=0,right=0,top=0,bottom=0}=j.cut
    if(![x,y,w,h,left,right,top,bottom].every(Number.isSafeInteger)||
       x<0||y<0||w<64||h<64||x+w>1920||y+h>1080||
       (x|w|left|right)&15||(y|h|top|bottom)&7||
       Math.min(left,right,top,bottom)<0||Math.max(left,right,top,bottom)>64||
       left>x||top>y||x+w+right>1920||y+h+bottom>1080)return void pullCounts.mapBounds++
    for(const a of boxes)if(a.x<x+w&&x<a.x+a.w&&a.y<y+h&&y<a.y+a.h)return void pullCounts.mapOverlap++
    boxes.push({n,x,y,w,h,left,right,top,bottom});area+=w*h
  }
  if(!view||view.w!==1920||view.h!==1080||boxes.length!==12||area!==1920*1080)return void pullCounts.mapPartial++
  pullCounts.mapGrid++
  boxes.sort((a,b)=>a.y-b.y||a.x-b.x)
  pullViews.set(view,{frame:view.frame,boxes,grid:true})
}
export function rememberFields(jobs){
  rememberColumns(jobs)
  rememberPull(jobs)
  let view=null
  const boxes=[]
  for(const [n,list] of jobs)for(const j of list){
    if(j.r.count!==12||j.r.banks||j.r.guard||j.prev||j.cut.half||j.cut.atlas||!j.v||view&&j.v!==view)return
    view=j.v
    const a=j.cut
    if(a.w!==160||a.y!==0||a.h!==1080||a.x%160||a.x<0||a.x>=1920||boxes[a.x/160])return
    const left=a.left??0,right=a.right??0
    if(!(left>=0&&left<=32&&right>=0&&right<=32))return
    boxes[a.x/160]={n,left,right}
  }
  if(view&&boxes.length===12&&Array.from(boxes).every(Boolean))directViews.set(view,{frame:view.frame,boxes})
}
// Only change the transient map. A -1 cell belongs to the field that contains
// it. Restrict this to the exclusive interior, including all neighboring pads.
function localOwner(n,p){
  return nodes.get(n.id)===n&&n.shares&&n.print===p.node.print&&!n.syncing&&!n.sock.destroyed&&
    !n.jobs.size&&!n.partNow&&!n.partNext&&!n.help&&mayDraw(p.who,n)
}
function directFields(part,boxes,seat,speed){
  if(!boxes||part.apart||part.ids.size>=12||guard.spots.size||part.first.gaps?.length||part.first.waits?.length)return
  const extra=new Map(),skip=new Set()
  for(const {n} of boxes){
    if(part.ids.has(n.id))continue
    if(extra.has(n.id))skip.add(n.id)
    if(!localOwner(n,part.first))continue
    const v=n.cores*Math.max(.45,Math.min(1.2,n.partPace??1))
    if(v>0&&Number.isFinite(v))extra.set(n.id,.88*v)
  }
  for(const id of skip)extra.delete(id)
  if(!extra.size)return
  // The planner aligns to 32 x 8. A 16-pixel guard can otherwise leave no
  // whole interior piece at all. Preserve the guarded fringe at its sender.
  let R=part.rects,U=part.unit
  const load=new Map(),local=new Map(),capacity=new Map()
  let work=0,hands=0
  for(let i=0;i<seat.length;i++){capacity.set(seat[i].id,speed[i]);hands+=speed[i]}
  for(let i=0;i<R.n;i++){
    const c=R.c[i]
    if(!(c>=0&&Number.isFinite(c))||!capacity.has(U[i]))return
    work+=c;load.set(U[i],(load.get(U[i])??0)+c)
  }
  for(const v of extra.values())hands+=v
  const target=work/hands
  if(!(target>0&&Number.isFinite(target)))return
  if(boxes.some(b=>b.left||b.right)){
    const x=[],y=[],w=[],h=[],c=[],code=[],u=[]
    for(let i=0;i<R.n;i++){
      const left=R.x[i],right=left+R.w[i],k=(left/160)|0,Y=R.y[i],H=R.h[i]
      const a=160*k+(boxes[k-1]?.right?32:0),b=160*(k+1)-(boxes[k+1]?.left?32:0)
      let j=left
      const put=z=>{
        const W=z-j
        x.push(j);y.push(Y);w.push(W);h.push(H);u.push(U[i]);c.push(R.c[i]*W/R.w[i])
        code.push((0x800000|(H/8-1)<<16|(W/32-1)<<14|(Y/8)<<6|j/32)>>>0)
        j=z
      }
      if(extra.has(boxes[k].n.id)&&right>a&&left<b){
        if(left<a)put(a)
        if(right>b)put(b)
      }
      put(right)
    }
    if(x.length!==R.n){R={n:x.length,x,y,w,h,c,code};U=Int32Array.from(u)}
  }
  // Visit far-apart rows first. Reassign an unchanged rectangle only if its
  // sender has excess work and its recipient has enough local capacity.
  let n=0,px=0
  const gcd=(a,b)=>b?gcd(b,a%b):a
  let step=Math.max(1,Math.floor(.618*R.n));while(gcd(step,R.n)>1)step++
  for(let j=0;j<R.n;j++){
    const i=j*step%R.n,x=R.x[i],w=R.w[i],k=(x/160)|0,id=boxes[k].n.id,v=extra.get(id)
    if(!v||x<160*k+(boxes[k-1]?.right??0)||x+w>160*(k+1)-(boxes[k+1]?.left??0))continue
    const from=U[i],c=R.c[i],left=load.get(from)-c,next=(local.get(id)??0)+c
    if(!c||left<target*capacity.get(from)-.5*c||next>target*v+.25*c)continue
    load.set(from,left);local.set(id,next)
    U[i]=-1;n++;px+=w*R.h[i]
    part.due.set(from,Math.max(0,part.due.get(from)-c/capacity.get(from)))
  }
  if(n){
    if(R!==part.rects){part.rects=R;part.unit=U;part.cost=costOf(R)}
    const s=polygon.directFields??={plans:0,slots:0,rects:0,pixels:0}
    s.plans++;s.slots+=local.size;s.rects+=n;s.pixels+=px
  }
}
// Trade remote rectangles, one for one, on the completed mixed plan.
// No rectangle is split, combined or moved in the image. Only the transient
// assignment changes. The next solver still starts with its own layout.
// Per-frame work sharing on the existing ASSIGN and 105 messages.
// The field packets are unchanged. Only work not yet issued can be pulled.
// A participant never receives a later state or another player's camera.
const pendingPulls=new Set()
const pullCounts=polygon.pull={
  carryCalm:0,carryIdle:0,carryAway:0,carryGap:0,carryWait:0,carryFirst:0,
  frameScope:0,frameApart:0,frameOnly:0,frameCalm:0,frameFill:0,frameBoxes:0,
  frameFew:0,frameMany:0,frameFee:0,frameNegative:0,formatMissing:0,formatSmall:0,
  formatLarge:0,formatInvalid:0,columnsDuplicate:0,columnsForeign:0,columnsPad:0,unfitMatch:0,
  unfitNext:0,unfitHelp:0,unfitOther:0,unfitJobs:0,unfitSlow:0,availableNone:0,
  availableFew:0,availableOwners:0,fullCovered:0,fullOne:0,fullBase:0,fullReady:0,
  fullActors:0,fullOwners:0,fullRetired:0,fullBlind:0,ratesSlots:0,ratesSpread:0,
  priorMissing:0,priorFew:0,priorShort:0,priorFill:0,priorApart:0,priorMoved:0,
  priorStale:0,priorWork:0,unbalancedFew:0,unbalancedPeak:0,mapCount:0,mapBanks:0,
  mapGuard:0,mapPrev:0,mapHalf:0,mapAtlas:0,mapEmpty:0,mapMixed:0,
  mapDuplicate:0,mapCalls:0,mapColumn:0,mapBounds:0,mapOverlap:0,mapPartial:0,
  mapGrid:0,companyMany:0,companyLots:0,companyOrders:0,companyJobs:0,soloAfter:0,
  heldWant:0,heldArea:0,heldList:0,heldPast:0,heldAge:0,heldOld:0,
  noneCount:0,noneWant:0,noneList:0,noneArea:0,nonePast:0,noneJobs:0,noneNext:0,noneSlow:0,
  rejectNode:0,rejectShares:0,rejectPrint:0,rejectSync:0,rejectSocket:0,
  rejectHome:0,rejectMay:0,rejectDraw:0,rejectWorld:0,
  noneGuard:0,noneInFlight:0,noneExcluded:0,noneClosed:0,noneAlive:0,noneWaiting:0,
  spreadOwner:0,spreadMember:0,spreadSpare:0,spreadFit:0,spreadBase:0,spreadAfter:0,
  lateSolo:0,lateOwner:0,lateRace:0,lateDone:0,lateOver:0,lateDoneMs:0,lateOverMs:0,
  seen:0,grid:0,gridPlans:0,noScope:0,carry:0,company:0,view:0,frame:0,team:0,format:0,columns:0,unfit:0,
  local:0,free:0,held:0,available:0,full:0,rates:0,cheap:0,cap:0,unbalanced:0,
  plans:0,former:0,entered:0,machines:0,owners:0,helpers:0,standby:0,started:0,groups:0,units:0,cold:0,blind:0,prior:0,
  aborted:0,returned:0,missed:0,inline:0,finished:0
}
// company() deliberately remembers any previous shared ownership. Keep that
// protection on strip order, rescue and late replies. This optional queue can
// resume only when the current player owns the only live drawing team and
// every machine is clear of other players' orders, including any queued work.
function pullCompany(p,count=false){
  if(!company())return false
  const homes=homesNow(),who=p.who
  if(homes.players!==1||!Object.hasOwn(homes.parts,who))return (count&&pullCounts.companyLots++,true)
  for(const n of nodes.values()){
    if(n.partNow&&n.partNow.who!==who||n.partNext&&n.partNext.part?.who!==who||
        n.help&&n.help.p?.who!==who||n.sock.keptFor&&n.sock.keptFor.who!==who)return (count&&pullCounts.companyOrders++,true)
    for(const j of n.jobs.values())if(!j.owners?.length||j.owners.some(w=>w!==who))return (count&&pullCounts.companyJobs++,true)
  }
  if(count)pullCounts.soloAfter++
  return false
}
function pullSingle(p,t){
  if(p.who==null||pullCompany(p)||here(p.who)===false||guard.spots.size)return false
  for(const [w,q]of views_)if(w!==p.who&&here(w)!==false&&t-(q.at??-1e9)<3000)return false
  for(const x of open.values())if(x.who!==p.who)return false
  return true
}
function pullMatch(n,p,t){
  const home=homeOf(n.id)
  if(nodes.get(n.id)!==n){pullCounts.rejectNode++;return false}
  const shares=n.shares
  if(!shares){pullCounts.rejectShares++;return shares}
  if(n.print!==p.node.print){pullCounts.rejectPrint++;return false}
  if(n.syncing){pullCounts.rejectSync++;return false}
  if(n.sock.destroyed){pullCounts.rejectSocket++;return false}
  if(home!==undefined && home!==p.who){pullCounts.rejectHome++;return false}
  const permission=may(n,t)
  if(!permission){pullCounts.rejectMay++;return permission}
  const draw=mayDraw(p.who,n)
  if(!draw){pullCounts.rejectDraw++;return draw}
  const equal=same(n,p)
  if(!equal)pullCounts.rejectWorld++
  return equal
}
function pullFree(n,p,t){
  if(n.help||n.jobs.size||n.partNext||!pullMatch(n,p,t))return false
  const h=n.partNow
  // Every old field is retired or none can still use any pending reply.
  if(!h)return true
  if(!h.part||h.part.who!==p.who||!h.alone||h.solo||h.probe||h.desk||
    !h.part.full||h.part===p.part||h.part.first?.pic===p.pic)return false
  if(h.part.outAt&&!Array.from(open.values()).some(x=>x.part===h.part))return true
  if(h.part.fills||h.guards_||h.part.also?.length)return false
  for(const c of h.units)if(partOwners(h.part,c).length)return false
  return true
}
function heldReason(h,t){
  const c=pullCounts
  if(h.batch===0)c.heldWant++
  else if(h.area)c.heldArea++
  else c.heldList++
  if(!h.p||open.get(h.p.batch)!==h.p)c.heldPast++
  const age=t-(h.sent??h.at??t)
  if(age>0)c.heldAge+=Math.round(age)
  if(age>1000)c.heldOld++
}
// All nonowners at the point where no candidate passed. These labels
// describe observable state. Match/eligibility checks have not been repeated.
function whyNone(owners){
  const c=pullCounts
  for(const n of nodes.values())if(!owners.has(n.id)){
    c.noneCount++
    if(timely(n)<.45)c.noneSlow++
    else if(n.help){
      const h=n.help
      if(h.batch===0)c.noneWant++
      else if(h.area)c.noneArea++
      else c.noneList++
      if(!h.p||open.get(h.p.batch)!==h.p)c.nonePast++
    }
    else if(n.jobs.size)c.noneJobs++
    else if(n.partNext)c.noneNext++
    else if(n.partNow){
      c.noneInFlight++
      const h=n.partNow
      if(h.desk||h.solo||h.probe||h.guards_)c.noneGuard++
      else if(h.part?.outAt||h.part?.closed)c.noneClosed++
      else if(h.part?.full)c.noneAlive++
      else c.noneWaiting++
    }else c.noneExcluded++
  }
}
function spreadReason(part,actors,rates,own,ready){
  const c=pullCounts,min=Math.min(...rates),i=rates.indexOf(min)
  if(i<own)c.spreadOwner++
  else if(part.ids.has(actors[i].id))c.spreadMember++
  else c.spreadSpare++
  const ceiling=Math.max(...rates.slice(0,own))
  const kept=rates.filter((v,j)=>j<own||part.ids.has(actors[j].id)||v*2.8>=ceiling)
  c.spreadBase+=rates.length;c.spreadAfter+=kept.length
  if(own===12&&kept.length>own&&kept.length>ready+(ready>=16?1:0)&&
     Math.min(...kept)*2.8>=Math.max(...kept))c.spreadFit++
}
function planPull(part,p,t,heat,fee){
  const stats=pullCounts,scope=p.scope??p.pullScope
  if((!scope&&(pullCounts.frameScope++,true))||(part.apart&&(pullCounts.frameApart++,true))||(part.stripOnly&&(pullCounts.frameOnly++,true))||(part.calm&&(pullCounts.frameCalm++,true))||(p.filled_&&(pullCounts.frameFill++,true))||(scope.boxes.length!==12&&(pullCounts.frameBoxes++,true))||
      (nodes.size<14&&(pullCounts.frameFew++,true))||(nodes.size>20&&(pullCounts.frameMany++,true))||(!Number.isFinite(fee)&&(pullCounts.frameFee++,true))||(fee<0&&(pullCounts.frameNegative++,true)))return void stats.frame++
  if(!pullSingle(p,t))return void stats.view++
  const choice=teamChoice(p.who)
  if(choice&&newTeam(p.who))return void stats.team++
  const R=part.rects
  if((!R&&(pullCounts.formatMissing++,true))||(R.n<96&&(pullCounts.formatSmall++,true))||(R.n>3600&&(pullCounts.formatLarge++,true))||(part.unit.some(x=>x===0||x< -1)&&(pullCounts.formatInvalid++,true)))return void stats.format++
  if(part.unit.includes(-1))stats.local++
  const boxes=scope.boxes,actors=[],owners=new Set(boxes.map(b=>b.n.id))
  if((owners.size!==12&&(pullCounts.columnsDuplicate++,true))||(!owners.has(p.node.id)&&(pullCounts.columnsForeign++,true))||(boxes.some(b=>(b.left|b.right)&15)&&(pullCounts.columnsPad++,true)))return void stats.columns++
  const ownerIndex=new Int16Array(12).fill(-1)
  for(const [i,{n}] of boxes.entries()){
    if((!pullMatch(n,p,t)&&(pullCounts.unfitMatch++,true))||(n.partNext&&(pullCounts.unfitNext++,true))||(n.help&&(pullCounts.unfitHelp++,heldReason(n.help,t),true))||(n.partNow&&n.partNow.part?.who!==p.who&&(pullCounts.unfitOther++,true))||
      (n.jobs.size>1&&(pullCounts.unfitJobs++,true))||(timely(n)<.45&&(pullCounts.unfitSlow++,true))){stats.unfit++;continue}
    ownerIndex[i]=actors.length;actors.push(n)
  }
  const own=actors.length,helpers=[],standby=[]
  for(const n of nodes.values())if(!owners.has(n.id)&&timely(n)>=.45){
    if(pullFree(n,p,t))helpers.push(n)
    else if(!choice&&!n.jobs.size&&!n.help&&!n.partNext&&n.partNow?.alone&&n.partNow.part?.who===p.who&&
        !n.partNow.guards_&&!n.partNow.desk&&!n.partNow.probe&&!n.partNow.solo&&pullMatch(n,p,t))standby.push(n)
  }
  stats.free+=helpers.length;stats.held+=standby.length
  actors.push(...helpers)
  const n=actors.length
  if((!helpers.length&&(pullCounts.availableNone++,whyNone(owners),true))||(n<Math.max(10,least(p.who))&&(pullCounts.availableFew++,true))||(own<6&&(pullCounts.availableOwners++,true)))return void stats.available++
  const unavailable=helpers.filter(m=>m.partNow&&part.ids.has(m.id)&&!m.partNow.again&&!m.partNow.race).length
  const ready=part.ids.size-unavailable
  if((ready>=n&&(pullCounts.fullCovered++,true))||(ready>=16&&n-ready<2&&(pullCounts.fullOne++,true))){
    stats.fullBase+=part.ids.size
    stats.fullReady+=ready
    stats.fullActors+=n
    stats.fullOwners+=own
    stats.fullRetired+=unavailable
    stats.fullBlind+=+!!part.blind
    return void stats.full++
  }
  const rates=actors.map(m=>(m.partPace??1)*timely(m)),slots=actors.map((s,i)=>s.cores*rates[i])
  if((slots.some(v=>!Number.isFinite(v)||v<=0)&&(pullCounts.ratesSlots++,true))||(Math.min(...rates)*2.8<Math.max(...rates)&&(pullCounts.ratesSpread++,spreadReason(part,actors,rates,own,ready),true)))return void stats.rates++
  const F=fineWork(heat)
  let work=0,hands=0
  for(const v of F)work+=v
  for(const v of slots)hands+=v
  // A leap erased the spatial predictor. Estimate the service class from the
  // immediately preceding work only. Every new rectangle is fresh and uniform.
  if(part.blind){
    stats.blind++
    const ref=views_.get(p.who)?.part,m=ref?.fieldTiming??ref?.pullTiming
    if((!m&&(pullCounts.priorMissing++,true))||(m.seen.size<3&&(pullCounts.priorFew++,true))||(m.worst<300&&(pullCounts.priorShort++,true))||(ref.fills&&(pullCounts.priorFill++,true))||(ref.apart&&(pullCounts.priorApart++,true))||
        (ref.first.node.print!==p.node.print&&(pullCounts.priorMoved++,true))||(t-ref.at>6500&&(pullCounts.priorStale++,true)))return void stats.prior++
    let previous=m.local
    if(ref.gave)for(const x of ref.gave.values())previous+=x
    if(!(Number.isFinite(previous)&&previous>=180*hands)){stats.priorWork++;return void stats.prior++}
    work=previous
  }
  const goal=work/hands
  if(!(goal>=180&&Number.isFinite(goal)))return void stats.cheap++
  const cost=Math.max(2,.15*goal),cap=Math.min(4096,Math.max(2250,Math.ceil(R.n*2.35)))
  let k=0
  // Reuse the solver's scratch. No mutation of its held geometry.
  const recut=(x,y,w,h)=>{
    const l=w>>1,u=h>>1
    let a=0,b=0,sum=0
    for(let j=0;j<h;j++)for(let i=0;i<w;i++){
      const v=F[(y+j)*60+x+i];sum+=v
      if(i<l)a+=v
      if(j<u)b+=v
    }
    if(w*h===1||sum+fee<=cost){
      TX[k]=x;TY[k]=y;TW[k]=w;TH[k]=h;TC[k++]=sum+fee;return
    }
    if(w>1&&(h===1||Math.max(a,sum-a)<=Math.max(b,sum-b))){recut(x,y,l,h);recut(x+l,y,w-l,h)}
    else{recut(x,y,w,u);recut(x,y+u,w,h-u)}
  }
  if(part.blind){
    for(let y=0;y<135;y+=2)for(let x=0;x<60;x+=2){
      TX[k]=x;TY[k]=y;TW[k]=2;TH[k]=Math.min(2,135-y)
      TC[k]=work*(2*TH[k])/8100+fee;k++
    }
  }else for(let i=0;i<R.n;i++)recut(R.x[i]>>5,R.y[i]>>3,R.w[i]>>5,R.h[i]>>3)
  if(k>cap)return void stats.cap++
  const load=new Float64Array(n),rank=new Uint16Array(k)
  const grid=scope.grid,cover=new Int16Array(grid?120*135:120).fill(-1)
  const count=new Uint16Array(n)
  for(let i=0;i<12;i++){
    const b=boxes[i],top=grid?(b.y-b.top)>>3:0,end=grid?(b.y+b.h+b.bottom)>>3:1
    const l=(b.x-b.left)>>4,r=(b.x+b.w+b.right)>>4,id=ownerIndex[i]>=0?ownerIndex[i]:-2
    for(let row=top;row<end;row++)for(let x=row*120+l;x<row*120+r;x++)cover[x]=cover[x]===-1?id:-2
  }
  // An owner preference is allowed only if its entire rectangle is exclusive,
  // including every padded field and every row of the candidate task.
  function inside(i){
    const l=TX[i]*2,r=l+TW[i]*2,top=grid?TY[i]:0,end=grid?top+TH[i]:1
    const id=cover[120*top+l]
    if(id<0)return -1
    for(let y=top;y<end;y++)for(let j=y*120+l;j<y*120+r;j++)if(cover[j]!==id)return -1
    return id
  }
  for(let i=own;i<n;i++)load[i]=Math.min(60,actors[i].partWay??10)
  for(let i=0;i<k;i++)rank[i]=part.blind?1261*i%2040:i
  rank.sort((a,b)=>TC[b]-TC[a])
  for(const i of rank){
    const c=TC[i],home=part.blind?-1:inside(i)
    let m=0,finish=load[0]+c/slots[0]
    for(let j=1;j<n;j++){const v=load[j]+c/slots[j];if(v<finish){finish=v;m=j}}
    if(!part.blind&&home>=0&&load[home]+c/slots[home]<=Math.min(goal,finish+.07*goal))m=home
    load[m]+=c/slots[m];count[m]++;TU[i]=actors[m].id
  }
  if((count.some(v=>v<8)&&(pullCounts.unbalancedFew++,true))||(Math.max(...load)>1.16*goal&&(pullCounts.unbalancedPeak++,true)))return void stats.unbalanced++
  const code=new Uint32Array(k),px=(a,f)=>{const o=new Int32Array(k);for(let i=0;i<k;i++)o[i]=a[i]*f;return o}
  for(let i=0;i<k;i++)code[i]=(0x800000|(TH[i]-1)<<16|(TW[i]-1)<<14|TY[i]<<6|TX[i])>>>0
  const rects={n:k,x:px(TX,32),y:px(TY,8),w:px(TW,32),h:px(TH,8),c:TC.slice(0,k),code}
  const next={rects,unit:TU.slice(0,k),cost:costOf(rects),ids:new Set(actors.map(n=>n.id)),
    due:new Map(actors.map((s,i)=>[s.id,load[i]])),cohort:new WeakSet(actors),expect:owners,
    pull:{choice,boxes,workers:new Set([...helpers,...standby]),primary:helpers,started:false,finished:false,active:new Set(),left:[]}}
  if(grid)stats.gridPlans++
  if(part.blind)stats.cold++
  stats.plans++;stats.former+=part.ids.size;stats.machines+=n;stats.owners+=own;stats.helpers+=helpers.length
  stats.standby+=standby.length
  Object.assign(part,next)
}
function releasePull(part,codes){
  const rest=[]
  for(const c of codes){
    const l=partOwners(part,c)
    if(!l.length)continue
    for(const p of l)p.away.delete(c)
    rest.push(l.map(p=>({p,j:c})))
  }
  if(rest.length){pullCounts.returned+=rest.length;giveBack(rest,CALL,true)}
}
function stopPull(part,back){
  const q=part.pull
  if(q.finished)return
  q.finished=true;pendingPulls.delete(part);if(back)pullCounts.aborted++;else pullCounts.finished++
  if(back&&q.left.length)releasePull(part,q.left.splice(0).flat())
}
function runPull(part){
  const q=part.pull,t=ms(),first=part.first
  if(!q||!q.started||q.finished||q.running)return
  q.running=true
  try{
    if(partEnded(part)||part.outAt){stopPull(part,false);return}
    if(!pullSingle(first,t)||q.choice!==teamChoice(first.who)||part.fills||part.also?.length||
        views_.get(first.who)?.part!==part||t-part.at>=part.patience*.78){
      stopPull(part,true);return
    }
    for(const n of q.workers){
      if(!q.left.length)break
      if(part.owners.has(n.id)||!pullFree(n,first,t))continue
      const group=q.left.at(-1),batch=group.filter(c=>partOwners(part,c).length)
      q.left.pop()
      if(!batch.length)continue
      if(n.partNow){if(n.partNow.kind85!=null)n.partNow.pull85=true;n.partNow.again=true}
      n.partNext={part,units:batch,again:true}
      try{partSend(n)}
      catch(e){if(n.partNext?.part===part)n.partNext=null;releasePull(part,batch);throw e}
      const h=n.partNow
      if(h?.part===part){
        h.pull=true;q.active.add(h)
        if(!part.ids.has(n.id)){part.ids.add(n.id);pullCounts.entered++}
        pullCounts.groups++;pullCounts.units+=batch.length
      }
      else {if(n.partNext?.part===part)n.partNext=null;releasePull(part,batch)}
    }
    for(const h of q.active)if(h.node.partNow!==h||h.node.sock.destroyed)q.active.delete(h)
    if(!q.left.length)stopPull(part,false)
    else if(!q.active.size)stopPull(part,true)
  }catch(e){stopPull(part,true);throw e}
  finally{q.running=false}
}
function startPull(part){
  const q=part.pull
  if(!q)return false
  if(q.started)return true
  if(!part.full||part.owners.size!==12||part.fills||part.second?.size||part.also?.length||
      !q.boxes.every(b=>part.owners.has(b.n.id)&&nodes.get(b.n.id)===b.n)){
    pullCounts.missed++;part.pull=null;return false
  }
  if(!q.primary.length){
    pullCounts.inline++;q.started=true;q.finished=true;return true
  }
  const codes=[]
  for(const n of q.primary)for(const i of piecesByWorker(part,n.id)){
    const c=part.rects.code[i];if(partOwners(part,c).length)codes.push(c)
  }
  if(codes.length<q.primary.length*8){pullCounts.missed++;part.pull=null;return false}
  unitCost(part,codes)
  const count=Math.max(q.primary.length,Math.ceil(codes.length/32))
  // Alternate ranks to start the expensive pieces on different machines.
  const groups=Array.from({length:count},()=>[])
  for(let i=0;i<codes.length;i++)groups[(i/count|0)%2?count-1-i%count:i%count].push(codes[i])
  pullCounts.started++;q.started=true;q.left=groups.reverse();pendingPulls.add(part)
  runPull(part)
  return true
}
function pairColumns(part,boxes,seat,speed,extra){
  const n=seat.length,R=part.rects,m=R.n
  if(n<12||n>20||m<12||m>4096||part.apart||part.blind||part.stripOnly||guard.spots.size)return
  const to=new Map(),home=new Int16Array(120).fill(-1),lo=new Int16Array(n),hi=new Int16Array(n)
  const load=new Float64Array(n),peak=new Float64Array(n),cap=new Float64Array(n)
  for(let i=0;i<n;i++){
    const s=seat[i]
    if(!(Number.isFinite(speed[i])&&speed[i]>0&&s.cores>0&&Number.isFinite(extra[i])))return
    to.set(s.id,i)
  }
  for(let k=0;k<boxes.length;k++){
    const b=boxes[k],i=to.get(b.n.id)
    if(i===undefined)continue
    if(hi[i]||seat[i]!==b.n)return
    lo[i]=b.x-b.left;hi[i]=b.x+b.w+b.right
    if(!part.expect.has(b.n.id))continue
    // Exclude the guard pixels of adjacent columns, including narrow cuts.
    let a=b.x,z=b.x+b.w
    for(let j=0;j<k;j++){const v=boxes[j];a=Math.max(a,v.x+v.w+v.right)}
    for(let j=k+1;j<boxes.length;j++){const v=boxes[j];z=Math.min(z,v.x-v.left)}
    if(z>a)home.fill(i,Math.ceil(a/16),Math.floor(z/16))
  }
  const src=new Int16Array(m),dst=new Int16Array(m),next=new Int32Array(m),head=new Int32Array(n).fill(-1)
  const U=part.unit,C=R.c
  for(let j=0;j<m;j++){
    const a=to.get(U[j]),v=C[j],x=R.x[j],z=x+R.w[j]
    if(a===undefined||!Number.isFinite(v)||v<0||x<0||z>1920||z<=x)return
    src[j]=a;load[a]+=v;if(v>peak[a])peak[a]=v
    dst[j]=-1
    // A donor must already have to forward the entire rectangle.
    if(v===0||x<hi[a]&&z>lo[a])continue
    const b=home[x>>4]
    if(b>=0&&b!==a&&b===home[(z-1)>>4])dst[j]=b
    next[j]=head[a];head[a]=j
  }
  let end=0
  for(let i=0;i<n;i++){
    const q=cap[i]=Math.max(load[i],peak[i]*seat[i].cores)
    if(q>0)end=Math.max(end,q/speed[i]+extra[i])
  }
  if(!(end>0&&end<=100))return
  // Cap both total work and the most expensive single-thread task. A
  // faster seat may consume up to 0.25 ms of slack below the existing end.
  for(let i=0;i<n;i++)cap[i]=Math.max(cap[i],Math.min(cap[i]+.25*speed[i],(end-extra[i])*speed[i]))
  for(let j=0;j<m;j++){
    const a=src[j],b=dst[j],v=C[j]
    if(a<0||b<0||v*seat[b].cores>cap[b])continue
    let best=-1,score=Infinity
    for(let k=head[b];k>=0;k=next[k]){
      if(src[k]<0)continue
      const w=C[k],d=w-v
      if(load[a]+d>cap[a]||load[b]-d>cap[b]||w*seat[a].cores>cap[a])continue
      const diff=Math.abs(d)+(dst[k]===a?0:end)
      if(diff<score){score=diff;best=k;if(!diff)break}
    }
    if(best<0)continue
    const d=C[best]-v
    load[a]+=d;load[b]-=d
    U[j]=seat[b].id;U[best]=seat[a].id;src[j]=src[best]=-1
  }
}
function partPlan(q,p){
  const t=ms(),from=performance.now(),o=cfg.poly,moving=q.learned??=newHeat(),settled=q.settled??=newHeat();let h=moving;const owners=new Set([p.node.id]);for(const s of q.strips.values())if(t-s.at<3000)owners.add(s.id)
  calm_(()=>judgeSilent(t))
  // A machine that owes the answer to an order far beyond its patience gets no place until it answers: otherwise every picture waits for it again.
  // An order of a picture that closed without it (partClose) does not count: the next order ends it within a piece, so the machine is back at once, with the speed measured there.
  // Only who let two orders in a row pass without a single byte stays out until something comes from it.
  const owes=n=>{const h=n.partNow;return !!h&&!!h.solo||!!h&&!h.race&&!(h.again&&h.part.closed&&!((n.partDumb??0)>1&&(n.heard??0)<h.sent))},mute=n=>owes(n)&&!n.partNow.solo&&t-n.partNow.sent>n.partNow.part.patience+100,able=n=>n&&!n.sock.destroyed&&!n.syncing&&n.shares&&n.print===p.node.print&&may(n,t)&&mayDraw(p.who,n)&&same(n,p)&&!mute(n)
  for(const n of nodes.values())if(!!n.partMute!==mute(n)){n.partMute=mute(n);if(n.partMute)polygon.mute=(polygon.mute??0)+1}
  // A machine still busy with an older field could not take its order in time: it gets no place in this picture. (The orders of this picture's other fields go out after this.)
  const many=several(p.who,t),busy=n=>n!==p.node&&n.jobs.size>0&&(!many||homeOf(n.id)!==undefined||[...n.jobs.values()].some(j=>!j.owners||j.owners.includes(p.who))),late=n=>n!==p.node&&!!(owes(n)&&(!many||n.partNow.who===p.who)||n.partNext)                 // late: still drawing pieces of an older picture, its order would wait behind them
  for(const id of owners){const n=nodes.get(id);if(n&&(homeOf(id)!==undefined&&homeOf(id)!==p.who||busy(n)||late(n))){owners.delete(id);polygon.busy=(polygon.busy??0)+1}}
  // stripsOnly: this player's helpers beside the machines that really hold his strips. Enough of them: the strip machines stay apart. Else every machine of his counts as a strip machine, as before.
  const stripsOnly=many?[...nodes.values()].filter(n=>!owners.has(n.id)&&many.mine(n)&&!busy(n)&&able(n)&&!n.partNext&&!n.partNow?.solo):null,part2=!!stripsOnly&&stripsOnly.length>=(q.apart?1.5:2)*Math.max(12,owners.size)
  if(many&&!part2)for(const n of nodes.values())if(homeOf(n.id)===p.who)owners.add(n.id)
  // A strip that waits for its own machine's drawing holds up the next picture's strip behind it. With many helpers the strip machines get no place in the layout; they put together, code, and draw only what was never seen here.
  const hands_=[...nodes.values()].filter(n=>!owners.has(n.id)&&(many?many.mine(n)&&!busy(n):!n.jobs.size)&&!late(n)&&able(n)).sort((a,b)=>(q.place?.has(b.id)??0)-(q.place?.has(a.id)??0)||a.id-b.id),apart=q.apart=part2||hands_.length>=(q.apart?3:4)*Math.max(12,owners.size);if(apart)free_.plans++
  const near_=[...nodes.values()].filter(n=>!owners.has(n.id)&&(many?many.mine(n)&&!busy(n):!n.jobs.size)&&owes(n)&&!!n.partNow&&!n.partNow.solo&&!n.partNext&&able(n)&&!(many&&hands_.includes(n))),free_n=(apart?0:[...owners].filter(id=>able(nodes.get(id))).length)+hands_.length      // still helping with the last picture, but soon through
  if(3*free_n<free_n+near_.length)polygon.thin=(polygon.thin??0)+1;else if(!part2)near_.length=0
  const list=[...(apart?[]:[...owners].map(id=>nodes.get(id)).filter(able)),...hands_,...near_].slice(0,MOST)
  leftOut(list,p,t,{busy,late,mute})
  // No later picture can consume unfinished desk or solo orders.
  const desk=[],solo=[]
  // Nobody can take a polygon, not even the field's own machine (it rests, is set aside, or all are busy with older pictures): no layout for this picture. Its fields are drawn without polygons.
  if(!list.length){polygon.nobody=(polygon.nobody??0)+1;return null}
  if(q.held&&newTeam(p.who)&&list.some(n=>!q.held.ids.includes(n.id)))q.held=undefined      // cfg.vmChoice: machines the player has just added get their part at once, not only when a new layout is clearly better
  // With the camera at rest the costs are averaged over more and more pictures, and the borders only move if a new layout wins several pictures in a row
  // by more than the scatter measured here. While the camera moves, and in the first picture of every movement, the borders follow at once.
  BAND=SPLIT.has(p.node.realPrint??p.node.print)?.31:1;polygon.band=BAND
  const R=q.rest??={n:0,wins:0,k:0,m:0,v:0,skip:false},times=q.times??=[],was=q.calm;let still=false,calm=false
  // Two maps. While the eye moves the plan runs on the quick one (learnHeat), and the settled one (heat.mjs) learns beside it. When the eye has stood for two pictures the settled one takes over, with the whole
  // team (below); when it moves again the quick one starts from what the settled one knows.
  {const d=moved(q.cam,p.cam);still=!!d&&d[0]<.03&&d[1]<5e-4&&!!q.held;calm=still&&R.n>=2
    if(was&&!calm){moving.log.set(settled.log);moving.sure.set(settled.sure);moving.out.set(settled.out);moving.n=settled.n;q.seen_?.fill(NaN);R.n||=1}
    if(!still)awake(R,moving);if(calm&&!was)R.wins=R.k=R.m=R.v=0
    // The first picture after borders moved is dearer where a machine draws an area for the first time: those pieces are not learnt, all others are (else one new layout after the other would stop the learning), and no machine's speed is.
    if(still&&R.skip){const g=q.ownedBy;q.seen_?.fill(NaN);times.splice(0,times.length,...(g?times.filter(([a,,n])=>n&&g[(a[1]+a[3]/2>>4)*GW+(a[0]+a[2]/2>>4)]===n.id):[]));for(const n of nodes.values())n.partRatio=0}R.skip=false
    if(still&&!calm&&q.seen_&&q.held)scatter(R,q,moving,q.seen_)}
  if(calm)q.seen_?.fill(NaN)
  if(q.seen_){let d=0,n=0;for(let i=0;i<q.seen_.length;i++)if(q.seen_[i]>=0){d+=Math.abs(q.seen_[i]-moving.out[i]);n+=q.seen_[i]+moving.out[i]}if(n){learnHeat(moving,q.seen_,moving.n?o.fresh?freshness(q.fresh??={},d/n,moved(q.camLearnt,q.cam),o.fresh===true?{}:o.fresh):Math.min(1,Math.max(0,2*d/n-.35)):1,still?{memory:400}:undefined);if(still&&(o.fresh?q.fresh?.last>=.5:d/n>.4)){awake(R,moving);still=false}q.camLearnt=q.cam;if(o.fresh&&q.fresh?.last>=.9)polygon.freshJumps=(polygon.freshJumps??0)+1;q.seen_.fill(NaN)}}
  else q.seen_=new Float64Array(GW*GH).fill(NaN)
  // What the last picture's pieces took. At rest nothing is forgotten, however much single times scatter; a step of the eye makes the map unsure, a turn carries it along.
  if(times.length){
    const step=moved(q.camSettled,q.cam),one=learnTimes(settled,times,{rest:still,forget:step?Math.min(1,step[0]/(o.fresh?.metres??20)):0});times.length=0;q.camSettled=q.cam
    if(one&&calm)scatter(R,q,settled,one)
  }
  // Whatever went wrong while learning: a cost that is no number is replaced by the last good one here, before anything is planned with it, and the measures of scatter that came from it start anew. The rest itself goes on.
  polygon.mending=mending;soundUnits(nodes.values(),q);if(mendMap(moving,'moving')+mendMap(settled,'settled')){q.fresh=undefined;R.wins=R.k=R.m=R.v=0}
  if(carryHeat(settled,p.cam)){polygon.carried=(polygon.carried??0)+1;settled.good=null}
  if(calm&&settled.n)h=settled;else calm=false
  q.calm=calm
  // A large turn on an already slow, undersupplied 12-strip view has
  // little usable cost history. Use the same fresh-start path as a leap.
  const pressure=!many&&p.direct&&nodes.size<=20&&list.length<12&&!guard.spots.size&&
    !p.gaps?.length&&!p.waits?.length&&q.part?.last&&t-q.part.at<6000&&
    [...q.part.last.values()].filter(x=>x>200).length>=2&&
    p.direct.some(({n})=>!list.includes(n)&&localOwner(n,p))
  const quickTurn=!!pressure&&moved(q.cam,p.cam)?.[1]>.4
  const blind=leapt(q,p.cam)||quickTurn;if(blind){for(const m of [moving,settled]){m.log.fill(0);m.sure.fill(0);m.out.fill(1);m.n=0;m.good=null}times.length=0;h=moving;q.calm=calm=false;q.held=q.mix=q.sites=undefined;still=false;q.leaps=(q.leaps??0)+1;q.dear?.clear();q.deskWait=null;polygon.leaps=(polygon.leaps??0)+1}
  if(!blind&&many&&company()&&!h.n){
    const peers=[...views_.values()].filter(v=>v!==q&&v.learned?.n&&t-v.at<3000)
    if(peers.length){const a=h.out;a.fill(0);for(const v of peers){const x=v.learned.out;for(let i=0;i<a.length;i++)a[i]+=x[i]/peers.length}
      let avg=0;for(let i=0;i<a.length;i++)avg+=a[i];avg/=a.length;for(let i=0;i<a.length;i++)a[i]=.75*a[i]+.25*avg}
  }
  // At rest the layout belongs to the whole team. Every picture closes without the slowest, so some are still busy when the next one is planned: they keep their areas, and only this picture's pieces of theirs
  // go to the others (below). Laid out without them, and anew when they are back one picture later, it never settled. Who was away for 2 s is out.
  const team=q.team??=new Map(),away=new Set();for(const n of list)team.set(n.id,t)
  for(const [id,at] of team){const n=nodes.get(id);if(t-at>(calm?10000:2000)||!n||n.sock.destroyed){team.delete(id);continue}if(calm&&!blind&&!desk.length&&!(apart&&owners.has(id))&&list.length<MOST&&!list.includes(n)&&(!many||many.mine(n))&&!n.syncing&&n.shares&&n.print===p.node.print&&may(n,t)&&mayDraw(p.who,n)&&same(n,p)&&![...q.desk?.values()??[]].some(j=>j.team?.includes(n))){list.push(n);away.add(n)}}
  const idle=idleCells(p),heat=soundCosts(dearHeat(q,list,idle&&!still?h.out.map((v,i)=>idle.none[i]?.02*v:v):h.out)),N=list.length;if(!q.sites)q.sites=firstSites(heat,N);else if(q.sites.x.length!==N){if(o.step==='mixed'&&Math.abs(q.sites.x.length-N)>8)q.sites=firstSites(heat,N);else sites(q.sites,heat,N)}      // a jump: all anew (4 ms); one machine more or less: one place more or less (0.5 ms)
  // A machine keeps its place: whoever was in the last layout stays, the others take the places left over, each owner the one nearest to its strip.
  if(still){R.at??=t;R.n++;if(q.held.mix)q.mix=q.held.mix}
  if(o.own&&q.held&&q.seat)try{ownFields(q,p,o.own)}catch(e){polygon.ownFault=String(e.message).slice(0,80);polygon.ownFaults=(polygon.ownFaults??0)+1}
  if(still)q.held.mix=q.mix
  const S=q.sites;let seat=new Array(N).fill(null),open_=new Set(list);if(q.seat?.length===N)q.seat.forEach((id,i)=>{const n=list.find(x=>x.id===id);if(n&&open_.has(n)){seat[i]=n;open_.delete(n)}})
  for(const n of open_){const x=[...q.strips.values()].find(s=>s.id===n.id)?.x;let b=-1;for(let i=0;i<N;i++)if(!seat[i]&&(b<0||x!==undefined&&Math.abs(S.x[i]-x)<Math.abs(S.x[b]-x)))b=i;seat[b]=n}
  q.seat=seat.map(n=>n.id);q.place=new Set(q.seat)
  const slower=paceJudge(q,seat,calm);paceIdle(seat,q.part,calm)
  // All later than planned = general losses, only the patience grows. One later than the others = slow machine, less to draw.
  {const l=seat.filter(n=>n.partRatio),m=l.map(n=>n.partRatio).sort((a,b)=>a-b)[l.length>>1];if(l.length>1){for(const n of l){const x=Math.min(3,Math.max(.33,n.partRatio/m));n.partPace=Math.min(1.6,Math.max(Math.min(.3,n.partPace??1),(n.partPace??1)*Math.pow(x,n.paceSeen?0:still?PACE_KEEP:.3)));n.partRatio=0}
    q.lag=(q.lag??1)*.7+.3*Math.min(6,Math.max(1,1/m));const mean=Math.exp(seat.reduce((a,n)=>a+Math.log(n.partPace??1),0)/N);if(mean<.7||mean>1.3)for(const n of seat)n.partPace=(n.partPace??1)/mean}}
  // A late start is only learned while a machine draws. One without a piece forgets it by half every second, else it stays empty for good.
  // Keep the sample timestamp current in motion. Only idle time at rest
  // can reduce the measured cost of starting a worker.
  coolPrep(still?q.part:null,seat,t)
  const retries=motionTrials(q,p,seat,t,still||blind||many||apart)
  // What a machine's drawing time does not say: its way, waits between its pieces, a start that is always late. Learnt from when its last piece came against the plan; only the differences between the machines count.
  const behindMid_=seat.reduce((a,n)=>a+(n.partLate??0),0)/N;for(const n of seat)n.partLate=(n.partLate??0)-behindMid_;const behind_=seat.map(n=>n.partLate),behindLow_=Math.min(...behind_)
  let speed=Float64Array.from(seat,n=>n.cores*(n.partPace??1)*timely(n)),extra=Float64Array.from(seat,(n,i)=>behind_[i]-behindLow_+Math.min(n.partPrep??0,retries?.get(n.id)?.ready??Infinity)+(owners.has(n.id)?0:Math.min(60,n.partWay??10))+(many?others(n,p.who,t)+(near_.includes(n)?Math.min(400,Math.max(0,n.partNow.sent+(n.partNow.part.due.get(n.id)??0)-t)):0):0))
  let all=0,hands=0;for(let i=0;i<heat.length;i++)all+=heat[i];for(const v of speed)hands+=v
  const borders=[...new Set([...q.strips.values()].filter(x=>t-x.at<3000).flatMap(x=>[x.x0,x.x1]))].filter(x=>x>0&&x<1920),rows=[...new Set([...q.strips.values()].filter(x=>t-x.at<3000).flatMap(x=>[x.y0,x.y1]))].filter(y=>y>0&&y<1080)
  let rects,r,unit,P;const own_=()=>{rects=cutHeat(heat,S,Math.max(o.fineMs??2,(o.fine??.35)*all/hands),{borders,rows});r=level(S,heat,speed,{extra,steps:o.steps??(N>40?3:6),rects});unit=S.unit;P=outlines(S)}
  // cfg.poly.step 'mixed': Codex's step (mix/mixed.mjs, entry 694) on the same learned heat; anything odd = the own step.
  const solve_=()=>{if(o.step==='mixed'){try{const x=mixedPlan(q,heat,seat,speed,extra,borders,o,rows);rects=x.rects;r=x.r;unit=x.unit;P=x.P}catch(e){polygon.mixFault=String(e.message).slice(0,80);polygon.mixFaults=(polygon.mixFaults??0)+1;q.mix=undefined;own_()}}else own_()}
  // The layout in use stays unless the new one is better by a margin, both judged on the heat and speeds known now. In motion the old one gets worse by itself and is replaced;
  // with the camera at rest every further change must bring more than the one before, so it settles.
  const key=borders.join()+'|'+rows.join(),place=new Map(seat.map((n,i)=>[n.id,i])),old=cutLumps(q,still?cutAgain(q,key,borders,rows):q.held,list,heat),step=moved(q.cam,p.cam),rest=!!step&&step[0]<.03&&step[1]<5e-4;q.cam=p.cam;if(!rest)q.swaps=0;let gain=null
  const seen_=q.seenAt??=new Map(),lately=n=>calm&&seen_.get(n.id)?.[0]===n&&t-seen_.get(n.id)[1]<10000,joins=!!old&&!!q.had&&list.some(n=>!q.had.has(n.id)&&!old.ids.includes(n.id)&&!lately(n));q.had=new Set(list.map(n=>n.id));if(joins)polygon.joined=(polygon.joined??0)+1      // a machine that is new or back gets its part in this very picture
  if(slower.length&&old&&old===q.held&&old.key===key)for(const n of slower)shedArea(old,n,seat,place,speed,extra,heat)
  if(still&&!blind&&old&&old===q.held&&old.key===key)evenOut(old,seat,place,speed,extra,heat);const loose=still&&!!old?.loose&&t-(q.recutAt??-1e9)>2000
  // up: machines that could draw for this player, busy or not. wants: those that were not up at the layout before (new connection, or back from a rest; not one that was only busy) and have no piece yet; each stays here until a layout taken has a piece for it. short: the layout in use has fewer machines than the player's minimum, and more are ready.
  const wants=q.wants??=new Set(),up=new Set([...nodes.values()].filter(n=>!n.sock.destroyed&&!n.syncing&&n.shares&&n.print===p.node.print&&may(n,t)&&mayDraw(p.who,n)&&same(n,p)));if(old&&q.up)for(const n of up)if(!q.up.has(n)&&!old.ids.includes(n.id)&&!lately(n))wants.add(n);for(const n of up)seen_.set(n.id,[n,t])
  q.up=up
  for(const n of wants)if(nodes.get(n.id)!==n)wants.delete(n)
  // Do not carry a voluntary retry over into the next moving frame.
  // Real joins stay in q.wants until a share is actually assigned.
  const trying=new Set(wants)
  if(retries&&old)for(const n of list)if(retries.get(n.id)?.ready!=null)trying.add(n)
  if(still&&old)for(const n of list)if(!old.ids.includes(n.id)&&(n.partPrep??0)<50)trying.add(n)
  const fresh=!!old&&list.some(n=>trying.has(n)),in_=old?old.ids.filter(id=>place.has(id)).length:0,short=!!old&&in_<Math.min(least(p.who),N)
  let kept=false;const gone_=old?old.ids.filter(id=>!place.has(id)):[],stood=still&&R.at!==undefined?Math.max(0,(t-R.at)/1000-3):0,needed=()=>R.n<=3?.05:Math.max(stood?Math.min(.2,.08+.02*stood):0,.04,2*Math.sqrt(R.k>2?R.v/(R.k-1):.04)/Math.sqrt(Math.max(1,R.k)))+.01*Math.min(10,q.swaps??0)
  let sure_=null;if(!loose&&!joins&&!fresh&&!short&&still&&o.step==='mixed'&&old&&o.keep!==false&&old.key===key&&!gone_.length&&old.mix){const a=judgeLayout(old.rects,Int32Array.from(old.unit,id=>place.get(id)??-1),speed,Float64Array.from(seat,n=>n.cores),extra,heat),ideal=idealEnd(heat,speed,extra,seat,o.fee??.3),need=needed();if(ideal.least>0&&1-ideal.least/a.max<=need-1e-9)sure_={a,ideal,need}}
  // Once a camera runs without helpers, a fresh solver result would have
  // all of its worker choices overwritten. Keep the current complete cut
  // when its roster and strip boundaries still match. Reprice the actual
  // rectangles and repeat the normal admission check at dispatch.
  const localHeld=!still&&!blind&&!many&&!idle&&!pressure&&!away.size&&(p.scope||p.pullScope)&&
    q.part?.stripOnly&&q.part.full&&!q.part.closed&&o.step==='mixed'&&o.keep!==false&&
    !joins&&!fresh&&!short&&old&&old.key===key&&!gone_.length&&old===q.held&&
    useLocalFields(q,p,{apart,calm,blind,who:p.who,ids:new Set(q.seat)},t,true)
  if(localHeld){
    unit=Int32Array.from(old.unit,id=>place.get(id))
    const a=judgeLayout(old.rects,unit,speed,Float64Array.from(seat,n=>n.cores),extra,heat)
    rects={...old.rects,c:a.c}
    r={ms:a.ms,max:a.max,spread:a.max-a.min,ideal:idealEnd(heat,speed,extra,seat,o.fee??.3).floor}
    P=seat.map(n=>old.P.get(n.id)??[])
    R.wins=0;kept=true
    polygon.localHeld=(polygon.localHeld??0)+1
  }else if(sure_){const {a,ideal,need}=sure_;R.need=need;R.wins=0;kept=true;rects={...old.rects,c:a.c};unit=Int32Array.from(old.unit,id=>place.get(id));r={ms:a.ms,max:a.max,spread:a.max-a.min,ideal:ideal.floor};P=seat.map(n=>old.P.get(n.id)??[]);polygon.held=(polygon.held??0)+1;polygon.proved=(polygon.proved??0)+1}else if(blind){
    ({unit,rects}=spreadOut(speed,borders,rows,quickTurn));const a=judgeLayout(rects,unit,speed,Float64Array.from(seat,n=>n.cores),extra,heat);rects.c=a.c;r={ms:a.ms,max:a.max,spread:a.max-a.min,ideal:a.max};P=seat.map(()=>[])
  }else solve_()
  if(!localHeld&&!sure_&&!blind){const l=noLone(rects,unit,seat,speed,extra,heat);if(l){const {u,a,lone}=l;P=P.map((x,i)=>lone[i]?[]:x);rects={...rects,c:a.c};unit=u;r={ms:a.ms,max:a.max,spread:a.max-a.min,ideal:r.ideal}}}
  if(!localHeld&&!sure_&&old&&o.keep!==false&&old.key===key&&(still?gone_.length<old.ids.length:gone_.length*4<=old.ids.length)){
    const cores=Float64Array.from(seat,n=>n.cores),u=Int32Array.from(old.unit,id=>place.get(id)??-1);if(gone_.length){fillGone(old.rects,u,speed,extra,heat);polygon.filled=(polygon.filled??0)+1}const a=judgeLayout(old.rects,u,speed,cores,extra,heat),b=judgeLayout(rects,unit,speed,cores,extra,heat),margin=rest?Math.min(.25,.05*(1+(q.swaps??0))):(o.keep??.05);gain=1-b.max/a.max
    if(stood&&!gone_.length&&!joins&&!fresh){let e=0;for(let i=0;i<N;i++){const v=q.real?.get(seat[i].id),x=v&&(seat[i].partBroke??0)<.5?Math.min(a.ms[i],v.ms+extra[i]):a.ms[i];if(x>e)e=x}if(e>0){polygon.settleReal=(polygon.settleReal??0)+1;gain=Math.min(gain,1-b.max/e)}}
    if(still){const need=needed();R.need=need;R.wins=gain>need?R.wins+1:0}
    if(short&&new Set(unit).size>in_)polygon.forMinimum=(polygon.forMinimum??0)+1
    else if(fresh&&(b.max<=1.05*a.max||(q.waits??0)>=2)&&[...unit].some(i=>trying.has(seat[i])))polygon.forNew=(polygon.forNew??0)+1      // not clearly worse, or the third picture they wait: they get their part
    else if(loose&&b.max<=1.03*a.max)polygon.recut=(polygon.recut??0)+1
  else if(joins?b.max>=a.max:still?R.wins<(R.n<=3?1:stood?6:3):b.max>a.max*(1-margin)){kept=true;rects={...old.rects,c:a.c};unit=u;r={ms:a.ms,max:a.max,spread:a.max-a.min,ideal:r.ideal};P=seat.map(n=>old.P.get(n.id)??[]);polygon.held=(polygon.held??0)+1}
    if(!kept&&rest)q.swaps=(q.swaps??0)+1}
  if(kept&&still)q.mix=old.mix??q.mix
  if(!kept){R.wins=0;R.skip=still;q.ownedBy=still&&old?ownedBy(old):null;R.k=0;R.m=0;R.v=0;if(still){polygon.settleMoves=(polygon.settleMoves??0)+1;const w=(!old?'no layout before':old.key!==key?'strips moved':gone_.length>=old.ids.length?'all gone':short?'minimum':fresh?'new machine':joins?'joined':gain===null?'other':'gain')+(R.n<=3?', first three':''),W=polygon.settleWhy??={};W[w]=(W[w]??0)+1}}if(still)polygon.settleRest=(polygon.settleRest??0)+1
  if(!kept&&still)q.recutAt=t
  if(!kept)for(const i of unit)wants.delete(seat[i])
  q.waits=kept&&fresh?(q.waits??0)+1:0
  if(!kept)q.held={mix:q.mix,key,rects,unit:Array.from(unit,i=>seat[i].id),ids:[...new Set(Array.from(unit,i=>seat[i].id))],P:new Map(P.map((l,i)=>[seat[i].id,l]))}
  if(away.size&&away.size<seat.length){
    const at=new Map(),here=seat.filter(n=>!away.has(n));here.forEach((n,i)=>at.set(n.id,i));const l=seat.map((n,i)=>i).filter(i=>!away.has(seat[i])),u=Int32Array.from(unit,i=>at.get(seat[i].id)??-1)
    speed=Float64Array.from(l,i=>speed[i]);extra=Float64Array.from(l,i=>extra[i]);P=l.map(i=>P[i]);fillGone(rects,u,speed,extra,heat)
    const a=judgeLayout(rects,u,speed,Float64Array.from(here,n=>n.cores),extra,heat);rects={...rects,c:a.c};r={ms:a.ms,max:a.max,spread:a.max-a.min,ideal:r.ideal};unit=u;seat=here;polygon.lent=(polygon.lent??0)+away.size;polygon.lentRounds=(polygon.lentRounds??0)+1
  }
  if(!localHeld&&!blind){const l=noLone(rects,unit,seat,speed,extra,heat);if(l){const {u,a,lone}=l;P=P.map((x,i)=>lone[i]?[]:x);rects={...rects,c:a.c};unit=u;r={ms:a.ms,max:a.max,spread:a.max-a.min,ideal:r.ideal}}}      // also in a layout that was kept, and after machines were left out; the kept one itself stays as it is
  if(blind)q.held=q.mix=undefined      // measured now: the next picture gets a real layout
  const took=performance.now()-from,part={apart,steady:kept&&calm,calm,blind,leap:q.leaps??0,pic:p.pic,who:p.who,at:t,rects,unit:idsOf(unit,seat),cost:costOf(rects),first:p,expect:owners,owners:new Set(),cohort:new WeakSet(seat),ids:new Set(seat.map(n=>n.id)),due:new Map(seat.map((n,i)=>[n.id,r.ms[i]])),patience:patient(o,r.max*(q.lag??1)),last:new Map(),columns:new Uint8Array(GW*GH)}
  if(many&&company()&&!q.films?.some(f=>f.n))part.patience=Math.max(part.patience,2400)
  if(blind)part.patience=Math.max(part.patience,1000)      // nobody can say how long it takes: strips that give up early draw the dear part a second time
  if(pressure&&!idle)directFields(part,p.direct,seat,speed)
  if(!many&&!idle&&(p.scope||p.pullScope)&&!testFields145(p,part))useLocalFields(q,p,part,t)
  if(idle)leaveOut(part,idle,seat,speed);
  if(p.scope&&!many&&!still&&!idle&&!away.size&&!p.gaps?.length&&!p.waits?.length&&!p.firsts?.length)
    pairColumns(part,p.scope.boxes,seat,speed,extra)
  pullCounts.seen++
  if(p.pullScope)pullCounts.grid++
  if(!p.scope&&!p.pullScope)pullCounts.noScope++
  else if((many&&(pullCounts.companyMany++,true))||pullCompany(p,true))pullCounts.company++
  else if((part.calm&&(pullCounts.carryCalm++,true))||(idle&&(pullCounts.carryIdle++,true))||(away.size&&(pullCounts.carryAway++,true))||(p.gaps?.length&&(pullCounts.carryGap++,true))||(p.waits?.length&&(pullCounts.carryWait++,true))||(p.firsts?.length&&(pullCounts.carryFirst++,true)))pullCounts.carry++
  else{
    planPull(part,p,t,heat,o.fee??.3)
    rects=part.rects
  }
  q.lastWork=all/hands;if(q.desk?.size||desk.length||q.deskWait?.size||q.soloOut?.size)calm_(()=>{deskPart(q,part,seat,speed,r,o);if(desk.length)part.leaveDear(new Set(desk.flatMap(e=>e.codes)))})
  {const l=q.missed;q.missed=null;if((apart||p.firsts?.length)&&l?.size)calm_(()=>secondPick(part,l,seat,speed,owners))}

  part.frame=p.frame
  if(retries)for(const [id,e] of retries){
    if(part.due.get(id)!==0||part.unit.includes(id))retries.delete(id)
    else (part.retry??=new Map()).set(id,e)
  }
  start85(part)
  tailNext(q.part,t);q.part=part;q.plan={machines:seat.map((n,i)=>({id:n.id,speed:speed[i]})),areas:P.map((l,i)=>({points:l.flatMap(a=>[Math.round(a[0]),Math.round(a[1])]),ms:r.ms[i]}))}
  // Lab only (PERI_TILE_LOG=FILE): one line per layout in FILE.part: what was planned and measured per machine for the picture before, and how much of the picture changed hands.
  if(process.env.PERI_TILE_LOG&&q.partOld){const w=q.partOld,was=new Map(Array.from(w.rects.code,(c,i)=>[c,w.unit[i]]));let moved=0,same=0,other=0;for(let i=0;i<rects.n;i++){const o=was.get(rects.code[i]),a=rects.w[i]*rects.h[i];if(o===undefined)other+=a;else if(o===part.unit[i])same+=a;else moved+=a}
    partLog.push(JSON.stringify({at:Date.now(),areas:(q.outlines_??[]),t:Math.round(t),gap:Math.round(t-w.at),who:q.number,m:[...w.due].map(([id,d])=>[id,w.owners.has(id)?1:0,Math.round(d),Math.round(w.last.get(id)??-1)]),next:Math.round(r.max),spread:Math.round(r.spread),ideal:Math.round(r.ideal),lag:+(q.lag??1).toFixed(2),pieces:rects.n,moved:Math.round(1000*moved/2073600),recut:Math.round(1000*other/2073600),solve:+took.toFixed(1),work:[...(w.work??[])].map(([id,e])=>[id,...e.map(x=>Math.round(x))]),fields:w.ownTimes??[],patience:w.patience,held:kept?1:0,rest:rest?1:0,step:step&&[+step[0].toFixed(3),+step[1].toFixed(5)],gain:gain===null?null:+gain.toFixed(3),filled:kept?gone_.length:0,same:old?[old.key===key?1:0,old.ids.filter(id=>!place.has(id)).length]:null,swaps:q.swaps??0,...(q.fresh?{fresh:+(q.fresh.last??0).toFixed(2),noise:+(q.fresh.noise??0).toFixed(3)}:{}),pace:seat.map(n=>+(n.partPace??1).toFixed(2)),way:seat.map(n=>Math.round(n.partWay??10))}))
    if(partLog.length>=4){appendFile(process.env.PERI_TILE_LOG+'.part',partLog.join('\n')+'\n',()=>{});partLog=[]}}
  if(process.env.PART_DEBUG&&q.partOld){const w=q.partOld;console.error('PART',[...w.due].map(([id,d])=>'W'+id+(w.owners.has(id)?'o':'')+' '+Math.round(d)+'>'+Math.round(w.last.get(id)??-1)).join(' '),'| next',Math.round(r.max),'spread',Math.round(r.spread),'ideal',Math.round(r.ideal),'lag',(q.lag??1).toFixed(2),'pieces',rects.n,'heat',Math.round(heat.reduce((a,b)=>a+b,0)),'pace',seat.map(n=>(n.partPace??1).toFixed(2)).join())}q.partOld=part
  if(process.env.PERI_TILE_LOG)q.outlines_=P.map((l,i)=>[seat[i].id,l.flatMap(a=>[Math.round(a[0]),Math.round(a[1])])]);
  q.solve=took;q.next=r.max;q.over=r.max/Math.max(.1,r.ideal)-1;q.least=1;q.number++;polygon.plans++;polygon.machines=N;polygon.rects=rects.n;polygon.solveMs+=took;polygon.solveMost=Math.max(polygon.solveMost,took)
  if(o.quick!==undefined)slowPlan(took,polygon.plans<=5||!old?'first':gone_.length||old.ids.length!==N?'machines':q.fresh?.last>=.9?'jump':old.key!==key?'strips':'other')
  for(const n of seat){const w=timely(n);if(w<1&&part.due.has(n.id))part.due.set(n.id,part.due.get(n.id)*w)}setImmediate(calmly(()=>partRest(part)));setImmediate(calmly(()=>probeOrders(part)));if(desk.length)setImmediate(calmly(()=>deskOrders(q,part,desk)));if(solo.length)setImmediate(calmly(()=>soloOrders(part,solo)));return part
}
// ---- Pieces that cannot be cut any smaller (32 x 8) and still take one thread far longer than the picture: from afar a whole town lies in one of them. Their eight rows are drawn as four slices of two rows
// by four machines. The coded order knows no such slices, a free region does: the worker cuts a region into bands of 32 rows from its top, and the last band has what is left over. A region two rows longer
// than a multiple of 32, of which only pieces of the last band are named, is a slice. Those machines get nothing else until they are through, so the rule "half there + GRACE" does not end their work:
// the pictures meanwhile show the newest one that is there. No strip's machine draws such a piece itself. Before a place is known (nothing measured yet) all is as before.
const DEAR=60,SLICES=4,SPARE=7,calm_=f=>{try{return f()}catch(e){const d=desk_();d.faults++;d.fault=String(e?.message).slice(0,80);if(d.faults<4)console.error('Slices:',e);return undefined}}
const desk_=()=>polygon.desk??={rows:0,orders:0,pieces:0,done:0,here:0,later:0,past:0,failed:0,wrong:0,dearest:0,slowest:0,waitMs:0,faults:0}
function dearSeen(who,code,took,t){
  const q=views_.get(who);if(!q)return
  if(!q.calm){if(took>DEAR)(q.dear??=new Map()).set(code,{ms:took,at:t,turn:q.dear.get(code)?.turn??0});else if(q.dear?.size)q.dear.delete(code);return}
  const d=q.dear?.get(code),n=Math.min(20,(d?.n??1)+1),ms=d?d.ms+(took-d.ms)/n:took      // one time alone neither makes a known piece cheap nor dear
  if(ms>(d?.8:1)*DEAR)(q.dear??=new Map()).set(code,{ms,n,at:t,turn:d?.turn??0});else if(d)q.dear.delete(code)
}
// The learned map forgets, or never saw, what a dear piece costs, and the layout would join it to a larger one that one thread then draws for a second. What is known is the least the map may say.
function dearHeat(q,list,heat){
  if(!q.dear?.size||list.length+SLICES*(q.desk?.size??0)<32)return heat
  const o=Float64Array.from(heat),v=new Map();for(const [c,d] of q.dear){const x=32*(c&63),y=8*(c>>6&255);each([x,y,32,8],k=>v.set(k,(v.get(k)??0)+(y>=1072?1:.5)*d.ms*CELL*CELL/256))}
  for(const [k,m] of v)if(m>o[k])o[k]=m
  return o
}
// The layout in use is kept while the dearest piece gets no cheaper, and a town makes some pieces dear that nobody can cut. A larger one that has become as dear would then stay whole for good, one thread behind it picture after picture.
function cutLumps(q,h,list,heat){
  if(!h)return h
  const R=h.rects,cost=(x,y,w,z)=>{let v=0;each([x,y,w,Math.min(z,1080-y)],(k,a)=>{v+=heat[k]*a/(CELL*CELL)});return v};let any=null,all=0
  // One thread draws one piece: no piece may be planned at more than two thirds of what every thread has to do in this picture.
  for(let i=0;i<R.n;i++)all+=cost(R.x[i],R.y[i],R.w[i],R.h[i])
  const goal=Math.min(DEAR,Math.max(4,all/Math.max(1,list.reduce((s,n)=>s+n.cores*(n.partPace??1),0))/3))
  for(let i=0;i<R.n;i++)if(R.w[i]*R.h[i]>256&&cost(R.x[i],R.y[i],R.w[i],R.h[i])>2*goal)(any??=new Set()).add(i)
  if(!any)return h
  const X=[],Y=[],V=[],G=[],U=[],add=(x,y,w,z,u)=>{X.push(x);Y.push(y);V.push(w);G.push(z);U.push(u)},cut=(x,y,w,z,u)=>{
    if(w*z<=256||cost(x,y,w,z)<=goal)return add(x,y,w,z,u)
    if(w>32){const a=w>64?64:32;cut(x,y,a,z,u);cut(x+a,y,w-a,z,u)}else{const a=z>16?16:8;cut(x,y,w,a,u);cut(x,y+a,w,z-a,u)}}
  for(let i=0;i<R.n;i++)(any.has(i)?cut:add)(R.x[i],R.y[i],R.w[i],R.h[i],h.unit[i])
  polygon.lumps=(polygon.lumps??0)+any.size;const n=X.length
  return q.held={...h,first:h.first??R.n,unit:U,rects:{n,x:Int32Array.from(X),y:Int32Array.from(Y),w:Int32Array.from(V),h:Int32Array.from(G),c:new Float64Array(n),code:Uint32Array.from(X,(x,i)=>(0x800000|(G[i]/8-1)<<16|(V[i]/32-1)<<14|(Y[i]/8)<<6|x/32)>>>0)}}
}
// An order broken off after a long time with no more pieces left than the machine has threads: every one of them was being drawn all that time. Without this nobody would ever learn how dear they are.
function dearBroken(h){
  const n=h.node,had=ms()-h.sent,t=ms(),q=views_.get(h.who);if(!q||h.units.size>n.cores||!h.wayDone||had<.6*DEAR||had<1.5*(h.part.due.get(n.id)??0))return
  for(const c of h.units){const k=h.part.cost.get(c)??0;if(had<2*k)continue;if(c&0x3c000)partHeat(q,rectOf(c),had,n,true);else{const v=had+(q.dear?.get(c)?.ms??0);(q.dear??=new Map()).set(c,{ms:v,at:t,turn:q.dear.get(c)?.turn??0})}}      // broken off again and again: the times add up
}
// The region whose last band is the rows y to y+rows and which holds the columns X (32 wide each, all in one half of a column of 128). The worker cuts bands at the columns of 128, so a slice is as wide as what the region
// has of that column: it begins at the first of X or ends at the last, whichever is cheaper to draw. Null: too near a corner of the picture.
function sliceRegion(X,y,rows,cores,price){
  const a=Math.min(...X),z=Math.max(...X)+32,c=a>>7;let best=null
  for(const end of [false,true])for(let m=1;m<7&&y-32*m>=0;m++){
    const need=Math.ceil(4*cores/(m+1));if(end?c+1<need:c+need>15)continue
    const x0=end?128*(c+1-need):a,x1=end?z:128*(c+need),from=Math.max(x0,128*c),to=Math.min(x1,128*c+128),ms=price(from,to);if(best&&best.ms<=ms)break
    best={ms,x0,y0:y-32*m,w:x1-x0,h:32*m+rows,cells:new Map([[m*need+(end?need-1:0),{from,to,y,at:X}]])};break
  }
  return best
}
// Which rows get machines now, and which machines: never one with a strip, and only as many as the pictures can spare: all slices together may lengthen the planned time of a picture by SPARE ms.
// With few machines, or a picture that keeps them all busy, that is not even one row, and everything is as without slices.
function deskPick(q,p,list,owners,t){
  q.deskWait=null;if(!q.dear?.size||list.length<32)return []
  for(const [c,d] of q.dear)if(t-d.at>8000)q.dear.delete(c)
  const most=Math.max(DEAR,2*(q.lastWork??0)),rows=new Map(),busy=q.desk??=new Map();for(const [y,j] of busy)if(t-j.at>j.late){busy.delete(y);desk_().late=(desk_().late??0)+1}      // one of its machines takes far too long: the piece goes to others at once, and what still comes is taken as well
  for(const [c,d] of q.dear)if(d.ms>most){const y=8*(c>>6&255),key=32*y+((c&63)>>1);if(y<96||y+8>1080||busy.has(key))continue;const e=rows.get(key)??{key,y,codes:[],ms:0,turn:Infinity};e.codes.push(c);e.turn=Math.min(e.turn,d.turn);e.ms=Math.max(e.ms,d.ms);rows.set(key,e)}      // one job for each half of a column of 128: 64 pixels
  if(!rows.size)return []
  const all=list.length+SLICES*busy.size;let room=Math.floor(SPARE*all/((q.lastWork??1e3)*list.length/all+SPARE))-SLICES*busy.size;if(!busy.size&&room<SLICES)room=SLICES;const out=[]      // from 32 machines on always one group at a time: a dear piece in the layout costs more than four machines do
  const most_=list.reduce((m,n)=>n.cores<=14&&n.cores>m?n.cores:m,0),wait=new Set(),owing=new Set();for(const h of helps.values())if(h.node)owing.add(h.node);let full=room<SLICES||!most_
  for(const e of [...rows.values()].sort((a,b)=>a.turn-b.turn||b.ms-a.ms)){
    // Measured on real machines: a slice takes a quarter of all pieces it crosses, the longest of four mostly up to 1.25 times that. It must be really shorter than the piece.
    const price=(from,to)=>{let v=0;for(let x=from;x<to;x+=32)v+=q.dear.get((0x800000|(e.y/8)<<6|x/32)>>>0)?.ms??DEAR;return v},X=e.codes.map(c=>32*(c&63)),areas=[0,1,2,3].map(k=>sliceRegion(X,e.y+2*k,2,most_||8,price))
    if(areas.some(a=>!a||1.25*a.ms/SLICES>e.ms*2/3)){desk_().wide=(desk_().wide??0)+1;continue}
    const team=[];if(!full)for(let i=list.length-1;i>=0&&team.length<SLICES;i--){const n=list[i];if(n===p.node||owners.has(n.id)||owing.has(n)||(n.partPace??1)<.5||n.partNow&&!n.partNow.race&&!n.partNow.again||n.partNext||n.jobs.size||n.help||n.cores>14)continue;team.push(n)}
    if(team.length<SLICES){full=true;for(const c of e.codes)wait.add(c);continue}
    for(const n of team)list.splice(list.indexOf(n),1);room-=SLICES;if(room<SLICES)full=true;out.push({...e,team,areas,late:Math.max(400,3*1.25*Math.max(...areas.map(a=>a.ms))/SLICES)})
  }
  if(out.length||busy.size)q.deskWait=wait      // while slices are under way the others wait for their turn, and the pictures show what they have; else all is as without slices
  return out
}
// In the layout these pieces belong to nobody. What their machine was to need for them is taken off, so that neither its speed nor the picture's patience counts them.
function deskPart(q,part,seat,speed,r,o){
  const mine=new Set();for(const j of q.desk?.values()??[])for(const c of j.codes)mine.add(c);for(const c of q.deskWait??[])mine.add(c);for(const c of q.soloOut??[])mine.add(c);part.desk=mine
  part.leaveDear=codes=>{
    const R=part.rects,at=new Map(seat.map((n,i)=>[n.id,i])),N=seat.length,sum=new Float64Array(N),dear=new Float64Array(N);let any=false
    for(let i=0;i<R.n;i++){const k=at.get(part.unit[i]);if(k===undefined)continue;if(codes.has(R.code[i])){part.unit[i]=0;any=true;continue}const c=R.c[i];sum[k]+=c;if(c>dear[k])dear[k]=c}
    if(!any)return
    part.workerUnits=null;let most=0;for(let k=0;k<N;k++){const v=Math.max(sum[k],dear[k]*seat[k].cores)/speed[k];part.due.set(seat[k].id,v);if(v>most)most=v}
    part.patience=Math.min(part.patience,patient(o,most*(q.lag??1)))
  }
  if(mine.size)part.leaveDear(mine)
}
// ---- At rest no place may wait. The slices take one group of dear pieces after the other; all others waited for their turn and were planned for nobody, for up to 80 pictures. And a piece that takes longer than a picture
// was broken off by every next order and never came. Now a few machines are set aside at each plan: each gets as many of these pieces as it has threads, oldest first, and no other order until it is through.
// What finds no machine stays in the layout. The eye moves: they are let go.
const SOLOAGE=3,SOLOMOST=800,SOLOTEAM=24,solo_={n:0,pieces:0,old:0,late:0,broken:0,moved:0,full:0,refused:0};setImmediate(safe('solo',()=>{later.solo_=solo_}))      // orders, their pieces, of them for age; too long; ended by something else; eye moved; pieces without a machine
function soloPick(q,p,list,owners,t,desk){
  const old=q.oldNow;q.oldNow=null;q.soloOut=null
  const v=moved(q.viewCam,p.cam),still=!!v&&v[0]<.002&&v[1]<1e-4,busy=new Uint8Array(CX*CY),out=new Set()
  const cells=(c,f)=>{const x=c&63,y=c>>6&255,w=(c>>14&3)+1,h=(c>>16&3)+1;for(let r=y;r<y+h&&r<CY;r++)for(let u=x;u<x+w&&u<CX;u++)if(f(r*CX+u))return true;return false}
  for(const h of helps.values())if(h.solo&&h.who===p.who){
    if(!still||h.ended_||t-h.sent>SOLOMOST){solo_[!still?'moved':h.ended_?'broken':'late']++;h.solo=false;continue}      // as an order of a closed picture: the next one ends it
    for(const c of h.units){out.add(c);cells(c,k=>{busy[k]=1})}}
  if(!still||list.length<SOLOTEAM)return []
  const sliced=new Set();for(const j of q.desk?.values()??[])for(const c of j.codes)sliced.add(c);for(const e of desk)for(const c of e.codes)sliced.add(c)
  const age=new Uint8Array(CX*CY),want=new Map();for(const [c,a] of old??[]){want.set(c,a);cells(c,k=>{if(a>age[k])age[k]=a})}
  // A place of which nothing is known here (its strip's machine drew it itself until now) stays in the layout: nothing could stand in for it, and its strip would wait for this order.
  const seen=new Uint8Array(CX*CY);for(const f of q.films??[])if(f.place===(q.filmPlace??0)&&f.n){filmLook(f);for(let k=0;k<seen.length;k++){const i=f.grid[k];if(i>=0&&f.view[i]===q.viewNo)seen[k]=1}}
  const blank=c=>cells(c,k=>!seen[k])
  for(const [c,d] of q.dear??[])if(d.ms>2*DEAR&&!blank(c)&&!sliced.has(c)&&!want.has(c))want.set(c,age[(c>>6&255)*CX+(c&63)])
  for(const c of q.deskWait??[])if(!blank(c)&&!want.has(c))want.set(c,age[(c>>6&255)*CX+(c&63)])
  q.deskWait=null
  const l=[...want].sort((a,b)=>b[1]-a[1]||(q.dear?.get(b[0])?.ms??0)-(q.dear?.get(a[0])?.ms??0)),jobs=[],most=1+Math.floor(list.length/12);let i=0,running=0;for(const h of helps.values())if(h.solo&&h.who===p.who)running++
  for(let k=list.length-1;k>=0&&i<l.length&&jobs.length+running<most;k--){
    const n=list[k];if(n===p.node||owners.has(n.id)||(n.partPace??1)<.5||n.partNow&&!n.partNow.race&&!n.partNow.again||n.partNext||n.jobs.size||n.help)continue
    const codes=[];let load=0
    while(i<l.length&&(codes.length<n.cores||load/n.cores<DEAR)){const [c,a]=l[i++];if(!cells(c,k=>!busy[k]))continue;cells(c,k=>{busy[k]=1});codes.push(c);load+=q.dear?.get(c)?.ms??DEAR;if(a>=SOLOAGE)solo_.old++;if(q.dear?.has(c))out.add(c)}
    if(!codes.length)break
    list.splice(k,1);jobs.push({n,codes})
  }
  solo_.full+=l.length-i;if(out.size)q.soloOut=out
  return jobs
}
function soloOrders(part,jobs){
  const one=part.first
  for(let {n,codes} of jobs){
    {const g=guardSplit(part,codes);if(g){codes=g.clean;if(!codes.length)continue}}
    if(nodes.get(n.id)!==n||n.sock.destroyed||n.syncing||n.jobs.size||n.help||n.partNext||n.partNow&&!n.partNow.race&&!n.partNow.again||!n.shares||n.print!==one.node.print||!fits_(n,part)||!may(n,ms())||!mayDraw(part.who,n)){solo_.refused++;continue}
    const batch=nextNumber(),o=Buffer.concat([one.packet,words([codes.length]),words(codes)]);o.writeUInt32LE(batch,4);o.writeUInt32LE(105,16);o.writeUInt32LE(0,764);o.writeUInt32LE((1920<<12|1080)>>>0,768)
    const h={part,area:true,wide:true,who:part.who,node:n,cells:new Map(),left:0,sent:ms(),batch,units:new Set(codes),due:[],alone:true,again:true,solo:true};endedNow(n.partNow,'byOrder');helps.set(batch,h);n.partNow=h;solo_.n++;solo_.pieces+=codes.length;sharing.lists++;sharing.handed+=codes.length
    passOrder(n.sock,o,n)
  }
}
function deskOrders(q,part,jobs){for(const e of jobs)calm_(()=>deskOrder(q,part,e))}
function deskOrder(q,part,e){
  const t=ms(),one=part.first,why=n=>nodes.get(n.id)!==n||n.sock.destroyed?'gone':n.syncing?'syncing':n.jobs.size?'strip':n.help||n.partNext||n.partNow&&!n.partNow.race&&!n.partNow.again?'busy':!n.shares||n.print!==one.node.print||!same(n,one)?'world':!may(n,t)||!mayDraw(part.who,n)?'not allowed':null
  const no=q.desk.has(e.key)?'row':guardSplit(part,e.codes)?'guard':e.team.map(why).find(x=>x);if(no){const d=desk_();(d.no??={})[no]=(d.no[no]??0)+1;return}
  const d=desk_(),plain=!!(one.packet.readUInt32LE(792)&2),job={key:e.key,late:e.late,codes:new Set(e.codes),part,q,at:t,left:SLICES,plain,pieces:new Map(e.codes.map(c=>[c,{b:Buffer.allocUnsafe(768),rows:0,us:0}]))}
  q.desk.set(e.key,job);d.rows++;if(e.ms>d.dearest)d.dearest=Math.round(e.ms)
  e.team.forEach((n,k)=>{
    const a=e.areas[k],l=[...a.cells.keys()],batch=nextNumber(),o=Buffer.concat([one.packet,words([l.length]),words(l)]);o.writeUInt32LE(batch,4);o.writeUInt32LE(105,16);o.writeUInt32LE((a.x0<<12|a.y0)>>>0,764);o.writeUInt32LE((a.w<<12|a.h)>>>0,768)
    const h={part,area:true,wide:true,who:part.who,node:n,cells:new Map(),left:0,sent:ms(),batch,units:new Set(e.codes),due:[],alone:true,desk:job,want:new Map(a.cells),row:2*k};helps.set(batch,h);n.partNow=h;d.orders++;d.pieces+=l.length;passOrder(n.sock,o,n)
  })
}
// Two finished rows of up to four dear pieces.
function sliceLanded(h,index,packet,node){
  const j=h.desk,e=h.want.get(index),us=packet.readUInt32LE(12),wide=e?e.to-e.from:0,d=desk_()
  const light=e&&glwRead(packet.subarray(16),6*wide,e.from,e.y,wide,2)
  if(!e||light===false||packet[11]&3){d.wrong++;return}h.want.delete(index);sharing.passed++;sharing.bytes+=packet.length;if(us/1e3>d.slowest)d.slowest=Math.round(us/1e3)
  for(const x of e.at){
    const code=[...j.codes].find(c=>32*(c&63)===x),z=j.pieces.get(code);if(!z)continue
    for(let r=0;r<2;r++){const from=16+3*(r*wide+x-e.from);packet.copy(z.b,96*(h.row+r),from,from+96)}
    if(light)glwRows(z,light,x)
    z.us+=us;if(++z.rows===SLICES)sliceDone(j,code,z,node)
  }
}
// RGB to 4:2:0 exactly as the machines do it (native.hpp: block): every 2 x 2 block averaged first downwards, then across.
function toHalf(b){
  const o=Buffer.allocUnsafe(16+384),y=(i)=>(77*b[i]+150*b[i+1]+29*b[i+2]+128)>>8;for(let i=0;i<256;i++)o[16+i]=y(3*i)
  for(let r=0;r<4;r++)for(let u=0;u<16;u++){const i=96*2*r+6*u,m=k=>(((b[i+k]+b[i+96+k]+1)>>1)+((b[i+3+k]+b[i+99+k]+1)>>1)+1)>>1,R=m(0),G=m(1),B=m(2),k=16*r+u;o[272+k]=(-43*R-84*G+127*B+32896)>>8;o[336+k]=(127*R-107*G-20*B+32896)>>8}
  return o
}
function sliceDone(j,code,z,node){
  const d=desk_(),q=j.q,t=ms(),now=q.part,was=j.part;let b;if(j.plain){b=Buffer.allocUnsafe(16+768);z.b.copy(b,16)}else b=toHalf(z.b);const form=j.plain?0:HALF
  d.done++;d.waitMs+=t-j.at;dearSeen(was.who,code,z.us/1e3,t);{const e=q.dear?.get(code);if(e)e.turn=t}if((was.leap??0)===(q.leaps??0))partHeat(q,rectOf(code),z.us/1e3);j.codes.delete(code)      // the cost stays known: else the next layouts would join this place to larger pieces again
  for(const h of helps.values())if(h.desk===j)h.units.delete(code)
  if(!now||now.nobody||now.place!==was.place){d.past++;return}      // a jump since: nothing of the place before is taken in
  const light=glwJoined(z.light,32*(code&63),8*(code>>6&255))
  const age=Math.max(0,now.no-was.no);if(now===was)filmPut(was,code,form,b,16,0,was.view,false,light);else filmPut(now,code,form,b,16,Math.min(250,age),was.view,true)
  // Who still waits for it: the strips of its own picture, and those of a later one that sees exactly the same.
  let any=false;for(const p of [...open.values()])if(p.part&&p.who===was.who&&p.away?.has(code)&&!p.node.sock.destroyed&&p.part===was){any=true;p.lastFar=t;p.away.delete(code);loadPiece(p,p.batch,node.id,(code|form)>>>0,b.subarray(16),light);if(!p.away.size){lastPiece(p.node.sock,p);speak(p)}}
  if(any)d.here++;else d.later++
}
function sliceOver(h){
  helps.delete(h.batch);const n=h.node,j=h.desk,d=desk_();if(--j.left<=0&&j.q.desk.get(j.key)===j)j.q.desk.delete(j.key);if(h.want.size)d.failed++
  if(n.partNow===h){n.partNow=null;partSend(n);statesOver(n)}
  if(j.left<=0&&j.codes.size&&j.part===j.q.part&&!j.part.closed)partAgain(j.part,[...j.codes])
}
// Dearest first; what is left at the end is cheap, so all threads end together.
// How long a field waits for the pieces of others before it draws them itself. cfg.poly.forecast {ratio:1.5,plus:200,over:5000,top:14000} (absent: the fixed limit "longest" holds): clearly later than
// the layout's own forecast (cost map, learnt speeds, general losses), never less than before, at most "over" beyond the forecast and always before the 15 s clock.
function coolPrep(previous,seat,t){
  for(const n of seat){
    if(previous?.due?.get(n.id)===0&&n.partPrep>0&&n.prepAt!==undefined)
      n.partPrep*=2**(-Math.max(0,t-n.prepAt)/1000)
    n.prepAt=t
  }
}
// Shorten only the owner wait encoded in ASSIGN. The scheduling deadline, handoff,
// helper expiry and field recovery remain those of the original plan.
const ownerWait=polygon.ownerWait={sent:0,shortened:0,savedMs:0}
function ownerPatience(part){
  ownerWait.sent++
  if(part.fills)return part.patience+400
  if(!part.due?.size||part.pull||part.stripOnly)return part.patience
  let last=0
  for(const v of part.due.values()){
    if(!Number.isFinite(v))return part.patience
    if(v>last)last=v
  }
  if(!(last>0))return part.patience
  const t=Math.min(part.patience,Math.round(last+(part.blind?400:150)))
  if(t<part.patience){ownerWait.shortened++;ownerWait.savedMs+=part.patience-t}
  return t
}
function patient(o,want){
  const fixed=Math.max(o.patience??120,Math.min(o.longest??Infinity,2.5*want)),f=o.forecast;if(!f||!(want>0))return Math.round(fixed)
  return Math.round(Math.max(fixed,Math.min(f.top??14000,f.hard??Infinity,want+Math.min(f.over??5000,want*((f.ratio??1.5)-1)+(f.plus??200)))))
}
const unitCost=(part,l)=>part.due1?.size?l.sort((a,b)=>(part.due1.has(b)-part.due1.has(a))||part.cost.get(b)-part.cost.get(a)):l.sort((a,b)=>part.cost.get(b)-part.cost.get(a))
// ---- Needs PERI_SHARE_CUT=1 on the machines: once all but this share of the picture is there, the strips are told not to wait for the rest: it keeps the pixels
// of the picture before, turned to their new place by the machine that holds the strip. Never while the eye moves from its place, never the same place twice in a row (the machine refuses that itself).
const CUT_SHARE=0
// The pieces a strip still misses, and how many of its pixels they cover: every piece that leaves the list takes its share along.
class Away extends Set{
  constructor(p){super();this.p=p;this.px=0;this.known=false}
  part(c){const p=this.p,x=32*(c&63),y=8*(c>>6&255),w=Math.min(x+32*((c>>14&3)+1),p.x1)-Math.max(x,p.x0),h=Math.min(y+8*((c>>16&3)+1),1080,p.y1)-Math.max(y,p.y0);return w>0&&h>0?w*h:0}
  delete(c){if(!super.delete(c))return false;if(this.known)this.px-=this.part(c);return true}
  measure(){let s=0;for(const c of this)s+=this.part(c);this.px=s;this.known=true;return s}
}
function cutOpen(q,p,n){
  const was=q.cutOrders??=new Map(),b=was.get(p.stream);was.set(p.stream,{view:p.part.still?p.part.view:0,batch:p.batch,node:n,at:[p.x0,p.y0,p.x1,p.y1].join()});if(was.size>64)was.delete(was.keys().next().value)
  const far=p.away.measure()
  p.part.farArea=(p.part.farArea??0)+far;p.ownArea=(p.x1-p.x0)*(p.y1-p.y0)-far      // of the strip: drawn by others, drawn by its own machine
  p.cutPrev=n.cuts&&p.part.near&&b&&(!p.part.still||b.view===p.part.view)&&b.node===n&&b.at===[p.x0,p.y0,p.x1,p.y1].join()?b.batch:0
  // What kept old pixels in the picture before is drawn first now.
  if(!p.part.due1){const d=p.part.due1=new Set();if(q.cutOld?.size)for(const c of p.part.rects.code){const [x,y,w,h]=rectOf(c);if(w)for(let r=y>>4;r<=(y+h-1)>>4&&!d.has(c);r++)for(let u=x>>4;u<(x+w)>>4;u++)if(q.cutOld.has(r*GW+u)){d.add(c);break}}q.cutOld=new Set()}
}
function cutLook(part){
  const f=CUT_SHARE;if(!f||!part.near||part.cutDone||!part.full)return
  let n=0;for(const p of open.values())if(p.part===part&&p.away)n+=p.away.size;if(n>4*f*part.rects.n||n>24&&n%4)return      // far from the end: not worth counting
  const l=[];let out=0;for(const p of open.values())if(p.part===part&&p.away){l.push(p);out+=p.away.px}
  if(!l.length||out>f*part.farArea)return      // the gateway sees only what others draw; of its own pieces every strip may leave the same share, it knows best how many are missing
  part.cutDone=ms();const C=polygon.cut??={pictures:0,strips:0,cannot:0,named:0,old:0,oldMost:0};C.pictures++;C.firstMs=(C.firstMs??0)+part.cutDone-part.at
  for(const p of l){if(!p.cutPrev||p.later||p.node.sock.destroyed){C.cannot++;continue}C.strips++;C.named+=p.away.size;const a=[...p.away];raw(p.node.sock,note(p.batch,CUT,0,words([1,p.cutPrev,Math.max(1,Math.floor(f*p.ownArea)),a.length,...a])))}
}
// All strips of a cut picture are out: whoever still draws pieces for it stops.
function cutOver(part){
  if(!part?.cutDone||part.cutOver)return;for(const p of open.values())if(p.part===part)return
  part.cutOver=true;polygon.cut.tailMs=(polygon.cut.tailMs??0)+ms()-part.cutDone;for(const h of helps.values())if(h.part===part&&!h.solo&&h.units.size&&h.node.cuts&&!h.node.sock.destroyed){polygon.cut.stopped=(polygon.cut.stopped??0)+1;raw(h.node.sock,note(h.batch,CUT,0,words([2,0,0,0])))}
}
const CUT=6,OLD=0xffffffff
// A first picture has no previous picture to fill from. Its spare can still take
// the exact pieces already delivered to the original strip, and draw the rest.
function exactFirst(p,o){
  if(o.part?.seq85&&Number.isSafeInteger(p.frame)&&p.frame===o.frame&&p.pic===o.pic&&p.job?.tiles?.[0]?.rescuedFrom===o.node.id)
    p.from85={seq85:o.part.seq85,at:o.part.at}
  if(p.filled_)return
  const part=o.part,f=part.film,head=o.node.jobs.values().next().value
  // A single outstanding owner can also be rescued with work which has
  // already arrived for this exact picture. The original checks below still
  // require identical camera bytes, world, field, program and zero-age pieces.
  const current=Number.isSafeInteger(p.frame)&&p.frame===o.frame&&part.frame===p.frame&&
    p.shot===o.shot&&part.shot===p.shot&&part.full&&!part.closed&&!part.outAt&&
    !part.fills&&!part.stripOnly&&!guard.spots.size&&!o.past&&part.first?.pic===p.pic&&
    p.node.realPrint===o.node.realPrint&&o.node.jobs.size===1&&ms()-o.at>=350
  if(p.job.tiles[0].rescuedFrom!==o.node.id||
     !current&&(homeOf(o.node.id)===undefined||o.node.jobs.size<2||!(ms()-(head?.begun??head?.start)>=1000))||
     !o.all||!o.by||part.fills||!f?.n||f.owner?.part!==part||f.part!==part||f.place!==(f.owner?.filmPlace??0)||
     p.pic!==o.pic||p.world!==o.world||p.node.print!==o.node.print||p.field.some((x,i)=>x!==o.field[i]))return
  const own=[],away=[],got=[],by=new Map()
  const sameShot=Number.isSafeInteger(p.frame)&&p.frame===o.frame&&p.frame===part.frame&&p.shot===o.shot
  filmLook(f)
  for(const c of o.all){
    const i=f.map.get(c),corner=(Math.max(o.x0,32*(c&63))|Math.max(o.y0,8*(c>>6&255))<<16)>>>0,maker=o.by.get(corner)
    if(i===undefined||f.age[i]||f.view[i]!==part.view||!maker){own.push(c);continue}
    by.set(corner,maker);away.push(c);got.push([c,f.form[i],maker[1],Buffer.from(f.b.subarray(f.at[i],f.at[i+1])),sameShot?glwCurrent(part,f,i):null])
  }
  if(!away.length)return
  polygon.saved=(polygon.saved??0)+away.length;polygon.exact=(polygon.exact??0)+1
  p.part=part;[p.x0,p.y0,p.x1,p.y1]=p.field;p.count=o.all.length;p.all=o.all;p.by=by
  p.away=new Away(p);for(const c of away)p.away.add(c)
  p.served=true
  const s=p.node.sock
  if(!behind(p,own,away,0,[])){
    if(cfg.poly.quiet)hush(p)
    load(s,note(p.batch,ASSIGN,0,words([ownerPatience(part),own.length,...own,away.length,...away,0,0])))
  }
  setImmediate(calmly(()=>{
    if(open.get(p.batch)!==p||s.destroyed)return
    for(const [c,form,who,data,light] of got)if(p.away.delete(c))loadPiece(p,p.batch,who,(c|form)>>>0,data,light)
    unload(s);speak(p)
  }))
}
function firstsOf(q,p){
  if(!p.firsts?.length)return
  const o=q.cutOld??=new Set(),m=q.missed??=new Map()
  for(const g of p.firsts){
    for(let r=g.y0>>4;r<=(Math.min(1080,g.y1)-1)>>4;r++)for(let u=g.x0>>4;u<=(g.x1-1)>>4;u++)o.add(r*GW+u)
    for(let y=g.y0>>3;y<Math.min(1080,g.y1)>>3;y+=4)for(let x=g.x0>>5;x<g.x1>>5;x+=4){const c=x|y<<6|Math.min(3,(g.x1>>5)-x-1)<<14|Math.min(3,(g.y1>>3)-y-1)<<16;m.set(c,Math.max(3,m.get(c)??0))}
  }
}
function partStrip(p){
  const q=views_.get(p.who)
  // One layout per picture, however late its last field goes out: a second one would contradict what the machines already draw.
  const kept=q.parts??=new Map();let part=kept.get(p.pic);if(part&&(ms()-part.at>5000||p.shot!==undefined&&part.shot!==p.shot))part=undefined;let twice_=false
  // A second machine drawing the same open stream is normally a rescue. Only an explicit rescue may reuse first-picture pieces.
  for(const o of open.values())if(o!==p&&o.part&&o.who===p.who&&o.stream===p.stream&&o.node!==p.node){if(company()&&!o.past){if(o.pic!==p.pic){polygon.rescueOther=(polygon.rescueOther??0)+1;continue}if(!part&&p.job.tiles[0].rescuedFrom===o.node.id){part=o.part;polygon.rescueLong=(polygon.rescueLong??0)+1}}if(o.past){polygon.rescuePast=(polygon.rescuePast??0)+1;continue}polygon.rescue=(polygon.rescue??0)+1;if(!part?.fills||part.nobody)return exactFirst(p,o);twice_=true;break}      // cfg.poly.picture (off by default): a machine that lost the race for the PREVIOUS picture is no reason to give this field no layout
  // The same field again because its machine was lost: whole on another machine. A layout of the whole picture for this one field, on the few machines free just then, would take many times longer.
  if(q.orphans?.delete(p.stream)){polygon.orphans=(polygon.orphans??0)+1;if(!part?.fills||part.nobody)return;twice_=true}
  // A camera at rest gives every picture the same number: a field that comes round again belongs to the next picture and gets its own layout.
  if(part?.lost?.delete(p.stream)&&part.fills&&!part.nobody)twice_=true;if(twice_)later.joined++
  if(!twice_&&part?.streams.has(p.stream)){part=undefined;polygon.again=(polygon.again??0)+1}
  if(part){const d=ms()-part.at;if(d>60)polygon.lateField=(polygon.lateField??0)+1}else{firstsOf(q,p);part=partPlan(q,p)??{at:ms(),nobody:true};{part.near=(moved(q.cutCam,p.cam)?.[0]??1e9)<.03;q.cutCam=p.cam;q.cutWas=q.cutNow;q.cutNow=new Map();part.fields=new Map();if(!part.nobody)filmFor(q,part,p.cam)}part.streams=new Set();part.shot=p.shot;kept.delete(p.pic);kept.set(p.pic,part);while(kept.size>4)kept.delete(kept.keys().next().value)}
  part.streams.add(p.stream);if(part.nobody)return
  if(guard.spots.size&&!part.guardAsked){part.guardAsked=true;try{guardPlan(part)}catch(e){guard.counts.fault=String(e?.message).slice(0,80)}}
  const n=p.node;if(p!==part.first&&n.print!==part.first.node.print){p.otherState='program, alone';return}      // another drawing program: this strip stays whole, as without help
  // Simulation groups may advance within a picture. Inline work must keep the original weather.
  const differentWeather=p.fields!==part.first.fields
  if(p!==part.first&&p.world!==part.first.world){p.otherState=stateKind(p,part.first);if(!part.also?.some(o=>o.world===p.world))(part.also??=[]).push(p)}
  // Fields overlap: a piece inside this field can be needed by a neighbour too, so the other fields decide, not this field's edge.
  const others=[];for(const [s,f] of q.strips)if(s!==p.stream&&ms()-f.at<3000)others.push(f)
  if(part.pull)for(const b of part.pull.boxes)if(b.n!==p.node)others.push({x0:b.x-b.left,x1:b.x+b.w+b.right,y0:b.y==null?0:b.y-b.top,y1:b.y==null?1080:b.y+b.h+b.bottom})
  const wanted=(a,c,z,d)=>others.some(f=>a<f.x1&&z>f.x0&&c<f.y1&&d>f.y0)
  const [x0,y0,x1,y1]=p.field,R=part.rects,first=!twice_&&!part.owners.has(n.id),own=[],away=[],units=[];let batch=0
  // cfg.poly.border (off by default): the borders of the fields can change from one picture to the next, but a machine's list of pieces for others is made with the fields known when its own
  // order goes out: those of the picture before for every field not yet ordered. A piece that only a changed field needs is then on nobody's list, and the field would wait its whole patience
  // for it before drawing it. The field that comes later knows this at once and draws such a piece itself from the start.
  const sure=cfg.poly.border===true?part.sure??=new Set():null,out=part.out??=new Set(),once=company()||tooFew(p.who)      // out: pieces ordered with a machine's first strip; with fewer machines than strips its further strips get them back and do not draw them again
  // The chosen field alone needs the border and ownership checks. Keep
  // fallback decisions sequential as in the original loop.
  const X=R.x,Y=R.y,W=R.w,H=R.h,Z=R.code,I=part.unit
  for(let u=0;u<R.n;u++){
    const k=I[u],a=X[u],z=a+W[u],c=Y[u],d=Math.min(1080,c+H[u])
    if(a<x1&&z>x0&&c<y1&&d>y0){
      const mine=k===-1||!(twice_&&part.closed)&&k===n.id&&(first||twice_||!once||!out.has(Z[u]))||part.returned?.has(Z[u])||k!==n.id&&sure!==null&&part.owners.has(k)&&!sure.has(Z[u])
      ;(mine?own:away).push(u)
      if(mine&&k!==n.id)polygon.border=(polygon.border??0)+1
    }
    if(k===n.id&&first&&(a<x0||z>x1||c<y0||d>y1||wanted(a,c,z,d))){units.push(u);sure?.add(Z[u]);out.add(Z[u])}
  }
  if(part.apart&&part.fills&&own.length){      // known here from before: never drawn by the strip's machine
    const l=[];for(let i=own.length-1;i>=0;i--)if(filmGet(part,Z[own[i]],1)){l.push(Z[own[i]]);away.push(own[i]);own.splice(i,1)}
    if(l.length)setImmediate(calmly(()=>askTwo(part,l)))}
  // Only an owner already on another weather generation draws its recipients locally.
  // Leave held guard cells to guardPlain. Never insert this strip into the old generation's waiters.
  if(differentWeather&&!p.filled_&&away.length){
    let held=0
    for(const i of away)if(part.guarded?.has(Z[i]))away[held++]=i;else own.push(i)
    away.length=held
  }
  if((differentWeather||p.filled_)&&units.length){
    const l=units.map(i=>Z[i]);units.length=0
    setImmediate(calmly(()=>partAgain(part,l,n)))
  }
  if(p.filled_){p.fills_=true;for(const i of own)away.push(i);own.length=0;setImmediate(calmly(()=>guardFill(p)))}
  if(part.apart){free_.strips++;free_.own+=own.length}
  p.draws=own.length>0||units.length>0;p.risk_=new Set(own.map(i=>Z[i]));if(part.guarded&&!part.fills)setImmediate(calmly(()=>guardPlain(p)))
  p.part=part;p.x0=x0;p.x1=x1;p.y0=y0;p.y1=y1
  p.away=new Away(p)
  for(const i of away)p.away.add(Z[i])
  cutOpen(q,p,n)
  if(!differentWeather){const m=part.wait??=new Map();for(const i of away){const c=Z[i],l=m.get(c);if(l)l.push(p);else m.set(c,[p])}}
  codesOf(part,own,true);codesOf(part,away,true);p.all=own.concat(away);part.owners.add(n.id);part.ordered_=(part.ordered_??0)+1
  p.self=!part.stripOnly&&cfg.poly.learn===true&&!units.length&&first;if(p.self)p.fresh=away.map(rectOf)
  if(units.length){batch=nextNumber();codesOf(part,units,true);helps.set(batch,{part,area:true,wide:true,who:p.who,node:n,cells:new Map(),left:0,sent:ms(),batch,units:new Set(units),due:[]})}
  // Only test an idle strip owner. No change to ownership or to the
  // strip's wait list. The original owner is still the sole source.
  let test
  if(!batch&&first&&!own.length&&!twice_&&!p.filled_&&!differentWeather&&part.retry)
    test=testPiece(part,n,p)
  if(test){
    batch=nextNumber()
    const {e,code}=test
    const h={part,area:true,wide:true,who:p.who,node:n,cells:new Map(),left:0,sent:ms(),batch,units:new Set([code]),due:[],race:true,probe:true,retry:e}
    units.push(code);helps.set(batch,h);e.open=batch;retried_.sent++
  }else if(batch&&globalThis.periPilotTrial){const probe=extraCell(helps.get(batch),p);if(probe!==undefined)units.unshift(probe)}
  if(p.job.frameStamp&&batch){
    p.inlineProof=batch
    const h=helps.get(batch)
    if(h&&!h.probe&&!h.cellTrial)h.inlineSocket=n.sock
  }
  if(part.seq85){p.inline85=batch;p.repeat85=twice_}
  polygon.given+=away.length;p.served=away.length>0;p.count=own.length+away.length;for(let r=y0/CELL|0;r<Math.min(GH,Math.ceil(y1/CELL));r++)part.columns.fill(1,r*GW+x0/CELL,r*GW+x1/CELL);part.full=!part.columns.includes(0);if((part.full||onlyWaits(part))&&!part.restAll)setImmediate(calmly(()=>partRest(part,true)))
  // What others finished before this strip's order went out: it follows right behind the order.
  if(part.early)setImmediate(calmly(()=>{const all=!part.columns.includes(0),l=part.early??[];if(all)part.early=null;for(const e of l)if(p.away.has(e.code)){polygon.kept_=(polygon.kept_??0)+1;partLanded(e.h,e.code,e.packet,e.node,true)}}))
  if(first&&(!units.length||test)&&part.ids.has(n.id))part.noUnits=(part.noUnits??0)+1
  if(part.closed)setImmediate(calmly(()=>stripClose(p)))
  // A prior held order needs the same FIFO even when one player has a full team.
  if((once||n.sock.keptFor&&!n.sock.states)&&behind(p,own,away,batch,units))return
  if(cfg.poly.quiet&&away.length)hush(p)
  const list=note(p.batch,ASSIGN,0,words([ownerPatience(part),own.length,...own,away.length,...away,batch,units.length,...units]));load(n.sock,list);part.lastField=ms()
}
// One finished rectangle: every open strip that waits for it gets it whole, the machine takes the part inside its strip.
function lateReason(h,ms){
  const c=pullCounts
  if(h.race)c.lateRace++
  else if(h.alone)c.lateSolo++
  else c.lateOwner++
  if(h.part.outAt){c.lateDone++;c.lateDoneMs+=ms}
  else {c.lateOver++;c.lateOverMs+=ms}
}
// The operator's test pilot requests duplicate samples. A sample can never
// satisfy a strip, change its deadline, or enter the image or cost history.
function extraCell(h,view){
  const u=globalThis.periPilotTrial
  if(!u||h.who!==u.id||Date.now()>=u.until||h.again||h.race||!h.units.size||h.units.size>=8192)return
  const p=h.part,one=p.first,n=h.node,raw=view.packet
  if(!one||raw.length<772||raw.readUInt32LE(8)!==1||raw.readUInt32LE(24)!==1920||raw.readUInt32LE(28)!==1080)return
  let a=p.cellTrial
  if(!a){
    if(u.left<=0)return
    const s=polygon.seam??={frames:0,sent:0,got:0,pairs:0,exact:0,changed:0,glow:0,format:0,world:0,camera:0,invalid:0,peak:0,across:0,by:{},examples:[]}
    const tick=s.frames++,cx=6+(tick*17)%48,cy=27+(tick*19)%88
    let best=1e6,code=0x800000|cx|(cy<<6)
    // Prefer a cell that will be used in the real image.
    for(const c of p.rects.code){
      if(c&0x3c000)continue
      const x=c&63,y=(c>>6)&255
      if(x>=60||y>=135)continue
      const d=4*Math.abs(x-cx)+Math.abs(y-cy)
      if(d<best){best=d;code=c}
    }
    --u.left
    a=p.cellTrial={u,code,s,nodes:new Set()}
  }
  if(a.u!==u||a.nodes.has(n.id)||a.nodes.size>=24)return
  const s=a.s,code=a.code
  if(!raw.subarray(24,760).equals(one.packet.subarray(24,760))){++s.camera;return}
  if((n.realPrint??n.print)!==(one.node.realPrint??one.node.print)||world(n)!==one.world||n.syncing){++s.world;return}
  const duplicate=!h.units.has(code)
  if(duplicate){
    const x=(code&63)*32,y=((code>>6)&255)*8
    if(!h.alone&&x<view.x1&&x+32>view.x0&&y<view.y1&&y+8>view.y0)return
    for(const c of h.units){
      const [l,t,w,b]=rectOf(c)
      if(l<=x&&x<l+w&&t<=y&&y<t+b)return
    }
  }
  a.nodes.add(n.id)
  h.cellTrial={a,duplicate,bus:JSON.stringify(n.bus??null)}
  ++s.sent
  if(duplicate)return code
}
function compareCell(h,packet){
  const {a,bus,duplicate}=h.cellTrial,{s,code}=a,n=h.node.id
  h.cellTrial=null
  const bits=packet.readUInt32LE(8),half=!!(bits&HALF),len=half?384:768,data=packet.subarray(16)
  ++s.got
  if(bits&PACK){++s.format;return duplicate}
  if(glwRead(data,len,(code&63)*32,((code>>6)&255)*8,32,8)===false){++s.invalid;return duplicate}
  const pixels=data.subarray(0,len),glow=data.subarray(len)
  s.by[n]=(s.by[n]??0)+1
  const ref=a.ref
  if(!ref){
    a.ref={n,bus,half,pixels:Buffer.from(pixels),glow:Buffer.from(glow)}
    return duplicate
  }
  if(ref.half!==half){++s.format;return duplicate}
  ++s.pairs
  if(ref.bus!==bus)++s.across
  if(!ref.glow.equals(glow))++s.glow
  if(ref.pixels.equals(pixels)){++s.exact;return duplicate}
  ++s.changed
  let peak=0,count=0
  for(let i=0;i<len;i++){const d=Math.abs(ref.pixels[i]-pixels[i]);if(d){++count;peak=Math.max(peak,d)}}
  s.peak=Math.max(s.peak,peak)
  if(s.examples.length<8)s.examples.push([h.part.first.frame,ref.n,n,(code&63)*32,((code>>6)&255)*8,count,peak,+half,+(ref.bus!==bus)])
  return duplicate
}
function partLanded(h,code,packet,node,again=false){
  if(h.retry){if(!again)motionReply(h,code,packet,node);return}
  if(h.mine){if(!again)ownLanded(h,code,packet,node);return}
  if(!again&&(h.part?.first??h.p)?.job?.frameStamp)acceptedState(node)
  if(!again&&h.cellTrial?.a.code===code&&compareCell(h,packet))return
  if(!again&&!h.race&&!h.again&&!h.part.raced?.size&&(packet[11]&3)===3)return pieceQuick(h,code,packet,node)
  if(!again){if(!h.units.delete(code)){polygon.wrong++;return}if(guard.spots.size)guardCame(h,code);if(!h.part.full)(h.part.early??=[]).push({h,code,packet:Buffer.from(packet),node})}      // a strip of this picture is still to come: kept for it
  const us=packet.readUInt32LE(12),drawn=us/1e3,age=ms()-h.sent,data=packet.subarray(16),[x,y,w,rows]=rectOf(code),word=packet.readUInt32LE(8),half=word&HALF,pack=word&PACK,flags=(half|pack)>>>0,plain=half?3*w*rows/2:3*w*rows
  const light=pack?null:glwRead(data,plain,x,y,w,rows)
  const fits=pack?half&&data.length>0&&data.length<plain:light!==false,owners=partOwners(h.part,code);let used=false
  for(const p of owners){
    p.away.delete(code);p.lastFar=ms();const a=Math.max(x,p.x0),z=Math.min(x+w,p.x1),c=Math.max(y,p.y0),d=Math.min(y+rows,p.y1);p.by??=new Map();p.by.set((a|c<<16)>>>0,[Math.round(us*(z-a)*(d-c)/(w*rows)),node.id])
    if(p.node.sock.destroyed){sharing.late++;continue}
    if(!fits){polygon.wrong++;to(p,note(p.batch,BACK,node.id,words([code])));if(!p.away.size)speak(p);continue}
    used=true;stripReceived(p,h,p.lastFar,drawn);const s=p.node.sock;loadPiece(p,p.batch,node.id,(code|flags)>>>0,data);if(!p.away.size)lastPiece(s,p);sharing.passed++;if(half)polygon.half=(polygon.half??0)+1;if(pack){polygon.packed=(polygon.packed??0)+1;polygon.packedOf=(polygon.packedOf??0)+plain;polygon.packedBytes=(polygon.packedBytes??0)+data.length};sharing.bytes+=data.length;if(!p.away.size)speak(p)
  }
  if(used)cutLook(h.part)
  if(again){if(used)halfLook(h.part,true);return}
  if(fits&&(owners.length||!h.part.full||h.part.closed)){
    const pixels=light?packet.subarray(0,16+plain):packet
    filmPut(h.part,code,flags,pixels,16,0,h.part.view,false,light)
    lateKeep(h.part,code,flags,pixels)
  }
  if(owners.length)halfLook(h.part,true);if(!h.units.size)halfLook(h.part)
  if(h.overdueCopy){if(used)overdue_.won++;else{overdue_.lost++;overdue_.lostMs+=Math.round(drawn)}}
  if(h.race){if(used)polygon.raceWon=(polygon.raceWon??0)+1;else polygon.raceLostMs=Math.round((polygon.raceLostMs??0)+drawn)}else if(!used&&h.part.raced?.has(code))polygon.racedMs=Math.round((polygon.racedMs??0)+drawn)      // thread time drawn twice
  if(!owners.length){sharing.late++;lateReason(h,drawn)}
  const kind=used?sharing.used:sharing.spoilt;kind.n++;kind.drawnMs+=drawn;kind.ageMs+=age;if(!h.first){h.first85=h.sent+age;h.first=true;kind.first++;kind.wayMs+=Math.max(0,age-drawn)}
  h.used_=used;h.code_=code;gave(h.part,node.id,drawn);lateSeen(h,node,ms());h.sum_=(h.sum_??0)+drawn;h.cost_=(h.cost_??0)+(h.part.cost.get(code)??0);h.lastAt_=ms();const bare=bareTime(node,h.part,drawn,h.part.cost.get(code),age);if(!(code&0x3c000))dearSeen(h.who,code,bare,ms());partSeen(h,[x,y,w,rows],bare)
}
// The usual case of partLanded, word for word the same decisions: packed 4:2:0 piece, first copy, nobody races.
function pieceQuick(h,code,packet,node){
  const part=h.part;if(!h.units.delete(code)){polygon.wrong++;return}if(guard.spots.size)guardCame(h,code);if(!part.full)(part.early??=[]).push({h,code,packet:Buffer.from(packet),node})
  const us=packet.readUInt32LE(12),drawn=us/1e3,t=ms(),age=t-h.sent,n=packet.length-16,x=32*(code&63),y=8*(code>>6&255),w=32*((code>>14&3)+1),rows=Math.min(8*((code>>16&3)+1),1080-y),plain=1.5*w*rows,fits=n>0&&n<plain,list=part.wait?.get(code),who=node.id;let used=false,any=false;const last_=!h.units.size
  if(list)for(let k=0;k<list.length;k++){
    const p=list[k];if(open.get(p.batch)!==p||!p.away.delete(code))continue;any=true
    p.lastFar=t;const a=x>p.x0?x:p.x0,z=x+w<p.x1?x+w:p.x1,c=y>p.y0?y:p.y0,d=y+rows<p.y1?y+rows:p.y1;(p.by??=new Map()).set((a|c<<16)>>>0,[Math.round(us*(z-a)*(d-c)/(w*rows)),who])
    const s=p.node.sock;if(s.destroyed){sharing.late++;continue}
    if(!fits){polygon.wrong++;to(p,note(p.batch,BACK,who,words([code])));if(!p.away.size)speak(p);continue}
    used=true;stripReceived(p,h,t,us/1000);const m=roomOf(p,28+n),b=m.b;let i=m.n;i=b.writeUInt32LE(MAGIC,i);i=b.writeUInt32LE(p.batch,i);i=b.writeUInt32LE(0,i);i=b.writeUInt32LE(4+n,i);i=b.writeUInt32LE(WORD,i);i=b.writeUInt32LE((LANDED|who<<8)>>>0,i);i=b.writeUInt32LE((code|HALF|PACK)>>>0,i);packet.copy(b,i,16);m.n=i+n
    sharing.passed++;polygon.half=(polygon.half??0)+1;polygon.packed=(polygon.packed??0)+1;polygon.packedOf=(polygon.packedOf??0)+plain;polygon.packedBytes=(polygon.packedBytes??0)+n;sharing.bytes+=n
    if(!p.away.size){lastPiece(s,p);speak(p)}
  }
  if(used)cutLook(part)
  if(fits&&(any||!part.full||part.closed)){filmPut(part,code,(HALF|PACK)>>>0,packet,16);lateKeep(part,code,(HALF|PACK)>>>0,packet)}
  if(any)halfLook(part,true);if(last_)halfLook(part)
  if(!any){sharing.late++;lateReason(h,drawn)}
  const kind=used?sharing.used:sharing.spoilt;kind.n++;kind.drawnMs+=drawn;kind.ageMs+=age;if(!h.first){h.first85=h.sent+age;h.first=true;kind.first++;kind.wayMs+=Math.max(0,age-drawn)}
  gave(part,who,drawn);lateSeen(h,node,t);h.sum_=(h.sum_??0)+drawn;h.cost_=(h.cost_??0)+(part.cost.get(code)??0);h.lastAt_=t;h.used_=used;h.code_=code;station(h,[x,y,w,rows],drawn)
  const bare=bareTime(node,part,drawn,part.cost.get(code),age);if(!(code&0x3c000))dearSeen(h.who,code,bare,t)
  const q=views_.get(h.who),since=t-part.at,was=part.last.get(who);if(!(was>=since))part.last.set(who,Math.max(since,0))
  if(TILE_LOG){partSeenLog(h,since,drawn)}
  if(!q)return
  if(h.alone&&!h.wayDone){h.wayDone=true;node.partWay=(node.partWay??10)*.9+.1*Math.max(0,age-drawn)}
  if((h.part.leap??0)!==(q.leaps??0))return      // a late piece of the place before a jump says nothing about this one
  partHeat(q,[x,y,w,rows],bare,node)
}
// How much later than planned a machine's last piece came. Called for both kinds of piece, packed and plain.
function lateSeen(h,node,t){const due=h.part.due?.get(node.id);if(due>=0&&!h.race&&!h.again&&!h.units.size)node.partLate=Math.max(-60,Math.min(60,(node.partLate??0)+.2*(t-h.part.at-due)))}
const gave=(part,id,ms)=>{
  const w=part.work62??={sum:0,max:0}
  w.sum+=ms;if(ms>w.max)w.max=ms
  const g=part.gave??=new Map();g.set(id,(g.get(id)??0)+ms)
}      // thread-ms a machine drew for others in this picture
function partSeenLog(h,t,drawn){const n=h.node,w=h.part.work??=new Map(),e=w.get(n.id)??[Math.round(h.sent-h.part.at),Math.round(t),0,0,0,n.cores];e[2]=Math.round(t);e[3]+=drawn;e[4]++;w.set(n.id,e)}
// ---- cfg.poly.quiet: see partGive. s.raw is the socket's own write, for what may pass.
const raw=(s,b)=>{if(s.waits?.n){load(s,b);return unload(s)}return s.raw?s.raw(b):s.write(b)}
// ---- Finished pieces for one machine wait for each other, at most HOLD ms, and go out in ONE write. A strip can only be encoded with its last piece, so nothing
// waits that anybody needs: the last piece, a full box, any other message to the machine or the clock send all that waits, in the order it came.
const loads=new Set(),BOX=48e3,HOLD=3;let loadClock=null      // bytes, ms
const unloadNow=safe('unload',s=>unload(s))
function room(s,k){let w=s.waits;if(!w){wrap(s);w=s.waits={b:null,n:0,k:0}}if(w.n&&w.n+k>w.b.length)unload(s);if(!w.b)w.b=Buffer.allocUnsafeSlow(Math.max(BOX,k));w.k++;loads.add(s);loadClock??=setTimeout(()=>{loadClock=null;for(const x of [...loads])unloadNow(x)},HOLD);return w}
function load(s,b){const w=room(s,b.length);b.copy(w.b,w.n);w.n+=b.length}
// The last piece of a strip leaves nothing behind it: is its packet lost, only a clock of the sender notices (up to 200 ms and one way there and back). A small packet right after
// it shows the gap at once. An empty message about pieces: the machine reads it and does nothing (worker.cpp, landed without pixels). Any byte ends a machine's work for others:
// it goes only while the machine is still at this very strip, owes nobody a piece, and nothing was written to it since (then the gap shows anyway).
function lastPiece(s,p){unload(s);const n=s.wrote_;setTimeout(safe('lastPiece',()=>{
  if(s.destroyed||s.waits?.n||s.wrote_!==n||p.node.sock!==s||open.get(p.batch)!==p||p.later||!drawing(p)||p.node.partNow?.units?.size||p.node.partNext||p.node.help){polygon.lastSkipped=(polygon.lastSkipped??0)+1;return}
  polygon.lastSent=(polygon.lastSent??0)+1;s.raw?.(note(p.batch,LANDED,0,words([0])))}),1)}
function loadPiece(p,batch,who,name,data,light=null){
  const bytes=data.length+(light?.length??0)
  const w=roomOf(p,28+bytes),b=w.b;let n=w.n;b.writeUInt32LE(MAGIC,n);b.writeUInt32LE(batch,n+4);b.writeUInt32LE(0,n+8);b.writeUInt32LE(4+bytes,n+12);b.writeUInt32LE(WORD,n+16);b.writeUInt32LE((LANDED|who<<8)>>>0,n+20);b.writeUInt32LE(name,n+24)
  data.copy(b,n+28);if(light)light.copy(b,n+28+data.length);w.n=n+28+bytes
}
function unload(s){
  const w=s.waits;loads.delete(s);if(!w?.n)return true
  const b=w.b.subarray(0,w.n);polygon.bundles=(polygon.bundles??0)+1;polygon.bundled=(polygon.bundled??0)+w.k;w.b=null;w.n=w.k=0;return s.destroyed?false:s.raw(b)
}
// ---- World states for a machine that draws pieces for others: any byte on its connection would end that work. They wait, at most STAY ms, in the order they came.
const states_=polygon.states={held:0,bytes:0,groups:0,over:0,order:0,byClock:0,full:0,longest:0,waitMs:0,gone:0,behind:0,direct:0},STAY=250,FULL=262144      // over: the order was over; order: the next order takes them along; behind: an order that went out before a state (must stay 0)
const lent=s=>{const n=s.of;return !!n&&n.sock===s&&!n.jobs.size&&!s.destroyed&&!!(n.partNow||n.help?.batch)}
function holdState(s,a){
  const b=a[0];let l=s.later_;
  if(s.bodyLeft>0&&l?.length)s.bodyLeft-=b.length      // the rest of a message whose head waits here
  else{
    if(!Buffer.isBuffer(b)||b.length<24||b.readUInt32LE(0)!==MAGIC)return false
    if(b.readUInt32LE(8)){giveStates(s,'order');return false}      // an order
    if(b.readUInt32LE(16)===WORD)return false      // about pieces: at once, as ever
    if(!l?.length&&!lent(s)){if(s.of)states_.direct++;return false}
    s.bodyLeft=24+b.readUInt32LE(12)-b.length;states_.held++
  }
  if(!l)l=s.later_=[];if(!l.length){s.laterAt=ms();s.laterBytes=0;stay(s)}
  l.push(a);s.laterBytes+=b.length;states_.bytes+=b.length;if(s.laterBytes>(lent(s)?8*FULL:FULL)&&s.bodyLeft<=0)giveStates(s,'full');return true
}
// Keep the initial 600 ms grace. Only a progressing order can extend it.
// Only defer routine state traffic for an open, advancing owner request.
// A new order, byte limit or completion still drains the whole FIFO.
function finishCurrent(h,t){
  const part=h.part
  if(!part?.full||part.closed||part.outAt||part.fills||h.race||h.desk||h.solo||h.ended_||
     !(h.lastAt_>0&&t-h.lastAt_<=STAY)||t-h.sent+STAY>Math.min(2000,part.patience))return false
  for(const c of h.units){
    const l=part.wait?.get(c)
    if(l)for(const p of l)if(open.get(p.batch)===p&&p.part===part&&p.away?.has(c))return true
  }
  return false
}
// Extend a pending routine state FIFO only while the same picture still
// has a live outbound order and reachable, protected receivers.
// No new work, repeat, race or lease is created. The worker's original
// ASSIGN patience stays unchanged, including the inline work deadline.
function routine120(queue){
  let bytes=0
  for(const a of queue){
    if(!Array.isArray(a)||a.strip||a.order85)return false
    const b=a[0]
    if(!Buffer.isBuffer(b)||b.length<24||b.readUInt32LE(0)!==MAGIC||
       b.readUInt32LE(8)||b.readUInt32LE(16)!==0x31564c53||
       b.readUInt32LE(12)!==b.length-24||(bytes+=b.length)>8*FULL)return false
  }
  return true
}
function pieceWindow120(s,h,t,receiver=null){
  const n=s.of,part=h.part,one=part?.first
  if(!one||!h.alone||!part.full||part.closed||part.outAt||part.nobody||part.fills||part.pull||part.also?.length||
     h.race||h.desk||h.solo||h.probe||h.guards_||h.ended_||h.done85||h.cross85!=null||
     h.node!==n||n.partNow!==h||n.partNext||n.help||n.syncing||s.active85!==h||
     helps.get(h.batch)!==h||nodes.get(n.id)!==n||!n.shares||n.print!==one.node.print||
     !Number.isSafeInteger(part.frame)||part.frame!==one.frame||part.who!==h.who||
     part.pic!==one.pic||views_.get(part.who)?.part!==part||!pullSingle(one,t))return 0
  // Only fully buffered world commits may get additional time. No receipt
  // request, body fragment, dropped state or unknown format gets the extension.
  if(!lent(s)||!h.units?.size||s.keptFor||s.bodyLeft>0)return 0
  if(!s.later_?.length?!receiver:!routine120(s.later_))return 0
  const startup=h.passedAt==null
  if(startup&&(receiver||h.lastAt_!=null||h.first85!=null))return 0
  const evidence=startup?h.sent:h.passedAt
  if(!(t>=evidence&&evidence>=h.sent))return 0
  const age=startup?1500:Math.max(STAY,1.5*Math.min(800,part.longestHelp||0))
  const wire=20+2*Math.min(60,Math.max(0,n.partWay??10))
  let end=Math.min(h.sent+4000,part.at+4000,evidence+age)
  if(s.later_?.length)end=Math.min(end,s.laterAt+4000)
  if(!(end>=t+1))return 0
  // Require all still-owed cells to have a live protected receiver. If an
  // owner is released, it can start a local redraw before its nominal limit.
  let needs=receiver==null
  for(const c of h.units){
    const l=part.wait?.get(c)
    if(!l||part.raced?.has(c)||part.guarded?.has(c))return 0
    let wanted=false
    for(const p of l){
      if(open.get(p.batch)!==p||!p.away?.has(c))continue
      const m=p.node,b=m.sock
      if(p.part!==part||p.frame!==part.frame||p.pic!==part.pic||p.who!==part.who||
         p.fields!==one.fields||p.world!==one.world||p.past||p.other||p.filled_||p.later||p.repeat85||
         !p.job||m.jobs.size!==1||m.jobs.get(p.batch)!==p.job||
         nodes.get(m.id)!==m||m.syncing||b.destroyed||b.keptFor!==p||b.states||b.marking||
         !b.kept||!routine120(b.kept))return 0
      if(p===receiver)needs=true
      end=Math.min(end,p.at+4000-wire)
      wanted=true
    }
    if(!wanted)return 0
  }
  return needs&&end>=t+1?Math.min(STAY,Math.floor(end-t)):0
}
function stay(s,delay=STAY,extra=false){
  s.laterClock=setTimeout(safe('states',()=>{
    const h=lent(s)&&s.of.partNow
    if(h&&h.units?.size&&!h.ended_){
      if(!extra&&(ms()-h.sent-(h.solo?SOLOMOST-600:0)<600||finishCurrent(h,ms()))){
        states_.stayed=(states_.stayed??0)+1;stay(s);return
      }
      let next=0
      try{next=pieceWindow120(s,h,ms())}catch{}
      if(next){states_.stayed=(states_.stayed??0)+1;stay(s,next,true);return}
    }
    giveStates(s,'byClock')
  }),delay)
}
// polygon.brokeIn: messages written to a machine while an order was at work there, so that they ended it: how many of which kind, and the pieces it still owed. The order's own bytes and what goes out right before it are not counted.
const crossed_=polygon.brokeIn={}
// Drawing lost in orders that were ended: with work for all threads what they had in all, less the finished pieces; else the pieces left since the last one came.
const ended_=polygon.ended={n:0,pieces:0,ms:0,byOrder:0,byState:0,rest:0,open:0,openPieces:0,closed:0,closedPieces:0,afterMs:0,after:{}}      // open: ended before its picture had closed; closed: after it, afterMs from the closing to the end, after: the same in steps of ms {n, pieces, ms lost}
const stepOf=l=>l<5?'5':l<25?'25':l<100?'100':l<300?'300':'more'
function endedNow(h,why){
  if(!h?.units?.size||h.counted_||h.desk)return;h.counted_=true;const t=ms(),c=h.node.cores||1,from=h.sent+(h.node.partWay??10),u=h.units.size
  if(h.kind85!=null)clock85.other[why==='byOrder'?15:16]++
  const lost=u>=c?Math.max(0,c*(t-from)-(h.sum_??0)):u*Math.max(0,t-Math.max(from,h.lastAt_??0));ended_.n++;ended_.pieces+=u;ended_.ms+=lost;ended_[why]+=lost;if(h.part.still)ended_.rest+=lost
  if(!h.part.closed){ended_.open++;ended_.openPieces+=u;return}
  const l=t-h.part.closed,B=ended_.after[stepOf(l)]??={n:0,pieces:0,ms:0};ended_.closed++;ended_.closedPieces+=u;ended_.afterMs+=l;B.n++;B.pieces+=u;B.ms+=lost
}
function crossed(s,b){
  s.wrote_=(s.wrote_??0)+1      // every write to a wrapped connection passes here
  if(s.active85&&!s.passing&&!s.release85)break85(s.active85,!Buffer.isBuffer(b)||b.length<24||b.readUInt32LE(0)!==MAGIC?8:b.readUInt32LE(8)?6:b.readUInt32LE(16)===WORD?7:5)
  const h=s.of?.partNow;if(s.passing||!h||h.ended_||!h.units?.size||s.of.sock!==s)return
  endedNow(h,'byState')
  h.ended_=true      // the first one ends it; what follows ends nothing more
  const k=(!Buffer.isBuffer(b)||b.length<24||b.readUInt32LE(0)!==MAGIC?'rest of a message':b.readUInt32LE(8)?'order':b.readUInt32LE(16)===WORD?'note'+(b.readUInt32LE(20)&255):'state'+b.readUInt32LE(16))+(h.part?.closed?', closed':'')+(h.race?', race':'')
  const C=crossed_[k]??={n:0,owed:0};C.n++;C.owed+=h.units.size
}
function giveStates(s,why){
  const l=s.later_;if(!l?.length)return;s.later_=null;s.bodyLeft=0;clearTimeout(s.laterClock);const t=ms()-s.laterAt;states_.groups++;states_[why]++;states_.waitMs+=t;states_.longest=Math.max(states_.longest,Math.round(t))
  if(s.destroyed){states_.gone++;return}
  if(s.active85)break85(s.active85,why==='byClock'?1:why==='full'?2:why==='order'?3:4)
  s.cork();for(const a of l)s.raw(...a);s.uncork()
}
const statesOver=n=>{const s=n.sock;if(s.later_?.length&&!lent(s))giveStates(s,s.destroyed?'gone':'over')}
function wrap(s){
  if(s.raw)return
  s.flushProof=()=>{
    giveStates(s,'order')
    if(s.keptFor&&s.states)out(s)
  }
  const w=s.write;s.raw=(...a)=>{crossed(s,a[0]);return w.apply(s,a)};s.kept=[];s.keptFor=null
  s.write=function(...a){if(!s.keptFor){if(holdState(s,a))return true;if(s.waits?.n)unload(s);crossed(s,a[0]);return w.apply(s,a)}s.kept.push(a);if(s.keptFor.hushed!==true){s.keptFor.hushed=true;sharing.hushedFields=(sharing.hushedFields??0)+1}sharing.hushed=(sharing.hushed??0)+1;return true}
}
function out(s){
  if(s.waits?.n)unload(s);closeUp(s);const l=s.kept.splice(0);if(!l.length||s.destroyed)return
  s.cork();for(let i=0;i<l.length;i++){if(!l[i].strip){
    const a=l[i]
    if(a.order85){
      write85(s,a.order85===true?null:a.order85.deref());s.release85=true
      try{s.raw(...a)}finally{s.release85=false}
    }else s.raw(...a)
  }else if(starts(l[i].strip)){s.kept.unshift(...l.slice(i+1));break}}s.uncork()
}
// ---- Several strips on one machine (fewer machines than strips, team-limits.mjs). It reads nothing beyond the next order: with that behind it, the strip in work would never get its missing pieces, and pieces
// that come before their own strip's order are lost. So the order of the second strip waits here until the first has all it waits for, and the second one's pieces wait for its order. Nobody waits in a circle: a machine
// gets all it has to draw for others with its first strip.
function behind(p,own,away,batch,units){
  const s=p.node.sock;let b=null;for(const x of open.values())if(x!==p&&x.node===p.node&&(x.away?.size||x.later))b=x
  if(!b)return false
  wrap(s);closeUp(s);if(!s.keptFor||s.states)keep(s,s.kept.find(a=>a.strip)?.strip??b,false)
  p.later=[];s.kept.push([note(p.batch,ASSIGN,0,words([ownerPatience(p.part),own.length,...own,away.length,...away,batch,units.length,...units]))]);p.part.lastField=ms()
  s.marking=p;process.nextTick(()=>{if(s.marking===p)closeUp(s)});polygon.lined=(polygon.lined??0)+1;return true      // its own order is written right after this, in the same turn
}
function closeUp(s){const p=s.marking;if(p){s.marking=null;s.kept.push({strip:p});if(!s.keptFor)out(s)}}
/** Its order is out: now its pieces. true = it waits for more, the next order stays here. */
function starts(p){const s=p.node.sock,l=p.later??[];p.later=null;for(const b of l)raw(s,b);if(p.part?.netted)stripNet(p);else if(p.part?.closed)stripClose(p);if(open.get(p.batch)!==p||!p.away?.size)return false;keep(s,p,false);return true}
const to=(p,b)=>p.later?p.later.push(b):raw(p.node.sock,b),roomOf=(p,k)=>{if(!p.later)return room(p.node.sock,k);const b=Buffer.allocUnsafeSlow(k);p.later.push(b);return {b,n:0}}
// An owner drains on its normal deadline unless at least one matching
// helper is actively delivering. Never extend ordinary state-only holds.
function waitForPieces120(s,p,t){
  if(!p.part||!p.away?.size||s.states||s.destroyed||p.node.sock!==s||
     s.keptFor!==p||open.get(p.batch)!==p||!(p.at+4000>=t+1))return 0
  let next=0
  for(const h of helps.values()){
    if(h.part!==p.part||!h.alone||h.passedAt==null)continue
    next=Math.max(next,pieceWindow120(h.node.sock,h,t,p))
    if(next===STAY)break
  }
  return next
}
function keep(s,p,states){
  s.keptFor=p;s.states=states;clearTimeout(s.keptTimer)
  const release=safe('kept',()=>{
    if(!states&&s.keptFor!==p)return
    let extra=0
    if(!states)try{extra=waitForPieces120(s,p,ms())}catch{}
    if(extra){s.keptTimer=setTimeout(release,extra);return}
    s.keptFor=null;out(s)
  })
  s.keptTimer=setTimeout(release,company()&&p.part?Math.max(1000,p.part.patience+100):1000)
}
// Partition: everything waits, orders too, until the last piece of others is out.
function hush(p){const s=p.node.sock;wrap(s);process.nextTick(()=>{if(open.get(p.batch)===p&&p.away?.size&&!s.destroyed&&(!s.keptFor||s.states))keep(s,p,false)})}      // the field's own order is written right after this one, in the same turn
// Today's layout: state messages wait until the answer is here.
function hushStates(p){const s=p.node.sock;wrap(s);process.nextTick(()=>{if(open.get(p.batch)===p&&!s.destroyed&&!s.keptFor)keep(s,p,true)})}
function speak(p){
  const s=p.node.sock;if(s.keptFor!==p)return
  if(s.states)for(const x of open.values())if(x!==p&&x.node===p.node){s.keptFor=x;return}      // the next field is already at the machine: what waits came after its order
  clearTimeout(s.keptTimer);s.keptFor=null;out(s)
}
// ---- A helper that stands still. When it owes the end of an order and nothing at all has come from it for SILENT ms, its connection is closed, as pool.mjs does for a silent strip: the close event
// gives its pieces back (gone), frees all that waits for it, and the machine may come in anew. A slow one answers now and then and stays. Without an open order no clock runs.
const SILENT=15000
function silent(n){
  n.silentClock=null;if(n.sock.destroyed)return
  let at=Infinity;for(const h of helps.values())if(h.node===n&&(h.alone||n.help===h)&&h.sent<at)at=h.sent
  if(at===Infinity)return
  const left=Math.max(at,n.heard??0)+SILENT-ms();if(left>0){n.silentClock=setTimeout(calmly(()=>silent(n)),left+1);return}
  polygon.silent=(polygon.silent??0)+1;console.log('Silent helper',n.id);n.sock.destroy()
}
// Every order for pieces until its own end line: then the machine draws nothing of it any more, whatever was called off, closed or given back here meanwhile. It works through its orders one by one, so an end line ends the earlier ones too.
function orderEnded(n,id){const l=n.pieceOrders;if(!l?.size)return;if(l.has(id))for(const x of l){l.delete(x);if(x===id)break}}
export function passOrder(s,o,n=null){
  if(n){
    const id=o.readUInt32LE(4),h=helps.get(id),source=h?.part?.first??h?.p
    const wire=preparePiece(n,source,o)
    if(!wire){
      // Never send an obsolete helper order. Give its pieces back on
      // the same path as an interrupted job, after the current dispatch.
      setImmediate(calmly(()=>{if(h&&helps.get(id)===h)releaseHelper(n,id,true)}))
      return false
    }
    o=wire
    ;(n.pieceOrders??=new Set()).add(id)
  }
  s.passing=true
  try{return passOn(s,o,n)}finally{s.passing=false}
}
function passOn(s,o,n){
  if(n)n.silentClock??=setTimeout(calmly(()=>silent(n)),SILENT+1)
  if(n&&s.of!==n){wrap(s);s.of=n}      // n: an order to draw pieces for others
  giveStates(s,'order');return passNow(s,o,n)
}
function passNow(s,o,n=null){
  const p=plan85(s,o,n)
  if(s.keptFor&&!s.states)return hold85(s,o,p);if(s.keptFor){
  // A state hold defers states only. After draining them the camera order
  // must precede its LANDED/BACK messages. starts() may arm a piece hold.
  out(s);if(s.keptFor&&!s.states)return hold85(s,o,p)
}
  if(!s.destroyed)write85(s,p)
  return raw(s,o)
}
const nextNumber=()=>number=number>=0x7ffffff0?0x70000000:number+1
// The machines without a strip of this picture, once all its strips are out.
// A machine that had a strip a moment ago most likely gets one now: its units wait for that order (60 ms at most), an order in between would be broken off by it.
const free_=polygon.free={plans:0,strips:0,own:0,missed:0,twice:0,noRoom:0,two:0}      // pictures without places for the strip machines; their strips; places those still drew; filled at a closing; of them asked twice; no machine had room; nobody had them, asked from two
// Each of these places is with one machine of the layout already, there among the first (q.cutOld). Here a second one gets it as well, before its own places, as far as that makes the picture no longer.
function secondPick(part,missed,seat,speed,owners){
  const v_=moved(views_.get(part.who)?.viewCam,part.first.cam),first=v_&&v_[0]<.002&&v_[1]<1e-4?0:1          // at rest every missed place may have one: there only time nobody needs is spent on it, and old places stand out
  const age=new Map(),R=part.rects,want=[],load=seat.map(n=>part.due.get(n.id)??0),top=[...load].sort((a,b)=>a-b)[load.length>>1]
  for(const [c,a] of missed){const x=c&63,y=c>>6&255;for(let r=0;r<=(c>>16&3);r++)for(let u=0;u<=(c>>14&3);u++){const k=(y+r)*CX+x+u;age.set(k,Math.max(a,age.get(k)??0))}}
  for(let i=0;i<R.n;i++){if(!(part.unit[i]>0))continue;const c=R.code[i],x=c&63,y=c>>6&255;let a=0;for(let r=0;r<=(c>>16&3);r++)for(let u=0;u<=(c>>14&3);u++)a=Math.max(a,age.get((y+r)*CX+x+u)??0);if(a>first)want.push([c,a,part.unit[i]])}
  free_.missed+=want.length;want.sort((a,b)=>b[1]-a[1]||(part.cost.get(b[0])??0)-(part.cost.get(a[0])??0));part.second=new Map()
  for(const [c,,id] of want){
    const w=part.cost.get(c)??0;let best=-1,end=top;for(let k=0;k<seat.length;k++){const n=seat[k];if(n.id===id||owners.has(n.id)||(n.partPace??1)<.5||(n.partBroke??0)>.5)continue;const e=Math.max(load[k]+w/speed[k],w*n.cores/speed[k]);if(e<end){end=e;best=k}}
    if(best<0){free_.noRoom++;continue}
    load[best]=end;const m=seat[best].id,l=part.second.get(m);if(l)l.push(c);else part.second.set(m,[c]);free_.twice++
  }
  for(let k=0;k<seat.length;k++)if(part.second.has(seat[k].id))part.due.set(seat[k].id,load[k])
}
function askTwo(part,codes){
  const l=freeFor(part,ms());free_.two+=codes.length;if(!l.length)return      // nobody free: the closing fills them, the next picture asks first
  const half=l.length>>1;spread(part,codes,l.slice(half),{again:true});if(half)spread(part,codes,l.slice(0,half),{again:true})
}
function piecesByWorker(part,id){
  let lists=part.workerUnits
  if(!lists){
    part.workerUnits=lists=new Map()
    const ids=part.unit
    for(let i=0;i<ids.length;i++){
      const to=ids[i],l=lists.get(to)
      if(l)l.push(i);else lists.set(to,[i])
    }
  }
  return lists.get(id)?.slice()??[]
}
// The solver's list is already dense. Compare costs directly by position,
// then turn each position into the wire code once. Equal costs keep their input order.
// A returned or dropped order uses the original order, before cost sorting.
function codesOf(part,indices,sort){
  const R=part.rects,z=R.code,v=R.c,due=part.due1
  if(sort&&indices.length>1){
    if(due?.size)indices.sort((a,b)=>(due.has(z[b])-due.has(z[a]))||v[b]-v[a])
    else indices.sort((a,b)=>v[b]-v[a])
  }
  for(let i=0;i<indices.length;i++)indices[i]=z[indices[i]]
  return indices
}
// Every strip's order is out but those that wait for their old one: they do not hold up the closing (half of the machines plus GRACE).
function onlyWaits(part){
  const l=part.first?.waits;if(!l?.length)return false
  const c=part.columns.slice();for(const g of l)for(let r=Math.floor(g.y0/CELL);r<Math.min(GH,Math.ceil(g.y1/CELL));r++)c.fill(1,r*GW+Math.floor(g.x0/CELL),r*GW+Math.min(GW,Math.ceil(g.x1/CELL)))
  if(c.includes(0))return false
  joined_.closing=(joined_.closing??0)+1;return true
}
function partRest(part,all=false){if(all){if(part.restAll)return;part.restAll=true;setImmediate(calmly(()=>halfLook(part)));if(part.full&&ms()-part.at<55)later.early++}
  if(part.pull&&startPull(part))return
  if(!all&&[...part.expect].some(id=>part.ids.has(id)&&!part.owners.has(id)))setTimeout(calmly(()=>partRest(part,true)),60)
  const lost=[],blocked=[]
  for(const id of part.ids)if(!part.owners.has(id)&&part.expect.has(id)===all){
    const n=nodes?.get(id),l=piecesByWorker(part,id);if(!l.length)continue
    if(!n||n.sock.destroyed){lost.push([part,codesOf(part,l,false)]);continue}
    const old=n.partNext;if(old&&(old.part.who!==part.who||old.part.no>part.no)){polygon.taken=(polygon.taken??0)+l.length;lost.push([part,codesOf(part,l,false)]);continue}
    n.partNext={part,units:[...part.second?.get(id)??[],...codesOf(part,l,true)]}
    if(old&&!old.race&&old.part!==part){later.overwritten+=old.units.length;lost.push([old.part,old.units])}      // an order of the picture before still waited here: its pieces were forgotten and the strips waited their whole patience for them
    partSend(n);if(n.partNext)blocked.push(n)
  }
  if(blocked.length)partMove(part,blocked)
  for(const [k,l] of lost)partAgain(k,l)
}
// Another player's order already waits for this machine: these pieces go back to the strips at once.
function partBack(part,units){polygon.taken=(polygon.taken??0)+units.length;partAgain(part,units)}
// A machine still busy with the picture before gets its order as soon as it is through: any order in between would end what it draws.
const partEnded=part=>part.closed||part.full&&part.outAt&&![...open.values()].some(p=>p.part===part)||part.fills&&part.half!=null&&ms()-part.at>=part.half+GRACE
function partSend(n){
  const x=n.partNext;if(!x)return
  if(!x.heap&&partEnded(x.part)){
    n.partNext=null
    hand85(x.part,14,x.units.length)
    if(!x.race&&x.part.closed)partAgain(x.part,x.units,n)
    return
  }
  if(n.help||n.jobs.size||n.partNow&&!n.partNow.race&&!n.partNow.again||n.syncing||n.sock.destroyed)return
  if(!x.guards&&guard.spots.size){const g=guardSplit(x.part,x.units);if(g){
    const mine=new Set();if(x.race)for(const c of g.held)x.part.raced?.delete(c);else{if(!x.again)for(const c of g.held){const e=x.part.guardTo?.get(c);if(e?.id===n.id&&!e.gone)mine.add(e)}guardHold(x.part,g.held)}
    x.units=g.clean;if(mine.size){x.guards=[];for(const e of mine){e.gone=true;x.guards.push(e.group);x.units=[...e.group[0]].filter(c=>g.held.includes(c)).concat(x.units)}}
    if(!x.units.length){hand85(x.part,13,1);n.partNext=null;return}}}
  n.partNext=null;const one=x.part.first,since=ms()-(x.part.lastField??x.part.at);if(x.mine&&!liveTarget(x.mine,x.part))return
  if(!x.heap&&!x.mine&&since>x.part.patience){polygon.thrown=(polygon.thrown??0)+1;polygon.stale=(polygon.stale??0)+x.units.length;hand85(x.part,10,x.units.length);return}      // counted from the last strip's order: the strips wait that long from THEIR start, not from the plan
  // passOrder flushes held states before the order. Recheck the picture snapshot.
  const stale=nodes.get(n.id)!==n||!n.shares||n.print!==one.node.print||!fits_(n,x.part)
  if(stale||!mayDraw(x.part.who,n)||!may(n,ms())||here(x.part.who)===false){
    if(stale)sharing.world++
    hand85(x.part,stale?11:12,x.units.length)
    polygon.refused+=x.units.length
    if(!x.race&&!x.again){const L=lagOf(n);if(stale)L.refused++;else L.refusedOther++;L.pieces+=x.units.length}
    if(x.race){for(const c of x.units)x.part.raced?.delete(c)}
    else partAgain(x.part,x.units,n)
    return
  }
  n.oldAt_=!!n.partNow;n.worldAt_=!!n.sock.later_?.length;const oldOut=n.partNow?ms()-n.partNow.sent:0,was_=n.partNow?(n.partNow.race?'race':'older'):null,wasLeft_=n.partNow?.units?.size??0
  if(!n.sock.told_){n.sock.told_=true;n.sock.prependListener('data',()=>{n.blockAt=ms()})}
  if(ms()-x.part.at>x.part.patience)polygon.late_=(polygon.late_??0)+1
  const batch=nextNumber(),l=x.units.slice(0,8192)
  const h={part:x.part,area:true,wide:true,who:x.part.who,node:n,cells:new Map(),left:0,sent:ms(),batch,units:new Set(l),due:[],alone:true,race:!!x.race,overdueCopy:!!x.over,again:!!x.again,mine:x.mine};endedNow(n.partNow,'byOrder');helps.set(batch,h);n.partNow=h;sharing.lists++;sharing.handed+=l.length
  const probe=globalThis.periPilotTrial&&!h.mine?extraCell(h,one):undefined
  const wire=probe===undefined?l:[probe,...l]
  const o=Buffer.concat([one.packet,words([wire.length]),words(wire)]);o.writeUInt32LE(batch,4);o.writeUInt32LE(105,16);o.writeUInt32LE(0,764);o.writeUInt32LE((1920<<12|1080)>>>0,768)
  h.size_=l.length;h.was_=was_;h.wasLeft_=wasLeft_;if(x.guards){h.guards_=x.guards;for(const [,l] of x.guards)guard.tryOn(l,n,ms())}
  if(!h.race&&!h.again){const L=lagOf(n);L.n++;if(n.oldAt_){h.old_=true;L.old++;L.oldMs+=oldOut}if(n.worldAt_){h.world_=true;L.world++}}
  passOrder(n.sock,o,n)
}
// ---- Pieces that would come late go to machines that are free now. Free: draws nothing, nothing waits for it, the same drawing program and state of the world as the picture, may draw for this player.
// A strip holder of this picture whose order is still to come is not free. All orders made here give way at once to the next picture (partSend), whoever plays.
function freeFor(part,t,not=null,own=false){
  const one=part.first,l=[];if((!own&&t-part.at>part.patience)||partEnded(part)||here(part.who)===false)return l
  for(const n of nodes.values())if(n!==not&&!n.partNow&&!n.partNext&&!n.jobs.size&&!n.help&&!n.syncing&&!n.sock.destroyed&&n.shares&&n.print===one.node.print&&!(part.apart&&part.expect.has(n.id))&&!(t-part.at<60&&part.expect.has(n.id)&&!part.owners.has(n.id))&&may(n,t)&&mayDraw(part.who,n)&&fits_(n,part))l.push(n)
  return l
}
// Every piece to the machine that would be through with it first; "most" (ms) is the longest any of them may take, what does not fit is returned.
function spread(part,codes,free,kind,most=Infinity){
  if(!free.length)return codes
  const slots=free.map(n=>({n,way:Math.min(60,n.partWay??10),v:n.cores*(n.partPace??1),w:0,units:[]})),rest=[]
  for(const c of codes){const k=part.cost.get(c)??0;let best=null,end=Infinity;for(const a of slots){const e=a.way+(a.w+k)/a.v;if(e<end){end=e;best=a}}if(end>most&&best.units.length||end>most*1.5){rest.push(c);continue}best.w+=k;best.units.push(c)}
  for(const a of slots)if(a.units.length){a.n.partNext={part,units:a.units,...kind};partSend(a.n)}
  return rest
}
polygon.guard=guard.counts
const later=polygon.later={smooth:0,still:0,stillOld:0,stillOldest:0,almost:0,drift:0,stillWait:0,stillBack:0,otherView:0,first:0,firstMs:0,firstMost:0,never:0,half:0,halfMs:0,closed:0,cut:0,out:0,tailMs:0,tailMost:0,tailOver:0,filled:0,same:0,moved_:0,near:0,turned:0,turnMs:0,turnSkipped:0,turnMissed:0,nothing:0,joined:0,here:0,net:0,netPieces:0,netNear:0,twice:0,oldest:0,oldestNow:0,area:0,lateMachines:0,jumps:0,copied:0,rounds:0,again:0,againTo:0,backStill:0,left:0,overwritten:0,nobody:0,early:0,moved:0,movedFrom:0,taken:0}
// ---- Never wait for the slowest: GRACE ms after half of a picture's machines or pieces are there, every strip gets what it still misses from the pictures before, and goes out.
const GRACE=25,NET=150,FILMN=3,FILMROOM=7e6,PIECES=9000,CX=60,CY=135      // pictures kept, bytes and pieces of one, cells of 32 x 8
function filmFor(q,part,cam){
  const l=q.films??=[],m=moved(q.filmCam,cam),way=m&&q.filmCam[0].map((v,i)=>cam[0][i]-v);q.filmCam=cam
  // Every kept piece belongs to a place with a number. A step of more than 50 m that is 30 times the usual one (any such step after standing), or a turn of more than 90 degrees at once: a new number. Whoever turns on the spot stays at the same place: old content is then shifted for a picture, which is wanted rather than waiting.
  // Nothing of another number is ever taken in, late answers included. Used is only the place before a jump (part.from), for what is still missing in the first picture there and once more in the second; never kept as content of the new place.
  // A flight that begins from standing: the second long step of about the same length is speed, not another jump.
  if(m){const far=m[0]>50&&m[0]>30*(q.filmStep??0),before=q.filmWay,speed=far&&q.filmLast>.5*m[0]&&q.filmLast<2*m[0]&&way.reduce((a,v,i)=>a+v*before[i],0)*1e12>.7*m[0]*q.filmLast;q.filmLast=far?m[0]:0;q.filmWay=way;if(m[1]>1.415||far&&!speed){q.filmPlace=(q.filmPlace??0)+1;later.jumps++}else q.filmStep=m[0]<.01?0:speed||q.filmStep===undefined?m[0]:.8*q.filmStep+.2*m[0]}
  {const v=moved(q.viewCam,cam);part.still=!!v&&v[0]<.002&&v[1]<1e-4&&(!v[1]||viewShift(viewMatrix(cam,q.viewCam))<.5);if(part.still){later.still++;later.drift=Math.max(later.drift,v[0])}else{if(v&&v[0]<.03&&v[1]<1e-3)later.almost++;q.viewNo=(q.viewNo??0)+1;q.viewCam=cam}part.view=q.viewNo}
  {const m=q.viewCams??=new Map();if(!m.has(part.view))m.set(part.view,cam);while(m.size>300)m.delete(m.keys().next().value);part.viewCams=m;part.cam=cam}
  // The first picture of a changed choice must not borrow from the old crew.
  // Advancing the place also rejects late bytes that would repopulate its history.
  const choice=teamChoice(part.who)
  if(choice!==(q.filmChoice??0)){
    q.filmChoice=choice;q.filmPlace=(q.filmPlace??0)+1
    q.cutOrders?.clear();part.near=false;q.filmFrom=q.filmPlace
  }
  part.from=q.filmFrom??0;part.place=q.filmPlace??0;part.no=q.filmNo=(q.filmNo??0)+1
  const f=l.length>=FILMN?l.pop():{b:Buffer.allocUnsafeSlow(FILMROOM),code:new Uint32Array(PIECES),at:new Uint32Array(PIECES+1),form:new Uint32Array(PIECES),age:new Uint8Array(PIECES),view:new Uint32Array(PIECES),n:0,used:0,map:null,grid:null}
  f.n=f.used=0;f.glow=null;f.open_=f.tone_=null;f.place=part.place;f.no=part.no;f.map=f.grid=null;l.unshift(f);f.part=part;f.owner=q;part.film=f;part.films=l
  // Something to fill with is there: the machines' own patience only counts if the gateway stops; it closes the picture itself then, even if half never comes.
  // The owner renders anything that does not arrive before its patience expires.
  // Leave the normal helper race, BACK and same-picture rescue paths active.
  part.fills=false
}
// Newest first: every piece that still has a cell of a left-out strip nothing newer covers. Written oldest first, so the newest is found first. Pieces of mixed or neighbouring content (view 0) only where nothing else is known.
function carry(part,l){
  const from=performance.now(),young=part.film.young=new Uint8Array(CX*CY).fill(255)      // the smallest age stored for each cell
  const G=part.first.gaps,want=new Uint8Array(CX*CY),plain=new Uint8Array(CX*CY),any=new Uint8Array(CX*CY),all=[],take=[]
  for(const g of G)for(let r=g.y0>>3;r<Math.min(CY,Math.ceil(g.y1/8));r++)want.fill(1,r*CX+(g.x0>>5),r*CX+Math.min(CX,Math.ceil(g.x1/32)))
  for(const f of l)if(f!==part.film&&f.n&&f.place===part.place)for(let i=0;i<f.n;i++){
    const c=f.code[i],x=c&63,y=c>>6&255,w=(c>>14&3)+1,h=(c>>16&3)+1;let hit=false
    for(let r=y;!hit&&r<y+h&&r<CY;r++)for(let u=x;u<x+w&&u<CX;u++)if(want[r*CX+u]){hit=true;break}
    if(hit)all.push([f.age[i]+Math.max(1,part.no-f.no)+(f.view[i]?0:1000),-i,f,i])
  }
  all.sort((a,b)=>a[0]-b[0]||b[2].no-a[2].no||a[1]-b[1])
  for(const e of all){
    const [,,f,i]=e,c=f.code[i],x=c&63,y=c>>6&255,w=(c>>14&3)+1,h=(c>>16&3)+1,half=f.form[i]===HALF;let use=false
    for(let r=y;r<y+h&&r<CY;r++)for(let u=x;u<x+w&&u<CX;u++){const k=r*CX+u;if(want[k]&&!(half?plain:any)[k])use=true}
    if(!use)continue
    for(let r=y;r<y+h&&r<CY;r++)for(let u=x;u<x+w&&u<CX;u++){const k=r*CX+u;any[k]=1;if(half)plain[k]=1}
    take.push(e)
  }
  for(let k=take.length-1;k>=0;k--){const [age,,f,i]=take[k];filmPut(part,f.code[i],f.form[i],f.b.subarray(f.at[i],f.at[i+1]),0,Math.min(250,age%1000),f.view[i],true);if(f.view[i])aged(young,f.code[i],Math.min(250,age%1000))}
  const took=performance.now()-from;later.carried=(later.carried??0)+take.length;later.carries=(later.carries??0)+1;later.carryMs=(later.carryMs??0)+took;later.carryMost=Math.max(later.carryMost??0,took)
}
function aged(young,c,age){const x=c&63,y=c>>6&255,w=(c>>14&3)+1,h=(c>>16&3)+1;for(let r=y;r<y+h&&r<CY;r++)for(let u=x;u<x+w&&u<CX;u++)if(young[r*CX+u]>age)young[r*CX+u]=age}
function younger(young,c,age){const x=c&63,y=c>>6&255,w=(c>>14&3)+1,h=(c>>16&3)+1;for(let r=y;r<y+h&&r<CY;r++)for(let u=x;u<x+w&&u<CX;u++)if(young[r*CX+u]<age)return true;return false}
// Only pieces really drawn, never fills. A late strip's piece lands in the store of its own picture; newer pictures that left this strip out get it too, unless they know something younger for any of its cells.
function filmPut(part,code,form,b,from,age=0,view=part.view,alone=false,light=null){
  if(form&PACK)packSeen=true
  if(!alone&&!age&&view&&part.films&&part.film?.part===part)for(const f of part.films){
    if(f===part.film)break
    const g=f.part?.idle?.none;if(!g||f.place!==part.film.place)continue
    const [x,y,w,h]=rectOf(code);let ok=true
    for(let r=y/CELL|0;ok&&r<Math.min(GH,Math.ceil((y+h)/CELL));r++)for(let u=x/CELL|0;u<Math.min(GW,Math.ceil((x+w)/CELL));u++)if(!g[r*GW+u]){ok=false;break}
    if(!ok||!f.young)continue
    const old=Math.min(250,age+f.no-part.film.no);if(younger(f.young,code,old)){later.carriedOld=(later.carriedOld??0)+1;continue}
    filmPut(f.part,code,form,b,from,old,view,true);aged(f.young,code,old);later.carriedLate=(later.carriedLate??0)+1
  }
  const f=part.film,k=b.length-from;if(!f||f.part!==part||f.place!==(f.owner?.filmPlace??0)||f.n>=PIECES||f.used+k>FILMROOM)return
  if(light&&!age&&!alone)(f.glow??=new Map()).set(f.n,Buffer.from(light))
  b.copy(f.b,f.used,from);f.code[f.n]=code;f.form[f.n]=form;f.at[f.n]=f.used;f.age[f.n]=age;f.view[f.n]=view;f.used+=k;f.at[++f.n]=f.used;f.map=f.grid=null
}
// The newest piece for a place is the last one written.
function filmLook(f){
  if(f.map)return;f.map=new Map();f.grid=new Int16Array(CX*CY).fill(-1)
  for(let i=0;i<f.n;i++){const c=f.code[i],x=c&63,y=c>>6&255,w=(c>>14&3)+1,h=(c>>16&3)+1;f.map.set(c,i);for(let r=y;r<y+h&&r<CY;r++)for(let u=x;u<x+w&&u<CX;u++)f.grid[r*CX+u]=i}
}
// What fills a gap: an old piece, turned to the camera of this picture. Every one of them is turned: TURNMS is only the bound against a picture that would hold this thread for long (live 24 Dec: with 5 ms 27 % of the old pieces stood unturned in a turning picture, about 120 a picture at .13 ms, less than half of that since turning by bands).
const TURNMS=40
function filmFill(part,code,had){
  const first=part.turnFirst?.get(code);if(first!==undefined)return first
  const d=had??filmGet(part,code,1);if(!d||!d.age||part.still||!part.cam||!part.viewCams)return d
  if((part.turnMs??0)>TURNMS){later.turnSkipped++;return d}
  const t0=performance.now(),l=part.films,films=l.slice(part.film.part===part?l.indexOf(part.film):0).filter(f=>f.n&&f.place===part.place);for(const f of films)filmLook(f)
  const t=turned(code,part.cam,films,part.viewCams,d),took=performance.now()-t0;part.turnMs=(part.turnMs??0)+took;later.turnMs+=took;if(part.turnMs>(later.turnMost??0))later.turnMost=part.turnMs;later.turnTook=(later.turnTook??0)+1;if(!part.turnSeen){part.turnSeen=true;later.turnPictures=(later.turnPictures??0)+1}
  if(!t)return d;later.turnMissed+=t.missed;return {data:t.data,form:HALF,age:d.age,how:'turned',view:0,was:d.was,...(t.missed&&d.blank?{blank:d.blank}:null),drawn:{...d,data:Buffer.from(d.data)}}      // drawn: what is kept for the next pictures, so that nothing is turned twice
}
// All gaps of a picture that closes, before its strips are filled one by one: the newest old pieces first, of those the largest, so that the time goes where it helps most. Answers hold only while the strips are filled.
function turnCount(all){later.turnAllMs=(later.turnAllMs??0)+all;later.turnAllMost=Math.max(later.turnAllMost??0,all);later.turnRounds=(later.turnRounds??0)+1}      // everything, choosing included
// All of them in one native call, the same pixels as turned() one by one. null: the old way.
function turnTogether(part,codes){
  const l=part.films,old=l.slice(part.film.part===part?l.indexOf(part.film):0).filter(f=>f.n&&f.place>=part.from&&f.place<=part.place),films=old.filter(f=>f.place===part.place);for(const f of films)filmLook(f)
  const v=films.length?oldViews(part.cam,films,part.viewCams):null;if(!v)return null
  let n=0;const N=codes.length,starts=new Uint32Array(N),missed=new Uint32Array(N),told=new Int32Array(4*N),done=new Map(),alone=old.length===films.length;codes.forEach((c,i)=>{const [,,w,h]=rectOf(c);starts[i]=n;n+=1.5*w*h})
  const out=Buffer.allocUnsafeSlow(n),mask=Buffer.allocUnsafeSlow(n),base=Buffer.allocUnsafeSlow(n),t0=performance.now()
  if(turnAll(films.map(f=>[f.b,f.grid,f.view,f.code,f.at,f.form,f.n,f.age,Math.max(0,part.no-f.no)]),v.mats,v.meta,Uint32Array.from(codes),starts,out,mask,missed,base,told)!==N){later.turnRefused=(later.turnRefused??0)+1;return null}
  const took=performance.now()-t0;later.turnMs+=took;later.turnMost=Math.max(later.turnMost??0,took);later.turnPictures=(later.turnPictures??0)+1
  for(let i=0;i<N;i++){const c=codes[i],s=starts[i],[,,w,h]=rectOf(c),size=1.5*w*h
    const holes=missed[i]>0||mask.subarray(s+w*h,s+size).indexOf(0)>=0,bits=told[4*i+3]
    let d;if(alone&&told[4*i+2]){const same=films[0]===part.film&&films[0].map.has(c)&&!told[4*i];d={data:base.subarray(s,s+size),form:HALF,age:same?0:Math.max(1,told[4*i]),how:'moved_',view:told[4*i+1]>>>0,was:0}}
    else if(alone&&!holes){      // cells nobody ever sent through here, but turning covered them all: no smooth colour is needed, only the known cells are kept
      const cells=[];for(let R=0;8*R<h;R++)for(let U=0;32*U<w;U++)if(bits>>4*R+U&1){const g=((c>>>6&255)+R)*CX+(c&63)+U,f=films.find(f=>f.grid[g]>=0);cells.push([U,R,f.age[f.grid[g]]+Math.max(0,part.no-f.no),f.view[f.grid[g]]])}
      d={data:base.subarray(s,s+size),form:HALF,age:Math.max(1,told[4*i]),how:'near',view:0,was:0,cells}}
    else d=filmGet(part,c,1)      // a hole that turning leaves, or a place before a jump
    if(d&&!d.age&&!d.light&&part.film?.glow&&d.form===HALF){
      const f=part.film,i=f.map?.get(c)
      if(i!==undefined&&f.form[i]===HALF&&d.data.equals(f.b.subarray(f.at[i],f.at[i+1])))d.light=glwCurrent(part,f,i)
    }
    if(!d||!d.age){done.set(c,d);continue}
    let blank;if(missed[i]&&d.blank){const g=(c>>>6&255)*CX+(c&63);blank=[];for(let R=0;8*R<h;R++)for(let U=0;32*U<w;U++)if(!(bits>>4*R+U&1)){let hole=false;for(let y=8*R;y<8*R+8&&!hole;y++)hole=mask.subarray(s+y*w+32*U,s+y*w+32*U+32).indexOf(0)>=0;if(hole)blank.push(g+R*CX+U)}}
    const o=out.subarray(s,s+size),b=()=>d.form===HALF?d.data:d.form===(HALF|PACK)>>>0&&h===8*((c>>>16&3)+1)?openPiece(d.data,w,h):null
    if(holes){const u=b();if(!u&&missed[i]){done.set(c,d);continue}for(let k=0;k<size;k++)if(!mask[s+k])o[k]=u?u[k]:128}
    later.turnTook=(later.turnTook??0)+1;later.turnMissed+=missed[i]/(w*h);done.set(c,{data:o,form:HALF,age:d.age,how:'turned',view:0,was:d.was,...(blank?.length?{blank}:null),drawn:{...d,data:d.data.buffer===base.buffer?d.data:Buffer.from(d.data)}})}
  return done
}
function turnFirst(part,l){
  if(part.still||!part.cam||!part.viewCams)return
  const began=performance.now(),codes=new Set();for(const p of l)for(const c of p.away)codes.add(c)
  if(turnAll&&codes.size){const done=turnTogether(part,[...codes]);if(done){part.turnFirst=done;turnCount(performance.now()-began);return}}
  const list=[];for(const c of codes){const d=filmGet(part,c,1),[,,w,h]=rectOf(c);if(d?.age)list.push([d.age,-w*h,c,d])}
  list.sort((a,b)=>a[0]-b[0]||a[1]-b[1]);const done=new Map();for(const [,,c,d] of list)done.set(c,filmFill(part,c,d))
  part.turnFirst=done;turnCount(performance.now()-began)
}
function filmGet(part,code,own=0){
  const l=part.films;if(!l)return null;const old=l.slice(part.film.part===part?l.indexOf(part.film)+1-own:0).filter(f=>f.n&&f.place>=part.from&&f.place<=part.place);if(!old.length)return null;let was=0      // was: pixels from the place before a jump
  // Newest first. The very same piece is taken whole, unless a newer picture has cells of this place in other pieces: then it is put together below, cell by cell, the newest for each.
  const good=(f,i)=>!part.still||f.place!==part.place||f.view[i]===part.view,plain=(f,i)=>i>=0&&(f.form[i]===HALF||f.form[i]===(HALF|PACK)>>>0)&&good(f,i),old_=(f,i)=>f.age[i]+Math.max(0,part.no-f.no);let newer=false      // old_: how many pictures old
  for(const f of old){filmLook(f);if(newer)continue;const i=f.map.get(code);if(i===undefined||!good(f,i)){const x=code&63,y=code>>6&255,w=(code>>14&3)+1,h=(code>>16&3)+1;for(let r=y;r<y+h&&r<CY&&!newer;r++)for(let u=x;u<x+w&&u<CX;u++)if(plain(f,f.grid[r*CX+u])){newer=true;break}continue}
    return {light:glwCurrent(part,f,i),data:f.b.subarray(f.at[i],f.at[i+1]),form:f.form[i],age:old_(f,i),how:'same',view:f.view[i],was:f.place===part.place?0:rectOf(code)[2]*rectOf(code)[3]}}
  // The areas have moved: put together from the pieces that lay there, cell by cell (4:2:0: all Y, then U, then V).
  const [x,y,w,h]=rectOf(code),X=x>>5,Y=y>>3,W=w>>5,H=Math.ceil(h/8),out=Buffer.allocUnsafe(1.5*w*h),done=[],none=[],from_=[];let age=0,view=-1
  let glwCells
  const copy=(f,i,u,r,U,R)=>{const o=opened(f,i);from_.push([U,R,old_(f,i),f.view[i]]);if(f.place!==part.place)was+=256;const c=f.code[i],a=32*(c&63),b=8*(c>>6&255),k=32*((c>>14&3)+1),n=Math.min(8*((c>>16&3)+1),1080-b),s=0,px=32*u-a,py=8*r-b,qx=32*U,qy=8*R
    const light=glwCurrent(part,f,i)
    if(light)glwEach(light,(a,b,p,i)=>{
      if((a>>2)===u&&b===r)(glwCells??=new Map()).set(R*(w>>3)+4*U+(a&3),p.subarray(i,i+6))
    })
    for(let z=0;z<8;z++)out.set(o.subarray(s+(py+z)*k+px,s+(py+z)*k+px+32),(qy+z)*w+qx)
    for(let v=0;v<2;v++){const S=s+k*n+v*(k*n>>2),D=w*h+v*(w*h>>2);for(let z=0;z<4;z++)out.set(o.subarray(S+((py>>1)+z)*(k>>1)+(px>>1),S+((py>>1)+z)*(k>>1)+(px>>1)+16),D+((qy>>1)+z)*(w>>1)+(qx>>1))}}
  for(let r=0;r<H;r++)for(let u=0;u<W;u++){let ok=false;for(const f of old){const i=f.grid[(Y+r)*CX+X+u];if(plain(f,i)&&opened(f,i)){copy(f,i,X+u,Y+r,u,r);view=view<0||view===f.view[i]?f.view[i]:0;age=Math.max(age,old_(f,i));ok=true;break}}if(ok)done.push([u,r]);else none.push([u,r])}
  // A place nobody ever sent through here (a strip's machine drew it itself, or it came in at the edge while turning): never a neighbour's picture. A smooth colour between the known cells around it, never a pattern.
  if(none.length&&part.still)return null
  if(none.length){
    const tones=[];for(let r=-1;r<=H;r++)for(let u=-1;u<=W;u++){const t=toneAt(part,old,plain,X+u,Y+r);if(!t)return null;tones.push(t)}
    const at_=(px,py,k)=>{const a=px/32+.5,b=py/8+.5,u=a|0,v=b|0,p=a-u,q=b-v,T=(x_,y_)=>tones[y_*(W+2)+x_][k];return (T(u,v)*(1-p)+T(u+1,v)*p)*(1-q)+(T(u,v+1)*(1-p)+T(u+1,v+1)*p)*q}
    for(const [u,r] of none){
      for(let y_=0;y_<8;y_++)for(let x_=0;x_<32;x_++)out[(8*r+y_)*w+32*u+x_]=at_(32*u+x_+.5,8*r+y_+.5,0)+.5
      for(let k=0;k<2;k++)for(let y_=0;y_<4;y_++)for(let x_=0;x_<16;x_++)out[w*h+k*(w*h>>2)+(4*r+y_)*(w>>1)+16*u+x_]=at_(32*u+2*x_+1,8*r+2*y_+1,k+1)+.5
    }
    later.smooth=(later.smooth??0)+none.length;view=0;if(!done.length)age=1
  }
  // cells: only what was really drawn is kept for the next pictures, cell by cell; the smooth ones are made anew each time, so they never stand before real content.
  return {light:glwEncode(x,y,w,h,glwCells),data:out,form:HALF,age:Math.max(1,age),how:none.length?'near':'moved_',view:Math.max(0,view),was,...(none.length?{cells:from_,blank:none.map(([u,r])=>(Y+r)*CX+X+u)}:part.still&&from_.some(e=>e[2]!==from_[0][2])?{cells:from_}:null)}
}
// The middle colour [Y,U,V] of a cell: its own newest content, else of the nearest known cells in eight directions, the nearer the more. null: nothing is known at all.
function toneAt(part,old,plain,u,r){
  u=Math.max(0,Math.min(CX-1,u));r=Math.max(0,Math.min(CY-1,r));const m=part.tones??=new Map(),key=r*CX+u,had=m.get(key);if(had!==undefined)return had
  const own=(u,r)=>{for(const f of old){const i=f.grid[r*CX+u];if(!plain(f,i)||!opened(f,i))continue
      const c_=f.tone_??=new Map();let t=c_.get(r*CX+u);if(t)return t
      const o=opened(f,i),c=f.code[i],a=32*(c&63),b=8*(c>>6&255),k=32*((c>>14&3)+1),n=Math.min(8*((c>>16&3)+1),1080-b),px=32*u-a,py=8*r-b;let Y=0,U=0,V=0
      for(let z=0;z<8;z+=2)for(let e=0;e<32;e+=2)Y+=o[(py+z)*k+px+e];for(let z=0;z<4;z++)for(let e=0;e<16;e+=2){const q=k*n+((py>>1)+z)*(k>>1)+(px>>1)+e;U+=o[q];V+=o[q+(k*n>>2)]}
      t=[Y/64,U/32,V/32];c_.set(r*CX+u,t);return t}
    return null}
  let t=own(u,r);if(!t){let s=0;const v=[0,0,0];for(const [a,b] of [[1,0],[-1,0],[0,1],[0,-1],[1,4],[1,-4],[-1,4],[-1,-4]])for(let d=1;;d++){const x=u+a*d,y=r+b*d;if(x<0||y<0||x>=CX||y>=CY)break;const z=own(x,y);if(!z)continue;const e=1/(1024*a*a*d*d+64*b*b*d*d);s+=e;for(let k=0;k<3;k++)v[k]+=e*z[k];break}
    if(!s)for(const f of old){for(let i=0;i<f.n&&!s;i++)if(plain(f,i)){const c=f.code[i],z=own(c&63,c>>6&255);if(z){s=1;for(let k=0;k<3;k++)v[k]=z[k]}}if(s)break}
    t=s?v.map(x=>x/s):null}
  m.set(key,t);return t
}
function halfLook(part,piece){
  if(part.half)return;if(piece)part.landed_=(part.landed_??0)+1
  // Through = owes this picture nothing: no order of it is being drawn or waits there. Orders that were moved, taken over or lost count by themselves that way. Machines that only draw a strip say nothing before it is whole.
  const seats=part.ids?part.ids.size-(part.noUnits??0):0
  if(seats>=4){
    if(!part.restAll||piece===true)return
    const owe=new Set();for(const h of helps.values())if(h.part===part&&!h.race&&h.units.size&&part.ids.has(h.node.id))owe.add(h.node.id);for(const n of nodes.values())if(n.partNext?.part===part&&!n.partNext.race&&part.ids.has(n.id))owe.add(n.id)
    if(2*(seats-owe.size)<seats)return
  }else if(!(part.full&&2*part.landed_>=(part.wait?.size??1e9)))return
  part.half=ms()-part.at;if(!part.fills){later.first++;0;return}later.half++;later.halfMs+=part.half;0;setTimeout(calmly(()=>partClose(part)),GRACE)
}
function partClose(part){
  stopRace(part);part.closed=ms();if(part.seq85){clock85.other[6]++;const f=frame85(part);if(f)f[13]=Math.round(part.closed-part.at)}
  later.closed++;for(const h of helps.values())if(h.part===part&&h.probe&&h.units.size)probeOver(h,false);calm_(()=>lateTake(part))
  // Whoever is still drawing for this picture gives way to the next one, and counts as slow as it was.
  for(const h of helps.values())if(h.part===part&&h.alone&&!h.desk&&!h.race&&!h.solo&&h.units.size){
    calm_(()=>dearBroken(h));if(!h.again){stationCut(h);paceNote(h,true);brought(h)}
    h.node.partBroke=.8*(h.node.partBroke??0)+.2;
    if(!h.again){let w=0;for(const c of h.units)w+=part.cost.get(c)??0;const n=h.node,want=(part.due.get(n.id)??0)-w/(n.cores*(n.partPace??1)),had=ms()-h.sent;n.partDumb=(n.heard??0)<h.sent?(n.partDumb??0)+1:0;if(had>1&&want+w>1){const x=Math.max(.25,want/had);if(x<.5)n.quickStart=n.quickLast=undefined;const far=x<.5&&had>.8*(part.due.get(n.id)??0);n.partFar=far?(n.partFar??0)+1:0;if(n.partFar>1&&!part.calm){n.partPace=Math.max(.03,(n.partPace??1)*Math.max(.5,x));n.partRatio=0}else n.partRatio=x}later.lateMachines++}
    if(h.kind85!=null)h.close85=true
    h.again=true
  }
  const l=[...open.values()].filter(p=>p.part===part&&p.away?.size);if(l.length)later.cut++;turnFirst(part,l);for(const p of l)stripClose(p);part.turnFirst=undefined;later.oldestNow=part.oldest??0
  for(const n of nodes.values())if(n.partNext)partSend(n)
  setTimeout(calmly(()=>{part.netted=true;for(const p of [...open.values()])if(p.part===part)stripNet(p)}),NET)
}
// The net, whatever the cause: a strip that is still open NET ms after the limit gets every one of its pieces, its machine's own ones too, the newest that is known here. The drawing program keeps what it has already.
const owed=(part,c)=>{for(const h of helps.values())if(h.solo===undefined&&(h.part===part||h.desk&&part.still&&h.part.view===part.view&&h.part.place===part.place)&&h.units.has(c)&&!h.node.sock.destroyed)return true;for(const n of nodes.values())if(n.partNext?.part===part&&n.partNext.units.includes(c))return true;return false}
function stripNet(p){
  const part=p.part,s=p.node.sock;if(open.get(p.batch)!==p||!p.all||s.destroyed||p.later)return
  later.net++;p.netted_=true;const back=[],mine=lateFirst(part,[...p.all]);let left=0
  for(const c of p.all){const d=filmFill(part,c);if(!d&&part.still&&p.away?.has(c)&&owed(part,c)){left++;continue}if(d&&part.still&&!d.was&&d.view!==part.view)later.otherView++;if(!d&&p.heapW?.has(c)&&p.away?.has(c)){left++;continue}if(!d){if(p.away?.delete(c))back.push([{p,j:c}]);else left++;continue}
    later.netPieces++;if(d.age>(part.oldest??0))part.oldest=d.age;if(d.how==='near')later.netNear++;p.away?.delete(c);sendFilled(p,c,d)}
  if(mine)part.turnFirst=undefined
  unload(s);if(back.length)giveBack(back,CALL);if(p.heapW)for(const c of [...p.heapW.keys()])if(!p.away?.has(c))p.heapW.delete(c);if(!p.heapW?.size)speak(p)
}
// A filled piece goes out packed as the machines pack theirs, if they do. Packed once a picture, for whoever needs it.
function sendFilled(p,c,d){
  p.job.tiles[0].undrawn=true
  if(d.wire===undefined){d.wire=null;if(!d.light&&packSeen&&packPiece&&d.form===HALF){const [,,w,h]=rectOf(c),n=packPiece(d.data,w,h,packRoom);if(n)d.wire=Buffer.from(packRoom.subarray(0,n))}later.fillRaw=(later.fillRaw??0)+d.data.length;later.fillSent=(later.fillSent??0)+(d.wire??d.data).length}
  loadPiece(p,p.batch,p.node.id,(c|(d.wire?HALF|PACK:d.form))>>>0,d.wire??d.data,d.light)
}
// Gaps that show only after the picture has closed: all of this strip in one call as well.
function lateFirst(part,codes){if(part.turnFirst||!turnAll||codes.length<2)return false;turnFirst(part,[{away:codes}]);later.lateFirst=(later.lateFirst??0)+1;return true}
function stripClose(p){
  const part=p.part,s=p.node.sock;if(open.get(p.batch)!==p||!p.away?.size||s.destroyed||p.later)return
  const q=views_.get(p.who),got=part.filled??=new Map(),none=[],keep_=[],holes=[],mine=lateFirst(part,[...p.away].filter(c=>!got.has(c)))
  for(const c of [...p.away]){
    let d=got.get(c);if(d===undefined){d=filmFill(part,c);if(d){d={...d,data:Buffer.from(d.data)};if(d.age){later.filled++;later[d.how]++}else later.here++;if(d.age>1)later.twice++;if(d.age>later.oldest)later.oldest=d.age;if(d.age>(part.oldest??0))part.oldest=d.age;const [,,w,h]=rectOf(c);if(d.age)later.area+=w*h;if(d.was){part.was=(part.was??0)+d.was;later.fromBefore=(later.fromBefore??0)+1}else if(d.age)keep_.push([c,d.drawn??d])}else later.nothing++;got.set(c,d)}
    if(!d&&part.still&&owed(part,c)){later.stillWait++;continue}if(!d&&part.still)later.stillBack++;if(d&&part.still&&!d.was){if(d.view!==part.view)later.otherView++;if(d.age){later.stillOld++;later.stillOldest=Math.max(later.stillOldest,d.age)}}
    if(q&&part.still&&d?.age>=SOLOAGE)(q.oldNow??=new Map()).set(c,d.age)
    if(q&&d?.age)(q.missed??=new Map()).set(c,Math.max(d.age,q.missed.get(c)??0))
    p.away.delete(c);if(!d){none.push([{p,j:c}]);continue}if(d.blank)holes.push(...d.blank);      // never seen here: its machine draws it at once
    sendFilled(p,c,d)
    // drawn first in the next picture
    if(q){const [x,y,w,h]=rectOf(c),o=q.cutOld??=new Set();for(let r=y>>4;r<=(y+h-1)>>4;r++)for(let u=x>>4;u<(x+w)>>4;u++)o.add(r*GW+u)}
  }
  for(const [c,d] of keep_){
    if(!d.cells){filmPut(part,c,d.form,d.data,0,Math.min(250,d.age),d.view);continue}
    const [x,y,w,h]=rectOf(c);for(const [u,r,age,view] of d.cells){const b=Buffer.allocUnsafe(384);for(let z=0;z<8;z++)b.set(d.data.subarray((8*r+z)*w+32*u,(8*r+z)*w+32*u+32),32*z);for(let k=0;k<2;k++)for(let z=0;z<4;z++){const o=w*h+k*(w*h>>2)+(4*r+z)*(w>>1)+16*u;b.set(d.data.subarray(o,o+16),256+64*k+16*z)}
      filmPut(part,(0x800000|x/32+u|(y/8+r)<<6)>>>0,HALF,b,0,Math.min(250,Math.max(1,age)),view)}
  }
  if(mine)part.turnFirst=undefined
  if(holes.length)tellHoles(part,holes)
  const rest=none.length?heapOut(p,none.flat()):none;
  unload(s);if(rest.length)giveBack(rest,CALL);if(!p.away.size)speak(p)
}
// ---- The heap: pieces of which nothing is known when the picture closes. The strip's own machine would draw them alone and hold up its next strip meanwhile. They go to machines that are free, each piece to the one that is through first, and to a second
// one if there are enough. A late helper that has the piece already goes on: whoever comes first counts. Pieces nobody has go out before those. The strip's machine gets only what nobody has while nobody is free. An order that is broken off
// (the next picture's goes first) is seen within 30 ms and its pieces go out again; what is still not here HEAPMORE after it went out goes out once more, HEAPMOST times in all.
const HEAPMORE=300,HEAPMOST=4,joined_=polygon.joinedStrips=globalThis.periJoined??={waits:0,ended:0,queued:0,replaced:0,went:0,late:0,busy:0,gone:0,firsts:0,after:0},heap_=polygon.heap={strips:0,pieces:0,owed:0,out:0,copies:0,nobody:0,waits:0,again:0,more:0,kept:0,back:0,most:0}
function heapFree(part){const one=part.first,t=ms(),l=[];if(here(part.who)===false)return l
  for(const n of nodes.values())if(!n.partNow&&!n.partNext&&!n.jobs.size&&!n.help&&!n.syncing&&!n.sock.destroyed&&!n.partMute&&n.shares&&n.print===one.node.print&&may(n,t)&&mayDraw(part.who,n)&&fits_(n,part))l.push(n)
  return l}
const heapOwed=part=>{const s=new Set();for(const h of helps.values())if(h.solo===undefined&&(h.part===part||h.desk&&part.still&&h.part.view===part.view&&h.part.place===part.place)&&!h.node.sock.destroyed)for(const c of h.units)s.add(c);for(const n of nodes.values())if(n.partNext?.part===part)for(const c of n.partNext.units)s.add(c);return s}
// Sends what there is room for; the pieces nobody has go first. True = somebody was free.
function heapSend(part,none,late){const l=heapFree(part);if(!l.length)return false
  const dear=(a,b)=>(part.cost.get(b)??0)-(part.cost.get(a)??0),codes=[...none.sort(dear),...late.sort(dear)],two=l.length>=2?l.length>>1:0,kind={again:true,heap:true};heap_.out+=codes.length
  spread(part,codes,l.slice(two),kind);if(two&&none.length){heap_.copies+=none.length;spread(part,none,l.slice(0,two),kind)}
  return true}
function heapOut(p,none){
  const part=p.part,codes=none.map(e=>e.j),has=heapOwed(part),late=codes.filter(c=>has.has(c)),go=codes.filter(c=>!has.has(c)),t=ms();heap_.strips++;heap_.pieces+=codes.length;heap_.owed+=late.length;if(codes.length>heap_.most)heap_.most=codes.length
  for(const c of codes)p.away.add(c)
  const sent=heapSend(part,go,late);p.heapW=new Map(codes.map(c=>[c,{n:sent?1:0,t}]))
  const own=sent?[]:go;heap_.nobody+=own.length;heap_.waits+=sent?0:late.length;for(const c of own){p.away.delete(c);p.heapW.delete(c)}
  if(p.heapW.size)setTimeout(calmly(()=>heapLook(p)),30)
  return own.length?[own.map(j=>({p,j}))]:[]}
function heapLook(p){
  const part=p.part;if(open.get(p.batch)!==p||!p.heapW||p.node.sock.destroyed)return
  const has=heapOwed(part),t=ms(),lost=[],more=[]
  for(const [c,e] of p.heapW){if(!p.away.has(c)){p.heapW.delete(c);continue}if(!has.has(c))lost.push(c);else if(e.n<HEAPMOST&&t-e.t>(e.n?HEAPMORE:0))more.push(c)}
  if(lost.length||more.length){
    if(heapSend(part,lost,more)){heap_.again+=lost.length;heap_.more+=more.length;for(const c of [...lost,...more]){const e=p.heapW.get(c);e.n++;e.t=t}}
    else if(lost.length){heap_.back+=lost.length;for(const c of lost){p.heapW.delete(c);p.away.delete(c)}unload(p.node.sock);giveBack([lost.map(j=>({p,j}))],CALL,true)}}
  if(p.heapW.size)setTimeout(calmly(()=>heapLook(p)),30)}
// ---- A piece that comes after its picture has closed goes into that picture's store. Has the next one closed too, its stand-in lies in a newer store and hides the piece for good, however old the stand-in is.
// At rest it is right for every later picture of the same view: it waits here for the next closing and goes into that picture's store, cell by cell only where nothing as new is known.
Object.assign(later,{lateKept:0,lateNewer:0,lateGone:0,latePart:0})      // taken; something as new was there everywhere; the eye had moved on; taken only where it was newer
function lateKeep(part,code,form,packet){
  if(!part.closed||!part.still)return;const q=views_.get(part.who);if(!q)return
  const l=q.lateCame??=[];l.push({no:part.no,view:part.view,place:part.place,code,form,b:Buffer.from(packet.subarray(16))});if(l.length>4000)l.shift()
}
function lateTake(part){
  const q=views_.get(part.who),l=q?.lateCame;if(!l?.length)return;q.lateCame=[]
  if(!part.still||part.film?.part!==part){later.lateGone+=l.length;return}
  for(const f of part.films)filmLook(f)
  const take=[],mine=new Uint8Array(CX*CY);l.sort((a,b)=>b.no-a.no)      // newest first: every cell is taken once
  for(const e of l){
    if(e.view!==part.view||e.place!==part.place||e.no>=part.no){later.lateGone++;continue}
    const age=part.no-e.no,x=e.code&63,y=e.code>>6&255,w=(e.code>>14&3)+1,h=Math.min((e.code>>16&3)+1,CY-y),want=[]
    for(let r=0;r<h;r++)for(let u=0;u<w;u++){const g=(y+r)*CX+x+u;let older=!mine[g];if(older)for(const f of part.films){if(f.place!==part.place||f.no<=e.no)continue;const i=f.grid[g];if(i>=0&&f.view[i]===part.view&&f.age[i]+part.no-f.no<=age){older=false;break}}if(older){want.push([u,r]);mine[g]=1}}
    if(want.length)take.push([e,age,want.length===w*h?null:want]);else later.lateNewer++}
  for(const [e,age,want] of take){
    const a=Math.min(250,age);if(!want){filmPut(part,e.code,e.form,e.b,0,a,e.view,true);later.lateKept++;continue}
    const [X,Y,w,h]=rectOf(e.code),d=e.form===HALF?e.b:e.form===(HALF|PACK)>>>0&&h===8*((e.code>>>16&3)+1)?openPiece(e.b,w,h):null;if(!d||d.length!==1.5*w*h){later.lateNewer++;continue}
    for(const [u,r] of want)filmPut(part,(0x800000|X/32+u|(Y/8+r)<<6)>>>0,HALF,lateCell(d,w,h,u,r),0,a,e.view,true)
    later.lateKept++;later.latePart++}
}
// One cell of 32 x 8 out of a piece in 4:2:0.
function lateCell(d,w,h,u,r){
  const b=Buffer.allocUnsafe(384);for(let z=0;z<8;z++)b.set(d.subarray((8*r+z)*w+32*u,(8*r+z)*w+32*u+32),32*z)
  for(let k=0;k<2;k++)for(let z=0;z<4;z++){const o=w*h+k*(w*h>>2)+(4*r+z)*(w>>1)+16*u;b.set(d.subarray(o,o+16),256+64*k+16*z)}return b
}
// All strips of a picture are out: how long after half.
// Only this worker understands a batch-local stop for inline helpers.
const inlineStopMarks=new Set(['d9e5d10f3b371b06747821719073c79f','ad63ed405822a6a885967b58ade2ec06','3c0da91bbbd27a9430b1986109c2c6ea','ea543384ec89afe82d3733273ed24cd3','14fa70a746344baebcc6d88b3976eb6e','04b22a7d2f4f51f7e49d8517ec89d4b6','24f57524e8223850381a4d868d292f4f','64e7574ed8e93cc3037d4520f3c3d3d0','e603e651867e4094755fc349eb701045','6938f7eaf74cc3c5b1371205836ef6d8','0de7ad682c159da505300eef091202b2','5ee97170b761043cedd9a2116f47ee0f','4d95e98f8d29456fbfaf3c08ad3edd2c','e287ec248f2ba702350ec1cad72511b4','5dff2ac4ad6a45914e4685ba1839e565'])
function stopFinishedHelpers(part){
  if(!part.full||part.cutOver||part.stopSent||part.streams?.size!==12||
     part.completedStreams?.size!==12||!part.first?.job?.frameStamp)return
  for(const id of part.streams)if(!part.completedStreams.has(id))return
  for(const p of open.values())if(p.part===part)return
  part.stopSent=true
  for(const h of helps.values()){
    const n=h.node
    if(h.part!==part||h.who!==part.who||!h.units.size||h.alone||h.solo||h.desk||h.probe||
       h.cellTrial||h.stopped||h.race||h.again||!h.inlineSocket||h.inlineSocket!==n.sock||
       n.sock.destroyed||nodes.get(n.id)!==n||!inlineStopMarks.has(n.realPrint??n.print))continue
    h.stopped=ms()
    polygon.stopped=(polygon.stopped??0)+1
    polygon.stoppedPieces=(polygon.stoppedPieces??0)+h.units.size
    raw(h.inlineSocket,note(h.batch,CUT,0,words([2,0,0,0])))
  }
}
function partOut(part){
  if(part.outAt)return;for(const p of open.values())if(p.part===part){if(soleStrip(part))raceLater(part);return}
  stopRace(part);part.outAt=ms();stopFinishedHelpers(part);if(part.seq85){clock85.other[7]++;const f=frame85(part);if(f)f[10]=Math.round(part.outAt-part.at)}
  if(!part.half)return;tailOut(part);const t=part.outAt-part.at-part.half;if(!part.fills){later.firstMs+=t;later.firstMost=Math.max(later.firstMost,Math.round(t));return}later.out++;later.tailMs+=t;later.tailMost=Math.max(later.tailMost,Math.round(t));if(t>GRACE+15)later.tailOver++
}
// Nobody draws these pieces any more: free machines do, each piece at most twice, else the strips' own machines (as before).
function partAgain(part,units,not=null){
  if(part.closed&&units.length){const h=new Set();for(const p of open.values())if(p.part===part&&p.heapW)for(const c of p.heapW.keys())h.add(c);if(h.size){const l=units.filter(c=>!h.has(c));heap_.kept+=units.length-l.length;units=l;if(!units.length)return}}
  {const g=guardSplit(part,units);if(g){guardHold(part,g.held);part.guardAgain??=setTimeout(calmly(()=>{part.guardAgain=null;guardRun(part)}),30);units=g.clean;if(!units.length)return}}
  const tries=part.tries??=new Map(),go=[],back=[];for(const c of new Set(units)){if(part.full&&!partOwners(part,c).length)continue;const k=tries.get(c)??0;if(k>=2)back.push(c);else{tries.set(c,k+1);go.push(c)}}
  if(go.length){const free=freeFor(part,ms(),not);if(free.length){go.sort((a,b)=>part.cost.get(b)-part.cost.get(a));later.again+=go.length;later.againTo+=free.length;hand85(part,4,go.length);spread(part,go,free,{again:true})}else back.push(...go)}
  if(back.length&&!part.closed&&part.fills){later.left+=back.length;hand85(part,9,back.length);return}      // no BACK: the strip's machine would draw them alone; the limit fills them
  // A later overlapping strip did not receive BACK. It must draw these locally.
  if(back.length&&!part.full){const returned=part.returned??=new Set();for(const c of back)returned.add(c)}
  if(back.length){later.backStill+=back.length;const rest=[];for(const c of back){const l=partOwners(part,c);for(const p of l)p.away.delete(c);if(l.length)rest.push(l.map(p=>({p,j:c})))}if(rest.length)giveBack(rest,CALL,true)}
}
// Orders of this picture that wait on busy machines: free ones take them, as far as they are through within the longest planned time.
function partMove(part,blocked){
  const t=ms(),free=freeFor(part,t);if(!free.length)return
  let most=20;for(const v of part.due.values())if(v>most)most=v
  for(const n of blocked){const x=n.partNext;if(!x||x.part!==part||x.race)continue;const open_=free.filter(m=>!m.partNow&&!m.partNext);if(!open_.length)return
    const rest=spread(part,x.units,open_,{again:true},most+10);if(rest.length===x.units.length)continue
    later.moved+=x.units.length-rest.length;later.movedFrom++;n.partNext=rest.length?{...x,units:rest}:null}
}
// A machine is through and nothing waits for it: it takes from the order that waits longest behind another one's drawing, as much as both would then need equally long for.
function partTake(n){
  const t=ms();let best=null,most=0;for(const m of nodes.values()){const x=m.partNext;if(m===n||!x||x.race||t-x.part.at>x.part.patience||!(m.partNow&&!m.partNow.race&&!m.partNow.again||m.jobs.size||m.help||m.syncing))continue;let w=0;for(const c of x.units)w+=x.part.cost.get(c)??0;const v=m.cores*(m.partPace??1);if(w/v>most){most=w/v;best={m,x,w,v}}}
  if(!best||!freeFor(best.x.part,t).includes(n))return false
  const {m,x}=best,v=n.cores*(n.partPace??1),way=Math.min(60,n.partWay??10),units=[];let mine=0,left=best.w;const l=[...x.units]
  while(l.length){const k=x.part.cost.get(l.at(-1))??0;if(units.length&&way+(mine+k)/v>left/best.v)break;units.push(l.pop());mine+=k;left-=k}
  m.partNext=l.length?{...x,units:l}:null;later.taken+=units.length;n.partNext={part:x.part,units:unitCost(x.part,units),again:true};partSend(n);return true
}
// Pieces nobody will draw any more: the machine was lost while their order still waited here. Without this the fields wait their whole patience for them, which is long with cfg.poly.forecast (absent: as before).
function partDrop(part,units){polygon.dropped=(polygon.dropped??0)+units.length;partAgain(part,units)
}
const partOwners=(part,code)=>{const l=[],w=part.wait?.get(code);if(w)for(const p of w)if(open.get(p.batch)===p&&p.part===part&&p.away?.has(code))l.push(p);return l}
// Stations of a helper's order, ms, by the number of threads the gateway knows of the machine (by[threads]). n: orders finished. cut: orders the closing broke off, with cutMs from order to closing, cutGot pieces that had come,
// cutLeft pieces still owed, cutNone orders without a single piece, cutDraw what they had drawn. For all of them: out = from the start of the picture to the order, first = from the order to its first piece here, firstDrawn = what
// that piece took to draw (the rest is the way, waiting there and waiting here), behind = orders that went out while the machine still drew something older, world = orders that took waiting world states along, each with the
// wait before its first piece (behindMs, worldMs; plainN and plainMs: neither). Finished ones only: last = from the order to its last piece, draw = all its drawing (one thread after another), dear = its dearest piece, pieces, due = planned.
// kind: every piece that comes, by kind (first order, race, again) and by late (its picture was closed): number, drawing ms, pixels, used: a strip still waited for it. spoilt: drawn, but no strip took it, by cause. Pieces whose order was ended never report: they are in cutLeft and brokeIn, not here. loop: how much later than asked a timer of the gateway's thread fires: what a reply waits at the socket. block: from
// the moment the thread took up the bytes of a machine to the piece's turn in them. Threads at work in an order: draw/(last-first+firstDrawn).
const stations_=polygon.stations={by:{},kind:{},spoilt:{},blockN:0,block:0,blockMost:0,loopN:0,loop:0,loopMost:0}
let loopAt=0;setInterval(safe('loop',()=>{const t=performance.now();if(loopAt){const d=Math.max(0,t-loopAt-10);stations_.loopN++;stations_.loop+=d;if(d>stations_.loopMost)stations_.loopMost=Math.round(d)}loopAt=t;if(stations_.loopN%100===1){const e=performance.eventLoopUtilization();stations_.busyMs=Math.round(e.active);stations_.idleMs=Math.round(e.idle)}}),10).unref?.()
const stationOf=n=>stations_.by[n.cores??0]??={n:0,out:0,first:0,firstDrawn:0,last:0,draw:0,dear:0,pieces:0,due:0,behind:0,behindMs:0,world:0,worldMs:0,plainN:0,plainMs:0,cut:0,cutMs:0,cutGot:0,cutLeft:0,cutNone:0,cutDraw:0}
function station(h,tile,drawn){
  if(h.part.closed){const B=(stations_.lateBy??={})[stepOf(ms()-h.part.closed)]??={n:0,ms:0};B.n++;B.ms+=drawn}
  {const k=(h.race?'race':h.again&&!h.closed_?'again':'order')+(h.part.closed?'Late':''),K=stations_.kind[k]??={n:0,ms:0,px:0};K.n++;K.ms+=drawn;K.px+=tile[2]*tile[3];if(h.used_){K.used=(K.used??0)+1;K.usedMs=(K.usedMs??0)+drawn}
    else{const c=h.part.closed?(h.part.still?'after the closing, at rest':'after the closing, moving'):h.race?'race lost':h.part.raced?.has(h.code_)?'overtaken in a race':h.again?'handed out again':partOwners(h.part,h.code_).length?'still waited for':'no strip waits',W=stations_.spoilt[c]??={n:0,ms:0};W.n++;W.ms+=drawn}if(h.node.blockAt){const b=ms()-h.node.blockAt;stations_.blockN++;stations_.block+=b;if(b>stations_.blockMost)stations_.blockMost=Math.round(b)}}
  if(!h.alone||h.race||h.again)return
  orderLate(h,drawn)
  if(!h.brought_){h.brought_=true;const L=lagOf(h.node);L.first++;L.firstMs+=ms()-h.sent}
  const a=ms()-h.sent,S=stationOf(h.node);if(!h.many_){h.many_=h.draw_=h.dear_=0;const w=Math.max(0,a-drawn);S.out+=h.sent-h.part.at;S.first+=a;S.firstDrawn+=drawn;if(h.node.oldAt_){S.behind++;S.behindMs+=w}if(h.node.worldAt_){S.world++;S.worldMs+=w}if(!h.node.oldAt_&&!h.node.worldAt_){S.plainN++;S.plainMs+=w}}
  h.draw_+=drawn;h.many_++;if(drawn>h.dear_)h.dear_=drawn;if(h.units.size)return
  if(!h.over_)orderOver(h,'done')
  S.n++;S.last+=a;S.draw+=h.draw_;S.dear+=h.dear_;S.pieces+=h.many_;S.due+=h.part.due.get(h.node.id)??0
}
// polygon.lag: which machine brought nothing by the closing, and what it had before it when its order was written. polygon.few: why a picture got less than half of the machines. Counts only.
const lagOf=n=>(polygon.lag??={})[n.id]??={n:0,old:0,oldMs:0,world:0,first:0,firstMs:0,none:0,noneMs:0,noneOld:0,noneWorld:0,noneEnded:0,refused:0,refusedOther:0,pieces:0}
const ordersOf=k=>(polygon.orderEnds??={})[k]??={n:0,pieces:0,due:0,out:0,strip:0,stripOpen:0,race:0,older:0,left:0,state:0,ended:0,row:0,plan:0,most:0,came:0,firsts:0,cameMs:0,drawn:0,planned:0}
function orderOver(h,k){
  const O=ordersOf(k),n=h.node;h.over_=O;O.n++;O.pieces+=h.size_??0;O.due+=h.part.due.get(n.id)??0;O.out+=ms()-h.sent;if(h.part.owners?.has(n.id))O.strip++;if(n.jobs?.size)O.stripOpen++
  if(h.was_){O[h.was_]++;O.left+=h.wasLeft_}if(h.world_)O.state++;if(h.ended_)O.ended++
  if(k!=='none'){n.noneRow_=false;return}
  if(n.noneRow_)O.row++;n.noneRow_=true;let m=0;for(const c of h.units){const v=h.part.cost.get(c)??0;O.plan+=v;if(v>m)m=v}O.most+=m
}
function orderLate(h,drawn){const O=h.over_;if(!O||!h.part.closed)return;if(!h.lateIn_){h.lateIn_=true;O.firsts++;O.cameMs+=ms()-h.part.closed}O.came++;O.drawn+=drawn;O.planned+=h.part.cost.get(h.code_)??0}
function lagCut(h){orderOver(h,h.brought_?'some':'none');if(h.brought_)return;const L=lagOf(h.node);L.none++;L.noneMs+=ms()-h.sent;if(h.old_)L.noneOld++;if(h.world_)L.noneWorld++;if(h.ended_)L.noneEnded++}
function fewWhy(list,p,why){const F=polygon.few??={n:0,machines:0,of:0,why:{}};F.n++;F.machines+=list.length;F.of+=nodes.size;for(const [n,w] of why){const k=w==='other world'&&same(n,p)?'not for this player':w;F.why[k]=(F.why[k]??0)+1}}
function stationCut(h){lagCut(h);const S=stationOf(h.node);h.closed_=true;S.cut++;S.cutMs+=ms()-h.sent;S.cutGot+=h.many_??0;S.cutLeft+=h.units.size;S.cutDraw+=h.draw_??0;if(!h.many_)S.cutNone++}
function partSeen(h,tile,drawn){
  station(h,tile,drawn);if(!h.race&&!h.again){const k=h.part.cost.get(h.code_);if(k>0&&drawn>0){h.due_=(h.due_??0)+k;h.took_=(h.took_??0)+drawn}}
  if(h.race||h.again){const q=views_.get(h.who);if(q)partHeat(q,tile,drawn,h.node);return}
  const q=views_.get(h.who),t=ms()-h.part.at,n=h.node;h.part.last.set(n.id,Math.max(t,h.part.last.get(n.id)??0))
  if(TILE_LOG){const w=h.part.work??=new Map(),e=w.get(n.id)??[Math.round(h.sent-h.part.at),Math.round(t),0,0,0,n.cores];e[2]=Math.round(t);e[3]+=drawn;e[4]++;w.set(n.id,e)}
  if(!q)return
  if(h.alone&&!h.wayDone){h.wayDone=true;n.partWay=(n.partWay??10)*.9+.1*Math.max(0,ms()-h.sent-drawn)}
  partHeat(q,tile,drawn,n)
}
// Only noted here; the next layout learns from all times of the picture together (heat.mjs).
function partHeat(q,tile,took,node,least=false){
  if(!soundTime(tile,took,node))return
  if(q.seen_&&!q.calm){const d=took*CELL*CELL/(tile[2]*tile[3]),half=tile[3]===8&&tile[1]%16===8&&tile[1]<1072;each(tile,c=>{q.seen_[c]=half&&q.seen_[c]>=0?.5*(q.seen_[c]+d):d})}
  const l=q.times??=[];if(l.length<40000)l.push([tile,took,node,least])}
// Lab only: what a finished field never got from others, by the machine that owed it, and what that machine was doing. Changes nothing.
function partMissed(p,node){
  if(!p.away?.size)return;const by=new Map(),of=new Map(Array.from(p.part.rects.code,(c,i)=>[c,p.part.unit[i]]));for(const c of p.away)by.set(of.get(c),(by.get(of.get(c))??0)+1)
  const l=[...by].map(([id,k])=>{const n=nodes?.get(id),h=[...helps.values()].find(h=>h.part===p.part&&h.node===n);return {id,k,field:p.part.owners.has(id)?1:0,waits:n?.partNext?.part===p.part?1:0,old:n?.partNow&&n.partNow.part!==p.part?1:0,open:h?h.units.size:-1,sent:h?Math.round(h.sent-p.part.at):-1,last:Math.round(p.part.last.get(id)??-1),jobs:n?.jobs.size??-1}})
  appendFile(process.env.PERI_TILE_LOG+'.miss',JSON.stringify({at:Date.now(),s:p.stream,x:p.x0,y:p.y0,n:node.id,took:Math.round(ms()-(p.begun??p.at)),start:Math.round(p.at-p.part.at),patience:p.part.patience,count:p.count,miss:l})+'\n',()=>{})
}
// Where a strip's time goes, summed per size of the layout (up to 32, 64, more machines): all in ms from the start of the picture. order: its order went out, begun: its machine began, far: the last
// piece of another machine was there (only strips that got one: farN), own: its own drawing divided by its threads, most: its dearest own piece, end: it is back, rest: from the later of begun and far to the
// end, busy: how much of that its own drawing can explain at most. The machine's own clock: whole = from the order to its last piece, given = what it drew for others divided by its threads, idle = whole less own
// and given (waiting, and copies thrown away; less = the same where it comes out below 0, so idle - less is the plain mean), after = colour, coding and answer. A piece's time is wall time on one thread, waits behind locks included. Sums only, so that two readings give the mean between them.
// polygon.tail, sums, ms from the start of the picture. last = the strip that was back last, rest = all others. close: the closing, begun, far: the last piece from elsewhere (stand-ins too), done: the machine had its last
// piece (begun + its own clock), back, own: its own drawing per thread, most: its dearest own piece, gave: drawn for others per thread. drew: strips not through 5 ms after far, so the machine still drew. net: the net helped.
// next: at the start of the following picture. sixth: when half of the strips were back, after: from there to that start, back: strips back, free: their machines without a strip order, idle: without any order.
const tail_=polygon.tail={n:0,last:{},rest:{},next:{n:0,at:0,sixN:0,sixth:0,after:0,back:0,free:0,idle:0,strips:0}}
function tailStrip(p,node){
  const b=p.told,z=p.part.at,l=p.part.backs??=[];let own=0,most=0,k=0
  if(b)for(let i=0;i+12<=b.length;i+=12){const us=b.readUInt32LE(i+8);if(us===OLD||!us||p.by?.has(b.readUInt32LE(i)))continue;k++;own+=us/1e3;if(us>most*1e3)most=us/1e3}
  const begun=(p.begun??p.at)-z,far=p.lastFar?p.lastFar-z:0,done=b?.whole>0?begun+b.whole:0,c=node.cores||1
  l.push({node,back:ms()-z,begun,far,done,own:own/c,most,pieces:k,gave:(p.part.gave?.get(node.id)??0)/c,drew:done>Math.max(far,begun)+5?1:0,net:p.netted_?1:0,close:p.part.closed?p.part.closed-z:0})
}
function tailOut(part){
  const l=part.backs;if(!l?.length||!part.closed)return
  tail_.n++;const e=l.at(-1);for(const x of l){const S=x===e?tail_.last:tail_.rest;S.n=(S.n??0)+1;for(const k in x)if(k!=='node')S[k]=(S[k]??0)+x[k]}
}
function tailNext(was,t){
  const l=was?.backs;if(!l||t-was.at>5000||!was.ordered_)return
  const N=tail_.next,h=Math.ceil(was.ordered_/2);N.n++;N.at+=t-was.at;N.strips+=was.ordered_;N.back+=l.length
  if(l.length>=h){N.sixN++;N.sixth+=l[h-1].back;N.after+=t-was.at-l[h-1].back}
  for(const x of l)if(!x.node.jobs.size){N.free++;if(!x.node.partNow&&!x.node.partNext)N.idle++}
}
// Count only reported current-picture strips. No inferred contributions from a
// display cadence, predicted camera, late copy, or an incomplete layout.
function fieldTiming(p,node,whole,own,given){
  const part=p.part
  if(!(part?.first?.scope||part?.first?.pullScope)||part.apart||part.fills||p.filled_||!(whole>0)||!Number.isFinite(whole))return
  const m=part[part.first.scope?'fieldTiming':'pullTiming']??={seen:new Set(),local:0,idle:0,late:0,worst:0,waited:0}
  if(m.seen.has(p.stream))return
  m.seen.add(p.stream)
  const idle=Math.max(0,whole-own-given)
  m.local+=own*(node.cores||1);m.idle+=idle;m.worst=Math.max(m.worst,whole)
  if(idle>80&&idle>whole*.6)m.late++
  if(idle>6&&idle*3>=whole)m.waited++
}
// Operator measurement only. Keep the actual planned rectangles and clip
// them to the owner's field as in useLocalFields. No foreign work, no
// history or reused pixels. Never relax the state, slot or stream checks.
function testFields145(p,part){
  const u=globalThis.periPilotTrial,scope=p.scope??p.pullScope
  if(!u||!u.whole||u.id!==p.who||Date.now()>=u.until||!(u.whole>0)||
     !scope||scope.boxes?.length!==12||part.apart||part.fills||p.filled_||
     p.firsts?.length||p.gaps?.length||p.waits?.length||guard.spots.size||
     least(p.who)>12||part.ids.size<12||part.ids.size>20||nodes.size>20)return false
  const owners=new Set()
  for(const {n} of scope.boxes){
    if(!n||owners.has(n.id)||!part.ids.has(n.id)||nodes.get(n.id)!==n||
       !n.shares||n.print!==p.node.print||n.syncing||n.sock.destroyed||n.jobs.size||
       !mayDraw(p.who,n)||!(n.cores>0))return false
    owners.add(n.id)
  }
  if(!owners.has(p.node.id))return false
  // Paired trials use adjacent blocks within the same camera visit, so
  // imprecise landing heights between runs cannot bias the comparison.
  u.whole--
  if(u.paired){
    const block=Math.floor(u.ordinal++/6)%4
    part.measureBlock=1+block
    if(block===0||block===3)return false
  }
  part.unit.fill(-1)
  part.stripOnly=part.measureOwn=true
  return true
}
function useLocalFields(q,p,part,t,check=false){
  // A grid of twelve fields as well as twelve columns: a cheap picture sends no pieces around.
  const ref=q.part,m=ref?.fieldTiming??ref?.pullTiming,scope=p.scope??p.pullScope
  if(!scope||!m||m.seen.size!==12||!ref.outAt||t-ref.outAt>2000||ref.fills||ref.apart||
    part.apart||p.filled_||p.firsts?.length||p.gaps?.length||p.waits?.length||
    guard.spots.size||part.ids.size<12||part.ids.size>20||nodes.size>20||least(p.who)>12||
    ref.first?.node.print!==p.node.print)return
  const who=new Set()
  let threads=0
  for(const {n} of scope.boxes){
    if(who.has(n.id)||!part.ids.has(n.id)||nodes.get(n.id)!==n||!n.shares||n.print!==p.node.print||
      n.syncing||n.sock.destroyed||n.jobs.size||!mayDraw(part.who,n)||!(n.cores>0))return
    who.add(n.id);threads+=n.cores
  }
  if(who.size!==12||!who.has(p.node.id))return
  let work=m.local
  if(ref.gave)for(const x of ref.gave.values())work+=x
  // Local capacity is the sum of the actual twelve holders' thread counts.
  // Leave this path as soon as the workload no longer fits or a holder stalls.
  if(!(work>0&&work<threads*(ref.stripOnly?44:34)))return
  if(ref.stripOnly){
    if(m.worst>Math.max(130,ref.sharedWorst??0))return      // back to sharing only if the slowest strip took longer than in the shared picture this replaced
    if(ref.earlyLocal){
      if(part.blind||m.worst>56||work>=threads*30)return
      part.earlyLocal=true
    }
  }else if(m.late<2||m.idle<420){
    // A cheap camera can spend most of its time receiving other strips.
    // Require two completed, matching layouts with broad measured waits.
    // No new timer or extra order. Drop back on a jump or heavier work.
    if(part.blind||ref.blind||part.calm||ref.calm||!ref.full||ref.closed||
       work>=threads*26||m.worst>60||m.idle<84||m.waited<7)return
    const old=(ref.first.scope??ref.first.pullScope)?.boxes
    if(old?.length!==12||scope.boxes.some((b,i)=>{
      const a=old[i]
      return a.n!==b.n||a.x!==b.x||a.w!==b.w||a.left!==b.left||a.right!==b.right||
        a.y!==b.y||a.h!==b.h||a.top!==b.top||a.bottom!==b.bottom
    }))return
    part.localCandidate=true
    if(!ref.localCandidate)return
    part.earlyLocal=true
  }
  if(check)return true
  // This changes only the transient execution map. The original owner clips
  // each rectangle to its padded field. There are no foreign areas to wait for.
  part.unit.fill(-1)
  part.stripOnly=true;part.sharedWorst=ref.stripOnly?ref.sharedWorst:m.worst
  const d=polygon.stripOnly??={plans:0,entered:0,rectangles:0}
  d.plans++;d.rectangles+=part.rects.n;if(!ref.stripOnly)d.entered++
}
function splitTold(p,node,self){
  tailStrip(p,node)
  const m=p.part.due?.size??0,k=m<=32?'32':m<=64?'64':'more',S=(polygon.split??={})[k]??={n:0,machines:0,order:0,begun:0,farN:0,far:0,own:0,most:0,mostMost:0,end:0,rest:0,busy:0,self:0,selfN:0,wholeN:0,whole:0,given:0,idle:0,less:0,after:0},z=p.part.at,b=p.told;let own=0,most=0
  if(b)for(let i=0;i+12<=b.length;i+=12){const us=b.readUInt32LE(i+8);if(us===OLD||!us||p.by?.has(b.readUInt32LE(i)))continue;own+=us/1e3;if(us>most*1e3)most=us/1e3}
  if(p.kind85!=null){finish85(p,false,own,most);seat85(p,self,b)}
  // Use the existing CLOCK walk before own is divided by cores.
  const a=p.job?.screen62
  if(a){
    a.work=p.part.work62??={sum:0,max:0}
    if(p.lastFar)a.far=p.lastFar
    if(b?.length&&b.length%12===0&&b.whole>=0){a.whole=b.whole;a.own=own;a.max=most}
  }
  const begun=(p.begun??p.at)-z,far=p.lastFar?p.lastFar-z:0,end=ms()-z,rest=end-Math.max(begun,far);own/=node.cores||1
  S.n++;S.machines+=m;S.order+=p.at-z;S.begun+=begun;if(p.lastFar){S.farN++;S.far+=far}S.own+=own;S.most+=most;if(most>S.mostMost)S.mostMost=Math.round(most);S.end+=end;S.rest+=rest;S.busy+=Math.min(rest,Math.max(own,most));if(self>=0){S.selfN++;S.self+=self}
  if(b?.whole>0){const g=(p.part.gave?.get(node.id)??0)/(node.cores||1);fieldTiming(p,node,b.whole,own,g);S.wholeN++;S.whole+=b.whole;S.given+=g;S.idle+=Math.max(0,b.whole-own-g);S.less+=Math.max(0,own+g-b.whole);if(self>=0)S.after+=Math.max(0,self-b.whole)}
}
// A strip is whole: its owner's own pieces, as the machine measured them (PERI_SHARE_TELL_TILES=1).
function cutTold(q,b,i){const [x,y,w,h]=[0,2,4,6].map(k=>b.readUInt16LE(i+k)),C=polygon.cut;if(C){C.old+=w*h;C.pieces=(C.pieces??0)+1}const s=q.cutOld??=new Set();for(let r=y>>4;r<=(y+h-1)>>4;r++)for(let u=x>>4;u<(x+w)>>4;u++)s.add(r*GW+u)}
function partTold(p,node){
  const q=views_.get(p.who);if(!q)return;let sum=0,self=0;const n=p.count??0;polygon.tiles=(polygon.tiles??0)+n;polygon.moved=(polygon.moved??0)+(p.by?.size??0);q.whole=.96*(q.whole??0)+n;q.other=.96*(q.other??0)+(p.by?.size??0)
  const b=p.told;if(b)for(let i=0;i+12<=b.length;i+=12){const us=b.readUInt32LE(i+8);if(us===OLD){cutTold(q,b,i);continue}if(us&&!p.by?.has(b.readUInt32LE(i))){sum+=us/1e3;if(p.self){const [x,y,w,h]=[0,2,4,6].map(k=>b.readUInt16LE(i+k));if(!p.fresh?.some(r=>x>=r[0]&&y>=r[1]&&x+w<=r[0]+r[2]&&y+h<=r[1]+r[3]))self+=us/1e3};const bare=p.part?bareTime(node,p.part,us/1e3):us/1e3;partHeat(q,[b.readUInt16LE(i),b.readUInt16LE(i+2),b.readUInt16LE(i+4),b.readUInt16LE(i+6)],bare,node);if(b.readUInt32LE(i+4)===0x80020)dearSeen(p.who,(0x800000|(b.readUInt16LE(i+2)/8)<<6|b.readUInt16LE(i)/32)>>>0,bare,ms())}}
  // cfg.poly.learn (off by default): a machine's speed was only learnt from the pieces it drew for others (partOver). A field machine whose polygon lies inside its own field draws none, so its
  // speed stayed what it was, however late it came, and it got too much work again and again. Its own pieces say it as well; what it took over from others (p.fresh) does not count.
  if(p.part.calm&&p.begun>p.part.at){const v=Math.min(60,p.begun-p.part.at);node.beginLate=node.beginLate===undefined?v:.8*node.beginLate+.2*v}
  if(p.self&&self>1){const want=p.part.due.get(node.id)??0,had=Math.max(0,(p.begun??p.at)-p.part.at)+self/node.cores;if(want>1){if(p.part.calm&&had>1){node.paceNow=Math.log(had/want)-Math.log(node.partPace??1);node.paceDue=want}measuredPace(node,want/had);polygon.learnt=(polygon.learnt??0)+1}}
  const l=p.part.last;l.set(node.id,Math.max(sum/node.cores,l.get(node.id)??0));q.real=new Map([...(q.real??[]),...[...l].map(([id,v])=>[id,meanEnd(q.real?.get(id),p.part.at,v,p.part.steady)])])
}
// A machine is through with its units, or lost: what it did not draw goes back to the strips' owners, and its real time says how fast it is.
// ---- Some machines are connected and take every order, but nothing of theirs comes before the picture closes (live 24 Dec: 14 of 124 in 92 to 100 % of their orders, always the same ones). Their places then stay old in one
// picture after the other. Judged is only against the middle of all machines: a slow spell of the whole fleet puts nobody out, and never more than a quarter is out at the same time.
// Out means: no work anybody sees, one piece every PROBEMS that another machine draws as well. Five of them in a row in time, and it is back.
const SILENTLAST=30,PROBEMS=2000,PROBES=5,silent_=polygon.silent={now:0,most:0,out:0,back:0,probes:0,timely:0,mid:0,midEmpty:0,weighted:0}
function brought(h){
  if(h.judged_||h.desk||h.race||h.solo||!h.size_)return;h.judged_=true;const n=h.node,x=1-h.units.size/h.size_,r=n.brings??={l:[],share:undefined}
  r.l.push(x>0?0:1);if(r.l.length>SILENTLAST)r.l.shift();r.share=r.share===undefined?x:.92*r.share+.08*x
}
// The same for machines that answer, but slowly: what an order took on their own clock against what its pieces cost, the middle one of the last ten orders. Each order counts against the middle machine
// of the SAME picture. A slow machine gets less work by its speed (partPace); only one more than four times slower gets none, and one piece every ten seconds to try. Two of those in a row at 2.5 times or better, and it is back.
// Orders of fewer than 8 pieces say nothing. An order of more than a second is a stall: the machine is measured anew, from 5 s later on. Three such orders in a row are no stall but its speed.
const SLOWMS=10000,SLOWOUT=4,SLOWBACK=2.5,STALL=1000,AFTER=5000,needOf=n=>n.needs.map(x=>x[0]).sort((a,b)=>a-b)[n.needs.length>>1]
function needed_(h){if(h.race||h.again||h.desk||h.solo||!(h.sum_>0)||!(h.cost_>0))return;const n=h.node,t=ms();
  if(t-h.sent>STALL){n.stalls_=(n.stalls_??0)+1;if(n.stalls_<3){n.needs=undefined;n.needFrom=t+AFTER;silent_.stalls=(silent_.stalls??0)+1;return}}else{n.stalls_=0;if(t<n.needFrom)return}
  if(h.size_<8)return;const l=n.needs??=[];l.push([h.sum_/h.cost_,h.code_,h.part.who+':'+h.part.no]);if(l.length>10)l.shift()}
// How many times slower than the middle machine of the same pictures; 0: too few of them to say.
function besideOthers(all){
  const by=new Map();for(const n of all)for(const x of n.needs??[]){const l=by.get(x[2]);if(l)l.push(x[0]);else by.set(x[2],[x[0]])}
  for(const [k,l] of by)by.set(k,l.length>=8?l.sort((a,b)=>a-b)[l.length>>1]:0)
  return n=>{const l=[];for(const x of n.needs??[]){const m=by.get(x[2]);if(m>0)l.push(x[0]/m)}return l.length>=8?l.sort((a,b)=>a-b)[l.length>>1]:0}
}
const emptyOf=n=>{let k=0;for(const v of n.brings.l)k+=v;return k/n.brings.l.length}
let judgedAt=-1e9
function judgeSilent(t){
  if(t-judgedAt<500)return;judgedAt=t
  const all=[...nodes.values()].filter(n=>!n.sock.destroyed&&n.shares),known=all.filter(n=>!n.probe&&n.brings?.l.length>=10);if(known.length<8)return
  const mid=l=>l.sort((a,b)=>a-b)[l.length>>1],E=silent_.midEmpty=mid(known.map(emptyOf)),B=silent_.mid=mid(known.map(n=>n.brings.share))
  let out=all.filter(n=>n.probe).length;const room=Math.floor(all.length/4),l=known.filter(n=>n.brings.l.length>=SILENTLAST&&emptyOf(n)>.9&&emptyOf(n)>E+.4).sort((a,b)=>emptyOf(b)-emptyOf(a)||a.brings.share-b.brings.share)
  for(const n of l){if(out>=room)break;n.probe={ok:0,next:t};out++;silent_.out++}
  const paid=all.filter(n=>!n.probe&&n.needs?.length>=10&&new Set(n.needs.map(x=>x[1])).size>=3)
  if(paid.length>=8){silent_.need=mid(paid.map(needOf));const times=besideOthers(all),far=new Map(paid.map(n=>[n,times(n)]));for(const n of paid.filter(n=>far.get(n)>SLOWOUT).sort((a,b)=>far.get(b)-far.get(a))){if(out>=Math.min(room,paid.length>>2))break;n.probe={ok:0,next:t+SLOWMS,slow:true,far:far.get(n)};out++;silent_.slowOut=(silent_.slowOut??0)+1;(silent_.slowNow??={})[n.id]=+far.get(n).toFixed(1)}}
  let k=0;for(const n of known)if(!n.probe){n.timely_=B>0?Math.max(.25,Math.min(1,n.brings.share/B/.8)):1;if(n.timely_<1)k++}silent_.weighted=k      // up to a fifth below the middle is scatter
  silent_.now=out;silent_.most=Math.max(silent_.most,out)
}
const timely=n=>n.timely_??1
function probeOrders(part){
  if(part.nobody||part.closed)return;const t=ms(),one=part.first,R=part.rects;let codes=null
  for(const n of nodes.values()){
    const due_=n.probe??n.trial;if(!due_||due_.next>t||n.sock.destroyed||n.syncing||n.jobs.size||n.help||n.partNext||n.partNow&&!n.partNow.race&&!n.partNow.again||!n.shares||n.print!==one.node.print||!fits_(n,part)||!mayDraw(part.who,n))continue
    if(!codes){codes=[];for(let i=0;i<R.n;i++)if(part.unit[i]>0)codes.push(R.code[i]);codes.sort((a,b)=>(part.cost.get(a)??0)-(part.cost.get(b)??0));if(!codes.length)return}
    const c=codes[Math.min(codes.length-1,(codes.length>>1)+(silent_.probes%16))]      // of middling cost; somebody else draws it for the picture
    if(guardSplit(part,[c]))continue
    due_.next=t+(n.probe?n.probe.slow?SLOWMS:PROBEMS:n.trial.wait);silent_.probes++
    const batch=nextNumber(),o=Buffer.concat([one.packet,words([1]),words([c])]);o.writeUInt32LE(batch,4);o.writeUInt32LE(105,16);o.writeUInt32LE(0,764);o.writeUInt32LE((1920<<12|1080)>>>0,768)
    const h={part,area:true,wide:true,who:part.who,node:n,cells:new Map(),left:0,sent:t,batch,units:new Set([c]),due:[],alone:true,race:true,probe:true};endedNow(n.partNow,'byOrder');helps.set(batch,h);n.partNow=h;sharing.lists++;sharing.handed++
    passOrder(n.sock,o,n)
  }
}
// A promise of another share belongs to one camera and one live socket.
// The measured start is used for this player's next plan only.
const retried_=polygon.retried={sent:0,back:0,late:0,invalid:0,retired:0}
function motionTrials(q,p,seat,t,skip){
  const before=q.part
  if(skip||!before||!p.job?.frameStamp||!q.held){
    q.retries?.clear()
    return
  }
  const m=q.retries??=new Map()
  for(const [id,e] of m)if(!seat.includes(e.n)||e.n.sock!==e.sock||e.sock.destroyed||e.who!==p.who)m.delete(id)
  for(const n of seat){
    if(before.due?.get(n.id)!==0||n.probe||n.trial||!before.cohort?.has(n)){
      m.delete(n.id);continue
    }
    const e=m.get(n.id)
    if(!e)m.set(n.id,{n,sock:n.sock,who:p.who,next:t,wait:500,open:0})
    else if(e.ready!=null&&t>e.until){e.ready=undefined;e.next=t}
  }
  return m.size?m:null
}
function testPiece(part,n,p){
  const e=part.retry?.get(n.id)
  if(!e||e.n!==n||e.who!==p.who||e.sock!==n.sock||e.open||e.ready!=null||
    e.next>ms()||n.probe||n.trial||n.syncing||n.sock.destroyed||p.past||
    !p.job?.frameStamp||!part.first.job?.frameStamp||!p.job.frameStamp.equals(part.first.job.frameStamp)||
    part.closed||part.outAt||part.stripOnly||part.apart||part.due.get(n.id)!==0||
    part.unit.includes(n.id)||!fits_(n,part))return
  const R=part.rects,l=[]
  for(let i=0;i<R.n;i++)if(part.unit[i]>0&&(R.x[i]>=p.x1||R.x[i]+R.w[i]<=p.x0||
      R.y[i]>=p.y1||R.y[i]+R.h[i]<=p.y0))l.push(R.code[i])
  if(!l.length)return
  l.sort((a,b)=>(part.cost.get(a)??0)-(part.cost.get(b)??0))
  const code=l[l.length>>1]
  if(!guardSplit(part,[code]))return {e,code}
}
function motionReply(h,c,b,n){
  if(h.told_||h.node!==n||!h.units.has(c)||b.length<16)return
  const [x,y,w,height]=rectOf(c),flags=b.readUInt32LE(8),data=b.subarray(16)
  const bytes=w*height*(flags&HALF?1.5:3)
  const ok=(flags>>>24)===0x41&&glwRead(data,bytes,x,y,w,height)!==false
  if(!ok||b.readUInt32LE(4)!==h.batch||(flags&0xffffff)!==c){retried_.invalid++;retryOver(h);return}
  h.units.delete(c)
  retryOver(h,b.readUInt32LE(12)/1000)
}
function retryOver(h,draw){
  if(h.told_)return
  h.told_=true
  const e=h.retry,n=h.node,t=ms()
  if(e.open!==h.batch||views_.get(h.who)?.retries?.get(n.id)!==e||
    e.n!==n||e.sock!==n.sock||n.sock.destroyed||nodes.get(n.id)!==n){retried_.retired++;return}
  e.open=0
  const elapsed=t-h.sent-Math.max(0,Math.min(60,n.partWay??10))
  if(draw!=null&&!h.units.size&&elapsed<=200&&!h.part.closed&&!h.part.outAt){
    e.ready=Math.max(0,elapsed-draw);e.until=t+1200;e.wait=500;retried_.back++
  }else{e.next=t+e.wait;e.wait=Math.min(8000,2*e.wait);retried_.late++}
}
function probeOver(h,inTime){
  if(h.retry)return retryOver(h)
  const n=h.node;if(!n.probe)return trialOver(h);if(h.told_)return;h.told_=true;const slow=n.probe.slow;if(slow?!(h.cost_>0&&h.sum_>0&&h.sum_/h.cost_<=SLOWBACK*silent_.need):!inTime){n.probe.ok=0;return}
  silent_.timely++;if(++n.probe.ok<(slow?2:PROBES))return
  if(slow){n.needs=undefined;delete silent_.slowNow?.[n.id];n.partPace=Math.max(.3,Math.min(1,silent_.need*h.cost_/h.sum_))}      // with the speed it showed there
  n.probe=undefined;n.brings=undefined;n.timely_=.5;silent_.back++;silent_.now--      // begins with half of the usual work; the next ten orders say how much it really gets
}
function partOver(h,lost85=false){
  if(h.guards_)for(const [,l] of h.guards_)guard.free(l,h.node,ms(),h.units.size<h.size_)
  if(h.desk)return sliceOver(h)
  if(h.kind85!=null)finish85(h,lost85)
  helps.delete(h.batch);const n=h.node,rest=[];if(h.race){if(h.probe)probeOver(h,!h.part.closed);if(n.partNow===h){n.partNow=null;partSend(n);statesOver(n);partRace(n,h.part)}return}      // whoever was raced against still owes these pieces
  if(h.stopped){
    if(n.partNow===h){n.partNow=null;partSend(n);statesOver(n)}
    return
  }
  for(const c of h.units)if(!h.part.full||partOwners(h.part,c).length)rest.push(c)
  // What the plan expected against what the machine needed; the next layout compares the machines with each other.
  if(!rest.length&&!h.again){brought(h);needed_(h);paceNote(h,false);n.partFar=0;n.partBroke=.8*(n.partBroke??0);let want=h.part.due.get(n.id)??0;if(h.units.size){let w=0;for(const c of h.units)w+=h.part.cost.get(c)??0;want-=w/(n.cores*(n.partPace??1))}const had=h.alone?ms()-h.sent:h.part.last.get(n.id)??0;if(want>1&&had>1)measuredPace(n,want/had)}
  if(n.partNow===h){n.partNow=null;partSend(n);statesOver(n)}
  if(h.pull){
    h.part.pull?.active.delete(h)
    if(rest.length){hand85(h.part,5,rest.length);releasePull(h.part,rest)}
    runPull(h.part)
  }else if(rest.length){hand85(h.part,8,rest.length);partAgain(h.part,rest,n)}
  if(h.alone&&!rest.length)partRace(n,h.part)
}
// Machines are not equally quick, and which one is slow changes: whoever is through also draws what the latest machine still owes, from the end of its list (it works from the front).
// Both draw, the first answer counts, no piece gets more than one second copy. An order for the next picture always goes first and ends the race.
const partRace=(n,part)=>calmly(()=>{
  if(partTake(n))return
  if(pendingPulls.size)for(const p of pendingPulls)runPull(p)
  if(!part.pull?.active.size)raceNow(n,part)
})()      // also called when a machine is through or gone: an error there would cut off a machine or end the gateway
// Copies because of time overdue: orders, pieces, their planned thread-ms, pieces a strip took, pieces that came second and what they took. The rest was broken off by the next order.
const overdue_=polygon.overdue={orders:0,pieces:0,plannedMs:0,won:0,lost:0,lostMs:0}
// At most a tenth of the picture's planned thread time.
function overRoom(part){if(part.overLeft===undefined){let w=0;for(const v of part.cost.values())w+=v;part.overLeft=.1*w}return part.overLeft}
// At most one timer belongs to each picture. Stop when no live strip needs copies.
function stopRace(part){
  if(part.raceClock!=null){clearTimeout(part.raceClock);part.raceClock=null}
}
// One strip alone is still open: its machine may stand still for seconds, so copies of its own pieces go out for as long as it is open, not only within the picture's patience.
function soleStrip(part){let n=0;for(const p of open.values())if(p.part===part&&++n>1)return false;return n===1}
function wantsRace(part,t){
  return cfg?.poly?.race!==false&&!part.closed&&!part.outAt&&part.wait?.size>0&&
    (t-part.at<=part.patience||soleStrip(part))&&!partEnded(part)
}
function raceLater(part){
  if(part.raceClock!=null||!part.full||!wantsRace(part,ms()))return
  part.raceClock=setTimeout(calmly(()=>{
    part.raceClock=null
    const t=ms()
    if(!wantsRace(part,t)||!part.full||here(part.who)===false)return
    for(const n of freeFor(part,t,null,soleStrip(part)))partRace(n,part)
  }),20)
}
// A strip's own pieces have no order of their own, so nobody can be raced for them above. When at most two strips of the picture are still open and one of them has all
// foreign pieces but is clearly behind its plan, quick free machines draw its own pieces as well, at most OWNSHARE ms per helper for this picture. The first copy counts: the
// drawing program takes one from outside for its own rectangles too. Two strips open: from the end of its list, out of the same tenth (overRoom). One strip open: its machine
// may stand still, and it holds the dearest pieces, it began with them. So the dearest first and all of them, each once.
const OWNLATE=100,OWNSHARE=60,ownRaces_=polygon.ownRaces={orders:0,pieces:0,plannedMs:0,sent:0,late:0}
// Own work stays optional. Only another copy of this exact order can enter its strip.
function liveTarget(p,part){
  const one=part.first,m=p.node,s=p.job?.frameStamp
  return !part.closed&&!part.outAt&&part.full&&!part.fills&&!part.stripOnly&&
    p.part===part&&p.frame===part.frame&&p.pic===part.pic&&p.who===part.who&&
    p.fields===one.fields&&p.world===one.world&&s&&one.job?.frameStamp&&s.equals(one.job.frameStamp)&&
    !p.past&&!p.other&&!p.later&&!p.filled_&&!p.repeat85&&
    open.get(p.batch)===p&&m.jobs.get(p.batch)===p.job&&nodes.get(m.id)===m&&
    inlineStopMarks.has(m.realPrint??m.print)&&!m.syncing&&!m.sock.destroyed
}
function raceOwn(n,part,now,raced,way){
  if(!part.full||part.fills||part.stripOnly||!n.shares||n.queue?.length||n.partMute||
     n.skipUntil>now||!may(n,now)||!fits_(n,part)||here(part.who)===false)return false
  const l=[];for(const p of open.values())if(p.part===part){l.push(p);if(l.length>2)return true}
  let wait=false,late=null,most=0
  for(const p of l){
    if(!liveTarget(p,part))continue
    if(p.away?.size&&l.length===1){wait=true;continue}      // its foreign pieces first
    if(p.node===n||p.past||p.filled_||p.later||p.away?.size||!p.risk_?.size||p.node.sock.destroyed||p.node.print!==n.print)continue
    const due=part.due.get(p.node.id)??0,over=now-p.at-Math.max(1.5*due,due+OWNLATE)
    if(over<0){wait=true;continue}
    if(!late||over>most){late=p;most=over}
  }
  if(!late)return wait
  const last=l.length===1,v=n.cores*(n.partPace??1),units=[]
  const used=part.ownTime??=new Map(),prior=used.get(n.id)??0
  if(!(v>0)||prior>=OWNSHARE)return wait
  let mine=0
  for(const c of [...late.risk_].sort((a,b)=>(last?-1:1)*((part.cost.get(a)??0)-(part.cost.get(b)??0)))){
    const k=part.cost.get(c)??0
    if(raced.has(c)||part.guarded?.has(c)||!(k>0))continue
    if((!last&&mine+k>overRoom(part))||prior+(mine+k)/v>OWNSHARE)continue
    units.push(c);mine+=k
  }
  if(!units.length)return wait
  for(const c of units)raced.add(c)
  used.set(n.id,prior+mine/v)
  if(!last)part.overLeft-=mine
  ownRaces_.orders++;ownRaces_.pieces+=units.length;ownRaces_.plannedMs+=Math.round(mine)
  n.partNext={part,units:unitCost(part,units),race:true,mine:late};partSend(n)
  return true
}
// Such a copy goes to its strip alone. Nobody else waits for it, and the cost map learns nothing from it.
function ownLanded(h,code,packet,node){
  if(!h.units.delete(code)){polygon.wrong++;return}
  const p=h.mine,s=p.node.sock
  if(!liveTarget(p,h.part)||p.node.print!==node.print||p.away?.size||!p.risk_.has(code)||
     nodes.get(node.id)!==node||node.sock.destroyed||node.syncing||
     h.node!==node||helps.get(h.batch)!==h||packet.readUInt32LE(4)!==h.batch){
    ownRaces_.late++;return
  }
  const data=packet.subarray(16),[x,y,w,rows]=rectOf(code),word=packet.readUInt32LE(8),half=word&HALF,pack=word&PACK,plain=half?3*w*rows/2:3*w*rows
  if((word>>>24)!==0x41||(word&0xffffff)!==code||glwRead(data,plain,x,y,w,rows)===false){polygon.wrong++;return}
  acceptedState(node);loadPiece(p,p.batch,node.id,(code|half|pack)>>>0,data);unload(s);ownRaces_.sent++
}
function raceNow(n,part){
  const now=ms()
  if(!wantsRace(part,now)||n.probe||n.partNow||n.partNext||n.jobs.size||n.help||n.syncing||n.sock.destroyed||!mayDraw(part.who,n))return
  // The actual recipients were recorded when their orders were sent. An empty
  // or closed field cannot win a new race. A helper's units only shrink by deletion.
  if(!part.wait?.size||part.apart&&part.expect.has(n.id))return
  const raced=part.raced??=new Set(),pace=x=>x.cores*(x.partPace??1),way=Math.min(60,n.partWay??10)
  const wanted=c=>{
    if(raced.has(c))return false
    const l=part.wait.get(c)
    if(l)for(const p of l)if(open.get(p.batch)===p&&p.part===part&&p.away?.has(c))return true
    return false
  }
  const quick=(n.partPace??1)>=.5&&part.due.get(n.id)>0
  if(now-part.at>part.patience){if(quick&&raceOwn(n,part,now,raced,way))raceLater(part);return}      // past the patience only for the last strip's own pieces
  let best=null,most=way+10,pending=false
  for(const h of helps.values()){
    if(h.part!==part||h.race||h.desk||h.solo||h.node===n||!h.units.size)continue
    if(h.remainingCount!==h.units.size){
      let sum=0;for(const c of h.units)sum+=part.cost.get(c)??0
      h.remainingCount=h.units.size;h.remainingWork=sum
    }
    const w=h.remainingWork,v=pace(h.node),normal=w/v
    const over=quick&&overRoom(part)>0?now-h.sent-(part.due.get(h.node.id)??Infinity):-Infinity
    let at=normal
    for(const c of h.units){
      if(!wanted(c))continue
      const k=part.cost.get(c)
      if(quick&&k>0&&k<=overRoom(part)){
        pending=true
        at=Math.max(at,over)
        break
      }
      if(!quick||overRoom(part)<=0)break
    }
    if(at>most){
      for(const c of h.units)if(wanted(c)){most=at;best={h,w,v,late:at>normal,over};break}
    }
  }
  if(!best){if(quick&&raceOwn(n,part,now,raced,way))pending=true;if(pending)raceLater(part);return}
  const units=[],late=best.late
  let mine=0,left=best.w
  for(const c of [...best.h.units].reverse()){
    if(!wanted(c))continue
    const k=part.cost.get(c)??0
    if(late&&(!(k>0)||mine+k>overRoom(part)))continue
    if(units.length&&way+(mine+k)/pace(n)>Math.max(left/best.v,best.over))break
    units.push(c);mine+=k;left-=k;raced.add(c)
  }
  if(!units.length)return
  if(late){
    part.overLeft-=mine
    overdue_.orders++;overdue_.pieces+=units.length;overdue_.plannedMs+=Math.round(mine)
  }
  polygon.races=(polygon.races??0)+1;polygon.racePieces=(polygon.racePieces??0)+units.length;n.partNext={part,units:unitCost(part,units),race:true,over:late};partSend(n)
}
// The areas found, dearest first: outline, all thread-ms in it, and how dear a unit is against the middle of the picture. The cheap ones are left out.
function zones(l){
  if(!l.cost)return undefined
  if(!l.region)return undefined
  const by=new Map();for(let i=0;i<UN;i++){const z=by.get(l.region[i])??{n:0,w:0};z.n++;z.w+=l.cost[i];by.set(l.region[i],z)}
  const mean=l.cost.reduce((a,b)=>a+b,0)/UN,list=[...by].filter(([,z])=>z.w/z.n>1.25*mean).sort((a,b)=>b[1].w-a[1].w).slice(0,24),cells=new Int16Array(GW*GH);for(let i=0;i<cells.length;i++)cells[i]=l.region[((i/GW|0)>>1)*UX+((i%GW)>>3)]
  return list.flatMap(([id,z])=>{const o=outline(cells,id);return o.length?[{points:o[0],work:Math.round(z.w),times:Math.round(10*z.w/z.n/mean)/10}]:[]})
}
/** For the page: heat per cell, polygons and the choice of machines, or null. */
function scaleOf(q,now){const t=ms(),s=q.scale,d=s?Math.max(0,t-s.t):0;q.scale={t,v:s?s.v+(now-s.v)*(1-Math.exp(-d/(now>s.v?150:3000))):now};return q.scale.v}
export function polyView(who){
  const q=views_.get(who),l=q?.plan;if(q)q.seen=ms();if(!l)return null
  const heat=cfg?.poly?.part&&q.learned?(q.settled?.n?q.settled:q.learned).out:q.heat;const top=scaleOf(q,Float32Array.from(heat).sort()[Math.floor(.98*(heat.length-1))]||1),data=Buffer.from(Uint8Array.from(heat,x=>Math.min(255,Math.round(255*x/top)))).toString('base64')
  return {heat:{cell:CELL,w:GW,h:GH,top:Math.round(100*top)/100,data},areas:l.areas.map((a,i)=>[a,l.machines[a.m??i]?.id??'no machine']).filter(([a])=>a.points.length>=6).map(([a,id])=>({id,ms:a.ms===null||!q.real?.has(id)?null:Math.round(q.real.get(id).ms),planned:a.ms===null?null:Math.round(a.ms),points:a.points})),zones:zones(l),
    plan:{drawn:cfg.poly?.draw!==false,over:Math.round(100*(q.over??0)),machines:l.machines.length,least:q.least,most:cfg.poly?.part?MOST:cfg.poly?.most??24,now:Math.round(Math.max(0,...[...q.strips.keys()].map(k=>usual.get(k)??0))),next:Math.round(q.next),solve:Math.round(10*q.solve)/10,at:q.number,moved:Math.round(100*(q.other??0)/Math.max(1,q.whole??0))}}
}

export {WHO}
