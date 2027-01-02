// The Node sampler is in-process. No debugger port or path is exposed.
import {Session} from 'node:inspector/promises'
import {monitorEventLoopDelay,performance,PerformanceObserver} from 'node:perf_hooks'
import {readFile} from 'node:fs/promises'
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
}
export function detach(f){
  active.delete(f)
  if(!active.size){
    loop.disable()
    observer.disconnect()
    gc.length=0
  }
  updateSampling()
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
      for(const f of users)if(active.has(f)){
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
let stamp=0,busy=false
async function machines(){
  if(busy)return
  busy=true
  try{
    const packet=JSON.parse(await readFile(folder+'/machines-'+here+'.json','utf8'))
    if(!Number.isFinite(packet.at)||packet.at<=stamp||Math.abs(Date.now()-packet.at)>30000)return
    stamp=packet.at
    for(const f of active){
      if(f.journal.summary.started>stamp)continue
      f.add('machines',{at:stamp,rows:packet.rows})
      if(packet.code&&f.ranges.some(([a,b])=>a<=packet.until&&(b??Infinity)>=packet.since)){
        f.add('machineCode',{at:stamp,since:packet.since,until:packet.until,rows:packet.code})
        for(const row of packet.code)for(const [id,n] of row.top??[])f.hottest(row.role,row.symbols[id],n)
        f.codeSamples+=packet.code.reduce((s,x)=>s+(x.samples||0),0)
      }
    }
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
  machines()
  if(!running&&[...active].some(wanted))updateSampling()
}
