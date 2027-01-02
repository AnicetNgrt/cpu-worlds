// A flight is a sequence of independently readable gzip members. A crashed
// process loses at most the tail, and exports need no recompression. All
// releases on this gateway use the same directory, outside the code slots.
import {createHash,randomBytes} from 'node:crypto'
import {mkdir,readdir,readFile,rename,writeFile,stat,statfs,rm,appendFile} from 'node:fs/promises'
import {createReadStream} from 'node:fs'
import {resolve} from 'node:path'
import {gzip,gunzip} from 'node:zlib'
import {promisify} from 'node:util'
import {Readable} from 'node:stream'
import {pipeline} from 'node:stream/promises'
import {clip} from './flight-pack.mjs'
import {inspect} from './flight-focus.mjs'

const compress=promisify(gzip),decompress=promisify(gunzip)
const day=86400000, GiB=2**30
const isOwner=s=>typeof s==='string'&&/^[a-f0-9]{48}$/.test(s)
export const isFlight=s=>typeof s==='string'&&/^\d{13}-[a-f0-9]{16}$/.test(s)
const hash=v=>createHash('sha256').update(v).digest('hex')
const parsed=async file=>JSON.parse(await readFile(file,'utf8'))
const index=n=>String(n).padStart(8,'0')+'.gz'
const quietly=async fn=>{try{return await fn()}catch{return null}}
const directories=async path=>(await readdir(path,{withFileTypes:true}).catch(()=>[])).filter(d=>d.isDirectory()).map(d=>d.name)
const atomic=async (file,body)=>{
  const temp=file+'.next'
  await writeFile(temp,body,{mode:0o600})
  await rename(temp,file)
}
export const folder=resolve(process.env.PERI_FLIGHTS||'.flights')
export function shelf(key,root=folder){
  if(!isOwner(key))throw Error('Missing browser key')
  const base=root+'/runs/'+hash(key)
  return {
    base,
    async recent(before='z'){
      const names=(await directories(base)).filter(n=>isFlight(n)&&n<before).sort().reverse().slice(0,40)
      const rows=await Promise.all(names.map(n=>quietly(()=>parsed(base+'/'+n+'/summary.json'))))
      return rows.filter(s=>s&&s.frames)
    },
    path(id){
      if(!isFlight(id))throw Error('Invalid run')
      return base+'/'+id
    }
  }
}

export class Journal {
  constructor(shelf,onFailure,started=Date.now()){
    this.id=started+'-'+randomBytes(8).toString('hex')
    this.path=shelf.path(this.id)
    this.summary={id:this.id,started,seconds:0,frames:0,chunks:0,shown:0,profiled:0,bytes:0}
    this.onFailure=onFailure
    this.queue=mkdir(this.path,{recursive:true,mode:0o700}).catch(()=>this.fail())
    this.backlog=0
    this.lines=[]
    this.length=0
    this.serial=0
    this.span={}
  }
  fail(){
    if(!this.failed){this.failed=true;this.onFailure?.()}
  }
  add(row){
    if(this.failed||this.closed)return
    const span=this.span
    span.end=Math.floor(row.ms||0)
    if(row.kind==='camera'){
      span.first??=row.frame
      span.last=row.frame
      span.at=this.summary.lastCameraMs=span.end
    }else if(row.kind==='world')span.world=1
    else if(row.kind==='palette'||row.kind==='start'||row.kind==='settings'||row.kind==='config')span.setup=1
    else if(row.kind==='machines'||row.kind==='machineCode')span.probes=1
    const s=JSON.stringify(row)+'\n'
    this.lines.push(s)
    this.length+=s.length
    if(this.length>=768*1024)this.flush()
  }
  flush(mark){
    if(this.failed||this.closed||!this.lines.length)return this.queue
    if(this.backlog>12*1024*1024){this.fail();return this.queue}
    const n=this.serial++,text=this.lines.join(''),state={...this.summary,chunks:n+1}
    const range=JSON.stringify({n,...this.span})+'\n'
    this.span={}
    this.backlog+=text.length
    this.lines=[];this.length=0
    this.queue=this.queue.then(async()=>{
      if(this.failed)return
      const data=await compress(text,{level:2})
      await atomic(this.path+'/'+index(n),data)
      await appendFile(this.path+'/ranges.jsonl',range,{mode:0o600})
      this.summary.bytes+=data.length+range.length
      this.summary.chunks=n+1
      if(mark)await appendFile(this.path+'/timeline.jsonl',JSON.stringify({...mark,n})+'\n',{mode:0o600})
      await atomic(this.path+'/summary.json',JSON.stringify({...state,bytes:this.summary.bytes}))
    }).catch(()=>this.fail()).finally(()=>this.backlog-=text.length)
    return this.queue
  }
  close(mark){
    this.summary.ended=true
    const done=this.flush(mark)
    this.closed=true
    return done
  }
}

async function* member(path,n){
  const text=(await decompress(await readFile(path+'/'+index(n)),{maxOutputLength:8*1024*1024})).toString()
  for(const s of text.trimEnd().split('\n'))if(s)yield JSON.parse(s)
}
export async function* rows(path,start=0,last=Infinity){
  const summary=await parsed(path+'/summary.json')
  for(let n=start;n<Math.min(last,summary.chunks);n++)yield* member(path,n)
}

// Skip hours of poses when seeking, keeping every preceding settings change
// and the latest world update. For inspection, follow packets that may have
// come back after the last frame. Older releases have no chunk directory.
export async function* seekRows(path,at,count,focus){
  const directory=await quietly(async()=>(await readFile(path+'/ranges.jsonl','utf8')).trimEnd().split('\n').map(l=>JSON.parse(l)))
  if(!directory||directory.length<count||!directory.length||directory.some((r,i)=>r.n!==i)){
    yield* rows(path,0,count)
    return
  }
  count??=directory.length
  const head=directory.slice(0,count)
  const target=head.find(c=>focus?.frame?c.last>=focus.frame:c.at>=at)??head.findLast(c=>c.last)
  if(!target)return
  const previous=head.findLast(c=>c.n<target.n&&c.last)
  const next=head.find(c=>c.n>target.n&&c.last)
  const first=focus?Math.min(previous?.n??target.n,head.findIndex(c=>c.end>=target.at-1800)):target.n
  const world=head.findLast(c=>c.n<first&&c.world)?.n
  for(const c of head){
    if(c.n<first){
      if(!c.setup&&c.n!==world&&!(focus&&c.probes&&c.end>=target.at-7000))continue
      for await(const row of member(path,c.n)){
        if(['palette','settings','config','start'].includes(row.kind)||c.n===world&&row.kind==='world'||
           focus&&row.kind==='machines')yield row
      }
    }else if(!focus||c.n===target.n||c.end<=target.at+8000||c.n===next?.n)yield* member(path,c.n)
    else if(c.end>target.at+20000&&(!next||c.n>next.n))break
    else if(c.probes)for await(const row of member(path,c.n)){
      if(row.kind==='machines'||row.kind==='machineCode')yield row
    }
  }
}
export async function timeline(path){
  const text=await readFile(path+'/timeline.jsonl','utf8').catch(()=>'')
  return text.split('\n').filter(Boolean).flatMap(l=>{try{return [JSON.parse(l)]}catch{return []}})
}

// The key travels only inside a same-origin POST body, never in the link,
// metadata or an access log. An ID is not a capability. No upload or arbitrary
// view can be played. A download can only contain that browser's own runs.
let packing=0,inspecting=0
export async function download(req,res,root=folder){
  try{
    if(req.method!=='POST'||req.headers['content-type']!=='application/json'||
       req.headers['sec-fetch-site']&&req.headers['sec-fetch-site']!=='same-origin')throw Error()
    let body=''
    for await(const b of req){body+=b;if(body.length>256)throw Error()}
    const {book,id,from,focus}=JSON.parse(body),path=shelf(book,root).path(id)
    const s=await parsed(path+'/summary.json')
    if(s.id!==id)throw Error()
    if(focus!==undefined){
      if(inspecting>=3){res.writeHead(429).end();return}
      if(!Number.isSafeInteger(focus.at)||focus.at<0||focus.frame!==undefined&&(!Number.isSafeInteger(focus.frame)||focus.frame<1))throw Error()
      inspecting++
      try{
        const result=await inspect(s,focus,seekRows(path,focus.at,s.chunks,focus))
        res.writeHead(200,{'Content-Type':'application/json','Cache-Control':'private, no-store'})
        res.end(JSON.stringify(result))
        return
      }finally{inspecting--}
    }
    if(from!==undefined){
      if(packing>=2){res.writeHead(429).end();return}
      packing++
      try{
        if(!Number.isSafeInteger(from)||from<0)throw Error()
        const at=Math.min(from,s.lastCameraMs??Infinity)
        const {length,stream}=await clip(root,s,at,seekRows(path,at,s.chunks))
        res.writeHead(200,{'Content-Type':'application/x-tar','Cache-Control':'private, no-store','Content-Length':length,
          'Content-Disposition':'attachment; filename="replay-'+id+'-'+from+'.tar"'})
        await pipeline(Readable.from(stream()),res)
        return
      }finally{packing--}
    }
    res.writeHead(200,{'Content-Type':'application/octet-stream','Cache-Control':'private, no-store',
      'Content-Disposition':'attachment; filename="flight-'+id+'.jsonl.gz"'})
    async function* members(){
      for(let n=0;n<s.chunks;n++)yield* createReadStream(path+'/'+index(n))
    }
    await pipeline(Readable.from(members()),res)
  }catch{if(res.headersSent)res.destroy();else res.writeHead(404).end()}
}

// Remove only folders made by the recorder. Recent runs come first under
// pressure, and world data has its own cap. Never prune an open file.
export async function prune(root=folder,now=Date.now(),limits={}){
  const runs=[],worlds=[],books=root+'/runs',pool=root+'/world'
  for(const book of await directories(books)){
    if(!/^[a-f0-9]{64}$/.test(book))continue
    for(const id of await directories(books+'/'+book)){
      if(!isFlight(id))continue
      const path=books+'/'+book+'/'+id,s=await quietly(()=>parsed(path+'/summary.json'))
      const at=s?s.started+s.seconds*1000:Number(id.split('-')[0])
      runs.push({path,at,size:s?.bytes??0,open:!s?.ended&&now-at<day})
    }
  }
  for(const entry of await directories(pool)){
    if(!/^\d{10}$/.test(entry))continue
    const path=pool+'/'+entry,at=(+entry+1)*3600000
    const files=await readdir(path,{recursive:true})
    let size=0
    for(let i=0;i<files.length;i+=16){
      const parts=await Promise.all(files.slice(i,i+16).map(f=>quietly(()=>stat(path+'/'+f))))
      for(const s of parts)size+=s?.size??0
    }
    worlds.push({path,at,size,open:now-at<3600000})
  }
  const fs=await statfs(root)
  let available=fs.bavail*fs.bsize
  for(const [items,budget] of [[worlds,limits.world??84*GiB],[runs,limits.runs??18*GiB]]){
    let total=items.reduce((s,x)=>s+x.size,0)
    for(const x of items.sort((a,b)=>a.at-b.at)){
      if(x.open||now-x.at<600000)continue
      if(total<=budget&&now-x.at<(limits.days??21)*day&&available>=(limits.reserve??36*GiB))break
      await rm(x.path,{recursive:true,force:true})
      total-=x.size;available+=x.size
    }
  }
}
