// Trees that a desert leaves out. The same rule and the same dice as the picture (dunes.hpp barren and chance, stands.hpp), so a trunk
// that is not drawn stops nobody. Switch: PERI_DUNES, the list of the picture. Not set, or a list that landforms.mjs has turned down: nothing changes.
import {readFileSync} from 'node:fs'
import {landforms} from './landforms.mjs'
const f=Math.fround
export function chance(k){k>>>=0;k^=k>>>16;k=Math.imul(k,0x7feb352d);k^=k>>>15;k=Math.imul(k,0x846ca68b);k^=k>>>16;return f(f(k>>>8)*f(5.960464478e-8))}
const list=[]
if(landforms.deserts>0&&process.env.PERI_DUNES)for(const l of readFileSync(process.env.PERI_DUNES,'utf8').split('\n')){
  if(!l.trim()||l[0]==='#')continue
  const w=l.trim().split(/\s+/).slice(1).map(Number),n=Math.hypot(w[1],w[2],w[3]);if(w[0]!==0)continue
  const seed=Math.trunc(w[12]),turn=j=>f(f(6.2831853)*chance(Math.imul(seed,4)+j))
  list.push({c:[w[1]/n,w[2]/n,w[3]/n],k:1e7/w[4],a:turn(1),b:turn(2),d:turn(3)})
}
const K=[.095,.075,.050,.030,.016,4.7,3.1,4.1,6.3,4.9,5.6,11.3,7.9,12.7,1.7,1.9,2.3].map(f)
function shore(q,x,y,z){
  const one=Math.sin(x*K[5]+y*K[6]-z*K[7]+q.a),two=Math.sin(y*K[8]-x*K[9]+z*K[10]+q.b)
  return K[0]*one+K[1]*two+K[2]*Math.sin(x*K[11]+y*K[12]+z*K[13]+q.d+K[14]*one)+K[3]*Math.sin(y*23-x*19+z*21+q.a+K[15]*two)+K[4]*Math.sin(x*47+y*41-z*38+q.b+K[16]*one)
}
const unit=v=>Math.max(0,Math.min(1,v))
// Share of a place that is desert: 0 outside, 1 inside
export function barren(x,y,z){
  let w=0;if(!list.length)return w
  const n=1/Math.sqrt(x*x+y*y+z*z);x*=n;y*=n;z*=n
  for(const q of list){
    if(x*q.c[0]+y*q.c[1]+z*q.c[2]<.99)continue
    const a=(x-q.c[0])*q.k,b=(y-q.c[1])*q.k,c=(z-q.c[2])*q.k,far=Math.sqrt(a*a+b*b+c*c);if(far>2.3)continue
    const s=shore(q,a,b,c),t=unit((1.12-far-s)*(1/.32)),dry=unit((2.05-far-1.6*s)*(1/1.05))
    w=Math.max(w,t*t*(3-2*t),.62*dry*dry*(3-2*dry))
  }
  return w
}
// Is the tree with this number left out of the picture here?
export const bareOf=list.length?(u,id)=>barren(u[0],u[1],u[2])*1.03>.03+.97*chance(id):()=>false
