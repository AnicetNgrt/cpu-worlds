// The live picture of the load, for whoever switched it on in the page (the key left of 1): which VM drew which part of the picture, and
// where the picture is dear. Nothing here runs while nobody watches.
const watchers=new Map() // player -> {send, at}
const CELL=64,WIDE=30,HIGH=17
export function watch(player,send){if(send)watchers.set(player,{send,at:0});else watchers.delete(player)}
// All pieces of a picture are there. areas: [{x,y,w,h,vm,ms}], ms of a thread
export function mapped(player,areas,cores){
  const w=watchers.get(player),t=performance.now()
  if(!w||t-w.at<200)return
  w.at=t
  const density=a=>a.ms/(a.w*a.h),most=Math.max(1e-9,...areas.map(density)),grid=Buffer.alloc(WIDE*HIGH),by=new Map()
  for(const a of areas){
    const heat=Math.round(255*density(a)/most)
    for(let y=Math.floor(a.y/CELL);y<HIGH&&y*CELL<a.y+a.h;y++)for(let x=Math.floor(a.x/CELL);x<WIDE&&x*CELL<a.x+a.w;x++)grid[y*WIDE+x]=heat
    let p=by.get(a.vm);if(!p)by.set(a.vm,p={machine:a.vm,cores:cores(a.vm),work:0,cells:[]})
    p.work+=a.ms;p.cells.push(a.x,a.y,a.w,a.h,Math.max(1,Math.round(a.ms*10)),a.vm)
  }
  const parts=[...by.values()].map(p=>({...p,ms:Math.round(p.work/p.cores)}))
  w.send({loadMap:{machines:by.size,slowest:Math.max(...parts.map(p=>p.ms)),parts,heat:{w:WIDE,h:HIGH,cell:CELL,data:grid.toString('base64')}}})
}
