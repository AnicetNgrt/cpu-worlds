// PFS1. Call observe() on each outgoing activation in order, even while
// priming. One journal per physical drawing connection. Capture once before
// ordering a picture. Preserve that stamp for every helper and retry.
import {crc32} from 'node:zlib'

const magic=0x31524850,version=0x31534650,required=0x3b,flag=0x2000
const base=776,size=184,refusal=0x40fffffc
const kindField=0x344c4341,kindModel=0x31564c53
const journal=new WeakMap()
const u=(b,i)=>b.readUInt32LE(i)
const fail=description=>{throw new RangeError(description)}

function record(socket){
  let j=journal.get(socket)
  if(!j){
    j={fields:[null,null],models:[[],[],[]]}
    journal.set(socket,j)
  }
  return j
}

// Observe the serialized commands exactly as sent, including the two
// commits of a rebase. No assumption about consecutive sequence numbers.
export function observe(socket,b){
  if(!Buffer.isBuffer(b)||b.length<24||u(b,0)!==magic||u(b,8))return false
  const kind=u(b,16),n=u(b,12),id=u(b,4),c=u(b,20)
  if(kind===kindField){
    if(n!==12||b.length!==36||c>1||!id)fail('field activation')
    const fields=record(socket).fields
    const f=Buffer.alloc(16)
    f.writeUInt32LE(id)
    f.writeUInt32LE(b.readFloatLE(32)>0?0:fields[c]?.readUInt32LE(0)??0,4)
    b.copy(f,8,24,32)
    fields[c]=f
    return true
  }
  if(kind!==kindModel||c<3||c>5)return false
  if(n!==24||b.length!==48||!id||!u(b,24)||u(b,40)>1||!Number.isFinite(b.readDoubleLE(32)))
    fail('model activation')
  const m=record(socket).models[c-3]
  if(u(b,40))m.length=0
  const item=Buffer.alloc(20)
  item.writeUInt32LE(u(b,24))
  item.writeUInt32LE(id,4)
  item.writeUInt32LE(u(b,44),8)
  b.copy(item,12,32,40)
  const t=item.readDoubleLE(12),last=m[0]?.readDoubleLE(12)
  if(c===5){
    if(t===last&&u(m[0],4)===id)return true
    m.unshift(item)
    if(m.length>6)m.pop()
  }else if(t<last)m[1]=item
  else if(t===last)m[0]=item
  else{
    m.unshift(item)
    if(m.length>2)m.pop()
  }
  return true
}

function camera(packet){
  if(!Buffer.isBuffer(packet)||packet.length<base||u(packet,0)!==magic||
     u(packet,8)!==1||u(packet,12)!==1||![103,104,105].includes(u(packet,16))||
     (u(packet,20)&(flag|0x08000000)))fail('single local region required')
  return packet.subarray(24,760)
}

function time(c){
  let t=c.readFloatLE(8)
  if(u(c,64)<16&&(u(c,704)===0x31544f4d||u(c,704)===0x31534d54))
    t+=c.readFloatLE(680)+c.readFloatLE(684)
  if(!Number.isFinite(t))fail('camera clock')
  return t
}

function cable(samples,t){
  const i=samples.findIndex(b=>b.readDoubleLE(12)<=t)
  if(i<0)return [samples.at(-1),samples.at(-1)]
  return [samples[Math.max(0,i-1)],samples[i]]
}

// The caller limits this format to an explicit list of exact program marks.
// Return null while priming. Never derive the first stamp from a retry.
export function capture(socket,print,packet){
  const c=camera(packet)
  if(typeof print!=='string'||!/^[a-f0-9]{32}$/.test(print))fail('renderer fingerprint')
  const j=journal.get(socket)
  if(!j||!j.fields.every(Boolean)||!j.models.every(m=>m.length))return null
  const out=Buffer.alloc(size)
  out.writeUInt32LE(version)
  out.writeUInt32LE(size,4)
  out.writeUInt32LE(required,8)
  out.writeUInt32LE(crc32(c),12)
  out.write(print,16,16,'hex')
  j.fields.forEach((f,i)=>f.copy(out,32+16*i))
  j.models.forEach((samples,i)=>{
    const [now,before]=i===2?cable(samples,time(c)):samples
    now.copy(out,64+40*i)
    before?.copy(out,84+40*i)
  })
  return out
}

// Compare before assignment and again on the worker after ordered commits.
// The original 776 bytes remain the scheduler's canonical camera packet.
// Pass the result only to the final write, never to the geometry parser.
export function guarded(socket,print,packet,stamp){
  if(!Buffer.isBuffer(stamp)||stamp.length!==size||!capture(socket,print,packet)?.equals(stamp))
    return null
  const result=Buffer.concat([packet.subarray(0,base),stamp,packet.subarray(base)])
  result.writeUInt32LE((u(packet,20)|flag)>>>0,20)
  return result
}

// Consume before share.taken. A refusal completes no image, and must release
// the order through the same recovery path as a lost owner or helper.
export function rejected(packet){
  if(packet.length!==16||u(packet,8)!==refusal)return null
  if(u(packet,0)!==16||u(packet,12)<1||u(packet,12)>8)fail('refusal')
  return {batch:u(packet,4),reason:u(packet,12)}
}
// Bind the feature to the real worker, even when its scheduling alias is shared.
const programs=new Set(['70ae0fc1eed2f13f7d84e9fa4bc7bb71','00a8fdc6cb88fdb3102a0ba09ab0e490','a61e881f5b720ceeadf75501add2bd0b','d61ea5812aa5295da30d1a411a717b46','88768ab0c3d8d9ce1f6c6839b3530b47','3180cb9b5e848d716a3da57a373c5a1e','d9e5d10f3b371b06747821719073c79f','ad63ed405822a6a885967b58ade2ec06','3c0da91bbbd27a9430b1986109c2c6ea','ea543384ec89afe82d3733273ed24cd3','14fa70a746344baebcc6d88b3976eb6e','04b22a7d2f4f51f7e49d8517ec89d4b6','24f57524e8223850381a4d868d292f4f','64e7574ed8e93cc3037d4520f3c3d3d0','e603e651867e4094755fc349eb701045','6938f7eaf74cc3c5b1371205836ef6d8','0de7ad682c159da505300eef091202b2','5ee97170b761043cedd9a2116f47ee0f','4d95e98f8d29456fbfaf3c08ad3edd2c','e287ec248f2ba702350ec1cad72511b4','5dff2ac4ad6a45914e4685ba1839e565'])
export const acceptsProof=n=>programs.has(n?.realPrint??n?.print)
export const frameStats={owners:0,retries:0,helpers:0,pictures:0,missing:0,mismatch:0,declined:0,unpaired:0,invalid:0,refused:0,by:{},reasons:{},nulls:{},restarted:0,resynced:0}
const pictures=new WeakMap(),declines=new WeakMap()
const identity=n=>n.realPrint??n.print
const bump=(map,id)=>map[id]=(map[id]??0)+1
function notReady(n,kind){
  ++frameStats[kind]
  bump(frameStats.nulls,n.id)
  return null
}
export function activateOn(socket,command){
  // Record accepted writes in FIFO order, including ones held for the
  // current strip. The scheduler drains pending commits before each order.
  const ok=socket.write(command)
  try{observe(socket,command)}catch{
    journal.delete(socket)
    ++frameStats.invalid
    // A broken activation invalidates every later stamp on this stream.
    // Reconnect through the normal full-state handshake.
    if(!socket.destroyed)socket.destroy()
  }
  return ok
}
export function frameMoved(){
  const e=Error('No matching state for this picture')
  e.pictureState=true
  return e
}
function match(n,packet,stamp){
  if(!stamp||!acceptsProof(n)||declines.get(stamp)?.has(n.id))return false
  try{return !!capture(n.sock,identity(n),packet)?.equals(stamp)}
  catch{return false}
}
export function fitsProof(n,p){
  const stamp=p?.job?.frameStamp
  return stamp?match(n,p.packet,stamp):!acceptsProof(n)
}
export function canRepeat(n,view){
  const first=pictures.get(view)
  if(!first)return !acceptsProof(n)
  return first.frame===view.frame&&match(n,first.packet,first.stamp)
}
export function prepareRegion(n,view,packet,retry){
  if(!acceptsProof(n))return undefined
  n.sock.flushProof?.()
  try{
    let first=pictures.get(view)
    if(!first||first.frame!==view.frame){
      if(retry)return notReady(n,'unpaired')
      const stamp=capture(n.sock,identity(n),packet)
      if(!stamp)return notReady(n,'missing')
      first={stamp,frame:view.frame,packet:Buffer.from(packet.subarray(0,base))}
      pictures.set(view,first)
      ++frameStats.pictures
    }
    const stamp=first.stamp
    const wire=!declines.get(stamp)?.has(n.id)&&guarded(n.sock,identity(n),packet,stamp)
    if(!wire)return notReady(n,'mismatch')
    ++frameStats.owners
    if(retry)++frameStats.retries
    return {wire,stamp}
  }catch{return notReady(n,'invalid')}
}
export function preparePiece(n,source,packet){
  const stamp=source?.job?.frameStamp
  if(!acceptsProof(n)&&!stamp)return packet
  n.sock.flushProof?.()
  try{
    const wire=stamp&&acceptsProof(n)&&!declines.get(stamp)?.has(n.id)&&guarded(n.sock,identity(n),packet,stamp)
    if(!wire)return notReady(n,'declined')
    ++frameStats.helpers
    return wire
  }catch{return notReady(n,'invalid')}
}
export function countRefusal(n,reason){
  ++frameStats.refused
  bump(frameStats.by[n.id]??={},reason)
  bump(frameStats.reasons,reason)
}
// A duplicate refusal in one picture is a single incident. After a
// successful reply, start the count over. Never reset on a camera,
// packet format or image mismatch. Limit retries on a damaged link.
const stale=new WeakMap(),recovered=new Map()
let lastReset=-Infinity
export function acceptedState(n){
  stale.delete(n.sock)
}
function resync(n,stamp,reason){
  const sock=n.sock
  if(!sock||sock.destroyed||!(reason>=4&&reason<=8))return
  const prior=stale.get(sock)
  if(prior===stamp)return
  stale.set(sock,stamp)
  if(!prior)return
  setImmediate(()=>{
    if(n.sock!==sock||sock.destroyed||stale.get(sock)!==stamp)return
    const now=performance.now()
    if(now-lastReset<2000||now-(recovered.get(n.id)??-Infinity)<60000)return
    lastReset=now
    recovered.set(n.id,now)
    ++frameStats.resynced
    sock.destroy()
  })
}
export function declined(n,stamp,reason){
  if(!stamp)return
  resync(n,stamp,reason)
  let set=declines.get(stamp)
  if(!set)declines.set(stamp,set=new Set())
  set.add(n.id)
}
