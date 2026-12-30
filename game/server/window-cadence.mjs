// Preserve room for a second useful presentation when alternate histories
// have different completion costs. All estimates use measurements already
// returned, uniformly across camera geometry and content.
const clamp=(x,l,h)=>Math.max(l,Math.min(h,x))
const index=f=>f.jobs[0].item.s.bank
export function recordSpan(s,f,t){
  if(s.cfg.windowCadence!==true||!f.claims)return
  const p=s.phase??={banks:[],short:0,last:0}
  const i=index(f),elapsed=Math.max(1,t-f.t),old=p.banks[i]
  const ratio=clamp(elapsed/Math.max(3,f.forecast),.45,2)
  p.banks[i]=!old||t-old.at>1000?{ratio,span:elapsed,at:t}:{
    ratio:.52*old.ratio+.48*ratio,
    span:old.span+.48*(clamp(elapsed,old.span*.33,old.span*2)-old.span),at:t}
  const interval=t-p.last
  p.short=.74*p.short+.26*clamp(1-interval*s.cfg.fps/1000,0,1)
  p.last=t
}
export function admitSpan(s,t,peak,end){
  const p=s.phase
  if(!p||s.cfg.windowCadence!==true||s.ctrl.clients.length!==1||
      s.c.needIDR||s.c.resetLane||s.r.refresh)return true
  const current=s.frames[0],id=index(current)
  const timing=p.banks[id],next=p.banks[1-id]
  if(!timing||!next||t-timing.at>800||t-next.at>800)return true
  const tick=1000/s.cfg.fps
  if(Math.min(timing.span,next.span)<tick*2.15)return true
  const forecast=(prior,base)=>{
    const ratio=clamp(prior.ratio,.55,1.65)
    const span=clamp(prior.span,base*.5,base*1.7)
    return span*.47+base*ratio*.53
  }
  const span=forecast(next,peak)
  const older=forecast(timing,current.forecast)
  const fresh=t-current.t
  const spacing=clamp(.8+p.short*1.55,.8,1.6)*tick
  if(fresh>=Math.min(80,older+tick))return true
  const tail=Math.max(t,current.t+older)
  return Math.max(t+span,end)>=tail+spacing
}
