// Single module instance per gateway process. Only code in the local
// release controller may publish routes. No HTTP command is exposed here.
let fleet=null
const privateIds=new Set()
export function keepStandby(ids) {
  for(const id of ids){
    if(!Number.isSafeInteger(id)||id<1)throw Error('standby identity')
    privateIds.add(id)
  }
}
export function installFleet(controller){
  if(!controller?.route)throw Error('current group not verified')
  if(fleet && fleet!==controller)throw Error('another fleet in service')
  fleet=controller
}
export const servingNodes=all=>fleet ? fleet.serving():all
// The first node is the continuing field authority. Every connected
// machine is still refreshed, but an inactive group has no vote on
// advancing the shared field epoch.
export function fieldVoters(primaries) {
  if(!fleet)return primaries
  const list=fleet.serving()
  const ref=primaries.get(1)
  if(ref)list.set(1,ref)
  return list
}
export function servePilot(pilot,workers){
  return !fleet||fleet.enter(pilot,workers)
}
export function participating(node){
  return fleet ? fleet.route.has(node):!privateIds.has(node.id)
}
// A rescue launched for an already issued view must keep the original
// worker cohort. The map is captured at admission, never re-selected.
// Active workers are already included in servingNodes(). Selecting
// supply twice advances its throttle twice for the same frame.
export const standbyHelpers=helpers=>fleet ? new Map() : !privateIds.size ? helpers :
  new Map([...helpers].filter(([,n])=>participating(n)))
export function sharingNodes(all,home,both) {
  if(!fleet){
    const physical=both(all)
    if(!privateIds.size)return physical
    return new Map([...physical.values()].filter(participating).map(n=>[n.id,n]))
  }
  if(!fleet.route.has(home))return null
  return fleet.serving()
}

export function beginDelivery(c,r,v){fleet?.request(c,r,v)}
export function sentStrip(v,index){fleet?.sent(v,index)}

// The physical slot selects the same scheduler until its last reply,
// including old cohorts finishing a picture after the route has moved.
export const standbySlot=id=>privateIds.has(id)
// The physics query follows the same published route as a frame, including a return to the previous bank.
export function stoneContactActive(){
  return (fleet?.route?.revision??0)>=124
}
export function mossContactActive(){
  return (fleet?.route?.revision??0)>=137
}
export function usingStandby(){
  return !!fleet && privateIds.has(fleet.route?.firstMember)
}

// The dispatcher returns early if nobody can draw. Keep the delivery
// guard alive in this case too, before there is an order to observe.
export function noWorkers(clients){
  if(fleet)for(const pilot of clients)fleet.blocked(pilot)
}

export function blockedPilot(pilot){fleet?.blocked(pilot)}
