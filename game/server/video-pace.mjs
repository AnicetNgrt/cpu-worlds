/**
 * The encoder always believes in 60 pictures a second (native.hpp), so its
 * bitrate cap refills by 1/60 s per picture however far apart they really
 * are. At 5 a second a moving view gets a twelfth of the intended bytes.
 * Scale the cap to the true pace, in few steps: each change reopens the
 * encoder and costs one key picture. cfg.videoPace absent: nothing changes.
 */
// up to this many pictures a second: cap times this, at this CRF
const STEPS=[[5,12,11],[10,6,11],[20,3,13],[Infinity,1,null]]
const MOST=160000                    // native.hpp refuses more per region
const stepFor=fps=>STEPS.findIndex(([most])=>fps<=most)
export function paceStep(c,frame,now){
  const s=c.videoPace??={step:2,at:-Infinity,want:2,since:now,frame:null,link:0}
  if(s.frame===frame)return s.step   // all strips of one picture alike
  s.frame=frame
  const fps=c.fps
  if(!(fps>0))return s.step
  s.fps=s.fps==null?fps:s.fps+.2*(fps-s.fps)
  let want=stepFor(s.fps)
  // Stay near a border until the pace is clearly on the other side.
  if(want>s.step&&s.fps<STEPS[want-1][0]*1.15)want--
  else if(want<s.step&&s.fps>STEPS[want][0]*.85)want++
  // Pictures that spend over half their interval on the line are too big.
  const link=now-(c.statsAt??-Infinity)<3000?c.client?.link95:null
  if(link>120&&link>500/s.fps)s.link=now+8000
  if(s.link>now)want=Math.min(STEPS.length-1,want+1)
  if(want!==s.want){s.want=want;s.since=now}
  // Far too large a cap at a fast pace must not wait.
  const wait=want-s.step>1?300:2000
  if(want!==s.step&&now-s.since>=wait&&now-s.at>=wait){s.step=want;s.at=now}
  return s.step
}
export function paceVideo(items,params,now){
  for(const [i,{c,s,v}] of items.entries()){
    const step=paceStep(c,v.frame,now),[,times,crf]=STEPS[step]
    params[i].kbps=Math.max(params[i].kbps,Math.min(MOST,params[i].kbps*times))
    if(crf!=null)params[i].crf=Math.min(params[i].crf,crf)
    if(s.paceStep!=null&&s.paceStep!==step)params[i].reset=true
    s.paceStep=step
  }
}
