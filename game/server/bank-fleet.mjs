// The gateway stays the owner of time, input, cameras, simulation and
// browser connections. Only the source of the next image changes.
import {cameraBank,FrameRouter} from './bank-roster.mjs'
import {Switchboard} from './bank-control.mjs'
import {Delivery} from './bank-delivery.mjs'

export function liveWorld(id,source,statesFor,drawsSame,at,drawnBus) {
  if(!source || source.syncing || source.solving || !source.fieldProof?.ready ||
      !source.activeFields?.length || source.fieldProof.queue?.length ||
      source.sock?.destroyed!==false || !Number.isFinite(at))return null
  const states=statesFor(source,at)
  if(!states?.length)return null
  const skipped=[]
  const visible=drawnBus?.(source)
  for(const [i,state] of states.entries()){
    if(typeof state?.now==='string' && state.now.length)continue
    // A missing active state is never equal to another missing state.
    // The solver marks a channel zero only for programs proven not to
    // consume it. That exception must hold on both ends.
    if(!state || visible?.[i]!==0)return null
    skipped.push(i)
  }
  if(skipped.length===states.length)return null
  const expected=states.map(row=>({...row}))
  const fields=[...source.activeFields]
  return {id,fields,matches:n=>{
    if(skipped.length){
      const worker=drawnBus(n)
      if(!skipped.every(i=>worker?.[i]===0))return false
    }
    return !!drawsSame(n,expected)
  }}
}

export function paired(primary,standby){
  return {
    get:id=>primary.get(id)??standby.get(id),
    *values(){yield* primary.values();yield* standby.values()}
  }
}

export class RendererSwitch {
  #board
  #banks=new Map()
  #root
  #delivery
  #tracking=false
  #rejoining=false
  #clock
  #seq=0
  #route=null
  constructor({primary,standby,journal,persist,clock=()=>performance.now(),install=[]}) {
    this.#clock=clock
    this.#delivery=new Delivery(clock)
    this.#rejoining=install.length>0
    this.#root=paired(primary,standby)
    for(const {plan,proof} of install)this.#add(plan,proof,true)
    this.#board=new Switchboard({
      journal,persist,clock,lossGrace:2000,reconnectGrace:20000,
      resolve:plan=>this.#banks.get(plan.image),
      onSwitch:()=>this.#update()
    })
    this.frames=new FrameRouter(this.#board)
    this.#update()
  }
  #add(plan,proof,restoring=false) {
    if(this.#banks.has(plan.image))throw Error('already installed')
    const frozen=Object.freeze({...plan,members:Object.freeze([...plan.members])})
    const target=cameraBank(frozen,proof,this.#root,restoring)
    this.#banks.set(plan.image,target)
  }
  #update() {
    const {active,previous,candidate}=this.#board.state()
    this.#tracking=!!previous
    this.#delivery.update(this.#board.epoch)
    this.#route=active ? this.#banks.get(active.image) : null
    for(const pin of this.#banks.keys()){
      if(![active,previous,candidate].some(group=>group?.image===pin))this.#banks.delete(pin)
    }
  }
  stage(plan,proof,publish=false) {
    this.#add(plan,proof)
    try{
      const answer=this.#board.prepare(plan,publish)
      this.#update()
      return answer
    } catch (e) {this.#banks.delete(plan.image);throw e}
  }
  observe(world) {
    // A complete world is required for forward promotion only. Existing
    // renderer connections and the delivery clock are observable while
    // the reference is refreshing. No new candidate gets field credit.
    if(!world&&!this.#tracking)return this.status()
    ++this.#seq
    for(const probe of this.#board.probes()){
      const bank=this.#banks.get(probe.handle.plan.image)
      this.#board.observe(probe,bank.health(world,this.#seq))
    }
    const state=this.#board.reconcile()
    // A restart is a connection recovery, not a just-issued publication.
    // The restart grace limits how long the old group waits. The frame
    // clock applies from the first healthy sample of the restored group.
    if(this.#rejoining && state.active?.healthy)this.#rejoining=false
    if(!this.#rejoining && state.previous?.healthy && this.#delivery.expired(state.epoch)){
      return this.#board.rollback(state.epoch,'no whole frame')
    }
    return state
  }
  request(c,r,v){
    if(this.#tracking&&!this.#rejoining)this.#delivery.begin(c,r,v,this.#board.epoch)
  }
  blocked(c){
    if(!this.#tracking || this.#rejoining || !c.tiles?.live || c.pause ||
       c.socket?.readyState!==1 || c.socket.bufferedAmount>=5e5)return
    this.#delivery.demand(c,c.tiles,this.#board.epoch)
  }
  sent(v,index){this.#delivery.sent(v,index)}
  publish(pin,epoch,world) {
    if(!world)throw Error('no synchronized snapshot')
    this.observe(world)
    return this.#board.publish(pin,epoch)
  }
  fallback(epoch,world) {
    this.observe(world)
    if(this.status().epoch!==epoch)return this.status()
    return this.#board.rollback(epoch)
  }
  extend(plan,proof,save) {
    this.#board.routes.extend(plan,proof,save)
  }
  retain(plan,proof,world,save){
    if(!world || proof.size!==plan.members.length)throw Error('missing retained connection')
    for(const row of proof.values()){
      if(!this.#route?.has(row.connection))throw Error('retained worker changed')
    }
    const target=cameraBank(plan,proof,this.#root)
    const live=target.health(world,this.#seq)
    const count=live.workers.filter(w=>w.synchronized).length
    if(!live.healthy || live.workers.some(w=>!w.ready))throw Error('unavailable retained worker')
    this.#board.routes.retain(plan,target,count,save)
    this.#banks.set(plan.image,target)
    this.#update()
  }
  reserve(plan,proof,world,save){
    if(!world || proof.size!==plan.members.length)throw Error('missing reserve connection')
    const target=cameraBank(plan,proof,this.#root)
    const report=target.health(world,++this.#seq)
    this.#board.reserve(plan,target,report,save)
    this.#banks.set(plan.image,target)
    this.#update()
  }
  rebind(image,proof){
    const target=this.#banks.get(image)
    if(!target)throw Error('unknown release')
    return target.rebind(proof)
  }
  serving() {return this.#route?.capture()??new Map()}
  enter(c,workers){
    const mayEnter=enterGeneration(c,this.#route,workers,this.#clock())
    if(!mayEnter||!workers.length)this.blocked(c)
    return mayEnter
  }
  get route() {return this.#route}
  status() {return this.#board.state()}
}

// Retain every pilot, side channel, input acknowledgement, region layout
// and browser socket. Once the last frame for this pilot is resolved every
// strip must start a fresh reference chain on this generation. This does
// not change a camera or a frame number.
const current=new WeakMap()
export function enterGeneration(pilot,route,workers,now=performance.now()) {
  if(!route || !pilot.tiles?.live)return true
  const group=pilot.tiles
  if(current.get(group)===route)return true
  const parts=group.parts
  if(!Array.isArray(parts) || !parts.length)return false
  if(parts.every(s=>route.has(s.node))){
    current.set(group,route)
    return true
  }
  // A queued job has not been submitted and its callback tests
  // s.queued===mine. Drop stale requests only after every issued strip
  // finished. A stale queued reference must not stall this pilot.
  if(group.banks)return false
  // Once a late-strip picture was released, its worker may still be busy.
  // Never wait on those tails or let them update the next encoder chain.
  if(parts.some(s=>s.waiting) && (!group.shot?.released||group.ports||group.repair||
     parts.some(s=>s.waiting&&!s.order?.shot?.released))){
    // No fresh reply can enter the new frame. Discharge the outstanding
    // shot once, then let its process clean up normally. Its callbacks
    // carry the old dispatchGeneration and cannot touch these streams.
    group.switchBlockedAt??=now
    if(now-group.switchBlockedAt<1500||group.ports||group.repair ||
       !group.shot||group.shot.c!==pilot)return false
    if(!group.shot.released){
      clearTimeout(group.shot.timer)
      group.shot.released=true
      if(pilot.waiting>0)pilot.waiting--
    }
  }
  group.switchBlockedAt=undefined
  const next=workers.filter(n=>route.has(n) && !n.syncing && !n.solving &&
    !n.sock.destroyed && n.regions)
  if(next.length<Math.min(parts.length,2))return false
  // Check all streams before making the first assignment.
  group.renderGeneration=(group.renderGeneration??0)+1
  const sorted=next.slice().sort((a,b)=>a.id-b.id)
  const offset=(pilot.id>>>0)%sorted.length
  for(let i=0;i<parts.length;i++){
    const s=parts[i]
    s.waiting=0
    s.raced=s.held=false
    s.node=sorted[(offset+i)%sorted.length]
    s.reset=true
    s.queued=null
    s.left=0
    s.tooLate=false
    s.on=null
    s.encoderNode=null
    s.handoff=null
    s.away=null
    s.order=null
  }
  group.lastPlace=null
  pilot.needIDR=true
  current.set(group,route)
  return true
}
