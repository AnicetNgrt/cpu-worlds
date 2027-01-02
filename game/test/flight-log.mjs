import assert from 'node:assert/strict'
import {mkdtemp,rm,writeFile,mkdir,readFile} from 'node:fs/promises'
import {tmpdir} from 'node:os'
import {createServer} from 'node:http'
import {once} from 'node:events'
import {randomBytes} from 'node:crypto'
import {gunzipSync,zstdDecompressSync,crc32} from 'node:zlib'
import {Flight} from '../server/flight-log.mjs'
import {second,profileState} from '../server/flight-profile.mjs'
import {download,shelf,rows,prune,Journal,timeline} from '../server/flight-store.mjs'
import {keepKnot,required,saveInput,traffic} from '../server/flight-world.mjs'
import {track,currentRetry,accepted,readyRetry,startRetry,stopRetry,submitted} from '../server/flight-retry.mjs'

const root=await mkdtemp(tmpdir()+'/runs-'),secret=()=>randomBytes(24).toString('hex')
const book=secret(),other=secret(),folder=shelf(book,root),pause=ms=>new Promise(r=>setTimeout(r,ms))
const server=createServer((req,res)=>download(req,res,root))
server.listen(0,'127.0.0.1')
await once(server,'listening')
const request=(book,id,origin='same-origin')=>fetch('http://127.0.0.1:'+server.address().port+'/flight-trace',
  {method:'POST',headers:{'content-type':'application/json','sec-fetch-site':origin},body:JSON.stringify({book,id})})
try{
  const time=Date.now(),owner=folder.base
  assert(!owner.includes(book))
  assert.throws(()=>folder.path('../test'))
  assert.throws(()=>shelf('bad',root))
  const notes=[],c={socket:{readyState:1,bufferedAmount:0,send:s=>notes.push(JSON.parse(s).flightLog)},outstanding:[]}
  const camera=Buffer.alloc(736),world=Buffer.alloc(184)
  camera.writeUInt32LE(960);camera.writeUInt32LE(540,4);camera.writeDoubleLE(1.123456789012345,712)
  const pose={pos:[1,2,-1e-12],forward:[1,0,0],up:[0,1,0],right:[0,0,1],w:960,h:540,mode:'walk',pixelSamples:4,edgePercent:10}
  const cfg={fps:60},r=c.log=new Flight(c,{book,at:0,trip:'a'},cfg,{}, {root,preserve:()=>({files:[]})})
  const id=r.journal.id,path=folder.path(id)
  assert(profileState().active)
  r.input({keys:['KeyW'],seq:1,dx:.2,dy:-.3,hold:book,return:other,ticket:'sensitive',auth:book},122)
  r.tick(123,pose,pose)
  await r.message({id:'map',offset:0,colors:['123456','ffffff']})
  await r.message({at:5,settings:{id:1,palette:'map',width:480}})
  for(let n=1;n<=4;n++){
    camera.writeUInt32LE(n,24)
    const queued=r.settings
    if(n===3)await r.message({at:7,settings:{id:2,palette:'map',width:480,ditherWidth:0}})
    if(n===4)world[3]=9
    const v={...pose,frame:n,seq:n,t:10+n/20,batch:n}
    const x={v,world,camera,at:performance.now(),asked:performance.now(),settings:queued}
    r.begun(x,n)
    r.drawn(x,{cpu:3,ms:2,areas:[{vm:3,w:960,h:540,x:0,y:0,ms:3}]})
    r.sent(v,108)
    await r.message({samples:[{type:'present',frame:n,at:6*n,displayInterval:20}]})
    if(n===2){
      second({})
      await r.journal.queue
      // Even if this connection stops right now, the completed prefix opens.
      assert.equal((await folder.recent())[0].frames,2)
      const partial=await request(book,id)
      assert.equal(partial.status,200)
      assert(gunzipSync(await partial.arrayBuffer()).toString().includes('"kind":"camera"'))
    }
  }
  c.sent=4
  await r.message({marker:true,at:29})
  const marked=notes.find(x=>x.marked===4)
  assert(marked.ms>=0)
  await r.message({samples:[{type:'js',at:34,stacks:[['draw@210 ← frame@87',33]]}]})
  await r.message({deep:true})
  assert(profileState().deep)
  await pause(90)
  r.switchDeep(false)
  await pause(100)
  second({})
  await r.end(1006)
  assert(!profileState().active)
  const response=await request(book,id)
  assert.equal(response.status,200)
  const all=gunzipSync(await response.arrayBuffer()).toString()
  for(const key of [book,other,'sensitive'])assert(!all.includes(key))
  const log=all.trimEnd().split('\n').map(s=>JSON.parse(s))
  assert.equal(log.at(-1).code,1006)
  for(const k of ['camera','draw','send'])assert.equal(log.filter(v=>v.kind===k).length,4)
  assert.equal(log.filter(v=>v.sample?.type==='present').length,4)
  assert.equal(log.find(v=>v.kind==='marker').frame,4)
  const [record]=await folder.recent()
  assert.equal(record.marker,marked.ms)
  assert(record.hot.some(s=>s.role==='page'&&s.name==='draw@210'&&s.count===33))
  assert(log.some(v=>v.kind==='gatewayCode'&&v.nodes.length))
  assert.deepEqual(log.find(v=>v.kind==='control').input,{keys:['KeyW'],seq:1,dx:.2,dy:-.3})
  assert.equal(log.filter(v=>v.kind==='world').length,2)
  assert.deepEqual(await shelf(other,root).recent(),[])
  assert.equal((await request(other,id)).status,404)
  assert.equal((await request(book,'../summary.json')).status,404)
  assert.equal((await request(book,id,'cross-site')).status,404)
  const loaded=[]
  for await(const row of rows(path))loaded.push(row)
  assert.deepEqual(loaded,log)
  const trackRows=[]
  for await(const item of track(path,0,Infinity))trackRows.push(item)
  assert.equal(trackRows.length,4)
  assert.deepEqual(trackRows.map(x=>x.camera.readUInt32LE(24)),[1,2,3,4])
  assert.deepEqual(trackRows.at(-1).camera,camera)
  assert.deepEqual(trackRows.at(-1).colors,['123456','ffffff'])
  assert.deepEqual(trackRows.map(v=>v.settings.id),[1,1,1,2])
  assert((await timeline(path)).length>=2)
  const slice=[]
  for await(const x of track(path,trackRows[2].row.ms,Infinity))slice.push(x)
  assert.equal(slice.length,2)
  await startRetry(c,{retry:id})
  for(const x of trackRows){
    for(let i=0;i<100&&!readyRetry(c,performance.now());i++)await pause(10)
    const {v,camera:q}=currentRetry(c,{me:8})
    assert.deepEqual(q,x.camera)
    submitted(c,c.refly)
    assert.equal(readyRetry(c,performance.now()),false)
    v.frame=x.row.frame+40
    accepted(c,v)
    assert.deepEqual(v.pos,pose.pos)
  }
  stopRetry(c)
  assert(!c.refly)
  const stone=Buffer.alloc(32);stone.writeDoubleLE(33,24)
  keepKnot(stone,0x3144534b)
  world.writeDoubleLE(33,152)
  const street=Buffer.alloc(48),j={}
  street.writeUInt32LE(2,20);street.writeUInt32LE(11,4)
  traffic(j,street,2);world.streets=j.streets
  const worldFiles=required(world)
  assert(worldFiles.files.some(f=>f.file==='flux/2-0-11.dat'))
  assert.deepEqual(worldFiles.files.at(-1).packets,[stone])
  const file=worldFiles.files.at(-1)
  await saveInput(root,{hour:'0000000012',...file})
  assert.deepEqual(zstdDecompressSync(await readFile(root+'/world/0000000012/'+file.file+'.zst')),stone)
  await assert.rejects(saveInput(root,{hour:'0000000013',...file,size:stone.length,crc:crc32(stone)+1}))
  const earlier=new Journal(folder,null,time-86400000*30)
  earlier.add({ms:0});await earlier.close()
  await mkdir(root+'/runs/unrelated',{recursive:true})
  await writeFile(root+'/runs/unrelated/test','keep')
  await prune(root,time+1,{reserve:0})
  assert.equal((await readFile(root+'/runs/unrelated/test','utf8')),'keep')
  await assert.rejects(readFile(earlier.path+'/summary.json'))
  assert.equal((await folder.recent())[0].id,id)
  console.log('Flight log OK. Partial files, owner isolation, V8 samples, exact camera bytes, retry, world state and retention.')
}finally{
  server.close()
  await rm(root,{recursive:true,force:true})
}
