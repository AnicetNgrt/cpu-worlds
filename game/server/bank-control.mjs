// Single release owner. No deployment command starts a VM or waits for a
// renderer. Only the newest unpublished build can acquire the active slot.
import {ReleaseBanks} from './bank-state.mjs'

const number = n=> Number.isSafeInteger(n) && n>=0
const check = (v,reason)=> {if (!v) throw Error(reason)}

export class Switchboard {
  #journal
  #resolve
  #slots=new Map()
  #request=null
  #persist
  #active
  #previous
  #queued
  #lastError=null
  #unwritten=null
  #retryAt=0
  #loss=null
  #grace
  #restoredAt=null
  #expiry
  #clock
  #onSwitch
  constructor({journal, resolve, persist=()=>{}, intent, onSwitch=()=>{},
               clock=()=>performance.now(), maxAge=5000, lossGrace=0, reconnectGrace=maxAge}) {
    this.#journal=journal
    this.#resolve=resolve
    this.#persist=persist
    this.#clock=clock
    this.#onSwitch=onSwitch
    this.#expiry=reconnectGrace
    this.#grace=lossGrace
    this.routes=new ReleaseBanks({clock,maxAge,onChange:e=>this.#commit(e)})
    const job=journal.read()
    if (job) {
      const {active,previous}=this.routes.restore(job,resolve)
      for (const handle of [active,previous])if(handle)this.#slots.set(handle.plan.image,handle)
      this.#active=active
      this.#restoredAt=this.#clock()
      this.#previous=previous
    }
    if (intent?.plan && intent.epoch===(job?.epoch??0)) {
      // A broken unpublished candidate is not a reason to take a previously
      // published game offline on a restart.
      try { this.prepare(intent.plan, intent.publish, true) }
      catch(error) { this.#lastError='discarded intent: '+error.message }
    }
  }
  #commit(event){
    check(!this.#unwritten,'previous rollback awaits storage')
    try{return this.#journal.commit(event)}
    catch(error){
      // Refuse an unrecorded promotion. A failed disk must never pin
      // players to a broken revision when the last good one is ready.
      // Compare-and-swap and validation errors remain fatal here.
      if(event.why==='publish'||event.why==='drain'||
         !['ENOSPC','EDQUOT','EROFS','EIO'].includes(error.code))throw error
      this.#unwritten=event
      this.#retryAt=this.#clock()+1000
      this.#lastError='rollback awaiting storage '+error.code
    }
  }
  #flush(){
    if(!this.#unwritten||this.#clock()<this.#retryAt)return
    this.#retryAt=this.#clock()+5000
    try{
      this.#journal.commit(this.#unwritten)
      this.#unwritten=null
      this.#lastError=null
    }catch(error){this.#lastError='rollback awaiting storage '+(error.code||error.message)}
  }
  get epoch() {return this.routes.state().epoch}
  #cleanup() {
    for(const [id,h] of this.#slots)if(![this.#active,this.#previous,this.#queued].includes(h))
      this.#slots.delete(id)
    if (!this.#queued) this.#request=null
  }
  #installed(reason) {
    this.#loss=null
    this.#cleanup()
    try {this.#onSwitch({reason,state:this.state()})}
    catch(e){this.#lastError='notification: '+e.message}
  }
  state() {
    return {...this.routes.state(),publishWhenReady:this.#request?.image??null,
      problem:this.#lastError,storage:this.#journal.warning??null}
  }
  // Returns private handles for a health probe. The client never possesses
  // a handle. A late reply cannot refresh a replacement revision.
  probes() {
    return [...this.#slots.values()].map(handle=>({handle,started:this.#clock()}))
  }
  candidate(image) {
    check(image===this.#queued?.plan.image && !!image,'no such pending image')
    return this.#queued
  }
  prepare(plan, publish=false, restoring=false) {
    const current=this.#slots.get(plan?.image)
    if (current) {
      check(plan.revision===current.plan.revision && plan.version===current.plan.version,
        'image collision')
      if (publish && current===this.#queued) return this.publish(plan.image,this.epoch)
      return this.state()
    }
    const target=this.#resolve(plan)
    const handle=this.routes.stage(plan,target,restoring ? null : sealed=>
      this.#persist({plan:sealed,publish:!!publish,epoch:this.epoch}))
    this.#queued=handle
    this.#request=null
    this.#cleanup()
    this.#slots.set(plan.image,handle)
    this.#request=publish ? {image:plan.image,epoch:this.epoch} : null
    this.#lastError=null
    return this.state()
  }
  publish(image, epoch) {
    if (this.#active?.plan.image===image) return this.state()
    const handle=this.candidate(image)
    check(number(epoch) && epoch===this.epoch, 'obsolete publish request')
    if (this.#request?.image!==image || this.#request.epoch!==epoch) {
      this.#persist({plan:handle.plan,publish:true,epoch})
      this.#request={image,epoch}
    }
    return this.#apply()
  }
  #apply() {
    if (!this.#request || this.#request.epoch!==this.epoch) return this.state()
    if (!this.routes.state().candidate?.ready) return this.state()
    const h=this.candidate(this.#request.image)
    const before=this.epoch
    const result=this.routes.promote(h,before)
    if (result.epoch!==before) {
      this.#previous=this.#active
      this.#active=h
      this.#restoredAt=null
      this.#queued=null
      this.#lastError=null
      this.#installed('publish')
    }
    return this.state()
  }
  observe(probe,report) {
    const h=probe.handle
    if (this.#slots.get(h?.plan.image)!==h) return false
    const complete=this.routes.observe(h,report,probe.started)
    if (h===this.#active && this.#restoredAt!==null &&
        this.routes.state().active?.healthy) this.#restoredAt=null
    return complete
  }
  // Reconcile after all reports for this sample have arrived. Neither
  // failed probes nor pending work reissue commands to the fleet.
  reconcile() {
    this.#flush()
    const state=this.state()
    if (state.candidate?.ready && this.#request) {
      try { return this.#apply() }
      catch(e) {
        this.#lastError='journal: '+e.message
        this.#request=null
      }
    }
    // First probes are concurrent. A known-good fallback may answer before
    // an equally good primary. Only give the primary a grace period at boot.
    if (this.#restoredAt!==null && this.#clock()-this.#restoredAt<this.#expiry)
      return this.state()
    if (state.active && !state.active.healthy && state.previous?.healthy) {
      // A few temporarily absent connections can recover on the next
      // signed handshake. A majority loss requires an immediate return.
      this.#loss??=this.#clock()
      if(state.active.servedBy*2>=state.active.expected &&
         this.#clock()-this.#loss<this.#grace)return state
      try {this.rollback(state.epoch,'unhealthy')}
      catch(e) {this.#lastError='rollback: '+e.message}
    } else this.#loss=null
    return this.state()
  }
  rollback(epoch,reason='rollback') {
    check(this.routes.revert(epoch,reason),'no healthy fallback at that epoch')
    this.#active=this.#previous
    this.#restoredAt=null
    this.#previous=null
    this.#request=null
    this.#installed(reason)
    return this.state()
  }
  reserve(plan,target,report,save){
    check(!this.#unwritten&&!this.#queued&&!this.#request&&this.#previous &&
      !this.#slots.has(plan.image),'conflicting release')
    this.#previous=this.routes.reserve(plan,target,report,save)
    this.#slots.set(plan.image,this.#previous)
    this.#cleanup()
  }
  drain(epoch) {
    check(!this.#queued && this.routes.drain(epoch),'still assigned')
    this.#previous=null
    this.#installed('drain')
    return this.state()
  }
}
