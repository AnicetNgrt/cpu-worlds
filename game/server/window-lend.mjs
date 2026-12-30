// Reserve the native team and both bank mappings for the pilot at all
// times. A worker can host one additional independent stream on behalf of
// an active neighbor while its owner's cameras are delivery limited.
const clip=(x,l,h)=>Math.max(l,Math.min(h,x))
export function accountAdmission(s,t){
  const c=s.cap??={offered:t,off:0,period:0,seen:0,changes:0}
  const dt=t-c.offered
  if(dt>0){
    const pause=c.idle==null?0:clip((t-c.idle)/dt,0,1)
    const alpha=c.seen<3?.5:.23
    c.off+=alpha*(pause-c.off)
    c.period+=alpha*(clip(dt,1,550)-c.period)
    c.seen++
    const clear=pause<.14&&(s.c.outstanding?.length??0)<2
    c.clear=clear?(c.clear??0)+1:0
  }
  c.offered=t
  c.idle=null
  if(c.clear>=2){
    c.park=c.until=t
    c.off=Math.min(c.off,.19)
  }else if(c.seen>=5&&c.period>53&&c.off>.38&&s.c.outstanding?.length)c.park=t+900
}
export function activeHistory(s,t){
  if(!s.cap||!s.ctrl.cfg.park)return true
  if(s.r.pulse?.budget?.until>t&&s.cap.off>.28&&s.cap.period>48)s.cap.park=t+930
  if(!(s.cap.park>t))return true
  if(s.frames.length)return false
  if(s.lastBank!=null)s.r.banks.next=s.next=s.lastBank
  return true
}
export const assigned=lane=>lane.guest?.enabled?lane.guest:lane.home
function eligible(s,t){
  const c=s.cap
  if(c.seen<4)return false
  if(c.park>t||c.off>.4&&c.period>50||c.idle!=null&&t-c.idle>190)c.until=t+720
  return c.until>t
}
function work(s,i,w){
  return s.estimate[i]/(w.cores*w.rate)+w.path+w.service
}
function usage(s){
  const cost=new Map()
  for(const bank of s.banks)for(const [i,lane]of bank.entries()){
    if(!lane.home?.enabled)continue
    cost.set(lane.home,(cost.get(lane.home)??0)+work(s,i,lane.home))
  }
  return cost
}
export function admitGuests(ctrl,t){
  if(!ctrl.cfg.visits)return
  const picks=new Map()
  const donors=[],demand=[]
  for(const s of ctrl.clients){
    const home=ctrl.workers.filter(w=>w.team===s.id&&w.enabled&&w.cores>=ctrl.cfg.floor)
    const n=home.length,cost=usage(s)
    if(eligible(s,t)){
      if(n<3)continue
      const choices=home.sort((a,b)=>(cost.get(a)??0)-(cost.get(b)??0))
      donors.push({s,home:choices,left:Math.ceil(.5*n),cost})
    }else if(n>=3&&n<24&&s.done>=4){
      const size=Math.max(0,Math.min(24-n,Math.ceil(n*.55)))
      demand.push({s,n,cost,size,chosen:0})
    }
  }
  const slots=new Map()
  for(const row of donors)for(const w of row.home)slots.set(w,row)
  const keep=(r,lane,w)=>{
    picks.set(lane,w)
    r.chosen++
    slots.get(w).left--
    slots.delete(w)
  }
  for(const r of demand)for(const lane of r.s.banks[1]){
    if(slots.get(lane.guest)?.left&&r.chosen<r.size)keep(r,lane,lane.guest)
  }
  for(;;){
    let target=null,score=0
    for(const r of demand){
      if(r.chosen>=r.size)continue
      const bank=r.s.banks[1]
      for(const [i,lane]of bank.entries()){
        const home=lane.home
        if(!home?.enabled||picks.has(lane))continue
        const base=work(r.s,i,home)
        const extra=Math.max(0,(r.cost.get(home)??0)-base)
        const margin=Math.min(base,extra)
        const value=margin/(1+.24*r.chosen)
        if(value<=score)continue
        let host,price=Infinity
        for(const [w,row]of slots)if(row.left>0){
          const cost=work(r.s,i,w)+.36*(row.cost.get(w)??0)
          if(cost<price){host=w;price=cost}
        }
        if(host){score=value;target={r,lane,host,base}}
      }
    }
    if(!target)break
    const {r,lane,host,base}=target
    keep(r,lane,host)
    r.cost.set(lane.home,(r.cost.get(lane.home)??0)-base)
  }
  for(const s of ctrl.clients)for(const lane of s.banks[1]){
    const next=picks.get(lane)
    if(lane.guest!==next)s.cap.changes++
    lane.guest=next
  }
}
