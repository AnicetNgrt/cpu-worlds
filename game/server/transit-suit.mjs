// The same 1.8 metre personal clearance applies across the transfer
// chart, including a pilot just taking off from a fixed platform.
// Keep the terminal upright axis and foot offset when leaving its rig.
import {near,up} from './tether.mjs'
import {wearSuit} from './traveller.mjs'
const down=up.map(v=>-v)
export function transitSuit(p,old,dt){
  if(!near(p))return false
  const rider=p.passenger??(p.plan?.attached?p.plan:null)
  // Older attached pilots have a physical seat but no walking tag yet.
  // Leave their original seat lookup intact until the first stride.
  if(rider&&!rider.foot)return false
  const step=rider?.foot??p.platform?.foot??(p.plan?.ingress?.staged?p.plan.foot:null)
  const route=rider?.terminal??p.plan?.terminal
  let tag
  if(step?.[0]<=-65536)tag=4
  else if(step?.[0]<-1)tag=p.near===2?6:8
  else if(p.outfit?.[0]>=4&&p.outfit[0]<=5)tag=4
  else if(p.outfit?.[0]>=6&&p.outfit[0]<=7)tag=6
  else if(p.outfit?.[0]>=8&&p.outfit[0]<=9)tag=8
  else if(route==='climber'||route==='highwire')tag=4
  else if(route==='skyrail')tag=8
  else if(route==='lunarrail')tag=6
  else tag=p.cableSide===1&&p.near===2?4:p.near===2?6:8
  // crewPeer still uses the walking pose while it is available. Seed
  // the first free frame from that same contact, with no airborne stride.
  if(step)p.outfit=step
  return wearSuit(p,old,dt,tag,tag===6?down:up,false)
}
