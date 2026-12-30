// Optional private render-worker ports. No route secrets appear in camera
// reports, client error telemetry, or URLs constructed by the game server.
import {createHmac,randomBytes,timingSafeEqual} from 'node:crypto'
import {existsSync,readFileSync} from 'node:fs'
const ticket=(key,name)=>createHmac('sha256',Buffer.from(key,'hex')).update(name).digest()
export function pass(key,now=Date.now()){
  const id=randomBytes(16)
  const name=id.toString('hex')+'.'+(now+13500)
  return {id,proof:name+'.'+ticket(key,name).toString('base64url')}
}
export function admitProof(key,proof,used,now=Date.now()){
  if(typeof proof!=='string'||!/^[a-f0-9]{32}\.[0-9]{13}\.[\w-]{43}$/.test(proof))return null
  const [hex,stamp,h]=proof.split('.'),time=Number(stamp)
  if(time<now||time>now+22000||used.has(hex)||used.size>=512)return null
  const sig=Buffer.from(h,'base64url')
  if(sig.length!==32||!timingSafeEqual(sig,ticket(key,hex+'.'+stamp)))return null
  used.set(hex,time)
  return hex
}
const ports='keys/egress.json'
let fleet
export function preparePorts(c,cfg,workers){
  if(!cfg.egress||!c.toWorker||c.noWorker||!c.regionMux||!workers.length||workers.length>24)return null
  if(cfg.regionDepth!==1||cfg.regionLead)return null
  if(!fleet&&existsSync(ports))fleet=JSON.parse(readFileSync(ports))
  if(!fleet)return null
  const links=[],tokens=new Map()
  for(const n of workers){
    const p=fleet[n.id]
    if(!n.egress||!p||!/^[a-f0-9]{64}$/.test(p.key))return null
    const u=new URL(p.url)
    if(u.protocol!=='https:'||!u.hostname.endsWith('.on.boat.dev')||!u.searchParams.get('_token'))return null
    const {id,proof}=pass(p.key)
    links.push({worker:n.id,url:p.url,proof})
    tokens.set(n.id,id)
  }
  return {links,tokens,live:false,served:0,bytes:0,fallback:0}
}
// A compact routing preamble follows the camera, tiles and encoder settings.
// It goes only to the CPU entrusted with this particular pilot's view.
export function preambles(direct,players,early){
  if(!direct?.some(d=>d.emit))return null
  const parts=[]
  for(const [index,d] of direct.entries()){
    if(!d.emit){parts.push(Buffer.alloc(4));continue}
    const {id,header,packed}=d.emit
    const packet=Buffer.from(JSON.stringify({header,players,early,index,total:direct.length,packed}))
    if(packet.length<16||packet.length>65536||id.length!==16)throw Error('Worker header size')
    const prefix=Buffer.allocUnsafe(20)
    prefix.writeUInt32LE(packet.length+16)
    id.copy(prefix,4)
    parts.push(prefix,packet)
  }
  return Buffer.concat(parts)
}
