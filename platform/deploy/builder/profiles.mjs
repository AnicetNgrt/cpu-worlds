// The same private, numbered machines as game.mjs. A request can only turn
// sampling on and off. The programs, arguments, PIDs and addresses come from
// the deployment and systemd, never from a game packet.
import {readFileSync as file} from 'node:fs'
import {execFile} from 'node:child_process'
import {setTimeout as wait} from 'node:timers/promises'
import {HOME,SSH,on} from './remote.mjs'
import {health,read} from './game.mjs'
const probe=file(new URL('probe.py',import.meta.url),'utf8')
const book=()=>JSON.parse(file(HOME+'/machines.json'))
function ship(slot,to,sample){
  const dir='cpuw/game/flight-data',dest=dir+'/machines-'+slot+'.json'
  return new Promise((ok,no)=>{
    const cmd='umask 077; mkdir -p '+dir+' && cat > '+dest+'.next && mv '+dest+'.next '+dest
    const p=execFile('ssh',[...SSH,'user@'+to,cmd],{timeout:8000},err=>err?no(err):ok())
    p.stdin.on('error',()=>{})
    p.stdin.end(JSON.stringify(sample))
  })
}
async function gather(slot,deep){
  const {front,workers}=book(),s=read(slot),gate=s.through??front,addresses=[front,...workers]
  const since=Date.now(),rows=[],code=[]
  const one=async(a,vm,role)=>{
    try{
      const answer=await on(a,'python3 - '+slot+' '+role+' '+Number(deep)+" <<'PROBE'\n"+probe+'\nPROBE')
      const data=JSON.parse(answer)
      rows.push({...data.machine,vm})
      for(const row of data.code)code.push({vm,...row})
    }catch{rows.push({vm,unavailable:true})}
  }
  await Promise.all([one(gate,0,'gateway'),...s.banks.map(a=>one(a,addresses.indexOf(a)+1,'worker'))])
  const at=Date.now()
  if((read(slot).through??front)!==gate)return
  await ship(slot,gate,{at,since,until:at,rows:rows.sort((a,b)=>a.vm-b.vm),code:deep?code:undefined})
}
const stage=process.argv[2]
if(stage&&!/^[012]$/.test(stage))throw Error('Optional slot must be 0, 1 or 2')
let previous='',last=0
for(;;){
  try{
    const slot=stage?Number(stage):JSON.parse(file(HOME+'/turns-link.jsonl','utf8').trim().split('\n').at(-1)).slot
    if([0,1,2].includes(slot)){
      const mode=(await health(slot)).profiling
      if(mode?.active){
        // Publish the first snapshot without waiting for a full perf interval.
        if(previous!==slot||mode.deep||Date.now()-last>=4000){
          last=Date.now()
          await gather(slot,previous===slot&&mode.deep===true)
        }
        previous=slot
      }else previous=''
    }
  }catch{await wait(1000)}
  await wait(600)
}
