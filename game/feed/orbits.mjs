// orbits.mjs WORLD...   on the front: the pair of asteroids and the ice of the ring, from the VMs that work out the running world to our gateways
import tls from 'node:tls'
import {readFileSync as file} from 'node:fs'
import {patience,providers} from './tee.mjs'
const own={key:file('keys/gateway.key'),cert:file('keys/gateway.crt'),ca:file('keys/ca.crt')},reader={key:file('keys/feed/worker.key'),cert:file('keys/feed/worker.crt'),ca:file('keys/feed/ca.crt')}
const from=providers(process.argv.slice(2)),number=raw=>raw.readUInt32LE(8)
// where the VMs of the world hand it out, where the gateways ask for it, bytes of one state
for(const [there,here,size] of [[9471,9447,56384],[9470,9448,196704]]){
  const open=new Set,last=[]
  tls.createServer({...own,requestCert:true,rejectUnauthorized:true,minVersion:'TLSv1.3'},s=>{
    s.on('error',()=>s.destroy());s.on('close',()=>open.delete(s))
    for(const raw of last)s.write(raw)
    open.add(s)
  }).listen(here,'127.0.0.1')
  const take=raw=>{
    if(last.length&&number(raw)<=number(last.at(-1)))return       // after a change to another VM the first one may be one we have
    last.push(raw);if(last.length>5)last.shift()
    for(const s of open)s.writableLength<4e6?s.write(raw):s.destroy()
  }
  const ask=()=>{
    const host=from.host,next=patience(host+' '+there),s=tls.connect({host,port:there,servername:'gateway',minVersion:'TLSv1.3',...reader},()=>next.opened())
    let raw=Buffer.allocUnsafe(size),used=0
    from.use(s,host);s.setTimeout(4000,()=>s.destroy());s.on('error',()=>s.destroy());s.on('close',()=>setTimeout(ask,next.wait(500)))
    s.on('data',d=>{for(let p=0;p<d.length;){const k=Math.min(size-used,d.length-p);d.copy(raw,used,p,p+k);p+=k;used+=k;if(used===size){take(raw);raw=Buffer.allocUnsafe(size);used=0}}})
  }
  ask()
}
