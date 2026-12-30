import {activateOn} from './bank-frame-state.mjs'
import {participating,fieldVoters} from './bank-render-routing.mjs'
// Field activation is separate from bulk delivery. The receiver on each
// VM announces immutable files over a tiny authenticated control stream.
import tls from 'node:tls'
import {helpers,serve,known,find} from './helpers.mjs'
import {readFileSync as file} from 'node:fs'
import {readFile} from 'node:fs/promises'
import {performance} from 'node:perf_hooks'
import {crc32} from 'node:zlib'
import {worldSecond} from './clock.mjs'
import {chooseEpoch,resident} from './epochs.mjs'
import {meter,question,reply} from './transit.mjs'
const now=()=>performance.now()
const expected=[2782080,7373824]
const gusted=expected[0]+3*161*80*4
const frozen=gusted+2*321*160*4
const swells=frozen+321*160*4
const molten=swells+2*321*160*4
const boreal=molten+3*2049*6*4
const maritime=boreal+4+12*161*80*4
const extended=expected[1]+2049*1024*4
const radiant=extended+32*(17*4+24**3+12**3+6**3+96*8)
const transported=radiant+4+3*513*256*4
export const curtainOffset=transported/4
const precipitating=transported+193*40*6*4
const circulating=precipitating+3*513*256*4
const accepted=[new Map(),new Map()]
const clients=new Map()
let nodes,images,metrics,announce
function has(n,pic){
  if(!pic)return true
  const ack=accepted[pic.channel].get(n.id)?.get(pic.id)
  return ack&&ack.size===pic.size&&ack.crc===pic.crc
}
// A file receipt is not a render receipt. Each reply names both installed fields
// after one ACL4 commit. On reconnect the worker may retain an earlier image
// until its first command for that channel, so ignore only that as yet unsent side.
export function fieldReply(n,b){
  if(b.readUInt32LE(4)!==0||b.readUInt32LE(8)!==0x40fffffd)return false
  const p=n.fieldProof,next=p?.queue[0]
  if(!next||b.length!==32||b.readUInt32LE(12)!==0x344c4341)throw Error('Unexpected weather confirmation')
  for(let i=0;i<2;i++){
    const a=next.channel===i?next:p.seen[i]
    if(a&&(b.readUInt32LE(16+8*i)!==a.id||b.readUInt32LE(20+8*i)*4!==a.size))
      throw Error('Rendered weather differs from field')
  }
  p.queue.shift()
  p.seen[next.channel]=next
  if(!p.queue.length)p.ready=p.seen.every((a,i)=>a&&a.id===n.activeFields[i])
  return true
}
function activate(n,pic,reset){
  const payload=Buffer.alloc(12)
  payload.writeFloatLE(worldSecond(pic.start),0)
  payload.writeFloatLE(pic.duration,4)
  payload.writeFloatLE(reset?1:0,8)
  const p=n.fieldProof
  if(p.queue.length>=32){n.sock.destroy();return}
  p.queue.push({id:pic.id,channel:pic.channel,size:pic.size,at:now()})
  // ACL4. 106 with 12 bytes and grain 1 is also a three-area DROP.
  activateOn(n.sock,Buffer.concat([announce(pic.id,12,0x344c4341,pic.channel),payload]))
  n.activeFields[pic.channel]=pic.id
}
export function localPrime(n){
  n.fieldProof={ready:false,seen:[null,null],queue:[]}
  n.activeFields=[0,0]
  n.syncing=images.some(Boolean)
  refresh(n)
}
function refresh(n){
  if(!n.activeFields||n.sock.destroyed)return
  // Cold start must never briefly substitute the isolated procedural
  // test model for an active multiplayer weather system.
  n.syncing=images.some(pic=>!pic)
  for(const pic of images)if(pic){
    if(n.activeFields[pic.channel]===pic.id)continue
    if(!has(n,pic)||!resident(n,pic.previous,has)){
      n.syncing=true
      continue
    }
    const before=pic.previous
    const reset=!before||n.activeFields[pic.channel]!==before.id
    if(reset&&before)activate(n,before,true)
    activate(n,pic,reset&&!before)
  }
}
function listener(sock){
  const who=known(sock,this,/^node-[1-9]\d*$/)
  if(!who)return sock.destroy()
  const id=who.id
  clients.get(id)?.destroy()
  clients.set(id,sock)
  sock.setNoDelay(true)
  const path=meter()
  function sense(){
    const n=find(nodes,id)
    if(n)n.path=path
    const packet=question(path,now())
    if(packet&&!sock.destroyed){
      // Spare words on the existing RTT echo. Legacy receivers echo these
      // bytes unchanged. No weather or video payload waits for a probe.
      for(let i=0;i<2;i++)packet.writeUInt32LE(images[i]?.step||0,8+4*i)
      sock.write(packet)
    }
  }
  const samples=setInterval(sense,110)
  sense()
  sock.once('close',()=>clearInterval(samples))
  sock.setTimeout(31000,()=>sock.destroy())
  sock.on('error',()=>sock.destroy())
  sock.on('close',()=>{if(clients.get(id)===sock)clients.delete(id)})
  let used=0
  const h=Buffer.alloc(48)
  sock.on('data',data=>{
    let at=0
    while(at<data.length){
      const size=Math.min(data.length-at,48-used)
      data.copy(h,used,at,at+size)
      used+=size
      at+=size
      if(used<48)continue
      used=0
      if(reply(path,h,now()))continue
      const channel=h.readUInt32LE(4),version=h.readUInt32LE(8),period=h.readUInt32LE(28)
      const length=h.readUInt32LE(12)
      if(h.readUInt32LE()!==0x34564c43||channel>1||
         !(length===expected[channel]||channel===0&&(length===gusted||length===frozen||length===swells||length===molten||length===boreal||length===maritime)||channel===1&&(length===extended||length===radiant||length===transported||length===precipitating||length===circulating))||
         period<1000||period>60000||!version)return sock.destroy()
      let map=accepted[channel].get(id)
      path.fieldAt=now()
      if(!map)accepted[channel].set(id,map=new Map())
      const prior=map.get(version)
      map.set(version,{channel,id:version,size:length,received:prior?.received||now(),interval:period,
        step:h.readUInt32LE(16),dt:h.readUInt32LE(24),ms:Math.round(h.readUInt32LE(20)*.001),
        sent:h.readUInt32LE(32),crc:h.readUInt32LE(40),took:h.readUInt32LE(44)})
      while(map.size>7)map.delete(map.keys().next().value)
      if(find(nodes,id)?.syncing)refresh(find(nodes,id))
    }
  })
}
const pending=[false,false]
async function advance(i){
  if(pending[i])return
  const list=[...fieldVoters(nodes).values()].filter(n=>n.cached&&!n.sock.destroyed)
  const status=metrics[i],last=images[i]
  status.online=Boolean(clients.has(1)&&(!last||now()-status.at<26000))
  if(!list.length||!accepted[i].has(1))return
  if(last&&now()*.001<last.start+last.duration)return
  const choices=[...accepted[i].get(1).values()].reverse()
  const selection=chooseEpoch(list,choices,last,now(),has)
  if(!selection)return
  const pic=selection.image
  // Machines from 30 up as well: whoever follows the present state goes on drawing with it until all of them hold the new one, so nobody leaves the pool for a moment.
  // One that is out, still joining or was left behind here does not follow it and holds nobody up; one that is lost right now does so once, for the rest of the time limit.
  const following=[...helpers.values()].filter(h=>participating(h)&&!h.sock.destroyed&&last&&h.activeFields?.[i]===last.id)
  const behind=following.filter(h=>!has(h,pic)).length
  if(behind&&now()-pic.received<.66*pic.interval)return
  pending[i]=true
  try{
    const body=await readFile('aircache/air-'+i+'-'+pic.id+'.bin')
    if(body.length!==pic.size||crc32(body)!==pic.crc)throw Error('Local field mismatch')
    const stamp=now()
    const start=stamp*.001+.012,duration=.000955*pic.interval
    const previous=selection.mode==='rebase'?{...selection.previous,start:start-duration,duration}:selection.previous
    const cur={...pic,body,previous,start,duration,at:stamp}
    if(last)last.previous=null
    images[i]=cur
    let count=0,took=0,sent=0
    for(const node of nodes.values()){
      refresh(node)
      const ack=accepted[i].get(node.id)?.get(pic.id)
      if(node.activeFields?.[i]===pic.id&&ack){++count;took=Math.max(took,ack.took);sent+=ack.sent}
    }
    for(const h of helpers.values())refresh(h)
    Object.assign(status,{epoch:pic.id,step:pic.step,seconds:pic.step*pic.dt,ms:pic.ms,at:stamp,
      updates:(status.updates||0)+1,bytes:status.bytes+body.length,transfer:took,wire:sent,receivers:count,
      recovery:selection.mode,rebases:(status.rebases||0)+Number(selection.mode==='rebase'),
      resets:(status.resets||0)+Number(selection.mode==='reset'),
      transport:'direct',tracers:pic.size>=extended?2048*1024:0,
      windSites:i===0&&pic.size>=gusted?3*160*80:0,
      iceSites:i===0&&pic.size>=frozen?320*160:0,
      swellSites:i===0&&pic.size>=swells?320*160:0,
      magmaSites:i===0&&pic.size>=molten?320*160:0,
      ovalSites:i===0&&pic.size>=boreal?2048*6:0,
      hydrometeors:i===0&&pic.size>=maritime?160*80*18:0,
      weatherTick:i===0&&pic.size>=maritime?body.readUInt32LE(boreal):0,
      lightSites:pic.size>=radiant?32:0,
      cloudSites:pic.size>=precipitating?1843456:0,
      gyreSites:pic.size===circulating?512*256:0,
      parcels:pic.size>=transported?512*256*2:0,
      parcelTick:pic.size>=transported?body.readUInt32LE(radiant):0,
      waited:Math.round(stamp-pic.received),following:following.length,behind,left:(status.left||0)+behind,
      skipped:(status.skipped||0)+(last?Math.max(0,Math.floor((pic.step-last.step)/8)-1):0)})
  }catch(e){console.warn('Field delivery',e.message)}
  finally{pending[i]=false}
}
export function startDirect(pool,pictures,sensors,port,header){
  nodes=pool;images=pictures;metrics=sensors;announce=header
  const service=serve(tls,{
    key:file('keys/gateway.key'),cert:file('keys/gateway.crt'),ca:file('keys/ca.crt'),
    requestCert:true,rejectUnauthorized:true,minVersion:'TLSv1.3',handshakeTimeout:4200
  },listener)
  const timer=setInterval(()=>{advance(0);advance(1)},80)
  service.on('close',()=>clearInterval(timer))
  return service.listen(port,'::')
}
