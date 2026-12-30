import {admitGuests} from './window-lend.mjs'
// Preserve each track on an assigned worker across camera banks. The
// scheduler may claim a worker only when the previous command completes.
function seatWorkers(ctrl){
  // Allocate against physical capacity only. A 4-core reserve is not
  // another regular 8-core rendering slot. Keep exact worker identities
  // and pilot tokens across changing supply, momentary exclusions and joins.
  const hosts=ctrl.workers.filter(w=>w.enabled&&w.cores>=ctrl.cfg.floor)
    .sort((a,b)=>b.cores-a.cores||a.index-b.index)
  const seats=ctrl.clients.map(s=>({s,held:[]}))
  const known=new Map(seats.map(slot=>[slot.s.token,slot]))
  const free=[]
  for(const w of hosts){
    const candidate=known.get(w.token)
    if(candidate)candidate.held.push(w)
    else free.push(w)
  }
  const target=Math.floor(hosts.length/seats.length)
  const extra=hosts.length%seats.length
  // Give uneven quotas to the pilots that already own the extra hosts.
  // This requires the minimum number of pilot changes after one departure.
  const order=[...seats].sort((a,b)=>b.held.length-a.held.length||a.s.id-b.s.id)
  for(const [i,slot]of order.entries()){
    slot.quota=target+Number(i<extra)
    if(slot.held.length<=slot.quota)continue
    const weight=new Map(slot.held.map(w=>[w,w.flight?1:0]))
    for(const lane of slot.s.banks.flat()){
      if(weight.has(lane.home))weight.set(lane.home,weight.get(lane.home)+3)
      if(weight.has(lane.owner))weight.set(lane.owner,weight.get(lane.owner)+4)
    }
    slot.held.sort((a,b)=>weight.get(b)-weight.get(a)||a.index-b.index)
    free.push(...slot.held.splice(slot.quota))
  }
  // At startup use round robin. On later changes fill only the missing seats.
  for(const w of free){
    let best
    for(const slot of seats)if(slot.held.length<slot.quota&&(!best||slot.held.length<best.held.length))best=slot
    best.held.push(w)
  }
  for(const {s,held}of seats)for(const w of held){w.token=s.token;w.team=s.id}
}
export class Bindings {
  constructor(ctrl){
    this.tasks=[]
    this.due=0
    this.count=0
    if(ctrl.cfg.bySeat)seatWorkers(ctrl)
    for(const s of ctrl.clients)for(const [b,bank]of s.banks.entries()){
      for(const [i,lane]of bank.entries())this.tasks.push({s,b,i,lane})
    }
  }
  refresh(ctrl,t){
    if(t<this.due)return
    this.assign(ctrl,t)
    if(ctrl.cfg.batch)for(const s of ctrl.clients){
      const hosts=ctrl.workers.filter(w=>w.enabled&&w.cores>=ctrl.cfg.floor&&w.team===s.id)
      if(hosts.length)for(const bank of s.banks)spread(s,bank,hosts)
    }
    if(ctrl.cfg.lend)admitGuests(ctrl,t)
  }
  assign(ctrl,t){
    const c=ctrl.cfg
    const first=this.due===0
    this.due=t+(c.planMs??550)
    const hosts=ctrl.workers.filter(w=>w.enabled&&w.cores>=(c.floor??1))
    if(!hosts.length)return
    const tasks=this.tasks
    const scale=ctrl.total/hosts.length
    const charge=(s,w)=>s.value/(w.cores*w.rate)
    const load=()=>new Map(hosts.map(w=>[w,{w,busy:0,jobs:[]}]))
    const map=load()
    const score=(job,node,exclude)=>{
      if(c.bySeat&&node.w.team!==job.s.id)return Infinity
      let extra=0
      for(const h of node.jobs)if(h!==exclude&&h.s===job.s){
        if(h.b===job.b)extra+=3
        else if(!c.bySeat)extra+=.25
        if(h.i===job.i)extra+=2
      }
      return extra
    }
    function add(job,bucket){
      bucket.busy+=charge(job,bucket.w)
      bucket.jobs.push(job)
      job.lane.home=bucket.w
    }
    function remove(job,bucket){
      bucket.busy-=charge(job,bucket.w)
      bucket.jobs.splice(bucket.jobs.indexOf(job),1)
    }
    const waiting=[]
    let mean=0
    for(const job of tasks){
      job.value=Math.max(.1,job.s.estimate[job.i])
      mean+=job.value
      const old=map.get(job.lane.home)
      if(old&&(!c.bySeat||old.w.team===job.s.id))add(job,old)
      else {job.lane.home=null;waiting.push(job)}
    }
    mean/=Math.max(1,scale*tasks.length)
    // Keep balancing independent of time to avoid synchronized clocks.
    waiting.sort((a,b)=>b.value-a.value||a.s.id-b.s.id||a.b-b.b||
      (c.rotate&&a.b?((a.i+c.rotate)%a.s.n)-((b.i+c.rotate)%b.s.n):a.i-b.i))
    for(const job of waiting){
      let best=null,low=Infinity
      for(const node of map.values()){
        const test=node.busy+charge(job,node.w)+mean*score(job,node)
        if(test<low){low=test;best=node}
      }
      if(best)add(job,best)
    }
    // Re-admission can itself change a pilot's quota. Let the recovered
    // assignment produce evidence before inducing any further IDRs.
    if(first||!c.redistribute||waiting.length||ctrl.clients.some(s=>s.done<3))return
    const hostsByLoad=[...map.values()].sort((a,b)=>b.busy-a.busy)
    let moved=0
    // Revisit at most one hot owner pair per planning point. A migration
    // cannot move the current command. The new owner encodes an IDR.
    for(const a of hostsByLoad){
      let target=null,cut=null,other=null
      let best=a.busy-(c.minGain??.12)*a.busy
      for(const job of a.jobs){
        for(const b of map.values()){
          if(b===a||b.busy>=best)continue
          const x=a.busy-charge(job,a.w),y=b.busy+charge(job,b.w)
          if(y<best&&b.jobs.length<4){
            const est=Math.max(x,y)+mean*score(job,b)
            if(est<best){best=est;target=b;cut=job;other=null}
          }
          for(const j of b.jobs){
            const u=x+charge(j,a.w),v=y-charge(j,b.w)
            if(u>=best||v>=best)continue
            const est=Math.max(u,v)+mean*(score(job,b,j)+score(j,a,job)+.1)
            if(est<best){best=est;target=b;cut=job;other=j}
          }
        }
      }
      if(target){
        remove(cut,a)
        if(other){remove(other,target);add(other,a)}
        add(cut,target)
        this.count+=other?2:1
        if(++moved>=(c.swaps??1))break
      }
    }
  }
}
// Repair overloads after an eligibility change. Keep the existing bindings
// unless a worker would be left unused or another needs an extra round.
// Four is the wire limit for one command. With fewer than three workers
// per 12-cut camera a second command can be unavoidable.
function spread(s,bank,hosts){
  const slots=new Map(hosts.map(w=>[w,{w,busy:0,indices:[]}]))
  const cost=(i,w)=>s.estimate[i]/(w.cores*w.rate)+w.service
  for(const [i,lane]of bank.entries()){
    const b=slots.get(lane.home)
    if(!b)continue
    b.indices.push(i)
    b.busy+=cost(i,b.w)
  }
  const rows=[...slots.values()],limit=Math.ceil(bank.length/hosts.length)
  for(;;){
    const dest=rows.filter(b=>b.indices.length<limit).sort((a,b)=>a.busy-b.busy)[0]
    if(!dest)return
    const src=rows.filter(b=>b.indices.length>(dest.indices.length?limit:1))
      .sort((a,b)=>b.indices.length-a.indices.length||b.busy-a.busy)[0]
    if(!src)return
    let best,score=Infinity
    for(const i of src.indices){
      const tail=Math.max(src.busy-cost(i,src.w),dest.busy+cost(i,dest.w))
      const price=tail+(bank[i].owner===src.w?3:0)-(bank[i].owner===dest.w?3:0)
      if(price<score){score=price;best=i}
    }
    if(best===undefined)return
    src.indices.splice(src.indices.indexOf(best),1)
    src.busy-=cost(best,src.w)
    dest.indices.push(best)
    dest.busy+=cost(best,dest.w)
    bank[best].home=dest.w
  }
}
