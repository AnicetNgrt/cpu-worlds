// The dealer normally shares the entire pool. With two very different
// frame costs that tends to make both cameras wait for the slow one.
// Give the cheaper camera a quarter of the workers. Reserve at least
// two for late piece recovery, even when a worker leaves the pool.
export class CameraTeams{
  #views=new WeakMap()
  #light
  #heavy
  #size=0
  // Keep the sample with the view that started it. Finishing a frame
  // after a jump must not teach the new view the cost of the old one.
  view(c,jump){
    if(jump||!this.#views.has(c))this.#views.set(c,{recent:[],at:-Infinity})
    return this.#views.get(c)
  }
  drawn(view,cpu,now){
    if(!(cpu>0&&Number.isFinite(cpu)))return
    const a=view.recent
    if(now-view.at>2500)a.length=0
    view.at=now
    if(a.length===5)a.shift()
    a.push(cpu)
    if(a.length===5)view.cost=[...a].sort((a,b)=>a-b)[2]
  }
  update(clients,count,now){
    const previous=this.#light,other=this.#heavy
    this.#light=this.#heavy=undefined
    if(count<6||clients.length!==2||clients.some(c=>c.vms?.wish||c.surround||c.pause))return
    let a=this.#views.get(clients[0]),b=this.#views.get(clients[1])
    if(!a||!b||a.recent.length<5||b.recent.length<5||now-Math.min(a.at,b.at)>2500)return
    if(a.cost>b.cost)[a,b]=[b,a]
    // A lower exit threshold keeps a small change from moving the teams
    // back and forth. Release both teams before changing their roles.
    if(previous===b||other===a)return
    const continuing=previous===a&&other===b
    if(b.cost<a.cost*(continuing?1.5:2))return
    this.#size=count
    this.#light=a
    this.#heavy=b
  }
  limit(c){
    if(!this.#light)return
    const v=this.#views.get(c),small=Math.max(2,Math.round(this.#size/4))
    if(v===this.#light)return small
    if(v===this.#heavy)return this.#size-small
  }
}
