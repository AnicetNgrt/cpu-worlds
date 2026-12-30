import {encoderOrder} from './avc-reference.mjs'
import {prepareRegion,rejected,countRefusal,declined,acceptedState,acceptsProof,frameMoved} from './bank-frame-state.mjs'
import {servingNodes} from './bank-render-routing.mjs'
import {createRequire as requireSocket} from 'node:module'
let kernelMinimum=null
try { kernelMinimum=requireSocket(import.meta.url)('./resend.node').again }
catch { console.error('Per-connection resend timing unavailable') }
function setLocalTiming(sock,id){
  if(!kernelMinimum||!Number.isInteger(id)||id<1||id>29&&(id<135||id>153))return
  const minUs=id>29?90000:45000
  const fd=[sock._parent?._handle?.fd,sock._handle?.fd].find(v=>Number.isInteger(v)&&v>=0)
  if(fd===undefined)return
  const value=kernelMinimum(fd,minUs)
  if(value!==minUs)console.error('Default resend timing retained for worker',id)
}
import {putCars,seated} from './cars.mjs'
import {replyProtocol,replyHello,copyLimit,replyMode,gatedReply,completeReply,attachReply,detachReply} from './reply.mjs'
import {watching,drawn} from './loadmap.mjs'
import {stripHeld,wholeBarred,wholeHeld,wholeDone,fillMissed,passOrder,ordered,closed,taken,gone,sharing,rowsProtocol,rectangles} from './share.mjs'
export {sharing}
import {prime} from './climate.mjs'
import {fieldReply} from './fields.mjs'
import {account} from './supply.mjs'
import {phaseFlag,phaseProtocol,phaseLength,readPhase} from './phase.mjs'
import {noteRateOwner} from './worker-rate.mjs'
import {primeTrack,followTrack} from './kestrel.mjs'
import {primeSolver} from './solverbus.mjs'
import {localUpdates,demand} from './interest.mjs'
import {primeIce,followIce} from './ice.mjs'
import {preambles} from './edge.mjs'
import {worldSecond} from './clock.mjs'
import {putDaylight} from './daylight.mjs'
import tls from 'node:tls'
import {helpers,serve,known,everyone} from './helpers.mjs'
import {readFileSync as file} from 'node:fs'
import {performance} from 'node:perf_hooks'
import {partition,learn} from './partition.mjs'
import {here} from './interplanetary.mjs'
import {started,finished,noteJob} from './city-commands.mjs'
import {identity} from './retirement.mjs'
import {cityTrace,traceCityJob} from './city-job-trace.mjs'
import {distant,offset} from './horizon.mjs'

import {bodies,ringLocal} from './flight.mjs'

const magic=0x31524850, spatialSize=736,legacySize=708
const ms=()=>performance.now()
const rounded=x=>Math.round(x*100)/100
export const nodes=new Map()
// Only camera commands are counted. Field subscriptions and physical readiness stay independent.
export const canDraw=(node,cfg)=>cfg.parkFirst!==true||node.id!==1
export const parkIssued={1:0}
export let parkRefused=0
// A rejected command is a lost assignment. It never completes a frame,
// consumes a presentation credit or ends the physical worker connection.
function refusedRegion(node,packet){
  if(packet.length!==16)return false
  const r=rejected(packet)
  if(!r)return false
  if(!acceptsProof(node))throw Error('Unexpected region refusal')
  const id=r.batch,job=node.jobs.get(id)
  countRefusal(node,r.reason)
  if(!job){if(node.shares)taken(node,packet);return true}
  if(!job.frameStamp)throw Error('Unmarked region refusal')
  declined(node,job.frameStamp,r.reason)
  node.jobs.delete(id)
  clearTimeout(job.deadline)
  if(node.shares)taken(node,packet)
  job.cityWitness?.('closed')
  if(job.city||node.jobs.size)finished(node,job)
  job.reject(frameMoved())
  return true
}
export function measure(node,packet){
  const id=packet.readUInt32LE(4), code=packet.readUInt32LE(8), time=packet.readUInt32LE(12)/1e3
  const job=node.jobs.get(id)
  const early=code>>>31, index=code&0x7fffffff, n=early?1:code
  if(!job||!!early!==!!job.replies||(early?index>=job.tiles.length||job.replies[index].sent:job.tiles.length!==n)||
     packet.length<16+12*n)throw Error('Invalid assignment')
  let off=16+12*n, pixels=0, compute=0
  for(let i=0;i<n;++i){
    const ordinal=early?index:i
    const t=job.tiles[ordinal], base=16+i*12
    t.n=packet.readUInt32LE(base)
    const raw=packet.readUInt32LE(base+4)
    t.ms=rounded((!ordinal&&job.meter?account(node,raw,ms()):raw)/1e3)
    const encoded=packet.readUInt32LE(base+8)
    if(job.direct)t.key=!!(encoded>>>31)
    if(job.direct&&node.boundary&&(encoded&0x40000000)){
      t.edges=(encoded>>>22)&255
      t.encode=rounded((encoded&0x003fffff)/1e3)
    }else t.encode=rounded((encoded&0x7fffffff)/1e3)
    compute+=t.ms+t.encode*(job.direct?job.direct[ordinal].threads:1)
    if(t.n>>>31){
      t.n&=0x7fffffff
      if(!job.direct?.[ordinal]?.emit||t.n<5||t.n>4194304)throw Error('Unexpected egress marker')
      t.detached=true
      t.data=Buffer.alloc(0)
    }else{
      t.data=packet.subarray(off,off+t.n)
      if(t.data.length!==t.n||t.n<5)throw Error('Invalid strip length')
      if(job.direct){
        if(t.data.readUInt32BE()!==1)throw Error('Invalid AVC payload')
      }else if(t.data[0]!==255||t.data[1]!==216)throw Error('Invalid JPEG size')
      off+=t.n
    }
    pixels+=t.h*(t.w||job.width)
  }
  if(off+(job.stamped?phaseLength:0)!==packet.length)throw Error('Invalid packet length')
  const now=ms(), elapsed=now-job.start
  const latency=Math.max(0,elapsed-time)
  node.delay=node.delay===undefined?latency:node.delay*.84+.16*Math.min(latency,80)
  node.samples.push({now,pixels,compute})
  while(node.samples.length>1&&node.samples[0].now<now-1000)node.samples.shift()
  const window=Math.max(100,now-node.samples[0].now)
  const sum=f=>node.samples.slice(1).reduce((s,v)=>s+v[f],0)
  const stat={id:node.id,cores:node.cores,ms:rounded(time),rtt:rounded(elapsed),
    load:Math.min(1,rounded(sum('compute')/(window*node.cores))),mp:rounded(sum('pixels')/(1000*window)),players:job.players}
  if(job.stamped)Object.defineProperty(stat,'phase',{value:readPhase(node,job,packet,time,now)})
  if(watching()&&!job.coarse)drawn(node,job,stat.ms,early?index:-1,early?null:rectangles(id,node))
  if(early){
    const part=job.replies[index]
    part.sent=true
    stat.reply=job.tiles.length-(--job.pending)
    stat.replies=job.tiles.length
    part.resolve({stat,tiles:[job.tiles[index]]})
    if(job.pending)return
  }
  if(job.frameStamp)acceptedState(node)
  job.cityWitness?.('reply',time,stat.phase)
  node.jobs.delete(id)
  clearTimeout(job.deadline)
  if(job.pass62!=null){
    const value=job.screen62={start:job.start,pass:job.pass62,received:now}
    Object.defineProperty(stat,'screen62',{value})
  }
  if(!job.coarse)closed(id,node,time)
  if(job.guard_)wholeDone(node,job)
  noteJob(node,job,'done')
  if(job.city||node.jobs.size)finished(node,job)
  job.resolve(stat)
}
function accept(sock){
  const who=known(sock,this,/^node-\d+$/)
  if(!who)return sock.destroy()
  const id=who.id,all=who.helper?helpers:nodes
  sock.setNoDelay(true)
  setLocalTiming(sock,id)
  sock.setKeepAlive(true,3000)
  let packet=Buffer.allocUnsafe(8), used=0
  let node=null,copy=false
  sock.on('data',part=>{
    try{
      // TLS delivers records of up to 16 KiB. Read into the final allocation
      // once, including when a length header straddles two records.
      for(let pos=0;pos<part.length;){
        if(node&&!used&&packet.length===4)while(part.length-pos>=16){      // whole messages in one record: handed on as they lie there
          const len=part.readUInt32LE(pos)
          if(len<16||len>(copy?copyLimit:96e6))throw Error('Invalid worker message')
          if(pos+len>part.length)break
          if(all.get(id)!==node||copy&&node.reply?.socket!==sock)return sock.destroy()
          const whole=part.subarray(pos,pos+len);pos+=len
          if(!copy&&(refusedRegion(node,whole)||fieldReply(node,whole)||node.shares&&taken(node,whole))){}
          else if(copy||node.replyCapable)completeReply(node,whole,copy,measure)
          else measure(node,whole)
        }
        if(pos>=part.length)break
        const n=Math.min(part.length-pos,packet.length-used)
        part.copy(packet,used,pos,pos+n)
        pos+=n
        used+=n
        if(used<packet.length)continue
        if(!node){
          const flags=packet.readUInt32LE(4),cores=flags&0x0000ffff
          if(packet.readUInt32LE()===replyHello){
            const active=all.get(id)
            if(!attachReply(active,sock,flags))throw Error('Inactive reply companion')
            node=active
            copy=true
            packet=Buffer.allocUnsafe(4)
            used=0
            continue
          }
          if(packet.readUInt32LE()!==(identity||magic)||cores>64||!cores)throw Error('Invalid worker handshake')
          all.get(id)?.sock.destroy()
          node={id,cores,cached:Boolean(flags&0x04000000),volumes:Boolean(flags&0x08000000),native:Boolean(flags>>>31),spatial:Boolean(flags&0x40000000),planar:Boolean(flags&0x20000000),regions:Boolean(flags&0x10000000),sock,jobs:new Map(),samples:[]}
          node.shares=sock.alpnProtocol===rowsProtocol
          node.phaseCapable=node.shares||sock.alpnProtocol===phaseProtocol
          node.replyCapable=node.phaseCapable||sock.alpnProtocol===replyProtocol
          node.windows=Boolean(flags&0x02000000)
          node.early=Boolean(flags&0x01000000)
          node.mosaic=Boolean(flags&0x00800000)
          node.flex=Boolean(flags&0x00400000)
          node.egress=Boolean(flags&0x00200000)
          node.kestrel=Boolean(flags&0x00100000)
          node.ice=Boolean(flags&0x00080000)
          node.boundary=Boolean(flags&0x00040000)
          if(process.env.PERI_SIM==='1'&&!node.volumes)throw Error('Missing world protocol')
          if(process.env.PERI_DIRECT_WORLD==='1'&&!node.cached)throw Error('Missing local field protocol')
          node.solver=Boolean(flags&0x00020000)
          node.meter=Boolean(flags&0x00010000)
          Object.defineProperty(node,'syncing',{get(){
            const p=this.fieldProof
            // Cold connections cannot draw before both fields are confirmed.
            // Warm transfers stay FIFO, with a bound on any missing receipt.
            return !!(this.weatherWaiting||this.solving||p&&(!p.ready||p.queue.length&&performance.now()-p.queue[0].at>3000))
          },set(v){this.weatherWaiting=!!v}})
          prime(node)
          primeTrack(node)
          primeIce(node)
          primeSolver(node)
          noteRateOwner(node)
          if(who.helper)node.helper=true
          all.set(id,node)
          console.log('Online',id,cores)
        }else if(packet.length===4){
          const len=packet.readUInt32LE()
          if(len<16||len>(copy?copyLimit:96e6))throw Error('Invalid worker message')
          packet=Buffer.allocUnsafe(len)
          packet.writeUInt32LE(len)
          continue
        }else{
          if(all.get(id)!==node||copy&&node.reply?.socket!==sock)return sock.destroy()
          if(!copy&&(refusedRegion(node,packet)||fieldReply(node,packet)||node.shares&&taken(node,packet))){}
          else if(copy||node.replyCapable)completeReply(node,packet,copy,measure)
          else measure(node,packet)
        }
        packet=Buffer.allocUnsafe(4)
        used=0
      }
    }catch(e){console.error(e.message); sock.destroy()}
  })
  sock.on('end',()=>{sock.why_??='end'})
  sock.on('error',e=>{sock.why_??=e?.code??'error';sock.destroy()})
  sock.on('close',()=>{
    sock.why_??='ours'      // guard.mjs: only a machine that ended by itself counts
    if(!node)return
    if(copy)return detachReply(node,sock)
    node.reply?.socket?.destroy()
    if(all.get(id)===node)all.delete(id)
    gone(node)
    for(const job of node.jobs.values()){noteJob(node,job,'lost');
      job.cityWitness?.('closed')
      clearTimeout(job.deadline);job.reject(Error('Lost worker '+id))
    }
    console.log('Offline',id)
  })
}
export function listen(port=9443){
  return serve(tls,{
    key:file('keys/gateway.key'),cert:file('keys/gateway.crt'),ca:file('keys/ca.crt'),
    ALPNProtocols:[rowsProtocol,phaseProtocol,replyProtocol],
    requestCert:true,rejectUnauthorized:true,minVersion:'TLSv1.3',handshakeTimeout:5000
  },accept).listen(port,'::')
}
export function cameras(views,spatial=process.env.LEGACY_CAMERA!=='1'){
  const cameraBytes=spatial?spatialSize:legacySize
  const b=Buffer.alloc(cameraBytes*views.length)
  for(const [i,view] of views.entries()){
    const c=seated(view)
    let p=i*cameraBytes
    for(const x of [c.w,c.h])p=b.writeUInt32LE(x,p)
    const time=worldSecond(c.t)
    for(const x of [time,c.tanHalf,...c.pos,...c.forward,...c.right,...c.up])p=b.writeFloatLE(x,p)
    p=b.writeUInt32LE(c.peers.length,p)
    const remote=spatial&&(c.sector==null||c.outer)&&distant(c.pos)
    for(const peer of c.peers){
      // A world coordinate in float can lose several metres. Bit 30
      // preserves close pilot offsets throughout the local system.
      // At Nadir the existing distant observer owns bit 29.
      const close=spatial&&!remote&&Math.hypot(peer.pos[0]-c.pos[0],peer.pos[1]-c.pos[1],peer.pos[2]-c.pos[2])<.067
      const pos=close||remote?peer.pos.map((v,k)=>v-c.pos[k]):peer.pos
      // Bit 28 reuses the already-local upright frame as phase, speed,
      // and bearing for a supported pedestrian. Ordinary ship payloads
      // and distant observer offsets remain byte-compatible.
      const walk=close&&peer.onDeck
      for(const x of [...pos,...peer.forward,...(walk||peer.up)])p=b.writeFloatLE(x,p)
      // A large signed vehicle tag leaves only 64 phases in the high
      // car. Carry its rounding residual above the 16-bit pilot number.
      // Older workers can still recover the full tag and original pose.
      let flag=remote?0x20000000:close?(walk?0x50000000:0x40000000):0
      if(walk&&walk[0]<-1&&walk[0]>-65549&&(peer.id>>>16)===0){
        const error=Math.round((Math.fround(walk[0])-walk[0])*131072)
        if(error)flag|=0x08000000|((1024+error)<<16)
      }
      p=b.writeUInt32LE((peer.id|flag)>>>0,p)
    }
    if(spatial){
      if(c.cars)putCars(b,i*cameraBytes,c.peers.length,c.cars)
      if(c.dayStamp&&c.peers.length>=16)throw Error('Daylight slot collides with real peer')
      if(c.peers.length<16){
        const q=i*cameraBytes+legacySize-40
        const shutter=c.shutter?.length===3&&c.shutter.every(Number.isFinite)
        // The float camera clock can round away an entire frame. Carry
        // its residual in the spare forward axis without changing the
        // motion vector, camera stride or any real pilot's payload.
        const residual=time-Math.fround(time)
        if(shutter||residual){
          if(shutter)for(let k=0;k<3;++k)b.writeFloatLE(c.shutter[k],q+4*k)
          const high=Math.fround(residual)
          b.writeFloatLE(high,q+12)
          b.writeFloatLE(residual-high,q+16)
          b.writeUInt32LE(shutter?0x31544f4d:0x31534d54,q+36)
        }
        if(c.dayStamp)putDaylight(b,q,c.peers.length,c.dayStamp,shutter)
        // The view whose exposure this picture is to have (core.h, metered): in the third place from the end, if no pilot has it (the last but one belongs to the announced next moment). A worker without the field never looks there.
        if(c.meter&&c.peers.length<14){let k=q-80;for(const x of [...c.meter.forward,...c.meter.right,c.meter.tanHalf,c.meter.w,c.meter.h])k=b.writeFloatLE(x,k);b.writeUInt32LE(0x3152544d,k)}
      }
      p=i*cameraBytes+legacySize
      if(remote){
        p=b.writeInt32LE(-2,p)
        for(const x of offset(c.pos))p=b.writeDoubleLE(x,p)
        continue
      }
      b.writeInt32LE(-1,p)
      let precise=false
      for(const planet of bodies){
        if(!here(c,planet.id))continue
        const [x,y,z]=c.pos.map((v,k)=>v-planet.pos[k])
        const shell=planet.kind==='station'?.12:planet.radius+1.7
        if(x*x+y*y+z*z>=shell*shell)continue
        p=b.writeInt32LE(planet.id,p)
        p=b.writeDoubleLE(x,p)
        p=b.writeDoubleLE(y,p)
        b.writeDoubleLE(z,p)
        precise=true
        break
      }
      // Never replace a nearby ground or cloud position with a ring view.
      if(!precise){
        const local=here(c,1)&&ringLocal(time===c.t?c:{pos:c.pos,t:time})
        if(local){
          p=b.writeInt32LE(1,p)
          for(const x of local)p=b.writeDoubleLE(x,p)
        }else{
          // Planet-free space still needs metre precision near the orbital guideway.
          if(c.sector!=null)b.writeInt32LE(-16-c.sector,p)
          p+=4
          for(const x of c.pos)p=b.writeDoubleLE(x,p)
        }
      }
    }
  }
  return b
}
let request=0,warmIceAt=0,warmTrackAt=0
function assign(node,cams,tiles,views,cfg,direct=null){
  if(!canDraw(node,cfg)){
    parkRefused++
    return Promise.reject(Error('Parked worker cannot receive a camera job'))
  }
  if(node.sock.destroyed)return Promise.reject(Error('Worker disconnected'))
  if(cams.length!==views.length*(node.spatial?spatialSize:legacySize))cams=cameras(views,!!node.spatial)
  if(localUpdates()){
    let mask=0
    for(const v of views)mask|=demand(v)
    // Warm the spare workers as well. A new observer or a straggler
    // rescue can move the next cut to any ready renderer.
    if(mask){
      const now=ms()
      if((mask&5)&&now>=warmIceAt){
        warmIceAt=now+310
        for(const n of everyone(nodes))followIce(n,true)
      }
      if((mask&10)&&now>=warmTrackAt){
        warmTrackAt=now+310
        for(const n of everyone(nodes))followTrack(n,true)
      }
      if(mask&1)followIce(node)
      if(mask&2)followTrack(node)
    }
  }
  const batch=request=(request+1)>>>0
  const extra=tiles.reduce((v,t)=>v+(t.segments?.length||0),0)
  if(extra&&(!node.mosaic||!cfg.regionRequest||!direct))throw Error('Unsupported atlas')
  const buf=Buffer.allocUnsafe(24+cams.length+(direct?36:12)*tiles.length+12*extra)
  let p=0
  const detached=!!(direct&&direct.some(d=>d.emit))
  if(detached&&(!node.egress||!cfg.regionRequest))throw Error('Worker port unavailable')
  const mode=direct&&!detached?replyMode(node,cfg):0
  const meter=!!(node.meter&&cfg.cpuSupply)
  const stamped=!!(node.phaseCapable&&cfg.phaseReport===true&&direct&&cfg.regionRequest)
  const flags=cfg.grain|(meter?0x8000:0)|(stamped?phaseFlag:0)|((cfg.policy||0)<<16)|(mode<<28)
  for(const i of [magic,batch,views.length,tiles.length,direct?(cfg.regionRequest?103:101):cfg.quality,flags])p=buf.writeUInt32LE(i,p)
  p+=cams.copy(buf,p)
  const players=[]
  for(const tile of tiles){
    const crop=cfg.regionRequest&&direct&&tile.w&&tile.w!==1920
    if(crop&&(!node.windows||!Number.isInteger(tile.w)||tile.w%16||tile.w<32||
        !Number.isInteger(tile.x)||tile.x<0||tile.x%16||tile.w>1920||tile.x+tile.w>(views[tile.view]?.w||1920)))
      throw Error('Unsupported render window')
    const n=tile.segments?.length||0
    if(n&&(n<2||n>8||tile.x||tile.y||tile.segments.reduce((s,t)=>s+t[2],0)!==tile.h))
      throw Error('Invalid atlas')
    let order=tile.view+256*n
    if(tile.trim){
      const {l,r}=tile.trim
      if(!node.flex||!crop||n||![l,r].every(x=>Number.isSafeInteger(x)&&x>=0&&x%16===0)||
         l+r+32>tile.w||!tile.visible||tile.x+l>tile.visible.x||tile.x+tile.w-r<tile.visible.x+tile.visible.w)
        throw Error('Invalid adaptive columns')
      order+=0x80000000+l*16+r*4096
    }
    for(const v of [order,tile.y+(crop?tile.x*4096:0),tile.h+(crop?tile.w*4096:0)])p=buf.writeUInt32LE(v,p)
    const {me:id,name}=views[tile.view]
    let entry=players.find(p=>p.id===id)
    if(!entry)players.push(entry={id,name,rows:0,strips:[]})
    const visible=tile.visible||{...(crop?{x:tile.x,w:tile.w}:{}),y:tile.y,h:tile.h}
    for(const part of tile.areas||[visible]){
      entry.strips.push({...part,rescuedFrom:tile.rescuedFrom})
      entry.rows+=part.h*(part.w?part.w/1920:1)
    }
  }
  if(direct)for(const d of direct){
    const audit=node.boundary&&d.boundary?2:0
    for(const v of [d.stream,d.crf,d.kbps,d.threads,d.preset,+d.reset+audit])p=buf.writeUInt32LE(v,p)
  }
  if(extra)for(const t of tiles)for(const part of t.segments||[]){
    if(part.length!==3||!part.every(Number.isSafeInteger)||part[0]<0||part[0]%16||part[0]+t.w>1920||
        part[1]<0||part[2]<32||(part[1]|part[2])&1||part[1]+part[2]>1080)throw Error('Invalid atlas geometry')
    for(const v of part)p=buf.writeUInt32LE(v,p)
  }
  if(p!==buf.length)throw Error('Wrong command size')
  const suffix=detached?preambles(direct,players,!!cfg.replies):null
  if(suffix)buf.writeUInt32LE((buf.readUInt32LE(20)|0x08000000)>>>0,20)
  const packet=suffix?Buffer.concat([buf,suffix]):buf
  let frameProof
  if(direct&&cfg.regionRequest&&acceptsProof(node)&&cfg.coarse!==true){
    if(detached||views.length!==1||tiles.length!==1||cfg.replies)return Promise.reject(frameMoved())
    frameProof=prepareRegion(node,views[0],packet,tiles[0].rescuedFrom!=null)
    if(frameProof===null)return Promise.reject(frameMoved())
  }
  if(direct&&tiles.length===1&&cfg.coarse!==true&&stripHeld(node,views[tiles[0].view],tiles[0]))return Promise.reject(Error('Spot held back'))
  const drawsAll=!direct||tiles.length!==1||cfg.coarse===true;if(drawsAll&&wholeHeld(node,views,tiles))return Promise.reject(Error('Spot held back'))
  return new Promise((resolve,reject)=>{
    const city=direct?.length===1&&direct[0].city
    const job={tiles,owners:tiles.map(t=>views[t.view].me),players,replyMode:mode,meter,stamped,pendingAtSend:node.jobs.size,
      replyGate:direct?gatedReply(node,cfg):null,unqueued:!node.jobs.size,start:ms(),resolve,reject,width:views[0].w,direct,replies:cfg.replies,pending:tiles.length}
    if(cfg.patientJobs===true)job.patient=true
    if(cfg.coarse===true)job.coarse=true
    if(drawsAll)job.guard_=views
    if(job.patient||city||cfg.cityCommands||node.cityPending){
      if(city)job.city=city
      started(node,job)
    }else job.deadline=setTimeout(()=>{job.cityWitness?.('timeout');node.sock.destroy()},3000)
    if(cityTrace(cfg))traceCityJob(node,batch,job,cams,buf.readUInt32LE(16),cfg.policy||0,cfg.grain)
    if(frameProof)job.frameStamp=frameProof.stamp
    if(!job.coarse)ordered(nodes,node,batch,job,packet,cfg,views)
    if(fillMissed(batch,node)){clearTimeout(job.deadline);if(job.city)finished(node,job);reject(Error('Spot held back'));return}
    // Single ordinary owner only. ordered() has already copied the
    // unmodified command for helpers. Ask for the existing v3 trailer.
    if(direct&&cfg.regionRequest&&tiles.length===1&&!detached&&!mode&&!cfg.replies&&!job.coarse){
      if(node.phaseCapable&&!job.stamped){
        packet.writeUInt32LE((packet.readUInt32LE(20)|phaseFlag)>>>0,20)
        job.stamped=true
      }
      job.pass62=ms()
    }
    node.jobs.set(batch,job)
    if(cfg.parkFirst===true)parkIssued[node.id]=(parkIssued[node.id]??0)+1
    // ordered keeps the unchanged 796-byte camera. Only the wire carries the stamp.
    if(direct&&cfg.regionRequest)encoderOrder(node,views,tiles,direct)
    const wire=frameProof?.wire??packet
    if(frameProof&&job.stamped)wire.writeUInt32LE((wire.readUInt32LE(20)|phaseFlag)>>>0,20)
    if(typeof cfg.testWrite==='function')cfg.testWrite(node,wire)
    else passOrder(node.sock,wire,null,node)
  })
}
// One band of the wide coarse picture (surround.mjs), coded as JPEG by the machine itself. It is no strip: no helpers, no layout and no picture of the load hear of it.
export function coarseDraw(node,v,tile,cfg){return assign(node,cameras([v],!!node.spatial),[tile],[v],{...cfg,regionRequest:false,patientJobs:true,coarse:true}).then(stat=>({ms:stat.ms,data:tile.data}))}
export async function renderDirect(node,views,settings,cfg){
  if(!node.native||views.length>4||views.length!==settings.length)throw Error('Incompatible video assignment')
  const tiles=views.map((v,view)=>({worker:node.id,view,y:0,h:v.h}))
  const options={...cfg,grain:Math.max(2,cfg.grain&~1),policy:2}
  const stat=await assign(node,cameras(views),tiles,views,options,settings)
  return {stat,tiles}
}

export async function renderRegions(node,views,tiles,settings,cfg){
  if(!node.regions||tiles.length>4||!tiles.length||tiles.length!==settings.length)throw Error('Invalid regional job')
  const options={...cfg,grain:Math.max(2,cfg.grain&~1),policy:2,regionRequest:true}
  const stat=await assign(node,cameras(views,true),tiles,views,options,settings)
  return {stat,tiles}
}
// One worker command, separate completion times and per-cut rescue leases.
// The outer job remains visible to backpressure until its final tile exits.
export function renderEarly(node,views,tiles,settings,cfg){
  if(!node.early||!node.regions||tiles.length<2||tiles.length>4||
      views.length!==tiles.length||tiles.length!==settings.length)throw Error('Invalid early batch')
  const replies=[]
  const promises=tiles.map(()=>new Promise((resolve,reject)=>replies.push({resolve,reject,sent:false})))
  const options={...cfg,grain:Math.max(2,cfg.grain&~1),policy:5,regionRequest:true,replies}
  try{
    assign(node,cameras(views,true),tiles,views,options,settings).catch(err=>{
      for(const r of replies)if(!r.sent)r.reject(err)
    })
  }catch(err){
    for(const r of replies)r.reject(err)
  }
  return promises
}
export const resilience={hedges:0,replaced:0,late:0,reconnects:0}
function isolate(node){
  node.penalty=Math.min(6,(node.penalty||0)+1)
  node.skipUntil=ms()+Math.min(8000,200*(1<<node.penalty))
}
function eligible(workers,cfg){
  if(!cfg.hedge||workers.length<2)return workers
  const now=ms()
  const live=workers.filter(n=>!n.sock.destroyed&&n.jobs.size<=cfg.depth)
  const ready=live.filter(n=>!(n.skipUntil>now))
  // Avoid a cascade of exclusions when every node is busy. Never add a
  // still-hung worker to fill the floor.
  const floor=Math.min(live.length,cfg.minWorkers||1)
  if(ready.length<floor){
    const recovered=live.filter(n=>n.skipUntil>now&&n.jobs.size===0).sort((a,b)=>a.skipUntil-b.skipUntil)
    ready.push(...recovered.slice(0,floor-ready.length))
  }
  if(ready.length)return ready
  const first=workers.slice().sort((a,b)=>a.jobs.size-b.jobs.size)[0]
  return [first]
}
// A speculative request carries exactly the same camera and MCU rows.
// Each contender owns a different result buffer. A late reply cannot mutate
// the winning frame, even when it arrives after a newer view was presented.
function raceTile(home,cams,tiles,views,cfg,complete){
  const permitted=servingNodes(nodes)
  return new Promise((resolve,reject)=>{
    const start=ms()
    let timer,finished=false,replicating=false,failed=0
    const run=(node,backup)=>{
      const copy=backup?tiles.map(t=>({...t,worker:node.id,rescuedFrom:home.id})):tiles
      assign(node,cams,copy,views,cfg).then(stat=>{
        if(finished){resilience.late++;return}
        finished=true
        clearTimeout(timer)
        if(backup){isolate(home);resilience.replaced++}
        else if(home.penalty)home.penalty=Math.max(0,home.penalty-1)
        complete.push(node)
        if(complete.length===complete.quorum)for(const ready of complete.alert)ready()
        resolve({stat,tiles:copy})
      },err=>{
        if(finished)return
        failed++
        if(failed===2){clearTimeout(timer);reject(err)}
        else if(!replicating){clearTimeout(timer);duplicate(true,err)}
      })
    }
    const duplicate=(urgent,err)=>{
      if(finished||replicating)return
      // An earlier answer can predate a new solver or weather commit.
      // Emergency copies have the same prerequisites as the first draw.
      const usable=n=>n!==home&&permitted.get(n.id)===n&&canDraw(n,cfg)&&!n.sock.destroyed&&!n.syncing&&(!cfg.mechanics||n.kestrel)&&
        (!cfg.ice||n.ice)&&(!cfg.mask?.length||cfg.mask.includes(n.id))
      let candidates=complete.filter(usable)
      if(!candidates.length&&urgent)candidates=[...permitted.values()].filter(usable)
      if(!candidates.length){
        if(urgent)return reject(err)
        if(ms()-start<250)timer=setTimeout(duplicate,2)
        return
      }
      const cost=n=>n.jobs.size*6+Math.min(12,n.delay||0)+6/n.cores
      const second=candidates.reduce((a,b)=>cost(a)<=cost(b)?a:b)
      replicating=true
      resilience.hedges++
      run(second,true)
    }
    run(home,false)
    if(cfg.grace>0)complete.alert.push(()=>{
      if(finished||replicating)return
      const after=Math.max(0,Math.min(cfg.grace,start+delay-ms()))
      clearTimeout(timer)
      timer=setTimeout(duplicate,after)
    })
    const delay=Math.max(cfg.hedge,Math.min(60,cfg.hedge*(.8+.2*views.length)))
    timer=setTimeout(duplicate,delay)
  })
}
function combine(stats){
  const result=new Map()
  for(const s of stats){
    const r=result.get(s.id)
    if(!r){result.set(s.id,s);continue}
    r.ms=rounded(r.ms+s.ms)
    r.rtt=rounded(r.rtt+s.rtt)
    r.load=s.load
    r.mp=s.mp
    for(const a of s.players){
      const b=r.players.find(p=>p.id===a.id)
      if(b){b.rows+=a.rows;b.strips.push(...a.strips)}
      else r.players.push(a)
    }
  }
  return [...result.values()].sort((a,b)=>a.id-b.id)
}
export async function renderBatch(batch,views,workers,cfg){
  const active=eligible(cfg.parkFirst===true?workers.filter(n=>canDraw(n,cfg)):workers,cfg)
  if(!active.length)throw Error('No eligible drawing worker')
  const {slots,groups}=partition(views,active,cfg)
  const cams=cameras(views)
  const complete=[]
  complete.alert=[]
  complete.quorum=Math.max(1,slots.filter(s=>s.length).length-1)
  if(slots.some(l=>l.length&&wholeBarred(views,l))){sharing.poly.guard.heldWhole++;await new Promise(f=>setTimeout(f,250));throw Error('Spot held back')}      // guard.mjs: all or none, and not again at once
  const results=await Promise.all(active.map(async(n,k)=>{
    if(!slots[k].length)return null
    if(cfg.hedge&&active.length>1)return raceTile(n,cams,slots[k],views,cfg,complete)
    return {stat:await assign(n,cams,slots[k],views,cfg),tiles:slots[k]}
  }))
  const useful=results.filter(Boolean)
  const stats=combine(useful.map(r=>r.stat))
  const rescued=stats.length!==useful.length||useful.some(x=>x.tiles[0].rescuedFrom)
  if(rescued){
    for(const g of groups)g.length=0
    for(const r of useful)for(const t of r.tiles)groups[t.view].push(t)
    for(const g of groups)g.sort((a,b)=>a.y-b.y)
  }
  if(cfg.history)learn(cfg.history,groups,views,stats)
  return {workers:stats,groups}
}
