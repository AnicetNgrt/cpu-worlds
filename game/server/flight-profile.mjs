// The Node sampler is in-process. No debugger port or path is exposed.
import {Session} from 'node:inspector/promises'
import {monitorEventLoopDelay,performance,PerformanceObserver} from 'node:perf_hooks'
import {readFile,stat} from 'node:fs/promises'
import {cpus,freemem,loadavg,release,totalmem} from 'node:os'
import {folder} from './flight-store.mjs'
const loop=monitorEventLoopDelay({resolution:20})
const active=new Set(),top=new Set()
let running,delay,last,opening=performance.eventLoopUtilization()
const gc=[]
const observer=new PerformanceObserver(entries=>{
  for(const item of entries.getEntries())if(gc.length<512)gc.push([item.startTime,item.duration,item.detail?.kind,item.detail?.flags])
})
export function environment(){
  const cores=cpus()
  return {node:process.version,v8:process.versions.v8,platform:process.platform,arch:process.arch,
    release:release(),cores:cores.length,cpu:cores[0]?.model,memory:totalmem()}
}

const elapsed=performance.now.bind(performance)
const wanted=f=>active.has(f)&&f.deep&&!f.client.pause
export function profileState(){
  return {active:[...active].some(f=>!f.client.pause),deep:[...active].some(wanted)}
}
export function attach(f){
  if(!active.size){
    loop.enable()
    observer.observe({entryTypes:['gc']})
    last=elapsed()
    opening=performance.eventLoopUtilization()
  }
  active.add(f)
  if(process.env.PERI_FLIGHTS){
    if(!poll)poll=setInterval(machines,250).unref()
    if(latest&&Date.now()-latest.at<4000)deliver(f,latest)
    else machines()
  }
}
export function detach(f){
  active.delete(f)
  if(!active.size){
    loop.disable()
    observer.disconnect()
    gc.length=0
  }
  updateSampling()
  // The final perf packet can arrive seconds after the socket has gone.
  // Persist the end immediately. Keep only a bounded set of recent segments
  // open to receive the samples that were already being collected.
  if(process.env.PERI_FLIGHTS&&!f.journal.failed&&
    ((!f.machineAt&&f.endAt-f.journal.summary.started<4500)||f.ranges.some(([,b])=>b>f.endAt-10000))){
    if(tails.size>=16)tails.values().next().value()
    return new Promise(resolve=>{
      const done=()=>{
        clearTimeout(timeout)
        tails.delete(f)
        releaseMonitor()
        resolve()
      }
      const timeout=setTimeout(done,10500).unref()
      tails.set(f,done)
    })
  }
  releaseMonitor()
}
function releaseMonitor(){
  if(!active.size&&!tails.size){clearInterval(poll);poll=null;latest=null}
}

function simplify(data){
  // Include source location, callers and sample order. Full source and
  // absolute paths do not belong in a run.
  const nodes=data.nodes.map(({id,callFrame:c,children,hitCount})=>[id,c.functionName,
    c.url?.split('/').at(-1)?.split('?')[0],c.lineNumber+1,c.columnNumber+1,hitCount,children])
  return {nodes,intervalsUs:data.timeDeltas,samples:data.samples}
}
async function sample(){
  const session=new Session()
  let complete
  try{
    session.connect()
    await session.post('Profiler.enable')
    await session.post('Profiler.setSamplingInterval',{interval:4000})
    while([...active].some(wanted)){
      const users=[...active].filter(wanted)
      await session.post('Profiler.start')
      const start=Date.now()
      await new Promise(resolve=>{
        complete=resolve
        delay=setTimeout(resolve,3000)
        top.add(resolve)
      })
      clearTimeout(delay)
      top.delete(complete)
      const {profile}=await session.post('Profiler.stop')
      const trace=simplify(profile)
      for(const f of users)if(active.has(f)||tails.has(f)){
        f.add('gatewayCode',{start,until:Date.now(),...trace})
        for(const [,name,file,line,,count] of trace.nodes)if(name&&file)f.hottest('gateway',name+' · '+file+':'+line,count)
      }
    }
  }catch{
    for(const f of active)if(wanted(f))f.add('gap',{part:'gateway sampler'})
  }finally{
    session.disconnect()
    top.delete(complete)
    running=null
  }
}
export function updateSampling(){
  for(const resolve of top)resolve()
  if(!running&&[...active].some(wanted))running=sample()
}

// A game service on the builder writes the per-machine samples to this
// private spool on the gateway. A slot never reads another slot's samples.
const here=Number(process.env.PERI_PORTS||0)/100
const tails=new Map()
let stamp=0,busy=false,poll,latest,revision
export function deliver(f,packet){
  const at=packet.at,started=f.journal.summary.started
  if(at<started-4000||at<=(f.machineAt??0)||f.endAt&&at>f.endAt+9500)return
  const rows=packet.rows.filter(m=>!f.endAt||m.unixMs<=f.endAt)
  const code=packet.code?.filter(m=>f.ranges.some(([a,b])=>a<=(m.until??packet.until)&&(b??Infinity)>=(m.since??packet.since)))
  f.machineAt=at
  if(rows.length)f.add('machines',{at,rows,prior:at<started||undefined})
  if(code?.length){
    f.add('machineCode',{at,since:packet.since,until:packet.until,rows:code})
    for(const row of code)for(const [id,n] of row.top??[])f.hottest(row.role,row.symbols[id],n)
    f.codeSamples+=code.reduce((s,x)=>s+(x.samples||0),0)
    f.journal.summary.codeSamples=f.codeSamples
  }
  if(f.endAt&&(rows.length||code?.length))f.journal.flush()
}
async function machines(){
  if(busy)return
  busy=true
  try{
    const path=folder+'/machines-'+here+'.json',s=await stat(path)
    const key=s.ino+'-'+s.mtimeMs
    if((revision===key&&latest)||Date.now()-s.mtimeMs>30000)return
    const packet=JSON.parse(await readFile(path,'utf8'))
    if(!Number.isFinite(packet.at)||Math.abs(Date.now()-packet.at)>30000)return
    stamp=packet.at;revision=key;latest=packet
    for(const f of active)deliver(f,packet)
    for(const f of tails.keys())deliver(f,packet)
  }catch{}finally{busy=false}
}
export function second(gateway){
  if(!active.size)return
  const at=elapsed(),end=performance.eventLoopUtilization()
  const common={...gateway,elapsed:at-last,resources:process.resourceUsage(),memory:process.memoryUsage(),
    load:loadavg(),free:freemem(),eventLoop:performance.eventLoopUtilization(end,opening),
    loopDelayMs:[loop.min,loop.mean,loop.percentile(95),loop.max].map(n=>n<1e12?n/1e6:null),gc:gc.splice(0),
    machineSampleAt:stamp||null}
  loop.reset()
  last=at;opening=end
  for(const f of active)f.second(common)
  if(!running&&[...active].some(wanted))updateSampling()
}
