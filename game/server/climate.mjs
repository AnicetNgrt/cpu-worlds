// The weather that the solvers send, for the map in the page and for the drawing VMs (fields.mjs).
import {performance} from 'node:perf_hooks'
import {localPrime,startDirect,curtainOffset} from './fields.mjs'
import {worldSecond} from './clock.mjs'
import {observePelagos} from './sites.mjs'
import {gzip} from 'node:zlib'
import {promisify} from 'node:util'
const compress=promisify(gzip)
const expected=[3*161*80*18*4,4*(257*128*26+193*128*40)]
const gusted=expected[0]+3*161*80*4
const frozen=gusted+2*321*160*4
const swells=frozen+321*160*4
const molten=swells+2*321*160*4
const boreal=molten+3*2049*6*4
const maritime=boreal+4+12*161*80*4
const names=['climate','storm']
const now=()=>performance.now()
const sensors=[0,1].map((id)=>({name:names[id],cells:expected[id]/4,epoch:0,bytes:0}))
const pictures=[null,null]
observePelagos(t=>{
  const pic=pictures[0]
  if(!pic)return null
  const past=pic.previous?.body
  const weight=past&&pic.duration>0?Math.max(0,Math.min(1,(t-worldSecond(pic.start))/pic.duration)):1
  return {body:pic.body,past:weight<1&&past?.length>=161*80*18*4?past:null,weight}
})
let servers=null,online=false
export function worldReport(){
  if(!online)return undefined
  return sensors.map(({at,...item},i)=>{
    const row={...item,age:at?Math.round(now()-at):null}
    row.held=0
    for(const n of servers.values())if(item.epoch&&n.activeFields?.[i]===item.epoch)row.held++
    return row
  })
}
const grids=[
  ['curtain',1,192,40,6,curtainOffset,-130,230],
  ['storm',1,192,128,40,257*128*26,-130,230],
  ['aurelia',1,256,128,26,0,-130,230],
  ['filaments',1,2048,1024,1,257*128*26+193*128*40,0,1],
  // Width describes 4-byte words excluding the last word of each record.
  ['discharge',1,16+(24**3+12**3+6**3)/4+2*96,32,1,257*128*26+193*128*40+2049*1024,0,1],
  ['pelagos',0,160,80,18,0,4,34],
  ['vesper',0,160,80,18,161*80*18,5,48],
  ['glacia',0,160,80,18,161*80*18*2,4,34],
  ['gusts',0,160,80,3,expected[0]/4,0,2],
  ['cryosphere',0,320,160,2,gusted/4,0,1],
  ['swell',0,320,160,1,frozen/4,0,1],
  ['volcanism',0,320,160,2,swells/4,0,1],
  ['aurora',0,2048,6,3,molten/4,0,2],
  ['condensate',0,160,80,3,boreal/4+1,0,2],
  ['shear',0,160,80,9,boreal/4+1+3*161*80,0,8],
  ['motion',1,512,256,3,257*128*26+193*128*40+2049*1024+32*(17+(24**3+12**3+6**3)/4+2*96)+1,0,2],
]
// Exact published volume, including periodic ghost column, for the debugger.
// The browser issues requests only while the live map is visible.
export async function climateData(req,res){
  const grid=grids.find(g=>g[0]===req.url.split('?')[0].split('/').pop())
  if(!grid)return res.writeHead(404).end()
  const [,i,w,h,d,offset,low,high]=grid
  const p=pictures[i]
  if(!p||p.body.length<4*(offset+(w+1)*h*d))return res.writeHead(204).end()
  if(req.headers['x-seen-volume']===String(p.id))return res.writeHead(304).end()
  let body=p.body.subarray(4*offset,4*(offset+(w+1)*h*d))
  const headers={'Content-Type':'application/octet-stream','Vary':'Accept-Encoding',
    'X-Volume':[p.id,p.step,w,h,d,low,high,p.duration,p.dt,Math.max(0,now()*.001-p.start)].join(',')}
  if(/(?:^|,|\s)gzip(?:,|\s|$)/.test(req.headers['accept-encoding']||'')){
    // At most one asynchronous encode per solver version and cutaway.
    // Full fidelity in the debugger, without large write bursts in flight.
    p.previews??=new Map()
    const name=grid[0]
    if(!p.previews.has(name))p.previews.set(name,compress(body,{level:1}))
    try{
      body=await p.previews.get(name)
      headers['Content-Encoding']='gzip'
    }catch{p.previews.delete(name)}
  }
  if(res.destroyed)return
  headers['Content-Length']=body.length
  res.writeHead(200,headers)
  let at=0
  function part(){
    if(res.destroyed||res.writableEnded)return
    const end=at+32768
    if(end>=body.length)return res.end(body.subarray(at))
    const flowing=res.write(body.subarray(at,end))
    at=end
    if(flowing)setTimeout(part,7)
    else res.once('drain',part)
  }
  part()
}
export function epoch(){
  if(online)return sensors.map(s=>s.epoch)
}
const header=(id,len,type,offset)=>{
  const data=Buffer.allocUnsafe(24)
  for(const [i,n] of [0x31524850,id,0,len,type,offset].entries())data.writeUInt32LE(n>>>0,4*i)
  return data
}
export function prime(node){if(online)localPrime(node)}
export function climate(nodes,port=9445){
  servers=nodes
  online=true
  return startDirect(nodes,pictures,sensors,port,header)
}
