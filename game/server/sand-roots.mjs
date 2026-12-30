// No trees on loose sand: the second rule of the picture (stands.hpp of dunes 52), so a trunk that is not drawn stops nobody.
// Switch: PERI_SAND_TREES=1, the picture's own, and only where PERI_DUNES gives deserts. Else nothing changes.
import {readFileSync} from 'node:fs'
import {landforms} from './landforms.mjs'
import {chance} from './dune-roots.mjs'
const f=Math.fround,list=[]
if(process.env.PERI_SAND_TREES==='1'&&landforms.deserts>0&&process.env.PERI_DUNES)for(const l of readFileSync(process.env.PERI_DUNES,'utf8').split('\n')){
  if(!l.trim()||l[0]==='#')continue
  const w=l.trim().split(/\s+/).slice(1).map(Number),n=Math.hypot(w[1],w[2],w[3]);if(w[0]!==0)continue
  list.push([w[1]/n,w[2]/n,w[3]/n,Math.cos(Math.min(3,2.3*w[4]/1e7))])
}
export const over=sand=>{const c=Math.max(0,Math.min(1,f(f(f(sand)-f(.15))/f(1.45))));return f(f(c*c)*f(3-f(2*c)))}
// known: what surfaceHeight told about this place, if it has been asked already; its `sand` is the metres laid on the land last
export const sandyOf=list.length?(u,id,known,height)=>{
  if(!list.some(q=>u[0]*q[0]+u[1]*q[1]+u[2]*q[2]>q[3])||chance(id+77)<=f(.02))return false
  if(known.sand===undefined){known={};height(0,...u,known)}
  return over(known.sand??0)>.25
}:()=>false
