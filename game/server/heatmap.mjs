// Screen-space estimates from completed camera work. A rectangle always
// describes the pixels actually drawn, including any padded edges.
// The caller owns the layout and the stream reference decisions.
import {currentRate} from './relative-rate.mjs'
import {supplyRatio} from './supply.mjs'
import {staticRate} from './worker-rate.mjs'
import {delay} from './transit.mjs'
import {hardwareRate,observeHardware} from './hardware.mjs'

const width=1920,height=1080,step=16,nx=width/step,ny=Math.ceil(height/step),stride=nx+1
const size=nx*ny,tracks=new WeakMap(),busy=new WeakMap()
const finite=Number.isFinite,clip=(x,l,h)=>Math.min(h,Math.max(l,x))
const live=n=>n&&typeof n==='object'&&!n.syncing&&!n.sock?.destroyed
function rate(n,cfg,t){
  if(!live(n))return 1
  const prior=cfg.relativeRate===true?currentRate(n,cfg,t):staticRate(n,cfg)??1
  return hardwareRate(n,cfg,t,prior)*supplyRatio(n,cfg,t)
}
const dense=()=>new Float64Array(size)
const prefix=()=>new Float64Array(stride*(ny+1))
function integrate(src,sat){
  // The final row is virtually extended to 1088. Queries stop at
  // 1080, so its lower half never contributes to a measured amount.
  for(let y=0;y<ny;y++){
    let acc=0
    const a=nx*y,b=stride*y
    for(let x=0;x<nx;x++){
      acc+=src[a+x]
      sat[b+x+1+stride]=acc+sat[b+x+1]
    }
  }
}
function at(s,x,y){
  const u=x/step,v=y/step,i=u|0,j=v|0,p=j*stride+i
  const a=u-i,b=v-j
  const q=s[p]
  if(!a)return b?q+b*(s[p+stride]-q):q
  const d=q+a*(s[p+1]-q)
  if(!b)return d
  const e=s[p+stride]
  return d+b*(e+a*(s[p+stride+1]-e)-d)
}
const sum=(s,l,t,r,b)=>at(s,r,b)-at(s,l,b)-at(s,r,t)+at(s,l,t)
function rectangle(s,x,y,w,h){
  const l=Math.max(0,x),t=Math.max(0,y),r=Math.min(width,x+w),b=Math.min(height,y+h)
  return l<r&&t<b?Math.max(0,sum(s,l,t,r,b)):0
}
function band(p){
  if(p?.length!==16)return 0
  let total=0
  for(let i=0;i<16;i++){
    if(!finite(p[i])||p[i]<0)return 0
    total+=p[i]
  }
  return finite(total)?total:0
}
function sameChart(a,b){
  if(!a||!b)return true
  if(a.sector!==b.sector||a.mode!==b.mode)return false
  if(a.tanHalf&&b.tanHalf&&Math.abs(Math.log(a.tanHalf/b.tanHalf))>.18)return false
  for(const k of ['forward','up']){
    const x=a[k],y=b[k]
    if(x&&y&&x[0]*y[0]+x[1]*y[1]+x[2]*y[2]<.965)return false
  }
  return true
}
function pose(v){
  return v&&{sector:v.sector,mode:v.mode,tanHalf:v.tanHalf,forward:v.forward?.slice(),up:v.up?.slice(),right:v.right?.slice()}
}
function blank(cfg){
  return {cfg,d:dense(),bytes:dense(),weight:dense(),support:dense(),sat:prefix(),air:prefix(),
    trust:prefix(),scratch:dense(),tmp:dense(),frame:-1}
}
function records(r,cfg,t,packet){
  const {cuts,effort,nodes,profiles,payload}=packet
  if(!cuts||!cuts.length||cuts.length>256||cuts.length!==effort?.length)return
  const obs=[]
  for(let i=0;i<cuts.length;i++){
    const c=cuts[i],raw=effort[i]
    if(!c||c.atlas||c.segments||!finite(raw)||raw<0)return
    const l=(c.x??0)-(c.left??0),u=c.y-(c.top??0)
    const b=c.y+c.h+(c.bottom??0),e=(c.x??0)+(c.w??width)+(c.right??0)
    if(!finite(l+u+e+b)||!(c.h>0&&(c.w??width)>0))return
    if(!(l>=0&&u>=0&&e<=width&&b<=height&&l<e&&u<b))return
    const measured=nodes?.[i]??r.parts?.[i]?.node
    const factor=packet.normalized?1:rate(measured,cfg,t)
    if(!(factor>0&&finite(factor)))return
    const p=profiles?.[i],total=band(p),parts=total?16:1
    const cost=Math.max(.001,raw)*factor
    const s=(b-u)/parts,amount=payload?.[i],bytes=finite(amount)&&amount>0?amount/parts:0
    // Profiles report elapsed task time. Give coarse strip timing more
    // weight than isolated scheduler interruptions in a single bucket.
    for(let j=0;j<parts;j++)obs.push({l,u:u+j*s,e,b:u+(j+1)*s,
      cost:total?cost*(.75/16+.25*p[j]/total):cost,bytes})
  }
  return obs
}

// One projection pass preserves detail learned under earlier boundaries.
// A change of global workload is applied before local residuals. Every
// coded overlap is an additional observation, never additional screen area.
export function observeHeat(r,cfg,now,packet){
  if(!r||!cfg||!packet||!finite(now))return false
  const {capture,frame,view}=packet
  if(!Number.isSafeInteger(frame)||frame<0||!finite(capture)||capture>now)return false
  let h=tracks.get(r)
  if(h?.cfg===cfg){
    if(h.frame>frame||h.at>now)return false
    if(h.synthetic&&!packet.synthetic)h=undefined
    else if(h.frame===frame||h.capture>=capture||!h.synthetic&&packet.synthetic)return false
  }
  const obs=records(r,cfg,now,packet)
  if(!obs)return false
  const known=h?.cfg===cfg&&capture-h.capture<=650&&sameChart(h.view,view)
  if(!h||h.cfg!==cfg)h=blank(cfg)
  let pixels=0,work=0,prior=0,volume=0
  for(const o of obs){
    o.area=(o.e-o.l)*(o.b-o.u)
    o.pred=known?Math.max(0,sum(h.sat,o.l,o.u,o.e,o.b)):0
    prior+=o.pred
    work+=o.cost;volume+=o.bytes;pixels+=o.area
  }
  if(!(pixels>0&&work>0&&finite(work)&&finite(volume)))return false
  const scale=prior>0?work/prior:1,avg=work*step*step/pixels
  let error=0
  if(known)for(const o of obs)error+=Math.abs(o.cost-o.pred*scale)
  const noise=known?clip(error/work,0,1):1
  const smooth=known?clip(.82-.8*noise,.04,.8):0
  const detail=known?clip(.93-.78*noise,.08,.91):0
  const {d,bytes,weight,support,scratch,tmp}=h
  weight.fill(0);scratch.fill(0);tmp.fill(0);support.fill(0)
  for(const o of obs){
    const uniform=o.cost*step*step/o.area
    const blend=o.pred>0?detail:0
    const rescale=o.pred>0?blend*o.cost/o.pred:0
    const fill=(1-blend)*uniform
    const intensity=o.bytes*step*step/o.area
    const confidence=Math.min(1,Math.sqrt(32768/o.area))
    const x0=o.l/step|0,x1=Math.ceil(o.e/step),y0=o.u/step|0,y1=Math.ceil(o.b/step)
    for(let y=y0;y<y1;y++){
      const fy=Math.min(o.b/step,y+1)-Math.max(o.u/step,y)
      for(let x=x0,i=y*nx+x0;x<x1;x++,i++){
        const w=fy*(Math.min(o.e/step,x+1)-Math.max(o.l/step,x))
        weight[i]+=w
        scratch[i]+=w*(fill+rescale*d[i])
        tmp[i]+=w*intensity
        support[i]+=w*confidence
      }
    }
  }
  const last=1-.60*smooth
  for(let i=0;i<size;i++){
    const w=weight[i]
    if(!(w>0)){
      if(!known){d[i]=avg;bytes[i]=0}
      continue
    }
    const estimate=scratch[i]/w
    d[i]=Math.max(.0005*avg,last*estimate+(1-last)*scale*d[i])
    if(volume>0)bytes[i]=known ? .74*tmp[i]/w+.26*bytes[i] : tmp[i]/w
    else if(!known)bytes[i]=0
    support[i]/=w
  }
  integrate(d,h.sat);integrate(bytes,h.air);integrate(support,h.trust)
  if(cfg.cutBalance?.hardware===true)observeHardware(r,cfg,now,packet)
  if(packet.service&&packet.nodes){
    for(let i=0;i<packet.nodes.length;i++){
      const n=packet.nodes[i],ms=packet.service[i]
      if(!live(n)||!(ms>0&&finite(ms)))continue
      const old=busy.get(n)
      if(old?.at===now&&old.cfg===cfg)continue
      busy.set(n,{cfg,at:now,ms:old?.cfg===cfg&&now-old.at<900 ? .58*ms+.42*old.ms : ms})
    }
  }
  Object.assign(h,{at:now,frame,capture,view:pose(view),noise,count:known?h.count+1:1,synthetic:!!packet.synthetic})
  tracks.set(r,h)
  return true
}

function receiver(r,cfg,now){
  const p=r.pulse,b=p?.budget
  // Receipts time the last fragment. A later renderer never raises
  // downstream pressure by itself. Ignore old and unsampled counters.
  const fresh=p?.acks>=2&&now>=p.last&&now-p.last<=1500
  const ack=fresh&&finite(p.lag)?clip(p.lag,0,500):0
  const usable=b?.cfg===cfg&&b.byteCost>0&&finite(b.byteCost)&&now>=b.sample&&now-b.sample<=1500
  const perByte=usable?b.byteCost:0
  let bytes=0,first=Infinity
  if(perByte&&p.records)for(const f of p.records.values())if(f.at!=null){
    bytes+=f.bytes??0
    first=Math.min(first,f.first??now)
  }
  const elapsed=Math.max(0,now-Math.max(p?.last??0,first))
  // A picture normally stays in flight for one minimum ACK interval.
  // Excess bytes are a hint when a receipt has fallen behind.
  const wire=Math.max(0,perByte*bytes-elapsed-(p?.base??0))
  const receiverMs=Math.max(ack,.3*wire)
  return {pressure:clip(receiverMs/75,0,1),receiverMs,perByte}
}
function latency(n,cfg,now){
  if(!live(n))return 0
  const path=delay(n.path,now)
  const lag=clip(Math.max(finite(n.delay)?n.delay:0,path??0),0,55)
  const service=busy.get(n)
  let extra=0
  if(n.jobs?.size){
    const typical=service?.cfg===cfg&&now-service.at<1100?service.ms:16
    for(const j of n.jobs.values())extra=Math.max(extra,j.start??now)+typical
    extra=Math.max(0,extra-now)
  }
  return Math.max(lag,Math.min(extra*.45,75))
}

// Coordinates are x, y, width, height. Account for the guards just once
// by supplying the rectangle sent to the renderer. The field is borrowed
// until the next successful completion for this pilot.
export function heatmap(r,cfg,now,view){
  if(!r||!cfg||!finite(now))return
  let h=tracks.get(r)
  const d=r.demand
  if((!h||h.cfg!==cfg||h.synthetic&&h.frame!==d?.frame)&&d?.work?.length&&r.cuts?.length===d.work.length){
    const frame=Number.isSafeInteger(d.frame)?d.frame:d.frames??0
    observeHeat(r,cfg,now,{frame,capture:now,cuts:r.cuts,effort:d.work,synthetic:true})
    h=tracks.get(r)
  }
  if(!h||h.cfg!==cfg||now<h.at||now-h.capture>1200||!sameChart(h.view,view))return
  const age=now-h.capture
  const confidence=clip((1-h.noise*.6)*Math.min(1,.42+h.count*.16)*Math.max(0,1-age/1400),0,1)
  const {pressure,perByte,receiverMs}=receiver(r,cfg,now)
  const parts=r.parts??[]
  const rates=parts.map(p=>rate(p.node,cfg,now))
  const sender=parts.map((p,i)=>{
    const socket=r.repair?.path?.(i)??p.socket
    return clip(perByte*(socket?.bufferedAmount??0),0,90)
  })
  // Only a relative queue cost belongs on a worker. Charging the
  // recipient delay again for every cut would penalize wider layouts.
  const lag=parts.map((p,i)=>latency(p.node,cfg,now)+sender[i])
  return {frame:h.frame,age,confidence,rates,lag,sender,receiverMs,pressure,perByte,
    work:(x,y,w,z)=>rectangle(h.sat,x,y,w,z),
    payload:(x,y,w,z)=>rectangle(h.air,x,y,w,z),
    measure(x,y,w,z){
      const area=Math.max(0,Math.min(width,x+w)-Math.max(0,x))*Math.max(0,Math.min(height,y+z)-Math.max(0,y))
      return area?clip(confidence*step*step*rectangle(h.trust,x,y,w,z)/area,0,1):0
    }}
}
