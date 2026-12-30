// The simulator never waits for a renderer. Half a second of orbital time
// is buffered independently of live input and image capture. Absolute knots
// are written ahead of cameras on each worker's ordered connection.
import {readFileSync as file} from 'node:fs'
import {TimelineFeed} from './interest.mjs'
import {performance} from 'node:perf_hooks'
import tls from 'node:tls'
import {everyone} from './helpers.mjs'
import {worldSecond} from './clock.mjs'
export const bytes=56384,step=.25
const tick=raw=>raw.readUInt32LE(8),when=()=>worldSecond(performance.now()*.001)
export function receiver(emit){
  let packet=Buffer.allocUnsafe(bytes),used=0
  return chunk=>{
    for(let i=0;i<chunk.length;){
      const size=Math.min(bytes-used,chunk.length-i)
      chunk.copy(packet,used,i,i+size);used+=size;i+=size
      if(used!==bytes)continue
      if(packet.readUInt32LE()!==0x3154534b||packet.readUInt32LE(4)!==bytes||
        !tick(packet)||packet.readDoubleLE(32)!==10*tick(packet)||
        !(packet.readFloatLE(48)>0)||packet.readUInt32LE(24)>2048||packet.readUInt32LE(28)>32)
        throw Error('Invalid ephemeris')
      emit(packet)
      packet=Buffer.allocUnsafe(bytes);used=0
    }
  }
}
function command(start,raw){
  const prefix=Buffer.alloc(32)
  prefix.writeUInt32LE(0x31524850)
  prefix.writeUInt32LE(tick(raw),4)
  prefix.writeUInt32LE(bytes+8,12)
  prefix.writeUInt32LE(0x3144534b,16)
  prefix.writeDoubleLE(start,24)
  return Buffer.concat([prefix,raw])
}
export class Track {
  constructor(push=()=>{},clock=when){
    this.clock=clock;this.push=push;this.samples=[]
    this.missed=0;this.pauses=0;this.total=0;this.duplicates=0
  }
  write(raw,start,repeat=false){
    const msg=command(start,raw)
    this.samples.push({raw,start,msg})
    if(this.samples.length>12)this.samples.shift()
    this.push(msg,start)
    if(!repeat)this.total++
  }
  accept(raw){
    const now=this.clock(),prev=this.samples.at(-1)
    if(!prev){
      this.last=now
      return this.write(raw,now+.65)
    }
    const n=tick(raw)-tick(prev.raw)
    if(n<=0){this.duplicates++;return}
    this.missed+=Math.max(0,n-1)
    // If a disconnected solver is outside the interpolation window, hold
    // the previous knot until now. Never retroactively move a delivered view.
    let cursor=prev.start
    if(now>cursor+step){
      this.pauses++
      this.write(prev.raw,now,true)
      cursor=now
    }
    const lag=now+.65-cursor-step
    const adj=Math.min(.012,Math.max(-.018,lag*.038))
    const start=cursor+step+adj
    this.last=now;this.write(raw,start)
  }
  start(history){
    if(!history.length)return
    if(!this.samples.length){
      const recent=history.slice(-5)
      this.last=this.clock()
      for(const [i,raw]of recent.entries())this.write(raw,this.last+.65+(i+1-recent.length)*step)
    }else{
      const fresh=history.filter(raw=>tick(raw)>tick(this.samples.at(-1).raw))
      for(const raw of fresh)this.accept(raw)
    }
  }
  at(now=this.clock()){
    for(let i=this.samples.length-1;i>=0;i--)if(this.samples[i].start<=now)return this.samples[i]
    return this.samples[0]
  }
  positions(now=this.clock(),predict=false){
    const a=this.at(now)
    if(!a)return []
    const b=this.samples[this.samples.indexOf(a)+1]||a
    const t=a===b?0:Math.min(1,Math.max(0,(now-a.start)/(b.start-a.start)))
    const h=t*t*(3-2*t),s=t*(1-t)*(b.raw.readDoubleLE(32)-a.raw.readDoubleLE(32))
    const f=i=>a.raw.readFloatLE(i)*(1-h)+b.raw.readFloatLE(i)*h+
      s*((1-t)*a.raw.readFloatLE(i+16)-t*b.raw.readFloatLE(i+16))
    const result=[]
    for(let i=64;i<64+224*32;i+=32){
      const rock={pos:[-.0452+f(i)*1e-6,.0142+f(i+4)*1e-6,.062+f(i+8)*1e-6],radius:a.raw.readFloatLE(i+12)*1e-6}
      if(predict)rock.travel=[16,20,24].map(offset=>
        ((1-t)*a.raw.readFloatLE(i+offset)+t*b.raw.readFloatLE(i+offset))*40e-6)
      result.push(rock)
    }
    return result
  }
  report(){
    const now=this.clock(),current=this.at(now)
    if(!current)return null
    const s=current.raw,last=this.samples.at(-1)
    return {tick:tick(s),age:Math.round((now-this.last)*1000),ahead:Math.round(1000*(last.start-now)),
      delivered:this.total,missed:this.missed,pauses:this.pauses,duplicate:this.duplicates,
      seconds:s.readDoubleLE(32),encounters:s.readUInt32LE(12),lofted:s.readUInt32LE(16),
      returned:s.readUInt32LE(20),particles:s.readUInt32LE(24),jets:s.readUInt32LE(28),
      bodies:224,separation:s.readFloatLE(48),power:s.readFloatLE(52),cost:s.readFloatLE(60)}
  }
}
let track
const feed=new TimelineFeed((write,last)=>{
  if(track)for(const {msg,start}of track.samples)if(start>last)write(msg,start)
},write=>{
  const first=track?.samples[0]
  if(first)write(first.msg,first.start)
})
export function primeTrack(node){if(node.kestrel)feed.join(node)}
export function followTrack(node,warm=false){if(node.kestrel)warm?feed.warm(node):feed.follow(node)}
export function orbitStats(){const r=track?.report();return r&&{...r,distribution:feed.stats()}}
export const orbitObjects=predict=>track?.positions(undefined,predict)||[]
export function orbitState(res){
  const point=track?.at()
  if(!point){res.writeHead(503);return res.end()}
  res.setHeader('Content-Type','application/octet-stream')
  res.setHeader('X-Epoch-Sec',String(when()-point.start))
  res.setHeader('Content-Length',point.raw.length)
  return res.end(point.raw)
}
export function mechanics(nodes){
  track=new Track((msg,start)=>{for(const n of everyone(nodes))if(n.kestrel)feed.send(n,msg,start)})
  const host=file('gravity/host','utf8').trim()
  function connect(){
    let warm=[],timer
    const socket=tls.connect({host,port:9447,servername:'gateway',
        key:file('gravity/worker.key'),cert:file('gravity/worker.crt'),ca:file('gravity/ca.crt'),
        minVersion:'TLSv1.3',rejectUnauthorized:true},()=>{
      socket.setNoDelay(true);socket.setKeepAlive(true,3000)
    })
    // Wait just long enough for a split initial history. Name the newest
    // five knots at their intended spacing rather than racing through past
    // states after a restart. No camera waits for this connection.
    const add=receiver(raw=>{
      if(!warm)return track.accept(raw)
      warm.push(raw)
      timer??=setTimeout(()=>{
        track.start(warm)
        warm=null
      },40)
    })
    socket.setTimeout(5200,()=>socket.destroy())
    socket.on('data',chunk=>{try{add(chunk)}catch{socket.destroy()}})
    socket.on('error',()=>socket.destroy())
    socket.on('close',()=>{clearTimeout(timer);setTimeout(connect,620)})
  }
  connect()
}
