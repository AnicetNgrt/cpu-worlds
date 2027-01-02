// Score the ten seconds of camera movement on the browser's clock.
// One trace per route and player. Keep late pictures through the final hold.
import {readFileSync} from 'node:fs'
import {resolve} from 'node:path'
import {pathToFileURL} from 'node:url'
import {duration,routes} from './motion.mjs'

const half=duration/2,budget=250
const sum=xs=>xs.reduce((a,b)=>a+b,0)
function stats(values){
  const sorted=values.toSorted((a,b)=>a-b)
  const pick=q=>sorted[Math.ceil(q*sorted.length)-1]??null
  return {p50:pick(.5),p95:pick(.95),p99:pick(.99),worst:pick(1)}
}

// inputs: [sequence number, route time in ms, send time in ms]
// shown:  [sequence number, display time in ms, repeated picture]
export function score({id,start,inputs,shown,driverLag=0}){
  const route=routes.find(r=>r.id===id)
  if(!route||!Number.isFinite(start)||!Array.isArray(inputs)||!Array.isArray(shown)||
     !Number.isFinite(driverLag)||driverLag<0)
    throw Error('Expected a motion route, start time, inputs and displayed pictures')
  const sent=new Map()
  let last=-1,phase=-1,clock=-Infinity,lag=driverLag,turned=false
  for(const [seq,elapsed,when] of inputs){
    if(!Number.isSafeInteger(seq)||seq<=last||!Number.isFinite(elapsed)||elapsed<0||
       elapsed>duration||elapsed<phase||(elapsed===phase&&phase>0)||!Number.isFinite(when)||when<clock)
      throw Error('Invalid input order or clock')
    if(elapsed===half)turned=true
    // The first zero can precede the timed window by several warm-up frames.
    if(elapsed>0||when>=start)lag=Math.max(lag,Math.abs(when-start-elapsed))
    sent.set(seq,{elapsed,when})
    last=seq;phase=elapsed;clock=when
  }
  if(inputs[0]?.[1]!==0||!turned||phase!==duration)throw Error('Missing start, reversal or end input')

  const arrivals=[],ages=[]
  let firstReturn=null,settled=null,outbound=0,inbound=0,furthest=0
  last=-1;clock=-Infinity
  for(const [seq,at,repeated] of shown){
    const input=sent.get(seq)
    if(!input||!Number.isFinite(at)||at<clock||at<input.when||seq<last)
      throw Error('Unmatched or out-of-order presentation')
    clock=at
    const duplicate=seq===last
    last=seq
    if(repeated||duplicate)continue
    const time=at-start,position=input.elapsed
    if(position===duration)settled??=time-duration
    if(!position||position===duration||time<0)continue
    if(position>half)firstReturn??=time-half
    if(time>=duration)continue
    arrivals.push(time)
    ages.push(at-input.when)
    if(position<half)inbound++
    if(position>half)outbound++
    furthest=Math.max(furthest,Math.min(position,duration-position)/half)
  }

  // Both boundaries are part of the window, even on a completely frozen run.
  const edges=[0,...arrivals,duration]
  const gaps=edges.slice(1).map((right,i)=>right-edges[i])
  const worst=Math.max(...gaps)
  const near=gaps.filter((_,i)=>edges[i+1]>half-750&&edges[i]<half+750)
  return {id,kind:route.zoom?'zoom':'turn',category:route.category,
    fps:arrivals.length*1000/duration,frames:arrivals.length,lag,
    gaps,ages,stallStart:edges[gaps.indexOf(worst)],worst,nearReversal:Math.max(...near),
    firstReturn,settled,inbound,outbound,furthest,missed:!inbound||!outbound,
    stalls:gaps.filter(d=>d>budget).length,excess:sum(gaps.map(d=>Math.max(0,d-budget)))}
}

// Sample at a random instant of motion, including the time a picture is
// frozen. Across one gap the age rises at unit speed, so the gap contributes
// one millisecond at every age between its two endpoints. Sweep those
// endpoints to get exact wall-clock percentiles without a polling interval.
function onScreen(rows){
  const starts=[],ends=[]
  let stale=0
  for(const {gaps,ages} of rows)for(let i=0;i<gaps.length;i++){
    const age=i?ages[i-1]:0,end=age+gaps[i]
    starts.push(age)
    ends.push(end)
    stale+=Math.max(0,end-Math.max(age,1000))
  }
  starts.sort((a,b)=>a-b)
  ends.sort((a,b)=>a-b)
  const total=duration*rows.length
  let i=0,j=0,at=0,time=0
  const percentile=q=>{
    const target=q*total
    while(j<ends.length){
      const open=starts[i]<=ends[j]
      const next=open?starts[i]:ends[j],rate=i-j
      const past=time+(next-at)*rate
      if(rate&&past>=target)return at+(target-time)/rate
      time=past;at=next
      if(open)i++
      else j++
    }
    return at
  }
  return {onScreenAgeMs:{p50:percentile(.5),p95:percentile(.95),p99:percentile(.99),worst:ends.at(-1)},
    overOneSecondFraction:stale/total}
}

// Pool actual frame gaps. A percentile of per-route percentiles weights
// a scene with two long frames the same as a scene with hundreds of frames.
export function summarize(rows){
  if(!rows.length)throw Error('No motion traces')
  const total=k=>sum(rows.map(r=>r[k]))
  const time=duration*rows.length
  return {runs:rows.length,routes:new Set(rows.map(r=>r.id)).size,frames:total('frames'),
    fps:1000*total('frames')/time,gapMs:stats(rows.flatMap(r=>r.gaps)),
    ageMs:stats(rows.flatMap(r=>r.ages)),...onScreen(rows),nearReversalMs:stats(rows.map(r=>r.nearReversal)),
    returnMs:stats(rows.map(r=>r.firstReturn).filter(Number.isFinite)),
    missedLegs:rows.filter(r=>r.missed).length,noFinal:rows.filter(r=>r.settled===null).length,
    gapsOver250:total('stalls'),excessFraction:total('excess')/time,
    lateDrivers:rows.filter(r=>r.lag>50).length}
}

if(process.argv[1]&&pathToFileURL(resolve(process.argv[1])).href===import.meta.url){
  const files=process.argv.slice(2)
  if(!files.length)throw Error('Usage: node score-motion.mjs TRACE.json ...')
  const rows=files.flatMap(path=>[JSON.parse(readFileSync(path,'utf8'))].flat()).map(score)
  const result={all:summarize(rows)}
  for(const kind of ['zoom','turn']){
    const part=rows.filter(r=>r.kind===kind)
    if(part.length)result[kind]=summarize(part)
  }
  result.runs=rows.map(({gaps,ages,...run})=>({...run,gapMs:stats(gaps),ageMs:stats(ages)}))
  console.log(JSON.stringify(result))
}
