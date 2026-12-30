// Moving column boundaries inside stationary AVC coordinate systems.
// An admitted camera always owns its own immutable cut array. Coordinates
// are pixels in the final picture. No averaging of different pilot views.
import {staticRate} from './worker-rate.mjs'
const clamp=(v,l,h)=>Math.max(l,Math.min(v,h))
const finite=(v,d,l,h)=>Number.isFinite(v)?clamp(v,l,h):d
const quant=x=>Math.round(x/16)*16
export function prepareEdges(c,r,pool,cfg){
  if(r.flex!==undefined)return
  const p=cfg.regionFlow
  r.flex=null
  if(!p||!c.movingColumns||!pool.length||!pool.every(node=>node.flex)||r.count!==6||r.cuts.length!==6)return
  if(!r.cuts.every((q,i)=>!q.atlas&&q.w===640&&q.x===640*(i%3)&&
      q.h===(i<3?544:536)&&q.y===(i<3?0:544)&&q.index===i))return
  const span=quant(finite(p.span,192,32,256))
  const pad=quant(finite(cfg.regionPad,16,16,48))
  r.flex={
    pad,span,step:quant(finite(p.step,64,16,192)),
    period:finite(p.period,94,0,1000),ease:finite(p.ease,.58,.05,1),
    dead:finite(p.dead,.10,0,.8),gain:finite(p.gain,.23,0,1),
    min:finite(p.min,3.8,0,120),control:!!p.control,
    rows:[0,1].map(()=>[0,640,1280,1920]),
    data:Array(6).fill(0),last:0,version:0,moves:0,frame:-1,terms:0,
    base:r.cuts.map(a=>Object.freeze({...a}))
  }
  r.cuts=layout(r.flex)
}
function layout(e){
  return e.base.map((q,i)=>{
    const row=e.rows[i<3?0:1],k=i%3,x=row[k],end=row[k+1]
    const start=Math.max(0,q.x-e.pad-e.span)
    const stop=Math.min(1920,q.x+640+e.pad+e.span)
    return {...q,x,w:end-x,left:x-start,right:stop-end}
  })
}
// Integrate the measured piecewise-constant cost distribution and invert
// the cumulative work at the two target quantiles. The target share uses
// the intrinsic speed of the owner, never that of the other pilot.
export function rebalance(edges,work,speed,e){
  const total=work[0]+work[1]+work[2],sum=speed[0]+speed[1]+speed[2]
  const normalized=work.map((cost,i)=>cost/speed[i])
  const peak=Math.max(...normalized)
  if(peak<=e.min||peak<=total/sum*(1+e.dead))return edges
  const next=edges.slice()
  let target=0
  for(let i=1;i<=2;i++){
    target+=speed[i-1]*total/sum
    let j=0,used=0
    while(j<2&&used+work[j]<target)used+=work[j++]
    const x=edges[j]+(edges[j+1]-edges[j])*clamp((target-used)/Math.max(.0001,work[j]),0,1)
    const reach=clamp(x-edges[i],-e.step/e.ease,e.step/e.ease)
    const move=quant(reach*e.ease)
    const fixed=640*i
    next[i]=clamp(edges[i]+move,fixed-e.span,fixed+e.span)
  }
  return next
}
export function shotEdges(r,cfg,now){
  const e=r.flex
  if(!e)return null
  if(!e.control&&e.gain>0&&e.terms>=2&&now-e.last>=e.period){
    let changed=false
    for(let i=0;i<2;++i){
      const offset=3*i
      const speed=r.parts.slice(offset,offset+3).map(s=>{
        const n=s.node
        return Math.max(.25,(n.cores||4)/8*finite(staticRate(n,cfg),1,.6,1.6))
      })
      const prev=e.rows[i],work=e.data.slice(offset,offset+3).map((density,k)=>density*(prev[k+1]-prev[k]))
      const next=rebalance(prev,work,speed,e)
      if(next.some((v,i)=>v!==prev[i]))changed=true
      e.rows[i]=next
    }
    if(changed){
      e.version++
      e.moves++
      r.cuts=layout(e)
    }
    e.last=now
  }
  return {e,version:e.version,measure:Array(6),left:6}
}
export function sampleEdge(shot,r,index,frame,cut,renderMs){
  if(!shot||r.flex!==shot.e||shot.version!==shot.e.version||frame<=shot.e.frame)return
  const e=shot.e
  if(!Number.isSafeInteger(frame)||index!==cut.index||!Number.isFinite(renderMs)||renderMs<0||shot.measure[index]!==undefined)return
  if(shot.frame===undefined)shot.frame=frame
  if(shot.frame!==frame)return
  const width=cut.w+Math.min(e.pad,cut.left)+Math.min(e.pad,cut.right)
  shot.measure[index]=clamp(renderMs/8,.01,500)/width
  if(--shot.left!==0)return
  // Only fully resolved pictures change the work estimate. Unrelated
  // protocol delays, retransmits and sibling jobs never enter renderMs.
  const blend=e.terms<2?1:e.gain
  for(let i=0;i<6;i++)e.data[i]+=blend*(shot.measure[i]-e.data[i])
  e.terms++
  e.frame=frame
}
export function trimEdges(area,cut,pad){
  if(pad&&area.visible){
    const l=Math.max(0,cut.left-pad),r=Math.max(0,cut.right-pad)
    if(l||r)area.trim={l,r}
  }
  return area
}
