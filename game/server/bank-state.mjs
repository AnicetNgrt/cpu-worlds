// All methods run in one event loop. They never open a socket, start a
// machine or wait for a build. Health is sampled by the serving process.
// A renderer request holds its original destination for its entire life.
import {performance} from 'node:perf_hooks'

const digest = value => typeof value === 'string' && /^[a-f0-9]{64}$/.test(value)
const sequence = value => Number.isSafeInteger(value) && value >= 0
function need(test, message) { if (!test) throw new Error(message) }

function frozenPlan(plan) {
  need(plan && typeof plan === 'object', 'missing plan')
  const {revision, image, world, version, members, minimum, places, primes} = plan
  need(sequence(revision) && digest(image) && digest(world), 'unsealed image')
  need(typeof version === 'string' && /^[0-9]+\.[0-9]+\.[0-9]+$/.test(version), 'version')
  need(Array.isArray(members) && members.length > 0 && members.length <= 256 &&
    members.every(i => sequence(i) && i > 0) && new Set(members).size === members.length, 'roster')
  need(sequence(minimum) && minimum > 0 && minimum <= members.length, 'service floor')
  need(sequence(places) && sequence(primes), 'warm-up')
  return Object.freeze({revision,image,world,version,members:Object.freeze([...members]),
    minimum,places,primes})
}

// report is normalized by a trusted local health adapter. No remote request
// can specify its own expected values. In particular a heartbeat is tied
// to this exact slot handle, plan and cold process incarnation.
export function inspectBank(plan, report) {
  if (!report || report.image !== plan.image || report.version !== plan.version ||
      report.world !== plan.world || !sequence(report.sequence) ||
      !digest(report.incarnation) || report.healthy !== true ||
      !Array.isArray(report.workers) || report.workers.length > plan.members.length)
    return {reason:'unverified backend',count:0,complete:false}
  const seen = new Set()
  let count=0,connected=0
  for (const w of report.workers) {
    if (!w || !plan.members.includes(w.id) || seen.has(w.id))
      return {reason:'unrecognized or repeated member',count:0,complete:false}
    seen.add(w.id)
    if (w.image === plan.image && w.places === plan.places &&
        w.primes === plan.primes && w.ready === true) {
      connected++
      if(w.synchronized === true)count++
    }
  }
  const complete = count === plan.members.length
  return {reason:complete ? null : 'incomplete warm-up',count,connected,complete}
}

export class ReleaseBanks {
  #clock
  #maxAge
  #active = null
  #previous = null
  #candidate = null
  #highest = -1
  #epoch = 0
  #live = new WeakMap()
  #change
  #sequence = 0
  #advancing = false
  constructor({clock=()=>performance.now(), maxAge=5000, onChange=()=>{}}={}) {
    need(Number.isFinite(maxAge) && maxAge>0 && typeof clock==='function' &&
      typeof onChange==='function', 'release parameters')
    this.#clock=clock
    this.#maxAge=maxAge
    this.#change=onChange
  }
  restore(record, resolve) {
    need(this.#epoch===0 && this.#highest===-1 && record &&
         sequence(record.epoch) && record.epoch>0 &&
         sequence(record.ordinal) && record.epoch===record.ordinal, 'invalid persisted release')
    const current=frozenPlan(record.to)
    const last=record.from && frozenPlan(record.from)
    const previous=record.why==='publish' && last ? this.stage(last,resolve(last)) : null
    if (previous) {
      this.#previous=this.#live.get(previous)
      this.#candidate=null
    }
    const active=this.stage(current,resolve(current))
    this.#active=this.#candidate
    this.#candidate=null
    this.#highest=Math.max(this.#highest,last?.revision??0,record.highest??0)
    need(sequence(this.#highest), 'invalid staged revision')
    this.#epoch=record.epoch
    return {active,previous}
  }
  #require(handle) {
    const b=this.#live.get(handle)
    need(b && !b.retired,'stale slot')
    return b
  }
  #ok(b, full=false) {
    if (!b || b.retired || b.blocked || b.connected < b.plan.minimum) return false
    const age=this.#clock()-b.at
    return age>=0 && age<=this.#maxAge &&
      (!full || b.count===b.plan.members.length)
  }
  #retire(b) {
    if (!b) return
    b.retired=true
  }
  stage(plan, target, save) {
    plan=frozenPlan(plan)
    need(target!=null && target !== this.#active?.target &&
      target !== this.#previous?.target,'occupied target')
    need(plan.revision > this.#highest,'stale revision')
    // Staging may supersede an invisible, unfinished build. It never
    // touches either the serving route or its rollback target.
    need(plan.version!==this.#active?.plan.version &&
      plan.version!==this.#previous?.plan.version,'version already served')
    const handle=Object.freeze({plan})
    const b={handle,plan,target,serial:-1,count:0,connected:0,at:-Infinity,blocked:false,
      reason:'warming',retired:false,requests:0}
    // Make the new intent durable before retiring an older candidate. If
    // storage is full the pending release and the serving route both survive.
    if (save) need(!save(plan)?.then,'asynchronous intent')
    this.#retire(this.#candidate)
    this.#highest=plan.revision
    this.#candidate=b
    this.#live.set(handle,b)
    return handle
  }
  observe(handle, report, started=this.#clock()) {
    const b=this.#live.get(handle)
    if (!b || b.retired || b.blocked || !Number.isFinite(started) ||
        started < b.at || this.#clock()<started ||
        this.#clock()-started>this.#maxAge) return false
    if (!sequence(report?.sequence) || report.sequence<=b.serial) return false
    const v=inspectBank(b.plan,report)
    b.serial=report.sequence
    b.at=started
    // A current field receipt gates activation. An ordinary weather step
    // is not a lost render connection and cannot evict this generation.
    b.count=v.count
    b.connected=v.connected??0
    b.reason=v.reason
    if (v.complete) b.incarnation=report.incarnation
    return v.complete
  }
  #replace(next, why) {
    need(!this.#advancing,'nested promotion')
    const old=this.#active
    const epoch=this.#epoch+1
    this.#advancing=true
    try {
      // The callback commits a local transaction. No traffic is redirected
      // unless it has returned successfully. No promises on the routing path.
      const result=this.#change({epoch, highest:this.#highest, to:next.plan, from:old?.plan||null, why})
      need(!result?.then,'asynchronous journal')
    } finally { this.#advancing=false }
    this.#active=next
    this.#epoch=epoch
    return this.state()
  }
  // Update membership in the same epoch. Issued frames own snapshots of
  // both the member map and plan. Keep the handle and in-flight counter.
  extend(plan, proof, save) {
    const b=this.#active, next=frozenPlan(plan)
    need(b && !this.#advancing && !this.#candidate && !b.blocked, 'no stable active bank')
    const old=b.plan
    need(['revision','version','world','image','places','primes','minimum']
        .every(k=>next[k]===old[k]) && next.members.length>old.members.length &&
        old.members.every(id=>next.members.includes(id)), 'not a roster extension')
    this.#advancing=true
    try {
      b.target.extend(next,proof,save)
      b.plan=next
    } finally { this.#advancing=false }
  }
  // Give future frames a different immutable target. A frame already in
  // progress still owns its old target through lease(). Only a strict
  // subset of the running image can be retained, with the same minimum.
  retain(plan,target,count,save) {
    const b=this.#active,next=frozenPlan(plan)
    need(b && !this.#advancing && !this.#candidate && !b.blocked &&
         this.#ok(b) && this.#ok(this.#previous),'no stable rollback pair')
    const old=b.plan
    need(['revision','version','world','image','places','primes','minimum']
      .every(k=>next[k]===old[k]) && next.members.length<old.members.length &&
      next.members.every(id=>old.members.includes(id)) &&
      target!==b.target && target.image===b.plan.image && count>=next.minimum &&
      count<=next.members.length,'invalid retained workers')
    this.#advancing=true
    try {
      need(!save()?.then,'asynchronous roster persistence')
      b.target=target
      b.plan=next
      b.connected=next.members.length
      b.count=count
      b.reason=count===b.connected?null:'incomplete warm-up'
      b.at=this.#clock()
    } finally {this.#advancing=false}
  }
  // Once a new version is serving, a separately verified warm reserve can
  // replace the previous group while its machines are prepared for reuse.
  reserve(plan,target,report,save){
    const active=this.#active,old=this.#previous,next=frozenPlan(plan)
    need(!this.#advancing && !this.#candidate && old && old.requests===0 &&
      this.#ok(active) && active.count>=active.plan.minimum,'not ready to replace fallback')
    need(next.world===active.plan.world && next.revision<active.plan.revision &&
      next.version!==active.plan.version && next.image!==active.plan.image &&
      next.image!==old.plan.image && target.image===next.image &&
      !next.members.some(id=>active.plan.members.includes(id)||old.plan.members.includes(id)),
      'overlapping fallback')
    const health=inspectBank(next,report)
    need(health.complete,'fallback not aligned')
    const handle=Object.freeze({plan:next})
    const bank={handle,plan:next,target,serial:report.sequence,incarnation:report.incarnation,
      count:health.count,connected:health.connected,at:this.#clock(),blocked:false,
      reason:null,retired:false,requests:0}
    this.#advancing=true
    try {
      need(!save()?.then,'asynchronous reserve persistence')
      this.#retire(old)
      this.#previous=bank
      this.#live.set(handle,bank)
      return handle
    } finally {this.#advancing=false}
  }
  promote(handle, expectedEpoch=this.#epoch) {
    const b=this.#require(handle)
    if (this.#active===b) return this.state()
    need(expectedEpoch===this.#epoch && b===this.#candidate,'obsolete promotion')
    if (!this.#ok(b,true)) return {...this.state(),pending:b.reason||'stale health'}
    const old=this.#active, retired=this.#previous
    this.#replace(b,'publish')
    this.#candidate=null
    this.#previous=old
    this.#retire(retired)
    return this.state()
  }
  revert(expectedEpoch=this.#epoch, why='rollback') {
    if (expectedEpoch!==this.#epoch || !this.#ok(this.#previous)) return false
    const bad=this.#active
    this.#replace(this.#previous,why)
    this.#previous=null
    bad.blocked=true
    this.#retire(bad)
    return true
  }
  // Recycling the spare slot is a separate, explicit operation. A new
  // image cannot evict streams that still hold the previous generation.
  drain(expectedEpoch) {
    if (expectedEpoch!==this.#epoch || !this.#previous ||
        this.#previous.requests>0 || !this.#ok(this.#active,true)) return false
    this.#replace(this.#active,'drain')
    this.#retire(this.#previous)
    this.#previous=null
    return true
  }
  monitor() {
    if (!this.#ok(this.#active)) return this.revert(this.#epoch,'unhealthy')
    return false
  }
  lease(version=null) {
    // All socket companions opened by one document use the version it
    // received. Never route a request to an unpublished bank.
    const b=version && this.#previous?.plan.version===version &&
      this.#ok(this.#previous) ? this.#previous : this.#active
    need(b!=null && !b.blocked, 'no serving bank')
    need(!version || b.plan.version===version, 'version retired')
    const epoch=this.#epoch
    b.requests++
    let held=true
    const release=()=>{ if (held) { held=false; b.requests-- } }
    return Object.freeze({target:b.target,epoch,plan:b.plan,id:++this.#sequence,
      active:()=>held && b===this.#active && epoch===this.#epoch,release})
  }
  requests(handle) {
    const b=this.#live.get(handle)
    return b?.requests || 0
  }
  state() {
    const describe=b=>b&&Object.freeze({version:b.plan.version,image:b.plan.image,
      revision:b.plan.revision,healthy:this.#ok(b),ready:this.#ok(b,true),
      servedBy:b===this.#candidate?b.count:b.connected,aligned:b.count,expected:b.plan.members.length,inFlight:b.requests,
      status:this.#ok(b,true)?'ready':!Number.isFinite(b.at)?'warming':
        this.#clock()-b.at>this.#maxAge?'stale health':this.#ok(b)&&b!==this.#candidate?'following':b.reason||'unhealthy'})
    return Object.freeze({epoch:this.#epoch,active:describe(this.#active),
      previous:describe(this.#previous),candidate:describe(this.#candidate)})
  }
}
