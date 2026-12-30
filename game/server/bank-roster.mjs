// The only mutable world lives on the gateway. A candidate is admitted
// solely by observed simulation state on its authenticated connections.
// Render workers never carry player sessions across the switch.
import {createHash} from 'node:crypto'

const hex = s=>typeof s==='string' && /^[a-f0-9]{32}$/.test(s)
const valid = b=>Number.isSafeInteger(b)&&b>=0
const hash = a=>createHash('sha256').update(JSON.stringify(a)).digest('hex')

export function sameFields(current, expected) {
  return Array.isArray(current) && Array.isArray(expected) && expected.length>0 &&
    current.length===expected.length && expected.every((seq,i)=>valid(seq) && seq>0 && seq===current[i])
}

// Call with a fresh view of the existing gateway's shared state. The
// certificate identity, worker hash and startup evidence come from the
// operator's signed-in channel, never a pilot's WebSocket or URL.
function installed(node,owner) {
  return !!(node && owner && node.id===owner.id && node.sock?.destroyed===false &&
    hex(owner.print) && node.realPrint===owner.print && node.shares &&
    node.native && node.spatial && node.regions && node.cached && node.ice &&
    node.kestrel && node.solver)
}
function peer(node) {
  const sock=node?.sock
  if(!sock?.authorized || sock.destroyed)return null
  const fp=sock.getPeerX509Certificate?.()?.fingerprint256
  return typeof fp==='string' && /^(?:[0-9A-F]{2}:){31}[0-9A-F]{2}$/i.test(fp)?fp:null
}
function recorded(row){
  return Object.freeze({...row,verifiedPeer:peer(row.connection)})
}

export function synchronized(node, world, owner) {
  if(!world || !installed(node,owner) || node.syncing || node.solving ||
      !sameFields(node.activeFields,world.fields))return false
  if(!node.fieldProof?.ready || node.fieldProof.queue?.length!==0)return false
  const acknowledged=node.fieldProof.seen
  if(!sameFields(acknowledged?.map(v=>v?.id),world.fields))return false
  // Active solver groups carry composite epoch strings, not counters.
  // Delegate paired worlds and non-rendered channels to the real solver.
  return world.matches(node)===true
}

export function telemetry(plan,owners,connected,world,sequence) {
  const who=[]
  const workers=plan.members.map(id=>{
    const n=connected.get(id)
    const owner=owners.get(id)
    const ready=installed(n,owner) && n===owner.connection && valid(owner.serial) && owner.image===plan.image &&
      owner.world===plan.world && owner.places===plan.places && owner.primes===plan.primes
    who.push([id,ready?owner.serial:0])
    return {id,image:owner?.image,places:owner?.places,primes:owner?.primes,
      ready,synchronized:ready && synchronized(n,world,owner)}
  })
  return {version:plan.version,image:plan.image,world:plan.world,sequence,
          incarnation:hash(who),healthy:world?.id===plan.world,workers}
}

// The render list changes independently of the maps which feed the live
// universe. A frame retains its original list, including any late rescues.
// An arriving machine cannot replace an authenticated connection mid-frame.
function selectable(node) {
  return !!node && !node.sock?.destroyed && !node.syncing && !node.solving
}
function initialSpeed(receipt) {
  const worker=receipt.connection
  if(worker && receipt.cores===worker.cores && Number.isFinite(receipt.pace)){
    // Seed a new authenticated connection once. Preserve learned rates
    // when the same machine is retained for fallback.
    worker.renderBaseline??=receipt.pace
    worker.partPace??=receipt.pace
    worker.pace??=Math.max(.5,Math.min(1.6,receipt.pace))
  }
}

export function cameraBank(plan, owners, physical, restoring=false) {
  const members=new Map()
  for (const id of plan.members) {
    const evidence=owners.get(id)
    if(!evidence || evidence.id!==id || !hex(evidence.print) ||
        evidence.image!==plan.image || evidence.world!==plan.world ||
        evidence.primes!==plan.primes || evidence.places!==plan.places ||
        !valid(evidence.serial) ||
        (!(restoring && evidence.connection===undefined) &&
          (evidence.connection?.id!==id || !evidence.connection.sock)))throw Error('missing installation receipt '+id)
    members.set(id,recorded(evidence))
  }
  for(const r of members.values())initialSpeed(r)
  const bank=Object.freeze({
    image:plan.image,revision:plan.revision,firstMember:plan.members[0],
    // A different installation or certificate still needs an operator
    // receipt. A frame already captured retains its own original socket.
    extend(next,proof,save) {
      const additions=[]
      for(const id of next.members){
        if(members.has(id))continue
        const row=proof.get(id), node=physical.get(id)
        if(!row || row.id!==id || row.image!==plan.image || row.world!==plan.world ||
           row.connection!==node || !installed(node,row) ||
           row.places!==plan.places || row.primes!==plan.primes || !valid(row.serial) ||
           (row.cores!=null && row.cores!==node.cores))throw Error('new renderer not attached '+id)
        additions.push([id,recorded(row)])
      }
      if(!additions.length)throw Error('no additional members')
      for(const [,r] of additions)initialSpeed(r)
      if(save()?.then)throw Error('asynchronous roster persistence')
      for(const [id,r] of additions)members.set(id,r)
      plan=next
    },
    rebind(proof) {
      const changes=[]
      for(const [id,next] of proof){
        const prev=members.get(id)
        if(!prev||next.id!==id||next.image!==plan.image||next.world!==plan.world||
            next.places!==plan.places||next.primes!==plan.primes||
            next.print!==prev.print||!valid(next.serial)||
            next.connection?.id!==id||next.connection?.sock?.destroyed!==false||
            next.connection.realPrint!==prev.print||physical.get(id)!==next.connection)
          throw Error('unverified replacement')
        if(next.connection===prev.connection && next.serial===prev.serial)continue
        if(next.serial<prev.serial || (prev.connection && next.serial===prev.serial))throw Error('obsolete connection receipt')
        changes.push([id,recorded(next)])
      }
      for(const [id,receipt] of changes){members.set(id,receipt);initialSpeed(receipt)}
      return changes.length
    },
    has(n) {
      const expected=members.get(n?.id)
      return installed(n,expected) && expected.connection===n && physical.get(n.id)===n
    },
    capture() {
      const list=new Map()
      for(const [id,receipt] of members) {
        const node=receipt.connection
        // Eligibility and state matching for a particular view remain in
        // the dispatcher's admission, sharing and rescue policies.
        if(bank.has(node))list.set(id,node)
      }
      return list
    },
    health(world,seq) {
      // A shared reference may be between two weather epochs. Physical
      // availability still counts for fallback. No new socket can join
      // through this branch and no member counts as aligned.
      if(!world)return telemetry(plan,members,physical,
        {id:plan.world,fields:[],matches:()=>false},seq)
      // The TLS listener validates the authority, subject and slot before
      // adding a physical member. Reuse an installation only after a fresh
      // hello, the original certificate and a complete state acknowledgement.
      for(const [id,owner] of members) {
        const node=physical.get(id)
        if(!node || node===owner.connection)continue
        const first=restoring && !owner.connection
        if(!first && (!owner.connection?.sock.destroyed || !owner.verifiedPeer ||
          peer(node)!==owner.verifiedPeer || node.cores!==owner.connection.cores))continue
        if(!synchronized(node,world,owner))continue
        const fresh=recorded({...owner,connection:node})
        members.set(id,fresh)
        initialSpeed(fresh)
      }
      return telemetry(plan,members,physical,world,seq)
    }
  })
  return bank
}

// Leave the authority, the ownership of the session and all its sequence
// numbers in place. Use a single local pointer per admission. Helpers and
// retries may come only from the same sealed worker generation.
export function releaseFrame(board) {
  const lease=board.routes.lease()
  try {
    const workers=lease.target.capture()
    if(workers.size<lease.plan.minimum)throw Error('lost readiness between probes')
    return Object.freeze({epoch:lease.epoch,plan:lease.plan,workers,release:lease.release,
      eligible(n) {return workers.get(n?.id)===n && lease.target.has(n) && selectable(n)},
      available() {
        return [...workers.values()].filter(n=>lease.target.has(n) && selectable(n))
      }})
  } catch(e) {lease.release();throw e}
}

// The first order for a frame pins the group. A late retry uses the same
// group even after a promotion or rollback. The key must be an internal
// object shared by the requests of that single camera exposure.
export class FrameRouter {
  #board
  #frames=new WeakMap()
  constructor(board) {this.#board=board}
  frame(key) {
    if(!key || typeof key!=='object')throw Error('frame identity')
    let ticket=this.#frames.get(key)
    if(!ticket){
      ticket=releaseFrame(this.#board)
      this.#frames.set(key,ticket)
    }
    return ticket
  }
  finish(key) {
    const ticket=this.#frames.get(key)
    if(!ticket)return false
    this.#frames.delete(key)
    ticket.release()
    return true
  }
}
