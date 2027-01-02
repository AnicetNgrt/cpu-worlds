// No browser or drawing VMs needed for these final-pass invariants.
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {runInNewContext} from 'node:vm'
const window={}
runInNewContext(readFileSync(new URL('../page/pigment.js',import.meta.url),'utf8'),{window})
const {films,compile}=window.periPigment
function check(palette){
  const w=256,h=108,shade=compile(palette,w,h)
  const data=new Uint8ClampedArray(w*h*4)
  for(let i=0;i<w*h;i++){
    const x=i%w,y=i/w|0
    data.set([x,y<32?x:255-x,y<32?x:(y*x)%256,255],i*4)
  }
  const original=data.slice()
  shade({data})
  const allowed=new Set(palette.colors.map(s=>parseInt(s,16)))
  const used=new Set()
  for(let i=0;i<data.length;i+=4){
    const c=data[i]*65536+data[i+1]*256+data[i+2]
    assert.equal(data[i+3],255)
    assert(allowed.has(c))
    used.add(c)
  }
  const next=original.slice()
  shade({data:next})
  assert.deepEqual(next,data)
  if(allowed.size>1)assert(used.size>1)
}
for(const film of films)check(film)
check({colors:['ffffff']})
check({colors:['ffffff','000000']})
check({colors:['f8e1ae','235577','100f26','73c49e','73c49e']})
check({colors:Array.from({length:512},(_,n)=>(n*32749%16777216).toString(16).padStart(6,'0'))})
// A two-ink ramp has only one transition on any fixed phase of the dither.
const data=new Uint8ClampedArray(256*8*4)
for(let i=0;i<data.length;i+=4){const x=i/4%256;data.set([x,x,x,255],i)}
compile({colors:['ffffff','000000']},256,8)({data})
for(let phase=0;phase<8;phase++){
  let last=0
  for(let i=phase;i<256;i+=8){assert(data[4*i]>=last);last=data[4*i]}
  assert.equal(last,255)
}
