// A run follows one game connection. An automatic reconnect opens a new
// segment with the same trip number. All times 'ms' use the gateway clock
// relative to start. Page events retain the browser's own monotonic clock.
import {performance} from 'node:perf_hooks'
import {readFileSync} from 'node:fs'
import {createHash} from 'node:crypto'
import {Journal,shelf,timeline,isFlight} from './flight-store.mjs'
import {signature,preserve} from './flight-world.mjs'
import {attach,detach,environment,updateSampling} from './flight-profile.mjs'

const now=()=>performance.now()
const controlKeys=new Set(('seq keys dx dy lookEdge lookMs zoom dayRate pause reset aurora carrier cave dest fleet follow forest habitat horizon jump kestrel lake land level ring river settlement shore site skyway spot surface terminal town '+
  'guard surround workerReady metadata lateStrips pixelWidth pixelSamples edgePercent vms codecs codec keyframe loadMap bands paths elastic reuse delta merge movingColumns resizeRegions resizeTwelve halfMotion resizeTwentyFour').split(' '))
const cameraKeys=('pos forward right up tanHalf speed heading near alt agl shutter mode sector outer place deck dayStamp target following world zoom zoomGoal zoomRange tanHalf0 zoomMax zoomLimit zoomWhy w h pixelSamples edgePercent').split(' ')
const subset=(o,keys)=>Object.fromEntries(keys.filter(k=>o[k]!==undefined).map(k=>[k,o[k]]))
const safeId=x=>typeof x==='string'&&/^[a-z0-9-]{1,48}$/.test(x)?x:undefined
const stamp=()=>Date.now()
const quantile=(a,q)=>a[Math.floor((a.length-1)*q)]||0
const hash=file=>{try{return createHash('sha256').update(readFileSync(file)).digest('hex')}catch{return null}}
let server
function info(){
  return server??={...environment(),originMs:Number(process.env.PERI_ORIGIN_MS)||0,clockOrigin:performance.timeOrigin,
    configHash:hash('config.json'),mapsHash:hash('data.json'),release:process.env.PERI_RELEASE||null,
    features:Object.fromEntries(Object.entries(process.env).filter(([k,v])=>/^PERI_[A-Z_]+$/.test(k)&&/^[01]$/.test(v)&&!/(KEY|AUTH|SECRET|TOKEN)/.test(k)))}
}
export const sendNote=(c,flight)=>{
  if(c.socket.readyState===1&&c.socket.bufferedAmount<4e6)c.socket.send(JSON.stringify({flightLog:flight}))
}
const safeDate=n=>Number.isFinite(n)&&n>=0?n:null
const send=(f,note)=>sendNote(f.client,note)
const clean=o=>o&&typeof o==='object'&&!Array.isArray(o)

export class Flight {
  constructor(c,msg,cfg,world,sources={}){
    this.client=c
    this.shelf=shelf(msg.book,sources.root)
    this.start=now()
    this.journal=new Journal(this.shelf,()=>send(this,{error:'Storage unavailable. This flight may be incomplete.'}))
    this.journal.summary.trip=safeId(msg.trip)
    this.journal.summary.release=info().release
    this.frames=0;this.lastSecond=0;this.lastProfile=0
    this.codeSamples=0;this.ranges=[]
    this.hot=new Map();this.lost=0;this.deep=false
    this.lastDeep=-Infinity
    this.perSecond=[];this.worstGap=0
    this.putInputs=sources.preserve||preserve
    this.add('start',{schema:1,id:this.journal.id,trip:this.journal.summary.trip,started:this.journal.summary.started,
      at:this.start,clientTime:safeDate(msg.at),page:safeId(msg.page),physicsHz:120,config:cfg,server:info(),world})
    send(this,{id:this.journal.id,at:this.journal.summary.started,deep:false})
    attach(this)
  }
  add(kind,data){
    this.journal.add({ms:now()-this.start,kind,...data})
  }
  input(msg,step){
    if(msg.client)this.add('client',{ping:msg.ping,report:msg.client})
    if(msg.ack!==undefined){
      this.add('ack',{frame:msg.ack,shown:msg.shown,pageOwn:msg.pageOwn,media:msg.media,age:this.client.ackDelay,
        inflight:this.client.outstanding.length,limit:this.client.window})
    }
    const input={}
    for(const k of Object.keys(msg))if(controlKeys.has(k))input[k]=msg[k]
    if(Object.keys(input).length)this.add('control',{step,input})
  }
  tick(step,p,a){
    // Position, body axes and optical axes are distinct with binoculars.
    this.add('pose',{step,seq:this.client.seq,mode:p.mode,near:p.near,pos:p.pos,velocity:p.velocity,forward:p.forward,
      right:p.right,up:p.up,shutter:a.shutter,tanHalf:a.tanHalf,zoom:p.zoom,gaze:p.gaze,gazeUp:p.gazeUp,
      dx:p.dx,dy:p.dy,speed:p.speed,heading:p.heading,agl:p.agl,alt:p.alt,sector:p.sector,
      gazeDx:p.gazeDx,gazeDy:p.gazeDy,zoomGoal:p.zoomGoal,motion:p.motion,following:p.following,site:p.landedSite})
  }
  begun(x,n){
    const {v,world,camera,options}=x
    if(!world||!camera)return
    const id=signature(world)
    if(id!==this.signature){
      this.signature=id
      const state=this.state=(this.state||0)+1
      const archive=this.putInputs(world,ok=>{
        if(!ok){
          this.journal.summary.missing=true
          this.add('gap',{part:'world',state})
        }
      })
      this.add('world',{state,stamp:world.toString('base64'),...archive})
    }
    this.add('camera',{frame:v.frame,view:n,batch:v.batch,seq:v.seq,cameraTime:v.t,waiting:x.at-x.asked,
      raw:camera.toString('base64'),state:this.state,settings:x.settings,options,
      pose:subset(v,cameraKeys),source:v.retry?.frame,sourceId:v.retry?.id})
    const s=this.journal.summary
    s.frames=++this.frames
    if(v.place)s.place=v.place
    s.width=v.w;s.height=v.h
  }
  drawn(x,d){
    const by=new Map()
    for(const r of d.areas){
      const m=by.get(r.vm)??[r.vm,0,0,0,0]
      m[1]++;m[2]+=r.w*r.h;m[3]+=r.ms;m[4]=Math.max(m[4],r.ms)
      by.set(r.vm,m)
    }
    const slowest=d.areas.reduce((a,b)=>a&&a.ms>b.ms?a:b,null)
    this.add('draw',{frame:x.v.frame,renderMs:d.ms,cpuMs:d.cpu,elapsed:now()-x.at,machines:[...by.values()],
      slowest:slowest&&[slowest.vm,slowest.x,slowest.y,slowest.w,slowest.h,slowest.ms],
      areas:this.deep?d.areas.map(({vm,x,y,w,h,ms})=>[vm,x,y,w,h,ms]):undefined})
  }
  sent(v,bytes){
    const c=this.client
    this.add('send',{frame:v.frame,bytes,codec:v.native?'h264':'jpeg',key:v.key,light:v.light,edges:v.edgeCount,
      fps:c.fps,renderMs:v.ms,gatherMs:v.gatherMs,encodeMs:v.codeMs,ackMs:v.ackMs,limit:v.limit,buffered:c.socket.bufferedAmount,
      ack:c.ack,outstanding:c.outstanding.length,works:c.works?.size,seq:v.seq})
  }
  switchDeep(on){
    if(this.deep===on)return
    this.deep=on
    if(on)this.ranges.push([stamp()])
    else if(this.ranges.length)this.ranges.at(-1)[1]=stamp()
    this.add('profile',{on})
    updateSampling()
    send(this,{deep:on})
  }
  async message(msg){
    const c=this.client
    if(msg.settings&&clean(msg.settings)){
      const s=msg.settings
      if(!Number.isSafeInteger(s.id)||s.id<0)return
      this.settings=s.id
      this.add('settings',{at:msg.at,value:s})
    }else if(Array.isArray(msg.colors)&&msg.colors.length<=450&&msg.colors.every(x=>typeof x==='string'&&/^[a-f0-9]{6}$/i.test(x))){
      this.add('palette',{id:msg.id,offset:msg.offset,colors:msg.colors})
    }else if(msg.samples&&Array.isArray(msg.samples)){
      for(const row of msg.samples.slice(0,40)){
        if(!clean(row)||!Number.isFinite(row.at))continue
        if(row.type==='present'&&Number.isInteger(row.frame)){
          this.journal.summary.shown++
          if(Number.isFinite(row.displayInterval)){
            this.perSecond.push(row.displayInterval)
            if(row.displayInterval>this.worstGap){this.worstGap=row.displayInterval;this.slowFrame=row.frame}
          }
        }
        if(row.type==='js'&&Array.isArray(row.stacks)){
          for(const stack of row.stacks){
            if(!Array.isArray(stack)||typeof stack[0]!=='string'||!Number.isSafeInteger(stack[1])||stack[1]<1||stack[1]>500)continue
            this.hottest('page',stack[0].split(' ← ')[0].slice(0,90),stack[1])
          }
        }
        this.add('page',{sample:row})
      }
    }else if(typeof msg.deep==='boolean'){
      if(msg.deep&&now()-this.lastDeep<450)return send(this,{deep:!!this.deep})
      if(msg.deep)this.lastDeep=now()
      this.switchDeep(msg.deep)
    }else if(msg.marker===true){
      const ms=this.journal.summary.marker=now()-this.start
      const frame=Number.isSafeInteger(msg.frame)&&msg.frame>0&&msg.frame<=c.sent?msg.frame:c.sent
      this.journal.summary.markerFrame=frame
      this.add('marker',{frame,at:msg.at})
      send(this,{marked:frame,ms})
    }else if(msg.list){
      if(this.listing)return
      this.listing=true
      try{
        await this.journal.flush()
        const flights=await this.shelf.recent(isFlight(msg.before)?msg.before:'z')
        send(this,{flights})
      }finally{this.listing=false}
    }else if(isFlight(msg.chart)&&!this.loading){
      this.loading=true
      try{
        const data=await timeline(this.shelf.path(msg.chart)),points=[]
        // Keep slow frames even when many minutes are drawn in 240 columns.
        const span=Math.max(1,Math.ceil(data.length/240))
        for(let i=0;i<data.length;i+=span){
          const group=data.slice(i,i+span)
          const worst=group.reduce((a,b)=>a.max>b.max?a:b)
          points.push([group.at(-1).time,Math.min(...group.map(x=>x.fps)),worst.max,group.some(x=>x.deep)?1:0,worst.time,worst.slowFrame])
        }
        send(this,{chart:msg.chart,points})
      }finally{this.loading=false}
    }
  }
  hottest(role,name,count){
    if(!name||!count||name.includes('[unresolved]')||name.startsWith('('))return
    const key=role+' '+name
    if(this.hot.size>3500&&!this.hot.has(key))return
    const entry=this.hot.get(key)??{role,name,count:0}
    entry.count+=count;this.hot.set(key,entry)
  }
  mark(){
    const t=now()-this.start,s=this.journal.summary
    const dt=t-this.lastSecond
    this.lastSecond=t
    s.seconds=t/1000
    const a=this.perSecond.splice(0).sort((a,b)=>a-b)
    const fps=dt>0?Math.round(a.length*10000/dt)/10:0
    const deep=!!this.deep&&!this.client.pause
    if(deep)s.profiled+=dt/1000
    s.longestGapMs=Math.max(s.longestGapMs??0,Math.round(a.at(-1)??0))
    const slowFrame=this.slowFrame
    this.worstGap=0;this.slowFrame=null
    return {time:Math.round(t),frame:this.frames,fps,p95:quantile(a,.95),max:Math.round(a.at(-1)??0),slowFrame,deep}
  }
  second(gateway){
    const c=this.client,mark=this.mark(),s=this.journal.summary
    s.codeSamples=this.codeSamples
    if(this.hot.size){
      const by=[...this.hot.values()].sort((a,b)=>b.count-a.count)
      s.hot=['worker','dealer','gateway','page'].flatMap(role=>by.filter(x=>x.role===role).slice(0,3))
    }
    this.add('second',{...mark,page:c.client,network:{buffered:c.socket.bufferedAmount,ackDelay:c.ackDelay,
      pageMs:c.pageMs,pageGap:c.pageGap,late:c.late,pageBehind:c.pageBehind,ack:c.ack,sent:c.sent,
      fps:c.fps,peaks:c.sendPeaks,queue:c.works?.size,capacity:c.vms?.wish},gateway})
    if(!this.journal.failed)send(this,{progress:{...mark,shown:this.journal.summary.shown,bytes:this.journal.summary.bytes,
      code:this.codeSamples,nativeAt:gateway.machineSampleAt,missing:this.journal.summary.missing,hot:s.hot}})
    this.journal.flush(mark)
  }
  end(code){
    this.add('end',{code})
    this.journal.summary.codeSamples=this.codeSamples
    this.endAt=stamp()
    if(this.deep)this.ranges.at(-1)[1]=this.endAt
    const tail=detach(this),mark=this.mark()
    if(!tail)return this.journal.close(mark)
    this.journal.summary.ended=true
    this.journal.flush(mark)
    return tail.then(()=>this.journal.close())
  }
}
