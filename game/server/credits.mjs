// How many pictures of a player may be under way, from their start until the page has them.
//
// As many as drawing, coding, the way and the page hold at the rate at which they now arrive, and cfg.window ms more, so the rate can always rise.
// A long way holds more than a short one. On a line that is too slow for the pictures the rate falls and so does their number.
export function allowance(c,cfg){
  if(c.trial)return c.trial.most      // see way()
  const least=Math.min(4,cfg.queue)
  if(!c.minAck||!c.gap)return least
  // The dealer starts when VMs are free, not evenly, so fewer are under way than may be: the rate falls, and this number with it. As long as the answers come as fast as the way allows, nothing waits there, and two more do no harm.
  const free=c.ackDelay<c.minAck+cfg.window/4?2:0
  return Math.max(least,Math.min(cfg.queue,free+Math.ceil(((c.made??0)+c.minAck+cfg.window)/c.gap)))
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
