// Second independent mechanical system on the world service. The parent
// holds only complete snapshots. It never advances a physical timestep.
import {spawn} from 'node:child_process'
import {readFileSync as file} from 'node:fs'
import tls from 'node:tls'
const length=196704
let current
tls.createServer({key:file('ice/gateway.key'),cert:file('ice/gateway.crt'),
  ca:file('ice/ca.crt'),requestCert:true,rejectUnauthorized:true,
  minVersion:'TLSv1.3',handshakeTimeout:4200},socket=>{
  if(!socket.authorized||socket.getPeerCertificate().subject?.CN!=='node-1')return socket.destroy()
  socket.setNoDelay(true)
  socket.setKeepAlive(true,3000)
  socket.on('error',()=>socket.destroy())
  socket.on('data',()=>socket.destroy())
  current?.destroy()
  current=socket
  socket.on('close',()=>{if(current===socket)current=null})
  // Start with a current tick. The gateway deliberately schedules a few
  // future knots before admitting any resolved wake contribution.
}).listen(9448,'::')
const child=spawn('./braid',[],{stdio:['ignore','pipe','inherit']})
child.once('exit',()=>process.exit(1))
let packet=Buffer.allocUnsafe(length),used=0
child.stdout.on('data',chunk=>{
  for(let i=0;i<chunk.length;){
    const len=Math.min(length-used,chunk.length-i)
    chunk.copy(packet,used,i,i+len);i+=len;used+=len
    if(used<length)continue
    if(packet.readUInt32LE()!==0x31445242||packet.readUInt32LE(4)!==length)process.exit(2)
    if(current&&!current.destroyed){
      if(current.writableLength>length*3)current.destroy()
      else current.write(packet)
    }
    packet=Buffer.allocUnsafe(length);used=0
  }
})
