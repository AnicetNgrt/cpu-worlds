import {mkdtemp,readFile,rm,writeFile} from 'node:fs/promises'
import {tmpdir} from 'node:os'
import {randomBytes} from 'node:crypto'
import assert from 'node:assert/strict'
import {Journal,shelf,rows} from '../server/flight-store.mjs'
import {clip} from '../server/flight-pack.mjs'
import {execFileSync} from 'node:child_process'
import {saveInput} from '../server/flight-world.mjs'
import {render,take} from '../draw/retry.mjs'

const root=await mkdtemp(tmpdir()+'/replay-'),out=root+'/replay'
const hour='0000000001',file='flux/6-21-555.dat',orbit='orbit/0-1234567890fedcba.bin'
const stamp=randomBytes(184),commands=randomBytes(48),rocks=randomBytes(512)
try{
  const log=new Journal(shelf(randomBytes(24).toString('hex'),root))
  log.add({kind:'start',server:{release:'a'}})
  log.add({kind:'palette',id:'map',offset:0,colors:['cccccc']})
  log.add({kind:'palette',id:'map',offset:1,colors:['333333']})
  log.add({kind:'settings',value:{id:1,width:320,palette:'map'}})
  const cameras=[]
  for(let i=1;i<=5;i++){
    if(i===1||i===4)log.add({kind:'world',ms:10*i,state:i,hour,files:[file,orbit],stamp:stamp.toString('base64'),commands:commands.toString('base64')})
    const camera=randomBytes(736)
    camera.writeUInt32LE(640);camera.writeUInt32LE(360,4)
    cameras.push(camera)
    log.add({kind:'camera',ms:10*i,frame:i,state:i>=4?4:1,settings:1,pose:{w:640,h:360},raw:camera.toString('base64')})
  }
  await log.close()
  await assert.rejects(take(root,'bad',out))
  await assert.rejects(take(root,log.id,out),{code:'ENOENT'})
  const input=randomBytes(512)
  await saveInput(root,{file,hour,packets:[input]})
  await saveInput(root,{file:orbit,hour,packets:[rocks]})
  await assert.rejects(take(root,log.id,out,{from:51}),/No frames/)
  const test=await take(root,log.id,out,{from:15,frames:3})
  assert.equal(test.states,2)
  assert.equal(test.frames,3)
  assert.equal(test.inputs,2)
  await assert.rejects(take(root,log.id,out),/exists/)
  assert.deepEqual(await readFile(out+'/path.flight'),Buffer.concat(cameras.slice(1,4)))
  assert.deepEqual(await readFile(out+'/'+file),input)
  const manifest=JSON.parse(await readFile(out+'/manifest.json'))
  assert.deepEqual(manifest.palettes,[{id:'map',colors:['cccccc','333333']}])
  const bin=await readFile(out+'/retry.bin')
  assert.equal(bin.subarray(0,8).toString(),'CWRUN01\n')
  let pos=8
  for(const frame of [2,3,4]){
    const world=frame===3?Buffer.alloc(0):Buffer.concat([stamp,commands,rocks])
    assert.equal(bin.readUInt32LE(pos),frame)
    assert.equal(bin.readUInt32LE(pos+4),world.length)
    assert.deepEqual(bin.subarray(pos+8,pos+744),cameras[frame-1])
    pos+=744
    assert.deepEqual(bin.subarray(pos,pos+world.length),world)
    pos+=world.length
  }
  assert.equal(pos,bin.length)
  const kit=await clip(root,log.summary,15,rows(log.path))
  const chunks=[]
  for await(const b of kit.stream())chunks.push(b)
  const tar=Buffer.concat(chunks)
  assert.equal(kit.length,tar.length)
  assert.equal(kit.frames,4)
  assert(!tar.includes(log.path.split('/').at(-2)))
  const extracted=await mkdtemp(root+'/extracted-')
  execFileSync('tar',['-xf','-','-C',extracted],{input:tar})
  const again=await take(extracted,log.id,root+'/unpacked',{frames:3})
  assert.equal(again.frames,3)
  assert.deepEqual(await readFile(root+'/unpacked/retry.bin'),bin)
  await assert.rejects(clip(root,log.summary,-100,rows(log.path)))
  await assert.rejects(clip(root,log.summary,51,rows(log.path)))
  await writeFile(out+'/'+file,'changed')
  await assert.rejects(render(out,'missing'),/Corrupt input/)
  console.log('Replay OK. Seek, exact camera and world bytes, shared states, missing and corrupt files.')
}finally{await rm(root,{recursive:true,force:true})}
