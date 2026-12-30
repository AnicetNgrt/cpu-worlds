// Optional, independently ordered transport for complete regional replies.
// Both connections pass the pool's usual mTLS identity check. ALPN makes a
// rolling update safe. No new command bits are put on a legacy connection.
import {phaseProtocol,phaseLength} from './phase.mjs'
export const replyProtocol='peri-worker-2'
export const replyHello=0x33524850
export const copyLimit=256*1024
const historyLimit=4*1024*1024, entryLimit=128
const modes=new Map([[true,2],['guard',2],['patient',1],['waitack',3],['fastack',4]])

// A clean placement should not send indefinitely on both links. Start
// enabled and require repeated evidence that optional replies add no useful
// lead. An isolated slow primary or the end of the quiet period reopens it.
export function replyGate(clock=()=>performance.now()){
  let until=0,misses=0
  const allowed=()=>clock()>=until
  const pair=lead=>{
    if(lead>=5){until=0;misses=0}
    else if(allowed()&&++misses>=2){until=clock()+60000;misses=0}
  }
  const observe=lag=>{if(lag>125&&!allowed()){until=0;misses=0}}
  return {allowed,pair,observe}
}
let active
export function gatedReply(node,cfg){
  return cfg.replyBackup==='adaptive'&&cfg.regionRequest&&!cfg.replies&&cfg.policy===2&&
    node.replyCapable&&!node.reply?.failed?active:null
}
export function replyMode(node,cfg) {
  if(cfg.replyBackup!=='adaptive')active=null
  if(!cfg.replyBackup||!cfg.regionRequest||cfg.replies||cfg.policy!==2||
      !node.replyCapable||node.reply?.failed)return 0
  if(cfg.replyBackup==='adaptive')return (active??=replyGate()).allowed()?3:0
  return modes.get(cfg.replyBackup)||0
}
function state(node){
  return node.reply??={entries:new Map(),bytes:0,socket:null,failed:false,
    copies:0,early:0,verified:0,late65:0,extraBytes:0,primaryBytes:0,
    receipts:0,ignored:0,mismatches:0,attachments:0,quiet:0,quietBytes:0,active:0}
}
export function attachReply(node,sock,command){
  if(!node?.replyCapable||node.sock.destroyed||node.reply?.failed||
     sock.alpnProtocol!==(node.phaseCapable?phaseProtocol:replyProtocol)||
     !(node.jobs.get(command)?.replyMode||node.reply?.entries.has(command)))return false
  const r=state(node)
  if(r.socket&&r.socket!==sock)r.socket.destroy()
  r.socket=sock
  r.attachments++
  return true
}
export function detachReply(node,sock){
  if(node.reply?.socket===sock)node.reply.socket=null
}
export function replyStats(node){
  const r=node.reply
  if(!r)return {capable:!!node.replyCapable,attached:false}
  const {entries,bytes,socket,...stats}=r
  return {capable:!!node.replyCapable,attached:!!socket,held:entries.size,heldBytes:bytes,...stats}
}

function validCopy(job,pkt){
  const n=pkt.readUInt32LE(8)
  const end=pkt.length-(job.stamped?phaseLength:0)
  if(!job.direct||job.replies||!n||n>4||n!==job.tiles.length||
      end<16+12*n||pkt.length>copyLimit||pkt.readUInt32LE()!==pkt.length)return false
  let pos=16+12*n
  for(let i=0;i<n;++i){
    const len=pkt.readUInt32LE(16+12*i)
    if(len<5||len>end-pos||pkt.readUInt32BE(pos)!==1)return false
    pos+=len
  }
  return pos===end
}
function reserve(r,n){
  if(r.entries.size<entryLimit&&r.bytes+n<=historyLimit)return true
  for(const [id,q]of r.entries){
    // A copy winner must retain its primary's exact bytes until that primary
    // arrives. If the bound is reached, wait for the primary as usual.
    if(q.copy)continue
    r.bytes-=q.data.length
    r.entries.delete(id)
    if(r.entries.size<entryLimit&&r.bytes+n<=historyLimit)return true
  }
  return false
}
function confirm(node,id,r){
  if(!r.socket||r.socket.destroyed||r.failed||node.sock.destroyed||
      node.sock.writableLength>65536)return
  const msg=Buffer.alloc(24)
  msg.writeUInt32LE(0x31524850,0)
  msg.writeUInt32LE(id,4)
  msg.writeUInt32LE(0x41373254,16)
  node.sock.write(msg)
  r.receipts++
}
export function completeReply(node,pkt,copy,consume){
  const id=pkt.readUInt32LE(4),job=node.jobs.get(id)
  if(!copy&&job&&!job.replyMode){
    if(job.replyGate){
      // Skip samples already queued behind another command on this worker.
      const r=state(node)
      r.quiet++;r.quietBytes+=pkt.length
      if(job.unqueued)job.replyGate.observe(performance.now()-job.start-pkt.readUInt32LE(12)*.001)
    }
    return consume(node,pkt)
  }
  const r=state(node),n=pkt.length,q=r.entries.get(id)
  if(copy){r.copies++;r.extraBytes+=n}
  else r.primaryBytes+=n
  if(q){
    if(q.copy===copy){
      if(copy){r.ignored++;return}
      throw Error('Repeated primary result')
    }
    const exact=q.data.equals(pkt)
    r.bytes-=q.data.length
    r.entries.delete(id)
    if(exact){
      r.verified++
      q.gate?.pair(q.copy?performance.now()-q.at:0)
      if(q.copy&&performance.now()-q.at>65)r.late65++
    }else{
      // One completion only. Retire this auxiliary generation if the
      // complete compressed bytes ever disagree.
      r.mismatches++
      r.failed=true
      r.socket?.destroy()
    }
    return
  }
  if(copy){
    if(!job?.replyMode||r.failed){r.ignored++;return}
    if(!validCopy(job,pkt))throw Error('Invalid optional reply')
  }
  const eligible=job?.replyMode&&n<=copyLimit
  const space=eligible&&reserve(r,n)
  if(copy&&!space){r.ignored++;return}
  consume(node,pkt)
  if(job.replyGate)r.active++
  if(space){
    r.entries.set(id,{copy,data:pkt,at:performance.now(),gate:job.replyGate})
    r.bytes+=n
    if(copy)r.early++
  }
  if(eligible&&job.replyMode>=2)confirm(node,id,r)
}
