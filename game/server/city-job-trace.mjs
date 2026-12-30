// Private lab witness. Configuration AND process opt-in are required.
// No full camera record, pilot, frame, stream, account, endpoint or URL.
const enabled=process.env.PERI_CITY_JOB_TRACE==='1'
const previous=new WeakMap()
let left=1024
export const cityTrace=cfg=>enabled&&cfg.cityJobTrace===true&&left>0
const ms=x=>Math.round(x*1000)/1000

// Decode the actual 708/736-byte camera, including both residual words.
// nearEye is relative to nearBody in megametres for an ordinary city.
function observer(b,i,stride){
  const k=i*stride,q=k+668
  const f=a=>b.readFloatLE(k+a)
  const vec=a=>[f(a),f(a+4),f(a+8)]
  const tag=stride===736&&b.readUInt32LE(k+64)<16?b.readUInt32LE(q+36):0
  const stamped=tag===0x31544f4d||tag===0x31534d54
  const t=f(8)+(stamped?f(680)+f(684):0)
  const solar=stamped&&f(688)===42421&&f(700)>=1&&f(700)<=30
  const offset=solar?f(692)+f(696):0
  return {xyz:vec(16),fwd:vec(28),up:vec(52),tan:f(12),t,solar:t+offset,rate:solar?f(700):1,
    observer:stride===736?{body:b.readInt32LE(k+708),nearEye:[712,720,728].map(a=>b.readDoubleLE(k+a))}:null}
}

export function traceCityJob(node,id,job,cams,quality,policy,grain){
  const prev=previous.get(node)??null
  previous.set(node,id)
  const stride=node.spatial?736:708
  const count=cams.length/stride
  // Bound retention per live job too. Keep only white-listed numeric fields.
  const eyes=Array.from({length:Math.min(count,4)},(_,i)=>observer(cams,i,stride))
  const cuts=job.tiles.slice(0,12).map((z,i)=>{
    const d=job.direct?.[i],v=z.visible
    return {eye:z.view,rect:[z.x??0,z.y,z.w||job.width,z.h],
      visible:v?[v.x??0,v.y,v.w??job.width,v.h]:null,
      trim:z.trim?[z.trim.l,z.trim.r]:null,
      spans:z.segments?.slice(0,8).map(([x,y,h])=>[x,y,h]),
      reset:d?!!d.reset:null,backup:z.rescuedFrom!=null,
      permits:d?.supply}
  })
  const pending=job.pendingAtSend
  const w=node.id,first=!!job.first
  let emitted=false
  job.cityWitness=(event,service,phase)=>{
    const wall=performance.now()-job.start
    if(emitted||!left||event==='reply'&&!(wall>600||service>600))return
    emitted=true
    const row={event,w,id,prev,at:ms(job.start),wall:ms(wall),service:service??null,
      phase:phase?{cpu:phase.cpu,setup:phase.setup,tasks:phase.tasks,pre:phase.pre,post:phase.post}:null,
      quality,policy,grain,first,pending,deferred:!!job.deferred,queue:node.jobs.size,
      cameras:count,tiles:job.tiles.length,eyes,cuts}
    if(process.stdout.writableLength>262144)return
    left--
    console.log('CITY838 '+JSON.stringify(row))
  }
}
