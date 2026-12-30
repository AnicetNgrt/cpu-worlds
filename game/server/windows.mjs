// Visible rectangles in global image coordinates. Decode guard pixels on
// each available edge, then crop them out before presentation.
export const MAX_REGIONS=64
export function regionLimit(cfg,c){
  // A wide grid requires logical lane multiplexing. Never surprise a
  // legacy browser with dozens of new transports or decoder contexts.
  const limit=!c||c.regionCapacity===MAX_REGIONS&&c.regionMux?MAX_REGIONS:c.regionCapacity===29?29:24
  return Number.isInteger(cfg.regionLimit)?Math.max(2,Math.min(limit,cfg.regionLimit)):8
}
// All counts must survive a membership change including non-factorable
// counts. Split relative to the cumulative number of cells so the shorter
// rows receive proportionally fewer scan lines. Grid boundaries lie on
// macroblocks except the final 8 visible lines.
export function gridFor(n,rows=Math.max(1,Math.round(Math.sqrt(n*1080/1920)))){
  if(!Number.isInteger(n)||n<2||n>MAX_REGIONS||!Number.isInteger(rows)||rows<1||rows>n)return null
  const grid=[]
  const y=k=>k===n?1080:Math.round(1080*k/(16*n))*16
  for(let i=0;i<rows;i++){
    const first=Math.round(i*n/rows),last=Math.round((i+1)*n/rows)
    const x=j=>Math.round(120*j/(last-first))*16
    for(let j=0;j<last-first;j++)grid.push([x(j),y(first),x(j+1)-x(j),y(last)-y(first)])
  }
  return grid
}
export function windows(n,cfg){
  let grid=cfg.regionWindows
  if(!Array.isArray(grid)||grid.length!==n){
    const cols=cfg.regionLayout==='columns'?n:cfg.regionColumns
    if(!Number.isInteger(cols)||cols<2||n%cols)return null
    const rows=n/cols
    grid=[]
    for(let i=0;i<rows;i++){
      const y=Math.round(i*1080/(16*rows))*16
      const end=i===rows-1?1080:Math.round((i+1)*1080/(16*rows))*16
      for(let j=0;j<cols;j++){
        const x=Math.round(j*120/cols)*16
        grid.push([x,y,Math.round((j+1)*120/cols)*16-x,end-y])
      }
    }
  }
  if(!Array.isArray(grid)||grid.length<2||grid.length>MAX_REGIONS)return null
  let area=0
  const guard=Math.min(64,Math.max(0,Number(cfg.regionPad??16)&~15))
  const out=[]
  for(const rect of grid){
    if(!Array.isArray(rect)||rect.length!==4||!rect.every(Number.isSafeInteger))return null
    const [x,y,w,h]=rect
    if(x<0||y<0||w<64||h<64||x+w>1920||y+h>1080||x%16||w%16||y%16||(h%16&&y+h!==1080))return null
    if(out.some(a=>a.x<x+w&&x<a.x+a.w&&a.y<y+h&&y<a.y+a.h))return null
    out.push({index:out.length,count:n,x,y,w,h,top:Math.min(y,guard),bottom:Math.min(1080-y-h,guard),
      left:Math.min(x,guard),right:Math.min(1920-x-w,guard)})
    area+=w*h
  }
  return area===1920*1080?out:null
}
// A chain encodes a vertical stack of disjoint, equally wide patches.
// The atlas address is fixed across all reference frames for that chain.
// [x,y,w,h,u,v] maps a visible rectangle to its padded encoder origin.
export function mosaic(n,{regionMosaic:plan,regionPad=16}){
  if(n<2||n>8||!plan)return null
  const {cols,pieces,order}=plan
  const size=pieces*n,rows=size/cols,dx=1920/cols
  if(![cols,pieces,rows,dx,regionPad].every(Number.isSafeInteger)||cols<2||cols>12||rows<2||rows>16||
    pieces<2||pieces>8||dx%16||regionPad%16||regionPad<0||regionPad>32||
    !Array.isArray(order)||order.length!==size||new Set(order).size!==size||
    !order.every(j=>Number.isSafeInteger(j)&&j>=0&&j<size))return null
  const w=dx+regionPad*2
  const y=k=>Math.min(1080,16*Math.round(k*1080/(16*rows)))
  const cuts=[]
  for(let i=0;i<n;i++){
    const atlas=[]
    let h=0
    for(let k=0;k<pieces;k++){
      const j=order[i*pieces+k],row=Math.floor(j/cols),x=(j%cols)*dx
      const l=Math.max(0,Math.min(1920-w,x-regionPad))
      const start=y(row),end=y(row+1)
      const top=Math.max(0,start-regionPad),stop=Math.min(1080,end+regionPad)
      if(end-start<64)return null
      atlas.push([x,start,dx,end-start,x-l,h+start-top])
      h+=stop-top
    }
    if(h>1080)return null
    cuts.push({index:i,count:n,x:0,y:0,w,h,top:0,bottom:0,left:0,right:0,atlas})
  }
  return cuts
}
export function paddedRegion(worker,cut,view){
  const area={worker,view,y:cut.y-cut.top,h:cut.h+cut.top+cut.bottom}
  if(cut.atlas){
    const areas=[],segments=[]
    const pad=(cut.w-cut.atlas[0][2])/2
    for(const [x,y,w,h,u] of cut.atlas){
      areas.push({x,y,w,h})
      const start=Math.max(0,y-pad)
      segments.push([x-u,start,Math.min(1080,y+h+pad)-start])
    }
    return {...area,x:0,w:cut.w,segments,areas}
  }
  if(cut.w){
    area.x=cut.x-cut.left
    area.w=cut.w+cut.left+cut.right
    area.visible={x:cut.x,y:cut.y,w:cut.w,h:cut.h}
  }
  return area
}
export function crop(tile,cut){
  const {visible,segments,areas,trim,...data}=tile
  if(areas)return {...data,areas}
  return {...data,...(visible||{y:cut.y,h:cut.h})}
}
export function unfold(tile){
  if(!tile.areas)return [tile]
  // Timings and byte counts belong to the job as a whole. Count them
  // once and keep the exact set of rectangles for the debug overlay.
  const {areas,...rest}=tile
  return areas.map((a,i)=>({...rest,...a,...(i?{ms:0,encode:0,n:0}:{}),piece:i}))
}
