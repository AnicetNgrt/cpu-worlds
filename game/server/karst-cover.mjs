import {solid} from './plate-store.mjs'
import {incision} from './incision.mjs'
import {rivers} from './trunks.mjs'
import {closeSync,fstatSync,openSync,readFileSync,readSync} from 'node:fs'
import {dirname,join} from 'node:path'
// Share of limestone at a place: 0 none, 1 all. From the list of regions in PERI_KARST
// (<folder>/karst.pkl) and nothing else: no loading state, no cache. Without the list it is 0
// everywhere. render/karst-cover.hpp gives the same bits; keep both in step.
const model=1                                                 // as in render/karst-cover.hpp
const {imul}=Math,need=ok=>{if(!ok)throw Error('PERI_KARST schema or data mismatch')},hex=v=>v.toString(16).padStart(8,'0')
function fnv(w,h=0x811c9dc5){for(let i=0;i<w.length;i++)h=imul(h^w[i],0x01000193);return h>>>0}
const all=[];let sum=0
function load(path){
  const b=readFileSync(path);need(b.length>=256&&b.length%4===0)
  const h=new Uint32Array(b.buffer.slice(b.byteOffset,b.byteOffset+b.length)),R=new Float32Array(h.buffer),I=new Int32Array(h.buffer)
  need(h[0]===0x314c4b50&&h[1]===1&&h[2]>0&&h[3]>0&&h[3]<=64&&h.length===32+32*h[3]&&fnv(h.subarray(32))===h[9])
  // Another crust, incision or river map would leave rock in a river.
  need(solid&&h[4]===solid.check&&incision&&h[5]===incision.check&&rivers&&h[6]===rivers.check)
  let digest=fnv(h,fnv([model]))
  for(let k=0;k<h[3];k++){
    const o=32+32*k,q=h.subarray(o,o+32),fd=openSync(join(dirname(path),`karst-${hex(q[11])}.kct`),'r')
    try{
      const read=(a,at)=>{const b=new Uint8Array(a.buffer,a.byteOffset,a.byteLength);let n=0;while(n<b.length){const m=readSync(fd,b,n,b.length-n,4*at+n);need(m>0);n+=m}return a}
      const size=fstatSync(fd).size/4;need(size===q[12]&&size>64);const w=read(new Uint32Array(64),0)
      need(w[0]===0x3254434b&&w[1]===1&&w[2]===h[4]&&w[3]===h[5]&&w[4]===h[6]&&w[5]===q[11]&&w[24]===h[7]&&size===64+w[39])
      for(let a=0;a<11;a++)need(w[6+a]===q[a])
      const plain=w[17]**2,n=w[19];need(w[17]>4&&w[17]<4096&&n>4&&n<16384&&64+plain+n*n<=size)
      // All of the file is checked, a megabyte at a time; only the shares are kept.
      let c=0x811c9dc5;const part=new Uint32Array(1<<18);for(let at=64;at<size;at+=part.length)c=fnv(read(part.subarray(0,Math.min(part.length,size-at)),at),c)
      need(c===w[5]);digest=fnv(w,digest)
      all.push({at:[...I.subarray(o,o+3)],e:[...R.subarray(o+3,o+6)],f:[...R.subarray(o+6,o+9)],half:.5*R[o+9],reach:R[o+13],n,share:read(new Float32Array(n*n),64+plain)})
    }finally{closeSync(fd)}
  }
  sum=digest
}
if(process.env.PERI_KARST)load(process.env.PERI_KARST)
export const enabled=()=>all.length>0
export const digest=()=>sum
// x, y, z: metres from the centre of the planet, on the sphere of radius 1e7, as a drainage node
// holds them. watershed.mjs calls this.
export function limestoneCover(x,y,z){
  for(const r of all){
    const a=x-r.at[0],b=y-r.at[1],c=z-r.at[2];if(!(a*a+b*b+c*c<r.reach*r.reach))continue
    const {e,f}=r;let u=(a*e[0]+b*e[1]+c*e[2]+r.half)/32,v=(a*f[0]+b*f[1]+c*f[2]+r.half)/32;const n=r.n,g=r.share,top=n-1.01
    u=u<top?u:top;v=v<top?v:top;u=0>u?0:u;v=0>v?0:v
    const i=u|0,j=v|0,s=u-i,t=v-j,k=j*n+i
    const p=g[k]+(g[k+1]-g[k])*s,q=g[k+n]+(g[k+n+1]-g[k+n])*s;let w=p+(q-p)*t
    w=w<0?0:w>1?1:w;return w*w*(3-2*w)
  }
  return 0
}
