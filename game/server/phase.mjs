// Four-event timing for one renderer reply. No synchronized VM clocks or
// symmetric network paths are assumed. All calculations here are in ms.
export const phaseProtocol='peri-worker-3'
export const phaseLength=24
export const phaseFlag=0x4000
const maxAge=2200
const skew=.001   // 1000 ppm relative rate budget, discontinuities reset
const epsilon=.003 // integer microseconds for two native clocks
const round=x=>Math.round(x*1000)/1000
const clip=(v,l,h)=>Math.max(l,Math.min(v,h))

// A gateway command issued at a starts service at remote tick b, which
// finishes before the corresponding packet arrives at d. The unknown
// gateway time of b is therefore in [a, d - service]. Each past bound
// moves forward by the difference in remote time, widened by rate error.
// Lanes complete independently and may arrive in the opposite order.
export function locate(previous,a,b,service,d){
  if(![a,b,service,d].every(Number.isFinite)||a>d||b<0||service<0)
    throw Error('Invalid renderer interval')
  const err=epsilon+service*skew
  if(d-a+err<service)return null
  let lo=a,hi=Math.min(d,d-service+err),count=1
  if(previous&&d>=previous.at&&d-previous.at<=maxAge){
    const shift=b-previous.remote
    const fuzz=Math.abs(shift)*skew+epsilon
    const l=Math.max(lo,previous.lo+shift-fuzz)
    const h=Math.min(hi,previous.hi+shift+fuzz)
    if(l<=h){
      lo=l;hi=h;count=previous.count+1
    }
  }
  const span=Math.max(0,d-a-service)
  const inbound=[clip(lo-a,0,d-a),clip(hi-a,0,d-a)]
  const outbound=[clip(span-inbound[1]-err,0,d-a),clip(span-inbound[0]+err,0,d-a)]
  return {lo,hi,remote:b,at:d,count,inbound,outbound}
}

export function readPhase(node,job,pkt,service,now){
  const pos=pkt.length-phaseLength
  if(pos<28||pkt.readUInt32LE()!==pkt.length||pkt.readUInt32LE(pos+20)!==0x33525050)
    throw Error('Invalid worker timing')
  const start=Number(pkt.readBigUInt64LE(pos))
  const cpu=pkt.readUInt32LE(pos+8)
  const setup=pkt.readUInt32LE(pos+12)
  const tasks=pkt.readUInt32LE(pos+16)
  if(!Number.isSafeInteger(start)||start<1||setup>Math.round(service*1000)+2||!tasks)
    throw Error('Invalid worker clock')
  const t=locate(node.phaseClock,job.start,start*.001,service,now)
  node.phaseClock=t
  const p={cpu:cpu===0xffffffff?null:cpu*.001,setup:setup*.001,tasks,
    pre:t?t.inbound.map(round):null,post:t?t.outbound.map(round):null,seen:t?.count||0,
    pending:job.pendingAtSend}
  // Preserve evidence locally. Avoid sending per-VM timestamps, debug
  // tuples, or aggregate counter values on a player's video sockets.
  node.phaseLast={...p,at:now,service}
  return p
}
export function phaseStats(node,now){
  const r=node.phaseLast
  if(!r)return
  const {at,cpu,setup,pre,post,service,seen,tasks,pending}=r
  return {age:Math.max(0,Math.round(now-at)),service:round(service),
    cpu:cpu==null?null:round(cpu),setup:round(setup),pre,post,seen,tasks,pending}
}
