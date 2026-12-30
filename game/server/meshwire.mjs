// Independent solver transport. Every publication has a self-contained
// image. A city receiver can also opt into an exact, acknowledged delta.
import {constants,crc32,zstdCompressSync,zstdDecompressSync} from 'node:zlib'
export const HEADER=144, MAX=32*1024*1024
export const cityCode=c=>c===2?1:Number.isInteger(c)&&c>=6&&c<=9?c-4:0
export const transit=c=>cityCode(c)>0
export const period=c=>transit(c)?.5:c===3||c===4?6.4:c===5?1:0
export function valid(c,n){
  return c===3?n===4922912:c===4?n===6563872:transit(c)?n>=96&&n<=96+28*196608&&(n-96)%28===0:c===5&&n===8288
}
export function outer(h,c){
  if(h.length!==16)throw Error('Missing solver prefix')
  const n=h.readUInt32LE(0),seq=h.readUInt32LE(4),t=h.readDoubleLE(8)
  if(!valid(c,n)||!seq||!Number.isFinite(t)||Math.abs(t-(seq-1)*period(c))>.00001)
    throw Error('Solver sequence or length mismatch')
  return {n,seq,t}
}
export function encode(h,c,raw,session,at=Date.now()){
  const {n,seq,t}=outer(h,c)
  if(raw.length!==n||!session)throw Error('Truncated snapshot')
  if((c===3||c===4)&&(raw.readUInt32LE()!==0x31524941||raw[10]!==c||raw.readUInt32LE(4)!==seq))
    throw Error('Column mismatch')
  if(c===5&&(raw.readUInt32LE()!==0x3154464c||raw.readUInt32LE(4)!==seq||raw.readUInt32LE(8)!==1||
      raw.readUInt32LE(12)!==257||raw.readDoubleLE(16)!==(seq-1)*40))throw Error('Tether snapshot mismatch')
  if(transit(c)&&(raw.readUInt32LE()!==0x31564f4d||raw.readUInt32LE(12)!==cityCode(c)||raw.readUInt32LE(8)!==seq||raw.readUInt32LE(20)*28+96!==n))
    throw Error('Resident count mismatch')
  const z=zstdCompressSync(raw,{params:{[constants.ZSTD_c_compressionLevel]:1}})
  const header=Buffer.alloc(HEADER)
  header.writeUInt32LE(0x314d4953)
  header.writeUInt32LE(c,4);header.writeUInt32LE(seq,8)
  header.writeUInt32LE(session,12);header.writeUInt32LE(n,16)
  header.writeUInt32LE(z.length,20);header.writeDoubleLE(t,24)
  header.writeUInt32LE(crc32(raw),32);header.writeDoubleLE(at,40)
  raw.copy(header,48,0,Math.min(96,n))
  return {header,z,seq}
}
export function describe(header,channel){
  if(header.length!==HEADER||header.readUInt32LE()!==0x314d4953)throw Error('Bad simulation header')
  const c=header.readUInt32LE(4),seq=header.readUInt32LE(8),session=header.readUInt32LE(12)
  const n=header.readUInt32LE(16),size=header.readUInt32LE(20),t=header.readDoubleLE(24)
  const crc=header.readUInt32LE(32),ref=header.readUInt32LE(36),at=header.readDoubleLE(40)
  if(ref&&(!transit(c)||ref!==seq-1))throw Error('Invalid transit anchor')
  if((channel!=null&&c!==channel)||!valid(c,n)||!seq||!session||!size||size>MAX+65536||
    !Number.isFinite(at)||!Number.isFinite(t)||Math.abs(t-(seq-1)*period(c))>.00001)
    throw Error('Incompatible solver identity')
  return {c,seq,session,n,size,t,crc,at,header,ref}
}
export function decode(info,body,prior){
  if(body.length!==info.size)throw Error('Truncated simulation data')
  if(info.ref&&(!prior||prior.session!==info.session||prior.seq!==info.ref||prior.c!==info.c))
    throw Error('Missing transit anchor')
  const image=zstdDecompressSync(body,{maxOutputLength:info.n})
  const data=info.ref?residual(image,prior.raw,true):image
  if(data.length!==info.n||crc32(data)!==info.crc||!data.subarray(0,96).equals(info.header.subarray(48,48+Math.min(96,info.n))))
    throw Error('Bad simulation data')
  return data
}
export const pin=({c,seq,session})=>'flux/'+c+'-'+session+'-'+seq+'.dat'
export const same=(a,b)=>a&&b&&a.c===b.c&&a.session===b.session&&a.seq===b.seq&&a.crc===b.crc
// Pool TLS is a byte stream. Avoid repeated growth copies on large frames.
export function split(size,onHeader,onPayload){
  let h=Buffer.allocUnsafe(size),b=null,done=0
  return chunk=>{
    for(let i=0;i<chunk.length;){
      const target=b||h
      const amount=Math.min(chunk.length-i,target.length-done)
      chunk.copy(target,done,i,i+amount);done+=amount;i+=amount
      if(done!==target.length)continue
      if(b){
        onPayload(h,b);h=Buffer.allocUnsafe(size);b=null
      }else{
        const n=onHeader(h)
        if(n===0)h=Buffer.allocUnsafe(size)
        else if(n>0&&n<=MAX+65536)b=Buffer.allocUnsafe(n)
        else throw Error('Refusing unbounded simulation message')
      }
      done=0
    }
  }
}
// Lossless city transfer. The reference is a prior committed raw frame.
// IDs remain absolute. Subtract the last sample with the same stable ID,
// fold signed differences around zero and transpose each byte plane.
// Reordering, arrivals, removal, angle wrap and signed integer overflow
// are resolved with integer modular arithmetic, without a motion estimate.
export const civicProtocol='peri-commute-v1'
export function difference(frame,raw,prior){
  const current=describe(frame.header)
  if(!transit(current.c)||current.ref||current.seq!==prior.seq+1||current.c!==prior.c||current.session!==prior.session)
    throw Error('Invalid delta source')
  const z=zstdCompressSync(residual(raw,prior.raw),{params:{[constants.ZSTD_c_compressionLevel]:1}})
  if(z.length>=frame.z.length)return null
  const header=Buffer.from(frame.header)
  header.writeUInt32LE(z.length,20)
  header.writeUInt32LE(prior.seq,36)
  return {header,z,seq:current.seq}
}
export function receipt(info){
  const ack=Buffer.allocUnsafe(8)
  ack.writeUInt32LE(info.seq);ack.writeUInt32LE(info.crc,4)
  return ack
}
// Retain the newest three after a disconnect for interpolation. When a
// receiver is caught up, all subscribers share the same compressed delta.
export function selectPacket(history,seq,delta){
  if(!history.length||history.at(-1).seq<=seq)return
  const frame=history.slice(delta?-3:0).find(item=>item.seq>seq)
  return delta&&seq&&frame.seq===seq+1&&frame.delta||frame
}
const zig=x=>(x<<1^x>>31)>>>0
const unzig=x=>x>>>1^-(x&1)
export function residual(current,base,reverse=false,scheme=3){
  const n=(current.length-96)/28,u=(base.length-96)/28
  if(!Number.isInteger(n)||!Number.isInteger(u)||n<0||u<0)throw Error('Missing transit reference')
  if((current.byteOffset|base.byteOffset)&3)throw Error('Unaligned record')
  const out=Buffer.allocUnsafe(current.length)
  current.copy(out,0,0,96)
  const src=reverse?out:current,dst=reverse?current:out
  const p=new Int32Array(src.buffer,src.byteOffset+96,n*7)
  const q=new Int32Array(base.buffer,base.byteOffset+96,u*7)
  const small=new Int16Array(src.buffer,src.byteOffset+96,n*14)
  const old=new Int16Array(base.buffer,base.byteOffset+96,u*14)
  const fields=(scheme&2)!==0
  let j=0
  for(let i=0;i<n;++i){
    const from=i*7
    let at=96+(fields?i:i*28)
    const stride=fields?n:1
    let id
    if(reverse){
      id=(dst[at]|dst[at+stride]<<8|dst[at+2*stride]<<16|dst[at+3*stride]<<24)>>>0
      p[from]=id
    }else{
      id=p[from]>>>0
      dst[at]=id;dst[at+stride]=id>>>8;dst[at+2*stride]=id>>>16;dst[at+3*stride]=id>>>24
    }
    while(j<u&&(q[j*7]>>>0)<id)++j
    const index=j<u&&(q[j*7]>>>0)===id?j*7:-1
    for(let k=1;k<=3;++k){
      at+=4*stride
      const value=index<0?0:q[index+k]
      if(reverse){
        const bits=dst[at]|dst[at+stride]<<8|dst[at+stride*2]<<16|dst[at+stride*3]<<24
        p[from+k]=scheme&1?unzig(bits)+value:bits^value
      }else{
        const bits=scheme&1?zig(p[from+k]-value):p[from+k]^value
        dst[at]=bits;dst[at+stride]=bits>>>8;dst[at+stride*2]=bits>>>16;dst[at+stride*3]=bits>>>24
      }
    }
    at+=4*stride
    for(let k=8;k<14;++k,at+=2*stride){
      const value=index<0?0:old[index*2+k]
      if(reverse){
        const bits=dst[at]|dst[at+stride]<<8
        small[from*2+k]=scheme&1?unzig(bits)+value:bits^value
      }else{
        const delta=small[from*2+k]-value
        const bits=scheme&1?zig(delta<<16>>16):small[from*2+k]^value
        dst[at]=bits;dst[at+stride]=bits>>>8
      }
    }
  }
  return out
}

// Optional control-plane acknowledgement. Only negotiated reporter links
// carry these small heartbeats. One pair describes the public clock, the
// other confirms the report that actually reached the gateway.
export const reporting='peri-receipts-v1',pulseBytes=132
const pulseMagic=0x31534c50
export function pulse(groups,row){
  const b=Buffer.alloc(pulseBytes)
  b.writeUInt32LE(pulseMagic)
  function put(h,i){
    if(!h)return
    const p=(h.c-2)*16+4+i
    b.writeUInt32LE(h.session,p);b.writeUInt32LE(h.seq,p+4)
  }
  for(const g of groups)for(const h of g.active?.parts??[])put(h,0)
  for(const list of row.values())put(list.at(-1),8)
  return b
}
export function feedback(b,c){
  if(b.length!==pulseBytes||b.readUInt32LE()!==pulseMagic||!period(c))
    throw Error('Bad solver acknowledgement')
  const p=(c-2)*16+4
  return {session:b.readUInt32LE(p),seq:b.readUInt32LE(p+4),
          reportedSession:b.readUInt32LE(p+8),reportedSeq:b.readUInt32LE(p+12)}
}
// Progress is measured with local time. No comparison of publisher wall
// clocks, so a slow VM or a clock correction cannot rewind simulation time.
export function catchUp(c,clock){
  const interval=period(c)*1000
  let lagAt=null,outputAt=null,outputSeq=0,outputSession=0,until=0,attempt=0
  return function observe(active,local){
    const t=clock()
    if(!local)return
    const {reportedSeq,reportedSession,seq,session}=active
    // A reporter fault affects every solver. Repair that link before
    // blaming a healthy publisher. Avoid retransmission storms under load.
    if(reportedSeq!==outputSeq||reportedSession!==outputSession){
      outputSeq=reportedSeq;outputSession=reportedSession
      outputAt=null
    }
    const pending=reportedSession!==local.session||reportedSeq<local.seq
    if(!pending)outputAt=null
    else if(outputAt===null)outputAt=t
    else if(t-outputAt>Math.max(5000,interval*2))return 'reporter'
    const same=local.session===session
    const behind=same?seq-local.seq:0
    if(!seq||!same||behind<1){
      lagAt=null
      if(same&&behind<=0)attempt=0
      return
    }
    if(t<until)return
    if(lagAt===null)lagAt=t
    if(t-lagAt<Math.max(3100,interval*1.6))return
    lagAt=null
    until=t+Math.max(8000,interval*4)*2**Math.min(3,attempt++)
    return 'source'
  }
}
