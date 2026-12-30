// tee.mjs   passes a received stream of states on while it still arrives (world states, weather), so that the weather and model machines need not know the helpers.
// W1's receivers hand every packet to a Tee; one helper (the relay) takes it from there and hands it to the others with a Tee of its own.
// A packet is header + body and either complete in itself (base 0) or a difference to the packet before. A listener who has the base gets the bytes as they come in,
// everybody else gets a complete one afterwards. Nothing here waits for a listener: one that falls behind by more than `most` bytes is cut off and joins again.
import tls from 'node:tls'
import {serve,known} from '../server/helpers.mjs'
export class Tee{
  /** id(h), base(h): what the packet is and what it builds on (0 = nothing). whole(h,raw): a complete packet of this state. */
  constructor({id,base,whole,most=48e6}){Object.assign(this,{id,base,whole,most,clients:new Set(),cur:null,last:null,sent:0,cut:0})}
  write(c,b){if(c.s.destroyed)return;c.s.write(b);this.sent+=b.length;if(c.s.writableLength>this.most){this.cut++;c.s.destroy()}}
  begin(h){const b=Buffer.from(h);this.cur={id:this.id(b),base:this.base(b),parts:[b]};for(const c of this.clients){c.live=!this.cur.base||c.has===this.cur.base;if(c.live)this.write(c,b)}}
  chunk(d){if(!this.cur)return;const b=Buffer.from(d);this.cur.parts.push(b);for(const c of this.clients)if(c.live)this.write(c,b)}
  /** The packet is through and decoded. */
  end(h,raw){
    const cur=this.cur;if(!cur)return;this.cur=null;this.last={id:cur.id,h:Buffer.from(h),raw,full:cur.base?null:Buffer.concat(cur.parts)}
    for(const c of this.clients){if(!c.live)this.write(c,cur.base&&c.has===cur.base?Buffer.concat(cur.parts):this.full());c.has=cur.id;c.live=false}
  }
  /** The source broke off in the middle: whoever got a part of it must start again. */
  abort(){if(!this.cur)return;this.cur=null;for(const c of this.clients)if(c.live)c.s.destroy()}
  full(){return this.last.full??=this.whole(this.last.h,this.last.raw)}
  add(s){
    const c={s,has:0,live:false};if(this.last){this.write(c,this.full());c.has=this.last.id}
    this.clients.add(c);s.on('close',()=>this.clients.delete(c))
  }
}
/** Port that hands a Tee's stream to helpers of the list. Nobody else gets in, no machine of the old numbers either. */
export function hand(tee,port,{key,cert,protocols,dir='::'}){
  const server=serve(tls,{key,cert,ca:Buffer.from(''),ALPNProtocols:protocols,requestCert:true,rejectUnauthorized:true,minVersion:'TLSv1.3',handshakeTimeout:5000},function(s){
    const who=known(s,this,/^node-[1-9]\d*$/)
    if(!who?.helper)return s.destroy()
    s.setNoDelay(true);s.setKeepAlive(true,5000);s.on('error',()=>s.destroy());s.on('data',()=>{})       // receipts are not needed: TCP delivers, a break starts anew
    tee.add(s)
  })
  return server.listen(port,dir)
}
// How long to wait before the next try: a server that ends a connection at once does not know this machine's key (yet). It is asked again after 1 s, then 2, 4, up to 30.
const refusals=new Map()
export function patience(server){
  let begun=null
  return {
    opened(){begun=Date.now()},
    wait(usual){
      const times=begun!==null&&Date.now()-begun<2000?(refusals.get(server)??0)+1:0
      refusals.set(server,times)
      return times?Math.min(30000,1000*2**(times-1)):usual
    }
  }
}
// Several machines hand on the same streams. A program takes all of them from one, and goes to the next when that one is silent, refuses or breaks off:
// then all its streams start again there together. With a single machine it is simply asked again.
export function providers(list){
  const users=new Set();let at=0,since=-Infinity
  return {
    get host(){return list[at%list.length]},
    /** This socket brings a stream from HOST. */
    use(s,host){users.add(s);s.on('close',()=>{users.delete(s);this.failed(host)})},
    failed(host){
      if(list.length<2||host!==this.host||Date.now()-since<3000)return
      at++;since=Date.now();console.warn('Streams come from',this.host,'now,',host,'was silent or broke off')
      for(const s of users)s.destroy()
    }
  }
}
