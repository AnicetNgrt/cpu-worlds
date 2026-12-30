// Ordered strips, their helper messages and any outstanding timers use
// the worker's scheduler for the whole order. Node's module cache gives
// each bank its own mutable state and shares the imported dependencies.
import * as primary from './bank-scheduler.mjs?primary'
import * as alternate from './bank-scheduler.mjs?alternate'
import {costBy} from './team-limits.mjs'
import {standbySlot,usingStandby} from './bank-render-routing.mjs'

const forNode=n=>standbySlot(n?.id)?alternate:primary
const current=()=>usingStandby()?alternate:primary
export const WHO=0xffffff
if(primary.WHO!==WHO||alternate.WHO!==WHO||primary.rowsProtocol!==alternate.rowsProtocol)
  throw Error('renderer wire version mismatch')
export const rowsProtocol=primary.rowsProtocol
costBy(who=>current().teamCost(who))
export function shareSettings(read) {
  primary.shareSettings(read)
  alternate.shareSettings(read)
}

// Preserve live status object references held by other server modules.
// Methods on the scheduler itself use its local counters directly.
function live(name) {
  return new Proxy({},{
    get:(_,key)=>current()[name][key],
    set:(_,key,value)=>Reflect.set(current()[name],key,value),
    has:(_,key)=>key in current()[name],
    ownKeys:()=>Reflect.ownKeys(current()[name]),
    getOwnPropertyDescriptor:(_,key)=>{
      const item=Object.getOwnPropertyDescriptor(current()[name],key)
      if(item)return {...item,configurable:true}
    },
    deleteProperty:(_,key)=>Reflect.deleteProperty(current()[name],key)
  })
}
export const sharing=live('sharing')
export const polygon=live('polygon')
export const phase62=live('phase62')

export const activeStrip=(n,v,s)=>forNode(n).activeStrip(n,v,s)
export const emptied=n=>forNode(n).emptied(n)
export const alike=(who,n)=>forNode(n).alike(who,n)
export const ordered=(all,n,...args)=>forNode(n).ordered(all,n,...args)
export const rectangles=(batch,n)=>forNode(n).rectangles(batch,n)
export const closed=(batch,n,self)=>forNode(n).closed(batch,n,self)
export const taken=(n,packet)=>forNode(n).taken(n,packet)
export const gone=n=>forNode(n).gone(n)
export const fillMissed=(batch,n)=>forNode(n).fillMissed(batch)
export const stripHeld=(n,v,t)=>forNode(n).stripHeld(n,v,t)
export const wholeHeld=(n,v,t)=>forNode(n).wholeHeld(n,v,t)
export const wholeDone=(n,job)=>forNode(n).wholeDone(n,job)
export const stripState=n=>forNode(n).stripState(n)
// The third argument means a helper order in the original protocol.
// Identity for a strip order travels separately and never sets that bit.
export const passOrder=(s,o,n=null,home=n??s.of)=>forNode(home).passOrder(s,o,n)
export const wideTeam=(who,crew)=>current().wideTeam(who,crew)
export const parts=(who,rows)=>current().parts(who,rows)
export const drawsPolygons=id=>current().drawsPolygons(id)
export const wholeBarred=(v,t)=>current().wholeBarred(v,t)
export const polyView=who=>current().polyView(who)
export const rememberFields=jobs=>current().rememberFields(jobs)
export const safe=(kind,f)=>current().safe(kind,f)
