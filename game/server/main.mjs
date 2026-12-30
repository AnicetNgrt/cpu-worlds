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
import {readFileSync as file,existsSync} from 'node:fs'
import {readFile as load} from 'node:fs/promises'
import {resolve} from 'node:path'
import {reports} from './results.mjs'
import {performance} from 'node:perf_hooks'
import {worldSecond} from './clock.mjs'
import {dayControl,skyClock} from './daylight.mjs'
import {WebSocketServer} from 'ws'
import {bodies,spawn,tick,control,enableBinary,transferBodies,restoreIceContact,restoreFlights,stormDate} from './flight.mjs'
import {handoff} from './handoff.mjs'
import {axes,fields as zoomFields} from './zoom.mjs'
import {townSurvey} from './settlements.mjs'
import {presence} from './occupancy.mjs'
import {listen,nodes,renderBatch,resilience,canDraw,parkIssued,parkRefused,sharing} from './pool.mjs'
import {shareSettings} from './share.mjs'
import {seen} from './surround.mjs'
import {limitTeams,machineWish,tellMachines,drew} from './team-limits.mjs'
import {watch} from './loadmap.mjs'
import {history} from './partition.mjs'
import {mergeJPEG} from './jpeg.mjs'
import {delta} from './delta.mjs'
import {Encoder,avcAvailable} from './video.mjs'
import {dispatch,lanes,wantsVideo} from './dispatch.mjs'
import {allowance,observe,noteCPU,due,submitted} from './credits.mjs'
import {shell} from './shell.mjs'
import * as newSites from './sites.mjs'
import '../web/metadata.js'
import {offer,attach,unlink,clearPath,choose,timedOut} from './paths.mjs'
import {travel,paths} from './transit.mjs'
import {regionsFor,jpegTeam,jpegComplete} from './elastic.mjs'
import {noteSent} from './interleave.mjs'
import {deactivate,armRegions,drawsAhead,besideWhole,wholeMayGo,landing,refreshRegions,renewRegionRepair,attachRegion,checkRegions,isAvailable,dispatchRegions,resumeRegions} from './regions.mjs'
import {recordPart,delivered} from './backlog.mjs'
import {leadStats} from './overlap.mjs'
import {portsReady} from './regions.mjs'
import {nearDue} from './pairing.mjs'
import {admitPilots,rateInfo} from './fresh.mjs'
import {relativeSnapshot} from './relative-rate.mjs'
import {bindStaticRates} from './worker-rate.mjs'
import {duetFeed} from './duet.mjs'
import {checkProfile,ProfileError,profile as retirement} from './retirement.mjs'
import {surveyed} from './municipal.mjs'

const now=()=>performance.now()
import {regionLimit} from './windows.mjs'
const defaults={w:1920,h:1080,quality:91,grain:6,bands:2,fps:60,depth:2,queue:5,version:'0.3.0',mask:[],history:history(),merge:true,reuse:true}
let cfg={...defaults}
shareSettings(()=>cfg)
let cockpit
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
    next.avc=avcAvailable(next)
    cockpit=next.bundle?shell():null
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
const types={html:'text/html; charset=utf-8',js:'text/javascript; charset=utf-8',css:'text/css; charset=utf-8',svg:'image/svg+xml',woff2:'font/woff2',txt:'text/plain',png:'image/png',jpg:'image/jpeg',webp:'image/webp'}
const pilots=new Set()
const daylight=dayControl({pilots,now:()=>worldSecond(now()*.001),
  enabled:cfg.daylight===true&&process.env.PERI_SOLAR==='1'&&process.env.LEGACY_CAMERA!=='1',
  origin:Number(process.env.PERI_ORIGIN_MS)||0,path:resolve('.daylight-v1.json')})
const people=presence(pilots,join,now,{
  check:()=>cfg.returnLiveness===true,
  blocked:()=>!!transfer?.busy,
  file:resolve('.kept-flights-v1.bin'),world:()=>flightWorld()
})
let fleet=null
const duet=duetFeed()
let batch=0, inflight=0, lastStart=0, nextID=0, failed=0
const rendererRelease=startGateway({
  directory:process.env.PERI_BANK_DIRECTORY,primary:nodes,standby:bankHelpers,
  reference:1,statesFor,drawsSame,drawnBus,at:()=>worldSecond(now()*.001)
})
const available=(group=nodes)=>[...group.values()].filter(n=>!n.syncing&&(!cfg.mechanics||n.kestrel)&&(!cfg.ice||n.ice)&&(!cfg.mask.length||cfg.mask.includes(n.id))).sort((a,b)=>a.id-b.id)
const drawing=()=>{const group=available(servingNodes(nodes));return cfg.parkFirst===true?group.filter(n=>canDraw(n,cfg)):group}
const labReports=reports()
const flightWorld=()=>({version:cfg.version,catalog:transferBodies(),clock:Number(process.env.PERI_ORIGIN_MS),
  features:JSON.stringify([cfg.w,cfg.h,cfg.meridian,cfg.terrain,cfg.solar,cfg.travel,cfg.compact,cfg.armada,
    cfg.world,cfg.directWorld,cfg.mechanics,cfg.ice,cfg.crust,cfg.cover,cfg.solvers?.groups,globalThis.periMeta.version,
    ...(retirement?[retirement.identity]:[]),
    ...['MERIDIAN','SURFACE','PERI_SOLAR','PERI_TRAVEL','PERI_COMPACT','PERI_ARMADA','PERI_SIM','PERI_DIRECT_WORLD']
      .map(k=>process.env[k]==='1')])})
const transfer=handoff({dir:process.env.PERI_HANDOFF_DIR||(existsSync('.flight/enabled')&&resolve('.flight')),pilots,joinPilot:join,
  idle:()=>inflight===0,
  canHold:()=>people.reserved===0&&!people.checking&&skyClock.current.to===1,
  world:flightWorld,
  ready:()=>{
    // A worker can render several regions. Count members independently.
    const needed=Number(process.env.PERI_HANDOFF_WORKERS||cfg.solvers?.nodes||1)
    const weather=cfg.world&&worldReport(),models=cfg.solvers&&solverStats()
    return Number.isSafeInteger(needed)&&needed>0&&available().filter(n=>!n.solving).length>=needed&&
      (!cfg.world||weather?.length===2&&weather.every(w=>w.online&&w.age!=null))&&
      (!cfg.solvers||models?.length===cfg.solvers.groups.length&&models.every(m=>m.seq&&m.receivers>=needed))&&
      (!cfg.mechanics||orbitStats()!=null)&&(!cfg.ice||iceStats()!=null)
  }})
// A mixed install must not start a second ordinary game during preparation.
// This is a startup compatibility check only. No change to connection policy.
const flightShell=['wake.html','wake.js','flight.js'].every(name=>{
  try{return file('web/'+name,'utf8').includes('peri-flight-shell/v1')}
  catch{return false}
})
const server=http.createServer((req,res)=>{
  res.setHeader('Referrer-Policy','no-referrer')
  res.setHeader('X-Content-Type-Options','nosniff')
  res.setHeader('Cache-Control','no-store')
  res.setHeader('Content-Security-Policy',"default-src 'self'; connect-src 'self' wss: ws:; img-src 'self' blob: data:; style-src 'self' 'unsafe-inline'; frame-ancestors 'self'")
  let path=req.url.split('?')[0]
// Every window a browser opens at the plain address gets the outer frame, so that it renews itself after a release.
// Never change an upgrade or a child URL. /index.html stays the way past the frame.
  if(flightShell&&req.method==='GET'){
    const dest=req.headers['sec-fetch-dest']
    if((path==='/'||path==='/index.html')&&(!dest||dest==='document')){
      const args=new URLSearchParams(req.url.slice(path.length)).getAll('stay')
      if(path==='/'&&dest==='document'||args.length===1&&args[0]==='1')path='/wake.html'
    }else if(path==='/wake-stage.html'&&(!dest||dest==='iframe')){
      // No matching bundle on an old gateway, so never start a second pilot.
      const args=new URLSearchParams(req.url.slice(path.length)).getAll('v')
      if(args.length===1&&args[0]===String(cfg.version))path='/index.html'
    }
  }
  if(cockpit&&(path==='/'||path==='/index.html'))return cockpit(req,res)
  if(path==='/fleet'){
    res.setHeader('Content-Type','application/json')
    const snapshot=fleet&&Date.now()-fleet.at<1400?fleet:{at:Date.now(),frames:[]}
    const tracks=req.url.startsWith('/fleet?duet=')?duet.read(live(),now(),Number(req.url.slice(12))):undefined
    return res.end(JSON.stringify({...snapshot,online:available().map(n=>({id:n.id,cores:n.cores,path:travel(n,now())})),tracks}))
  }
  if(path==='/research.html')res.setHeader('Content-Security-Policy',res.getHeader('Content-Security-Policy')+"; script-src 'sha256-AV/DPCjInLo9SUCGatevyPwqKVM3E3Eh9cu0qbSP2Yo='")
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
    const laneInfo=c=>({worker:c.lane?.id??0,ack:Math.round(c.ackDelay||0),capacity:capacity(c),inFlight:c.outstanding.length})
    const streams=live().map(c=>({fps:c.fps,format:c.tiles?.live?'bands':c.lane?'native':c.encoder?'avc':'jpeg',...laneInfo(c),side:c.side?laneInfo(c.side):null,client:c.client,sendPeak:Math.max(...c.sendPeaks),overlap:leadStats(c.tiles),elastic:c.elastic?c.allocation:undefined}))
    return res.end(JSON.stringify({version:cfg.version,landing,...(cfg.shareRows?{sharing}:{}),...(cfg.parkFirst===true?{parkFirst:true,parkRefused,parkIssued}:{}),retirement,dayClock:daylight.state(),handoff:transfer?.info(),world:worldReport(),solvers:solverStats(),gravity:orbitStats(),ice:iceStats(),hourly:cfg.hourly,batch,failed,inflight,pilots:pilots.size,reserved:people.reserved,resilience,streams,connected:[...nodes.values()].sort((a,b)=>a.id-b.id).map(n=>({id:n.id,syncing:!!n.syncing,weather:!!n.weatherWaiting,solver:!!n.solving,late:!!n.late,fields:n.activeFields,orders:n.jobs.size})),nodes:available().map(n=>({id:n.id,cores:n.cores,queue:n.jobs.size,relative:cfg.relativeRate===true&&cfg.phaseReport===true?relativeSnapshot(n,cfg,now()):undefined,calibration:cfg.regionQueue?.probe?rateInfo(n,cfg):undefined,vcpu:n.supply?{lost:Math.round(n.supply.mean*1000)/10,reads:n.supply.reads,ms:Math.round(now()-n.supply.at),rest:n.supply.until>now()}:undefined,reply:replyStats(n),phase:cfg.phaseReport===true?phaseStats(n,now()):undefined,path:travel(n,now()),delayMs:Math.round(n.delay||0),off:n.skipUntil>now()}))}))
  }
  const name=path==='/'?'index.html':path==='/favicon.ico'?'mark.svg':path.slice(1)
  if(/^[A-Za-z0-9._-]+$/.test(name)&&types[name.split('.').at(-1)]){
    load('web/'+name).then(data=>{
      res.setHeader('Content-Type',types[name.split('.').at(-1)])
      if(/\.(woff2|png|svg)$/.test(name))res.setHeader('Cache-Control','private, max-age=120')
      return res.end(data)
    },()=>res.writeHead(404).end())
    return
  }
  res.writeHead(404).end()
})
const ws=new WebSocketServer({noServer:true,maxPayload:4096,perMessageDeflate:false})
server.on('upgrade',(req,sock,head)=>{
  const path=req.url.split('?')[0]
  const resume=path==='/resume'&&transfer?.resuming&&req.headers.origin&&ws.clients.size<176
  const returning=path==='/return'&&req.headers.origin&&!transfer?.busy&&ws.clients.size<176
  if(!(resume||returning||path==='/ws'&&(transfer?.admit??true)&&people.admits(transfer?.waiting)||path==='/aux'&&cfg.paths&&ws.clients.size<64||path==='/band'&&cfg.regions&&ws.clients.size<144))return sock.destroy()
  try{
    if(req.headers.origin){
      const origin=new URL(req.headers.origin)
      const hosts=[req.headers.host,req.headers['x-forwarded-host'],process.env.BOAT_HOST]
      if(!hosts.includes(origin.host))return sock.destroy()
    }
  }catch{return sock.destroy()}
  ws.handleUpgrade(req,sock,head,c=>path==='/aux'?attach(c,acknowledge):path==='/band'?attachRegion(c):
    resume?transfer.attach(c,req.headers.origin):returning?people.attach(c,req.headers.origin):join(c,req.headers.origin))
})
const live=()=>[...pilots].filter(x=>!x.pause)
const residents=()=>people.members(transfer?.residents())
function join(socket,origin,restored,pause=false,returning=false){
  const others=residents().map(c=>c.p)
  nextID=Math.max(nextID,people.top,...others.map(p=>p.id),restored?.id||0)
  if(restored&&!returning)restoreIceContact(restored)
  const p=restored||spawn(++nextID,others)
  const c={p,socket,origin,pause,frame:0,sent:0,ack:0,ackAt:now(),lastInput:now(),fps:0,samples:[],pong:now(),count:0,outstanding:[],waiting:0,codec:'auto',sendPeaks:[0,0,0]}
  if(restored&&!returning)c.showSavedPose=true
  if(!restored){c.landAt=c.opening=now();landing.opened++}
  pilots.add(c)
  daylight.join(c)
  socket.on('close',code=>{
    if(code===1000||code===1001)c.departing=true
    pilots.delete(c)
    if(c.triedCells&&globalThis.periPilotTrial?.id===p.id)globalThis.periPilotTrial=null
    watch(p.id,null)
    daylight.drop(c)
    control(p,{pause:true})
    people.leave(c,transfer?.frozen)
    unlink(c);deactivate(c);c.encoder?.close()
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
    if(cfg.regionRepair?.rearm===true&&msg.renew)renewRegionRepair(c,msg.renew)
    if(cfg.regionRepair?.coalesce===true&&Array.isArray(msg.receipts)&&c.tiles?.run===msg.rr)
      c.tiles?.repair?.receive(Buffer.from(JSON.stringify(msg.receipts)),false)
    if(msg.metadata!==undefined)c.metadata=msg.metadata===globalThis.periMeta.version?msg.metadata:0
    if(msg.movingColumns===1)c.movingColumns=true
    if(msg.resizeRegions===1)c.resizeRegions=true
    if(msg.resizeTwelve===1&&c.resizeRegions)c.resizeTwelve=true
      if(msg.halfMotion===1&&c.resizeTwelve)c.halfMotion=true
    if(msg.resizeTwentyFour===1&&c.resizeTwelve)c.resizeTwentyFour=true
    if(msg.regionCapacity===29)c.regionCapacity=29
    if(msg.resizeTwentyNine===1&&c.resizeTwentyFour&&c.regionCapacity===29)c.resizeTwentyNine=true
    if(msg.regionMux===1)c.regionMux=true
    if(msg.regionCapacity===64&&c.regionMux){
      c.regionCapacity=64
      if(msg.resizeWide===1&&c.resizeTwentyFour)c.resizeWide=true
    }
    if(msg.cameraBanks===2)c.twoBanks=true
    if(msg.lateStrips===1)c.lateStrips=true
    if(msg.surround===1)c.surround=true
    if(msg.holes===1)c.holes=true
    if(msg.toWorker===1&&cfg.egress)c.toWorker=true
    if(Number.isSafeInteger(msg.workerReady))portsReady(c,msg.workerReady,msg.live)
    if(Number.isInteger(msg.guard)&&msg.guard>=0&&msg.guard<=4)c.guard=msg.guard
    if(msg.merge===true)c.merge=true
    if(msg.delta===1)c.delta=true
    if(msg.reuse===true)c.reuse=true
    if(Array.isArray(msg.codecs)){c.h264=msg.codecs.includes('h264');if(c.h264)c.agreedAt??=now();c.noH264=!c.h264&&c.saidCodecs===true;c.saidCodecs=true}
    if(['jpeg','auto','h264'].includes(msg.codec))c.codec=msg.codec
    if(msg.paths===1||msg.paths===2)c.wantPair=msg.paths===2
    if(typeof msg.elastic==='boolean'){
      c.elastic=msg.elastic
      if(!c.elastic){c.allocation=c.elasticJPEG=undefined}
    }
    if(msg.bands!=null){
      const pool=drawing(),count=regionsFor(c,msg.bands,cfg,pool)
      if(count>=2){unlink(c);c.wantPair=false}
      armRegions(c,count,cfg,pool)
    }
    if(c.codec==='jpeg'||c.wantPair||!c.h264)deactivate(c,true)
    if(!c.h264||!c.wantPair||c.codec==='jpeg'){
      if(c.side||c.ticket)unlink(c)
    }else if(c.lane&&msg.paths===2)offer(c,true,cfg)
    if(msg.keyframe===true){
      if(msg.refresh)refreshRegions(c,msg.refresh)
      c.lastImage=null
      c.resetLane=true
      if(c.side)c.side.resetLane=true
      if(c.encoder)c.encoder.force=true
    }
    if(typeof msg.pause==='boolean'){
      c.pause=msg.pause
      clearPath(c)
      if(c.side){c.side.pause=msg.pause;clearPath(c.side)}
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
          delivered(c,cfg,c.ackAt,id)
          observe(c,cfg,c.ackAt,age,completed,msg.media)
          c.minAck=Math.min(age,(c.minAck??age)+.012)
          c.ackDelay=c.ackDelay ? .9*c.ackDelay+.1*age : age
          c.late=age>145?(c.late||0)+1:Math.max(0,(c.late||0)-1)
          pageTook(c,msg.pageOwn,completed)
        }
      }
    }
}
setInterval(()=>{
  people.sweep()
  daylight.tick()
  for(const c of pilots){
    timedOut(c,now())
    checkRegions(c,now())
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
function capacity(c){
  if(c.side||c.owner)return Math.max(2,cfg.pathQueue||Math.ceil(cfg.queue/2))
  return fewer(c,allowance(c,cfg))
}
// THE PAGE IS BEHIND. The page says with every receipt how long the picture took there from its LAST strip to being whole (pageOwn; media holds the spread of the machines too). That time over the time between two
// whole pictures is the number of pictures lying in the page. More on the way make every picture older and none quicker: then only as many as the way itself holds, one of them being decoded.
function pageTook(c,own,n){      // a page opened before this field says nothing: everything as without this rule
  const t=c.ackAt,gap=c.wholeAt?Math.min(10000,t-c.wholeAt)/Math.max(1,n):0;c.wholeAt=t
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
  return c.pageBehind?Math.max(2,Math.min(most,Math.ceil((Math.max(0,(c.ackDelay||0)-c.pageMs)+c.pageGap)/c.pageGap))):most
}
function encode(c,snapshot){
  const {base,bytes,ready}=snapshot
  const {encoder,socket}=c
  if(encoder.busy){
    if(cfg.pipeline&&base.frame>encoder.frame&&(!c.pending||base.frame>c.pending.base.frame))c.pending=snapshot
    return
  }
  const waitMs=Math.round((now()-ready)*100)/100
  encoder.put(base.frame,bytes,(buf,details)=>{
    if(socket.readyState!==1||c.pause||base.frame<=c.sent||encoder!==c.encoder)return
    send(c,{...base,...details,waitMs},[buf])
    const next=c.pending
    c.pending=null
    if(next&&next.base.frame>c.sent&&socket.bufferedAmount<5e5&&now()-next.ready<2e3/cfg.fps)encode(c,next)
  })
}
function deliver(c,v,strips,workers,ms){
  const socket=c.socket
  if(c.lane||socket.readyState!==1||c.pause||v.frame<=c.sent||socket.bufferedAmount>1e6)return
  if(!wholeMayGo(c))return
  const avc=wantsVideo(c,cfg)
  const merged=Boolean(avc||(cfg.merge&&c.merge))
  const bounds=merged&&c.delta&&cfg.delta&&!avc?[]:null
  const images=merged?mergeJPEG(strips,v.w,v.h,bounds):strips.map(x=>x.data)
  const base={...v,merged,ms:Math.round(ms*100)/100,workers,strips:strips.map(({data,view,...rest})=>rest),
    avcAvailable:!!cfg.avc&&!c.videoError,ackMs:Math.round(c.ackDelay||0)}
  if(avc){
    c.lastImage=null
    if(!c.encoder)c.encoder=new Encoder(cfg,()=>{c.videoError=true;c.encoder=null;c.pending=null})
    encode(c,{base,bytes:Buffer.concat(images),ready:now()})
    return
  }
  if(c.encoder){c.encoder.close();c.encoder=null;c.pending=null}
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
function send(c,v,images,output=c.socket){
  const t=now()
  if(cfg.feedback&&v.shard)recordPart(c.tiles,cfg,v,images[0]?.length??0,t)
  // A picture counts as sent with its first strip, whichever that is: strip 0 may be the late one, or left out.
  const extra=v.shard?.first!==undefined?!v.shard.first:!!v.shard?.index
  if(!extra)noteCPU(c,v.ms)
  v.limit=capacity(c)
  // A full camera belongs to one worker. Include the rest of the pool for
  // inspection without waiting for unrelated pilots to finish their frames.
  if(v.native&&!v.shard){
    v.workers=available(servingNodes(nodes)).map(n=>{
      const current=v.workers.find(w=>w.id===n.id)
      if(current)return current
      const recent=n.report
      if(recent&&t-recent.at<500)return {...recent.stat,otherBatch:recent.batch}
      return {id:n.id,cores:n.cores,ms:0,rtt:0,mp:0,load:0,players:[]}
    })
  }
  const parent=c.owner||c
  if(v.native&&cfg.paths&&!c.owner&&!v.shard){
    v.pairable=true
    if(c.wantPair&&!c.side&&!c.ticket&&(!c.offered||t-c.offered>2500)){
      c.offered=t
      offer(c,true,cfg)
    }
  }
  const samples=parent.samples
  if(cfg.regions){
    const count=drawing().filter(n=>n.regions&&(!cfg.regionMask?.length||cfg.regionMask.includes(n.id))).length
    const perNode=c.regionMux&&cfg.layoutByCount?4:3
    v.maxBands=count>=2?Math.min(regionLimit(cfg,c),cfg.fleetPaths&&cfg.elastic&&c.elastic?count*perNode:count):0
    if(cfg.paths&&v.shard)v.pairable=true
  }
  if(!extra)samples.push(t)
  while(samples.length>1&&t-samples[0]>1000)samples.shift()
  if(samples.length>=2&&t>samples[0])parent.fps=Math.round(10000*(samples.length-1)/(t-samples[0]))/10
  if(output){
    const fields={...v,fps:parent.fps,...(parent.side?{path:c.path||0,paths:2}:{})}
    // Metadata v1 preserves unknown bank and refresh fields in each
    // packet's extension object. Leave legacy and unnegotiated peers alone.
    const bank=cfg.windowMetadata===true&&parent.tiles?.windowed&&parent.twoBanks
    const packed=cfg.binaryMetadata===true&&v.shard&&(v.shard.bank==null||bank)&&parent.metadata===globalThis.periMeta.version
    const meta=packed?globalThis.periMeta.encode(fields):Buffer.from(JSON.stringify(fields))
    const len=Buffer.allocUnsafe(4)
    len.writeUInt32LE(meta.length)
    // Bytes already waiting on this socket, before this picture joins them.
    if(output.bufferedAmount>parent.sendPeaks[0])parent.sendPeaks[0]=output.bufferedAmount
    output.send(Buffer.concat([len,meta,...images]),{binary:true,compress:false})
  }
  duet.observe(c,v,t)
  if(extra)return
  noteSent(c,v.frame,t)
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
    const frames=views.map(({frame,batch,me,w,h},i)=>gatherStats({frame,batch,me,w,h,ms:Math.round(ms*100)/100,native:groups[i][0]?.key!==undefined,
      strips:groups[i].map(({data,view,...t})=>t),workers:counts?[...clean]:clean},counts?.[i])).filter(Boolean)
    if(!frames.length)return
    if(fleet?.frames[0]?.batch===views[0].batch){
      fleet.frames.push(...frames)
      fleet.frames.sort((a,b)=>a.me-b.me)
    }
    else fleet={at:Date.now(),frames}
  }
}
let sim=now()
let wakePending=false
function wake(){
  if(wakePending)return
  wakePending=true
  setImmediate(()=>{
    wakePending=false
    if(cfg.regionQueue?.wake&&cfg.asynchronous)schedule()
  })
}
// Allow the first layout to start before reserving workers for a full image.
// The first packet names only jpeg because the page is still testing its decoder: that is no answer yet. A second one without h264 is.
function opening(c,time){
  if(c.opening===undefined)return false
  if(c.tiles)c.openingHadTiles=true
  if(!c.tiles?.live&&time<c.opening+600&&c.codec!=='jpeg'&&(c.h264!==false||!c.noH264&&time<c.opening+200)&&!c.wantPair&&(c.tiles||!c.openingHadTiles))return true
  c.opening=undefined
  return false
}
function schedule(){
  if(transfer?.frozen){sim=now();return}
  const time=now(),actors=residents(),clients=actors.filter(c=>!c.pause&&pilots.has(c)&&c.socket.readyState===1)
  let dt=Math.min(.1,(time-sim)/1000)
  if(dt>=1/120||(dt>=.001&&time-lastStart>=1000/cfg.fps-.4)){
    sim=time
    const players=actors.map(c=>c.p)
    const end=worldSecond(sim*.001)
    // Only a proved, live return and a silent primary may shorten a stale
    // held key. This does not pause, replace or detach a pilot or route.
    if(cfg.releaseStaleInput===true&&people.checking)for(const c of clients){
      if(c.p.keys?.size&&time-c.lastInput>=Math.max(200,Math.min(1400,1.8*(c.ackDelay||0)))&&
         people.returning(c))control(c.p,{keys:[]})
    }
    while(dt>1e-8){
      const sub=Math.min(dt,1/90)
      // Physics and all cameras on this step share the same world pose.
      const instant=end-(dt-sub)
      for(const c of actors){
        // Make the first replacement view at the saved camera, even if a
        // worker channel takes several ticks to admit this pilot.
        if(c.showSavedPose&&!c.frame&&!c.pause)continue
        const p=c.p
        tick(p,sub,players.filter(q=>q!==p),instant)
      }
      dt-=sub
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
  const occupied=c=>c.outstanding.length+c.waiting-besideWhole(c)+Number(!!c.encoder?.busy)+Number(!!c.pending)
  const writable=c=>!c.pause&&c.socket.readyState===1&&c.socket.bufferedAmount<5e5&&(!c.encoder?.busy||cfg.pipeline&&!c.pending)&&
    ((c.videoPending||0)<(cfg.directDepth||2)||resumeRegions(c,cfg,workers))&&
    (occupied(c)<capacity(c)+(c.tiles?.refresh?1:0)||time-c.ackAt>patience(c))
  const workers=paths(drawing(),cfg.fleetPaths,time)
  if(!workers.length)noWorkers(clients)
  if(cfg.parkFirst===true&&!workers.length)return
  const native=cfg.native?lanes(workers,cfg):[]
  let active=[];const first=[]
  for(const pilot of clients){
    if(opening(pilot,time)){
      if(!pilot.side&&due(pilot,cfg,time)&&drawsAhead(pilot,cfg,time)&&
         servePilot(pilot,workers)&&choose(pilot,writable,cfg)===pilot&&
         pilot.tiles.parts.every(s=>workers.includes(s.node)))first.push(pilot)
      continue
    }
    if(!due(pilot,cfg,time))continue
    if(inflight>=cfg.depth&&!pilot.tiles?.live&&!(native.length&&wantsVideo(pilot,cfg)))continue
    if(pilot.side&&(!wantsVideo(pilot,cfg)||!cfg.paths||native.length<2))unlink(pilot)
    if(!servePilot(pilot,workers))continue
    if(!isAvailable(pilot,cfg,servingNodes(nodes))){blockedPilot(pilot);continue}
    const channel=choose(pilot,writable,cfg)
    if(channel)active.push(channel)
  }
  // Drawn ahead for pages that are still connecting: each alone, before the others are admitted.
  if(first.length&&workers.length){
    batch++
    for(const c of first){
      submitted(c,cfg,time)
      c.waiting++
      dispatchRegions([c],c=>seen(c,view(c,actors,sim*.001),()=>cfg,bodies[c.p.near]),cfg,send,capture,err=>{failed++;console.warn(err.message)},time,
        cfg.regionQueue?.wake&&cfg.asynchronous&&cfg.regionDepth===1?wake:null)
    }
  }
  if(!active.length||!workers.length)return
  if(cfg.regionQueue?.admission)active=admitPilots(active,clients,workers,cfg,time)
  if(!active.length)return
  if(cfg.asynchronous&&cfg.pilotSchedule?.gather&&nearDue(active,clients,cfg,time))return
  for(const c of active){
    if(occupied(c)>=capacity(c))c.ackAt=time
    submitted(c.owner||c,cfg,time)
    c.waiting++
  }
  // Carry fractional timer error into the next tick without catch-up bursts.
  lastStart=cfg.pace!==false&&!cfg.asynchronous?Math.max(time-1.6,lastStart+1000/cfg.fps):time
  batch++
  const split=active.filter(c=>c.tiles?.live)
  if(split.length){
    active=active.filter(c=>!c.tiles?.live)
    dispatchRegions(split,c=>seen(c,view(c,actors,sim*.001),()=>cfg,bodies[c.p.near]),cfg,send,capture,err=>{failed++;console.warn(err.message)},time,
      cfg.regionQueue?.wake&&cfg.asynchronous&&cfg.regionDepth===1?wake:null)
    if(!active.length)return
  }
  if(cfg.native||active.some(c=>c.lane)){
    const channels=clients.flatMap(c=>c.side?[c,c.side]:[c])
    active=dispatch(active,channels,native,c=>view(c.owner||c,actors,sim*.001),cfg,send,capture,err=>{failed++;console.warn(err.message)},time)
    if(!active.length)return
  }
  // A direct codec on cooldown can fall through to JPEG after the
  // optimistic native-lane check. Do not start a backlog of full JPEG
  // cohorts. Nothing here captured a pose, view ID or AVC reference yet.
  const brake=cfg.cityBrake===true&&cfg.civ&&cfg.renderOptions?.CIV===1&&cfg.cityCommands?.length
  if(brake){
    active=active.filter(c=>{
      if(!inflight&&c.waiting-besideWhole(c)===1)return true
      c.waiting--
      return false
    })
    if(!active.length)return
  }
  inflight++
  const teams=new Map(),settings=brake?{...cfg,hedge:0}:cfg,limits=limitTeams(active.map(c=>c.owner||c),workers,cfg,time)
  for(const c of active){
    const team=jpegTeam(c,limits?.pick(c.owner||c,workers)??workers,settings,time)
    const key=team.map(n=>n.id).join(',')
    if(!teams.has(key))teams.set(key,{team,pilots:[]})
    teams.get(key).pilots.push(c)
  }
  let pending=teams.size
  for(const {team,pilots} of teams.values()){
    const views=pilots.map(c=>view(c,actors,sim*.001))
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
if(process.env.PERI_SIM==='1')climate(nodes)
if(cfg.mechanics){mechanics(nodes);enableBinary(orbitObjects)}
if(cfg.ice)attachIce(nodes)
if(cfg.solvers)attachSolvers(nodes,cfg.solvers)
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
if(returned.some(p=>p.near===0||p.townBerth||p.plan?.town||p.town))await townSurvey
if(returned.length)restoreFlights(returned)
setInterval(people.save,2000).unref()
process.once('SIGTERM',()=>{people.saveNow();lastLines();process.kill(process.pid,'SIGTERM')})
listen(+(process.env.POOL_PORT||9443))
if(process.env.PERI_REPLAY==='1') (await import('../lab/replay.mjs')).startLab(pilots)
server.listen(+(process.env.PORT||8080),'127.0.0.1',()=>console.log('Flight deck ready'))
