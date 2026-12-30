import {receiveBudget} from './media-budget.mjs'
// Feed back the time between the last byte issued for a camera and the
// viewer's cumulative receipt. Shard zero may finish first or last. Its
// send time alone would mistake an extra 40 ms of tracing for congestion.
// Only the sender's monotonic clock is used. No pixel or encoded slice
// waits on this accounting. A fresh decoder generation has a fresh model.
const clip=(x,l,h)=>Math.max(l,Math.min(x,h))
const mix=(s,x,a)=>s==null?x:s+(x-s)*a
const round=x=>Math.round(x*10)/10
export function recordPart(r,cfg,v,bytes,now){
  if(!cfg.feedback||!v.shard||r?.run!==v.shard.run||r.ports)return
  const p=r.pulse??={records:new Map(),floor:[],acks:0,clear:0,backed:0,under:0,over:0,early:0,
    cap:Math.min(4,cfg.queue),wait:0,base:0,until:0,last:0,running:0,observed:0}
  let f=p.records.get(v.frame)
  if(!f){
    // Expire lost acknowledgments even on a paused or replaced connection.
    if(p.records.size>=48)p.records.delete(p.records.keys().next().value)
    p.records.set(v.frame,f={left:r.count,stamp:v.t*1000,bytes:0,seen:0,first:now})
  }
  // JavaScript masks a shift count to five bits. Lanes 32–63 must
  // not collide with the first 32 or the camera can never complete.
  const index=v.shard.index,bit=1<<(index&31)
  if(index<32){
    if(bit&f.seen)return
    f.seen|=bit
  }else{
    if(bit&f.seenHigh)return
    f.seenHigh|=bit
  }
  f.bytes+=bytes
  if(--f.left===0){
    f.at=now
    const render=clip(now-f.stamp,0,500)
    p.cpu=mix(p.cpu,render,.16)
    p.spread=mix(p.spread,clip(now-f.first,0,250),.18)
    p.running+=f.bytes
  }
}
export function delivered(c,cfg,time,id){
  const r=c.tiles,p=r?.pulse,opt=cfg.feedback
  if(!opt||!p)return
  const f=p.records.get(id)
  let count=0,bytes=0,first=Infinity
  for(const [k,q] of p.records){
    if(k>id)continue
    if(q.at!=null){count++;bytes+=q.bytes;first=Math.min(first,q.first)}
    p.records.delete(k)
  }
  if(!count||!f||f.left||!Number.isFinite(f.at)||!Number.isFinite(f.stamp))return
  const ack=time-f.at
  if(ack<0||ack>2400)return
  const t=1000/cfg.fps
  if(p.last&&time-p.last>1800){
    p.floor.length=0
    p.acks=0;p.clear=0;p.backed=0;p.until=0;p.last=0;p.wait=0
    p.interval=p.estimated=p.smoothed=p.dev=undefined
    p.cap=Math.min(4,cfg.queue)
  }
  while(p.floor.length&&p.floor.at(-1)[1]>=ack)p.floor.pop()
  p.floor.push([time,ack])
  while(p.floor.length>1&&p.floor[0][0]<time-8000)p.floor.shift()
  p.base=p.floor[0][1]
  p.acks++
  const dt=p.last?time-p.last:t
  p.last=time
  p.observed+=bytes
  // Smooth arrivals in units of *unique decoded frames*. Save the rate of
  // cumulative receipts separately so bursts cannot create fictitious fps.
  p.interval=mix(p.interval,clip(dt,0,8*t),.114)
  p.estimated=mix(p.estimated,clip(dt/count,0,8*t),.114)
  const err=ack-(p.smoothed??ack)
  p.dev=mix(p.dev,Math.min(80,Math.abs(err)),.09)
  p.smoothed=mix(p.smoothed,ack,.14)
  const delay=Math.max(0,p.smoothed-p.base)
  p.lag=delay
  const target=clip(opt.slack??18,6,80)+Math.min(.5*p.dev,9)
  const stress=delay/target
  if(stress>1.3){p.backed++;p.clear=0}
  else if(stress<.86){p.clear++;p.backed=0}
  else{p.backed=Math.max(0,p.backed-1);p.clear=Math.max(0,p.clear-1)}
  receiveBudget(cfg,time,p,first,bytes,ack,dt,count)
  if(p.acks<5)return
  // Issue work early when cameras are expensive. When the pipeline is
  // downstream-bound, keep the same reference chains and let them drain.
  const bias=clip(opt.gain??1,.15,2)
  const sat=clip(1.38-bias*.82*stress,0,1)
  const cpuPressure=clip((p.cpu-4)/t,.35,1)
  p.factor=mix(p.factor,sat*cpuPressure,.22)
  if(p.factor>.3)p.early++
  if(p.backed>=3)p.over++
  if(p.clear>=3)p.under++
  if(opt.flow&&opt.flightWindow)return flightWindow(p,opt,cfg,time,f.stamp,ack)
  if(!opt.flow||time<p.until)return
  // Estimate the empty-pipe round trip plus concurrent render work.
  // Never expand a window merely because queued ACK time went up.
  const max=clip(Math.round(opt.limit??cfg.queue),2,cfg.queue)
  const service=Math.max(t,p.cpu-Math.min(p.spread*.68,(cfg.regionLead?.ms??0)*p.factor))
  const ceiling=clip(Math.ceil((p.base+service+Math.min(10,.5*target))/Math.max(t,service*.86)),2,max)
  if(p.backed>=3){
    const throughput=clip(p.estimated,t,4*t)
    const needed=clip(Math.ceil((p.base+service+5)/throughput),2,ceiling)
    p.cap=clip(Math.max(needed,p.cap-1),2,p.cap)
    const slowdown=clip(opt.brake??.55,0,1)
    if(slowdown){
      const implied=clip(p.interval-Math.max(t,service),0,3*t)
      p.wait=mix(p.wait,implied*slowdown,.65)
    }
  }else if(p.clear>=3){
    if(p.cap<ceiling)p.cap++
    else if(p.cap>ceiling+1)p.cap--
    p.wait*=.42
    if(p.wait<.5)p.wait=0
  }else p.wait*=.95
  p.cap=clip(p.cap,2,max)
  p.until=time+clip(.80*p.smoothed,45,165)
}
export function feedbackStats(p){
  if(!p||!p.acks)return
  return {samples:p.acks,base:round(p.base),lag:round(p.lag),render:round(p.cpu),spread:round(p.spread),
    interval:round(p.interval),cap:p.cap,brake:round(p.wait),factor:round(p.factor??0),
    early:p.early,under:p.under,over:p.over,bytes:p.observed}
}
// The last packet of a frame can trail the first by tens of milliseconds.
// Measure round-trip from that last packet. Keep a little more than one
// empty-path flight in motion and release the extra credits when incoming
// bytes get ahead of decoder receipts. All reference chains stay ordered.
export function flightWindow(p,opt,cfg,time,stamp,ack){
  const ideal=1000/cfg.fps
  const bins=p.recent??=[]
  if(p.acks<=1)bins.length=0
  bins.push([time,ack])
  while(bins.length>90||bins.length>1&&bins[0][0]<time-3500)bins.shift()
  if(bins.length<5)return
  const ordered=bins.map(q=>q[1]).sort((a,b)=>a-b)
  const value=q=>ordered[Math.floor(q*(ordered.length-1))]
  const low=Math.min(value(.15),p.base+6)
  // Use recent observations of the lower tail so a previous network path
  // cannot leave an oversized window. The upper tail never grows the pipe.
  const typical=value(.45)
  const jitter=clip(value(.72)-low,0,ideal)
  const cycle=Math.max(ideal, (p.cpu||ideal)*.9)
  const max=clip(Math.round(opt.limit??cfg.queue),2,cfg.queue)
  const goal=clip(Math.ceil(1+(low+Math.min(ideal*.75,3+.70*jitter))/cycle),2,max)
  const inFlight=time-stamp
  const overload=ack>low+Math.max(28,1.9*ideal)&&p.smoothed>low+ideal
  p.stressed=overload?Math.min(10,(p.stressed||0)+1):Math.max(0,(p.stressed||0)-1)
  if(time<p.until)return
  const pressured=p.stressed>=2||typical>low+ideal*1.65||p.smoothed>low+2.6*ideal
  const useful=Math.max(cycle,p.estimated||ideal)
  const drain=clip(Math.ceil(1+(low+3)/useful),2,goal)
  if(pressured){
    p.cap=Math.max(2,Math.min(p.cap-1,drain))
    p.wait=Math.min(.65*ideal,.56*Math.max(0,useful-cycle))
    p.stressed=0
  }else if(p.cap<goal&&p.smoothed<low+1.4*ideal){
    p.cap++
    p.wait=0
  }else{
    if(p.cap>goal+1)p.cap--
    p.wait*=.42
    if(p.wait<.5)p.wait=0
  }
  p.cap=clip(p.cap,2,max)
  p.until=time+clip(.77*inFlight,36,135)
}
