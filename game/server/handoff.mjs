// Optional, planned same-gateway transfer. The browser never supplies pilot state.
// Only the local service account can prepare or commit a release.
import {serialize,deserialize} from 'node:v8'
import {savedState,soundState} from './occupancy.mjs'
import {randomBytes,createHash} from 'node:crypto'
import {readFileSync,writeFileSync,lstatSync,existsSync,unlinkSync,renameSync} from 'node:fs'
import {join,isAbsolute} from 'node:path'
import {restore as restoreZoom} from './zoom.mjs'
const drop=f=>{try{unlinkSync(f)}catch(e){if(e.code!=='ENOENT')throw e}}      // somebody else may have taken the file away already

const ttl=45000, limit=4*1024*1024
const digest=key=>createHash('sha256').update(key).digest('hex')
const validKey=key=>typeof key==='string'&&/^[\w-]{43}$/.test(key)
const check=ok=>{if(!ok)throw Error('Flight transfer refused')}
const send=(socket,handoff)=>socket.send(JSON.stringify({handoff}))
const open=socket=>socket?.readyState===1
function eligible(c){
  // Absolute-time moving decks require a seat-specific transform. Defer those.
  const p=c.p
  // An outbound step between the guides is timed to clear the next
  // car. Holding it in world space would invalidate that clearance.
  const landing=p.plan?.landing
  return c.handoff===1&&c.origin?.startsWith('https://')&&open(c.socket)&&
    (!landing?.slip||landing.done===true)&&
    !p.ride&&!p.passenger&&!p.plan?.fleet&&!p.plan?.attached&&!['cabin','rail'].includes(p.mode)
}

// V8 preserves Sets, aliasing and binary64 coordinates. Rebind the live ephemeris
// singletons used by route logic for identity comparisons after a module restart.
function decode(bytes,world,now){
  check(bytes.length<=limit)
  const data=deserialize(bytes)
  if(data.schema===1&&Number.isSafeInteger(data.expiry)&&data.expiry<=now)return null
  check(data.schema===1&&data.from!==data.to&&[data.to,data.from].includes(world.version)&&
    data.clock===world.clock&&data.features===world.features&&
    Number.isSafeInteger(data.expiry)&&data.expiry>now&&data.expiry<=now+ttl&&
    Array.isArray(data.seats)&&data.seats.length<=16&&data.catalog.length===world.catalog.length)
  const replacements=new Map(),seen=new Set(),ids=new Set(),keys=new Set()
  data.catalog.forEach((b,i)=>{
    const live=world.catalog[i]
    check(b.id===live.id&&b.name===live.name&&b.radius===live.radius&&
      b.pos.length===3&&b.pos.every((v,n)=>v===live.pos[n]))
    replacements.set(b,live)
    replacements.set(b.pos,live.pos)
  })
  function rebind(x){
    if(!x||typeof x!=='object')return x
    if(replacements.has(x))return replacements.get(x)
    if(seen.has(x)||x instanceof Set||ArrayBuffer.isView(x))return x
    seen.add(x)
    for(const k of Object.keys(x))x[k]=rebind(x[k])
    return x
  }
  for(const seat of data.seats){
    const {p,proof,origin}=seat
    check(typeof origin==='string'&&new URL(origin).protocol==='https:'&&
      /^[0-9a-f]{64}$/.test(proof)&&!keys.has(proof)&&Number.isSafeInteger(p.id)&&p.id>0&&!ids.has(p.id)&&
      p.keys instanceof Set&&p.pressed instanceof Set&&Number.isFinite(p.tanHalf)&&
      [p.pos,p.forward,p.up,p.right,p.velocity].every(v=>Array.isArray(v)&&v.length===3&&v.every(Number.isFinite)))
    ids.add(p.id)
    keys.add(proof)
    rebind(p)
    restoreZoom(p)
    p.keys.clear()
    p.pressed.clear()
    p.dx=p.dy=p.lookLeft=0
  }
  return data
}

export function handoff({dir,world,pilots,joinPilot,ready,idle=()=>true,clock=Date.now,canHold=()=>true}){
  if(!dir)return null
  const root=lstatSync(dir)
  check(isAbsolute(dir)&&root.isDirectory()&&(!process.getuid||(root.uid===process.getuid()&&!(root.mode&0o077))))
  const request=join(dir,'request.json'),file=join(dir,'flights.bin'),draft=join(dir,'flights.new')
  const gate=join(dir,'admissions.json'),receipt=join(dir,'receipt.json')
  let phase='open',target,run,until=0,bytes,groupAt=0,claimed=false,approved=true,checkAt=0
  const offers=new Map(),pending=new Map()
  const info=()=>({revision:2,phase,capable:[...pilots].filter(eligible).length,waiting:pending.size,
    ready:!!ready(),claimed,approved,
    ...(target?{target,until}:null)})
  const context=()=>{
    const w=world()
    check(Number.isSafeInteger(w.clock)&&w.clock>0&&typeof w.features==='string'&&typeof w.version==='string')
    return w
  }
  const reset=()=>{
    phase='open'
    bytes=run=target=undefined
    groupAt=until=0
    claimed=false
    approved=true
    offers.clear()
    pending.clear()
  }
  const cancel=()=>{
    if(phase!=='preparing'&&phase!=='held')return false
    for(const c of offers.keys())if(open(c.socket))send(c.socket,{stage:'cancel'})
    reset()
    return true
  }
  const hold=()=>{
    try{
      const w=context(),seats=[]
      for(const [c,offer] of offers){
        check(eligible(c)&&offer.ack&&pilots.has(c))
        seats.push({p:savedState(c.p),origin:c.origin,proof:offer.proof})
      }
      const at=clock()
      const whole=()=>serialize({schema:1,from:w.version,to:target,clock:w.clock,features:w.features,run,approved,
        catalog:w.catalog,seats,expiry:at+ttl})
      try{bytes=whole()}catch{
        for(const s of seats){s.p=soundState(s.p);check(s.p)}
        bytes=whole()
      }
      decode(bytes,w,at)
      phase='held'
      until=at+6000
      for(const c of offers.keys())send(c.socket,{stage:'held'})
    }catch{cancel()}
  }
  function publish(path,data){
    writeFileSync(path+'.new',JSON.stringify(data),{mode:0o600,flush:true})
    renameSync(path+'.new',path)
  }
  function command({action,id,to,expires,supervised=false}){
    const at=clock()
    check(Number.isSafeInteger(expires)&&expires>=at&&expires<=at+15000&&
      typeof id==='string'&&/^[a-zA-Z0-9_-]{8,64}$/.test(id))
    if(action==='gate'||action==='prepare'){
      check(phase==='open'&&ready()&&canHold()&&!existsSync(file)&&!existsSync(draft)&&[...pilots].every(eligible)&&
        typeof to==='string'&&/^[\w.-]{1,80}$/.test(to)&&to!==context().version)
      if(action==='gate'){
        // Check the roster and close primary admissions on the same event-loop
        // turn. Survive worker changes, gateway restart and a coordinator loss.
        check(pilots.size===0&&idle()&&!existsSync(gate))
        publish(gate,{id,from:context().version,to})
        phase='maintenance'
        run=id
        target=to
        return
      }
      check(offers.size===0&&pilots.size>0)
      approved=!supervised
      phase='preparing'
      run=id
      target=to
      until=at+4000
      try{
        for(const c of pilots){
          const key=randomBytes(32).toString('base64url')
          offers.set(c,{proof:digest(key),ack:false})
          send(c.socket,{stage:'prepare',key})
        }
      }catch(error){cancel();throw error}
      return
    }
    check(run===id)
    if(action==='release'){
      check(phase==='maintenance'&&pilots.size===0&&ready())
      unlinkSync(gate)
      reset()
      return
    }
    if(action==='accept'){
      check(phase==='restoring'&&!approved&&!claimed&&ready()&&until>at)
      approved=true
      return
    }
    if(action==='abort'){check(cancel());return}
    check(action==='commit'&&phase==='held'&&to===target&&until>at&&ready()&&
      [...offers.keys()].every(c=>pilots.has(c)&&open(c.socket))&&!existsSync(file))
    const {expiry}=decode(bytes,context(),at)
    let writing=false
    try{
      check(!existsSync(draft))
      writing=true
      writeFileSync(draft,bytes,{flag:'wx',mode:0o600,flush:true})
      renameSync(draft,file)
    }catch(error){
      if(writing&&existsSync(draft))unlinkSync(draft)
      cancel()
      throw error
    }
    // Never reopen the old process after ownership has passed to its successor.
    phase='committed'
    until=expiry
    bytes=undefined
    for(const c of offers.keys())c.socket.close(1012,'Release ready')
    offers.clear()
  }
  function signal(){
    let msg,ok=false
    try{
      const s=lstatSync(request)
      check(s.isFile()&&s.size<=1024)
      const raw=readFileSync(request,'utf8')
      unlinkSync(request)
      msg=JSON.parse(raw)
      if(msg.from!==undefined)check(msg.from===context().version)
      command({...msg,supervised:msg.sequence!==undefined})
      ok=true
    }catch{console.warn('Flight transfer command declined')}
    if(Number.isSafeInteger(msg?.sequence)){
      try{publish(receipt,{id:msg.id,sequence:msg.sequence,phase,ok})}
      catch{console.warn('Flight transfer receipt unavailable')}
    }
  }
  function packet(c,msg){
    if(msg.handoff===1)c.handoff=1
    const offer=offers.get(c)
    if(!offer)return phase==='committed'
    if(phase==='preparing'&&!offer.ack&&validKey(msg.hold)&&digest(msg.hold)===offer.proof){
      offer.ack=true
      if([...offers.values()].every(o=>o.ack))hold()
      return true
    }
    return phase==='held'
  }
  function attach(socket,origin){
    const timeout=setTimeout(()=>socket.terminate(),3000).unref()
    socket.on('error',()=>socket.terminate())
    socket.once('close',()=>clearTimeout(timeout))
    const first=(data,binary)=>{
      clearTimeout(timeout)
      try{
        check(!binary&&data.length<=256&&clock()<until)
        const msg=JSON.parse(data)
        check(validKey(msg.resume)&&typeof msg.pause==='boolean')
        const seat=pending.get(digest(msg.resume))
        check(seat&&seat.origin===origin&&!open(seat.socket))
        seat.socket=socket
        seat.pause=msg.pause
        socket.off('message',first)
        socket.on('message',unexpected)
      }catch{socket.close(1008,'Flight unavailable')}
    }
    socket.on('message',first)
  }
  function unexpected(){this.terminate()}
  function step(){
    const at=clock()
    // A service-private mailbox avoids signalling an uninstrumented process
    // during the first boot or after an operator transport failure.
    if(at>=checkAt){checkAt=at+100;if(existsSync(request))signal()}
    if(phase==='preparing'||phase==='held'){
      if(at>=until||[...offers.keys()].some(c=>!pilots.has(c)||!open(c.socket)))cancel()
      return
    }
    if(phase!=='restoring')return
    const pairs=[...pending.values()].filter(s=>open(s.socket))
    if(at>=until){
      if(!claimed)drop(file)
      for(const s of pairs)s.socket.close(1008,'Flight expired')
      reset()
      return
    }
    if(!approved||!pairs.length||!ready())return
    if(!groupAt)groupAt=at+1500
    if(at<groupAt&&pairs.length!==pending.size)return
    // Wait for the whole formation when possible. A suspended tab may return
    // later. Remove the checkpoint before any restored pilot can be ticked.
    if(!claimed){drop(file);claimed=true}
    for(const seat of pairs){
      const {socket,p,pause,origin}=seat
      pending.delete(seat.proof)
      socket.off('message',unexpected)
      joinPilot(socket,origin,p,pause)
      send(socket,{stage:'resumed'})
    }
    if(!pending.size)reset()
  }
  function restore(){
    if(existsSync(gate)){
      check(!existsSync(file)&&lstatSync(gate).isFile())
      const lock=JSON.parse(readFileSync(gate,'utf8'))
      check([lock.from,lock.to].includes(context().version))
      phase='maintenance'
      run=lock.id
      target=lock.to
      return
    }
    if(!existsSync(file))return
    const s=lstatSync(file)
    check(s.isFile()&&s.size<=limit)
    if(clock()-s.mtimeMs>=ttl){unlinkSync(file);return}
    const data=decode(readFileSync(file),context(),clock())
    if(!data?.seats.length){unlinkSync(file);return}
    phase='restoring'
    run=data.run
    approved=data.approved===true
    target=data.to
    until=data.expiry
    for(const seat of data.seats)pending.set(seat.proof,seat)
  }
  return {info,signal,command,packet,attach,step,restore,
    residents:()=>claimed?[...pending.values()]:[],
    get waiting(){return pending.size},
    peers:()=>[...pending.values(),...pilots].map(c=>c.p),
    get admit(){return (phase==='open'||claimed)&&pilots.size+pending.size<16},
    get frozen(){return phase==='held'||phase==='committed'||phase==='maintenance'},
    get busy(){return phase!=='open'},
    get resuming(){return phase==='restoring'}}
}
