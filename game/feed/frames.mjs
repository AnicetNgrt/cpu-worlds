// CLV4 accepts the optical grid and its negotiated extensions. Differences taken per byte
// plane improve entropy without changing a single optical sample.
import {zstdCompressSync,zstdDecompressSync,constants,crc32} from 'node:zlib'
export const bytes=[695520*4,1843456*4]
export const gusted=bytes[0]+3*161*80*4
export const frozen=gusted+2*321*160*4
export const swells=frozen+321*160*4
export const molten=swells+2*321*160*4
export const boreal=molten+3*2049*6*4
export const maritime=boreal+4+12*161*80*4
export const extended=bytes[1]+2049*1024*4
export const flashBytes=17*4+24**3+12**3+6**3+96*8
export const radiant=extended+flashBytes*32
export const transported=radiant+4+3*513*256*4
export const precipitating=transported+193*40*6*4
export const circulating=precipitating+3*513*256*4
export function validSize(i,n){return (i===0||i===1)&&(bytes[i]===n||i===0&&(n===gusted||n===frozen||n===swells||n===molten||n===boreal||n===maritime)||i===1&&(n===extended||n===radiant||n===transported||n===precipitating||n===circulating))}
export const magic=0x34564c43
export const headerSize=48
export const key=(i,n)=>'aircache/air-'+i+'-'+n+'.bin'
export function encode(head,raw,id,prior){
  const n=raw.length,w=n/4
  const p=Buffer.allocUnsafe(n)
  if(!validSize(head.readUInt32LE(4),n)||head.readUInt32LE(12)!==n)throw Error('Invalid volume shape')
  if(prior&&prior.raw.length!==n)throw Error('Cannot delta different grids')
  const base=prior?.raw
  for(let b=0;b<4;b++){
    let j=w*b
    if(base)for(let k=b;k<n;k+=4)p[j++]=raw[k]-base[k]
    else for(let k=b;k<n;k+=4)p[j++]=raw[k]
  }
  const body=zstdCompressSync(p,{params:{[constants.ZSTD_c_compressionLevel]:2}})
  const h=Buffer.alloc(headerSize)
  head.copy(h,0,0,32)
  h.writeUInt32LE(id,8)
  h.writeUInt32LE(body.length,32)
  h.writeUInt32LE(prior?.id||0,36)
  h.writeUInt32LE(crc32(raw),40)
  return Buffer.concat([h,body])
}
export function check(h,channel){
  const n=h.readUInt32LE(32),size=h.readUInt32LE(12)
  if(h.readUInt32LE()!==magic||h.readUInt32LE(4)!==channel||!h.readUInt32LE(8)||
     !validSize(channel,size)||n<=0||n>size*1.3||
     h.readUInt32LE(28)<1000||h.readUInt32LE(28)>60000)throw Error('Invalid solver snapshot')
  return n
}
export function decode(h,body,prior){
  const i=h.readUInt32LE(4),id=h.readUInt32LE(8),base=h.readUInt32LE(36)
  if(body.length!==check(h,i)||base&&prior?.id!==base)throw Error('Missing reference volume')
  const n=h.readUInt32LE(12)
  if(base&&prior.raw.length!==n)throw Error('Wrong grid size for reference volume')
  const p=zstdDecompressSync(body,{maxOutputLength:n})
  if(p.length!==n)throw Error('Volume dimensions changed')
  const raw=Buffer.allocUnsafe(n)
  for(let b=0;b<4;b++){
    let j=(n/4)*b
    if(base)for(let k=b;k<n;k+=4)raw[k]=p[j++]+prior.raw[k]
    else for(let k=b;k<n;k+=4)raw[k]=p[j++]
  }
  if(h.readUInt32LE(40)!==crc32(raw))throw Error('Unexpected air mass')
  return {raw,id}
}
// A periodic volume can trickle in indefinitely without tripping a socket
// idle timeout. Replace only that channel, and allow time for full recovery
// if the link is inherently slow. All timings are local monotonic deltas.
export function lagWindow(clock){
  let consecutive=0,after=-Infinity,resets=0
  return {
    finish(period,elapsed){
      consecutive=elapsed>period*1.35?consecutive+1:0
      if(elapsed<period*.87)resets=0
      if(clock()<after||consecutive<2&&elapsed<period*3.1)return false
      after=clock()+Math.min(240000,period*10*2**Math.min(resets++,4))
      consecutive=0
      return true
    },
    ceiling(period){return clock()<after?0:Math.ceil(3.2*period)}
  }
}

// A steadily lagging subscriber can finish each delta in under one period
// and still follow a stale stream forever. Measure age against committed
// simulation steps in the control echo. No host wall-clock synchronization.
// Retry only when an entire additional publication has been missed.
export function catchUp(clock){
  let behind=null,retryAfter=0,streak=0,count=0,worst=0
  return {
    observe(goal,last,period){
      if(!goal||!last||period<1000||period>60000)return false
      const t=clock(),steps=(goal-last)|0
      if(steps<=0){behind=null;streak=0;return false}
      worst=Math.max(worst,steps)
      if(t<retryAfter)return false
      if(behind==null){behind=t;return false}
      if(steps<16||t-behind<period*.32)return false
      retryAfter=t+period*Math.min(36,5*2**streak)
      ++count;streak=Math.min(3,streak+1);behind=null
      return true
    },
    count(){return count},
    worst(){return worst}
  }
}
