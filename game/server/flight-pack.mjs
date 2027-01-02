// An optional five-second slice, for an isolated worker with no connection
// to the recording gateway. Only files referenced by this browser's frames
// enter the archive. Keep the large fields compressed while streaming them.
import {createReadStream} from 'node:fs'
import {stat} from 'node:fs/promises'
import {gzip} from 'node:zlib'
import {promisify} from 'node:util'
const compress=promisify(gzip)
export const inputName=/^(?:aircache\/air-[01]-\d+\.bin|flux\/[2-9]-\d+-\d+\.dat|orbit\/[01]-[a-f0-9]{16}\.bin)$/

// POSIX ustar. Only short ASCII names generated here and regular files.
function header(name,size,when){
  const b=Buffer.alloc(512),slash=name.lastIndexOf('/')
  const octal=(n,w)=>n.toString(8).padStart(w-1,'0')+'\0'
  b.write(name.slice(slash+1),0,100)
  if(slash>=0)b.write(name.slice(0,slash),345,155)
  b.write(octal(0o600,8),100);b.write(octal(0,8),108);b.write(octal(0,8),116)
  b.write(octal(size,12),124);b.write(octal(Math.floor(when/1000),12),136)
  b.fill(32,148,156);b[156]=48
  b.write('ustar\0'+'00',257)
  b.write(octal(b.reduce((s,n)=>s+n,0),7)+' ',148)
  return b
}
export async function clip(root,s,from,events){
  if(!Number.isSafeInteger(from)||from<0)throw Error('Missing start')
  const files=new Map(),parts=[],looks=new Map(),colors=new Map(),used=new Set()
  let state,last,start,frames=0,bytes=0
  function add(row){
    const text=JSON.stringify(row)+'\n'
    if((bytes+=Buffer.byteLength(text))>6*1024*1024)throw Error('Clip too large')
    parts.push(text)
  }
  for await(const row of events){
    if(row.ms>from+5000)break
    if(row.kind==='start')add(row)
    if(row.kind==='config')add(row)
    if(row.kind==='palette'){
      if(!row.offset)colors.set(row.id,[])
      colors.get(row.id)?.push(row)
    }
    if(row.kind==='settings')looks.set(row.value.id,row)
    if(row.kind==='world')state=row
    if(row.kind!=='camera'||row.ms<from)continue
    start??=row.ms
    const look=looks.get(row.settings)
    if(look&&!used.has(look.value.id)){
      const id=look.value.palette
      for(const color of colors.get(id)??[])add(color)
      colors.delete(id)
      add(look)
      used.add(look.value.id)
    }
    if(!state||state.state!==row.state||!/^\d{10}$/.test(state.hour))throw Error('Incomplete state')
    if(state!==last){
      add(state)
      for(const file of state.files){
        if(!inputName.test(file))throw Error('Bad archive path')
        const name='world/'+state.hour+'/'+file+'.zst'
        if(!files.has(name))files.set(name,{name,path:root+'/'+name})
        if(files.size>512)throw Error('Clip too large')
      }
      last=state
    }
    add(row)
    frames++
  }
  if(!frames)throw Error('No recorded frame')
  let size=0
  for(const entry of files.values()){
    const data=await stat(entry.path)
    if(!data.isFile()||!data.size||(size+=data.size)>512*1024*1024)throw Error('World unavailable')
    entry.size=data.size
  }
  const data=await compress(parts.join(''),{level:2})
  const meta=Buffer.from(JSON.stringify({id:s.id,started:s.started,release:s.release,frames,chunks:1,ended:true,bytes:data.length}))
  const folder='runs/'+'0'.repeat(64)+'/'+s.id+'/'
  const note=Buffer.from(['CPU Worlds native replay','',
    'Flight '+s.id+', '+frames+' frames from '+Math.round(start)+' ms.',
    'Use release '+s.release+' on a rendering VM with the matching game data.',
    'Extract into a new private directory and run from the source checkout. Replace ARCHIVE with that directory.',
    '','python3 game/draw/build-retry.py',
    'node game/draw/retry.mjs take ARCHIVE '+s.id+' replay --frames '+frames,
    'CPUW_DATA=~/cpuw-data node game/draw/retry.mjs draw replay ~/cpuw-build/retry --repeats 2 --ppm',
    '','The two draws use identical game inputs. Scheduling, other players and network delays can differ.',
    'The worker outputs the original render resolution. Palette colors and display settings are in replay/manifest.json.',''].join('\n'))
  const entries=[{name:'README.txt',data:note},{name:folder+'summary.json',data:meta},
    {name:folder+'00000000.gz',data},...files.values()]
  const length=1024+entries.reduce((n,f)=>n+512+512*Math.ceil((f.size??f.data.length)/512),0)
  async function* stream(){
    for(const entry of entries){
      const size=entry.size??entry.data.length
      yield header(entry.name,size,s.started)
      if(entry.data)yield entry.data
      else yield* createReadStream(entry.path)
      if(size%512)yield Buffer.alloc(512-size%512)
    }
    yield Buffer.alloc(1024)
  }
  return {stream,length,frames}
}
