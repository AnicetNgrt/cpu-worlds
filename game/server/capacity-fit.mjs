import {relativeInfo} from './relative-rate.mjs'
// Minimize predicted maximum completion time for an ordered set of
// single-column or two-worker strips. Boundaries lie on macroblocks.
// The cost of the 16-pixel overlap is charged to both neighbors.
import {windows} from './windows.mjs'
import {staticRate} from './worker-rate.mjs'
const W=120,N=W+1
// Never infer speed from a single region timing. A very expensive view
// and a very slow host are otherwise indistinguishable. Paired probes
// belong to a live connection with this exact controller configuration.
export function ownerRates(r,cfg,time,opening=false){
  const o=cfg.cutBalance
  if(o?.capacity!==true||!o.verify||(cfg.regionPad??16)!==16||
     r.crop||r.demand?.active!==r.count||r.demand.reason==='queue'||
     time<r.prediction?.fitNext||new Set(r.parts.map(p=>p.node)).size!==r.count)return
  const rates=[]
  for(const {node} of r.parts){
    const m=node.calibration,age=time-m?.at
    const dynamic=relativeInfo(node,cfg,time)
    const rate=cfg.relativeRate===true?(dynamic?.weight>=1.5&&dynamic.samples>=3?dynamic.rate:staticRate(node,cfg)):
      m?.cfg===cfg&&m.samples>=3&&age>=0&&age<30000?m.rate:staticRate(node,cfg)
    if(!Number.isInteger(node.cores)||node.cores<1)return
    if(!(opening&&o.partialSeed===true&&rate===undefined)&&
       (!Number.isFinite(rate)||rate<.33||rate>3))return
    rates.push(rate)
  }
  return rates
}
function partition(f,cols,paired){
  const prefix=new Float64Array(N)
  const total=f.area(0,0,1920,1080)
  for(let i=1;i<=W;i++)prefix[i]=.76*f.area(0,0,i*16,1080)+.24*total*i/W
  const min=Math.max(4,Math.floor(.55*W/cols)),max=Math.ceil(1.65*W/cols)
  const costs=new Float64Array(N*(cols+1)).fill(Infinity)
  const moments=new Float64Array(N*(cols+1))
  const back=new Uint8Array(N*(cols+1))
  costs[0]=0
  for(let j=0;j<cols;j++){
    const left=cols-1-j,prev=j*N,cap=f.capacity[j]+(paired?f.capacity[j+cols]:0)
    const lo=Math.max((j+1)*min,W-left*max),hi=Math.min((j+1)*max,W-left*min)
    for(let b=lo;b<=hi;b++){
      const end=prefix[Math.min(b+1,W)]
      let best=Infinity,second=Infinity,at=-1
      for(let a=Math.max(j*min,b-max);a<=Math.min(j*max,b-min);a++){
        const next=(end-prefix[Math.max(a-1,0)])/cap
        const score=Math.max(costs[prev+a],next)
        const moment=moments[prev+a]+next*next
        if(score<best||score===best&&moment<second){best=score;second=moment;at=a}
      }
      costs[prev+N+b]=best
      moments[prev+N+b]=second
      back[prev+N+b]=at
    }
  }
  const bounds=Array(cols+1)
  let pos=W
  bounds[cols]=1920
  for(let i=cols;i>0;i--){
    pos=back[i*N+pos]
    bounds[i-1]=pos*16
  }
  return bounds
}
export function fitColumns(f,n,paired,fixed=false){
  const cols=paired?n/2:n
  const edges=fixed?Array.from({length:cols+1},(_,i)=>i*1920/cols):partition(f,cols,paired)
  const rects=Array(n)
  for(let j=0;j<cols;j++){
    const x=edges[j],w=edges[j+1]-x
    if(!paired){rects[j]=[x,0,w,1080];continue}
    const l=Math.max(0,x-16),r=Math.min(1920,x+w+16)
    let best=Infinity,at=544
    for(let y=320;y<=752;y+=16){
      const a=f.area(l,0,r,y+16)/f.capacity[j]
      const b=f.area(l,y-16,r,1080)/f.capacity[j+cols]
      const score=Math.max(a,b)+.07*(a+b)
      if(score<best){best=score;at=y}
    }
    // Dampen the vertical correction on a coarse cost map.
    const y=544+16*Math.round(.8*(at-544)/16)
    rects[j]=[x,0,w,y]
    rects[j+cols]=[x,y,w,1080-y]
  }
  return windows(n,{regionWindows:rects,regionPad:16})
}
