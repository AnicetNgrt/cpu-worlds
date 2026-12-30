// Out-of-band solver input, paced transfers over authenticated renderer
// connections. A commit enters each worker's FIFO at the same camera boundary.
import tls from 'node:tls'
import {readFileSync as file} from 'node:fs'
import {performance} from 'node:perf_hooks'
import {localPrime,startDirect,curtainOffset} from './fields.mjs'
import {worldSecond} from './clock.mjs'
import {observePelagos} from './sites.mjs'
import {gzip} from 'node:zlib'
import {promisify} from 'node:util'
const compress=promisify(gzip)
const direct=process.env.PERI_DIRECT_WORLD==='1'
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
const pictures=[null,null],inbound=[null,null],sessions=[null,null]
observePelagos(t=>{
  const pic=pictures[0]
  if(!pic)return null
  const past=pic.previous?.body
  const weight=past&&pic.duration>0?Math.max(0,Math.min(1,(t-worldSecond(pic.start))/pic.duration)):1
  return {body:pic.body,past:weight<1&&past?.length>=161*80*18*4?past:null,weight}
})
let sequence=0,servers=null,online=false
export function worldReport(){
  if(!online)return undefined
  return sensors.map(({at,...item},i)=>{
    const row={...item,age:at?Math.round(now()-at):null}
    if(direct){
      row.rendered=0
      for(const n of servers.values())if(!n.sock.destroyed&&item.epoch&&n.fieldProof?.seen[i]?.id===item.epoch)row.rendered++
    }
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
function activate(node,pic){
  const payload=Buffer.allocUnsafe(8)
  payload.writeFloatLE(worldSecond(pic.start),0)
  payload.writeFloatLE(pic.duration,4)
  node.sock.write(Buffer.concat([header(pic.id,8,105,pic.channel),payload]))
}
export function prime(node){
  if(!online||!node.volumes)return
  if(direct)return localPrime(node)
  // On reconnect, seed both endpoints of the current interpolation before
  // the scheduler can reuse this VM. Do not mix different weather in a frame.
  const queue=[]
  for(const pic of pictures)if(pic){
    if(pic.previous)queue.push(pic.previous)
    queue.push(pic)
  }
  node.weather={queue,position:new Map(),staged:[0,0]}
  node.syncing=queue.length>0
}
function piece(node,img){
  const w=node.weather
  const p=w.position.get(img.id)??0
  const end=Math.min(p+32768,img.body.length)
  const head=header(img.id,end-p,104,p+img.channel*0x80000000)
  node.sock.cork()
  node.sock.write(head)
  node.sock.write(img.body.subarray(p,end))
  node.sock.uncork()
  if(end===img.body.length){
    w.staged[img.channel]=img.id
    w.position.delete(img.id)
    return true
  }
  w.position.set(img.id,end)
  return false
}
function transfer(){
  const nodes=[...servers.values()].filter(n=>n.volumes&&!n.sock.destroyed)
  if(!nodes.length)return
  for(const node of nodes){
    if(node.sock.writableLength>98304)continue
    if(!node.weather)prime(node)
    const w=node.weather
    if(w.queue.length){
      if(piece(node,w.queue[0])){
        activate(node,w.queue.shift())
        node.syncing=w.queue.length>0
      }
      continue
    }
    for(const pic of inbound){
      if(pic&&w.staged[pic.channel]!==pic.id){
        piece(node,pic)
        break
      }
    }
  }
  for(const pic of inbound)if(pic){
    const i=pic.channel
    if(nodes.some(n=>n.syncing||n.weather?.staged[i]!==pic.id))continue
    pic.start=now()*.001+.015
    pic.duration=pic.interval*.001
    for(const n of nodes)activate(n,pic)
    const last=pictures[i]
    if(last)last.previous=null
    pic.previous=last
    pictures[i]=pic
    inbound[i]=null
    Object.assign(sensors[i],{epoch:pic.id,step:pic.step,seconds:pic.step*pic.dt,
      ms:pic.ms,at:now(),updates:(sensors[i].updates||0)+1,
      bytes:sensors[i].bytes+pic.body.length,transfer:Math.round(now()-pic.received)})
  }
}
function accept(socket){
  const cn=socket.getPeerCertificate().subject?.CN
  if(!socket.authorized||!/^node-[12]$/.test(cn))return socket.destroy()
  const i=Number(cn.slice(5))-1
  sessions[i]?.destroy()
  sessions[i]=socket
  sensors[i].online=true
  socket.setTimeout(30000,()=>socket.destroy())
  socket.setNoDelay(true)
  let header=Buffer.allocUnsafe(32),body=null,used=0
  socket.on('data',data=>{
    let offset=0
    while(offset<data.length){
      const target=body||header
      const end=Math.min(data.length-offset,target.length-used)
      data.copy(target,used,offset,offset+end)
      offset+=end
      used+=end
      if(used<target.length)continue
      used=0
      if(!body){
        const size=header.readUInt32LE(12)
        if(header.readUInt32LE(0)!==0x34564c43||header.readUInt32LE(4)!==i||
           (size!==expected[i]&&!(i===0&&(size===gusted||size===frozen||size===swells||size===molten||size===boreal||size===maritime))))return socket.destroy()
        body=Buffer.allocUnsafe(size)
        continue
      }
      if(!inbound[i]){
        const id=++sequence
        inbound[i]={id,channel:i,body,received:now(),
          step:header.readUInt32LE(16),ms:Math.round(header.readUInt32LE(20)*.001),
          dt:header.readUInt32LE(24),interval:Math.min(30000,Math.max(1000,header.readUInt32LE(28)))}
      }else sensors[i].skipped=(sensors[i].skipped||0)+1
      body=null
    }
  })
  socket.on('error',()=>socket.destroy())
  socket.on('close',()=>{
    if(sessions[i]===socket){
      sensors[i].online=false
      sessions[i]=null
    }
  })
}
export function climate(nodes,port=9445){
  servers=nodes
  online=true
  if(direct)return startDirect(nodes,pictures,sensors,port,header)
  const listener=tls.createServer({
    key:file('physics/gateway.key'),cert:file('physics/gateway.crt'),ca:file('physics/ca.crt'),
    requestCert:true,rejectUnauthorized:true,minVersion:'TLSv1.3',handshakeTimeout:4000
  },accept)
  const timer=setInterval(transfer,5)
  listener.on('close',()=>clearInterval(timer))
  return listener.listen(port,'::')
}
