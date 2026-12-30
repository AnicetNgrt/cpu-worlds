// Estimate relative work, not pixel values. Fit only on timed native
// intersections. Use the same float32 features as the training process.
import {features,footprint} from './footprints.mjs'
import {base,trees} from './tile-model.mjs'
const grid=new Float32Array(30*30*features),row=new Float32Array(features)
const cells=225
export function predict(camera,dest=new Float64Array(cells)){
  // All callers are synchronous. The 30 x 30 scratch array never escapes.
  footprint(camera,30,30,grid)
  let k=0
  for(let y=0;y<15;y++)for(let x=0;x<15;x++){
    let i=(y*60+x*2)*features
    for(let j=0;j<features;j++,i++){
      const a=Math.fround(grid[i]+grid[i+features])
      const b=Math.fround(a+grid[i+30*features])
      row[j]=(b+grid[i+31*features])*.25
    }
    let sum=base
    for(const tree of trees){
      let node=tree[0]
      while(typeof node!=='number')node=tree[node[row[node[0]]<=node[1]?2:3]]
      sum+=node
    }
    dest[k++]=Math.exp(sum)
  }
  return dest
}
// Bilinear interpolation of an integral image is exact on a field of
// constant-cost cells, even at the 8-pixel edge of the final macroblock.
export function integral(estimate){
  const grid=new Float64Array(16*16)
  for(let j=1;j<16;j++){
    let s=0
    for(let i=1;i<16;i++){
      s+=estimate[(j-1)*15+i-1]
      grid[j*16+i]=s+grid[(j-1)*16+i]
    }
  }
  const total=grid[255]
  function point(x,y){
    x=x*(1/128);y=y*(1/72)
    const i=Math.min(x|0,14),j=Math.min(y|0,14),f=x-i,g=y-j,k=i+j*16
    return (grid[k]*(1-f)+grid[k+1]*f)*(1-g)+(grid[k+16]*(1-f)+grid[k+17]*f)*g
  }
  const area=(x,y,w,h)=>point(x+w,y+h)-point(x+w,y)-point(x,y+h)+point(x,y)
  return {total,point,area}
}
export const fixed=[[0,0,640,544],[640,0,640,544],[1280,0,640,544],[0,544,640,536],[640,544,640,536],[1280,544,640,536]]
export const belt=[[0,0,1264,544],[1264,0,240,544],[1504,0,416,544],[0,544,1280,536],[1280,544,288,536],[1568,544,352,536]]
export function padded(f,rect,pad=16){
  const [x,y,w,h]=rect,l=Math.max(0,x-pad),u=Math.max(0,y-pad)
  return f(l,u,Math.min(x+w+pad,1920)-l,Math.min(y+h+pad,1080)-u)
}
export function normalized(grid,flat=0){
  const t=(1-flat)*6/grid.total,u=flat*6/(1920*1080)
  return (x,y,w,h)=>t*grid.area(x,y,w,h)+u*w*h
}
export function price(rectangles,weight,o={}){
  const guard=o.guard??16,penalty=o.area??.07
  let peak=0,sum=0,total=0
  for(const r of rectangles){
    const value=padded(weight,r,guard)
    const area=r[2]*r[3]/345600
    if(area>(o.cap??2.3))return Infinity
    peak=Math.max(peak,value+penalty*Math.max(0,area-1))
    sum+=value
    total+=Math.abs(area-1)
  }
  return peak+(o.edge??.12)*(sum-6)+(o.regular??.006)*total
}
function boundary(lo,hi,unit,q,fn){
  // Invert the work CDF on the legal macroblock lattice. Explicitly
  // compare the adjacent samples. No approximation in the coverage test.
  let a=Math.ceil(lo/unit),b=Math.floor(hi/unit)
  while(a<b){
    const m=(a+b)>>1
    if(fn(m*unit)<q)a=m+1
    else b=m
  }
  if((a-1)*unit>=lo&&Math.abs(q-fn((a-1)*unit))<=Math.abs(q-fn(a*unit)))a--
  return a*unit
}
const plans=[[3,3],[2,2,2],[4,2],[2,4],[1,2,3],[3,2,1],[1,3,2],[2,3,1],[2,1,3],[3,1,2],[1,5],[5,1]]
function split(weight,groups,columns,q,move=0){
  const [a,b,da,db]=columns?[1920,1080,192,128]:[1080,1920,128,192]
  const region=columns?(x,y,w,h)=>[x,y,w,h]:(x,y,w,h)=>[y,x,h,w]
  const primary=columns?t=>weight(0,0,t,1080):t=>weight(0,0,1920,t)
  const out=[]
  let start=0,count=0
  for(let j=0;j<groups.length;j++){
    const n=groups[j],limit=a-(groups.length-j-1)*da
    count+=n
    const cut=count===6?a:boundary(start+da,limit,q,count,primary)
    const end=count===6?a:Math.max(start+da,Math.min(limit-limit%16,cut+(j===0?move:0)))
    const width=end-start
    const secondary=columns?t=>weight(start,0,width,t):t=>weight(0,start,t,width)
    const block=secondary(b)/n
    let pos=0
    for(let k=1;k<=n;k++){
      const next=k===n?b:boundary(pos+db,b-(n-k)*db,q,k*block,secondary)
      out.push(region(start,pos,width,next-pos))
      pos=next
    }
    start=end
  }
  return out
}
export function candidates(weight,o={}){
  const results=[fixed]
  const unit=o.step===64?64:o.step===32?32:16
  const depth=o.depth??4
  for(let j=0;j<Math.min(plans.length,depth);j++){
    for(let a=0;a<2;a++){
      if(o.axis!==undefined&&o.axis!==a)continue
      const plan=plans[j]
      results.push(split(weight,plan,a,unit))
      if(o.search&&j<2)for(const d of [-64,64])results.push(split(weight,plan,a,unit,d))
    }
  }
  return results
}
export function balanced(grid,o={},initial=null){
  const cost=normalized(grid,o.flat??.12)
  const score=r=>price(r,cost,o)
  const old=score(initial||fixed)
  let best=old,rectangles=initial||fixed
  for(const trial of candidates(cost,o)){
    const s=score(trial)
    if(s<best-1.e-6){best=s;rectangles=trial}
  }
  return {old,best,rectangles,gain:1-best/old}
}
