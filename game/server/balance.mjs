// A lane keeps an independent inter-frame video stream. Move its actual
// encoder crop only at a keyframe and only after a persistent imbalance.
// Estimate cost on a macroblock lattice from previous finished cuts. No
// access to scene labels, bookmarks or terrain classes is required.
import {restFit} from './rest-fit.mjs'
import {windows} from './windows.mjs'
import {predictive} from './predictive.mjs'
import {evolve} from './evolve.mjs'
import {heatmap} from './heatmap.mjs'

const W=120,H=68
const clip=(v,l,h)=>Math.max(l,Math.min(h,v))
const toGrid=c=>[c.x/16,c.y/16,(c.x+c.w)/16,Math.ceil((c.y+c.h)/16)]
const visible=([x,y,r,b])=>[16*x,16*y,16*(r-x),16*(b-y)-(b===H?8:0)]
const distance=(a,b)=>Math.max(...a.map((v,i)=>Math.abs(v-b[i])))
const length=([x,y,r,b])=>(r-x)*(b-y)
function infer(current,work,flat) {
  // Shrink each estimate towards the overall density. Moving foliage
  // on one edge and a worker missing a timeslice are both poor reasons
  // to rotate all of the encoder reference pictures.
  const mean=work.reduce((a,b)=>a+b)/work.length,unit=W*H/current.length
  const cost=current.map((p,i)=>clip((1-flat)*work[i]*unit/(mean*length(p))+flat,.30,3.8))
  return ([x,y,r,b])=>{
    let total=0
    for(let i=0;i<current.length;i++){
      const a=current[i]
      const w=Math.min(a[2],r)-Math.max(x,a[0])
      if(w<=0)continue
      const h=Math.min(a[3],b)-Math.max(y,a[1])
      if(h>0)total+=cost[i]*w*h
    }
    // Guard pixels and per-scanline setup make skinny strips expensive.
    return (total+2.7*(r-x)+1.4*(b-y))/unit
  }
}
function score(grid,cost){
  let peak=0,l6=0
  for(const p of grid){
    const t=cost(p)
    peak=Math.max(peak,t)
    l6+=t*t*t*t*t*t
  }
  return .72*peak+.28*(l6/grid.length)**(1/6)
}
function two(grid,cost,pick){
  // A local edit re-primes just two regions. Allow rectangles to share
  // either their entire vertical or entire horizontal border.
  for(let i=0;i<grid.length;i++)for(let j=i+1;j<grid.length;j++){
    const a=grid[i],b=grid[j]
    for(const k of [0,1]){
      const z=1-k
      if(a[k+2]!==b[k]||a[z]!==b[z]||a[z+2]!==b[z+2])continue
      const result=grid.slice()
      const s=result[i]=a.slice(),t=result[j]=b.slice()
      let best=Infinity,at=-1
      const step=k?8:10,span=k?10:13
      for(let d=Math.max(a[k]+step,b[k]-span);d<=Math.min(b[k+2]-step,b[k]+span);d++){
        s[k+2]=d;t[k]=d
        const loss=Math.max(cost(s),cost(t))
        if(loss<best){best=loss;at=d}
      }
      if(at<0||Math.abs(at-b[k])<2)continue
      s[k+2]=at;t[k]=at
      pick(result)
    }
  }
}
function strips(grid,cost,cols,pick,ratio){
  const n=grid.length,rows=n/cols
  // Equal integrated density per row, then per column within it.
  // Limit changes to avoid overshoot when a flight turns abruptly.
  function divide(count,end,before,curve){
    const total=curve(end),knots=[0]
    for(let k=1;k<count;k++){
      let a=0,b=end
      const target=total*k/count
      while(b-a>1){
        const m=(a+b)>>1
        if(curve(m)<target)a=m
        else b=m
      }
      const ideal=target-curve(a)<curve(b)-target?a:b
      const raw=before(k)
      const d=Math.round(raw+(ideal-raw)*ratio)
      knots.push(clip(d,knots[k-1]+9,end-9*(count-k)))
    }
    knots.push(end)
    return knots
  }
  for(const move of [true,false]){
    const split=move?divide(rows,H,k=>grid[k*cols][1],y=>cost([0,0,W,y])):[...Array(rows).keys()].map(k=>grid[k*cols][1]).concat(H)
    const result=[]
    for(let i=0;i<rows;i++){
      const y=split[i],b=split[i+1]
      const x=divide(cols,W,k=>grid[i*cols+k][0],x=>cost([0,y,x,b]))
      for(let j=0;j<cols;j++)result.push([x[j],y,x[j+1],b])
    }
    pick(result)
  }
}
export function propose(cuts,work,cols,options={}){
  if(work.length!==cuts.length||work.some(v=>!Number.isFinite(v)||v<=0))return
  const grid=cuts.map(toGrid),unit=W*H/grid.length
  const cost=infer(grid,work,options.flat??.24)
  const baseline=score(grid,cost)
  let result
  function pick(p){
    let changes=0
    for(let i=0;i<p.length;i++){
      if(length(p[i])<.37*unit||length(p[i])>1.92*unit)return
      if(distance(p[i],grid[i]))changes++
    }
    if(!changes)return
    const raw=1-score(p,cost)/baseline
    const gain=raw-(options.penalty??.048)*(changes/grid.length)
    if(gain>0&&(!result||result.gain<gain))result={rects:p.map(visible),gain,raw,changes}
  }
  if(options.strategy!=='rows')two(grid,cost,pick)
  if(options.strategy!=='pair'){
    const ordered=grid.every((a,i)=>i%cols===0?a[0]===0&&(!i||grid[i-cols][3]===a[1]):
      grid[i-1][2]===a[0]&&grid[i-1][1]===a[1]&&grid[i-1][3]===a[3])
    if(ordered)strips(grid,cost,cols,pick,options.rate??.87)
    pick(windows(grid.length,{regionColumns:cols}).map(toGrid))
  }
  return result
}
export function rebalance(c,r,v,cfg,now){
  const o=cfg.cutBalance,d=r.demand,n=r.count
  if(o?.strategy==='predictive'&&o.evolve===true)return evolve(c,r,v,cfg,now,cfg.regionHeat===true?heatmap:undefined)
  if(o?.strategy==='predictive')return (o.rest?restFit(c,r,v,cfg,now):null)??predictive(c,r,v,cfg,now)
  if(!o||n!==12||r.columns!==4||!c.resizeTwelve||r.guard||r.banks||r.flex||r.ports||r.shelter||
      v.w!==1920||v.h!==1080||cfg.regionLead||cfg.regionFlow||!d||d.frames<8||
      r.cuts.length!==n||r.cuts.some(s=>!s.w||s.atlas)||r.parts.some(s=>s.waiting||s.handoff))return false
  const s=r.shaping??={changes:0,probes:0,last:-Infinity,next:-Infinity,repeat:0,first:true}
  if(s.next>now)return false
  s.next=now+clip(o.interval??248,92,2000)
  s.probes++
  const dir=v.forward
  const straight=!s.dir||s.dir.reduce((z,x,i)=>z+x*dir[i],0)>.992
  s.dir=dir.slice()
  if(!straight||d.reason==='link'||d.active<n*.75||d.work.length!==n){s.repeat=0;return false}
  const choice=propose(r.cuts,d.work,r.columns,o)
  if(!choice||choice.gain<(o.threshold??.083)){s.repeat=0;return false}
  const {rects,gain}=choice
  s.predicted=gain
  const close=s.previous&&rects.every((p,i)=>distance(p,s.previous[i])<=(o.delta??80))
  s.repeat=close?s.repeat+1:1;s.previous=rects
  if(s.repeat<(o.votes??2))return false
  const cuts=windows(n,{regionWindows:rects,regionPad:cfg.regionPad})
  if(!cuts){s.repeat=0;return false}
  for(let i=0;i<n;i++)if(distance(toGrid(cuts[i]),toGrid(r.cuts[i])))r.parts[i].reset=true
  d.work=[];d.rev++
  r.previousLease=null
  r.cuts=cuts
  s.last=now;s.next=now+clip(o.dwell??2750,800,30000)
  s.repeat=0;s.changes++
  return true
}
