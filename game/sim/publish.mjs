// publish.mjs GROUP   on each of the VMs that work out the running world: starts the simulations of a group and hands their states on.
// All these VMs work out the same states at the same seconds, so a reader that goes from one to the next sees no jump.
// Readers are the feeds. They take everything of a group from one VM and go to the next when it refuses, falls silent or breaks off.
//   air      channels 0 and 1, weather of the worlds: read by feed/flow.mjs
//   still    the same two, standing still
//   models   channels 2 to 9, towns, storm columns and tether: read by feed/receive-world.mjs. 10 is the ice of the ring, 11 the pair of asteroids: read by orbits.mjs
//   WORLD_AT      this VM's address in the private network
//   WORLD_PEERS   the addresses of the others, with commas
//   WORLD_PROGRAM   a name of the programs that run here, another one after each change
// settings/clocks.json: {channel: [ms since 1970 at which its state number 0 was due, number of the first state]}
// Every number of a channel has its moment. A simulation has no clock of its own: it is read when its next state is due, and as fast as it can when it is behind.
import net from 'node:net'
import tls from 'node:tls'
import {spawn} from 'node:child_process'
import {crc32} from 'node:zlib'
import {openSync,readSync,closeSync,readFileSync as file,writeFileSync,mkdirSync,readdirSync,rmSync,linkSync,renameSync,existsSync} from 'node:fs'
import {encode,magic,maritime,circulating} from '../feed/frames.mjs'
import {Tee,hand} from '../feed/tee.mjs'
import {serve,known} from '../server/helpers.mjs'
import * as mesh from '../server/meshwire.mjs'
const PROGRAM=process.env.WORLD_PROGRAM||'',at=process.env.WORLD_AT,peers=(process.env.WORLD_PEERS||'').split(',').filter(Boolean)
if(!net.isIP(at))throw Error('WORLD_AT is needed')
const read=name=>JSON.parse(file(import.meta.dirname+'/../settings/'+name)),sleep=ms=>new Promise(r=>setTimeout(r,ms)),clocks=read('clocks.json')
const gate={key:file('keys/gateway.key'),cert:file('keys/gateway.crt')}
const say=(...a)=>console.log(new Date().toISOString().slice(11,19),...a)

// ---- one simulation: its program, its saved states, its clock
class Channel{
  /** number(first bytes of the file `state`): the number of this state. apart: ms between two numbers. every: ms between two states */
  constructor(channel,{number,apart,every=apart,threads}){
    const [zero,first]=clocks[channel]??[]
    if(!(zero>0&&first>0))throw Error('clocks.json says nothing of channel '+channel)
    Object.assign(this,{channel,number,apart,every,threads,zero,first,home:`world/${channel}/${zero}`,seen:0,at:0,bad:new Set()})
    // States of another beginning would be ahead of this clock or far behind it
    mkdirSync(this.home,{recursive:true,mode:0o700});for(const n of readdirSync('world/'+channel))if(n!==String(zero))rmSync(`world/${channel}/${n}`,{recursive:true})
  }
  wanted(){return Math.floor((Date.now()-this.zero)/this.apart)}
  numberOf(dir){
    const b=Buffer.alloc(32);let f
    try{f=openSync(dir+'/state');return readSync(f,b)===32?this.number(b):0}catch{return 0}finally{if(f!==undefined)closeSync(f)}
  }
  // The program saves to `state` now and then. The three newest are kept, each under the number that stands in it: when the program could not save, the file is still the one before.
  // One that is ahead of the clock does not count until its moment has come: nobody could go on from it.
  kept(){return readdirSync(this.home).filter(n=>/^\d+$/.test(n)&&+n<=this.wanted()&&this.numberOf(this.home+'/'+n)===+n).map(Number).sort((a,b)=>b-a)}
  keep(){
    const n=this.numberOf(this.home),to=this.home+'/'+n
    if(!n||existsSync(to))return
    mkdirSync(to+'.new',{recursive:true});for(const f of readdirSync(this.home).filter(n=>/^state(\.[a-z]+)?$/.test(n)&&!/\.(next|tmp)$/.test(n)))linkSync(this.home+'/'+f,to+'.new/'+f);renameSync(to+'.new',to)
    for(const old of this.kept().slice(3))rmSync(this.home+'/'+old,{recursive:true})
  }
  /** Goes on from the newest saved state, from that of another VM when it is more than a minute newer, or from nothing.
   *  After a change of the programs the first VM goes on from its own state and the others from that one's: what the old program worked out meanwhile would keep them apart for ever. */
  async start(){
    this.changed=!existsSync(this.home+'/program')||String(file(this.home+'/program'))!==PROGRAM
    for(const n of readdirSync(this.home))if(this.numberOf(this.home+'/'+n)!==Number(n))rmSync(this.home+'/'+n,{recursive:true})
    const mine=()=>this.kept().find(n=>!this.bad.has(n))??0,old=()=>this.changed||mine()<this.wanted()-60000/this.apart
    // Working off days takes hours, so one that does not answer is asked again for a while: it may be starting too
    for(let asked=0,silent=true;silent&&asked<5&&old();asked++){
      if(asked)await sleep(4000)
      silent=false
      for(const p of peers)if(old())await fetchState(p,this).catch(e=>{silent=true;say('No state of channel',this.channel,'from another VM:',e.message)})
    }
    writeFileSync(this.home+'/program',PROGRAM)
    const from=mine();let frames=0
    if(from)for(const f of readdirSync(this.home+'/'+from))linkSync(this.home+'/'+from+'/'+f,this.home+'/'+f)
    say('Channel',this.channel,from?'goes on from '+from:'starts from nothing','the clock is at',this.wanted())
    const [program,...args]=this.program(),child=spawn('./'+program,args,{stdio:['ignore','pipe','inherit'],env:{...process.env,...this.env,OMP_NUM_THREADS:String(this.threads)}})
    const ended=new Promise(r=>child.once('close',r))
    try{for await(const frame of this.frames(child.stdout)){await this.state(frame,frames);frames++}}catch(e){say('Channel',this.channel,e.message);child.kill('SIGKILL')}
    say('Channel',this.channel,'ended with',await ended)
    if(from&&!frames)this.bad.add(from)          // this state cannot be read, the one before is tried
    await sleep(1000);this.start()
  }
  /** The bytes of the program, cut into states. What is not taken yet stays with the program, and it waits. */
  async *frames(out){
    let buf=Buffer.allocUnsafe(this.head),used=0,all=0
    for await(const d of out)for(let p=0;p<d.length;){
      const k=Math.min(buf.length-used,d.length-p);d.copy(buf,used,p,p+k);p+=k;used+=k
      if(used<buf.length)continue
      if(!all){all=this.size(buf);if(all>buf.length){const b=Buffer.allocUnsafe(all);buf.copy(b);buf=b;continue}}
      yield buf
      buf=Buffer.allocUnsafe(this.head);used=all=0
    }
  }
  late(){return !this.seen||Date.now()-this.seen>this.every*1.4+1000||this.wanted()-this.at>this.slack}
}
// Weather: a state is 8 steps of 0.8 s, and the program itself waits for its moment (it works off two at a time when it is behind)
class Air extends Channel{
  constructor(channel,bytes,threads){
    super(channel,{number:b=>b.readUInt32LE(12),apart:800,every:6400,threads})
    Object.assign(this,{bytes,head:32,slack:24,port:9460+channel,last:null,env:{...read('world.json'),PERI_CHECKPOINT:this.home+'/state',WORLD_BEGAN:String(this.zero+800*this.first)}})
    this.tee=new Tee({id:h=>h.readUInt32LE(8),base:h=>h.readUInt32LE(36),whole:(h,raw)=>encode(h,raw,h.readUInt32LE(8),null)})
  }
  program(){return ['climate',this.channel,0,6400,8]}
  size(h){
    if(h.readUInt32LE()!==magic||h.readUInt32LE(4)!==this.channel||h.readUInt32LE(12)!==this.bytes)throw Error('sent something else')
    return 32+this.bytes
  }
  async state(buf,n){
    const head=buf.subarray(0,32),raw=buf.subarray(32),step=head.readUInt32LE(16)
    // The program replaces several files one after the other, every fourth volume; a volume later they belong together
    if(n%4===1)this.keep()
    this.hand(head,raw,step)
  }
  hand(head,raw,step){
    // The name of a volume is the moment it was due, the same on all VMs
    const id=(this.zero+step*800)%2**32||1
    this.seen=Date.now();this.at=step
    if(this.last?.id===id)return
    this.send(encode(head,raw,id,this.last));this.last={id,raw}
  }
  // Spread over half the time until the next one, and every VM on the way passes the bytes on as they come: no line is ever full
  async send(packet){
    const h=packet.subarray(0,48),raw=()=>this.last.raw,turn=this.turn=(this.turn??0)+1,parts=160,piece=Math.ceil((packet.length-48)/parts),t=Date.now()
    this.tee.abort();this.tee.begin(h)
    for(let i=0;i<parts;i++){
      this.tee.chunk(packet.subarray(48+i*piece,48+(i+1)*piece))
      const early=t+(i+1)*3200/parts-Date.now()
      if(early>0)await sleep(early)
      if(turn!==this.turn)return
    }
    this.tee.end(h,raw())
  }
}
// The weather of its first step, again and again: a world that stands still
class Still extends Air{
  kept(){return []}
  async state(buf){
    for(let step;;await sleep(this.zero+(step+8)*800-Date.now())){
      step=this.first+8*Math.floor((this.wanted()-this.first)/8)
      this.hand(buf.subarray(0,32),buf.subarray(32),step)
    }
  }
}
class Model extends Channel{
  constructor(channel,{size,command,env,...rest}){
    super(channel,rest)
    Object.assign(this,{command,env,head:16,slack:Math.max(2,3000/this.apart),port:9460+channel,last:null,looked:0})
    if(size)this.size=()=>size
    this.session=crc32(channel+' '+this.zero)||1
    this.tee=channel>9?new Tee({id:h=>h.readUInt32LE(8),base:()=>0,whole:h=>h})
      :new Tee({id:h=>h.readUInt32LE(12)+'.'+h.readUInt32LE(8),base:h=>h.readUInt32LE(36)?h.readUInt32LE(12)+'.'+h.readUInt32LE(36):0,whole:(h,raw)=>{const f=this.packet(h.readUInt32LE(8),raw);return Buffer.concat([f.header,f.z])}})
  }
  // Behind the clock a program first works in silence up to `now`: that is up to thirty times faster than handing every state over
  program(){return this.command(this.home+'/state',this.first,Math.max(this.first,this.wanted()))}
  size(h){return 16+mesh.outer(h,this.channel).n}
  packet(seq,raw){
    const h=Buffer.alloc(16);h.writeUInt32LE(raw.length);h.writeUInt32LE(seq,4);h.writeDoubleLE((seq-1)*mesh.period(this.channel),8)
    return mesh.encode(h,this.channel,raw,this.session,this.zero+seq*this.apart)
  }
  async state(buf){
    const own=this.channel>9,n=own?buf.readUInt32LE(8):buf.readUInt32LE(4),due=this.zero+n*this.apart
    if(Date.now()-this.looked>20000){this.looked=Date.now();this.keep()}
    if(due>Date.now())await sleep(due-Date.now())
    this.at=n;this.seen=Date.now()
    if(this.wanted()-n>this.slack)return                    // behind: nobody needs this one any more
    if(own){this.tee.begin(buf);this.tee.end(buf,buf);return}
    const raw=buf.subarray(16),whole=this.packet(n,raw),prior=this.last
    const f=prior?.seq===n-1&&mesh.transit(this.channel)&&mesh.difference(whole,raw,prior)||whole
    this.tee.begin(f.header);this.tee.chunk(f.z);this.tee.end(f.header,raw);this.last={c:this.channel,seq:n,session:this.session,raw}
  }
}
const SEED=190741,WARM=1340        // seconds a town has lived before its first state
const town=(place,threads=1)=>({number:b=>b.readUInt32LE(24),apart:500,threads,command:(state,first,now)=>['city',0,0,now,SEED,WARM,place,state,first]})
const ORIGIN=+read('gateway.json').PERI_ORIGIN_MS,second=ms=>(ms-ORIGIN)/1000 // of the world
const metro=(site,channel)=>({number:b=>b.readUInt32LE(24),apart:500,threads:1,command:(state,first,now)=>['metro',0,0,now,SEED,WARM,site,second(clocks[channel]?.[0]+500)-WARM,state]})
const columns=(program,threads)=>({number:b=>b.readUInt32LE(12),apart:6400,threads,command:(state,first,now)=>[program,0,0,now,SEED,state]})
// Together no more busy threads than cores: with more, every thread waits for one that has no core
const groups={
  air:()=>[new Air(0,maritime,1),new Air(1,circulating,3)],
  still:()=>[new Still(0,maritime,1),new Still(1,circulating,3)],
  models:()=>[
    new Model(2,town(1)),new Model(3,columns('circulation',2)),new Model(4,columns('hydrometeors',2)),
    new Model(5,{number:b=>b.readUInt32LE(8),apart:1000,threads:1,command:state=>['spindle',0,0,1,state]}),
    new Model(6,town(2)),new Model(7,town(3)),new Model(8,metro(4,8)),new Model(9,metro(5,9)),
    new Model(10,{number:b=>Math.round(b.readDoubleLE()/20),apart:500,threads:1,size:196704,command:(state,first)=>['braid',0,first,state]}),
    new Model(11,{number:b=>b.readUInt32LE(4),apart:250,threads:1,size:56384,env:{PERI_SOLAR:'1',PERI_SOLAR_EPOCH:String(second(clocks[11]?.[0])+.65)},command:(state,first)=>['kestrel',0,first,state]})]
}
const group=process.argv[2],channels=groups[group]()

// ---- a VM that starts takes the newest state of another one, so it need not work off the time it missed
const STATE=group==='models'?9481:9480
serve(tls,{...gate,ca:Buffer.from(''),requestCert:true,rejectUnauthorized:true,minVersion:'TLSv1.3',handshakeTimeout:5000},function(s){
  s.on('error',()=>s.destroy())
  if(!known(s,this,/^node-[1-9]\d*$/)?.helper)return s.destroy()
  s.once('data',d=>{
    const a=channels.find(a=>a.channel===d[0]),number=a?.kept()[0]
    if(!number)return s.end()
    const dir=a.home+'/'+number,names=readdirSync(dir),parts=names.map(n=>file(dir+'/'+n)),list=Buffer.from(JSON.stringify({number,zero:a.zero,program:PROGRAM,files:names.map((n,i)=>[n,parts[i].length])}))
    const n=Buffer.alloc(4);n.writeUInt32LE(list.length);s.end(Buffer.concat([n,list,...parts]))
  })
}).listen(STATE,at)
async function fetchState(host,a){
  const s=tls.connect({host,port:STATE,servername:'gateway',key:file('keys/feed/worker.key'),cert:file('keys/feed/worker.crt'),ca:file('keys/feed/ca.crt'),minVersion:'TLSv1.3'})
  s.setTimeout(8000,()=>s.destroy(Error('silent')))
  s.on('secureConnect',()=>s.write(Buffer.from([a.channel])))
  const got=[];for await(const d of s)got.push(d)
  const all=Buffer.concat(got);if(all.length<4)throw Error('it has none')
  let p=4+all.readUInt32LE();const {number,zero,program,files}=JSON.parse(all.subarray(4,p))
  if(!Number.isInteger(number)||all.length!==files.reduce((n,f)=>n+f[1],p)||files.some(f=>!/^state(\.[a-z]+)?$/.test(f[0])))throw Error('it broke off')
  if(zero!==a.zero)throw Error('it has another beginning')
  if(a.changed&&program===PROGRAM){for(const n of a.kept())rmSync(a.home+'/'+n,{recursive:true});a.changed=false}
  if(existsSync(a.home+'/'+number))return
  const to=a.home+'/'+number+'.new';mkdirSync(to,{recursive:true})
  for(const [n,size] of files){writeFileSync(to+'/'+n,all.subarray(p,p+size),{mode:0o600});p+=size}
  if(a.numberOf(to)!==number){rmSync(to,{recursive:true});throw Error('it is from another moment')}
  renameSync(to,a.home+'/'+number)
}

// ---- open for readers while all states come on time. A VM that is late shuts its doors as soon as another one is open, and readers go there. If none is, a late world is better than none.
let doors=null
const open=host=>new Promise(r=>{const s=net.connect({host,port:channels[0].port,timeout:900},()=>{s.destroy();r(true)});s.on('error',()=>r(false));s.on('timeout',()=>{s.destroy();r(false)})})
for(const a of channels)a.start()
for(let bad=0,good=0,alone=0;;await sleep(1000)){
  bad=channels.some(a=>a.late())?bad+1:0
  good=bad?0:good+1                                                   // one that catches up comes on time in jumps
  // Asked three times: this process packs a volume for up to a second, and then the answer of another VM comes too late for it
  alone=bad&&!(await Promise.all(peers.map(open))).includes(true)?alone+1:0
  if(!doors&&(good>7||alone>2&&channels.every(a=>a.tee.last))){
    doors=channels.map(a=>hand(a.tee,a.port,{...gate,protocols:mesh.transit(a.channel)?[mesh.civicProtocol]:undefined,dir:at}));say('Open for readers',bad?'though late: no other VM is open':'')
  }else if(doors&&bad>2&&!alone){
    for(const d of doors)d.close();doors=null
    for(const a of channels)for(const c of a.tee.clients)c.s.destroy()
    say('Shut: late are',channels.filter(a=>a.late()).map(a=>`${a.channel} by ${a.wanted()-a.at}`).join(', '))
  }
}
