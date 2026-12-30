// Without one of its maps the gateway would run an older world, and nobody would notice. So it looks for all of them before
// anything else is loaded, and ends with an error. game/data.json lists what this version needs, settings/gateway.json where.
import {readFileSync,statSync} from 'node:fs'

const read=name=>JSON.parse(readFileSync(new URL('../'+name,import.meta.url)))
const size=path=>{try{return statSync(path).size}catch{return -1}}
const missing=[]
let root
for(const [name,wanted] of Object.entries(read('settings/gateway.json'))){
  if(!wanted.includes('{game}/maps/'))continue
  const value=process.env[name]
  if(!value){missing.push('setting '+name);continue}
  for(const path of value.split(':').map(p=>p.split('@')[0]).filter(Boolean)){
    if(size(path)<0)missing.push(name+' '+path)
    root??=path.includes('/maps/')?path.slice(0,path.indexOf('/maps/')+1):undefined
  }
}
for(const [path,bytes,,who] of read('data.json')){
  if(!who.includes('gateway')||path==='encoder')continue
  const have=size(path.startsWith('server/')?new URL('../'+path,import.meta.url):(root??'')+path)
  if(have!==bytes)missing.push((have<0?'file ':'another size ')+path)
}
if(missing.length){
  for(const m of missing.slice(0,20))console.error('MAP MISSING '+m)
  console.error(missing.length+' maps are missing or not those of this version, so it does not start')
  process.exit(1)
}
