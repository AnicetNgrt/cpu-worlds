// The operator owns the signing key. The gateway only needs the public
// key and the signed release reports. One challenge is valid per process
// and per command. Identical deliveries get a fresh view of the same
// decision, including after an automatic fallback.
import {randomBytes,verify,sign,createPublicKey} from 'node:crypto'
import {createServer,createConnection} from 'node:net'
import {lstatSync,realpathSync,chmodSync,unlinkSync} from 'node:fs'
import {resolve,join} from 'node:path'

const prefix='perihelion/renderer-handoff/v1\n'
const limit=256*1024
const methods=new Set(['prepare','refresh','take','back','cancel'])
const check=(condition,why)=>{if(!condition)throw Error(why)}
const match=(s,regex)=>typeof s==='string' && regex.test(s)
const pin=s=>match(s,/^[a-f0-9]{64}$/)
const positive=x=>Number.isSafeInteger(x)&&x>0
const nonce=()=>randomBytes(24).toString('hex')
const bytes=s=>Buffer.from(prefix+s,'utf8')

export function authorize(privateKey,challenge,operation,payload) {
  check(privateKey.type==='private'&&privateKey.asymmetricKeyType==='ed25519','operator key type')
  check(methods.has(operation),'invalid operation')
  const {audience,token,sequence}=challenge
  const body=JSON.stringify({audience,token,sequence,operation,payload})
  check(Buffer.byteLength(body)<limit,'oversized command')
  return {body,signature:sign(null,bytes(body),privateKey).toString('base64')}
}

export class ReleaseOperator {
  #public
  #id
  #api
  #next=1
  #token=nonce()
  #last=null
  #observe
  constructor({publicKey,audience,handoff,observe}) {
    const key=publicKey?.type==='public'?publicKey:createPublicKey(publicKey)
    check(key.type==='public'&&key.asymmetricKeyType==='ed25519','operator verification key')
    check(match(audience,/^[A-Za-z0-9_-]{1,63}$/),'invalid operator target')
    this.#public=key
    this.#id=audience
    this.#api=handoff
    this.#observe=observe
  }
  status(){
    return {challenge:{audience:this.#id,token:this.#token,sequence:this.#next},
      route:this.#observe?{...this.#api.status(),roles:this.#observe()}:this.#api.status()}
  }
  apply(packet) {
    const {body,signature}=packet??{}
    check(typeof body==='string'&&Buffer.byteLength(body)<limit&&
          match(signature,/^[A-Za-z0-9+/]{86}==$/),'invalid request')
    const sig=Buffer.from(signature,'base64')
    check(sig.length===64&&sig.toString('base64')===signature&&
          verify(null,bytes(body),this.#public,sig),'untrusted command')
    if(this.#last===body)return this.status()
    const {audience,token,sequence,operation,payload}=JSON.parse(body)
    check(audience===this.#id&&token===this.#token&&sequence===this.#next,'obsolete command')
    check(methods.has(operation)&&payload&&typeof payload==='object'&&!Array.isArray(payload),
          'invalid operation')
    // Consume this nonce even on a validation error. An operation which
    // failed can never be replayed against a later version of the game.
    const next=nonce()
    this.#next++
    this.#token=next
    this.#last=null
    if(operation==='prepare')this.#api.prepare(payload.base,payload.next)
    else if(operation==='refresh')this.#api.refresh(payload.report)
    else {
      const current=this.#api.status()
      const {epoch,from,image}=payload
      check(positive(epoch)&&current.epoch===epoch&&pin(from)&&current.active?.image===from,
            'active release changed')
      check(pin(image)&&image!==from,'invalid target')
      if(operation==='back'){
        check(current.previous?.image===image,'wrong fallback')
        this.#api.back(epoch)
      }else if(operation==='cancel'){
        check(current.pending?.image===image,'no such pending action')
        this.#api.cancel(image,epoch)
      }else{
        check(current.prepared===image,'wrong pending release')
        this.#api.take(image,epoch)
      }
    }
    this.#last=body
    return this.status()
  }
}

function pathFor(folder) {
  const name=resolve(folder)
  const st=lstatSync(name)
  check(st.isDirectory()&&st.uid===process.getuid()&&!(st.mode&0o077)&&
    realpathSync(name)===name,'operator directory must be private')
  const address=join(name,'renderer.sock')
  check(Buffer.byteLength(address)<104,'socket path too long')
  return address
}

function channel(sock,deliver,drop){
  let pending=Buffer.alloc(0),settled=false
  const done=fn=>value=>{
    if(settled)return
    settled=true
    clearTimeout(watch)
    fn(value)
  }
  const fail=done(drop),receive=done(deliver)
  const watch=setTimeout(()=>fail(Error('control message expired')),3000)
  watch.unref()
  sock.on('error',fail)
  sock.on('end',()=>fail(Error('incomplete control message')))
  sock.on('close',()=>fail(Error('control socket closed')))
  sock.on('data',part=>{
    if(settled)return
    if(pending.length+part.length>limit)return fail(Error('oversized envelope'))
    pending=Buffer.concat([pending,part])
    const stop=pending.indexOf(10)
    if(stop<0)return
    if(stop!==pending.length-1)return fail(Error('extra control input'))
    let command
    try {command=JSON.parse(pending.subarray(0,stop))}
    catch{return fail(Error('invalid control message'))}
    receive(command)
  })
}

// A crash can strand a socket inode. Confirm that there is no listener,
// and compare the inode a second time before reclaiming precisely that
// one private socket. A live owner is never disconnected or replaced.
function retireSocket(file) {
  let st
  try {st=lstatSync(file)}
  catch(e){if(e.code==='ENOENT')return Promise.resolve();throw e}
  check(st.isSocket()&&st.uid===process.getuid()&&st.nlink===1,'unexpected operator endpoint')
  return new Promise((ok,fail)=>{
    const peer=createConnection(file)
    peer.setTimeout(800,()=>{peer.destroy();fail(Error('existing operator socket'))})
    peer.once('connect',()=>{peer.destroy();fail(Error('operator already running'))})
    peer.once('error',e=>{
      peer.destroy()
      if(e.code==='ENOENT')return ok()
      if(e.code!=='ECONNREFUSED')return fail(e)
      try{
        const next=lstatSync(file)
        check(next.isSocket()&&next.ino===st.ino&&next.dev===st.dev,
              'operator socket was replaced')
        unlinkSync(file)
        ok()
      }catch(error){fail(error)}
    })
  })
}

export function endpoint(folder,operator) {
  const file=pathFor(folder)
  const server=createServer(socket=>{
    socket.setTimeout(4000,()=>socket.destroy())
    function send(data){socket.end(JSON.stringify(data)+'\n')}
    channel(socket,command=>{
      try{
        const result=command==='status'?operator.status():operator.apply(command)
        send({ok:true,result})
      }catch(e){send({ok:false,problem:String(e.message).slice(0,150)})}
    },()=>socket.destroy())
  })
  server.maxConnections=8
  return retireSocket(file).then(()=>new Promise((ok,fail)=>{
    server.once('error',fail)
    server.listen(file,()=>{
      try{chmodSync(file,0o600);ok(server)}
      catch(e){server.close();fail(e)}
    })
  }))
}

export function request(folder,packet='status') {
  return new Promise((ok,fail)=>{
    const wire=JSON.stringify(packet)+'\n'
    check(Buffer.byteLength(wire)<=limit,'oversized envelope')
    const socket=createConnection(pathFor(folder))
    channel(socket,reply=>{
      socket.destroy()
      if(reply?.ok===true)ok(reply.result)
      else fail(Error(reply?.problem||'missing reply'))
    },e=>{socket.destroy();fail(e)})
    socket.once('connect',()=>socket.write(wire))
  })
}
