// Trees that dry ground and loose sand leave out. The rules and the dice of the picture (stands.hpp), so a trunk that is not drawn stops nobody.
import {landforms,dryness} from './landforms.mjs'
const f=Math.fround,on=landforms.deserts>0
function chance(k){k>>>=0;k^=k>>>16;k=Math.imul(k,0x7feb352d);k^=k>>>15;k=Math.imul(k,0x846ca68b);k^=k>>>16;return f(f(k>>>8)*f(5.960464478e-8))}
export const bareOf=(u,id)=>on&&dryness(...u)*1.03>.03+.97*chance(id)
// known: what surfaceHeight told about this place, if it has been asked already; its `sand` is the metres laid on the land last
export function sandyOf(u,known,height){
  if(!on)return false
  if(known.sand===undefined)height(0,...u,known={})
  return known.sand>f(.02)&&(known.wet||0)<f(.15)&&(known.weight||0)<.5
}
