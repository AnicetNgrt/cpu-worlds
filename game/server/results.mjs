// Read the project-owned, atomically replaced reports only. A research
// dashboard should not compete with a pilot's stream every time it polls.
import {readFile,readdir,stat} from 'node:fs/promises'
import {join} from 'node:path'
export function reports(directory='mission',clock=Date.now,maxAge=750){
  const start=clock()
  let generation=0,stamp=-Infinity,busy=null,cache=new Map()
  async function index(){
    let files
    try{files=await readdir(directory)}catch(e){if(e.code!=='ENOENT')throw e;files=[]}
    const next=new Map()
    const old=cache
    let dirty=false
    await Promise.all(files.filter(f=>/^[a-z0-9-]+\.json$/.test(f)).map(async file=>{
      const key=file.slice(0,-5),path=join(directory,file),prev=old.get(key)
      try{
        const s=await stat(path)
        if(!s.isFile())return
        const tag=s.ino+'-'+s.mtimeMs+'-'+s.size
        if(tag===prev?.tag){next.set(key,prev);return}
        const json=JSON.stringify(JSON.parse(await readFile(path,'utf8')))
        next.set(key,{tag,json,change:generation+1})
        dirty=true
      }catch{if(prev)next.set(key,prev)}
    }))
    // Deletion is rare. Force a reset if any advertised key disappeared.
    if([...old.keys()].some(k=>!next.has(k))){
      dirty=true
      reset=generation+1
    }
    cache=next
    if(dirty)generation++
    stamp=clock()
  }
  let reset=0
  return async query=>{
    if(clock()-stamp>=maxAge){
      if(!busy)busy=index().finally(()=>busy=null)
      await busy
    }
    const args=new URLSearchParams(query)
    const series=args.get('series')
    const prefix=series==='launch'||series==='feedback'||series==='wavefront'?series+'-':''
    const cursor=args.get('since')?.split('.')
    const last=Number(cursor?.[1])
    const diff=cursor?.[0]===String(start)&&Number.isSafeInteger(last)&&last>=reset&&last<=generation
    const entries=[]
    for(const [key,item] of cache)
      if(key.startsWith(prefix)&&(series!=='crew'||['engine','navigation','cockpit','radiance'].includes(key))&&
        (!diff||item.change>last))entries.push('"'+key+'":'+item.json)
    return '{"time":'+clock()+',"cursor":"'+start+'.'+generation+'","partial":'+Boolean(diff)+',"data":{'+entries.join(',')+'}}'
  }
}
