// The drawing VMs. Each has a connection on which it hears of the world, in order. Its pieces it gets from the dealer (deal.mjs).
import {createRequire as requireSocket} from 'node:module'
let kernelMinimum=null
try { kernelMinimum=requireSocket(import.meta.url)('./resend.node').again }
catch { console.error('Per-connection resend timing unavailable') }
function setLocalTiming(sock,id){
  if(!kernelMinimum)return
  const minUs=45000
  const fd=[sock._parent?._handle?.fd,sock._handle?.fd].find(v=>Number.isInteger(v)&&v>=0)
  if(fd===undefined)return
  const value=kernelMinimum(fd,minUs)
  if(value!==minUs)console.error('Default resend timing retained for worker',id)
}
import {putCars,seated} from './cars.mjs'
import {prime} from './climate.mjs'
import {primeTrack,followTrack} from './kestrel.mjs'
import {primeSolver} from './solverbus.mjs'
import {localUpdates,demand} from './interest.mjs'
import {primeIce,followIce} from './ice.mjs'
import {worldSecond} from './clock.mjs'
import {putDaylight} from './daylight.mjs'
import tls from 'node:tls'
import {helpers,serve,known,everyone} from './helpers.mjs'
import {readFileSync as file} from 'node:fs'
import {performance} from 'node:perf_hooks'
import {here} from './interplanetary.mjs'
import {identity} from './retirement.mjs'
import {distant,offset} from './horizon.mjs'
import {bodies,ringLocal} from './flight.mjs'

const magic=0x31524850,dealer=0x4c414544,spatialSize=736,legacySize=708
export const nodes=new Map()
export const gone={count:0} // drawing VMs whose connection ended since the start
// config.json, parkFirst: number 1 shares its machine with the gateway and only tells which states of the world are there.
export const canDraw=(node,cfg)=>!(cfg.parkFirst===true&&node.id===1)
// Where a VM gets its pieces: a port of this machine, and the number it goes by.
export function sendToDealer(node,port){
  if(node.dealt)return
  node.dealt=true
  const b=Buffer.alloc(24)
  for(const [i,v] of [magic,port,0,0,dealer,node.id].entries())b.writeUInt32LE(v,4*i)
  node.sock.write(b)
}
function accept(sock){
  const who=known(sock,this,/^node-\d+$/)
  if(!who)return sock.destroy()
  const id=who.id,all=who.helper?helpers:nodes
  sock.setNoDelay(true)
  setLocalTiming(sock,id)
  sock.setKeepAlive(true,3000)
  const hello=Buffer.alloc(8)
  let used=0,node=null
  sock.on('data',part=>{
    try{
      if(node||used+part.length>8)throw Error('A drawing VM has nothing else to say here')
      used+=part.copy(hello,used)
      if(used<8)return
      const cores=hello.readUInt32LE(4)
      if(hello.readUInt32LE()!==(identity||magic)||cores>64||!cores)throw Error('Invalid worker handshake')
      all.get(id)?.sock.destroy()
      node={id,cores,sock}
      prime(node)
      primeTrack(node)
      primeIce(node)
      primeSolver(node)
      all.set(id,node)
      console.log('Online',id,cores)
    }catch(e){console.error(e.message); sock.destroy()}
  })
  sock.on('error',()=>sock.destroy())
  sock.on('close',()=>{
    if(!node)return
    if(all.get(id)===node)all.delete(id)
    if(node.dealt)gone.count++
    console.log('Offline',id)
  })
}
export function listen(port=9443){
  return serve(tls,{
    key:file('keys/gateway.key'),cert:file('keys/gateway.crt'),ca:file('keys/ca.crt'),
    requestCert:true,rejectUnauthorized:true,minVersion:'TLSv1.3',handshakeTimeout:5000
  },accept).listen(port,'::')
}
// Stones and ice near this view must be on their way to every VM before it is drawn.
let warmIceAt=0,warmTrackAt=0
export function follow(view){
  if(!localUpdates())return
  const mask=demand(view),now=performance.now()
  if((mask&5)&&(now>=warmIceAt||mask&1)){warmIceAt=now+310;for(const n of everyone(nodes))followIce(n,!(mask&1))}
  if((mask&10)&&(now>=warmTrackAt||mask&2)){warmTrackAt=now+310;for(const n of everyone(nodes))followTrack(n,!(mask&2))}
}
export function cameras(views){
  const cameraBytes=spatialSize
  const b=Buffer.alloc(cameraBytes*views.length)
  for(const [i,view] of views.entries()){
    const c=seated(view)
    let p=i*cameraBytes
    for(const x of [c.w,c.h])p=b.writeUInt32LE(x,p)
    const time=worldSecond(c.t)
    for(const x of [time,c.tanHalf,...c.pos,...c.forward,...c.right,...c.up])p=b.writeFloatLE(x,p)
    p=b.writeUInt32LE(c.peers.length,p)
    const remote=(c.sector==null||c.outer)&&distant(c.pos)
    for(const peer of c.peers){
      // A world coordinate in float can lose several metres. Bit 30
      // preserves close pilot offsets throughout the local system.
      // At Nadir the existing distant observer owns bit 29.
      const close=!remote&&Math.hypot(peer.pos[0]-c.pos[0],peer.pos[1]-c.pos[1],peer.pos[2]-c.pos[2])<.067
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
    {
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
