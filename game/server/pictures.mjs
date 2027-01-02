// What every player sees. The dealer (deal.mjs) is told where each one looks, as often as the camera moves, and starts a picture from the
// newest view whenever the drawing VMs have room. The finished picture comes back coded and gets its header here.
import {performance} from 'node:perf_hooks'
import {Dealer} from './deal.mjs'
import {currentRetry,accepted,submitted} from './flight-retry.mjs'
import {edgeSamples} from './pixel-size.mjs'
import {CameraTeams} from './camera-teams.mjs'
import {cameras,follow} from './pool.mjs'
import {stamp} from './world-stamp.mjs'
import {mapped} from './loadmap.mjs'
import {look,wide,forget as forgetWide} from './wide.mjs'

const now=()=>performance.now(),TOP=128,ANY=65535
// Up to four streams per connection: 0 the picture itself, 1 to 3 the wide ones behind it.
const stream=(c,k)=>4*c.stream+k
export const pictures={begun:0,made:0,lost:0,passed:0,wide:0,stopped:0,cpu:0} // lost: begun and never whole, so never shown. stopped: see #stopped

export class Pictures{
  teams=new CameraTeams()
  // cores: of a VM by its number. send(c,header,parts): a packet for the page
  constructor(program,address,port,{cores,send}){
    this.cores=cores;this.send=send
    this.players=new Map() // number of the stream -> connection
    this.load=new Map()    // VM -> share of its cores at work in the last second
    this.report={rows:[]}
    this.dealer=new Dealer(program,[address,port],{
      begun:(id,frame)=>this.#begun(id,frame),drawn:(id,frame,d)=>this.#drawn(id,frame,d),
      picture:(id,frame,p)=>this.#picture(id,frame,p),vms:r=>this.#vms(r),stopped:id=>this.#stopped(id),lost:()=>this.#lost()})
  }
  // This is what c should see now. v: the view, group: the VMs that may draw. False: the VMs do not hold a whole world yet
  see(c,v,cfg,group,near){
    const replay=c.refly&&currentRetry(c,v)
    if(replay)v=replay.v
    follow(v)
    const last=c.lastView,step=last?.near===v.near?Math.hypot(...v.pos.map((x,k)=>x-last.pos[k])):Infinity
    const elsewhere=step>.3&&step>20*(c.lastStep??0) // at once 300 m away or at another world, not by flying
    c.lastView=v;c.lastStep=step
    const camera=replay?.camera??cameras([v]),world=stamp(group,camera,v)
    if(!world)return false
    c.views??=new Map();c.works??=new Set()
    this.players.set(c.stream,c)
    if(c.stops?.ids.size&&this.#elsewhere(c,v)){for(const id of c.stops.ids)this.dealer.resume(id);c.stops.ids.clear()}
    const cost=this.teams.view(c,elsewhere||last?.w!==v.w)
    const still=!c.h264||c.codec==='jpeg',n=c.views.at=(c.views.at??0)+1,most=c.vms?.wish?.[1]??this.teams.limit(c)??ANY
    const options={w:v.w,h:v.h,quality:still?cfg.quality:Math.round(cfg.videoCrf*10),still,most,elsewhere,pixelSamples:v.pixelSamples,edgePercent:v.edgePercent}
    if(replay?.options){
      options.most=replay.options.most
      if(still===replay.options.still)options.quality=replay.options.quality
    }
    const asked=now()
    c.views.set(n,{v,still,cost,world,camera,options,asked,settings:v.retry?.settings??c.log?.settings})
    this.dealer.see(stream(c,0),n,options,world,camera)
    submitted(c,c.refly)
    if(c.turned){c.turned=false;this.dealer.hurry(stream(c,0))}
    if(!c.surround||replay)return true
    look(c,v,near)
    // A few VMs are enough for the wide ones, so that they never hold up the picture itself.
    for(const [k,w] of wide(c)){
      const camera=cameras([w])
      this.dealer.see(stream(c,k),w.number,{w:w.w,h:w.h,quality:90,still:true,most:Math.max(1,Math.round(.07*group.length))},stamp(group,camera,w)??world,camera)
    }
    return true
  }
  key(c){if(this.players.has(c.stream))this.dealer.key(stream(c,0))}
  leave(c){
    if(!this.players.delete(c.stream))return
    for(let k=0;k<4;k++)this.dealer.leave(stream(c,k))
    forgetWide(c)
  }
  #begun(id,frame){
    const c=this.players.get(id>>2)
    if(!c||id&3)return
    for(const n of c.views.keys()){if(n>=frame)break;if(!c.works.has(n))c.views.delete(n)}
    const x=c.views.get(frame)
    if(!x)return
    x.v.frame=++c.frame;x.at=now();c.works.add(frame);pictures.begun++
    c.log?.begun(x,frame)
    if(x.v.retry)accepted(c,x.v)
  }
  // What this player sees brought down two VMs. He gets no pictures until he looks at something else, and is told so. Every time in a row he waits longer.
  #stopped(id){
    const c=this.players.get(id>>2)
    if(!c)return
    const v=c.lastView,t=now()
    console.error('Dealer: two VMs were lost with the same piece, stream',id,JSON.stringify({pos:v.pos,forward:v.forward,near:v.near,t:v.t}))
    pictures.stopped++
    if(!c.stops||t-c.stops.at>6e5)c.stops={ids:new Set(),times:0}
    if(!c.stops.ids.size){c.stops.times++;c.stops.pos=v.pos;c.stops.forward=v.forward;c.stops.near=v.near}
    c.stops.at=t;c.stops.ids.add(id)
    if(id&3)return
    pictures.lost+=c.works.size;c.works.clear();c.views.clear()
    if(c.socket.readyState===1)c.socket.send(JSON.stringify({stopped:1}))
  }
  // Turned by 30 degrees, 300 m away or at another world.
  #elsewhere(c,v){
    const s=c.stops
    if(now()-s.at<Math.min(3e5,3000*4**(s.times-1)))return false
    return v.near!==s.near||v.forward.reduce((n,x,k)=>n+x*s.forward[k],0)<.866||Math.hypot(...v.pos.map((x,k)=>x-s.pos[k]))>.3
  }
  #drawn(id,frame,d){
    pictures.cpu+=d.cpu/1000
    const c=this.players.get(id>>2),x=c&&!(id&3)&&c.views.get(frame)
    if(!x)return
    this.teams.drawn(x.cost,d.cpu,now())
    x.drawn=d
    c.log?.drawn(x,d)
    mapped(c.p.id,d.areas,id=>this.cores(id),x.v.w,x.v.h)
  }
  #picture(id,frame,p){
    const c=this.players.get(id>>2)
    if(!c)return
    if(id&3){pictures.wide++;return wide.came(c,id&3,frame,p.units)}
    const x=c.views.get(frame)
    for(const n of c.works){
      if(n>frame)break
      if(n<frame){
        pictures.lost++
        c.log?.add('drop',{frame:c.views.get(n)?.v.frame,view:n,reason:'superseded'})
      }
      c.works.delete(n);c.views.delete(n)
    }
    if(x?.at){const took=now()-x.at;c.made=c.made?.9*c.made+.1*took:took} // ms from its start until it is coded
    if(p.key)c.cut=false
    if(!x||!x.drawn||c.pause||c.socket.readyState!==1||c.cut&&!x.still||x.still&&c.socket.bufferedAmount>1e6){
      // The page does not get this one: the next it gets stands alone.
      pictures.passed++
      c.log?.add('drop',{frame:x?.v.frame,view:frame,buffered:c.socket.bufferedAmount,
        reason:!x?.drawn?'no picture':c.pause?'paused':c.socket.readyState!==1?'disconnected':c.cut?'waiting for keyframe':'backpressure'})
      if(!c.cut){c.cut=true;this.key(c)}
      return
    }
    pictures.made++
    const {strips,workers}=this.#makers(c,x.v,x.drawn),head={...x.v,merged:true,ms:x.drawn.ms,gatherMs:p.gather,codeMs:p.code,workers,strips,ackMs:Math.round(c.ackDelay||0)}
    const samples=head.edgePercent?[edgeSamples(head,p)]:[]
    if(x.still)return this.send(c,head,[...samples,p.units])
    if(p.key)c.avc='avc1.'+p.config.toString('hex',1,4).toUpperCase() // the bytes that say profile, limits and level
    this.send(c,{...head,native:true,codec:'h264',key:p.key,avc:c.avc,config:p.config.length,light:p.lights.length},[...samples,p.config,p.lights,p.units])
  }
  // Who drew what, as the page shows it: rectangles of one VM each, and every VM once.
  #makers(c,v,{areas,ms}){
    const strips=joined(areas).map(({vm,ms,...r})=>({worker:vm,...r,ms:Math.round(ms*10)/10})),by=new Map()
    for(const s of strips){
      let w=by.get(s.worker)
      if(!w)by.set(s.worker,w={id:s.worker,cores:this.cores(s.worker),ms:0,rtt:0,load:this.load.get(s.worker)??0,mp:0,players:[{id:v.me,name:v.name,rows:0,strips:[]}]})
      const p=w.players[0]
      w.ms=Math.round((w.ms+s.ms)*10)/10;p.rows+=s.h*s.w/v.w;p.strips.push({x:s.x,y:s.y,w:s.w,h:s.h})
    }
    for(const w of by.values()){const p=w.players[0];w.mp=Math.round(p.rows*v.w/Math.max(1,w.ms/w.cores)/10)/100;p.rows=Math.round(p.rows)}
    c.drew=new Set(by.keys());c.drawMs=ms
    return {strips,workers:[...by.values()].sort((a,b)=>a.id-b.id)}
  }
  #vms(r){
    const before=new Map(this.report.rows.map(x=>[x.vm,x.idle])),t=now(),gone=(t-(this.report.at??t))/1000
    if(gone>0)for(const x of r.rows)if(before.has(x.vm))this.load.set(x.vm,Math.round(100*Math.max(0,Math.min(1,1-(x.idle-before.get(x.vm))/gone/x.cores)))/100)
    this.report={...r,at:t}
  }
  // The dealer stopped and starts again: it knows nobody, and what it held is gone.
  #lost(){
    for(const c of this.players.values()){
      c.log?.add('drop',{reason:'dealer restarted',count:c.works.size})
      pictures.lost+=c.works.size;c.views.clear();c.works.clear();c.stops?.ids.clear()
    }
    this.report={rows:[]}
    this.teams=new CameraTeams()
  }
  health(){return {twice:this.report.twice,refused:this.report.refused,wrong:this.report.wrong,late:this.report.late,stuck:this.report.stuck,vms:this.report.rows.map(({vm,cores,pieces,cpu,oldest})=>({vm,cores,pieces,cpu:Math.round(cpu),oldest:Math.round(1000*oldest),load:this.load.get(vm)}))}}
}
// Neighbouring pieces of one VM become one rectangle, first along the rows, then downwards.
export function joined(areas){
  const out=[]
  for(const a of [...areas].sort((a,b)=>a.y-b.y||a.x-b.x)){
    const l=out.at(-1)
    if(l&&l.vm===a.vm&&l.y===a.y&&l.h===a.h&&l.x+l.w===a.x){l.w+=a.w;l.ms+=a.ms}
    else out.push({...a})
  }
  const tall=[]
  for(const a of out){
    const o=tall.find(b=>b.vm===a.vm&&b.x===a.x&&b.w===a.w&&b.y+b.h===a.y)
    if(o){o.h+=a.h;o.ms+=a.ms}else tall.push(a)
  }
  return tall
}
// The player's own minimum and maximum number of VMs, from the menu of the page (bindMachines in page/flight.js). Two whole numbers in
// range, or 0 for no wish. All VMs draw for everybody in turn, so a minimum is kept as long as so many are there.
export function machineWish(c,x){
  const whole=n=>Number.isInteger(n)&&n>=1&&n<=TOP
  if(x===0)c.vms={wish:null}
  else if(Array.isArray(x)&&x.length===2&&x.every(whole)&&x[0]<=x[1])c.vms={wish:x}
}
export function tellMachines(pilots,group,cores){
  for(const c of pilots)if(c.vms&&!c.pause&&c.socket.readyState===1&&c.socket.bufferedAmount<65536){
    const m=JSON.stringify({machines:{top:TOP,have:group.length,connected:group.length,drew:c.drew?.size??0,known:!!c.drew,
      vcpu:[...c.drew??[]].reduce((n,id)=>n+cores(id),0),strips:0,set:c.vms.wish}})
    if(m!==c.vmsTold)c.socket.send(c.vmsTold=m)
  }
}
