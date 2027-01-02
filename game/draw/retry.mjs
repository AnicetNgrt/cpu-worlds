// Run from the release that made the recording. Only a trusted, private
// gateway archive is input. The public game has no upload or execute route.
//
//   node game/draw/retry.mjs list ROOT
//   node game/draw/retry.mjs take ROOT RUN OUT [--from ms] [--frame N] [--frames N] [--stride N]
//   CPUW_DATA=... node game/draw/retry.mjs draw OUT PROGRAM [--threads N] [--repeats N] [--ppm]
//
// OUT is a new directory. It can be copied to the rendering VM. 'draw'
// runs the native reader from build-retry.py with that release's settings.
// path.flight also works with camera readers that expect 736 bytes per view.
import {mkdir,readdir,readFile,open,writeFile,rename,rm,stat} from 'node:fs/promises'
import {createHash} from 'node:crypto'
import {resolve,dirname,join} from 'node:path'
import {pathToFileURL} from 'node:url'
import {spawn} from 'node:child_process'
import {availableParallelism,homedir} from 'node:os'
import {zstdDecompressSync} from 'node:zlib'
import {parseArgs} from 'node:util'
import {isFlight,rows} from '../server/flight-store.mjs'
import {inputName as asset} from '../server/flight-pack.mjs'

const read=async p=>JSON.parse(await readFile(p,'utf8'))
const digest=b=>createHash('sha256').update(b).digest('hex')
const writable={flag:'wx',mode:0o600}
const number=(n,low=0,high=0xffffffff)=>{
  if(!Number.isSafeInteger(n)||n<low||n>high)throw Error('Value out of range')
  return n
}
async function *flights(root,id){
  const dir=resolve(root,'runs')
  for(const key of await readdir(dir)){
    if(!/^[a-f0-9]{64}$/.test(key))continue
    for(const run of id?[id]:await readdir(dir+'/'+key)){
      if(!isFlight(run))continue
      const path=dir+'/'+key+'/'+run
      const info=await read(path+'/summary.json').catch(()=>null)
      if(info?.id===run)yield {path,info}
    }
  }
}

export async function take(root,id,out,{from=0,frame=0,frames=1,stride=1}={}){
  if(!isFlight(id))throw Error('Bad flight ID')
  number(from);number(frame);number(frames,1);number(stride,1)
  const {value}=await flights(root,id).next()
  if(!value)throw Error('No such recording on this gateway')
  const {path,info}=value
  out=resolve(out)
  if(await stat(out).catch(()=>false))throw Error('Output already exists')
  const work=out+'.partial-'+process.pid
  await mkdir(work,{mode:0o700})
  let binary,track
  try{
    binary=await open(work+'/retry.bin','wx',0o600)
    track=await open(work+'/path.flight','wx',0o600)
    await binary.writeFile('CWRUN01\n')
    const manifest={schema:1,id,started:info.started,release:info.release,from,frames:[],settings:[],palettes:[],config:[],states:[],inputs:[]}
    const saved=new Map(),palettes=new Map(),seen=new Set()
    let state,prior,i=0
    for await(const row of rows(path,0,info.chunks)){
      if(row.kind==='start'){
        manifest.start=row
      }else if(row.kind==='settings'){
        manifest.settings.push(row)
      }else if(row.kind==='palette'){
        const colors=palettes.get(row.id)??[]
        if(colors.length===row.offset)colors.push(...row.colors)
        palettes.set(row.id,colors)
      }else if(row.kind==='config'){
        manifest.config.push(row)
      }else if(row.kind==='world'){
        state=row
      }else if(row.kind==='camera'&&row.ms>=from&&row.frame>=frame&&i++%stride===0){
        if(!state||state.state!==row.state||!/^\d{10}$/.test(state.hour))throw Error('Missing world for '+row.frame)
        const camera=Buffer.from(row.raw,'base64')
        if(camera.length!==736||camera.readUInt32LE(0)!==row.pose.w||camera.readUInt32LE(4)!==row.pose.h)
          throw Error('Unsupported camera')
        const parts=[]
        if(prior!==state){
          const stamp=Buffer.from(state.stamp,'base64')
          if(stamp.length!==184)throw Error('Unsupported world stamp')
          parts.push(stamp,Buffer.from(state.commands,'base64'))
          for(const file of state.files){
            if(!asset.test(file))throw Error('Unknown world input')
            const key=state.hour+'/'+file
            if(!seen.has(key)){
              const data=await readFile(join(root,'world',key+'.zst'))
              const bytes=zstdDecompressSync(data,{maxOutputLength:128*1024*1024})
              const hash=digest(bytes)
              if(saved.has(file)&&saved.get(file)!==hash)throw Error('Conflicting versions of '+file)
              if(!saved.has(file)){
                saved.set(file,hash)
                await mkdir(dirname(work+'/'+file),{recursive:true,mode:0o700})
                await writeFile(work+'/'+file,bytes,writable)
                manifest.inputs.push({file,bytes:bytes.length,sha256:hash})
              }
              seen.add(key)
            }
            if(file.startsWith('orbit/'))parts.push(await readFile(work+'/'+file))
          }
          manifest.states.push(state)
          prior=state
        }
        const header=Buffer.alloc(8)
        header.writeUInt32LE(number(row.frame,1))
        header.writeUInt32LE(parts.reduce((n,p)=>n+p.length,0),4)
        await binary.writeFile(Buffer.concat([header,camera,...parts]))
        await track.writeFile(camera)
        const {raw,...data}=row
        manifest.frames.push({...data,sha256:digest(camera)})
        if(manifest.frames.length>=frames)break
      }
    }
    await binary.close();await track.close()
    if(!manifest.frames.length)throw Error('No frames at that position')
    manifest.palettes=[...palettes].map(([id,colors])=>({id,colors}))
    manifest.binary=digest(await readFile(work+'/retry.bin'))
    await writeFile(work+'/manifest.json',JSON.stringify(manifest),writable)
    await rename(work,out)
    return {release:manifest.release,frames:manifest.frames.length,states:manifest.states.length,inputs:manifest.inputs.length}
  }catch(error){
    await binary?.close().catch(()=>{});await track?.close().catch(()=>{})
    await rm(work,{recursive:true,force:true})
    throw error
  }
}

export async function render(out,program,{threads=availableParallelism(),repeats=1,ppm=false}={}){
  number(threads,1,512);number(repeats,1,10000)
  const base=resolve(out),game=resolve(import.meta.dirname,'..')
  const manifest=await read(base+'/manifest.json')
  if(manifest.schema!==1||manifest.binary!==digest(await readFile(base+'/retry.bin')))throw Error('Corrupt flight')
  const maps=manifest.start?.server?.mapsHash
  if(maps&&maps!==digest(await readFile(game+'/data.json')))throw Error('Use the assets of release '+manifest.release)
  for(const {file,sha256} of manifest.inputs){
    if(!asset.test(file)||digest(await readFile(base+'/'+file))!==sha256)throw Error('Corrupt input '+file)
  }
  const data=resolve(process.env.CPUW_DATA||homedir()+'/cpuw-data')
  const cache=resolve(process.env.CPUW_CACHE||homedir()+'/.cache/cpuw-draw')
  await mkdir(cache+'/heads',{recursive:true})
  const settings=await read(game+'/settings/worker.json')
  const env={PATH:process.env.PATH,HOME:homedir(),LC_ALL:'C'}
  for(const [k,v] of Object.entries(settings))env[k]=v.replaceAll('{game}',data).replaceAll('{cache}',cache)
  env.PERI_PLACE_FOLDER=base
  env.PERI_SKY_CACHE=cache
  const args=[String(threads),String(repeats),...(ppm?['ppm']:[])]
  const child=spawn(resolve(program),args,{cwd:base,env,stdio:['ignore','inherit','inherit']})
  await new Promise((ok,no)=>{
    child.once('error',no)
    child.once('exit',(code,signal)=>code===0?ok():no(Error('Renderer stopped: '+(signal||code))))
  })
}

async function main(){
  const {values,positionals:[cmd,base,target,out]}=parseArgs({
    options:{...Object.fromEntries(['from','frame','frames','stride','threads','repeats'].map(k=>[k,{type:'string'}])),ppm:{type:'boolean'}},
    allowPositionals:true
  })
  const options=Object.fromEntries(Object.entries(values).map(([k,v])=>[k,k==='ppm'?v:Number(v)]))
  if(cmd==='take'&&out)console.log(await take(base,target,out,options))
  else if(cmd==='draw'&&target)await render(base,target,options)
  else if(cmd==='list'&&base){
    const list=[]
    for await(const {info} of flights(base))list.push(info)
    for(const f of list.sort((a,b)=>b.started-a.started))console.log(f.id,f.release,Math.round(f.seconds)+'s',f.frames,'frames',f.place??'',f.missing?'incomplete':'')
  }else throw Error('Expected list ROOT, take ROOT RUN OUT or draw OUT PROGRAM')
}
if(process.argv[1]&&pathToFileURL(resolve(process.argv[1])).href===import.meta.url)main().catch(e=>{console.error(e.message);process.exitCode=1})
