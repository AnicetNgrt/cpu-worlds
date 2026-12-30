// Start the ready regions of the next camera shortly before a predicted
// last reply. A pending region gets a *continuation*, never a second
// encoder command. Its predecessor can still change owners during rescue.
import {feedbackStats} from './backlog.mjs'
const clip=(x,l,h)=>Math.max(l,Math.min(h,x))
export function canOverlap(r,cfg,now){
  const opt=cfg.regionLead
  if(!opt||opt.mode==='off'||cfg.regionDepth!==1||!r.lastShot||r.demand?.drain)return false
  const gap=now-r.lastShot
  const factor=cfg.feedback?.adapt?(r.pulse?.factor??0):1
  if(factor<.12)return false
  const lead=clip((opt.ms??4)*factor,0,20)
  const asap=opt.mode==='ready',smooth=opt.mode==='clock'
  let pending=0
  if(gap>clip(opt.deadline??80,20,250))return false
  for(const s of r.parts){
    if(s.waiting>1||s.resume||s.reset)return false
    if(s.waiting){
      if(!asap){
        if(!s.durations||s.durations<3)return false
        if(smooth){
          // A busy chain can carry one reserved camera. The forecast
          // starts when that chain actually became runnable. Pay back a
          // late launch before issuing more work to the other chains.
          const age=now-Math.max(s.activeSince||r.lastShot,r.lastShot)
          const reduction=clip(s.jitter||0,0,lead)*.45
          const allowance=Math.max(.6,lead-reduction)
          if(age+allowance<s.forecast||age>s.forecast+Math.max(lead,2.1*reduction)+12)return false
        }else if(gap+lead<s.forecast||gap>s.forecast+clip(opt.slack??6,0,40))return false
      }
      pending++
    }
  }
  const cap=asap||smooth?24:6
  return pending>0&&pending<=Math.min(r.count-1,clip(opt.pending??1,1,cap))
}
export function beginShot(r,time){
  if(!r.overlap)r.overlap={frames:0,ahead:0,held:0,released:0,peakWait:0,totalWait:0}
  r.lastShot=time
  r.overlap.frames++
  if(r.parts.some(s=>s.waiting))r.overlap.ahead++
  for(const s of r.parts)if(!s.waiting)s.activeSince=time
}
export function hold(item,send,start,clock){
  const {s,c,r}=item
  r.overlap.held++
  s.resume=()=>{
    s.resume=null
    if(c.tiles!==r||!r.live||c.pause||s.socket.readyState!==1){
      s.waiting--
      s.reset=true
      if(!s.index)c.waiting--
      return
    }
    s.activeSince=clock()
    const waited=s.activeSince-start
    const z=r.overlap
    z.released++
    z.totalWait+=waited
    z.peakWait=Math.max(z.peakWait,waited)
    send()
  }
}
export function finishCut(s,start,end){
  const value=clip(end-start,.1,220)
  if(s.forecast!=null)s.jitter=.80*(s.jitter||0)+.20*Math.min(45,Math.abs(s.forecast-value))
  s.forecast=s.forecast==null?value:.71*s.forecast+.29*Math.min(value,s.forecast*1.6+4)
  s.durations=(s.durations||0)+1
  s.waiting--
  s.resume?.()
}
export function leadStats(r){
  const s=r?.overlap
  if(!s&&r?.evolution){
    const {changes,probes,resets,transition=0,backing=0,wire=0,forecast=0,released=0}=r.evolution
    return {evolution:{changes,probes,resets,transition,backing,wire,forecast,released},feedback:feedbackStats(r.pulse)}
  }
  if(!s&&r?.prediction?.deferred){
    const {changes,deferred,lastCharge}=r.prediction
    return {reference:{changes,deferred,lastCharge},feedback:feedbackStats(r.pulse)}
  }
  if(!s)return
  return {feedback:feedbackStats(r.pulse),frames:s.frames,ahead:s.ahead,held:s.held,released:s.released,
    meanWait:Math.round(s.totalWait*100/Math.max(1,s.released))/100,peakWait:Math.round(s.peakWait*100)/100}
}
