// Direct, reliable solver-to-worker fanout. Only the small receive
// confirmations and the commit order go through the flight gateway.
import tls from 'node:tls'
import {readFileSync as file} from 'node:fs'
import {spawn} from 'node:child_process'
import {encode,bytes,extended,radiant,magic,gusted,frozen,swells,molten,boreal,maritime,transported,precipitating} from '../feed/frames.mjs'
const [name,nodes]=process.argv.slice(2)
if(!['0','1'].includes(name)||!(Number(nodes)>0))throw Error('Invalid solver parameters')
const channel=Number(name)
const clients=new Map()
const interval=Number(process.env.WORLD_INTERVAL||6400)
let latest=null
function pump(remote){
  const s=remote.socket
  if(remote.writing||s.destroyed||!latest||remote.last===latest.id)return
  const v=latest
  // A single missed epoch used to force the largest possible transfer over
  // the slowest connection. Rebase against the last reliably queued image.
  // Only one extra shared compression is allowed per epoch, even at high N.
  let delta=v.delta&&v.base===remote.last?v.delta:null
  if(!delta&&remote.prior&&remote.prior.raw.length===v.raw.length&&Date.now()-remote.stamp<interval*5){
    if(!v.extra)v.extra={id:remote.last,packet:encode(v.head,v.raw,v.id,remote.prior)}
    if(v.extra.id===remote.last)delta=v.extra.packet
  }
  const buf=delta||(v.full??=encode(v.head,v.raw,v.id,null))
  let p=0
  remote.writing=true
  // Smooth the load on the solver's uplink and leave ample headroom
  // for the gameplay sockets on the receivers, even on a full snapshot.
  const chunks=delta?175:125
  const stride=Math.ceil(buf.length/chunks)
  const step=Math.max(2,Math.floor(interval*(delta?.53:.44)/chunks))
  function next(){
    if(s.destroyed)return
    if(s.writableLength>131072)return setTimeout(next,step)
    const end=Math.min(p+stride,buf.length)
    s.write(buf.subarray(p,end))
    p=end
    if(end<buf.length)return setTimeout(next,step)
    remote.writing=false
    remote.last=v.id
    remote.prior={id:v.id,raw:v.raw}
    remote.stamp=Date.now()
    if(latest!==v)pump(remote)
  }
  next()
}
tls.createServer({key:file('publish/gateway.key'),cert:file('publish/gateway.crt'),
  ca:file('publish/ca.crt'),requestCert:true,rejectUnauthorized:true,
  minVersion:'TLSv1.3',handshakeTimeout:4200},socket=>{
  const cn=socket.getPeerCertificate().subject?.CN
  if(!socket.authorized||!/^node-[1-9]\d*$/.test(cn)||Number(cn.slice(5))>Number(nodes))return socket.destroy()
  socket.setNoDelay(true)
  socket.setKeepAlive(true,6000)
  socket.on('error',()=>socket.destroy())
  socket.on('data',()=>socket.destroy())
  const prior=clients.get(cn)
  prior?.socket.destroy()
  const remote={socket,last:0}
  clients.set(cn,remote)
  socket.on('close',()=>{if(clients.get(cn)===remote)clients.delete(cn)})
  pump(remote)
}).listen(9446,'::')
const child=spawn('./film86_source.py',[name,'0',String(interval),'8'],{stdio:['ignore','pipe','inherit']})
child.once('exit',()=>process.exit(1))
const giant=process.env.PERI_DECKS==='1'?precipitating:process.env.PERI_PARCELS==='1'?transported:process.env.PERI_LIGHTNING==='1'?radiant:extended
const baseBytes=channel===0&&process.env.PERI_CLOUDS==='1'?maritime:channel===0&&process.env.PERI_OVAL==='1'?boreal:channel===0&&process.env.PERI_MAGMA==='1'?molten:channel===0&&process.env.PERI_SURF==='1'?swells:channel===0&&process.env.PERI_CRYO==='1'?frozen:channel===0&&process.env.PERI_GUSTS==='1'?gusted:bytes[channel]
const n=(channel===1&&process.env.PERI_FILAMENT==='1'?giant:baseBytes)+32
let buf=Buffer.allocUnsafe(n),used=0
child.stdout.on('data',chunk=>{
  let p=0
  while(p<chunk.length){
    const len=Math.min(n-used,chunk.length-p)
    chunk.copy(buf,used,p,p+len);p+=len;used+=len
    if(used<n)continue
    if(buf.readUInt32LE()!==magic||buf.readUInt32LE(4)!==channel||buf.readUInt32LE(12)!==n-32)process.exit(2)
    const id=(Date.now()>>>0)||1
    const head=buf.subarray(0,32),raw=buf.subarray(32)
    const delta=latest?encode(head,raw,id,latest):null
    latest={id,raw,head,delta,base:latest?.id}
    for(const remote of clients.values())pump(remote)
    buf=Buffer.allocUnsafe(n);used=0
  }
})
