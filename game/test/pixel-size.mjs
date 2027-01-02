import assert from 'node:assert/strict'
import {requestPixels, raster, edgeSamples} from '../server/pixel-size.mjs'
import {Dealer} from '../server/deal.mjs'
import {watch,mapped} from '../server/loadmap.mjs'

const cfg={w:1920,h:1080}, pilot={}, other={}
const at=t=>raster(pilot,cfg,t)
assert.equal(at(0),cfg)
requestPixels(pilot,480)
assert.deepEqual(at(0),{w:480,h:270})
assert.equal(raster(other,cfg,0),cfg)
for(const bad of [null,false,'320',[],{},-1,2048,241,NaN,Number.MAX_SAFE_INTEGER]){
  requestPixels(pilot,bad)
  assert.equal(at(251).w,480)
}
requestPixels(pilot,640)
assert.equal(at(300).w,640)
requestPixels(pilot,192)
requestPixels(pilot,320)
assert.equal(at(450).w,640)
assert.equal(at(550).w,320)
requestPixels(pilot,0)
assert.equal(at(800),cfg)

for(const w of [1920,1280,960,768,640,480,384,320,192]){
  const c={}
  requestPixels(c,w)
  const frame=raster(c,cfg,1)
  assert.equal(frame.w,w)
  assert.equal(frame.h*16,9*w)
  assert.equal(w%16,0)
  assert.equal(frame.h%2,0)
  let map
  watch(3,packet=>map=packet.loadMap)
  mapped(3,[{x:w/2,y:0,w:w/2,h:frame.h,ms:32,vm:2}],()=>8,w,frame.h)
  watch(3,null)
  assert.deepEqual(map.parts[0].cells,[960,0,960,1080,320,2])
  const grid=Buffer.from(map.heat.data,'base64')
  assert.equal(grid.at(-1),255)
  assert.equal(grid[14],0)
  assert.equal(grid[15],255)
}

// Only the supported output sizes may trigger a larger camera. A slider
// movement at the same size must not restart the video encoder.
for(const n of [1,4,8,16])for(const output of [192,320,384,480,640,960]){
  const c={},w=output*Math.ceil(Math.sqrt(n)),h=w*9/16
  for(const percent of [1,10,79,100]){
    requestPixels(c,w,n,percent)
    const v=raster(c,cfg,percent)
    assert.deepEqual(v,{w,h,pixelSamples:n,edgePercent:n===1?0:percent})
    if(n===1)continue
    const count=101,take=Math.ceil(count*percent/100)
    const selected=Buffer.alloc(take*4,7),light=Buffer.of(8,1,3)
    const coded={lights:Buffer.concat([Buffer.alloc(4),selected,light])}
    coded.lights.writeUInt32LE(count)
    const head={...v}
    assert.deepEqual(edgeSamples(head,coded),selected)
    assert.deepEqual(coded.lights,light)
    assert.equal(head.edgeCount,count)
    assert.throws(()=>edgeSamples(head,{lights:Buffer.of(255,255,255,0)}))
  }
  requestPixels(c,0)
  assert.equal(raster(c,cfg,600),cfg)
}
for(const invalid of [[3840],[960,2],[3840,4],[3840,'16'],[3840,16,101],[960,4,0],[960,4,NaN],[960,4,2.5],['960',4,10]]){
  const c={}
  requestPixels(c,...invalid)
  assert.equal(raster(c,cfg,0),cfg)
}

// Check the actual message delivered to the dealer. The header visible in
// the browser alone cannot tell us what the workers were asked to draw.
{
  const dealer=new Dealer(process.execPath,['-e','process.stdin.resume()'],{})
  try{
    let packet
    dealer.child.stdin.write=bytes=>{packet=bytes;return true}
    for(const n of [1,4,8,16])for(const percent of [1,10,100])for(const still of [false,true]){
      const side=Math.ceil(Math.sqrt(n)),c={}
      requestPixels(c,480*side,n,percent)
      const view={...raster(c,cfg,0),still,quality:99,most:7}
      assert(dealer.see(2,35,view,Buffer.of(3),Buffer.of(4)))
      assert.equal(packet.readUInt32LE(12),35)
      assert.equal(packet.readUInt16LE(16),480*side)
      assert.equal(packet.readUInt16LE(18),270*side)
      const flags=packet.readUInt16LE(24)
      assert.equal(flags&1,Number(still))
      assert.equal(flags>>1&7,n===1?0:side)
      assert.equal(flags>>4,n===1?0:percent)
      assert.deepEqual(packet.subarray(28),Buffer.of(3,4))
    }
  }finally{dealer.close()}
}
