// Extra *rays* around a 1920 × 1080 camera. A larger wire frame preserves
// the central pixel pitch. Never resize the scene to manufacture a margin.
const extents=[[0,0],[48,32],[96,64],[144,96],[192,128]]
export function field(c,cfg,workers,n=6){
  const level=c.guard
  if(!Number.isInteger(level)||level<1||level>=extents.length||!cfg.guard||level>cfg.guard)return
  if(![6,12,24].includes(n)||cfg.regionColumns!==({6:3,12:4,24:6})[n]||
     cfg.regionLayout||cfg.regionMosaic||cfg.regionWindows||cfg.regionFlow||
     !workers.length||workers.some(n=>!n.windows))return
  const [x,y]=extents[level]
  return {x,y,w:1920+2*x,h:1080+2*y}
}
export function grow(layout,f){
  const cols=({6:3,12:4,24:6})[layout.length]
  if(!cols||layout.some(o=>!o.w||o.atlas))throw Error('Overscan requires a supported regular grid')
  const rows=layout.length/cols
  const x=i=>Math.round(i*f.w/(16*cols))*16
  const y=i=>i===rows?f.h:Math.round(i*f.h/(16*rows))*16
  return layout.map(c=>{
    const col=c.index%cols,row=Math.floor(c.index/cols)
    return {...c,x:x(col),y:y(row),w:x(col+1)-x(col),h:y(row+1)-y(row)}
  })
}
export function enlarge(v,f,remaining){
  if(!f)return
  const px=Math.fround(Math.fround(v.tanHalf)/v.h)
  v.w=f.w;v.h=f.h;v.tanHalf=Math.fround(px*f.h)
  v.guard=remaining||[0,0]
}
