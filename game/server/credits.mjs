/** Feedback in units of complete frames, per pilot.
 *
 * The gateway can't see the outside of its HTTPS proxy. A write callback
 * means the local proxy accepted bytes. Return credits only on a decoded
 * frame. Learn the empty-path RTT, and shrink the window when the receiver
 * has to queue work. No capture is copied, resampled, or discarded here.
 */
const clip=(v,l,h)=>Math.max(l,Math.min(v,h))
const filter=(v,x,a)=>v==null?x:v+a*(x-v)
export function creditState(){
  return {cap:3,window:[],decoder:[],ticks:0,heavy:0,clean:0,progress:0,last:0,adjust:0}
}
export function allowance(c,cfg){
  if(cfg.credits==='budget')return clip(c.cc?.cap||Math.min(4,cfg.queue),2,cfg.queue)
  if(cfg.credits){
    if(!c.cc)c.cc=creditState()
    return Math.max(2,Math.min(c.cc.cap,cfg.queue))
  }
  // As many pictures as drawing, coding, the way and the page hold at the rate at which they now arrive, and cfg.window ms more, so the rate can always rise.
  // A long way holds more than a short one. On a line that is too slow for the pictures the rate falls and so does their number.
  if(c.trial)return c.trial.most      // see way()
  if(!cfg.window||!c.minAck||!c.gap)return Math.min(4,cfg.queue)
  return clip(Math.ceil(((c.made||0)+c.minAck+cfg.window)/c.gap),Math.min(4,cfg.queue),cfg.queue)
}
// n more pictures are on the page. The time between two is a mean over the last second, longer than any way there and back: from the last few alone
// one pause would lower the allowance, that would make the next pause, and so on.
export function received(c,n,at){
  if(c.trial||at<c.after){c.receipts=null;return}      // a trial makes fewer arrive, that says nothing about the line
  const q=c.receipts??=[]
  q.push([at,n])
  while(q.length>2&&q[1][0]<at-1000)q.shift()
  const count=q.reduce((sum,[,k])=>sum+k,0)-q[0][1]
  if(count)c.gap=(at-q[0][0])/count
}
// The shortest time from sending a picture to its receipt, c.minAck: the way without a queue. A way can also become longer, as from Wi-Fi to a phone line.
// Then every receipt comes late. A queue of ours can do that too, on a line too thin for the pictures. So for one trip fewer may be under way, by as many as
// arrive in cfg.window ms: that shortens a queue by this time, but not a way.
const LOOK=2000,REST=20000      // ms that all must be late before a trial, and ms without one after it has found a queue, longer each time
export function way(c,age,at,limit,window){
  if(c.minAck==null||age<=c.minAck){c.minAck=age;c.allLate=c.trial=null;return}
  c.minAck+=.012
  const t=c.trial
  if(t){
    if(at>t.from)t.least=Math.min(t.least,age)
    if(at<t.until)return
    if(t.age-t.least<window/2){c.minAck=t.least;c.rest=0}      // as late as before: the way is longer
    else{c.rest=Math.min(16*REST,2*(c.rest||REST/2));c.quiet=at+c.rest}
    c.after=at+t.until-t.from      // until then what was sent in the trial still arrives
    c.trial=c.allLate=null
    return
  }
  if(!c.gap||age<=c.minAck+1.1*window||at<(c.quiet||0)){c.allLate=null;return}
  const l=c.allLate??={at,least:age}
  l.least=Math.min(l.least,age)
  if(at-l.at<LOOK)return
  const loop=(c.made||0)+l.least
  c.trial={age:l.least,most:Math.max(2,limit-Math.ceil(window/c.gap)),from:at+loop,until:at+2*loop,least:Infinity}
}
function minimum(q,now,v){
  while(q.length&&q.at(-1)[1]>=v)q.pop()
  q.push([now,v])
  while(q.length>1&&q[0][0]<now-7000)q.shift()
  return q[0][1]
}
export function observe(c,cfg,time,rtt,n,media){
  if(!cfg.credits)return
  const s=c.cc??=creditState()
  const t=1000/cfg.fps
  if(!Number.isFinite(rtt)||rtt<0||rtt>5000||!n)return
  const dt=s.last?(time-s.last)/n:t
  s.last=time
  s.progress+=n
  const lag=Number.isFinite(media)?clip(media,0,rtt):0
  const wire=Math.max(0,rtt-lag)
  const minWire=minimum(s.window,time,wire)
  const minDecode=minimum(s.decoder,time,lag)
  s.ticks++
  s.delay=filter(s.delay,rtt,.18)
  s.decode=filter(s.decode,lag,.22)
  s.period=filter(s.period,clip(dt,0,6*t),.17)
  const interval=clip(s.period,t,6*t)
  const excess=Math.max(0,s.delay-minWire-minDecode)
  const slop=cfg.spare??10
  if(cfg.credits==='budget'){
    const render=clip(s.cpu||t,.25*t,1.35*t)
    const base=minWire+minDecode+render
    // Keep the entire propagation path full even when jitter has temporarily
    // raised RTT. Trim only the excess. Decode backlog and network propagation
    // are distinct, and can call for different flight sizes.
    const sound=clip(Math.ceil((base+slop)/t),2,cfg.queue)
    const decoderLag=s.decode-minDecode
    const congested=excess>Math.max(t*1.35,slop+9)
    const stalled=decoderLag>Math.max(14,.62*interval)
    const inferred=clip(Math.ceil((base+slop)/interval),2,sound)
    const floor=clip(Math.ceil((base+2)/t),2,sound)
    if(congested||stalled){s.heavy++;s.clean=0}
    else{s.heavy=0;s.clean++}
    if(time>=s.adjust||s.ticks<=3){
      if(s.heavy>=3){
        const target=stalled?inferred:Math.max(floor,inferred)
        s.cap=clip(target,s.cap-1,s.cap+1)
        if(cfg.brake&&s.heavy>=5)s.pace=clip(t+(interval-t)*cfg.brake,t,2.4*t)
      }else if(s.clean>=3||s.ticks<=3){
        s.cap=sound
        s.pace=s.pace&&s.pace-t>.7?t+(s.pace-t)*.58:t
      }
      s.adjust=time+clip(.8*s.delay,36,160)
    }
    return
  }
  // Return path plus the next CPU render and a small jitter reserve. A
  // throughput reduction must never grow the queue at the decoder.
  const need=Math.ceil((minWire+minDecode+Math.min(s.cpu||t,1.3*t)+slop)/t)
  const optimal=clip(need,2,cfg.queue)
  const decoderPressure=s.decode>minDecode+Math.max(14,.6*interval)
  const heavy=decoderPressure||excess>Math.max(t+slop,1.1*interval)
  if(heavy){s.heavy++;s.clean=0}
  else if(excess<Math.max(slop,.65*interval)){s.heavy=0;s.clean++}
  else{s.heavy=Math.max(0,s.heavy-1);s.clean=0}
  if(s.ticks<4){
    s.cap=clip(optimal,2,Math.min(cfg.queue,5))
    return
  }
  if(time<s.adjust)return
  if(s.heavy>=3){
    s.cap=Math.max(2,s.cap-(excess>3*interval?2:1))
    s.adjust=time+Math.max(95,s.delay)
    s.heavy=0
  }else if(s.clean>=4&&s.cap<optimal){
    s.cap++
    s.adjust=time+Math.max(140,s.delay)
    s.clean=0
  }else if(s.cap>optimal+1&&s.clean>=12){
    s.cap--
    s.adjust=time+200
    s.clean=0
  }
}
export function noteCPU(c,value){
  if(c.cc&&Number.isFinite(value))c.cc.cpu=filter(c.cc.cpu,clip(value,0,60),.1)
}
export function due(c,cfg,time){
  return !cfg.asynchronous||!c.due||time>=c.due-.45
}
export function submitted(c,cfg,time){
  if(!cfg.asynchronous){c.due=0;return}
  const period=cfg.credits==='budget'&&c.cc?.pace||1000/cfg.fps
  c.due=Math.max(c.due||0,time-1.6)+period
}
