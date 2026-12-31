import './maps.mjs' // first of all: it ends a gateway that lacks a map
import {startGateway} from './bank-runtime.mjs'
import {statesFor,drawsSame,drawnBus} from './solverbus.mjs'
import {helpers as bankHelpers} from './helpers.mjs'
import {servingNodes,servePilot,noWorkers,blockedPilot} from './bank-render-routing.mjs'
import {lastLines} from './lines.mjs'      // first of all: from here on no log line holds up the game
import {everyone} from './helpers.mjs'
import {attachSolvers,solverStats,alignSolvers,streetState} from './solverbus.mjs'
import {scopeUpdates,localUpdates} from './interest.mjs'
import {attachIce,followIce,iceStats,iceView} from './ice.mjs'
import {mechanics,followTrack,orbitObjects,orbitStats,orbitState} from './kestrel.mjs'
import {replyStats} from './reply.mjs'
import {phaseStats} from './phase.mjs'
import {climate,worldReport,epoch,climateData} from './climate.mjs'
import http from 'node:http'
import {createHash} from 'node:crypto'
import {readFileSync as file,existsSync} from 'node:fs'
import {resolve} from 'node:path'
import {reports} from './results.mjs'
import {performance} from 'node:perf_hooks'
import {worldSecond} from './clock.mjs'
import {dayControl,skyClock} from './daylight.mjs'
import {WebSocketServer} from 'ws'
import {bodies,spawn,tick,control,enableBinary,transferBodies,restoreIceContact,restoreFlights,stormDate} from './flight.mjs'
import {handoff} from './handoff.mjs'
import {axes,fields as zoomFields,sound} from './zoom.mjs'
import {townSurvey} from './settlements.mjs'
import {presence} from './occupancy.mjs'
import * as visits from './visits.mjs'
import {listen,nodes,renderBatch,resilience,canDraw,parkIssued,parkRefused,sharing} from './pool.mjs'
import {shareSettings} from './share.mjs'
import {seen} from './surround.mjs'
import {limitTeams,machineWish,tellMachines,drew} from './team-limits.mjs'
import {watch} from './loadmap.mjs'
import {history} from './partition.mjs'
import {mergeJPEG} from './jpeg.mjs'
import {delta} from './delta.mjs'
import {Joiner} from './join.mjs'
import {allowance,received,way,observe,noteCPU,due,submitted} from './credits.mjs'
import {pages,guard} from './page.mjs'
import {grouped} from './kinds.mjs'
import * as newSites from './sites.mjs'
import {travel,paths} from './transit.mjs'
import {jpegTeam,jpegComplete} from './elastic.mjs'
import {deactivate,layOut,landing,pictures,isAvailable,dispatchRegions} from './regions.mjs'
import {nearDue} from './pairing.mjs'
import {admitPilots,rateInfo} from './fresh.mjs'
import {relativeSnapshot} from './relative-rate.mjs'
import {bindStaticRates} from './worker-rate.mjs'
import {duetFeed} from './duet.mjs'
import {checkProfile,ProfileError,profile as retirement} from './retirement.mjs'
import {surveyed} from './municipal.mjs'

const now=()=>performance.now()
const defaults={w:1920,h:1080,quality:91,grain:6,bands:2,fps:60,depth:2,queue:5,version:'0.3.0',mask:[],history:history(),merge:true,reuse:true}
let cfg={...defaults}
shareSettings(()=>cfg)
let page
function configure(initial=false){
  try {
    const next={...defaults,...JSON.parse(file('config.json'))}
    for(const [key,min,max] of [['w',320,3840],['h',180,2160],['fps',1,500],['grain',1,512],['quality',1,100],['depth',1,10],['queue',1,90],['bands',1,6]]){
      if(!Number.isInteger(next[key])||next[key]<min||next[key]>max)throw Error(key)
    }
    if(next.w%8||!Array.isArray(next.mask))throw Error('dimensions / mask')
    if(next.parkFirst!==undefined&&typeof next.parkFirst!=='boolean')throw Error('parkFirst')
    if(!initial&&!!next.parkFirst!==!!cfg.parkFirst)throw Error('Change parkFirst only during gateway handoff')
    checkProfile(next,surveyed)
    page=pages({folder:'page',sites:newSites.enabled,grouped})
    const scoped=!!(next.localOrbits&&next.travel&&process.env.PERI_TRAVEL==='1'&&process.env.PERI_SOLAR==='1')
    if(!scoped&&localUpdates())for(const n of everyone(nodes)){followIce(n);followTrack(n)}
    scopeUpdates(scoped)
    bindStaticRates(next)
    cfg=next
    console.log('Config',cfg)
  }catch(e){
    if(initial&&(retirement||e instanceof ProfileError))throw e
    console.error('Invalid config',e.message)
  }
}
if(existsSync('config.json'))configure(true)
else checkProfile(cfg,surveyed)
process.on('SIGHUP',()=>{if(!transfer?.busy)configure()})
const pilots=new Set()
const daylight=dayControl({pilots,now:()=>worldSecond(now()*.001),
  enabled:cfg.daylight===true&&process.env.PERI_SOLAR==='1'&&process.env.LEGACY_CAMERA!=='1',
  origin:Number(process.env.PERI_ORIGIN_MS)||0,path:resolve('.daylight-v1.json')})
const people=presence(pilots,join,now,{
  check:()=>cfg.returnLiveness===true,
  blocked:()=>!!transfer?.busy,
  file:resolve('.kept-flights-v1.bin'),world:()=>flightWorld(),
  // The folders of the versions that ran before, or that run beside this one
  beside:process.env.PERI_BESIDE?.split(':').map(f=>resolve(f,'.kept-flights-v1.bin')),
  found:(group,file)=>{if(group.length){daylight.takeOver(resolve(file,'../.daylight-v1.json'));restoreFlights(group)}}
})
let fleet=null
const duet=duetFeed()
let batch=0, inflight=0, lastStart=0, nextID=0, failed=0
const rendererRelease=process.env.PERI_BANK_DIRECTORY?startGateway({
  directory:process.env.PERI_BANK_DIRECTORY,primary:nodes,standby:bankHelpers,
  reference:1,statesFor,drawsSame,drawnBus,at:()=>worldSecond(now()*.001)
}):null
const available=(group=nodes)=>[...group.values()].filter(n=>!n.syncing&&(!cfg.mechanics||n.kestrel)&&(!cfg.ice||n.ice)&&(!cfg.mask.length||cfg.mask.includes(n.id))).sort((a,b)=>a.id-b.id)
const drawing=()=>{const group=available(servingNodes(nodes));return cfg.parkFirst===true?group.filter(n=>canDraw(n,cfg)):group}
const labReports=reports()
const flightWorld=()=>({version:cfg.version,catalog:transferBodies(),clock:Number(process.env.PERI_ORIGIN_MS),
  features:JSON.stringify([cfg.w,cfg.h,cfg.meridian,cfg.terrain,cfg.solar,cfg.travel,cfg.compact,cfg.armada,
    cfg.world,cfg.directWorld,cfg.mechanics,cfg.ice,cfg.crust,cfg.cover,cfg.solvers?.groups,1,      // 1: the header of a picture, which versions before this one also name here
    ...(retirement?[retirement.identity]:[]),
    ...['MERIDIAN','SURFACE','PERI_SOLAR','PERI_TRAVEL','PERI_COMPACT','PERI_ARMADA','PERI_SIM','PERI_DIRECT_WORLD']
      .map(k=>process.env[k]==='1')])})
const transfer=handoff({dir:process.env.PERI_HANDOFF_DIR||(existsSync('.flight/enabled')&&resolve('.flight')),pilots,joinPilot:join,
  idle:()=>inflight===0,
  canHold:()=>people.reserved===0&&!people.checking&&skyClock.current.to===1,
  world:flightWorld,
  ready:()=>{
    // A worker can render several regions. Count members independently.
    const needed=Number(process.env.PERI_HANDOFF_WORKERS||1)
    const weather=cfg.world&&worldReport(),models=cfg.solvers&&solverStats()
    return Number.isSafeInteger(needed)&&needed>0&&available().filter(n=>!n.solving).length>=needed&&
      (!cfg.world||weather?.length===2&&weather.every(w=>w.online&&w.age!=null))&&
      (!cfg.solvers||models?.length===cfg.solvers.groups.length&&models.every(m=>m.seq&&m.receivers>=needed))&&
      (!cfg.mechanics||orbitStats()!=null)&&(!cfg.ice||iceStats()!=null)
  }})
const server=http.createServer((req,res)=>{
  if(page(req,res,cfg.version))return
  guard(res)
  const path=req.url.split('?')[0]
  if(path==='/fleet'){
    res.setHeader('Content-Type','application/json')
    const snapshot=fleet&&Date.now()-fleet.at<1400?fleet:{at:Date.now(),frames:[]}
    const tracks=req.url.startsWith('/fleet?duet=')?duet.read(live(),now(),Number(req.url.slice(12))):undefined
    return res.end(JSON.stringify({...snapshot,online:available().map(n=>({id:n.id,cores:n.cores,path:travel(n,now())})),tracks}))
  }
  if(path.startsWith('/climate/'))return climateData(req,res)
  if(path==='/ringfield')return iceView(res)
  const mask=retirement?.retired??0
  if(((mask&4)&&(path==='/mobility'||path==='/harbour'||path==='/foundry'))||
     ((mask&16)&&path==='/aster')||((mask&32)&&path==='/caldera')){
    res.writeHead(404)
    return res.end()
  }
  if(path==='/mobility')return streetState(req,res)
  if(path==='/harbour')return streetState(req,res,6)
  if(path==='/foundry')return streetState(req,res,7)
  if(path==='/aster')return streetState(req,res,8)
  if(path==='/caldera')return streetState(req,res,9)
  if(path==='/ephemeris')return orbitState(res)
  if(newSites.enabled&&newSites.serve(path,res))return
  if(path==='/lab-feed'){
    // A read-only directory of intentionally published, aggregated results.
    // Independent writers replace individual files atomically.
    res.setHeader('Content-Type','application/json')
    labReports(req.url.slice(path.length)).then(data=>res.end(data),()=>{
      res.writeHead(503);res.end('{"data":{}}')
    })
    return
  }
  if(path==='/health'){
    res.setHeader('Content-Type','application/json')
    const streams=live().map(c=>({fps:c.fps,format:c.tiles?'video':'jpeg',ack:Math.round(c.ackDelay||0),capacity:capacity(c),inFlight:c.outstanding.length,client:c.client,player:c.socket.player,...(c.socket.robot?{robot:true}:{}),sinceShown:c.wholeAt?Math.round(now()-c.wholeAt):null,sendPeak:Math.max(...c.sendPeaks),elastic:c.allocation}))
    return res.end(JSON.stringify({version:cfg.version,landing,pictures,...(cfg.shareRows?{sharing}:{}),...(cfg.parkFirst===true?{parkFirst:true,parkRefused,parkIssued}:{}),retirement,dayClock:daylight.state(),handoff:transfer?.info(),world:worldReport(),solvers:solverStats(),gravity:orbitStats(),ice:iceStats(),hourly:cfg.hourly,batch,failed,inflight,pilots:pilots.size,reserved:people.reserved,resilience,streams,connected:[...nodes.values()].sort((a,b)=>a.id-b.id).map(n=>({id:n.id,syncing:!!n.syncing,weather:!!n.weatherWaiting,solver:!!n.solving,late:!!n.late,fields:n.activeFields,orders:n.jobs.size})),nodes:available().map(n=>({id:n.id,cores:n.cores,queue:n.jobs.size,relative:cfg.relativeRate===true&&cfg.phaseReport===true?relativeSnapshot(n,cfg,now()):undefined,calibration:cfg.regionQueue?.probe?rateInfo(n,cfg):undefined,vcpu:n.supply?{lost:Math.round(n.supply.mean*1000)/10,reads:n.supply.reads,ms:Math.round(now()-n.supply.at),rest:n.supply.until>now()}:undefined,reply:replyStats(n),phase:cfg.phaseReport===true?phaseStats(n,now()):undefined,path:travel(n,now()),delayMs:Math.round(n.delay||0),oldest:n.jobs.size?Math.round(now()-Math.min(...[...n.jobs.values()].map(j=>j.start))):0,off:n.skipUntil>now()}))}))
  }
  res.writeHead(404).end()
})
const ws=new WebSocketServer({noServer:true,maxPayload:4096,perMessageDeflate:false})
server.on('upgrade',(req,sock,head)=>{
  const path=req.url.split('?')[0]
  const resume=path==='/resume'&&transfer?.resuming&&req.headers.origin&&ws.clients.size<176
  const returning=path==='/return'&&req.headers.origin&&!transfer?.busy&&ws.clients.size<176
  if(!(resume||returning||path==='/ws'&&(transfer?.admit??true)&&people.admits(transfer?.waiting)))return sock.destroy()
  try{
    if(req.headers.origin){
      const origin=new URL(req.headers.origin)
      const hosts=[req.headers.host,req.headers['x-forwarded-host'],process.env.BOAT_HOST]
      if(!hosts.includes(origin.host))return sock.destroy()
    }
  }catch{return sock.destroy()}
  // The same short hash of address and browser as in platform/deploy/router, so that a trial can be watched per player without a name
  const player=createHash('sha256').update(['cf-connecting-ip','x-forwarded-for','user-agent'].map(n=>req.headers[n]).join()).digest('hex').slice(0,6)
  const robot=/^cpuw-/.test(req.headers['user-agent'])      // a test of ours, see platform/deploy/builder/remote.mjs: no visit, and never counted as a person
  ws.handleUpgrade(req,sock,head,c=>(c.player=player,c.robot=robot,resume)?transfer.attach(c,req.headers.origin):returning?people.attach(c,req.headers.origin):join(c,req.headers.origin))
})
const live=()=>[...pilots].filter(x=>!x.pause)
const endVisit=visits.notes(pilots,bodies,now)
const residents=()=>people.members(transfer?.residents())
let streams=0
function join(socket,origin,restored,pause=false,returning=false){
  const others=residents().map(c=>c.p)
  nextID=Math.max(nextID,people.top,...others.map(p=>p.id),restored?.id||0)
  if(restored&&!returning)restoreIceContact(restored)
  const p=restored||spawn(++nextID,others)
  const c={p,socket,origin,pause,stream:++streams,coding:new Map(),frame:0,sent:0,ack:0,ackAt:now(),lastInput:now(),fps:0,samples:[],pong:now(),count:0,outstanding:[],waiting:0,codec:'auto',sendPeaks:[0,0,0]}
  if(restored&&!returning)c.showSavedPose=true
  c.opening=now()      // also one who comes back: a whole JPEG would keep the machines from their first real picture
  if(!restored){c.landAt=c.opening;landing.opened++}
  pilots.add(c)
  if(!socket.robot)visits.begin(c,c.opening)
  daylight.join(c)
  socket.on('close',code=>{
    if(code===1000||code===1001)c.departing=true
    pilots.delete(c)
    endVisit(c,code)
    if(c.triedCells&&globalThis.periPilotTrial?.id===p.id)globalThis.periPilotTrial=null
    watch(p.id,null)
    daylight.drop(c)
    control(p,{pause:true})
    people.leave(c,transfer?.frozen)
    deactivate(c);joiner.leave(c.stream)
  })
  socket.on('error',()=>socket.terminate())
  socket.on('pong',()=>c.pong=now())
  socket.on('message',(data,binary)=>{
    if(binary||++c.count>650)return socket.close(1008)
    let msg
    try{msg=JSON.parse(data)}catch{return}
    if(!msg||typeof msg!=='object')return
    if(transfer?.packet(c,msg)||c.departing)return
    // Only the paired drawing pilot sends this marker. One view at a time,
    // a bounded number of frames, no image data written to client statistics.
    if(!c.triedCells&&msg.cellTrial==='crossdraw-131-7abd82e485f93d6171d8'&&Date.now()<Date.UTC(2026,11,28,5,45)){
      c.triedCells=true
      const last=globalThis.periPilotTrial
      if(!last||last.until<=Date.now())globalThis.periPilotTrial={id:p.id,until:Date.now()+85000,left:[1,2].includes(msg.measureOwn)?0:192,whole:[1,2].includes(msg.measureOwn)?640:0,paired:msg.measureOwn===2,ordinal:0}
    }
    if(msg.depart===true){c.departing=true;control(p,{pause:true});socket.close(1000);return}
    if(msg.recovery===1)people.issue(c)
    if(msg.loadMap!==undefined)watch(p.id,msg.loadMap===1?m=>{if(socket.readyState===1&&socket.bufferedAmount<65536)socket.send(JSON.stringify(m))}:null)
    if(msg.vms!==undefined)machineWish(c,msg.vms)
    if('dayRate' in msg||msg.pause===true)daylight.input(c,msg)
    if(Number.isFinite(msg.ping)&&(!c.pingAt||now()-c.pingAt>=450)){
      c.pingAt=now()
      socket.send(JSON.stringify({echo:msg.ping}))
    }
    if(msg.client&&(!c.statsAt||now()-c.statsAt>350)){
      c.statsAt=now()
      const sample={}
      for(const k of ['span','rx','fps','mbps','rafMs','gap95','gapMax','stalls','age95','decode95','hold95','drops','reused','ping','rx95','rxMax','arrival95','link95','codec95','compose95','output95','present95','draw95','avc','avcFaults','bandMode','bandChoice','bandCount','bandRetries','elastic','lag50','lag95','busyMbps','lateR','lateL','lateD','lateP','scene']){
        const x=msg.client[k]
        if(Number.isFinite(x)&&x>=0&&x<=120000)sample[k]=Math.round(x*10)/10
      }
      const {drawWidth,drawHeight}=msg.client
      if(Number.isInteger(drawWidth)&&drawWidth>0&&drawWidth<=32768&&
         Number.isInteger(drawHeight)&&drawHeight>0&&drawHeight<=32768){
        sample.drawWidth=drawWidth
        sample.drawHeight=drawHeight
      }
      c.client=sample
    }
    if(Number.isSafeInteger(msg.seq))c.seq=msg.seq
    if(msg.surround===1)c.surround=true
    if(Number.isInteger(msg.guard)&&msg.guard>=0&&msg.guard<=4)c.guard=msg.guard
    if(msg.merge===true)c.merge=true
    if(msg.delta===1)c.delta=true
    if(msg.reuse===true)c.reuse=true
    if(Array.isArray(msg.codecs)){c.h264=msg.codecs.includes('h264');if(c.h264)c.agreedAt??=now();c.noH264=!c.h264&&c.saidCodecs===true;c.saidCodecs=true}
    if(['jpeg','auto','h264'].includes(msg.codec))c.codec=msg.codec
    if(msg.keyframe===true){c.lastImage=null;joiner.key(c.stream)}
    if(typeof msg.pause==='boolean'){
      if(c.pause&&!msg.pause)joiner.key(c.stream)      // a page that was hidden has closed its decoder
      c.pause=msg.pause
      if(c.pause)visits.hidden(c)
    }
    acknowledge(c,msg)
    c.lastInput=now()
    if(!c.pause){control(p,msg);if(Number.isSafeInteger(msg.seq))c.steered=true}
    else if(msg.pause===true)control(p,{pause:true})
  })
  return c
}
function acknowledge(c,msg){
    if(Number.isSafeInteger(msg.ack)&&msg.ack>c.ack&&msg.ack<=c.sent){
      c.ack=msg.ack
      c.ackAt=now()
      let completed=0
      while(c.outstanding.length&&c.outstanding[0].id<=c.ack){
        completed++
        const {id,time}=c.outstanding.shift()
        if(id===c.ack){
          const age=c.ackAt-time
          observe(c,cfg,c.ackAt,age,completed,msg.media)
          way(c,age,c.ackAt,capacity(c),cfg.window)
          c.ackDelay=c.ackDelay ? .9*c.ackDelay+.1*age : age
          c.late=age>145?(c.late||0)+1:Math.max(0,(c.late||0)-1)
          received(c,completed,c.ackAt)
          pageTook(c,msg.pageOwn,completed)
        }
      }
    }
}
setInterval(()=>{
  people.sweep()
  daylight.tick()
  for(const c of pilots){
    c.count=0
    c.sendPeaks.pop();c.sendPeaks.unshift(0)
    if(now()-c.pong>25000)c.socket.terminate()
    else if(now()-c.pong>7000)c.socket.ping()
    if(now()-c.lastInput>1400)control(c.p,{keys:[]})
  }
},1000)
import {cameraSpace} from './interplanetary.mjs'
import {crewPeer} from './habitat.mjs'
import {cue as deckCue} from './passenger.mjs'
import * as rides from './aboard.mjs'
function view(c,clients,t){
  const p=c.p
  const {name,pos,forward,up,right,tanHalf,speed,heading,near,alt,mode,shutter}=axes(p)
  const instant=worldSecond(t),date=stormDate(p,instant)
  const local=p.sector!=null?cameraSpace(bodies,p.sector,date):null
  const peers=clients.filter(a=>a!==c).map(a=>local?local.peer(crewPeer(a,p),a.p.sector):crewPeer(a,p))
  // Capture before dispatch. Later requests can change the control while a region is waiting.
  const frame=skyClock.frame(instant)
  const dayStamp=date===instant?frame:{offset:skyClock.time(date)-instant,speed:frame?.speed??1}
  const rideCars=rides.ready?rides.cars(p,clients):null
  return {frame:++c.frame,batch,t,...(dayStamp?{dayStamp}:null),...(rideCars?{cars:rideCars}:null),world:epoch(),seq:c.appliedSeq||0,version:cfg.version,w:cfg.w,h:cfg.h,me:p.id,name,pos,forward,up,right,tanHalf,speed,heading,near,alt,shutter,agl:p.agl,mode,deck:deckCue(p),target:p.plan?.body?.id??null,following:p.following??null,peers,bodies:local?.bodies??bodies,...(local?{sector:p.sector,outer:p.outer}:null),...zoomFields(p),
    ...(mode==='habitat'&&(p.landedSite||retirement?.portsClosed)?
       {place:p.landedSite?newSites.find(p.landedSite)?.name??'':'Settlement'}:null)}
}
// Pictures under way from their start until the page has them. Those still drawn or coded count too: else more start than may be under way, then none for a while, and so on.
function occupied(c){return c.outstanding.length+Math.max(c.waiting,c.coding.size)}
function capacity(c){
  return fewer(c,allowance(c,cfg))
}
// THE PAGE IS BEHIND. The page says with every receipt how long the picture took there from its LAST strip to being whole (pageOwn; media holds the spread of the machines too). That time over the time between two
// whole pictures is the number of pictures lying in the page. More on the way make every picture older and none quicker: then only as many as the way itself holds, one of them being decoded.
function pageTook(c,own,n){      // a page opened before this field says nothing: everything as without this rule
  const t=c.ackAt,gap=c.wholeAt?Math.min(10000,t-c.wholeAt)/Math.max(1,n):0;c.wholeAt=t;visits.picture(c,t,n)
  if(!gap||!Number.isFinite(own)||own<0)return
  own=Math.min(own,20000)
  c.pageGap=c.pageGap?.8*c.pageGap+.2*gap:gap;c.pageMs=c.pageMs==null?own:.8*c.pageMs+.2*own
  const lying=c.pageMs/Math.max(1,c.pageGap)
  if(c.pageMs>100&&lying>1.6)c.pageBehind=true
  else if(c.pageMs<60||lying<1.1)c.pageBehind=false
}
// No receipt for so long: one is taken for lost and the next picture goes out all the same. A page that is behind is slow, nothing is lost: there three times its own time between two pictures, at most 5 s.
function patience(c){return c.pageBehind?Math.max(600,Math.min(5000,3*c.pageGap)):600}
function fewer(c,most){
  return c.pageBehind?Math.max(2,Math.min(most,Math.ceil(((c.made||0)+Math.max(0,(c.ackDelay||0)-c.pageMs)+c.pageGap)/c.pageGap))):most
}
function deliver(c,v,strips,workers,ms){
  const socket=c.socket
  if(socket.readyState!==1||c.pause||v.frame<=c.sent||socket.bufferedAmount>1e6)return
  const merged=!!(cfg.merge&&c.merge)
  const bounds=merged&&c.delta&&cfg.delta?[]:null
  const images=merged?mergeJPEG(strips,v.w,v.h,bounds):strips.map(x=>x.data)
  const base={...v,merged,ms:Math.round(ms*100)/100,workers,strips:strips.map(({data,view,...rest})=>rest),
    ackMs:Math.round(c.ackDelay||0)}
  if(c.reuse&&cfg.reuse&&merged){
    const bytes=Buffer.concat(images)
    if(c.lastImage?.bytes.equals(bytes))return send(c,{...base,same:true},[])
    const next={frame:v.frame,bytes,bounds}
    const patch=bounds&&delta(next,c.lastImage,cfg.delta!=='rows')
    c.lastImage=next
    if(patch)return send(c,{...base,delta:patch.meta},patch.runs)
    return send(c,base,[bytes])
  }
  c.lastImage=null
  send(c,base,images)
}
function send(c,v,images){
  const t=now(),samples=c.samples,output=c.socket
  noteCPU(c,v.ms)
  v.limit=capacity(c)
  samples.push(t)
  while(samples.length>1&&t-samples[0]>1000)samples.shift()
  if(samples.length>=2&&t>samples[0])c.fps=Math.round(10000*(samples.length-1)/(t-samples[0]))/10
  const meta=Buffer.from(JSON.stringify({...v,fps:c.fps})),len=Buffer.allocUnsafe(4)
  len.writeUInt32LE(meta.length)
  // Bytes already waiting on this socket, before this picture joins them.
  if(output.bufferedAmount>c.sendPeaks[0])c.sendPeaks[0]=output.bufferedAmount
  // One message in several parts: a copy of every picture to join them kept the memory clean-up of a gateway with six players busy, 1.3 cores instead of .5.
  const parts=[Buffer.concat([len,meta]),...images].filter(b=>b.length)
  parts.forEach((b,k)=>output.send(b,{binary:true,compress:false,fin:k===parts.length-1}))
  duet.observe(c,v,t)
  if(v.frame<=c.sent)return
  c.outstanding.push({id:v.frame,time:t})
  if(c.outstanding.length>128)c.outstanding.shift()
  c.sent=v.frame
}
// ---- The video. regions.mjs gives the strips of a picture to the joiner, and here the coded picture comes back, in order. One stream per connection.
const joiner=new Joiner(process.env.PERI_JOINER||'./join',{
  picture(stream,p){
    const c=[...pilots].find(c=>c.stream===stream),told=c?.coding.get(p.picture)
    if(!c)return
    for(const k of c.coding.keys()){if(k>p.picture)break;if(k<p.picture)pictures.passed++;c.coding.delete(k)}      // the joiner was started anew: these are gone
    if(p.key)c.cut=false
    if(!told||c.pause||c.socket.readyState!==1||c.cut){if(!c.cut){c.cut=true;joiner.key(stream)}return}      // the page did not get this one: the next it gets stands alone
    c.made=c.made?.9*c.made+.1*(now()-told.at):now()-told.at      // ms from its start until it is coded
    const {v,made}=told,strips=made.map(m=>m.strip),workers=[...new Map(made.map(m=>[m.stat.id,m.stat])).values()]
    send(c,{...v,merged:true,native:true,codec:'h264',key:p.key,avc:avcName(p,c),config:p.config.length,light:p.lights.length,
      ms:Math.max(0,...made.map(m=>m.ms)),gatherMs:p.gather,codeMs:p.code,workers,strips,contributors:made.every(m=>m.by)?[...new Set(made.flatMap(m=>m.by))]:null,
      ackMs:Math.round(c.ackDelay||0)},[p.config,p.lights,p.units])
  },
  lost(){for(const c of pilots){pictures.lost+=c.coding.size;c.coding.clear()}}
})
// "avc1." and the three bytes of the decoder description that say profile, limits and level.
function avcName(p,c){return p.key?c.avc='avc1.'+p.config.toString('hex',1,4).toUpperCase():c.avc}
const video={
  begin(c,v){
    const tiles=c.tiles,layout=tiles.renderGeneration
    for(const p of c.coding.values())if(p.tiles!==tiles||p.layout!==layout)video.drop(c,p.v)      // the strips changed: nobody draws the rest of these
    c.coding.set(v.frame,{v,tiles,layout,made:null,at:now()});joiner.begin(c.stream,v.frame,{w:v.w,h:v.h,crf:cfg.videoCrf})
  },
  strip(c,v,at,data){joiner.piece(c.stream,v.frame,at,data)},
  drop(c,v){if(c.coding.get(v.frame)?.made===null){c.coding.delete(v.frame);joiner.drop(c.stream,v.frame)}},
  done(c,v,made){const p=c.coding.get(v.frame);if(p)p.made=made},
  capture,onError(err){failed++;console.warn(err.message)}
}
// Collect metadata only. A sampled camera enters the live atlas when
// all of its row owners have reported. Never retain encoded pixels.
const observing=new Map()
function gatherStats(frame,count){
  if(!count)return frame
  const key=frame.batch+'/'+frame.me+'/'+frame.frame
  const current=observing.get(key)
  if(!current){
    if(observing.size>=128)observing.delete(observing.keys().next().value)
    observing.set(key,frame)
    return
  }
  current.ms=Math.max(current.ms,frame.ms)
  // A batched VM reports the same stat with each of its emitted regions.
  for(const stat of frame.workers){
    const previous=current.workers.find(a=>a.id===stat.id)
    if(!previous)current.workers.push(stat)
    else if(previous.players!==stat.players){
      const owner=stat.players.find(p=>p.id===frame.me)
      const listed=previous.players.find(p=>p.id===frame.me)
      if(owner&&listed&&!listed.strips.some(x=>x.y===owner.strips[0].y&&(x.x||0)===(owner.strips[0].x||0))){
        previous.ms+=stat.ms
        previous.rtt=Math.max(previous.rtt,stat.rtt)
        listed.rows+=owner.rows
        listed.strips.push(...owner.strips)
      }
    }
  }
  current.strips.push(...frame.strips)
  if(current.strips.length<count)return
  observing.delete(key)
  current.strips.sort((a,b)=>a.y-b.y||(a.x||0)-(b.x||0))
  current.workers.sort((a,b)=>a.id-b.id)
  return current
}
function capture(views,groups,workers,ms,counts){
  for(const stat of workers){
    const n=nodes.get(stat.id)??bankHelpers.get(stat.id)
    if(n)n.report={stat,batch:views[0].batch,at:now()}
  }
  if(!fleet||Date.now()-fleet.at>=80||fleet.frames[0]?.batch===views[0].batch){
    const clean=workers.map(w=>({...w,players:w.players.map(({name,...p})=>p)}))
    const frames=views.map(({frame,batch,me,w,h},i)=>gatherStats({frame,batch,me,w,h,ms:Math.round(ms*100)/100,native:!!counts,
      strips:groups[i].map(({data,view,...t})=>t),workers:counts?[...clean]:clean},counts?.[i])).filter(Boolean)
    if(!frames.length)return
    if(fleet?.frames[0]?.batch===views[0].batch){
      fleet.frames.push(...frames)
      fleet.frames.sort((a,b)=>a.me-b.me)
    }
    else fleet={at:Date.now(),frames}
  }
}
// The flight moves in equal steps on one time grid, so every step's moment is known beforehand and two pictures lie a whole number of steps apart.
// 1/120 s: 60, 40, 30, 24 and 20 pictures a second are whole numbers of steps.
const STEP=1000/120
let step=Math.floor(now()/STEP)
let wakePending=false
function wake(){
  if(wakePending)return
  wakePending=true
  setImmediate(()=>{
    wakePending=false
    if(cfg.regionQueue?.wake&&cfg.asynchronous)schedule()
  })
}
// A new page is held for a moment instead of getting a JPEG at once: it is still testing its decoder. The first packet names only jpeg, that is no answer yet. A second one without h264 is.
function opening(c,time){
  if(c.opening===undefined)return false
  if(!c.tiles&&time<c.opening+600&&c.codec!=='jpeg'&&(c.h264!==false||!c.noH264&&time<c.opening+200))return true
  c.opening=undefined
  return false
}
function schedule(){
  if(transfer?.frozen){step=Math.floor(now()/STEP);return}
  const time=now(),actors=residents(),clients=actors.filter(c=>!c.pause&&pilots.has(c)&&c.socket.readyState===1)
  const reached=Math.floor(time/STEP)
  if(reached>step){
    step=Math.max(step,reached-12)      // after a stop of more than 0.1 s the flight goes on where it was
    const players=actors.map(c=>c.p)
    // Only a proved, live return and a silent primary may shorten a stale
    // held key. This does not pause, replace or detach a pilot or route.
    if(cfg.releaseStaleInput===true&&people.checking)for(const c of clients){
      if(c.p.keys?.size&&time-c.lastInput>=Math.max(200,Math.min(1400,1.8*(c.ackDelay||0)))&&
         people.returning(c))control(c.p,{keys:[]})
    }
    while(step<reached){
      // Physics and all cameras on this step share the same world pose.
      const instant=worldSecond(++step*STEP*.001)
      for(const c of actors){
        // Make the first replacement view at the saved camera, even if a
        // worker channel takes several ticks to admit this pilot.
        if(c.showSavedPose&&!c.frame&&!c.pause)continue
        const p=c.p
        tick(p,STEP/1000,players.filter(q=>q!==p),instant)
      }
    }
    for(const c of clients){
      c.appliedSeq=c.seq
      if(c.guard)c.remaining=[c.p.dx,c.p.dy]
    }
  }
  if(!clients.length||!nodes.size||!cfg.asynchronous&&time-lastStart<1000/cfg.fps-.4){
    rendererRelease?.step()
    return
  }
  if(cfg.solvers)alignSolvers(time)
  rendererRelease?.step()
  const writable=c=>!c.pause&&c.socket.readyState===1&&c.socket.bufferedAmount<5e5&&
    (occupied(c)<capacity(c)||time-c.ackAt>patience(c))
  const workers=paths(drawing(),cfg.fleetPaths,time)
  if(!workers.length)noWorkers(clients)
  if(cfg.parkFirst===true&&!workers.length)return
  let active=[]
  for(const pilot of clients){
    layOut(pilot,cfg,workers)
    if(opening(pilot,time))continue
    if(!due(pilot,cfg,time))continue
    if(!sound(pilot.p)){      // his last picture stays, and nobody else waits for a worker that draws it
      if(!pilot.unsound)console.error('VIEW without numbers, not drawn. Mode',pilot.p.mode,'at',bodies[pilot.p.near]?.name,pilot.p.plan?'on a trip':'')
      pilot.unsound=true;continue
    }
    pilot.unsound=false
    if(inflight>=cfg.depth&&!pilot.tiles)continue
    if(!servePilot(pilot,workers))continue
    if(!isAvailable(pilot,cfg,servingNodes(nodes))){blockedPilot(pilot);continue}
    if(writable(pilot))active.push(pilot)
  }
  if(!active.length||!workers.length)return
  if(cfg.regionQueue?.admission)active=admitPilots(active,clients,workers,cfg,time)
  if(!active.length)return
  if(cfg.asynchronous&&cfg.pilotSchedule?.gather&&nearDue(active,clients,cfg,time))return
  for(const c of active){
    if(occupied(c)>=capacity(c))c.ackAt=time
    submitted(c,cfg,time)
    c.waiting++
  }
  // Carry fractional timer error into the next tick without catch-up bursts.
  lastStart=cfg.pace!==false&&!cfg.asynchronous?Math.max(time-1.6,lastStart+1000/cfg.fps):time
  batch++
  const split=active.filter(c=>c.tiles)
  if(split.length){
    active=active.filter(c=>!c.tiles)
    dispatchRegions(split,c=>seen(c,view(c,actors,step*STEP*.001),()=>cfg,bodies[c.p.near]),cfg,{...video,start:time,onReady:cfg.regionQueue?.wake&&cfg.asynchronous?wake:null})
    if(!active.length)return
  }
  // Do not start a backlog of full JPEG cohorts. Nothing here captured a pose or view ID yet.
  const brake=cfg.cityBrake===true&&cfg.civ&&cfg.renderOptions?.CIV===1&&cfg.cityCommands?.length
  if(brake){
    active=active.filter(c=>{
      if(!inflight&&c.waiting===1)return true
      c.waiting--
      return false
    })
    if(!active.length)return
  }
  inflight++
  const teams=new Map(),settings=brake?{...cfg,hedge:0}:cfg,limits=limitTeams(active,workers,cfg,time)
  for(const c of active){
    const team=jpegTeam(c,limits?.pick(c,workers)??workers,settings,time)
    const key=team.map(n=>n.id).join(',')
    if(!teams.has(key))teams.set(key,{team,pilots:[]})
    teams.get(key).pilots.push(c)
  }
  let pending=teams.size
  for(const {team,pilots} of teams.values()){
    const views=pilots.map(c=>view(c,actors,step*STEP*.001))
    const rev=pilots.map(c=>c.elasticJPEG?.rev)
    renderBatch(batch,views,team,settings).then(({groups,workers})=>{
      const ms=now()-time
      capture(views,groups,workers,ms)
      pilots.forEach((c,i)=>{
        for(const tile of groups[i])drew(views[i].me,tile.worker)
        jpegComplete(c,views[i],settings,ms,groups[i],workers,rev[i],now())
        deliver(c,views[i],groups[i],workers,ms)
      })
    }).catch(e=>{failed++;console.warn(e.message)}).finally(()=>{
      if(!--pending)inflight--
      for(const c of pilots)c.waiting--
    })
  }
}
setInterval(schedule,2)
setInterval(()=>tellMachines(pilots,cfg),250)
// PERI_PORTS: added to every port that workers and receivers come to, so a new version can run beside the old one
const beside=+(process.env.PERI_PORTS||0)
if(process.env.PERI_SIM==='1')climate(nodes,9445+beside)
if(cfg.mechanics){mechanics(nodes);enableBinary(orbitObjects)}
if(cfg.ice)attachIce(nodes)
if(cfg.solvers)attachSolvers(nodes,cfg.solvers,9450+beside)
if(process.env.PERI_CIV_PIN==='1'||process.env.PERI_CIV_PIN==='2'){
  const {settleCharts}=await import('./civ-ready.mjs')
  await settleCharts()
}
if(transfer){
  transfer.restore()
  // Other pilots can see an outstanding seat as soon as the first group
  // returns. Reconcile all saved supports before admitting that group.
  const restored=transfer.peers()
  // Pelagos tree admission depends on the surveyed street clearings,
  // even when a returning pilot has no settlement or berth marker.
  if(restored.some(p=>p.near===0||p.townBerth||p.plan?.town||p.town))await townSurvey
  restoreFlights(restored)
  setInterval(transfer.step,50).unref()
}
// Places of players whose connection ended with the previous process.
const returned=people.restore()
if(process.env.PERI_BESIDE||returned.some(p=>p.near===0||p.townBerth||p.plan?.town||p.town))await townSurvey
if(returned.length)restoreFlights(returned)
setInterval(people.save,2000).unref()
// The next version takes the players: their places are in the file before their pages lose this one and knock there
process.on('SIGUSR2',()=>{people.handOver();for(const c of ws.clients)c.close(1012,'Release ready')})
process.once('SIGTERM',()=>{people.saveNow();lastLines();process.kill(process.pid,'SIGTERM')})
listen(9443+beside)
if(process.env.PERI_REPLAY==='1') (await import('../lab/replay.mjs')).startLab(pilots)
server.listen(+(process.env.PORT||8080),process.env.PERI_LISTEN||'127.0.0.1',()=>console.log('Flight deck ready'))
