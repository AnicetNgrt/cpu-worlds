// Private gateway adapter. The game loop retains world ownership and
// browser sockets. The deployment owner supplies sealed roster receipts
// through the local release directory. No browser operation controls it.
import {RendererSwitch,liveWorld,paired} from './bank-fleet.mjs'
import {installFleet,keepStandby} from './bank-render-routing.mjs'

const pin=s=>typeof s==='string' && /^[a-f0-9]{64}$/.test(s)
const mark=s=>typeof s==='string' && /^[a-f0-9]{32}$/.test(s)
const integer=v=>Number.isSafeInteger(v)&&v>0
function check(value,message){if(!value)throw Error(message)}

function spec(record) {
  check(record && pin(record.image) && pin(record.world) && integer(record.revision) &&
    typeof record.version==='string' && /^\d+\.\d+\.\d+$/.test(record.version),'invalid release')
  const {revision,version,world,image,places,primes,minimum,members}=record
  check(Array.isArray(members)&&members.length>0&&members.length<=256&&
        members.every(integer)&&new Set(members).size===members.length,'invalid roster')
  check(integer(places)&&integer(primes)&&integer(minimum)&&minimum<=members.length,'invalid startup limits')
  return Object.freeze({revision,version,world,image,places,primes,minimum,members:Object.freeze([...members])})
}

function declared(pack) {
  const plan=spec(pack.plan)
  const rows=pack.receipts
  check(Array.isArray(rows)&&rows.length===plan.members.length,'incomplete receipt list')
  const receipts=new Map()
  for (const w of rows) {
    check(plan.members.includes(w.id)&&!receipts.has(w.id)&&w.image===plan.image&&
      w.world===plan.world&&w.places===plan.places&&w.primes===plan.primes&&
      w.failures===0&&integer(w.serial)&&mark(w.print),'worker startup receipt mismatch')
    const speed=w.pace==null && w.cores==null ? {} : {pace:w.pace,cores:w.cores}
    if(Object.hasOwn(speed,'pace'))check(integer(w.cores)&&w.cores<=64&&
      Number.isFinite(w.pace)&&w.pace>=.15&&w.pace<=1.6,'invalid measured speed')
    receipts.set(w.id,Object.freeze({id:w.id,serial:w.serial,image:w.image,...speed,
      world:w.world,places:w.places,primes:w.primes,print:w.print}))
  }
  return {plan,receipts}
}

function serialize(pack){
  return [pack.plan,[...pack.receipts.values()].map(w=>[w.id,w.serial,w.print,w.cores,w.pace])]
}
function unpack([plan,rows]){
  const {image,world,places,primes}=plan
  return {plan,receipts:rows.map(([id,serial,print,cores,pace])=>({
    id,serial,print,cores,pace,image,world,places,primes,failures:0
  }))}
}

function bind(pack,physical,restoring=false) {
  const proof=new Map(),missing=[]
  for(const [id,w] of pack.receipts){
    const n=physical.get(id)
    if(!n || n.sock?.destroyed!==false || n.realPrint!==w.print){
      missing.push(id)
      if(restoring)proof.set(id,w)
    }
    else proof.set(id,{...w,connection:n})
  }
  return {plan:pack.plan,proof,missing}
}

// A stage and a switch are independent. Incomplete preparation never
// stops the former roster and a newer request can replace it immediately.
export class GatewayHandoff {
  #primary
  #standby
  #clock
  #reference
  #states
  #same
  #drawn
  #time
  #journal
  #reserve
  #isStandby
  #packs=new Map()
  #activate
  #physical
  #controller
  #base
  #next
  #stagedRevision=0
  #problem=null
  #request=null
  #installed=false
  #fallback=null
  #seen=false
  #waiting=[]
  constructor({primary,standby,reference,statesFor,drawsSame,drawnBus,at,journal,
       clock=()=>performance.now(),reserve=keepStandby,activate=installFleet,isStandby=id=>!primary.has(id)}) {
    check(integer(reference)&&typeof statesFor==='function'&&typeof drawsSame==='function'&&
        typeof at==='function'&&journal,'gateway adapter dependencies')
    this.#clock=clock
    this.#primary=primary
    this.#standby=standby
    this.#physical=paired(primary,standby)
    this.#reference=reference
    this.#states=statesFor
    this.#same=drawsSame
    this.#drawn=drawnBus
    this.#time=at
    this.#isStandby=isStandby
    this.#journal=journal
    this.#activate=activate
    this.#reserve=reserve
  }
  // Receipts travel in the same durable record as the route, so the
  // next process needs no operator command to serve the chosen version.
  recover(){
    const snapshot=this.#journal.read()
    if(!snapshot?.deployment)return this.status()
    check(!this.#base && snapshot.deployment.length===2,'invalid saved worker pair')
    return this.prepare(...snapshot.deployment.map(unpack))
  }
  #save(change){
    const from=this.#packs.get(change.from?.image)??this.#next
    const to=this.#packs.get(change.to.image)
    check(to && from && to!==from,'missing worker evidence')
    const pair=[from,to].sort((a,b)=>a.plan.revision-b.plan.revision)
    return this.#journal.commit({...change,deployment:pair.map(serialize)})
  }
  #remember(pack) {
    this.#packs.set(pack.plan.image,pack)
    const s=this.status()
    const keep=new Set([s.active,s.candidate,s.previous,this.#next?.plan,this.#base?.plan]
      .map(q=>q?.image).concat(pack.plan.image))
    for(const id of this.#packs.keys())if(!keep.has(id))this.#packs.delete(id)
  }
  #world() {
    return liveWorld(this.#base.plan.world,this.#primary.get(this.#reference),
                     this.#states,this.#same,this.#time(),this.#drawn)
  }
  status() {
    const current=this.#controller?.status()
    return {epoch:current?.epoch??0,active:current?.active??null,
      previous:current?.previous??null,candidate:current?.candidate??null,
      prepared:this.#next?.plan.image??null,activated:this.#installed,
      pending:this.#request??this.#fallback,connected:this.#seen,waiting:[...this.#waiting],
      problem:this.#problem||current?.problem||current?.storage||null}
  }
  prepare(baseline,alternate) {
    const base=declared(baseline),next=declared(alternate)
    const current=this.#controller?.status()
    check(!this.#base||this.#base.plan.image===base.plan.image||
      current?.active?.image===base.plan.image,'different running roster')
    check(base.plan.world===next.plan.world && base.plan.image!==next.plan.image &&
      next.plan.version!==base.plan.version&&next.plan.revision>base.plan.revision,
      'incompatible replacement')
    check(!base.plan.members.includes(this.#reference) &&
      !next.plan.members.some(id=>id===this.#reference||base.receipts.has(id)) &&
      ![...base.plan.members,...next.plan.members].some(id=>this.#standby.has(id)&&this.#primary.has(id)),'overlapping worker identities')
    if(this.#next?.plan.image===next.plan.image){
      check(JSON.stringify(this.#next.plan)===JSON.stringify(next.plan),'roster collision')
      this.refresh(alternate)
      return this.sample()
    }
    if(this.#next)check(this.#next.plan.revision<next.plan.revision,'older replacement')
    if(current?.active)check(current.active.image===base.plan.image,'base no longer active')
    check(!this.#fallback,'fallback already queued')
    this.#reserve([...base.plan.members,...next.plan.members].filter(this.#isStandby))
    this.#base=base
    this.#next=next
    this.#remember(base)
    this.#remember(next)
    this.#waiting=[]
    this.#problem=null
    this.#request=null
    return this.sample()
  }
  #bindController() {
    const archive=this.#journal.read()
    const a=bind(this.#base,this.#physical,!!archive),b=bind(this.#next,this.#physical,!!archive)
    this.#waiting=[...a.missing,...b.missing]
    if(archive) {
      this.#stagedRevision=archive.highest??archive.to.revision
      const known=[a.plan.image,b.plan.image]
      check(known.includes(archive.to?.image)&&
        (archive.why!=='publish'||!archive.from||known.includes(archive.from.image)),'roster journal mismatch')
    } else if(a.missing.length)return false
    this.#controller=new RendererSwitch({clock:this.#clock,primary:this.#primary,standby:this.#standby,
      journal:{read:()=>this.#journal.read(),commit:e=>this.#save(e)},install:archive?[a,b]:[]})
    if(!archive)this.#controller.stage(a.plan,a.proof,true)
    else {
      this.#activate(this.#controller)
      this.#installed=true
    }
    return true
  }
  refresh(record){
    const pack=declared(record)
    const active=this.#base?.plan.image===pack.plan.image
    const slot=active?this.#base:this.#next
    if(Object.hasOwn(record,'reserve')){
      // Reassign the fallback only to a full, synchronized primary group.
      // Its receipts must be supplied again, even after a gateway restart.
      const {epoch,active:image,replace}=record.reserve??{}
      const state=this.status(),next=this.#next
      check(!Object.hasOwn(record,'retain') && next && this.#base &&
        state.epoch===epoch && state.active?.image===image && image===next.plan.image &&
        state.previous?.image===replace && replace===this.#base.plan.image &&
        !state.candidate && !state.pending && pack.plan.version!==this.#base.plan.version &&
        pack.plan.members.every(id=>id!==this.#reference && this.#primary.has(id) &&
          !this.#standby.has(id) && !this.#isStandby(id)), 'invalid reserve request')
      const {proof}=bind(pack,this.#physical)
      this.#controller.reserve(pack.plan,proof,this.#world(),()=>this.#journal.extend(
        epoch,next.plan,next.plan,[pack,next].map(serialize),{replace,plan:pack.plan}))
      this.#base=pack
      this.#remember(pack)
      return this.sample()
    }
    if(Object.hasOwn(record,'retain')){
      // The signed request must explicitly name the exact membership it
      // consumes. A stale partial receipt list can never shrink a group.
      const {epoch,from}=record.retain??{}
      const current=this.status()
      check(slot && slot===this.#next && slot.plan.image===pack.plan.image &&
          current.active?.image===pack.plan.image &&
          current.previous?.image===this.#base?.plan.image &&
          !current.candidate && !current.pending && current.epoch===epoch &&
          JSON.stringify(from)===JSON.stringify(slot.plan.members) &&
          pack.plan.members.length<slot.plan.members.length,'obsolete drain request')
      for(const [id,row] of pack.receipts){
        const old=slot.receipts.get(id)
        check(old && this.#isStandby(id) && old.serial===row.serial &&
          old.print===row.print && old.cores===row.cores && old.pace===row.pace,
          'different retained receipt')
      }
      const {proof}=bind(pack,this.#physical)
      this.#controller.retain(pack.plan,proof,this.#world(),()=>this.#journal.extend(
        epoch,slot.plan,pack.plan,[this.#base,pack].map(serialize)))
      this.#next=pack
      this.#remember(pack)
      return this.sample()
    }
    if(slot && pack.plan.members.length>slot.plan.members.length) {
      const current=this.status()
      check(slot===this.#next && slot.plan.image===pack.plan.image &&
            current.active?.image===pack.plan.image && current.previous?.image===this.#base.plan.image &&
            !current.candidate && !current.pending,'only the active replacement can grow')
      const added=pack.plan.members.filter(id=>!slot.receipts.has(id))
      for(const [id,old] of slot.receipts){
        const owner=pack.receipts.get(id)
        check(owner && owner.serial===old.serial && owner.print===old.print &&
          owner.cores===old.cores && owner.pace===old.pace,'changed active receipt')
      }
      const print=slot.receipts.values().next().value.print
      for(const id of added){
        check(id!==this.#reference && !this.#base.receipts.has(id) && this.#isStandby(id) &&
              !this.#primary.has(id) && pack.receipts.get(id).print===print,'different bank or build')
      }
      const {proof}=bind(pack,this.#physical)
      this.#reserve(added)
      this.#controller.extend(pack.plan,proof,()=>this.#journal.extend(current.epoch,
         slot.plan,pack.plan,[this.#base,pack].map(serialize)))
      this.#next=pack
      this.#remember(pack)
      return this.sample()
    }
    check(slot&&JSON.stringify(slot.plan)===JSON.stringify(pack.plan),'unknown roster')
    const {proof,missing}=bind(pack,this.#physical)
    const s=this.status()
    if([s.active,s.candidate,s.previous].some(w=>w?.image===pack.plan.image))
      this.#controller.rebind(pack.plan.image,proof)
    this.#remember(pack)
    if(active)this.#base=pack
    else this.#next=pack
    this.#waiting=missing
    return this.status()
  }
  sample() {
    if(!this.#base)return this.status()
    if(!this.#controller&&!this.#bindController())return this.status()
    const fleet=this.#controller
    const world=this.#world()
    this.#seen=!!world
    if(!world){
      const during=fleet.observe(null)
      if(this.#fallback&&this.#fallback.epoch!==during.epoch)this.#fallback=null
      else if(this.#fallback&&during.previous?.healthy&&this.#fallback.image===during.previous.image){
        fleet.fallback(during.epoch,null)
        this.#fallback=null
      }
      return this.status()
    }
    let current=fleet.observe(world)
    if(!this.#installed&&current.active?.ready){
      this.#activate(fleet)
      this.#installed=true
    }
    if(!this.#installed)return this.status()
    if(current.active?.image===this.#next.plan.image || current.candidate?.image===this.#next.plan.image)
      this.#waiting=bind(this.#next,this.#physical).missing
    else if(this.#stagedRevision>=this.#next.plan.revision) this.#waiting=bind(this.#base,this.#physical).missing
    if(current.active?.image===this.#base.plan.image &&
       current.candidate?.image!==this.#next.plan.image &&
       this.#next.plan.revision>this.#stagedRevision){
      const b=bind(this.#next,this.#physical)
      this.#waiting=b.missing
      if(b.missing.length)return this.status()
      fleet.stage(b.plan,b.proof)
      this.#stagedRevision=b.plan.revision
      current=fleet.observe(world)
    }
    if(current.active?.image===this.#next.plan.image)this.#stagedRevision=this.#next.plan.revision
    if(this.#fallback){
      if(this.#fallback.epoch!==current.epoch)this.#fallback=null
      else if(this.#fallback.image===current.previous?.image && current.previous.healthy){
        this.#fallback=null
        fleet.fallback(current.epoch,world)
        return this.status()
      }
    }
    if(this.#request && (this.#request.epoch!==current.epoch ||
        (!current.candidate && this.#next.plan.revision<=this.#stagedRevision)))this.#request=null
    if(this.#request && current.candidate?.image===this.#request.image&&current.candidate.ready){
      const command=this.#request
      this.#request=null
      fleet.publish(command.image,command.epoch,world)
    }
    return this.status()
  }
  take(image,epoch) {
    const current=this.status()
    if(current.active?.image===image)return current
    check(this.#next?.plan.image===image&&integer(epoch)&&current.epoch===epoch &&
      current.active?.image===this.#base.plan.image,'stale promotion')
    check(!this.#fallback && (current.candidate?.image===image||
      this.#next.plan.revision>this.#stagedRevision),'retired replacement')
    this.#request=Object.freeze({image,epoch})
    return this.sample()
  }
  cancel(image,epoch) {
    const s=this.status()
    check(s.epoch===epoch && s.pending?.image===image,'stale cancellation')
    this.#fallback=this.#request=null
    return this.status()
  }
  back(epoch) {
    const state=this.status()
    check(integer(epoch)&&epoch===state.epoch,'stale fallback')
    if(state.active?.image===this.#base?.plan.image&&!state.previous)return state
    check(state.previous,'no previous release')
    this.#request=null
    this.#fallback=Object.freeze({epoch,image:state.previous.image,rollback:true})
    return this.sample()
  }
}
