// One low-priority receiver per rendering VM. The CPU worker never
// decompresses or copies network chunks while servicing flight commands.
import tls from 'node:tls'
import {Tee,hand,patience,providers} from './tee.mjs'
import {encode} from './frames.mjs'
import {readFileSync as file,mkdirSync,writeFileSync,renameSync,unlinkSync,readdirSync,statSync} from 'node:fs'
import {performance} from 'node:perf_hooks'
import {check,decode,key,headerSize,lagWindow,catchUp} from './frames.mjs'
// Whose gateway this is for, then those who hand the volumes on, the first one first
const [master,...from]=process.argv.slice(2),upstream=providers(from)
// The gateways on that machine: normally one, two while a new version starts beside the old one
const ports=(process.env.PERI_FLOW_TO||'9445').split(',').map(Number)
if(!master||!from.length)throw Error('Invalid field endpoints')
mkdirSync('aircache',{recursive:true,mode:0o700})
const old=readdirSync('aircache').filter(n=>/^air-[01]-\d+\.bin$/.test(n)).map(n=>'aircache/'+n)
const drop=f=>{for(const n of [f,f+'.head'])try{unlinkSync(n)}catch{}}
// The last volumes from before this start, with their headers: a gateway that starts too shows them until a new one comes, also when nobody sends any
const reports=[0,1].map(i=>old.filter(f=>f.startsWith(`aircache/air-${i}-`)).flatMap(f=>{
  try{const h=file(f+'.head');check(h,i);return key(i,h.readUInt32LE(8))===f&&statSync(f).size===h.readUInt32LE(12)?[{h,at:statSync(f+'.head').mtimeMs}]:[]}catch{return []}
}).sort((a,b)=>a.at-b.at).slice(-3).map(v=>v.h))
const joined=[0,1].map(()=>catchUp(()=>performance.now()))
const links=[null,null]
const controls=new Set()
function connect(from,port,path,open,retry,name='gateway'){
  const host=from.host,next=patience(host+' '+port),socket=tls.connect({host,port,servername:name,
    key:file(path+'/worker.key'),cert:file(path+'/worker.crt'),ca:file(path+'/ca.crt'),
    minVersion:'TLSv1.3',rejectUnauthorized:true},()=>{
    next.opened();clearTimeout(slow)
    socket.setNoDelay(true)
    socket.setKeepAlive(true,6000)
    open(socket)
  }),slow=setTimeout(()=>socket.destroy(),5000) // a machine that is gone does not even refuse
  from.use?.(socket,host)
  socket.on('error',()=>socket.destroy())
  socket.on('close',()=>{clearTimeout(slow);controls.delete(socket);setTimeout(retry,next.wait(1600))})
}
function report(port){
  connect({host:master},port,'keys',s=>{
    controls.add(s)
    // Echo a 48-byte path sample over the control socket. Serializing
    // complete messages also protects reports when TLS splits a probe.
    let b=Buffer.allocUnsafe(48),have=0
    s.on('data',data=>{
      for(let pos=0;pos<data.length;){
        const n=Math.min(48-have,data.length-pos)
        data.copy(b,have,pos,pos+n)
        have+=n;pos+=n
        if(have===48){
          if(b.readUInt32LE()!==0x31545452)return s.destroy()
          for(let i=0;i<2;i++){
            const h=reports[i].at(-1),link=links[i]
            const goal=b.readUInt32LE(8+4*i)
            if(h&&link&&!link.destroyed&&joined[i].observe(goal,h.readUInt32LE(16),h.readUInt32LE(28))){
              console.warn('Rebasing stale channel',i,'lag',goal-h.readUInt32LE(16))
              link.destroy()
            }
            b.writeUInt32LE(joined[i].count(),16+4*i)
            b.writeUInt32LE(joined[i].worst(),24+4*i)
          }
          s.write(b)
          b=Buffer.allocUnsafe(48);have=0
        }
      }
    })
    for(const row of reports)for(const h of row.slice(-3))s.write(h)
  },()=>report(port))
}
// After a change to another VM its first volume may be one we have, or the one before. Numbers further back than a minute (they count ms) are another world, and that one is shown
const known=(i,h)=>{const n=reports[i].at(-1),d=n&&(h.readUInt32LE(8)-n.readUInt32LE(8))|0;return n&&d<=0&&d>-60000}
function store(i,h,v){
  const file=key(i,v.id)
  writeFileSync(file+'.tmp',v.raw,{mode:0o600})
  writeFileSync(file+'.head',h)
  renameSync(file+'.tmp',file)
  const list=reports[i]
  list.push(h)
  for(const s of controls)if(s.writable)s.write(h)
  while(list.length>9){
    const gone=key(i,list.shift().readUInt32LE(8))
    if(gone!==file)drop(gone)
  }
  if(old.length&&reports.every(q=>q.length>=4)){
    const live=new Set(reports.flatMap((list,ch)=>list.map(t=>key(ch,t.readUInt32LE(8)))))
    for(const f of old.splice(0))if(!live.has(f))drop(f)
  }
}
const outlets=process.env.PERI_TEE!=='1'?[]:[0,1].map(i=>{
  const tee=new Tee({id:h=>h.readUInt32LE(8),base:h=>h.readUInt32LE(36),whole:(h,raw)=>encode(h,raw,h.readUInt32LE(8),null)}),k=process.env.PERI_TEE_KEYS
  const h=reports[i].at(-1);if(h)tee.last={id:h.readUInt32LE(8),h,raw:file(key(i,h.readUInt32LE(8))),full:null}
  hand(tee,9460+i,{key:file(k+'.key'),cert:file(k+'.crt'),dir:process.env.PERI_TEE_AT||'::'});return tee
})
const up=JSON.parse(process.env.PERI_FLOW_FROM)   // {"port":9460,"dir":"keys/feed","name":"gateway"}
const guards=[0,1].map(()=>lagWindow(()=>performance.now()))
function attach(i){
  connect(upstream,up.port+i,up.dir,s=>{
    s.setTimeout(10000,()=>s.destroy())
    links[i]=s
    const guard=guards[i]
    let deadline
    s.once('close',()=>{outlets[i]?.abort();clearTimeout(deadline);if(links[i]===s)links[i]=null})
    let packet=Buffer.allocUnsafe(headerSize),h=null,used=0,start=0,last=null
    s.on('data',buf=>{
      try{
        let p=0
        while(p<buf.length){
          if(!used&&!h)start=performance.now()
          const chunk=Math.min(packet.length-used,buf.length-p)
          if(h)outlets[i]?.chunk(buf.subarray(p,p+chunk))
          buf.copy(packet,used,p,p+chunk);p+=chunk;used+=chunk
          if(used!==packet.length)continue
          used=0
          if(!h){
            h=packet
            packet=Buffer.allocUnsafe(check(h,i))
            outlets[i]?.begin(h)
            const period=h.readUInt32LE(28),max=guard.ceiling(period)
            if(max)deadline=setTimeout(()=>{
              if(guard.finish(period,performance.now()-start)){
                console.warn('Restoring stalled volume channel',i)
                s.destroy()
              }
            },max)
          }else{
            clearTimeout(deadline)
            last=decode(h,packet,last)
            outlets[i]?.end(h,last.raw)
            h.writeUInt32LE(Math.round(performance.now()-start),44)
            if(!known(i,h))store(i,h,last)
            if(guard.finish(h.readUInt32LE(28),h.readUInt32LE(44))){
              console.warn('Restoring delayed volume channel',i)
              return s.destroy()
            }
            h=null;packet=Buffer.allocUnsafe(headerSize)
          }
        }
      }catch(e){console.warn(e.message);s.destroy()}
    })
  },()=>attach(i),up.name)
}
ports.forEach(report)
attach(0);attach(1)
