// Track actual keyframe delivery on the current render bank. A control
// heartbeat, individual strip or late packet cannot prove a whole picture.
// This runs on the normal gateway clock and never schedules a second job.
// A new service must deliver promptly. After a complete frame allow
// a slow close-up to complete before abandoning this entire release.
const FIRST_MS=6000, ESTABLISHED_MS=12000
export class Delivery {
  #clock
  #epoch=0
  #active=new Map()
  #frames=new WeakMap()
  #progress=0
  constructor(clock){this.#clock=clock}
  update(epoch){
    if(epoch===this.#epoch)return
    this.#active.clear()
    this.#frames=new WeakMap()
    this.#progress=0
    this.#epoch=epoch
  }
  demand(c,r,epoch){
    if(!r?.live||!Number.isSafeInteger(r.count)||r.count<=0)return
    this.update(epoch)
    const now=this.#clock()
    const demand=this.#active.get(r)??{first:now,c,last:now}
    demand.last=now
    this.#active.set(r,demand)
    return demand
  }
  begin(c,r,v,epoch){
    if(!v)return
    const demand=this.demand(c,r,epoch)
    if(demand)this.#frames.set(v,{r,count:r.count,seen:new Set(),demand})
  }
  sent(v,index){
    const f=this.#frames.get(v)
    if(!f||this.#active.get(f.r)!==f.demand ||
       !Number.isInteger(index)||index<0||index>=f.count)return
    f.seen.add(index)
    if(f.seen.size!==f.count)return
    this.#active.delete(f.r)
    this.#frames.delete(v)
    const now=this.#clock()
    this.#progress=now
  }
  expired(epoch) {
    this.update(epoch)
    const now=this.#clock()
    let stalled=false
    for(const [r,d]of this.#active){
      const c=d.c,player=c.main??c
      if(!r.live||c.tiles!==r||player.pause||c.pause||player.socket?.readyState!==1||
        (now-d.last>1000&&!c.waiting&&!r.parts?.some(s=>s.waiting))){
        this.#active.delete(r)
        continue
      }
      if(now-Math.max(this.#progress,d.first)>=(this.#progress>0?ESTABLISHED_MS:FIRST_MS))stalled=true
    }
    return stalled
  }
}
