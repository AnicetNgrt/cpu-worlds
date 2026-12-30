// Track round trips on the existing authenticated field-control stream.
// This path is independent of both video payloads and the solver fanout.
// A single outstanding echo prevents a delayed receiver accumulating work.
const signature=0x31545452
export function meter(){
  return {seq:0,sent:-Infinity,open:false,ms:[],last:0,rounds:0}
}
export function question(m,t,period=105){
  if(t-m.sent<(m.open?1200:period))return null
  const b=Buffer.alloc(48)
  b.writeUInt32LE(signature)
  m.seq=(m.seq+1)>>>0
  b.writeUInt32LE(m.seq,4)
  m.sent=t
  m.open=true
  return b
}
export function reply(m,b,t){
  if(b.readUInt32LE()!==signature)return false
  if(m.open&&b.readUInt32LE(4)===m.seq){
    m.open=false
    if(b.length>=32)m.rejoins=[b.readUInt32LE(16),b.readUInt32LE(20),b.readUInt32LE(24),b.readUInt32LE(28)]
    const age=t-m.sent
    if(age>=0){
      m.ms.push(Math.min(5000,age))
      if(m.ms.length>9)m.ms.shift()
      if(age>=28){
        m.bursts=(m.bursts||0)+1
        if(m.fieldAt>=m.sent-36&&m.fieldAt<=t+1)m.coincident=(m.coincident||0)+1
      }
      m.last=t
      m.rounds++
    }
  }
  return true
}
function middle(a){
  const [x,y,z]=a.slice(-3)
  return Math.max(Math.min(x,y),Math.min(z,Math.max(x,y)))
}
// Old receivers can stay attached across a rolling upgrade. A missing
// first echo is unknown. A missing echo on an established path is a delay.
export function delay(m,t){
  if(!m?.rounds)return null
  const v=m.ms
  const recent=v.length>=3?middle(v):v.at(-1)
  return Math.max(recent,m.open?t-m.sent-20:0)
}
export function travel(n,t){
  const m=n.path
  if(!m?.rounds)return null
  return {ms:Math.round(delay(m,t)*10)/10,max:Math.round(Math.max(...m.ms)*10)/10,
    last:Math.round(t-m.last),rounds:m.rounds,resting:(m.rest||0)>t,shifts:m.shifts||0,
    bursts:m.bursts||0,coincident:m.coincident||0,...(m.rejoins?{rejoins:m.rejoins}:null)}
}
// The field receiver reports large files and answers route probes from
// the same event loop. Decode or disk activity can delay its echo while
// video replies on a different worker connection are still on time.
// Demand repeated evidence or a genuinely missing echo before discarding
// healthy reference chains. A closed or unsynchronized renderer is removed
// separately and is never eligible for this grace interval.
function confirmed(m,n,options,t,ceiling){
  if(m.open&&t-m.sent>=(options.missing??118))return true
  const votes=Math.max(2,Math.min(5,options.confirm))
  const evidence=m.ms.slice(-votes-1).filter(d=>d>ceiling).length
  if(evidence<votes)return false
  // A low recent real reply residual vetoes a doubtful control path.
  // An idle VM can continue to prove its connectivity through the echo.
  if(options.video&&Number.isFinite(n.delay)&&n.samples?.at(-1)?.now>=t-185&&
      n.delay<Math.max(3,ceiling*.62))return false
  return true
}
export function paths(pool,options,t){
  if(!options||pool.length<2)return pool
  const {limit=6,margin=4,ratio=1.65,hold=720,minimum=2,react=28}=options
  const times=pool.map(n=>delay(n.path,t))
  const fresh=times.filter(v=>v!=null).sort((a,b)=>a-b)
  if(fresh.length<2)return pool
  // Localhost is never a measure of WAN proximity. Use the runner-up to
  // avoid labeling the entire remote fleet slow when the gateway moves.
  const base=fresh[1]
  const ceiling=Math.max(limit,base+margin,base*ratio)
  const ranks=pool.map((n,i)=>{
    const m=n.path,d=times[i]
    if(d==null)return {n,ok:true,d:base}
    const burst=m.ms.at(-1)>Math.max(ceiling*2,react)
    if((d>ceiling||burst)&&(!options.confirm||confirmed(m,n,options,t,ceiling))){
      if(!(m.rest>t))m.shifts=(m.shifts||0)+1
      m.rest=t+hold
    }
    return {n,d,ok:!(m.rest>t)}
  })
  let keep=ranks.filter(r=>r.ok)
  const min=Math.min(pool.length,Math.max(1,minimum))
  if(keep.length<min)keep.push(...ranks.filter(r=>!r.ok).sort((a,b)=>a.d-b.d).slice(0,min-keep.length))
  if(keep.length===pool.length)return pool
  return keep.map(r=>r.n)
}
