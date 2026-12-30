/** Two independent reference chains for one camera. A single-use capability
 * is sent inside the authenticated flight connection, never in the URL.
 * Auxiliary sockets can acknowledge decoded frames. They cannot steer.
 */
import {randomBytes} from 'node:crypto'
import {performance} from 'node:perf_hooks'
const now=()=>performance.now()
const offers=new Map()
function cancel(c){
  if(c.ticket){offers.delete(c.ticket);c.ticket=null}
}
export function unlink(c){
  cancel(c)
  if(!c.side)return
  const side=c.side
  c.side=null
  side.pause=true
  side.socket.terminate()
}
export function offer(c,paths,cfg){
  if(!paths||!cfg.native||!cfg.paths||!c.h264||c.codec==='jpeg'||c.videoError)return unlink(c)
  if(c.side||c.ticket||c.socket.readyState!==1)return
  const ticket=randomBytes(24).toString('base64url')
  c.ticket=ticket
  offers.set(ticket,c)
  setTimeout(()=>{if(c.ticket===ticket)cancel(c)},12000).unref()
  c.socket.send(JSON.stringify({join:ticket}))
}
export function attach(socket,acknowledge){
  socket.on('error',()=>socket.terminate())
  const expire=setTimeout(()=>socket.terminate(),8000)
  socket.on('close',()=>clearTimeout(expire))
  let side=null,count=0,from=now()
  socket.on('message',(data,binary)=>{
    const t=now()
    if(t-from>1000){count=0;from=t}
    if(binary||data.length>300||++count>180)return socket.terminate()
    let msg
    try{msg=JSON.parse(data)}catch{return socket.terminate()}
    if(!msg||typeof msg!=='object')return socket.terminate()
    if(!side){
      const owner=offers.get(msg.join)
      if(!owner||owner.side||owner.socket.readyState!==1)return socket.terminate()
      cancel(owner)
      clearTimeout(expire)
      side={owner,socket,p:owner.p,pause:owner.pause,sent:0,ack:0,ackAt:t,waiting:0,
        outstanding:[],codec:'h264',h264:true,path:1,resetLane:true,pong:t}
      owner.side=side
      owner.nextPath=1
      socket.on('close',()=>{
        side.pause=true
        if(owner.side===side)owner.side=null
      })
      socket.on('pong',()=>side.pong=now())
      socket.send(JSON.stringify({paired:true}))
      return
    }
    if(msg.keyframe===true)side.resetLane=true
    acknowledge(side,msg)
  })
}
export function timedOut(c,t){
  const side=c.side
  if(!side)return
  if(t-side.pong>15000)unlink(c)
  else if(t-side.pong>6000)side.socket.ping()
}
// Return at most one camera per deadline. If one path stalls, the second
// continues accepting controls and producing whole, independently valid views.
export function choose(c,available,cfg){
  if(!c.side)return available(c)?c:null
  const first=c.nextPath?c.side:c
  const second=first===c?c.side:c
  let chosen=available(first)?first:cfg.strictPaths?null:available(second)?second:null
  if(chosen||cfg.strictPaths)c.nextPath=(chosen||first)===c?1:0
  return chosen
}
export function clearPath(c){
  c.lane=null
  c.resetLane=true
  c.ack=c.sent
  c.cc=undefined
  c.outstanding.length=0
  c.pending=null
  c.lastImage=null
  if(c.encoder){c.encoder.close();c.encoder=null}
}
