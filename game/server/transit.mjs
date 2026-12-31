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
function delay(m,t){
  if(!m?.rounds)return null
  const v=m.ms
  const recent=v.length>=3?middle(v):v.at(-1)
  return Math.max(recent,m.open?t-m.sent-20:0)
}
export function travel(n,t){
  const m=n.path
  if(!m?.rounds)return null
  return {ms:Math.round(delay(m,t)*10)/10,max:Math.round(Math.max(...m.ms)*10)/10,
    last:Math.round(t-m.last),rounds:m.rounds,
    bursts:m.bursts||0,coincident:m.coincident||0,...(m.rejoins?{rejoins:m.rejoins}:null)}
}
