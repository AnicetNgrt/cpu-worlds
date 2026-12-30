/**
 * cfg.halfMotion={enter:120,leave:70}: half the resolution while the camera moves, only where a picture takes long.
 * The first picture of a camera that stands still is a full one again. Absent: nothing changes.
 *
 * Nothing else learns of it: layout, balancer and headers keep the 1920x1080 picture. Only the strip itself is drawn
 * and encoded at half the width and height, and the browser (capability halfMotion) stretches it: shard.half=1.
 * The workers refuse any camera other than 1920x1080. So they get one with twice the field of view, of which only
 * the middle quarter is ordered: the same rays as a picture of 960x540.
 */
const snap=v=>Math.round(v/32)*32
const PAD=32
const MIN=128
// Borders on a grid of 32 with at least MIN between them: a strip that is too narrow gets room from its neighbours.
function spread(edges,end){
  const e=edges.map((v,i)=>i===0?0:i===edges.length-1?end:snap(v)),n=e.length-1
  if(n*MIN>end-31)return null
  for(let i=1;i<n;i++)e[i]=Math.max(e[i],e[i-1]+MIN)
  for(let i=n-1;i>0;i--)e[i]=Math.min(e[i],Math.floor((e[i+1]-MIN)/32)*32)
  return e
}
// Groups that lie side by side along one axis (columns or rows), each cut along the other. null: not such a layout.
function grouped(cuts,a,wa,sa,b,wb,sb){
  const groups=new Map()
  for(const c of cuts){
    const g=groups.get(c[a])
    if(!g)groups.set(c[a],[c])
    else if(g[0][wa]!==c[wa])return null
    else g.push(c)
  }
  const list=[...groups.values()].sort((p,q)=>p[0][a]-q[0][a])
  const ends=(items,at,size,total)=>{
    const e=[0]
    for(const c of items){if(c[at]!==e.at(-1))return null;e.push(c[at]+c[size])}
    return e.at(-1)===total?spread(e,total):null
  }
  const outer=ends(list.map(g=>g[0]),a,wa,sa)
  if(!outer)return null
  const out=new Map()
  for(const [i,g] of list.entries()){
    g.sort((p,q)=>p[b]-q[b])
    const inner=ends(g,b,wb,sb)
    if(!inner)return null
    g.forEach((c,j)=>out.set(c,{[a]:outer[i],[wa]:outer[i+1]-outer[i],[b]:inner[j],[wb]:inner[j+1]-inner[j]}))
  }
  return out
}
// The same strips on a grid of 32, because half of every edge must lie on a macroblock. null: does not fit.
export function halfCuts(cuts){
  if(cuts.some(c=>!c.w||c.atlas))return null
  const at=grouped(cuts,'x','w',1920,'y','h',1080)??grouped(cuts,'y','h',1080,'x','w',1920)
  if(!at)return null
  return cuts.map(c=>{
    const {x,y,w,h}=at.get(c)
    return {...c,x,y,w,h,left:Math.min(x,PAD),right:Math.min(1920-x-w,PAD),top:Math.min(y,PAD),bottom:Math.min(1080-y-h,PAD),half:1}
  })
}
const wide=new WeakMap()
export function halfView(v){
  let q=wide.get(v)
  if(!q)wide.set(v,q={...v,tanHalf:2*v.tanHalf})
  return q
}
export function halfRegion(worker,cut,view){
  return {worker,view,x:480+(cut.x-cut.left)/2,y:270+(cut.y-cut.top)/2,
    w:(cut.left+cut.w+cut.right)/2,h:(cut.top+cut.h+cut.bottom)/2,visible:{x:cut.x,y:cut.y,w:cut.w,h:cut.h}}
}
function moved(a,b){
  if(!a)return false
  const dot=a.forward.reduce((s,x,i)=>s+x*b.forward[i],0),up=a.up.reduce((s,x,i)=>s+x*b.up[i],0)
  // about half a pixel of turning; 3 cm of walking (the unit is 1000 km)
  return dot<1-1e-7||up<1-1e-6||Math.hypot(...a.pos.map((x,i)=>x-b.pos[i]))>3e-8||Math.abs(a.tanHalf/b.tanHalf-1)>1e-3
}
/** The strips for this picture: half ones, or null for the usual ones. Marks the encoders for a key picture on each change. */
export function chooseHalf(c,r,v,cfg,time){
  const o=cfg.halfMotion
  if(!o||!c.halfMotion||!r.resize||r.banks||r.flex||r.guard||r.ports||cfg.regionDepth!==1||v.w!==1920||v.h!==1080||!v.up){
    if(r.half?.on){r.half.on=false;r.half.cuts=null;for(const s of r.parts)s.reset=true}
    return null
  }
  const h=r.half??={on:false,full:null,cuts:null,ratio:2.5,slow:0,entry:0,pose:null,moving:0,at:-Infinity,switches:0}
  if(h.slow>0){
    // What the whole picture takes, or would take. The first half picture tells how much it really saves here.
    if(h.on&&h.entry){h.ratio=Math.max(1.5,Math.min(4,h.entry/h.slow));h.entry=0}
    const full=h.on?h.slow*h.ratio:h.slow
    h.full=h.full==null?full:h.full+.5*(full-h.full)
    h.slow=0
  }
  h.moving=moved(h.pose,v)?h.moving+1:0
  h.pose={pos:v.pos.slice(),forward:v.forward.slice(),up:v.up.slice(),tanHalf:v.tanHalf}
  // Where a picture takes a quarter of a second or more, the first moved camera is already enough.
  let want=h.full!=null&&h.moving>=(h.full>250?1:2)&&h.full>(h.on?o.leave??70:o.enter??120)
  // Back to full while still moving, or down again right after a stop: not more than every half second.
  if(want!==h.on&&h.moving&&time-h.at<500)want=h.on
  const cuts=want?halfCuts(r.cuts):null
  if(!cuts)want=false
  if(want!==h.on){
    h.on=want;h.at=time;h.switches++
    if(want)h.entry=h.full
    for(const s of r.parts)s.reset=true
  }else if(cuts&&h.cuts){
    // spread() can move a strip whose own cut stayed as it was. The encoder needs a key picture whenever the strip really sent moves.
    for(const s of r.parts){
      const a=h.cuts[s.index],b=cuts[s.index]
      if(!a||!b||a.x!==b.x||a.y!==b.y||a.w!==b.w||a.h!==b.h)s.reset=true
    }
  }
  h.cuts=cuts
  return cuts
}
export function noteHalf(r,ms){if(r.half)r.half.slow=Math.max(r.half.slow,ms)}
