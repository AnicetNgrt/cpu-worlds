// Deliver one complete timeline to every worker, off the admission path.
// The 12 messages are spread across the half-second interval. Commit on
// the same ordered connection as cameras, after staging the last piece.
import {readFileSync as file} from 'node:fs'
import {TimelineFeed} from './interest.mjs'
import {performance} from 'node:perf_hooks'
import tls from 'node:tls'
import {everyone} from './helpers.mjs'
import {worldSecond} from './clock.mjs'
export const bytes=196704,parts=12,size=bytes/parts
const mark=0x31425250
const epoch=b=>b.readUInt32LE(8),now=()=>worldSecond(performance.now()*.001)
export function receiver(emit){
  let packet=Buffer.allocUnsafe(bytes),used=0
  return chunk=>{
    for(let i=0;i<chunk.length;){
      const n=Math.min(bytes-used,chunk.length-i)
      chunk.copy(packet,used,i,i+n);used+=n;i+=n
      if(used<bytes)continue
      if(packet.readUInt32LE()!==0x31445242||packet.readUInt32LE(4)!==bytes||
           !epoch(packet)||packet.readUInt32LE(12)!==32768||
           packet.readDoubleLE(24)!==20*epoch(packet)||packet.readFloatLE(36)!==40||
           packet.readDoubleLE(88)!==20||!(packet.readFloatLE(44)>.1&&packet.readFloatLE(44)<4))
        throw Error('Invalid sliding ice snapshot')
      emit(packet)
      packet=Buffer.allocUnsafe(bytes);used=0
    }
  }
}
function header(tick,length,cmd,offset=0){
  const prefix=Buffer.alloc(24)
  prefix.writeUInt32LE(0x31524850)
  prefix.writeUInt32LE(tick,4)
  prefix.writeUInt32LE(length,12)
  prefix.writeUInt32LE(cmd,16)
  prefix.writeUInt32LE(offset,20)
  return prefix
}
const framed=new WeakMap()
function segment(raw,part){
  // Physics publishes immutable buffers. Share cold joins across the fleet.
  let cached=framed.get(raw)
  if(!cached)framed.set(raw,cached=[])
  const off=size*part
  return cached[part]??=Buffer.concat([header(epoch(raw),size,mark,off),raw.subarray(off,off+size)])
}
function commit(raw,time){
  const t=Buffer.alloc(8)
  t.writeDoubleLE(time)
  return Buffer.concat([header(epoch(raw),8,mark+1),t])
}
export class Schedule{
  constructor(write,clock=now,schedule=setTimeout){
    this.write=write;this.clock=clock;this.schedule=schedule
    this.buffer=[];this.pending=[];this.depth=0;this.next=0;this.last=null
    this.issued=0;this.missed=0;this.deferred=0;this.pauses=0
  }
  accept(raw){
    const incoming=epoch(raw)
    if(incoming<=this.next)return
    if(this.next)this.missed+=Math.max(0,incoming-this.next-1)
    this.next=incoming
    const wake=!this.pending.length
    if(this.pending.length>1){
      this.pending.pop();this.deferred++
    }
    this.pending.push(raw)
    if(wake)this.pump()
  }
  pump(){
    const raw=this.pending[0]
    this.write(segment(raw,this.depth++))
    if(this.depth<parts){
      this.schedule(()=>this.pump(),this.pending.length>1?6:20)
      return
    }
    const t=this.clock()
    const prior=this.buffer.at(-1)
    let start=t+1.16
    if(prior){
      const due=prior.start+.5
      if(t>due)this.pauses++
      if(t<due-.05)start=due+Math.min(.018,Math.max(-.012,(start-due)*.04))
    }
    const msg=commit(raw,start)
    this.write(msg,start)
    this.last=t
    this.buffer.push({raw,start,msg})
    this.issued++
    if(this.buffer.length>7)this.buffer.shift()
    this.depth=0
    this.pending.shift()
    if(this.pending.length)this.schedule(()=>this.pump(),5)
  }
  prime(write,after=-Infinity){
    // A joining worker receives the last complete interpolation window,
    // followed by exactly the prefix that the other CPUs have staged.
    for(const entry of this.buffer){
      if(entry.start<=after)continue
      for(let i=0;i<parts;i++)write(segment(entry.raw,i))
      write(entry.msg,entry.start)
    }
    for(let i=0;i<this.depth;i++)write(segment(this.pending[0],i))
  }
  present(t=this.clock()){
    return this.buffer.findLast(s=>s.start<=t)
  }
  report(){
    const t=this.clock(),entry=this.present(t)
    if(!entry)return null
    const {raw}=entry
    return {tick:epoch(raw),received:this.issued,age:Math.round((t-this.last)*1000),
      buffer:Math.round((this.buffer.at(-1).start-t)*1000),missed:this.missed,pauses:this.pauses,
      deferred:this.deferred,particles:32768,seconds:raw.readDoubleLE(24),collisions:Number(raw.readBigUInt64LE(16)),
      thickness:raw.readFloatLE(56),contrast:raw.readFloatLE(68),stability:raw.readFloatLE(60),
      rate:raw.readFloatLE(36),hits:raw.readUInt32LE(80),watts:raw.readFloatLE(64)/20}
  }
}
let sheet
const feed=new TimelineFeed((write,last)=>sheet?.prime(write,last))
export function primeIce(n){if(n.ice)feed.join(n)}
export function followIce(n,warm=false){if(n.ice)warm?feed.warm(n):feed.follow(n)}
export function iceStats(){const r=sheet?.report();return r&&{...r,distribution:feed.stats()}}
export function iceView(res){
  const entry=sheet?.present()
  if(!entry){res.writeHead(503);return res.end()}
  res.setHeader('Content-Type','application/octet-stream')
  res.setHeader('Content-Length',bytes)
  res.setHeader('X-Epoch-Sec',String(now()-entry.start))
  return res.end(entry.raw)
}
export function attachIce(nodes){
  sheet=new Schedule((data,start)=>{for(const n of everyone(nodes))if(n.ice)feed.send(n,data,start)})
  const host=file('ice/host','utf8').trim()
  function start(){
    const s=tls.connect({host,port:9448,servername:'gateway',
      key:file('ice/worker.key'),cert:file('ice/worker.crt'),ca:file('ice/ca.crt'),
      minVersion:'TLSv1.3',rejectUnauthorized:true},()=>{
      s.setNoDelay(true);s.setKeepAlive(true,3000)
    })
    const parse=receiver(raw=>sheet.accept(raw))
    s.setTimeout(5200,()=>s.destroy())
    s.on('data',chunk=>{try{parse(chunk)}catch{s.destroy()}})
    s.on('error',()=>s.destroy())
    s.on('close',()=>setTimeout(start,720))
  }
  start()
}
