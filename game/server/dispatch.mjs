/** Keep temporal references local. A camera moved to a different CPU always
 * starts at IDR. Delivery of unrelated cameras doesn't wait on slow sessions.
 */
import {renderDirect} from './pool.mjs'
import {performance} from 'node:perf_hooks'
const ms=()=>performance.now()
const oneDecimal=x=>Math.round(x*100)/100
export function wantsVideo(c,cfg){
  const slow=c.client&&(c.client.rx95>31||c.client.age95>115||c.client.decode95>15)
  return cfg.avc&&c.h264&&!c.videoError&&(c.codec==='h264'||(c.codec==='auto'&&cfg.autoVideo&&
    (cfg.autoVideo==='prefer'||(c.late||0)>10||slow||c.encoder||c.lane)))
}
export function lanes(candidates,cfg){
  return candidates.filter(n=>n.native&&(!cfg.videoMask?.length||cfg.videoMask.includes(n.id)))
}
export function dispatch(active,clients,workers,makeView,config,send,capture,onError,start){
  const loads=new Map(workers.map(n=>[n,0])),jobs=new Map(),rest=[]
  for(const p of clients)if(loads.has(p.lane))loads.set(p.lane,loads.get(p.lane)+1)
  for(const c of active){
    if(!workers.length||!wantsVideo(c,config)||c.cooldown>start){
      if(c.lane){c.lane=null;c.resetLane=true}
      if(c.owner||c.side){c.waiting--;continue}
      rest.push(c)
      continue
    }
    const candidates=workers.filter(n=>!n.sock.destroyed&&(jobs.get(n)?.length||0)<4)
    if(!candidates.length){
      c.lane=null
      if(c.owner||c.side){c.waiting--;continue}
      rest.push(c)
      continue
    }
    const sibling=(c.owner||c.side)?.lane
    const expense=n=>loads.get(n)*125+100/n.cores+n.jobs.size*8+Math.min(n.delay||0,90)+(n.blockedUntil>start?200:0)+(sibling===n?600:0)
    const best=candidates.reduce((a,b)=>expense(a)<expense(b)?a:b)
    const previous=c.lane
    const node=candidates.includes(previous)&&!(previous.blockedUntil>start)&&previous!==sibling?previous:best
    if(!jobs.has(node))jobs.set(node,[])
    if(previous!==node)loads.set(node,loads.get(node)+1)
    if(c.encoder){c.encoder.close();c.encoder=null;c.pending=null}
    c.lastImage=null
    c.lane=node
    const options={stream:2*c.p.id+(c.path||0),reset:previous!==node||!!c.resetLane||!!c.needIDR,
      crf:config.directCrf??config.crf??15,kbps:config.directKbps??config.maxKbps??54000,
      preset:config.directPreset||0,threads:Math.min(node.cores,config.directThreads||6)}
    c.resetLane=false
    c.videoPending=(c.videoPending||0)+1
    jobs.get(node).push({c,options,v:makeView(c)})
  }
  for(const [node,items] of jobs){
    const views=items.map(x=>x.v)
    if(items.length>1)for(const {options} of items)options.threads=Math.max(1,Math.floor(options.threads/items.length))
    renderDirect(node,views,items.map(x=>x.options),config).then(({stat,tiles})=>{
      const elapsed=ms()-start
      capture(views,tiles.map(t=>[t]),[stat],elapsed)
      if(config.evacuate){
        const late=elapsed>config.evacuate
        node.persistent=late?(node.persistent||0)+1:Math.max(0,(node.persistent||0)-1)
        if(node.persistent>=4&&workers.some(n=>n!==node&&!(n.blockedUntil>start)&&!loads.get(n))){
          node.persistent=0
          node.blockedUntil=ms()+4000
        }
      }
      for(const [i,tile] of tiles.entries()){
        const {c,v,options}=items[i]
        // activate() detached this obsolete full-image stream. Its late
        // completion cannot invalidate a new camera's regional references.
        if(config.resumeRegions===true&&config.patientJobs===true&&c.tiles?.live&&c.lane!==node)continue
        if(c.lane!==node||c.socket.readyState!==1||c.pause||v.frame<=c.sent||c.socket.bufferedAmount>1e6||!wantsVideo(c,config)){
          c.resetLane=true
          continue
        }
        // Never skip an encoded reference silently, including an in-flight
        // response following a keyframe request, a pause, or a hot mode switch.
        if((c.resetLane||c.needIDR)&&!tile.key){c.needIDR=true;continue}
        c.needIDR=false
        const {data,view,key,...strip}=tile
        send(c,{...v,merged:true,codec:'h264',key,native:true,avc:'avc1.42C02A',ms:oneDecimal(elapsed),
          workers:[stat],strips:[strip],avcMs:tile.encode,jpegDecode:0,avcEncode:tile.encode,
          avcAvailable:true,ackMs:Math.round(c.ackDelay||0),quality:options.crf},[data])
      }
    }).catch(err=>{
      for(const {c} of items){
        if(c.lane===node){c.lane=null;c.resetLane=true;c.cooldown=ms()+1000}
      }
      onError(err)
    }).finally(()=>{
      for(const {c} of items){c.videoPending--;c.waiting--}
    })
  }
  return rest
}
