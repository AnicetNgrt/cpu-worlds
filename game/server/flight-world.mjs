// The last sixteen knots are kept by a drawing VM. Keep their messages too,
// until a picture asks for one. The large fields already have immutable names
// on the gateway. Copy them once per generation, away from the render loop.
import {Worker,isMainThread,parentPort,workerData} from 'node:worker_threads'
import {mkdir,readFile,statfs,writeFile,rename,stat} from 'node:fs/promises'
import {constants,crc32,zstdCompressSync} from 'node:zlib'
import {folder,prune} from './flight-store.mjs'
const rocks=0x3144534b,ice=0x31425250,model=0x31564c53
const windows=[new Map(),new Map()],parts=new Map(),seen=new WeakSet()
const short=(m,key,value,n=32)=>{
  m.set(key,value)
  if(m.size>n)m.delete(m.keys().next().value)
}
export function keepKnot(b,kind){
  if((kind!==rocks&&kind!==ice&&kind!==ice+1)||seen.has(b))return
  seen.add(b)
  if(kind===rocks){short(windows[0],b.readDoubleLE(24),[b]);return}
  const tick=b.readUInt32LE(4)
  if(kind===ice){
    const offset=b.readUInt32LE(20)
    if(!offset)short(parts,tick,new Map(),4)
    parts.get(tick)?.set(offset,b)
  }else if(parts.get(tick)?.size===12){
    short(windows[1],b.readDoubleLE(24),[...parts.get(tick).values(),b])
  }
}

// Traffic does not enter the 184-byte stamp. Preserve both publications of
// each local receiver on the same connection from which the stamp came.
export function traffic(j,b,c){
  if(c!==2&&(c<6||c>9))return
  const streets=j.streets??={}
  const old=streets[c]?.at(-1)
  streets[c]=old&&!b.readUInt32LE(40)?[old,b]:[b]
}

const field=(c,id,t,duration,reset)=>{
  const b=Buffer.alloc(36)
  b.writeUInt32LE(0x31524850);b.writeUInt32LE(id,4);b.writeUInt32LE(12,12)
  b.writeUInt32LE(0x344c4341,16);b.writeUInt32LE(c,20)
  b.writeFloatLE(t,24);b.writeFloatLE(duration,28);b.writeFloatLE(+reset,32)
  return b
}
function commit(c,s,reset){
  const b=Buffer.alloc(48)
  b.writeUInt32LE(0x31524850);b.writeUInt32LE(s.readUInt32LE(4),4);b.writeUInt32LE(24,12)
  b.writeUInt32LE(model,16);b.writeUInt32LE(c,20)
  s.copy(b,24,0,4)
  b.writeUInt32LE([4922912,6563872,8288][c-3],28)
  s.copy(b,32,12,20);b.writeUInt32LE(+reset,40);s.copy(b,44,8,12)
  return b
}
export function required(stamp){
  const files=[],commands=[]
  const air=(c,id,t,span,reset)=>{
    files.push({file:'aircache/air-'+c+'-'+id+'.bin'})
    commands.push(field(c,id,t,span,reset))
  }
  const flux=(b,first)=>{
    const q=Buffer.from(b)
    if(first)q.writeUInt32LE(1,40)
    const name=[q.readUInt32LE(20),q.readUInt32LE(24),q.readUInt32LE(4)].join('-')
    files.push({file:'flux/'+name+'.dat',size:q.readUInt32LE(28),crc:q.readUInt32LE(44)})
    commands.push(q)
  }
  for(const off of [0,16]){
    const c=off/16,id=stamp.readUInt32LE(off),prior=stamp.readUInt32LE(off+4)
    const t=stamp.readFloatLE(off+8),duration=stamp.readFloatLE(off+12)
    if(prior)air(c,prior,t-duration,duration,true)
    air(c,id,t,duration,!prior)
  }
  for(const c of [3,4,5]){
    const off=32+40*(c-3),previous=stamp.readUInt32LE(off+20)
    if(previous)flux(commit(c,stamp.subarray(off+20,off+40),true),true)
    flux(commit(c,stamp.subarray(off,off+20),!previous),!previous)
  }
  for(const pair of Object.values(stamp.streets??{}))pair.forEach((b,i)=>flux(b,!i))
  for(let off=152;off<184;off+=8){
    const t=stamp.readDoubleLE(off)
    if(!t)continue
    const k=off>=168?1:0,packets=windows[k].get(t)
    const file='orbit/'+k+'-'+stamp.toString('hex',off,off+8)+'.bin'
    files.push({file,packets,absent:!packets})
  }
  return {files,commands:Buffer.concat(commands).toString('base64')}
}

export function signature(stamp){
  return stamp.toString('base64')+Object.values(stamp.streets??{}).map(pair=>pair.map(b=>b.toString('base64')).join()).join()
}
let worker,warningAt=0
const sent=new Map(),notices=new Map()
function notice(error){
  if(Date.now()>warningAt){
    console.warn('Flight archive:',error.code||'input unavailable')
    warningAt=Date.now()+10000
  }
}
function writer(){
  if(worker)return worker
  const w=worker=new Worker(new URL(import.meta.url),{workerData:{archive:folder}})
  w.on('error',notice).on('exit',()=>{
    if(worker===w)worker=null
    sent.clear()
    for(const callbacks of notices.values())for(const fn of callbacks)fn(false)
    notices.clear()
  })
  w.on('message',({key,ok})=>{
    if(!ok){sent.delete(key);notice({})}
    for(const fn of notices.get(key)??[])fn(ok)
    notices.delete(key)
  })
  w.unref()
  return w
}
export function preserve(stamp,notify){
  const {files,commands}=required(stamp)
  const hour=String(Math.floor(Date.now()/3600000)).padStart(10,'0')
  for(const file of files){
    const key=hour+'/'+file.file
    if(file.absent||notices.size>=256){notify(false);continue}
    if(!sent.has(key)){
      short(sent,key,true,8192)
      notices.set(key,[])
      writer().postMessage({hour,key,...file})
    }
    notices.get(key)?.push(notify)
  }
  return {hour,files:files.map(x=>x.file),commands}
}

// Compression and directory work never run on the gateway's event loop.
export async function saveInput(base,job){
  const {file,hour,packets,size,crc}=job
  const path=base+'/world/'+hour+'/'+file+'.zst'
  if(await stat(path).catch(()=>null))return
  await mkdir(path.slice(0,path.lastIndexOf('/')),{recursive:true,mode:0o700})
  const bytes=packets?Buffer.concat(packets):await readFile(file)
  if(!bytes.length||size&&(bytes.length!==size||crc32(bytes)!==crc))throw Error('Missing world data')
  const data=zstdCompressSync(bytes,{params:{[constants.ZSTD_c_compressionLevel]:2}})
  const temp=path+'.'+process.pid+'.next'
  await writeFile(temp,data,{mode:0o600})
  await rename(temp,path)
}
if(!isMainThread&&workerData?.archive){
  const base=workerData.archive
  let queue=Promise.resolve(),check=0,space=true,clean=0
  parentPort.on('message',job=>{
    queue=queue.then(async()=>{
      if(Date.now()>=check){
        await mkdir(base,{recursive:true,mode:0o700})
        const fs=await statfs(base)
        space=fs.bavail*fs.bsize>32*2**30
        check=Date.now()+5000
        if(Date.now()>=clean){
          clean=Date.now()+30*60000
          prune(base).catch(notice)
        }
      }
      if(!space)throw Error('Disk reserve')
      await saveInput(base,job)
    }).then(()=>parentPort.postMessage({key:job.key,ok:true}),()=>parentPort.postMessage({key:job.key,ok:false}))
  })
}
