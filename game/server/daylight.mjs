// Daylight uses the same additional astronomical time for the whole room.
// Flight, weather delivery, streaming and the simulation tick keep real seconds.
import {readFileSync} from 'node:fs'
import {writeFile,rename} from 'node:fs/promises'

const ease=.6
const allowed=new Set([1,2,5,10,30])
const straight=Object.freeze({at:-Infinity,offset:0,from:1,to:1})
const rateAt=(s,t)=>{
  if(t>=s.at+ease)return s.to
  const u=Math.max(0,(t-s.at)/ease)
  return s.from+(s.to-s.from)*u*u*(3-2*u)
}
const extraAt=(s,t)=>{
  if(s===straight)return 0
  const d=Math.max(0,t-s.at)
  if(d>=ease)return s.offset+ease*((s.from+s.to)*.5-1)+(d-ease)*(s.to-1)
  // Integral of smoothstep. Integrating rather than rounding each frame
  // gives identical poses at a common time, even across a missed tick.
  const u=d/ease
  return s.offset+d*((s.from-1)+(s.to-s.from)*u*u*(1-.5*u))
}
export class Daylight {
  constructor(){
    this.current=straight
    this.previous=[]
    this.revision=0
  }
  restore(offset,revision=0){
    if(!Number.isFinite(offset)||offset<0||offset>1e11||!Number.isSafeInteger(revision)||revision<0)throw Error('Daylight state')
    this.current=offset?{at:-1e12,offset,from:1,to:1}:straight
    this.previous=[]
    this.revision=revision
  }
  segment(t){
    if(t>=this.current.at)return this.current
    for(let i=this.previous.length-1;i>=0;i--)if(t>=this.previous[i].at)return this.previous[i]
    return straight
  }
  offset(t){return extraAt(this.segment(t),t)}
  time(t){return t+this.offset(t)}
  frame(t){
    const s=this.segment(t)
    if(s===straight)return null
    return {offset:extraAt(s,t),speed:rateAt(s,t)}
  }
  set(t,rate){
    const s=this.current
    if(!Number.isFinite(t)||t<s.at||!allowed.has(rate)||s.to===rate)return false
    this.previous.push(s)
    if(this.previous.length>64)this.previous.shift()
    this.current={at:t,offset:extraAt(s,t),from:rateAt(s,t),to:rate}
    this.revision++
    return true
  }
}
export const skyClock=new Daylight()
export const solarTime=t=>skyClock.time(t)

// Queued regions, their retries and all folded jobs use the camera's one
// captured instant. Ship 16 is free for at most 16 pilots including self.
export function putDaylight(b,q,peers,stamp,shutter){
  if(!stamp||(!stamp.offset&&stamp.speed===1))return
  if(peers>=16)throw Error('Camera has no daylight slot')
  if(!(stamp.offset>=0&&stamp.offset<=1e11&&stamp.speed>=1&&stamp.speed<=30))throw Error('Daylight frame')
  const hi=Math.fround(stamp.offset)
  b.writeFloatLE(42421,q+20)
  b.writeFloatLE(hi,q+24)
  b.writeFloatLE(stamp.offset-hi,q+28)
  b.writeFloatLE(stamp.speed,q+32)
  b.writeUInt32LE(shutter?0x31544f4d:0x31534d54,q+36)
}

// Persist only elapsed offset. A restarted room always returns to 1x.
// Checkpoints complete in order and never wait in the render loop.
function checkpoint(path,origin,clock){
  try{
    const s=JSON.parse(readFileSync(path,'utf8'))
    if(s.schema===1&&s.origin===origin)clock.restore(s.offset,s.revision)
  }catch(e){
    if(e.code!=='ENOENT')console.warn('Daylight checkpoint unreadable, starting at real time',e.message)
  }
  let pending=null,writing=null,warned=false
  async function pump(){
    while(pending){
      const record=pending
      pending=null
      try{
        const tmp=path+'.'+process.pid+'.tmp'
        await writeFile(tmp,JSON.stringify(record)+'\n',{mode:0o600})
        await rename(tmp,path)
        warned=false
      }catch(e){
        if(!warned)console.warn('Unable to save daylight checkpoint',e.message)
        warned=true
      }
    }
    writing=null
  }
  return time=>{
    pending={schema:1,origin,revision:clock.revision,offset:clock.offset(time)}
    if(!writing)writing=pump()
    return writing
  }
}

export function dayControl({pilots,now,enabled,origin,path,clock=skyClock}){
  let owner=null,save=null,due=false,tokens=12,prior=-1e30
  if(enabled&&path)save=checkpoint(path,origin,clock)
  const info=(c,t)=>({rate:clock.current.to,offset:clock.offset(t),controller:owner?.p.id??null,yours:owner===c&&!!owner,revision:clock.revision})
  function send(c,t){
    if(c.socket.readyState===1)c.socket.send(JSON.stringify({dayClock:info(c,t)}))
  }
  function change(c,rate){
    const t=now()
    if(!clock.set(t,rate)){if(c)send(c,t);return}
    owner=rate===1?null:c
    due=true
    for(const pilot of pilots)send(pilot,t)
    if(save)save(t)
  }
  function drop(c){
    if(enabled&&owner===c)change(null,1)
  }
  return {
    join(c){if(enabled)send(c,now())},
    input(c,msg){
      if(!enabled)return
      if(msg.pause===true){drop(c);return}
      if(!allowed.has(msg.dayRate)||c.pause||c.departing||!pilots.has(c))return
      // Restoring normal speed is always immediate. Bound the total
      // number of room-wide updates even if many key events are queued.
      const t=now()
      tokens=Math.min(12,tokens+10*Math.max(0,t-prior))
      prior=t
      if(msg.dayRate!==1&&tokens<1){send(c,t);return}
      if(msg.dayRate!==1)tokens--
      change(c,msg.dayRate)
    },
    drop,
    tick(){
      if(!enabled)return
      if(owner&&(owner.pause||!pilots.has(owner)||owner.socket.readyState!==1))drop(owner)
      if(!save||!due)return
      const t=now()
      if(!owner&&t>=clock.current.at+ease)due=false
      return save(t)
    },
    // From the gateway that ran before: the sun goes on where players saw it last
    takeOver(path){
      if(!enabled||owner)return
      let s
      try{s=JSON.parse(readFileSync(path,'utf8'))}catch{return}
      if(s.schema!==1||s.origin!==origin||s.offset===clock.offset(now()))return
      clock.restore(s.offset,Math.max(s.revision,clock.revision+1))
      for(const pilot of pilots)send(pilot,now())
      return save?.(now())
    },
    state(){return enabled?info(null,now()):undefined}
  }
}
