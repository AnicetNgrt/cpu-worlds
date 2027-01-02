// node benchmark/flights/score-motion-test.mjs
import assert from 'node:assert/strict'
import {score,summarize} from './score-motion.mjs'
import {routes} from './motion.mjs'

const start=12345
function example(id,frames){
  return {id,start,inputs:[[0,0,start-2000],...Array.from({length:101},(_,i)=>[i+1,100*i,start+100*i])],
    shown:frames.map(([seq,at,same])=>[seq,start+at,!!same])}
}
const turn=routes.find(r=>!r.zoom).id,zoom=routes.find(r=>r.zoom).id
const a=example(zoom,[[0,-100],[1,0],[2,250],[2,300],[3,500,true],[51,5100],[52,5300],[52,5600],[101,10300]])
const r=score(a)
assert.deepEqual(r.gaps,[250,4850,200,4700])
assert.deepEqual(r.ages,[150,100,200])
assert.equal(r.fps,.3)
assert.equal(r.stalls,2)
assert.equal(r.excess,9050)
assert.equal(r.nearReversal,4850)
assert.equal(r.settled,300)
assert.equal(r.firstReturn,300)
assert.equal(r.furthest,1)
assert.equal(r.missed,false)
assert.equal(r.lag,0)
assert.equal(summarize([score({...a,driverLag:68})]).lateDrivers,1)
assert.throws(()=>score({...a,driverLag:-1}))
assert.throws(()=>score({...a,inputs:a.inputs.map(([n,t,s])=>[n,n===4?200:t,s])}))
const frozen=score(example(turn,[]))
assert.deepEqual(frozen.gaps,[10000])
assert.equal(frozen.missed,true)
assert.equal(frozen.excess,9750)
assert.equal(summarize([frozen]).ageMs.p95,null)
assert.equal(summarize([frozen]).returnMs.worst,null)
assert.deepEqual(summarize([frozen]).onScreenAgeMs,{p50:5000,p95:9500,p99:9900,worst:10000})
assert.equal(summarize([frozen]).overOneSecondFraction,.9)
assert.equal(summarize([r]).overOneSecondFraction,.79)
const regular=score(example(turn,Array.from({length:9},(_,i)=>[11+10*i,(i+1)*1000])))
assert.deepEqual(summarize([regular]).onScreenAgeMs,{p50:500,p95:950,p99:990,worst:1000})
assert.equal(summarize([regular]).overOneSecondFraction,0)
assert.equal(summarize([regular,frozen]).overOneSecondFraction,.45)
assert.equal(summarize([regular,frozen]).onScreenAgeMs.p95,9000)
const late=example(turn,[[11,1000],[55,10000],[101,10550]])
late.inputs.at(-1)[2]+=90
const b=score(late)
assert.equal(b.missed,true)
assert.equal(b.firstReturn,5000)
assert.equal(b.frames,1)
const all=summarize([r,frozen,b])
assert.equal(all.fps,4/30)
assert.equal(all.missedLegs,2)
assert.equal(all.gapMs.worst,10000)
assert.equal(all.gapMs.p50,4700)
assert.equal(all.lateDrivers,1)
assert.equal(all.noFinal,1)
assert.equal(all.routes,2)
for(const bad of [[[9,100]],[[200,200]],[[8,800],[7,900]],[[7,900],[8,800]]])
  assert.throws(()=>score(example(turn,bad)))
assert.throws(()=>score({...a,inputs:a.inputs.filter(q=>q[1]!==5000)}))
assert.throws(()=>score({...a,inputs:a.inputs.slice(0,-1)}))
assert.throws(()=>summarize([]))
console.log('Motion timings checked')
