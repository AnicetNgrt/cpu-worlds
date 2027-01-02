// Re-fly a recorded view on the live cluster. Camera bytes only ever come
// from the gateway's own archive. The pilot and the shared daylight controls
// are left alone. For a sealed world, use the native replay in game/draw.
import {readFile} from 'node:fs/promises'
import {performance} from 'node:perf_hooks'
import {seekRows,isFlight} from './flight-store.mjs'
import {sendNote} from './flight-log.mjs'

const now=()=>performance.now()
export async function* track(path,start,end,limit){
  const palettes=new Map(),byId=new Map()
  let latest
  for await(const row of seekRows(path,start,limit)){
    if(row.ms>end)return
    if(row.kind==='palette'){
      let colors=palettes.get(row.id)
      if(!colors||row.offset===0)palettes.set(row.id,colors=[])
      if(colors.length===row.offset)colors.push(...row.colors)
    }else if(row.kind==='settings'){
      latest=row.value
      byId.set(latest.id,latest)
    }else if(row.kind==='camera'&&row.ms>=start){
      const camera=Buffer.from(row.raw,'base64')
      if(camera.length!==736||camera.readUInt32LE(0)!==row.pose.w||camera.readUInt32LE(4)!==row.pose.h)
        throw Error('Camera format changed')
      const settings=byId.get(row.settings)??latest
      yield {row,camera,settings,colors:palettes.get(settings?.palette)}
    }
  }
}

export function stopRetry(c,reason='Stopped'){
  const r=c.refly
  if(!r)return
  delete c.refly
  r.track?.return().catch(()=>{})
  c.log?.add('retryEnd',{source:r.id,reason,number:r.number})
  sendNote(c,{done:reason})
}
async function more(c,r){
  const next=await r.track.next()
  if(c.refly!==r)return
  if(next.done){
    if(!r.number)return stopRetry(c,'No frames in this interval')
    r.ending=true
    return
  }
  r.next=next.value
  r.origin??=now()-r.next.row.ms
}
export async function startRetry(c,msg){
  if(!c.log||!isFlight(msg.retry)||c.refly)return
  const path=c.log.shelf.path(msg.retry)
  const start=Math.max(0,Number.isSafeInteger(msg.from)?msg.from:0)
  const until=Number.isSafeInteger(msg.until)&&msg.until>start?msg.until:Infinity
  const r=c.refly={id:msg.retry,number:0,waiting:now()}
  try{
    if(msg.retry===c.log.journal.id)await c.log.journal.flush()
    const source=JSON.parse(await readFile(path+'/summary.json'))
    if(c.refly!==r)return
    r.track=track(path,Math.min(start,source.lastCameraMs??Infinity),until,source.chunks)
    await more(c,r)
    if(c.refly!==r)return
    c.log.add('retry',{source:r.id,start,until,release:source.release})
    sendNote(c,{playing:r.id,start,seconds:source.seconds,release:source.release})
  }catch{if(c.refly===r)stopRetry(c,'Recording unavailable')}
}
export function readyRetry(c,at){
  const r=c.refly
  if(!r)return true
  if(r.ending&&(c.sent>=r.lastFrame||at-r.waiting>5000)){
    stopRetry(c,'Flight complete')
    return true
  }
  if(!r.next||r.sent)return false
  return at>=r.origin+r.next.row.ms
}
export function currentRetry(c,view){
  const r=c.refly,{row,camera,settings,colors}=r.next
  if(settings&&settings!==r.lastSettings){
    // A rerun is itself recorded. Give these settings their own ID, distinct
    // from every positive revision of the pilot's live controls.
    c.retryRevision=(c.retryRevision??0)-1
    const value={...settings,id:c.retryRevision}
    if(colors&&r.palette!==colors){
      for(let offset=0;offset<colors.length;offset+=360)
        c.log.add('palette',{id:settings.palette,offset,colors:colors.slice(offset,offset+360)})
      r.palette=colors
    }
    c.log.add('settings',{value,source:r.id})
    sendNote(c,{look:{...value,colors}})
    r.lastSettings=settings
  }
  const v={...row.pose,name:view.name,me:view.me,t:view.t,batch:view.batch,world:view.world,
    version:view.version,bodies:view.bodies,peers:[],frame:0,seq:view.seq,
    retry:{id:r.id,frame:row.frame,ms:row.ms,settings:settings&&c.retryRevision}}
  return {v,camera,options:row.options}
}
export function submitted(c,r){
  if(!r)return
  r.sent=true;r.waiting=now()
}
export function accepted(c,v){
  const r=c.refly
  if(!r||v.retry?.id!==r.id||v.retry.frame!==r.next?.row.frame)return
  const gap=now()-(r.origin+v.retry.ms)
  if(gap>100)r.origin+=gap-50
  r.number++;r.lastFrame=v.frame;r.sent=false;r.next=null;r.waiting=now()
  more(c,r).catch(()=>{if(c.refly===r)stopRetry(c,'Recording interrupted')})
}
export function watchRetry(c){
  if(c.refly?.sent&&now()-c.refly.waiting>1600)c.refly.sent=false
}
