import {acceptsProof,canRepeat,frameStats} from './bank-frame-state.mjs'
import {sourceOf,referenceHeader,committed,abandoned,references} from './avc-reference.mjs'
frameStats.video=references
import {statesFor,drawsSame,drawnBus} from './solverbus.mjs'
import {worldSecond} from './clock.mjs'
import {servingNodes,standbyHelpers,beginDelivery,sentStrip} from './bank-render-routing.mjs'
/** Independent spatial reference chains. A VM emits its region as soon
 * as it finishes. There is no frame gather or transcode at this server.
 * A slow decoder is bounded by the browser's complete-camera ACK.
 */
import {makeBanks,readyBank,acquire} from './interleave.mjs'
import {windowReady,queueWindow,flushWindows,releaseWindow} from './window-pool.mjs'
import {canOverlap,beginShot,finishCut,hold} from './overlap.mjs'
import {randomBytes} from 'node:crypto'
import {preparePorts} from './edge.mjs'
import {allowance} from './credits.mjs'
import {uniqueCities} from './city-unique.mjs'
import {performance} from 'node:perf_hooks'
import {paceVideo} from './video-pace.mjs'
import {chooseHalf,noteHalf,halfView,halfRegion} from './half.mjs'
import {admit,completeBand,repackLease} from './elastic.mjs'
import {limitTeams,shown,ownMachines} from './team-limits.mjs'
import {safe,drawsPolygons,stripState,rememberFields,phase62} from './share.mjs'
import {pages as holePages} from './holes.mjs'
import {helpers} from './helpers.mjs'
import {selectSupply} from './supply.mjs'
import {calibration,estimateJobs,tailPlan} from './fresh.mjs'
import {paths} from './transit.mjs'
import {renderRegions,renderEarly,nodes as physicalNodes,canDraw} from './pool.mjs'
import {rescuePolicy,chooseRegionOwner,raceRegionJob} from './rescue.mjs'
import {makeRepair} from './repair.mjs'
import {planTeams,applyTeam} from './teams.mjs'
import {windows,paddedRegion,crop,mosaic,unfold,regionLimit,gridFor} from './windows.mjs'
import {prepareEdges,shotEdges,sampleEdge,trimEdges} from './flex.mjs'
import {repartition} from './reshape.mjs'
import {rebalance} from './balance.mjs'
import {field,grow,enlarge} from './overscan.mjs'
import {cityAt,spreadCities,warmed} from './city-commands.mjs'
import {cityTrace} from './city-job-trace.mjs'
const now=()=>performance.now()
// Numeric totals on the existing health snapshot only. Times accumulate
// in microseconds. The two weak keys are a layout and one dispatched view.
const screens62=new WeakMap(),shots62=new WeakMap()
const micros62=x=>Math.round(Math.max(0,x)*1000)
function plus62(k,n=1){
  const next=phase62[k]+n
  if(Number.isSafeInteger(next)&&next>=0)phase62[k]=next
  else fault62()
}
function fault62(){if(phase62.errors<Number.MAX_SAFE_INTEGER)phase62.errors++}
function bin62(m,t){
  const n=Math.floor((t-m.at)/1000)
  if(n>0){
    const low=n>1?0:m.complete
    phase62.lowest=phase62.seconds?Math.min(phase62.lowest,low):low
    plus62('seconds',n);plus62('frames',m.complete);plus62('empty',n-(m.complete>0?1:0))
    m.at+=1000*n;m.complete=0
  }
}
function begin62(r,v,start){
  try{
    if(!r?.live||r.ports||r.banks||!Number.isInteger(r.count)||r.count<1)return
    const t=now()
    let m=screens62.get(r)
    if(!m||m.run!==r.run)screens62.set(r,m={run:r.run,at:t,complete:0})
    bin62(m,t);plus62('started')
    shots62.set(v,{m,start,entry:t,n:r.count,frame:v.frame,seen:new Set(),owners:new Map(),work:new Set(),
      cpu:0,cores:0,load:0,raw:0,own:0,maxOwn:0,setup:0,send:0,phase:0,clocks:0,
      backup:0,contested:0,buffer:0,unknown:0})
  }catch{fault62()}
}
function sent62(item,stat,tile,header,output,before){
  try{
    const t=now(),{r,v,s}=item,f=shots62.get(v),i=s.index
    if(!f||!output||tile.detached||f.m!==screens62.get(r)||f.m.run!==r.run||f.n!==r.count||v.frame!==f.frame||
       !r.live||tile.undrawn||header.shard.half||!Number.isInteger(i)||i<0||i>=f.n||f.seen.has(i))return
    f.seen.add(i)
    const k=f.seen.size,a=stat.screen62,p=a&&stat.phase
    f.first??=t
    if(k===Math.ceil(f.n/2))f.middle=t
    if(k===f.n-1)f.penult=t
    f.send+=t-before
    if(Number.isSafeInteger(output.bufferedAmount))f.buffer=Math.max(f.buffer,output.bufferedAmount)
    if(header.shard.race)f.contested++
    if(header.shard.rescueStart!=null)f.backup++
    if(a){
      f.raw+=tile.ms
      if(a.work)f.work.add(a.work)
      if(a.whole!=null){f.clocks++;f.own+=a.own;f.maxOwn=Math.max(f.maxOwn,a.max)}
    }else f.unknown++
    if(p&&Number.isFinite(p.cpu)&&stat.cores>0){
      f.phase++;f.cpu+=p.cpu;f.setup=Math.max(f.setup,p.setup)
      if(!f.owners.has(stat.id))f.cores+=stat.cores
      const used=(f.owners.get(stat.id)||0)+p.cpu/stat.cores
      f.owners.set(stat.id,used);f.load=Math.max(f.load,used)
    }
    if(k!==f.n)return
    shots62.delete(v)
    const {m}=f,us=micros62,add=plus62
    bin62(m,t);add('complete')
    if(!Number.isSafeInteger(f.frame)||f.frame<=(m.frame??-1)){add('stale');return}
    m.frame=f.frame;m.complete++
    if(m.last!=null){
      const gap=us(t-m.last)
      add('gaps');add('gap',gap);phase62.maxGap=Math.max(phase62.maxGap,gap)
      if(gap<=1000000)add(gap<=33000?'g33':gap<=66000?'g66':gap<=125000?'g125':gap<=250000?'g250':gap<=500000?'g500':'g1000')
    }
    m.last=t
    add('strips',k);add('races',f.contested);add('wins',f.backup)
    add('age',us(t-f.start));add('first',us(f.first-f.start));add('middle',us(f.middle-f.start))
    add('last',us(t-(f.penult??t)));add('writes',us(f.send))
    phase62.maxBuffer=Math.max(phase62.maxBuffer,f.buffer)
    if(f.phase===k){add('cpuN');add('cpu',us(f.cpu));add('pooled',us(f.cpu/f.cores));add('fixed',us(f.load));add('setupMax',us(f.setup))}
    if(!f.unknown){add('rawN');add('raw',us(f.raw))}
    if(f.clocks===k){add('clockN');add('own',us(f.own));add('maxOwn',us(f.maxOwn))}
    if(f.work.size){
      let sum=0,max=0
      for(const w of f.work){sum+=w.sum;max=Math.max(max,w.max)}
      add('helpN');add('help',us(sum));add('maxHelp',us(max))
    }
    if(!a)return
    const prep=a.pass-a.start
    add('tailN');add('entry',us(f.entry-f.start));add('issue',us(a.start-f.entry));add('plan',us(prep))
    add('rtt',us(stat.rtt));add('service',us(stat.ms));add('encode',us(tile.encode))
    add('assembly',us(before-a.received));add('write',us(t-before))
    if(a.far!=null){add('farN');add('afterFar',us(a.received-a.far))}
    if(p&&Number.isFinite(p.cpu)){add('phaseN');add('setup',us(p.setup));add('tailCPU',us(p.cpu));add('pending',p.pending)}
    if(p?.pre&&p.post){
      add('spanN');add('preLo',us(p.pre[0]-prep));add('preHi',us(p.pre[1]-prep))
      add('postLo',us(p.post[0]));add('postHi',us(p.post[1]))
    }
  }catch{fault62()}
}
const joins=new Map()
let generation=0
function signal(c,message){
  if(c.socket.readyState===1)c.socket.send(JSON.stringify(message))
}
function confirm(c,r){
  signal(c,{regionReady:{run:r.run,count:r.count}})
}
export function deactivate(c,notify=false,reason='retired'){
  const r=c.tiles
  if(!r)return
  if(r.banks)releaseWindow(r)
  c.tiles=null
  r.live=false
  r.begin=null;r.open?.()
  clearTimeout(r.timer)
  clearTimeout(r.bridgeTimer)
  r.repair?.close()
  const links=r.links??r.parts
  for(const s of r.repair?[...links,r.repair]:links){
    if(s.ticket)joins.delete(s.ticket)
    // A close from an older layout must never retire the new one.
    if(s.index&&s.socket&&s.socket!==c.socket){
      s.socket.off('close',s.closed)
      s.socket.terminate()
    }
  }
  c.resetLane=true
  if(notify)signal(c,{retired:r.run,regionReason:reason})
}
function resuming(cfg){
  return cfg.resumeRegions===true&&cfg.patientJobs===true&&cfg.directDepth===1&&cfg.regionDepth===1
}
function clearOfDirect(n){
  return !n.jobs.size||![...n.jobs.values()].some(j=>
    j.direct&&j.tiles?.some(q=>!q.w&&q.h>=1080))
}
export function eligibleRegions(workers,cfg){
  const pool=workers.filter(n=>canDraw(n,cfg)&&n.regions&&!n.syncing&&!n.sock.destroyed&&
    (!cfg.regionMask?.length||cfg.regionMask.includes(n.id))&&(!cfg.mask?.length||cfg.mask.includes(n.id)))
  if(!resuming(cfg))return pool
  // A full AVC order can remain in the physical FIFO after the viewer
  // switches to regional streams. Do not send a new crop behind that order.
  const usable=pool.filter(clearOfDirect)
  return usable.length>=12?usable:pool
}
// Only an activated, elastic layout may bypass an obsolete direct order.
// The original job still owns its timer, credit and final decrement.
export function resumeRegions(c,cfg,workers){
  const r=c.tiles
  return resuming(cfg)&&r?.live&&cfg.elastic&&c.elastic&&!c.owner&&!c.side&&!c.lane&&
    c.videoPending===1&&(r.count===12||r.count===24)&&!r.banks&&!r.ports&&!r.guard&&
    eligibleRegions(workers,cfg).filter(clearOfDirect).length>=12
}
export function armRegions(c,count,cfg,workers){
  if(!Number.isInteger(count)||count<2||count>regionLimit(cfg,c))return deactivate(c,true,'disabled')
  if(!cfg.regions||!c.h264||c.codec==='jpeg'){
    deactivate(c,true,'disabled')
    return signal(c,{regionUnavailable:{count,reason:cfg.regions?'codec':'disabled'}})
  }
  if(c.tiles?.count===count&&c.tiles.live)return confirm(c,c.tiles)
  // A missed offer or incomplete handshake needs a new generation of
  // single-use tickets. Do not replay a partly consumed set.
  deactivate(c,true,'replaced')
  const dynamic=cfg.elastic&&c.elastic&&cfg.fleetPaths
  const list=paths(eligibleRegions(workers,cfg),dynamic,now())
  if(count>8&&list.some(n=>!n.windows))return signal(c,{regionUnavailable:{count,reason:'workers'}})
  if(list.length<count&&(!dynamic||list.length<2))return signal(c,{regionUnavailable:{count,reason:'workers'}})
  list.sort((a,b)=>b.cores-a.cores||a.id-b.id)
  if(cfg.regionOrder?.length===count&&list.every(s=>cfg.regionOrder.includes(s.id)))
    list.sort((a,b)=>cfg.regionOrder.indexOf(a.id)-cfg.regionOrder.indexOf(b.id))
  const run=++generation
  const parts=Array.from({length:count},(_,index)=>({index,node:list[index%list.length],socket:index?null:c.socket,waiting:0,reset:true,readyAt:now()}))
  // The number of independent CPU jobs and the number of reliable
  // transports are independent. Retain the original handshake until the
  // browser explicitly advertises logical region routing.
  const plan=cfg.layoutByCount?.[count]
  const requested=plan?.sockets??cfg.regionSockets
  const sockets=count>29?Math.min(16,Number.isInteger(requested)?requested:6):requested
  const ports=preparePorts(c,cfg,workers)
  const pathsOpened=ports?1:c.regionMux&&Number.isInteger(sockets)
    ?Math.max(1,Math.min(count,sockets)):count
  const links=parts.slice(0,pathsOpened)
  const r=c.tiles={run,count,parts,links,live:false,ready:1,ports}
  r.opened=new Promise(go=>{r.open=go})
  r.columns=plan?.cols??cfg.regionColumns
  r.guard=field(c,{...cfg,regionColumns:r.columns},list,count)
  const canSize=(cfg.partition&&c.resizeRegions&&count===6)||(cfg.cutBalance&&c.resizeTwelve&&count===12)||
    (count===24&&cfg.cutBalance?.strategy==='predictive'&&cfg.cutBalance.wide&&c.resizeTwentyFour)||
    (count>24&&cfg.cutBalance?.strategy==='predictive'&&cfg.cutBalance.wide&&
      cfg.cutBalance.evolve===true&&(count===29&&c.resizeTwentyNine||c.resizeWide))
  r.resize=!!(canSize&&!ports&&!r.guard&&!cfg.regionLead&&!cfg.regionFlow&&!cfg.regionMosaic)
  // Keep the existing single pipeline and repairs for other negotiated
  // layouts. The window is an opt-in for fixed 12-cut cameras only.
  const window=cfg.regionWindow===true
  if(cfg.regionRepair?.steer?.bySocket===true)
    r.socketRouting=!!(c.regionMux&&cfg.regionDepth===1&&!cfg.regionLead&&!cfg.regionFlow&&!cfg.regionMosaic)
  const canRepair=r.socketRouting&&r.links.length>=3&&r.links.length<count&&
    cfg.regionRepair&&typeof cfg.regionRepair==='object'&&!cfg.regionRepair.migrate
  r.banks=window&&(count!==12||r.guard||cfg.cutBalance||cfg.regionRepair&&!canRepair)
    ?null:makeBanks(c,r,list,cfg)
  r.windowed=!!(window&&r.banks)
  r.windowRepair=!!(r.windowed&&canRepair)
  r.repair=ports||r.banks&&!r.windowRepair?null:makeRepair(c,r,cfg.regionRepair)
  const joinsToIssue=links.slice(1)
  if(r.repair)joinsToIssue.push(r.repair)
  for(const s of joinsToIssue){
    s.ticket=randomBytes(24).toString('base64url')
    joins.set(s.ticket,{c,r,s})
  }
  r.timer=setTimeout(safe('join',()=>{if(c.tiles===r&&!r.live)deactivate(c,true,'joinTimeout')}),12000)
  const repair=r.repair?{...r.repair.announce,ticket:r.repair.ticket}:undefined
  signal(c,{fanout:{run,keys:links.slice(1).map(s=>s.ticket),repair,
    ...(r.resize?{resize:1}:{}),
    ...(ports?{ports:ports.links}:{}),
    ...(pathsOpened===count?{}:{count})}})
  r.ahead=links.length>1&&!ports&&!r.banks&&!r.guard?1:0      // may be drawn ahead (drawsAhead)
  if(links.length===1&&!ports)activate(c,r)
}
export function portsReady(c,id,live){
  const r=c.tiles
  if(!r?.ports||id!==r.run)return
  if(live===true){
    if(!r.live){r.ports.live=true;activate(c,r)}
    return
  }
  c.noWorker=true
  deactivate(c,true,'disconnected')
}
// THE FIRST PICTURE IS DRAWN WHILE THE PAGE OPENS ITS CONNECTIONS. That takes about .28 s in which the machines had nothing to do. Only while the page is held anyway
// (opening in main.mjs), after its first control has been received and has moved its player (steered, appliedSeq), and after it agreed to H.264. One picture per page. Its strips
// wait here for the page (r.opened); r.live stays false until the real handshake. When the hold ends without it the page is ordered the whole picture at the same moment as without
// this, and the strips stay beside it: whichever can go first goes, the other is thrown away (wholeMayGo). EARLY: an order later than that after the connection could still keep the machines busy at that moment.
const EARLY=200
export function drawsAhead(c,cfg,time){
  const r=c.tiles
  return c.opening!==undefined&&time<=c.opening+EARLY&&!!c.steered&&Number.isSafeInteger(c.appliedSeq)&&c.appliedSeq===c.seq&&!c.drewAhead&&!!r&&!r.live&&r.ahead===1&&c.h264===true&&!!(c.main??c).lateStrips&&!c.pause&&!cfg.regionLead&&cfg.regionDepth===1&&!r.parts.some(s=>s.node.syncing||s.node.sock.destroyed)
}
// Strips drawn ahead that still wait for the page do not count as pictures on the way to it.
export const besideWhole=c=>c.tiles?.ahead===2&&!c.tiles.live&&!c.tiles.shot?.released?1:0
// A whole picture ordered beside them is ready. The page is not: the whole one goes, they do not. The page is: they went or are going, and it would replace them.
export function wholeMayGo(c){
  if(c.drewAhead&&c.tiles?.live&&c.tiles.ahead===2)return false
  dropAhead(c)
  return true
}
export function dropAhead(c){
  const r=c.tiles
  if(r&&!r.live&&r.ahead){
    if(r.ahead===2){
      r.lastPlace=undefined
      for(const s of r.parts)s.reset=s.broken=true
    }
    r.ahead=0;r.begin=null;r.open()
  }
}
// How long newly opened pages take, in ms after the connection: to their agreement to H.264 and to all connections ready. Numbers only, the last 64 pages, nothing about whom.
// opened - ready = pages that never got that far, or are on their way.
export const landing={opened:0,ready:0,last:[]}
function landed(c){
  if(c.landAt===undefined)return
  const ms=t=>Math.round(t-c.landAt)
  landing.ready++;landing.last.push([c.agreedAt===undefined?-1:ms(c.agreedAt),ms(now())]);if(landing.last.length>64)landing.last.shift()
  c.landAt=undefined
}
function activate(c,r){
  landed(c)
  // Bind completed channels in one operation. Every shard still has its
  // own decoder, reference history, cumulative receipt and frame index.
  for(const s of r.parts)s.socket=r.links[s.index%r.links.length].socket
  clearTimeout(r.timer)
  c.lane=null
  c.lastImage=null
  c.encoder?.close()
  c.encoder=null
  c.pending=null
  if(r.ahead!==2)c.resetLane=true
  r.live=true
  confirm(c,r)
  r.begin?.();r.begin=null
  r.open()
}
// The primary control connection may replace its own spare. Keep the
// existing layout, AVC predecessor ledger and primary WebSockets in place.
// An increasing serial rejects delayed requests. Each replacement gets a
// new one-use ticket, scoped to this pilot and the current layout.
// A failed local AVC decoder may request the next complete IDR camera
// without retiring the player or reopening any physical link. The serial
// belongs to this pilot and current region generation only.
export function refreshRegions(c,request,t=now()){
  const r=c.tiles
  if(!request||!r?.live||!r.repair?.announce?.refresh||r.ports||r.shelter||
      c.pause||c.socket.readyState!==1||r.refresh||request.run!==r.run||
      request.serial!==(r.lastRefresh||0)+1||request.serial>4||
      t<(r.nextRefresh||0))return false
  r.refresh=r.lastRefresh=request.serial
  r.nextRefresh=t+2400
  return true
}

export function renewRegionRepair(c,request,time=now()){
  const r=c.tiles,s=r?.repair
  if(!r?.live||!s?.announce?.rearm||!request||c.socket.readyState!==1||
     request.run!==r.run||request.serial!==s.announce.serial||
     request.serial>=4||time<(s.nextRenew??0))return false
  s.nextRenew=time+300
  if(s.ticket)joins.delete(s.ticket)
  // Browser close may beat proxy close. Flush unresolved routed references
  // once and reject messages still in flight on the retiring connection.
  const prior=s.socket
  if(prior){
    prior.off('close',s.closed)
    s.close()
    s.socket=null
    if(prior.readyState<3)prior.terminate()
  }
  s.announce.serial++
  s.ticket=randomBytes(24).toString('base64url')
  joins.set(s.ticket,{c,r,s})
  signal(c,{spare:{...s.announce,ticket:s.ticket,run:r.run,count:r.count}})
  return true
}
// Preserve one pilot, the current layout and all logical AVC sequences.
// The primary channel carries the lost path until a single new socket joins.
function replaceLink(c,r,s){
  if(!s.bridge||!r.live||c.tiles!==r||r.shelter||!s.index||
     !r.repair?.bridgePrefix?.(s.index))return false
  const serial=r.repair.record.bridges
  const links=r.links||r.parts
  const dead=s.socket
  const swap=r.shelter={index:s.index,serial}
  dead.off('close',s.closed)
  // Multiple logical bands can share one physical path. All future writes
  // on it must move together until the fresh hello is accepted.
  for(const p of r.parts)if(p.index%links.length===s.index)p.socket=c.socket
  if(dead.readyState<3)dead.terminate()
  const ticket=s.ticket=randomBytes(24).toString('base64url')
  joins.set(ticket,{c,r,s,swap})
  r.bridgeTimer=setTimeout(safe('bridge',()=>{
    if(c.tiles===r&&r.shelter===swap)deactivate(c,true,'joinTimeout')
  }),5600)
  r.bridgeTimer.unref?.()
  signal(c,{replacePath:{run:r.run,index:s.index,serial,ticket}})
  return true
}
function detectClosing(c,r){
  if(c.tiles!==r||!r.live||!r.repair?.announce.bridge)return
  for(const s of r.links||r.parts){
    if(s.index&&s.bridge&&s.socket?.readyState!==1){
      s.closed()
      if(c.tiles!==r)return
    }
  }
}
export function attachRegion(socket){
  socket.on('error',()=>socket.terminate())
  const expire=setTimeout(safe('expire',()=>socket.terminate()),8000)
  socket.on('close',()=>clearTimeout(expire))
  let linked=false,repair=null
  socket.on('message',(data,binary)=>{
    if(repair){
      if(repair.socket!==socket||!repair.receive(data,binary))socket.terminate()
      return
    }
    if(linked||binary||data.length>120)return socket.terminate()
    let item,hello
    try{hello=JSON.parse(data);item=joins.get(hello.ticket)}catch{}
    if(!item||item.c.tiles!==item.r||item.s.ticket!==hello.ticket)return socket.terminate()
    if(item.swap){
      if(item.r.shelter!==item.swap||item.s.socket!==item.c.socket)return socket.terminate()
    }else if(item.s.socket)return socket.terminate()
    const {c,r,s}=item
    joins.delete(s.ticket)
    s.ticket=null
    linked=true
    clearTimeout(expire)
    s.socket=socket
    s.pong=now()
    socket.on('pong',()=>{if(s.socket===socket)s.pong=now()})
    if(s.repair){
      // The backup transport is optional. Losing it cannot retire a good
      // direct stream or hold up the initial region-ready handshake.
      repair=s
      repair.attach(socket,hello.ordered===true)
      s.closed=()=>{if(s.socket===socket)repair.close()}
      socket.once('close',s.closed)
      return
    }
    s.bridge=!!(r.repair?.announce?.bridge&&hello.bridge===true)
    s.closed=()=>{
      if(c.tiles===r&&s.socket===socket&&!replaceLink(c,r,s))deactivate(c,true,'disconnected')
    }
    socket.once('close',s.closed)
    if(item.swap){
      const links=r.links||r.parts
      for(const p of r.parts)if(p.index%links.length===s.index)p.socket=socket
      clearTimeout(r.bridgeTimer)
      r.shelter=null
      signal(c,{pathReady:{run:r.run,index:s.index,serial:item.swap.serial}})
      return
    }
    if(++r.ready===r.links.length)activate(c,r)
  })
}
export function checkRegions(c,time){
  if(!c.tiles?.live)return
  const side=c.tiles.repair
  if(side?.online()){
    if(time-side.pong>15000)side.socket.terminate()
    else if(time-side.pong>5500)side.socket.ping()
  }
  for(const s of (c.tiles.links??c.tiles.parts).slice(1)){
    if(s.socket===c.socket)continue
    if(time-s.pong>15000)return deactivate(c,true)
    if(time-s.pong>5500&&s.socket?.readyState===1)s.socket.ping()
  }
}
// ---- Never wait for the slowest strips. One record per picture, on the player's layout (r.shot): 25 ms after half of its strips are back the next picture may start.
// A strip that is still out is left out of it (shard.skip tells the page), gets no second order, and takes the newest view when it is back. Its stream keeps its own strict order.
const PATIENCE=25
function jumped(q,v){
  const d=(a,b)=>a&&b?Math.hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2]):0,was=q.cam,p=v.pos??[0,0,0];q.cam={pos:[...p],forward:v.forward&&[...v.forward],up:v.up&&[...v.up],tanHalf:v.tanHalf??0,near:v.near}
  if(!was)return true
  const m=1e6*d(was.pos,p),turn=Math.max(d(was.forward,v.forward),d(was.up,v.up),Math.abs(was.tanHalf-q.cam.tanHalf)),way=p.map((x,i)=>x-was.pos[i]),before=q.way
  const far=m>50&&m>30*(q.step??0),speed=far&&q.last>.5*m&&q.last<2*m&&way.reduce((a,x,i)=>a+x*before[i],0)*1e12>.7*m*q.last
  q.last=far?m:0;q.way=way
  if(turn>1.415||far&&!speed)return true
  q.step=m<.01?0:speed||q.step===undefined?m:.8*q.step+.2*m
  return was.near!==v.near
}
function openShot(c,r,v,cfg,bank,wake){
  if(!(c.main??c).lateStrips||bank||r.banks||r.ports||cfg.regionLead||cfg.regionDepth!==1)return r.shot=null
  // The first picture, and the first after a jump: there is nothing fitting to show in the place of a missing strip, the page waits for all.
  const all=jumped(r.lastPlace??={},v),rested=!!r.shot?.held      // the picture before was held: this one is not
  return r.shot={c,all,rested,skip:[],total:0,back:0,released:false,at:0,timer:0,half:Math.ceil(r.count/2),wake}
}
function release(shot){
  if(shot.released)return
  shot.released=true
  shot.at=now()
  clearTimeout(shot.timer)
  shot.c.waiting--
  shot.wake?.()
}
function stripBack(shot){
  if(++shot.back>=shot.total){if(shot.released)shot.wake?.();else release(shot)}
  else if(!shot.all&&!shot.timer&&shot.back>=Math.min(shot.half,shot.total))shot.timer=setTimeout(safe('release',release),PATIENCE,shot)
}
// send() counts a picture once, with its first strip. The mark lives on the picture: two teams share one row of numbers and may overtake each other.
function countFirst(shot,header){
  if(!shot)return
  header.shard.first=shot.counted?0:1
  shot.counted=true
}
// A strip that came more than TOO_LATE ms after its picture went on: its next order goes to another machine, one without a strip, and stays there for ten seconds (the same way a rescued strip stays with its rescuer).
// A discarded picture cannot produce a receipt. Do not clear any prior or later picture.
function unsent({c,r,v}){
  const g=r.gaveUp
  if(g&&c.tiles===r&&g.generation===r.renderGeneration&&g.run===r.run&&g.frame===v.frame&&g.t===v.t&&
      c.outstanding[0]?.id===v.frame)c.outstanding.shift()
}
const TOO_LATE=500
function moveLate(r,s,allowed,nodes,at){
  if(!s.tooLate)return
  s.tooLate=false
  if(s.handoff&&s.handoff.winner!==s.on)return      // a rescuer has it already
  const taken=new Set(r.parts.flatMap(p=>[p.node,p.on,p.handoff?.winner]))
  const free=allowed.filter(n=>!taken.has(n)&&readyReceiver(n,at)&&n.aside===undefined&&!n.jobs.size&&!n.syncing&&!n.sock.destroyed&&nodes.get(n.id)===n&&!(at-n.lateAt<30000))
  const n=free.find(n=>!n.partNow&&!n.partNext&&!n.queue?.length&&!n.help&&!n.partMute&&!(n.skipUntil>at))
  if(n){s.handoff={home:s.node,winner:n,until:at+10000};r.movedLate=(r.movedLate??0)+1}
}
// ---- A machine whose host leaves it almost no time ends its strip last, however few pieces it has, and the whole picture waits for it.
// Below SLOW of the usual speed for SLOWFOR ms it holds no strip: the quickest machine without one takes it. It goes on drawing pieces for others, as many as its
// speed allows (partPace), and that measures it. At WELL or more for WELLFOR ms it may hold strips again. Between the two nothing changes.
// Without a free quick machine the strip stays where it is. One strip a picture: each move costs one key picture of that strip (item.reset).
const SLOW=.3,WELL=.6,SLOWFOR=1000,WELLFOR=5000,UNSEEN=3000
// Only actual work can extend a run. Reweighting the whole team cannot qualify a receiver.
function readyReceiver(n,at){
  return n.slowAt===undefined&&n.partPace>=WELL&&at>=n.quickLast&&at-n.quickLast<UNSEEN&&n.quickLast-n.quickStart>=WELLFOR
}
function weigh(n,at){
  const v=n.partPace??1,seen=n.weighedAt
  n.weighedAt=at
  if(v<WELL||at-n.quickLast>=UNSEEN)n.quickStart=n.quickLast=undefined
  if(!(at-seen<UNSEEN))n.slowSince=n.wellSince=undefined      // nobody looked for a while: the time in between says nothing
  if(n.slowAt===undefined){
    if(v>=SLOW)n.slowSince=undefined
    else if(at-(n.slowSince??=at)>=SLOWFOR){n.slowAt=at;n.wellSince=undefined}
  }else if(v<WELL)n.wellSince=undefined
  else if(at-(n.wellSince??=at)>=WELLFOR)n.slowAt=n.slowSince=n.wellSince=undefined
}
function moveSlow(r,s,allowed,nodes,at,shot){
  const h=s.handoff?.home===s.node?s.handoff:null,on=h?h.winner:s.node
  if(on.slowAt===undefined){
    if(h&&h.home.slowAt!==undefined)h.until=Math.max(h.until,at+10000)      // its own machine is still slow: the strip stays away
    return
  }
  if(shot.movedSlow)return
  const taken=new Set(r.parts.flatMap(p=>[p.node,p.on,p.handoff?.winner])),speed=n=>n.cores*(n.partPace??1)
  let best=null
  for(const n of allowed)if(!taken.has(n)&&readyReceiver(n,at)&&n.aside===undefined&&!n.jobs.size&&!n.syncing&&!n.sock.destroyed&&
    !n.queue?.length&&!n.partNext&&!n.partNow?.units?.size&&!n.help&&!n.partMute&&!(n.skipUntil>at)&&
    nodes.get(n.id)===n&&!(at-n.lateAt<30000)&&(!best||speed(n)>speed(best)))best=n
  if(!best)return
  s.handoff={home:s.node,winner:best,until:at+10000}
  shot.movedSlow=true;r.movedSlow=(r.movedSlow??0)+1
}
const STUCK=1000
const alive=(s,at)=>{const j=s.on?.jobs.values().next().value;return !!s.on&&!s.on.sock.destroyed&&!s.on.syncing&&!(j&&at-(j.begun??j.start)>STUCK)}
const follows=(s,at)=>s.waiting===1&&!s.raced&&alive(s,at)&&stripState(s.on)==='codes',takes=(s,at)=>!s.waiting||follows(s,at)
const named=(r,shot)=>shot?.skip.filter(i=>r.parts[i]?.queued?.shot!==shot)??[]
// ---- A strip that was left out once is not left out again: the next picture waits for it, at most LEFTWAIT ms after it could have begun, once until that strip has come, and never two pictures in a row.
const LEFTWAIT=250
export const joined=globalThis.periJoined??={waits:0,ended:0,queued:0,replaced:0,went:0,late:0,busy:0,gone:0,firsts:0,after:0}
function mayOvertake(r){
  const s=r.shot,at=now()
  if(s?.released&&!s.rested&&!s.over&&!s.holds){const l=r.parts.filter(p=>p.left>0&&!p.held&&!takes(p,at)&&alive(p,at));if(l.length){s.holds=l;for(const p of l)p.held=true}}
  if(s?.holds&&!s.over&&at-s.at<LEFTWAIT&&s.holds.some(p=>!takes(p,at)&&alive(p,at))){if(!s.held){s.held=true;joined.waits++}if(!s.look)s.look=setTimeout(safe('left out',()=>{s.look=0;s.wake?.()}),4);return false}
  if(s?.held&&!s.over){s.over=true;if(at-s.at>=LEFTWAIT)joined.ended++}
  // The rest of a picture that is about to close is awaited: a few ms later all its strips can follow. Never more than 25 ms.
  if(s?.released&&at-s.at<25&&r.parts.some(p=>p.waiting===1&&!p.raced&&alive(p,at)&&stripState(p.on)==='closing')){if(!s.look){s.look=setTimeout(safe('closing',()=>{s.look=0;s.wake?.()}),4)}return false}
  return !!s?.released&&(!r.refresh||now()-s.at>1000)&&r.parts.every(p=>takes(p,at))
}
export function isAvailable(c,cfg,nodes){
  const r=c.tiles
  if(!r?.live)return true
  detectClosing(c,r)
  if(c.tiles!==r)return true
  if(r.windowed&&(cfg.regionWindow!==true||cfg.regionBanks!==2||cfg.regionDepth!==1||cfg.cutBalance||
      !cfg.elastic||!c.elastic||!c.twoBanks)){
    deactivate(c,true,'replaced')
    return true
  }
  const lost=r.parts.some(s=>s.node.syncing||s.node.sock.destroyed||nodes.get(s.node.id)!==s.node)
  const recover=lost&&cfg.elastic&&c.elastic&&eligibleRegions([...nodes.values()],cfg).length
  if(!cfg.regions||r.repair?.restart||(lost&&!recover)||r.parts.some(s=>s.socket.readyState!==1)){
    deactivate(c,true)
    return true
  }
  if(r.banks)return !!readyBank(r.banks)&&!r.parts.some(s=>s.socket.bufferedAmount>=450000)&&windowReady(r,cfg,now())
  const over=mayOvertake(r)
  if((recover||r.demand?.drain)&&r.parts.some(p=>p.waiting)&&!(over&&(!recover||now()-r.shot.at>1000)))return false
  if(r.parts.some(s=>(r.repair?.path(s.index)??s.socket).bufferedAmount>=450000))return false
  return over||r.parts.every(s=>s.waiting<(cfg.regionDepth||2))||canOverlap(r,cfg,now())
}
export function cuts(parts,cfg){
  const n=parts.length
  if(cfg.regionMosaic&&parts.every(s=>s.node?.mosaic)){
    const packed=mosaic(n,cfg)
    if(packed)return packed
  }
  if((cfg.regionWindows||cfg.regionColumns||cfg.regionLayout)&&parts.every(s=>s.node?.windows)){
    const layout=windows(n,cfg)
    if(layout)return layout
  }
  if(n>8)return windows(n,{regionWindows:gridFor(n),regionPad:cfg.regionPad})
  const guard=Math.min(64,Math.max(0,Number(cfg.regionPad??16)&~1))
  const weight=s=>cfg.regionPolicy==='even'?1:s.node.cores**(cfg.regionPower??.86)
  const total=parts.reduce((sum,s)=>sum+weight(s),0)
  const fixed=Array.isArray(cfg.regionCuts)&&cfg.regionCuts.length===n-1&&
    cfg.regionCuts.every((y,i,a)=>Number.isInteger(y)&&y%16===0&&y<1016&&y-(a[i-1]||0)>=64)
  let y=0,used=0
  return parts.map((s,i)=>{
    used+=weight(s)
    const end=i===n-1?1080:fixed?cfg.regionCuts[i]:Math.min(1080-80*(n-1-i),Math.max(y+80,Math.round(used*1080/(16*total))*16))
    const part={index:i,count:n,y,h:end-y,top:Math.min(y,guard),bottom:Math.min(1080-end,guard)}
    y=end
    return part
  })
}
// Every band is checked against the same immutable camera key in the browser.
// The display merges the workers and spans into the full header of band 0.
// Avoid retransmitting camera geometry, maps and telemetry on each other path.
export function cameraHeader(v,index,cfg){
  if(index===0||!cfg.regionCompact)return v
  // The camera goes with every strip: strip 0 may be the missing one, and a late strip shows an older view than its neighbours.
  const {frame,batch,t,seq,w,h,me,pos,forward,up,right,tanHalf}=v
  return {frame,batch,t,seq,w,h,me,pos,forward,up,right,tanHalf}
}
// Each worker command can combine up to four pilots with independent
// temporal histories. Each region has its own stream ID, even on a shared VM.
// The low 32 streams keep their original identifiers, including when
// the same worker serves another browser. The upper half uses a separate
// range so it cannot collide with an adjacent pilot or either camera bank.
export const regionStream=(pilot,index,bank=0)=>0x40000000+32*pilot+(index&31)+bank*0x10000000+
  (index>=32?0x20000000:0)
// A late order can miss an activation between the first strip and a
// rescue. Keep the two weather ids by value. For trains and people the
// renderer can also select the original pair by time from its history.
const stalePicture=Symbol('weather advanced before first order')
function pictureWorld(n,v){
  const pair=n.activeFields
  return {a:pair?.[0],b:pair?.[1],states:statesFor(n,worldSecond(v.t)),bus:JSON.stringify(drawnBus(n))}
}
function drawsPicture(n,w){
  if(n.activeFields?.[0]!==w.a||n.activeFields?.[1]!==w.b)return false
  return w.states?drawsSame(n,w.states):JSON.stringify(drawnBus(n))===w.bus
}
export function dispatchRegions(pilots,getView,cfg,send,capture,onError,start,onReady){
  const worlds=new WeakMap()
  function pinWorld(n,v){
    let w=worlds.get(v)
    if(!w){w=pictureWorld(n,v);worlds.set(v,w)}
    return w
  }
  const nodes=servingNodes(physicalNodes)
  const jobs=new Map(),reservations=new Map(),issued=new Map()
  const eligible=eligibleRegions([...nodes.values()],cfg)
  const open=cfg.cityCommands?eligible.filter(n=>!n.cityPending):eligible
  const available=open.length?open:eligible
  // Every synchronized machine of the serving group draws. A late echo or a busy host lowers its share (partPace), never its place.
  const pool=available
  for(const n of pool)weigh(n,start)
  if(helpers.size)selectSupply([...standbyHelpers(helpers).values()],cfg,start)
  const limits=limitTeams(pilots,pool,cfg,start,available,[...nodes.values()].filter(n=>n.regions&&!n.sock.destroyed&&(!cfg.regionMask?.length||cfg.regionMask.includes(n.id))&&(!cfg.mask?.length||cfg.mask.includes(n.id))))      // cfg.vmChoice: null while it is off
  const policy=rescuePolicy(cfg,pilots.map(c=>c.p?.id)),budget={used:0}
  const teams=pilots.some(c=>c.tiles.banks)?null:planTeams(pilots,pool,cfg,start)
  let guarded=false
  for(const c of pilots){
    const r=c.tiles,v=getView(c)
    begin62(r,v,start)
    if(c.holes&&c.p)holePages.set(c.p.id,c)
    const city=cfg.cityCommands&&cityAt(v,r,cfg)
    if(city)guarded=true
    const refresh=r.refresh
    r.refresh=0
    const key=c.resetLane||c.needIDR||!!refresh
    c.resetLane=c.needIDR=false
    if(!r.cuts){
      r.cuts=cuts(r.parts,{...cfg,regionColumns:r.columns,regionMosaic:cfg.regionMosaic&&pool.some(n=>!n.mosaic)?null:cfg.regionMosaic})
      if(r.guard)r.cuts=grow(r.cuts,r.guard)
    }
    if(r.guard)enlarge(v,r.guard,c.remaining)
    const bank=r.banks?acquire(r,pool.length?pool:available,key):null,track=bank?.track??r
    if(bank&&queueWindow({cfg,c,r,v,key,refresh,bank,pool:pool.length?pool:available,start,
      wake:onReady,alive:n=>nodes.get(n.id)===n,
      abort:err=>{if(c.tiles===r)deactivate(c,true);onError(err)},
      launch:(home,items)=>dispatchGroup(home,items,now())}))continue
    const lease=teams?.get(r),given=bank?.allowed??(lease&&cfg.shareRows?.poly?.part?pool:lease?.subset)??(cfg.elastic&&c.elastic?pool:available),wished=limits?.pick(c,given)??given,allowed=(bank?null:ownMachines(c,wished===given&&lease?.subset===given?pool:wished,cfg,start))??wished,limited=limits?.has(c)||allowed!==wished
    if(!r.guard&&!bank)prepareEdges(c,r,pool,cfg)
    if(r.resize||!r.prediction&&cfg.cutBalance?.strategy==='predictive'&&
        (r.count===12||r.count===24&&cfg.cutBalance.wide)){
      if(r.count===12||r.count>=24)rebalance(c,r,v,cfg,start)
      else repartition(c,r,v,cfg,start)
    }
    const edges=shotEdges(r,cfg,start)
    const halves=null
    const local=cfg.regionRescue?.packLease?repackLease(lease,allowed,start,cfg):null
    const sample=admit(c,allowed,cfg,start,reservations,local??lease?.pair,track)
    if(lease){
      if(!limited)applyTeam(lease,sample,pool)
      v.placement=lease.snapshot
    }
    if(limited&&sample)sample.info.pool=pool.length      // the page shows them against all there are
    if(sample&&cfg.relativeRate===true&&!bank&&!r.guard&&!r.crop&&!r.flex&&!r.ports&&!r.cuts.some(q=>q.atlas)){
      sample.relative={frame:v.frame,capture:start,pool:allowed,view:v,cuts:r.cuts,nodes:[],effort:[]}
    }
    if(sample&&cfg.regionHeat===true&&!bank&&!r.guard&&!r.crop&&!r.flex&&!r.ports&&!r.cuts.some(q=>q.atlas)){
      sample.heat={frame:v.frame,capture:start,pool:allowed,view:v,cuts:r.cuts.map(q=>({...q})),
        nodes:[],effort:[],payload:[],profiles:[],service:[]}
    }
    if(sample)v.elastic=bank?{...sample.info,bank:track.id,pipelines:2,fleet:available.length}:sample.info
    if(cfg.regionLead)beginShot(r,start)
    const shot=openShot(c,r,v,cfg,bank,onReady)
    if(r.live)beginDelivery(c,r,v)
    else{r.ahead=2;c.drewAhead=true;r.begin=()=>beginDelivery(c,r,v)}      // its delivery begins when the page is ready
    // Machines still at work on a late strip get no other strip of this picture either, as long as half of the picture is left without them.
    const go=new Set(shot?r.parts.filter(s=>follows(s,start)):[]),slow=shot&&new Set(r.parts.filter(s=>s.waiting&&!go.has(s)).map(s=>s.on)),quick=shot&&r.parts.filter(s=>go.has(s)||!s.waiting&&!slow.has(s.handoff?.winner??s.node))
    if(shot&&2*quick.length<r.count)slow.clear()
    const firsts=[]
    for(const s of shot?[...track.parts].sort((a,b)=>(b.left??0)-(a.left??0)||a.index-b.index):track.parts){
      const cut=(halves??r.cuts)[s.index]
      const next=go.has(s)&&!slow.has(s.on)      // on the machine of its last order: the coded pictures of a strip are one chain
      if(shot&&!next&&(s.waiting||slow.has(s.handoff?.winner??s.node))){
        shot.skip.push(s.index)
        if(key)s.reset=true
        s.left=(s.left??0)+1
        // Queue of one: this picture's order for the strip waits here until its old one is back. A newer picture puts its own in this place.
        if(s.waiting&&!shot.all&&!bank){
          joined.queued++;if(s.queued)joined.replaced++
          const since=now(),mine=s.queued={shot,go(){
            if(c.tiles!==r||!r.live||c.pause||r.shot!==shot||s.waiting||s.queued!==mine)return
            s.queued=null
            moveLate(r,s,allowed,nodes,now())
            if(policy)moveSlow(r,s,allowed,nodes,now(),shot)
            const node=chooseRegionOwner(r,s,allowed,policy,now())
            if(node.sock.destroyed||node.syncing||nodes.get(node.id)!==node){joined.gone++;return}
            if(node.jobs.size){joined.busy++;return}
            const at=shot.skip.indexOf(s.index);if(at>=0)shot.skip.splice(at,1)
            if(shot.released)joined.late++;joined.went++;joined.after+=now()-since
            shot.total++;s.on=node;s.waiting++;s.left=0
            const item={c,s,r,v,cut,shot,prev:null,refresh,sample:null,edges,city,allowed,reset:!!(s.reset||s.encoderNode&&s.encoderNode!==node)}
            s.order=item;s.reset=false
            try{dispatchGroup(node,[item],now())}catch(e){
              if(s.order===item&&s.waiting>0){s.waiting--;s.reset=true;s.left=1;shot.skip.push(s.index);shot.total--;if(!shot.released&&shot.back>=shot.total)release(shot)}
              throw e
            }
          }}
        }
        continue
      }
      if(s.waiting&&cfg.regionLead&&cfg.regionDepth===1){
        // Keep the timestamp and camera basis from this shot. Do not send
        // until its exact predecessor resolves and any rescue is decided.
        const item={c,s,r,v,cut,refresh,sample,allowed,edges}
        s.waiting++
        hold(item,()=>{
          const home=chooseRegionOwner(r,s,allowed,policy,now())
          if(home.syncing||home.sock.destroyed||nodes.get(home.id)!==home){
            s.waiting--
            if(!s.index)c.waiting--
            deactivate(c,true,'disconnected')
            return
          }
          item.reset=!!(key||s.reset||s.encoderNode&&s.encoderNode!==home)
          s.reset=false
          dispatchGroup(home,[item],now())
        },start,now)
        continue
      }
      if(shot&&!next){moveLate(r,s,allowed,nodes,start);if(policy)moveSlow(r,s,allowed,nodes,start,shot)}
      const home=next?s.on:bank?s.node:chooseRegionOwner(r,s,allowed,policy,start)
      const loan=limited?null:lease?.loan
      // An emergency handoff or a new nominal owner supersedes the loan.
      // Never move a successor without first resetting its reference chain.
      const taken=!next&&loan?.index===s.index&&loan.origin===home&&!s.handoff
      const node=taken?loan.node:home
      if(shot&&(node.sock.destroyed||node.syncing)){shot.skip.push(s.index);s.reset=true;continue}
      if(shot){shot.total++;s.on=node}
      if(shot){if(s.left){firsts.push(s.index);joined.firsts++}s.left=0;s.queued=null}
      if(taken)v.placement={...lease.snapshot,plan:'assist',team:lease.subset.length+1,loan:s.index}
      let group=jobs.get(node)
      if(!group)jobs.set(node,group=[])
      s.waiting++
      group.push({c,s,r,v,cut,shot,prev:next?s.order:null,refresh,sample,edges,city,allowed:taken?loan.backups:allowed,
        reset:!!(key||s.reset||!next&&s.encoderNode&&s.encoderNode!==node)})
      s.order=group.at(-1)
      s.reset=false
    }
    if(shot&&!shot.total)release(shot)
    // Strips without an order in this picture, for share.mjs: their numbers, and stream and place (whole pixels of the picture, without the padding). Complete here: the orders go out only after this loop.
    // A strip whose order waits is not left out for the helpers: its pieces are drawn with the others. firsts: left out in the picture before, drawn first and by two.
    if(shot){const box=i=>{const q=(halves??r.cuts)[i];return {stream:regionStream(c.p.id,i,r.parts[i].bank),x0:q.x??0,y0:q.y,x1:(q.x??0)+(q.w??v.w),y1:q.y+q.h}};v.skip=shot.skip;v.leftOut=shot.skip.filter(i=>r.parts[i].queued?.shot!==shot).map(box);v.waits=shot.skip.filter(i=>r.parts[i].queued?.shot===shot).map(box);v.firsts=firsts.map(box)}
  }
  if(guarded)spreadCities(jobs,cfg,start)
  if(guarded&&(cfg.cityUnique===true||cfg.cityUnique==='bounded'))uniqueCities(jobs,cfg,start)
  const comparison=!guarded&&policy&&cfg.regionQueue?.probe?calibration(jobs,cfg,start):null
  if(cfg.shareRows?.poly?.part&&jobs.size<=12)rememberFields(jobs)
  const warned=new Set(),notices=new Set()
  for(const [home,all] of jobs)for(let k=0;k<all.length;){
    const x=all[k]
    let end=k+1
    // An order with several strips is drawn whole by its one machine: share.mjs shares only single ones. While the polygons share this player's picture every strip goes alone; a second one on the same machine follows behind the first (share.mjs, behind).
    const alone=q=>acceptsProof(home)||!!q.city||!!cfg.shareRows?.poly?.part&&drawsPolygons(q.c.p?.id)
    if(!alone(x))while(end<all.length&&end<k+4&&!alone(all[end]))end++
    if(x.city&&!warmed(home,x.city)&&!warned.has(x.r)){
      warned.add(x.r)
      signal(x.c,{cityOpening:{run:x.r.run,frame:x.v.frame,ms:10000}})
    }
    if(x.city&&!notices.has(x.r)&&(cfg.cityAwait===true||cfg.cityRemind===true&&warned.has(x.r))){
      const {r,c}=x,frame=x.v.frame,at=now()
      notices.add(r)
      // One still-unresolved city picture can be slower than the viewer
      // watchdog. Preserve the cold deadline across back-to-back arrivals,
      // and use a shorter allowance for an actual warm worker queue.
      setTimeout(safe('opening',()=>{
        const ms=Math.floor(at+(warned.has(r)?10000:6000)-now())
        if(ms>0&&c.tiles===r&&r.live&&!c.pause&&c.frame===frame&&r.parts.some(s=>s.waiting))
          signal(c,{cityOpening:{run:r.run,frame,ms}})
      }),1250).unref?.()
    }
    dispatchGroup(home,all.slice(k,end),start)
    k=end
  }
  flushWindows(cfg)
  function dispatchGroup(home,items,launched){
    for(const item of items)item.dispatchGeneration=item.r.renderGeneration
    const retired=item=>item.dispatchGeneration!==item.r.renderGeneration
    for(const x of items)x.pictureWorld=pinWorld(home,x.v)
    // An order released by an overlap/queue callback can already be stale.
    // Split a mixed batch so a late pilot cannot cost the others a frame.
    const stale=items.some(x=>!drawsPicture(home,x.pictureWorld))
    if(stale&&items.length>1){
      for(const x of items)dispatchGroup(home,[x],launched)
      return
    }
    const views=items.map(x=>x.cut.half?halfView(x.v):x.v)
    const parts=items.map(({cut,edges},view)=>cut.half?halfRegion(home.id,cut,view):trimEdges(paddedRegion(home.id,cut,view),cut,home.flex&&edges?.e.pad))
    const params=items.map(({c,s,reset,r,cut},i)=>({
      stream:regionStream(c.p.id,s.index,s.bank),reset,
      ...(items[i].city?{city:items[i].city}:null),
      ...(cityTrace(cfg)?{supply:{pool:pool.length,allowed:items[i].allowed?.length,
        active:r.demand?.active,limit:r.demand?.limit,count:r.count,index:s.index}}:null),
      boundary:!!cfg.guardBands&&!r.resize&&!r.guard&&!r.ports&&!r.flex&&!cut.atlas&&cfg.regionPad===16,
      preset:cfg.directPreset??1,crf:cfg.regionCrf??cfg.directCrf??15,
      kbps:Math.min(160000,2*Math.round((cut.half?2:1)*(cfg.regionKbps||48000)*parts[i].h/1080*((items[i].edges?(s.index%3===1?672:656):(parts[i].w||1920))/1920))),
      // Keep references stable regardless of concurrent pilot arrivals.
      threads:Math.max(1,Math.min(home.cores,cfg.regionThreads||4,Math.floor(parts[i].h/32)))
    }))
    if(cfg.videoPace)paceVideo(items,params,now())
    if(cfg.regionQueue?.placement)estimateJobs(params,items,cfg)
    // Send the camera metadata with the job. The worker can emit a complete
    // authenticated video packet to the viewer as soon as its cut is ready.
    // Only its CPU timings and byte count return to the gateway.
    for(let i=0;i<items.length;i++){
      const {r,c,s,v,cut}=items[i],id=r.ports?.tokens.get(home.id)
      if(!id||!home.egress)continue
      const {view,...strip}=crop(parts[i],cut)
      params[i].emit={id,packed:cfg.binaryMetadata===true&&c.metadata===globalThis.periMeta?.version&&!!c.metadata,
        header:{...cameraHeader(v,s.index,cfg),merged:true,native:true,codec:'h264',avc:'avc1.42C02A',
          strips:unfold(strip),shard:{...cut,run:r.run,all:1},jpegDecode:0,avcAvailable:true,threads:params[i].threads,
          ackMs:Math.round(c.ackDelay||0),quality:params[i].crf,limit:allowance(c,cfg),fps:c.fps,
          maxBands:Math.max(r.count,Math.min(regionLimit(cfg,c),4*pool.length))}}
    }
    // One dispatch may carry several pilots' independent reference streams.
    // Forward completed pictures even if their batch mates are still running.
    const individual=cfg.regionReplies==='parts'||cfg.regionReplies==='first'
    if(!stale&&!items[0].windowDone&&home.early&&cfg.regionReplies&&items.length>1&&(individual||new Set(items.map(x=>x.c)).size>1)){
      if(cfg.regionReplies==='small'||cfg.regionReplies==='first'){
        const order=items.map((x,i)=>[i,x.r.demand?.work[x.s.index]??Infinity]).sort((a,b)=>a[1]-b[1])
        for(const a of [items,views,parts,params]){
          const copy=a.slice()
          for(const [j,[i]] of order.entries())a[j]=copy[i]
        }
        parts.forEach((v,i)=>{v.view=i})
      }
      const issue=issued.get(home)||0
      issued.set(home,issue+1)
      const queued=items.map(({c})=>[...home.jobs.values()].filter(job=>
        job.players?.some(p=>p.id!==c.p.id)).length)
      const early=renderEarly(home,views,parts,params,cfg)
      for(const [i,p] of early.entries()){
        const reply=p.then(out=>({...out,queued:[queued[i]],issue}))
        launch([items[i]],[views[i]],[{...parts[i],view:0}],[params[i]],reply)
      }
    }else launch(items,views,parts,params,null)
    function launch(items,views,parts,params,primary){
      const submit=(node,backup)=>{
        if(primary&&!backup)return primary
        if(backup)for(const x of items)if(x.shot)x.s.raced=true      // until all its orders are back
        const issue=issued.get(node)||0
        issued.set(node,issue+1)
        const queued=teams&&items.map(({c})=>[...node.jobs.values()].filter(job=>
          job.players?.some(p=>p.id!==c.p.id)).length)
        const options=backup?params.map(p=>({...p,reset:true})):params
        if(backup&&cfg.regionQueue?.placement)estimateJobs(options,items,cfg)
        const result=renderRegions(node,views,
          backup?parts.map(part=>({...part,worker:node.id,rescuedFrom:home.id,trim:node.flex?part.trim:undefined})):parts,
          options,cfg)
        if(items[0].windowDone)return result.then(out=>({...out,queued,issue,windowWorker:node}))
        return queued||issue?result.then(out=>({...out,queued,issue})):result
      }
      const city=items[0].city
      const candidates=policy&&teams?pool.filter(n=>items.every(x=>x.allowed.includes(n))):limits?.wide(items,pool)??pool
      // Do not turn a single cold camera into a wave of cold backup jobs.
      // "warmed" is only this server's memory of who has drawn the city: after every start it is empty and the first picture had nobody to step in (24 Dec 2026, gorge: one strip 4 s late, ten of twelve there after .45 s).
      // The machines load all their places before they get orders, so when no other machine is known to be warm, any may step in; the usual limits (one rescue a picture, one more each `third` ms) keep it from becoming a wave.
      const warm=list=>{if(!city)return list;const w=list.filter(n=>warmed(n,city));return w.some(n=>n!==home)?w:list}
      const backups=warm(candidates)
      const far=policy?.again?warm(pool):null,wide=limits&&far?limits.wide(items,far):far      // regionRescue.again: late strips may leave the team
      const banked=!!items[0].windowDone
      const probe=!banked&&comparison?.item===items[0]&&items.length===1?comparison:null
      const tail=!banked&&policy&&cfg.regionQueue?.tail&&!probe&&!primary?tailPlan(home,items,cfg,launched):null
      const retry=policy&&(!city||(wide??backups).some(n=>n!==home))&&!items.some(x=>x.r.ports||x.r.banks&&!x.windowDone)
      let reported=false
      const matches=n=>{
        if(items.every((x,i)=>drawsPicture(n,x.pictureWorld)&&canRepeat(n,views[i])))return true
        if(!reported){reported=true;joined.prevented=(joined.prevented??0)+1}
        return false
      }
      const work=stale?Promise.reject(stalePicture):retry?raceRegionJob({cfg,home,items,matches,pool:backups,wide,policy:banked?{...policy,workload:false}:policy,
        start:launched,submit,budget,probe,tail,
        singleStream:pilots.length===1&&items.length===1&&!primary&&!banked&&!probe&&!items[0].windowSpare?params[0].stream:null}):submit(home,false)
      // Drawn ahead: the answer waits here for the page, and that time does not count as drawing. Such an order has one player (schedule sends each alone).
      let cameAt=0
      const ahead=items[0].r.live?null:items[0].r.opened,answer=ahead?work.then(o=>{cameAt=now();return ahead.then(()=>o)},e=>ahead.then(()=>{throw e})):work
      answer.then(({stat,tiles,rescueStart,contested,queued,issue,windowWorker})=>{
        if(items.every(retired)||ahead&&(!items[0].r.ahead||items[0].c.tiles!==items[0].r))return
        const ms=Math.round(((cameAt||now())-start)*100)/100
        const trimmed=tiles.map((tile,i)=>crop(tile,items[i].cut))
        capture(views,trimmed.map(unfold),[stat],ms,items.map(x=>x.r.count))
        for(const [i,tile] of tiles.entries()){
          if(retired(items[i]))continue
          const {c,s,r,v,cut,reset,sample}=items[i]
          if(items[i].windowDone)items[i].windowResult={work:tile.ms,service:stat.ms,worker:windowWorker,rtt:stat.rtt}
          sampleEdge(items[i].edges,r,s.index,v.frame,cut,tile.ms)
          completeBand(sample,c,cfg,s.index,tile,stat,params[i].threads,ms,now())
          if(cfg.halfMotion)noteHalf(r,ms)
          if(s.socket?.readyState!==1)detectClosing(c,r)
          if(r.windowRepair)s.socket=r.parts[s.index].socket
          if(tile.undrawn||cut.half||c.tiles!==r||!r.live||ahead&&!r.ahead||c.pause||s.socket.readyState!==1){s.reset=s.broken=true;continue}
          const from=windowWorker??nodes.get(tile.worker)
          const ticket=tile.detached?null:sourceOf(tile,from,s,v.frame,params[i].stream)
          if(!tile.detached&&!ticket){
            items[i].publish?.(()=>{})
            continue
          }
          if(items[i].shot){
            if(v.frame<=(s.lastFrame??-1))continue      // older than what the page has
            const prev=items[i].prev;if(!tile.key&&(s.broken||s.encoderNode&&from!==s.encoderNode||prev&&prev.shownFrom!==from)){s.reset=s.broken=true;continue}      // its chain broke before it: the next one starts anew
            s.broken=false;s.lastFrame=v.frame;items[i].shownFrom=from}
          if((reset||rescueStart!=null)&&!tile.key||(r.repair?.path(s.index)??s.socket).bufferedAmount>1e6){deactivate(c,true);continue}
          s.encoderNode=from
          const {key,data,view,...strip}=trimmed[i]
          const header={...cameraHeader(v,s.index,cfg),merged:true,native:true,codec:'h264',key,avc:'avc1.42C02A',ms,workers:[stat],
            strips:unfold(strip),shard:{...cut,run:r.run,all:1},avcMs:tile.encode,jpegDecode:0,avcEncode:tile.encode,
            avcAvailable:true,ackMs:Math.round(c.ackDelay||0),quality:params[i].crf}
          // null = incomplete. [] = all reused. Only this winning strip gets a list.
          const made=tile.makers&&!cut.half?[...tile.makers]:null      // the same list for the page's header and for the menu's number
          if(cfg.vmChoice===true&&!tile.detached)header.contributors=made
          if(s.bank!=null)header.shard.bank=s.bank
          if(items[i].refresh)header.shard.refresh=items[i].refresh
          if(tile.edges!=null)header.shard.edges=tile.edges
          if(policy){
            if(!s.index&&r.rescue)header.rescue={...r.rescue}
            if(contested)header.shard.race=true
            if(rescueStart!=null)header.shard.rescueStart=rescueStart
          }
          if(queued)header.shard.queued=queued[i]
          if(issue)header.shard.issue=issue
          if(stat.replies){header.shard.reply=stat.reply;header.shard.replies=stat.replies}
          if(r.ports){
            if(tile.detached){r.ports.served++;r.ports.bytes+=tile.n}
            else{
              // Never alternate unsynchronized sockets within a codec
              // reference chain. Reopen regular delivery on a fresh IDR.
              r.ports.fallback++
              portsReady(c,r.run,false)
              continue
            }
          }
          if(items[i].publish){
            items[i].publish(()=>{
              if(retired(items[i]))return
              // A bridge can reconnect a physical link between encoding
              // and release. Follow the logical lane's current endpoint.
              detectClosing(c,r)
              if(c.tiles!==r||!r.live||c.pause)return abandoned(s)
              if(!referenceHeader(s,ticket,header))return
              const socket=r.parts[s.index].socket
              if(socket?.readyState!==1||r.repair.restart||socket.bufferedAmount>1e6)return deactivate(c,true,'disconnected')
              const output=r.repair.output(socket,s.index,header)
              if(r.repair.restart)return deactivate(c,true,'disconnected')
              countFirst(items[i].shot,header)
              const before62=now();send(c,header,[data],output);committed(s,ticket,header);sent62(items[i],stat,tile,header,output,before62);shown(v.me,r.run,v.frame,s.index,r.count,made);sentStrip(v,s.index)
            })
          }else{
            if(!tile.detached&&!referenceHeader(s,ticket,header))continue
            const output=tile.detached?null:r.repair?.output(s.socket,s.index,header)??s.socket
            countFirst(items[i].shot,header)
            const before62=now();send(c,header,[data],output);if(ticket)committed(s,ticket,header);sent62(items[i],stat,tile,header,output,before62);shown(v.me,r.run,v.frame,s.index,r.count,made);sentStrip(v,s.index)
          }
        }
      }).catch(err=>{
        if(err===stalePicture||err?.pictureState){
          if(err?.pictureState)++frameStats.restarted
          // All packets require all strips. Keep the previous complete
          // picture visible. The normal finally block releases the next.
          joined.stalePictures=(joined.stalePictures??0)+1
          for(const x of items)if(!retired(x)){x.s.reset=x.s.broken=true;x.s.handoff=null;unsent(x)}
          return
        }
        if(ahead&&(!items[0].r.ahead||items[0].c.tiles!==items[0].r)){for(const x of items)x.s.reset=x.s.broken=true;return}      // dropped since: its failure must not take the layout from the page
        // One strip that failed does not stop the others: it starts anew in the next picture. Without a first whole picture the layout starts anew, as before.
        if(items.every(retired))return
        for(const {c,r,s,shot,dispatchGeneration} of items)if(c.tiles===r&&dispatchGeneration===r.renderGeneration){
          if(shot&&!shot.all){s.reset=s.broken=true;s.handoff=null}
          else deactivate(c,true)
        }
        onError(err)
      }).finally(()=>{
        for(const x of items)x.prev=null      // or every order would keep all before it
        for(const x of items){
          if(retired(x))continue
          const {s,c,r,shot,windowDone,windowResult}=x
          if(!shot&&s.index===0)c.waiting--
          if(cfg.regionLead||s.resume)finishCut(s,launched,now())
          else s.waiting--
          if(!s.waiting){s.raced=s.held=false;s.returnedAt=now()}
          windowDone?.(windowResult)
          if(shot){if(shot.released&&now()-shot.at>TOO_LATE){s.tooLate=true;if(s.on)s.on.lateAt=now()}stripBack(shot);if(!s.waiting&&s.queued)setImmediate(safe('queue of one',()=>s.queued?.go()));continue}
          if(onReady&&c.tiles===r&&r.live&&!c.pause&&!r.banks&&r.parts.every(p=>!p.waiting))onReady()
        }
      })
    }
  }
}
