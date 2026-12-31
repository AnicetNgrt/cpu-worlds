// Receiver sidecar. Unpack into local shared memory, then announce the
// complete immutable snapshot. The user input socket never carries the grid.
import tls from 'node:tls'
import {Tee,hand,patience,providers} from './tee.mjs'
import {constants,zstdCompressSync} from 'node:zlib'
import {lifetime} from './retain.mjs'
import {readFileSync as file,writeFileSync,renameSync,unlinkSync,readdirSync,mkdirSync} from 'node:fs'
import {StoredWeather} from './stored-weather.mjs'
import {HEADER,split,pin,describe,decode,encode,same,period,transit,civicProtocol,receipt} from '../server/meshwire.mjs'
// ports: the gateways on that machine, normally one, two while a new version starts beside the old one
const {master,ports=[9450],from,sources}=JSON.parse(file('subscriptions.json'))
mkdirSync('flux',{recursive:true,mode:0o700})
const retired=readdirSync('flux').filter(p=>/^[2-9]-\d+-\d+\.dat$/.test(p)).map(p=>'flux/'+p)
const cache=new Map(sources.map(({channel})=>[channel,[]]))
const outputs=new Set()
// Where the stored weather lies, its clouds and rain take the place of channel 4, in step with the winds of channel 3
const weather=process.env.PERI_STORED_WEATHER?new StoredWeather(process.env.PERI_STORED_WEATHER,Number(process.env.PERI_ORIGIN_MS)):null
const outlets=new Map()
if(process.env.PERI_TEE==='1')for(const {channel:c}of sources){
  const name=h=>h.readUInt32LE(12)+'.'+h.readUInt32LE(8),tee=new Tee({id:name,base:h=>h.readUInt32LE(36)?h.readUInt32LE(12)+'.'+h.readUInt32LE(36):0,whole:(h,raw)=>{
    const z=zstdCompressSync(raw,{params:{[constants.ZSTD_c_compressionLevel]:1}}),b=Buffer.from(h);b.writeUInt32LE(z.length,20);b.writeUInt32LE(0,36);return Buffer.concat([b,z])}})
  const k=process.env.PERI_TEE_KEYS
  hand(tee,9460+c,{key:file(k+'.key'),cert:file(k+'.crt'),protocols:transit(c)?[civicProtocol]:undefined,dir:process.env.PERI_TEE_AT||'::'});outlets.set(c,tee)
}
function connect(from,port,dir,handler,delta=false,name='gateway'){
  const host=from.host,next=patience(host+' '+port),sock=tls.connect({host,port,servername:name,minVersion:'TLSv1.3',rejectUnauthorized:true,
    ALPNProtocols:delta?[civicProtocol]:undefined,
    key:file(dir+'/worker.key'),cert:file(dir+'/worker.crt'),ca:file(dir+'/ca.crt')},()=>{
    next.opened();clearTimeout(slow)
    sock.setNoDelay(true);sock.setKeepAlive(true,4000);handler(sock)
  }),slow=setTimeout(()=>sock.destroy(),5000) // a machine that is gone does not even refuse
  from.use?.(sock,host)
  sock.on('error',()=>sock.destroy())
  sock.on('close',()=>{
    clearTimeout(slow);outputs.delete(sock)
    setTimeout(()=>connect(from,port,dir,handler,delta,name),next.wait(950))
  })
}
function release(path){try{unlinkSync(path)}catch(e){if(e.code!=='ENOENT')throw e}}
const history=process.env.PERI_MODEL_HOLD==='1'?lifetime(release):null
function retire(file){if(history)history.retire(file);else release(file)}
function report(info,raw){
  const list=cache.get(info.c)
  const prior=list.at(-1)
  if(prior?.session===info.session&&prior.seq>=info.seq){
    const duplicate=list.find(x=>x.seq===info.seq&&x.session===info.session)
    if(duplicate&&!same(info,duplicate))throw Error('Conflicting snapshot')
    return
  }
  const f=pin(info)
  writeFileSync(f+'.next',raw,{mode:0o600});renameSync(f+'.next',f)
  history?.publish(f)
  list.push(info)
  for(const output of outputs)if(output.writable){
    if(output.writableLength>64*1024)output.destroy()
    else output.write(info.header)
  }
  while(list.length>(transit(info.c)?20:8))retire(pin(list.shift()))
  if(retired.length&&[...cache.values()].every(row=>row.length>3)){
    const live=new Set([...cache.values()].flatMap(row=>row.map(pin)))
    for(const path of retired.splice(0))if(!live.has(path))retire(path)
  }
  return true
}
for(const port of ports)connect({host:master},port,'keys',s=>{
  outputs.add(s)
  for(const row of cache.values())for(const h of row.slice(-6))s.write(h.header)
  s.on('data',()=>s.destroy())
})
// "from": those who hand the streams on, the first one first
const upstream=providers(from)
function handOn(h,buf,raw){const tee=outlets.get(h.readUInt32LE(4));if(tee){tee.begin(h);tee.chunk(buf);tee.end(h,raw)}}
function clouds({seq,session,at}){
  const raw=weather.volume(seq,at),prefix=Buffer.alloc(16)
  prefix.writeUInt32LE(raw.length);prefix.writeUInt32LE(seq,4);prefix.writeDoubleLE((seq-1)*period(4),8)
  const {header,z}=encode(prefix,4,raw,session,at)
  report(describe(header,4),raw);handOn(header,z,raw)
}
for(const {channel:c,port,dir,name}of sources)if(!(weather&&c===4))connect(upstream,port,dir,s=>{
  s.setTimeout(Math.max(8000,4000*period(c)),()=>s.destroy())
  let prior
  const delta=transit(c)&&s.alpnProtocol===civicProtocol
  const accept=split(HEADER,h=>describe(h,c).size,(h,buf)=>{
    const info=describe(h,c)
    const raw=decode(info,buf,prior)
    const fresh=report(info,raw)
    handOn(h,buf,raw)
    if(weather&&c===3&&fresh)clouds(info)
    if(delta){
      prior={c,seq:info.seq,session:info.session,raw}
      s.write(receipt(info))
    }
  })
  s.on('data',data=>{
    try{accept(data)}catch(e){console.warn('Solver stream',c,e.message);s.destroy()}
  })
},transit(c),name)
