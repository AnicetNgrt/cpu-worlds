import './maps.mjs' // first of all: it ends a gateway that lacks a map
import {lastLines} from './lines.mjs'      // first of all: from here on no log line holds up the game
import {Flight,sendNote} from './flight-log.mjs'
import {download} from './flight-store.mjs'
import {profileState,second as sampleGame,updateSampling} from './flight-profile.mjs'
import {startRetry,stopRetry,readyRetry,watchRetry} from './flight-retry.mjs'
import {requestPixels,raster} from './pixel-size.mjs'
import {everyone,both} from './helpers.mjs'
import {attachSolvers,solverStats,alignSolvers,streetState} from './solverbus.mjs'
import {scopeUpdates,localUpdates} from './interest.mjs'
import {attachIce,followIce,iceStats,iceView} from './ice.mjs'
import {mechanics,followTrack,orbitObjects,orbitStats,orbitState} from './kestrel.mjs'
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
import {listen,nodes,gone,canDraw,sendToDealer} from './pool.mjs'
import {held} from './world-stamp.mjs'
import {Pictures,pictures,machineWish,tellMachines} from './pictures.mjs'
import {watch} from './loadmap.mjs'
import {allowance,received,way} from './credits.mjs'
import {pages,guard} from './page.mjs'
import {grouped} from './kinds.mjs'
import * as newSites from './sites.mjs'
import {travel} from './transit.mjs'
import {duetFeed} from './duet.mjs'
import {checkProfile,ProfileError,profile as retirement} from './retirement.mjs'
import {surveyed} from './municipal.mjs'

const now=()=>performance.now()
const defaults={w:1920,h:1080,quality:91,videoCrf:10,fps:60,queue:5,window:24,version:'0.3.0',mask:[]}
let cfg={...defaults}
let page
function configure(initial=false){
  try {
    const next={...defaults,...JSON.parse(file('config.json'))}
    for(const [key,min,max] of [['w',320,3840],['h',180,2160],['fps',1,500],['quality',1,100],['queue',1,90]]){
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
    cfg=next
    if(!initial)for(const c of pilots)c.log?.add('config',{config:cfg})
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
const fleet=new Map() // player -> who drew his newest picture
const duet=duetFeed()
let batch=0, lastStart=0, nextID=0
// How long newly opened pages take, in ms after the connection: to their agreement to H.264 and to the first view that is drawn. Numbers only, the last 64 pages, nothing about whom.
// opened - ready = pages that never got that far, or are on their way.
const landing={opened:0,ready:0,last:[]}
const available=(group=nodes)=>[...group.values()].filter(n=>!n.syncing&&(!cfg.mask.length||cfg.mask.includes(n.id))).sort((a,b)=>a.id-b.id)
const drawing=()=>available(both(nodes)).filter(n=>canDraw(n,cfg))
const cores=id=>both(nodes).get(id)?.cores??0
const labReports=reports()
const flightWorld=()=>({version:cfg.version,catalog:transferBodies(),clock:Number(process.env.PERI_ORIGIN_MS),
  features:JSON.stringify([cfg.w,cfg.h,cfg.meridian,cfg.terrain,cfg.solar,cfg.travel,cfg.compact,cfg.armada,
    cfg.world,cfg.directWorld,cfg.mechanics,cfg.ice,cfg.crust,cfg.cover,cfg.solvers?.groups,1,      // 1: the header of a picture, which versions before this one also name here
    ...(retirement?[retirement.identity]:[]),
    ...['MERIDIAN','SURFACE','PERI_SOLAR','PERI_TRAVEL','PERI_COMPACT','PERI_ARMADA','PERI_SIM','PERI_DIRECT_WORLD']
      .map(k=>process.env[k]==='1')])})
const transfer=handoff({dir:process.env.PERI_HANDOFF_DIR||(existsSync('.flight/enabled')&&resolve('.flight')),pilots,joinPilot:join,
  idle:()=>true,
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
  if(path==='/flight-trace')return void download(req,res)
  if(path==='/fleet'){
    res.setHeader('Content-Type','application/json')
    const recent=[...fleet.values()].filter(x=>Date.now()-x.at<1400),snapshot={at:Date.now(),frames:recent.map(x=>x.frame).sort((a,b)=>a.me-b.me)}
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
    const streams=live().map(c=>({fps:c.fps,format:c.h264&&c.codec!=='jpeg'?'video':'jpeg',ack:Math.round(c.ackDelay||0),capacity:capacity(c),inFlight:c.outstanding.length,drawing:c.works?.size??0,elastic:{active:c.drew?.size??0,team:show.teams.limit(c),ms:Math.round(c.drawMs??0)},client:c.client,player:c.socket.player,...(c.socket.robot?{robot:true}:{}),sinceShown:c.wholeAt?Math.round(now()-c.wholeAt):null,sendPeak:Math.max(...c.sendPeaks)}))
    return res.end(JSON.stringify({version:cfg.version,profiling:profileState(),landing,pictures,drawing:{...show.health(),lost:gone.count,held:held()},retirement,dayClock:daylight.state(),handoff:transfer?.info(),world:worldReport(),solvers:solverStats(),gravity:orbitStats(),ice:iceStats(),batch,pilots:pilots.size,reserved:people.reserved,streams,
      connected:[...both(nodes).values()].sort((a,b)=>a.id-b.id).map(n=>({id:n.id,cores:n.cores,syncing:!!n.syncing,solver:!!n.solving,fields:n.activeFields,path:travel(n,now())})),
      // Those that get pieces now. delayMs: how far away each is. oldest: ms since it got the piece that it has owed longest
      nodes:show.health().vms.map(({vm:id,cores,load,oldest})=>{const n=both(nodes).get(id),path=n&&travel(n,now());return {id,cores,load,oldest,path,delayMs:Math.round(path?.ms??0)}})}))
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
  const c={p,socket,origin,pause,stream:++streams,frame:0,sent:0,ack:0,ackAt:now(),lastInput:now(),fps:0,samples:[],pong:now(),count:0,outstanding:[],codec:'auto',sendPeaks:[0,0,0]}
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
    if(c.refly)stopRetry(c,'Disconnected')
    c.log?.end(code)
    if(c.triedCells&&globalThis.periPilotTrial?.id===p.id)globalThis.periPilotTrial=null
    watch(p.id,null)
    daylight.drop(c)
    control(p,{pause:true})
    people.leave(c,transfer?.frozen)
    fleet.delete(p.id);show.leave(c)
  })
  socket.on('error',()=>socket.terminate())
  socket.on('pong',()=>c.pong=now())
  socket.on('message',(data,binary)=>{
    if(binary||++c.count>650)return socket.close(1008)
    let msg
    try{msg=JSON.parse(data)}catch{return}
    if(!msg||typeof msg!=='object')return
    if(transfer?.packet(c,msg)||c.departing)return
    if(msg.flightLog&&typeof msg.flightLog==='object'){
      const m=msg.flightLog
      if(!c.log&&typeof m.book==='string'&&/^[a-f0-9]{48}$/.test(m.book)){
        c.log=new Flight(c,m,cfg,flightWorld())
      }else if(c.log){
        if(m.retry)void startRetry(c,m)
        else if(m.stop)stopRetry(c)
        else c.log.message(m).catch(()=>sendNote(c,{error:'Could not read the recording.'}))
      }
      return
    }
    c.log?.input(msg,step)
    if(msg.depart===true){c.departing=true;control(p,{pause:true});socket.close(1000);return}
    if(msg.recovery===1)people.issue(c)
    if(msg.loadMap!==undefined)watch(p.id,msg.loadMap===1?m=>{if(socket.readyState===1&&socket.bufferedAmount<65536)socket.send(JSON.stringify(m))}:null)
    if(msg.pixelWidth!==undefined)requestPixels(c,msg.pixelWidth,msg.pixelSamples,msg.edgePercent)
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
    if(Array.isArray(msg.codecs)){c.h264=msg.codecs.includes('h264');if(c.h264)c.agreedAt??=now();c.noH264=!c.h264&&c.saidCodecs===true;c.saidCodecs=true}
    if(['jpeg','auto','h264'].includes(msg.codec))c.codec=msg.codec
    if(msg.keyframe===true)show.key(c)
    if(typeof msg.pause==='boolean'){
      if(c.pause&&!msg.pause){
        // The hidden page closed its decoder. Receipts from before the
        // pause cannot measure the wait for its next complete picture.
        c.wholeAt=0
        show.key(c)
      }
      c.pause=msg.pause
      if(c.log)updateSampling()
      if(c.pause)visits.hidden(c)
    }
    acknowledge(c,msg)
    c.lastInput=now()
    if(!c.pause){const held=[...p.keys].sort().join();control(p,msg);if([...p.keys].sort().join()!==held)c.keyed=true;if(Number.isSafeInteger(msg.seq))c.steered=true}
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
    if(c.refly)watchRetry(c)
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
  const {w,h,pixelSamples,edgePercent}=raster(c,cfg,now())
  const p=c.p
  const {name,pos,forward,up,right,tanHalf,speed,heading,near,alt,mode,shutter}=axes(p)
  const instant=worldSecond(t),date=stormDate(p,instant)
  const local=p.sector!=null?cameraSpace(bodies,p.sector,date):null
  const peers=clients.filter(a=>a!==c).map(a=>local?local.peer(crewPeer(a,p),a.p.sector):crewPeer(a,p))
  // Capture before dispatch. Later requests can change the control while a region is waiting.
  const frame=skyClock.frame(instant)
  const dayStamp=date===instant?frame:{offset:skyClock.time(date)-instant,speed:frame?.speed??1}
  const rideCars=rides.ready?rides.cars(p,clients):null
  return {frame:0,batch,t,...(dayStamp?{dayStamp}:null),...(rideCars?{cars:rideCars}:null),world:epoch(),seq:c.appliedSeq||0,version:cfg.version,w,h,pixelSamples,edgePercent,me:p.id,name,pos,forward,up,right,tanHalf,speed,heading,near,alt,shutter,agl:p.agl,mode,deck:deckCue(p),target:p.plan?.body?.id??null,following:p.following??null,peers,bodies:local?.bodies??bodies,...(local?{sector:p.sector,outer:p.outer}:null),...zoomFields(p),
    ...(mode==='habitat'&&(p.landedSite||retirement?.portsClosed)?
       {place:p.landedSite?newSites.find(p.landedSite)?.name??'':'Settlement'}:null)}
}
// Pictures under way from their start until the page has them. Those still drawn or coded count too: else more start than may be under way, then none for a while, and so on.
function occupied(c){return c.outstanding.length+(c.works?.size??0)}
function capacity(c){return fewer(c,allowance(c,cfg))}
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
  return c.pageBehind?Math.max(2,Math.min(most,Math.ceil(((c.made??0)+Math.max(0,(c.ackDelay||0)-c.pageMs)+c.pageGap)/c.pageGap))):most
}
function send(c,v,images){
  const t=now(),samples=c.samples,output=c.socket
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
  c.log?.sent(v,parts.reduce((s,b)=>s+b.length,0))
  parts.forEach((b,k)=>output.send(b,{binary:true,compress:false,fin:k===parts.length-1}))
  duet.observe(c,v,t)
  fleet.set(v.me,{at:Date.now(),frame:{frame:v.frame,batch:v.batch,me:v.me,w:v.w,h:v.h,ms:v.ms,native:!!v.native,strips:v.strips,workers:v.workers.map(w=>({...w,players:w.players.map(({name,...p})=>p)}))}})
  if(v.frame<=c.sent)return
  c.outstanding.push({id:v.frame,time:t})
  if(c.outstanding.length>128)c.outstanding.shift()
  c.sent=v.frame
}
// PERI_PORTS: added to every port that workers and receivers come to, so a new version can run beside the old one
const beside=+(process.env.PERI_PORTS||0),dealerPort=9446+beside
const show=new Pictures(process.env.PERI_DEALER||'./deal',process.env.PERI_DEALER_ADDRESS||process.env.PERI_LISTEN||'127.0.0.1',dealerPort,{cores,send})
// The flight moves in equal steps on one time grid, so every step's moment is known beforehand and two pictures lie a whole number of steps apart.
// 1/120 s: 60, 40, 30, 24 and 20 pictures a second are whole numbers of steps.
const STEP=1000/120
let step=Math.floor(now()/STEP)
// A new page is held for a moment instead of getting a JPEG at once: it is still testing its decoder. The first packet names only jpeg, that is no answer yet. A second one without h264 is.
function opening(c,time){
  if(c.opening===undefined)return false
  if(!c.h264&&time<c.opening+600&&c.codec!=='jpeg'&&(c.h264!==false||!c.noH264&&time<c.opening+200))return true
  c.opening=undefined
  return false
}
// A view without numbers gets no picture: the last one stays, and nobody else waits for a VM that draws it.
function visible(c){
  const good=sound(c.p)
  if(!good&&!c.unsound)console.error('VIEW without numbers, not drawn. Mode',c.p.mode,'at',bodies[c.p.near]?.name,c.p.plan?'on a trip':'')
  c.unsound=!good
  return good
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
        if(c.log&&!c.pause)c.log.tick(step,p,axes(p))
      }
    }
    for(const c of clients){
      c.appliedSeq=c.seq
      if(c.keyed){c.keyed=false;c.turned=true} // the flight has made its first step with these keys
      if(c.guard)c.remaining=[c.p.dx,c.p.dy]
    }
  }
  if(cfg.solvers)alignSolvers(time)
  const group=drawing()
  for(const n of group)sendToDealer(n,dealerPort)
  if(!clients.length||!group.length||time-lastStart<1000/cfg.fps-.4)return
  const ready=clients.filter(c=>!opening(c,time)&&visible(c)&&(!c.refly||readyRetry(c,time))&&c.socket.bufferedAmount<5e5&&(occupied(c)<capacity(c)||c.turned||time-c.ackAt>patience(c)))
  if(!ready.length)return
  // Carry fractional timer error into the next tick without catch-up bursts.
  lastStart=Math.max(time-1.6,lastStart+1000/cfg.fps)
  batch++
  show.teams.update(clients,group.length,time)
  for(const c of ready){
    if(occupied(c)>=capacity(c)&&!c.turned){c.ackAt=time;c.outstanding.shift()}      // taken for lost
    if(!show.see(c,view(c,actors,step*STEP*.001),cfg,group,bodies[c.p.near])||c.landAt===undefined||!c.h264)continue
    const ms=t=>Math.round(t-c.landAt)
    landing.ready++;landing.last.push([c.agreedAt===undefined?-1:ms(c.agreedAt),ms(time)]);if(landing.last.length>64)landing.last.shift()
    c.landAt=undefined
  }
}
setInterval(schedule,2)
setInterval(()=>{
  if(![...pilots].some(c=>c.log))return
  sampleGame({at:Date.now(),step,batch,pilots:pilots.size,daylight:daylight.state(),pictures:{...pictures},
    dealer:show.report,weather:worldReport(),solvers:solverStats(),orbit:orbitStats(),ice:iceStats(),
    vms:[...both(nodes).values()].map(n=>({id:n.id,cores:n.cores,fields:n.activeFields,syncing:n.syncing,link:travel(n,now())}))})
},1000).unref()
setInterval(()=>tellMachines(pilots,drawing(),cores),250)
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
server.listen(+(process.env.PORT||8080),process.env.PERI_LISTEN||'127.0.0.1',()=>console.log('Flight deck ready'))
