// Frozen Pelagos ground plan. Keep integer lattice addresses, not just
// the 32-bit terrain seeds, which repeat elsewhere on the planet.
import {readFileSync} from "node:fs"
function fold(a,b,c){return (Math.imul(a,501125321)+Math.imul(b,1136930381)+Math.imul(c,1720413743))>>>0}
function readPlan(path){
 const bad=()=>{throw new Error('Rejected PERI_CIV_CLEAR_BOULDERS ground plan')}
 const f=readFileSync(path)
 if(f.length<16||f.toString('latin1',0,8)!=='PCLAST01')bad()
 const n=f.readUInt32LE(8)
 if(n>2000000||f.length!==16+12*n)bad()
 let mask=15
 while(mask<2*n)mask=mask*2+1
 const xyz=new Int32Array(3*(mask+1))
 const used=new Uint8Array(mask+1)
 let digest=2166136261,x=-2000000,y=0,z=0
 for(let k=0;k<n;k++){
  const p=16+12*k,a=f.readInt32LE(p),b=f.readInt32LE(p+4),c=f.readInt32LE(p+8)
  if(Math.max(Math.abs(a),Math.abs(b),Math.abs(c))>1400000||a<x||a===x&&(b<y||b===y&&c<=z))bad()
  x=a;y=b;z=c
  for(const v of [a,b,c])digest=Math.imul(digest^v,16777619)>>>0
  let i=fold(a,b,c)&mask
  while(used[i]) i=(i+1)&mask
  used[i]=1;xyz[3*i]=a;xyz[3*i+1]=b;xyz[3*i+2]=c
 }
 if(f.readUInt32LE(12)!==digest)bad()
 return function hasBlock(a,b,c){
  let i=fold(a,b,c)&mask
  while(used[i]){
   if(xyz[3*i]===a&&xyz[3*i+1]===b&&xyz[3*i+2]===c)return true
   i=(i+1)&mask
  }
  return false
 }
}
export const clearedBoulder=process.env.PERI_CIV_CLEAR_BOULDERS?readPlan(process.env.PERI_CIV_CLEAR_BOULDERS):null

