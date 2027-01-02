// No browser or drawing VMs needed for these final-pass invariants.
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {compileFunction} from 'node:vm'
const window={}
for(const name of ['mixtures','pigment'])
  compileFunction(readFileSync(new URL('../page/'+name+'.js',import.meta.url),'utf8'),['window'])(window)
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
  for(const mode of [0,1,2]){
    const input=original.slice()
    shade({data:input},undefined,mode)
    const p=new Uint32Array(input.buffer)
    for(let i=0;i<p.length;i++){
      const x=i%w,c=p[i]
      assert(x>0&&p[i-1]===c||x+1<w&&p[i+1]===c||p[i-w]===c||p[i+w]===c)
    }
    if(palette.id&&mode!==1)assert.notDeepEqual(input,data)
  }
}
for(const film of films)check(film)
check({colors:['ffffff']})
check({colors:['ffffff','000000']})
check({colors:['f8e1ae','235577','100f26','73c49e','73c49e']})
check({colors:Array.from({length:512},(_,n)=>(n*32749%16777216).toString(16).padStart(6,'0'))})
// Vary the light at fixed locations. Each point in a two-ink print should
// switch just once. The brush need not repeat every eight pixels.
const w=57,h=32,data=new Uint8ClampedArray(w*h*4),last=new Uint8Array(w*h)
const shade=compile({colors:['ffffff','000000']},w,h)
const transitions=new Set()
for(let light=0;light<256;light++){
  data.fill(light)
  shade({data})
  for(let i=0;i<w*h;i++){
    const now=data[4*i]
    assert(now>=last[i])
    if(now!==last[i])transitions.add(light)
    last[i]=now
  }
}
assert(last.every(x=>x===255))
assert(transitions.size>8)
