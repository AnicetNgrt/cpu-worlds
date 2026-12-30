// Contact during a saved transfer. Only the free eye can be displaced.
// Distances here match the three tapered shafts in trees.mjs, in metres.
import {trunksNear} from './trees.mjs'
import {caveAt,sweepCave} from './caverns.mjs'
const guard=.248
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const sub=(a,b)=>[a[0]-b[0],a[1]-b[1],a[2]-b[2]]
const mul=(a,k)=>a.map(v=>v*k)
const along=(a,d,k)=>a.map((v,i)=>v+d[i]*k)
const cross=([x,y,z],[a,b,c])=>[y*c-z*b,z*a-x*c,x*b-y*a]
const len=a=>Math.hypot(...a)
const unit=d=>mul(d,1/len(d))

// The minimum of distance to the centre line minus the varying radius
// can occur inside the shaft or on an end cap. The axis projection
// alone is slightly biased on a tapered shaft.
function overlap(shafts,eye,right){
  let depth=1.e-6,normal=null
  for(const {a,b,r0,r1} of shafts){
    const span=sub(b,a),axis=unit(span),v=sub(eye,a)
    const h=dot(v,axis),side=along(v,axis,-h),s=(r1-r0)/len(span)
    const station=Math.min(len(span),Math.max(0,h+s*len(side)/Math.sqrt(1-s*s)))
    const delta=along(v,axis,-station),distance=len(delta)
    const inside=guard+r0+station*s-distance
    if(inside<=depth)continue
    if(distance<1.e-7){
      const offset=along(right,axis,-dot(right,axis))
      normal=unit(len(offset)>1.e-7?offset:cross(axis,Math.abs(axis[1])<.9?[0,1,0]:[1,0,0]))
    }else normal=mul(delta,1/distance)
    depth=inside
  }
  return normal?mul(normal,depth+.003):null
}

// A saved vertical climb resumes on the next step. Reject a recovery
// that leaves that ray under a leaning stem. Project each shaft into
// the horizontal plane and include the full swing of its moving tip.
function openRise(trees,eye){
  const up=unit(eye)
  for(const tree of trees)for(const part of tree.segments){
    const v=sub(part.a,eye),u=sub(part.b,part.a)
    const h=dot(v,up),rise=dot(u,up)
    const sway=part===tree.segments[2]?.0094*tree.height:0
    const radius=guard+.003+Math.max(part.r0,part.r1)+sway
    if(h+Math.max(0,rise)<-radius)continue
    const a=along(v,up,-h),d=along(u,up,-rise)
    const t=Math.max(0,Math.min(1,-dot(a,d)/Math.max(1.e-20,dot(d,d))))
    const side=along(a,d,t)
    if(dot(side,side)<radius*radius)return false
  }
  return true
}

// fit must accept a world-space eye and return either the fitted world
// position or null when the terrain and civic supports reject it.
export function restoreTreeEye(p,planetPosition,fit){
  const local=pos=>mul(sub(pos,planetPosition),1.e6)
  const origin=local(p.pos),time=Number.isFinite(p.instrumentTime)?p.instrumentTime:0
  // trunksNear includes eight metres for crown lean and diameter.
  // Reserve four more for the bounded search around the restored eye.
  const trees=trunksNear(origin,4,undefined,time)
  const shafts=trees.flatMap(tree=>tree.segments)
  const first=overlap(shafts,origin,p.right)
  if(!first)return null
  const cave=caveAt(0,origin,1536)
  const lift=p.plan?.lift??p.escort?.lift
  const climb=lift?.body?.id===0&&!lift.blocked&&!lift.passage&&!lift.street
  let fallback=null
  const probe=offset=>{
    let pos=p.pos
    for(let i=0;i<8;i++){
      pos=fit(along(pos,offset,1.e-6))
      if(!pos)return null
      const eye=local(pos)
      if(len(sub(eye,origin))>2.65)return null
      offset=overlap(shafts,eye,p.right)
      if(offset)continue
      if(cave)for(const h of [0,-.741,-1.424]){
        if(sweepCave(0,along(origin,cave.b,h),along(eye,cave.b,h),.426))return null
      }
      if(climb&&!openRise(trees,eye)){
        fallback??=pos
        return null
      }
      return pos
    }
    return null
  }
  const direct=probe(first)
  if(direct)return direct
  // A wall or another tree may close the shortest route. Search both
  // sides in the tangent plane without crossing the cave surface.
  const up=unit(origin)
  const east=unit(cross(Math.abs(up[1])<.9?[0,1,0]:[1,0,0],up)),north=cross(up,east)
  const samples=climb?16:8
  for(const d of [.24,.61,1.19,1.97,2.49])for(let i=0;i<samples;i++){
    const a=i*2*Math.PI/samples
    const found=probe(along(mul(east,d*Math.cos(a)),north,d*Math.sin(a)))
    if(found)return found
  }
  // A trapped pilot can stand in this opening but cannot depart
  // vertically. Use the existing blocked-lift handling for that case.
  if(fallback)lift.blocked=true
  return fallback
}
