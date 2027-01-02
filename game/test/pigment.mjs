// No browser or drawing VMs needed for these final-pass invariants.
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {compileFunction} from 'node:vm'
const window={}
for(const name of ['mixtures','pigment'])
  compileFunction(readFileSync(new URL('../page/'+name+'.js',import.meta.url),'utf8'),['window'])(window)
const {films,compile,average}=window.periPigment
// Compare every byte with an independent scalar mean. Include byte
// offsets, odd target widths, all sample positions and half-integers.
for(const [w,h] of [[1,1],[13,17],[480,270]])for(const samples of [1,4,8,16]){
  const side=Math.ceil(Math.sqrt(samples)),area=side*side
  const input=new Uint8ClampedArray(4*area*w*h+8).subarray(4,-4)
  const output=new Uint8ClampedArray(4*w*h+8).subarray(4,-4)
  for(let i=0;i<input.length;i++)input[i]=i%4===3?255:((i*i*17+i*31+(i>>4))&255)
  const before=input.slice(),keys=[]
  for(let i=0;i<w*h;i+=3)if(samples>1){
    const q=i/3%area
    if(samples!==8||q!==4)keys.push(area*i+q)
  }
  for(const edges of [[],keys]){
    const picks=new Map(edges.map(key=>[Math.floor(key/area),key%area]))
    average({data:input},{width:w,height:h,data:output},samples,Uint32Array.from(edges))
    assert.deepEqual(input,before)
    for(let y=0;y<h;y++)for(let x=0;x<w;x++){
      const pixel=y*w+x,hit=picks.get(pixel)
      for(let k=0;k<4;k++){
        let sum=0
        for(let v=0;v<side;v++)for(let u=0;u<side;u++){
          const at=v*side+u
          if(hit!==undefined?at!==hit:samples===8&&at===4)continue
          sum+=input[((y*side+v)*w*side+x*side+u)*4+k]
        }
        assert.equal(output[4*pixel+k],Math.round(sum/(hit!==undefined?1:samples)))
      }
    }
  }
}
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
  for(const mode of [0,1,24,36,73,100]){
    const input=original.slice()
    shade({data:input},undefined,mode)
    const p=new Uint32Array(input.buffer)
    for(let i=0;i<p.length;i++){
      const x=i%w,c=p[i]
      assert(x>0&&p[i-1]===c||x+1<w&&p[i+1]===c||p[i-w]===c||p[i+w]===c||
        mode&&(x>0&&(p[i-w-1]===c||p[i+w-1]===c)||x+1<w&&(p[i-w+1]===c||p[i+w+1]===c)))
    }
    if(palette.id&&mode!==24)assert.notDeepEqual(input,data)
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
  const solid=shade({data:data.slice()},undefined,0).data
  shade({data})
  if(solid.every((v,k)=>k%4===3||v===solid[0]))assert.deepEqual(data,solid)
  for(let i=0;i<w*h;i++){
    const now=data[4*i]
    assert(now>=last[i])
    if(now!==last[i])transitions.add(light)
    last[i]=now
  }
}
assert(last.every(x=>x===255))
assert(transitions.size>1)

// Repaint the same two inks at three frequencies. Increasing the gap
// between adjacent transitions must widen the mix on every normal.
// The unpainted reference includes brush variation and cluster repair.
{
  const w=240,h=120,shade=compile({colors:['000000','ffffff']},w,h)
  function band(step,coordinate,inks=[147,172]){
    const src=new Uint8ClampedArray(w*h*4)
    for(let i=0;i<w*h;i++){
      const v=inks[Math.floor(coordinate(i%w,i/w|0)/step)&1]
      src.set([v,v,v,255],i*4)
    }
    const paint=m=>new Uint32Array(shade({data:src.slice()},undefined,m).data.buffer)
    const solid=paint(0)
    return [24,36,100,1,8,16].map(mode=>{
      const ink=paint(mode),reach=mode<=24?4:mode===36?6:step+1
      let count=0
      for(let i=0;i<ink.length;i++){
        if(ink[i]===solid[i])continue
        const x=i%w,y=i/w|0
        let near=false
        for(let v=Math.max(y-reach,0);!near&&v<=Math.min(y+reach,h-1);v++)
          for(let u=Math.max(x-reach,0);u<=Math.min(x+reach,w-1);u++)
            if(solid[v*w+u]!==solid[i]){near=true;break}
        assert(near,'dither in the middle of a solid patch')
        count++
      }
      return count*step/(w*h)
    })
  }
  for(const axis of [(x,y)=>x,(x,y)=>y,(x,y)=>x+y]){
    const tight=band(4,axis),mid=band(10,axis),open=band(18,axis)
    for(const m of [0,1])assert(tight[m]>0&&tight[m]<mid[m]&&mid[m]<open[m])
    assert(open[0]<open[1]&&open[1]<open[2])
    assert(open[3]<open[4]&&open[4]<open[5]&&open[5]<open[0])
    assert.deepEqual(band(18,axis,[0,255]),[0,0,0,0,0,0])
  }
}
