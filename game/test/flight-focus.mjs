import assert from 'node:assert/strict'
import {mkdtemp,rm,rename,readFile} from 'node:fs/promises'
import {tmpdir} from 'node:os'
import {createServer} from 'node:http'
import {once} from 'node:events'
import {randomBytes} from 'node:crypto'
import {download,shelf,Journal,seekRows} from '../server/flight-store.mjs'
import {track} from '../server/flight-retry.mjs'
import {deliver} from '../server/flight-profile.mjs'

const root=await mkdtemp(tmpdir()+'/focus-'),newBook=()=>randomBytes(24).toString('hex')
const book=newBook(),log=new Journal(shelf(book,root)),id=log.id,epoch=log.summary.started
const server=createServer((req,res)=>download(req,res,root))
server.listen(0,'127.0.0.1')
await once(server,'listening')
const ask=(focus,key=book)=>fetch('http://127.0.0.1:'+server.address().port+'/flight-trace',
  {method:'POST',headers:{'content-type':'application/json','sec-fetch-site':'same-origin'},body:JSON.stringify({book:key,id,focus})})
const saved=async rows=>{const a=[];for await(const r of rows)a.push(r);return a}
try{
  const c=Buffer.alloc(736)
  c.writeUInt32LE(320);c.writeUInt32LE(180,4)
  log.add({ms:0,kind:'start'})
  log.add({ms:1,kind:'palette',id:'sky',offset:0,colors:['33aaff']})
  log.add({ms:2,kind:'settings',value:{id:1,width:160,palette:'sky',ditherWidth:12}})
  log.add({ms:3,kind:'world',state:81})
  await log.flush()
  for(let n=1;n<=40;n++){
    const ms=n*1000
    if(n===4)log.add({ms:ms-1,kind:'settings',value:{id:2,width:160,palette:'sky',ditherWidth:23}})
    if(n===8)log.add({ms:ms-1,kind:'world',state:82})
    c.writeUInt32LE(n,24)
    log.add({ms,kind:'camera',frame:n,raw:c.toString('base64'),settings:n<4?1:2,state:n<8?81:82,pose:{w:320,h:180}})
    log.add({ms:ms+5,kind:'draw',frame:n,slowest:[7,10,20,30,40,n],machines:[[7,1,160,n],[12,1,160,n/2]],cpuMs:2*n,renderMs:n})
    log.add({ms:ms+7,kind:'send',frame:n,bytes:n*2000,codec:'h264'})
    if(n===37)log.add({kind:'page',ms:ms+19,sample:{type:'paint',frame:n,readMs:12,averageMs:2,shadeMs:4}})
    if(n!==36)log.add({ms:ms+20,kind:'page',sample:{type:'present',frame:n,displayInterval:n*12,paintMs:n/2}})
    if(n===38){
      log.add({ms:ms+22,kind:'machines',rows:[{vm:7,vcpus:16,unixMs:epoch+35000,ticks:[[30,0,10,40,0,0,0,2]],
        after:{unixMs:epoch+38000,ticks:[[50,0,50,75,0,0,0,7]]}}]})
      log.add({ms:ms+23,kind:'machineCode',since:epoch+35920,until:epoch+38010,
        rows:[{vm:7,role:'worker',samples:9,top:[[0,9]],symbols:['draw!trees'],counters:{'cycles:u':[45],'instructions:u':[90]}}]})
    }
    log.summary.frames=n
    await log.flush()
  }
  await log.close()
  assert.equal(log.summary.chunks,41)
  const file=log.path+'/00000016.gz'
  // Skipping this missing unrelated chunk demonstrates that seeking did
  // not rescan all previously recorded pose and camera data.
  await rename(file,file+'.away')
  const rows=await saved(seekRows(log.path,36500,41))
  assert.equal(rows.filter(r=>r.kind==='camera').length,4)
  assert.deepEqual(rows.filter(r=>r.kind==='world').map(x=>x.state),[82])
  const replay=await saved(track(log.path,36500,Infinity,41))
  assert.deepEqual(replay.map(x=>x.camera.readUInt32LE(24)),[37,38,39,40])
  assert.equal(replay[0].settings.ditherWidth,23)
  assert.deepEqual(replay[0].colors,['33aaff'])
  const reply=await ask({at:36500})
  assert.equal(reply.status,200)
  const details=await reply.json()
  assert.equal(details.frame,37);assert.equal(details.prev,36);assert.equal(details.next,38)
  assert.equal(details.setting.ditherWidth,23)
  assert.equal(details.render.cpuMs,74)
  assert.equal(details.tileCpuMs,55.5)
  assert.equal(details.paint.readMs,12)
  assert.equal(details.machine.usage.busy,60)
  assert.equal(details.machine.usage.steal,5)
  assert.equal(details.machine.profile.ipc,2)
  assert.equal(details.machine.profile.first,'draw!trees')
  assert.equal(details.browser.displayInterval,444)
  assert.equal(details.shown,true)
  assert.equal((await (await ask({at:0,frame:36})).json()).shown,false)
  assert.equal((await (await ask({at:45000})).json()).frame,40)
  assert.equal((await ask({at:-1})).status,404)
  assert.equal((await ask({at:36000},newBook())).status,404)
  await rename(file+'.away',file)
  await rm(log.path+'/ranges.jsonl')
  const legacy=await(await ask({at:36500})).json()
  assert.deepEqual(legacy,details)
  const packets=[],f={journal:log,ranges:[[40,120]],codeSamples:0,endAt:130,
    add:(kind,obj)=>packets.push({kind,...obj}),hottest:()=>{}}
  log.summary.started=20
  const p={at:140,rows:[{vm:2,unixMs:102},{vm:1,unixMs:132}],code:[
    {vm:7,since:30,until:39,samples:100},{vm:3,since:50,until:130,samples:15},{vm:4,since:125,until:160,samples:300}]}
  deliver(f,p);deliver(f,p)
  assert.equal(packets.length,2)
  assert.equal(packets[0].rows.length,1)
  assert.equal(f.codeSamples,15)
  assert.equal(packets[1].rows[0].vm,3)
  assert(!JSON.stringify(details).includes('"raw"'))
  assert(!(await readFile(log.path+'/summary.json','utf8')).includes(book))
  console.log('Frame inspection OK. Indexed seek, old flights, display gaps, matching tiles, VM counters and late samples.')
}finally{
  server.close()
  await rm(root,{recursive:true,force:true})
}
