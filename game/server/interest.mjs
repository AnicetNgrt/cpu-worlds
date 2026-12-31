// The heavy, local particle histories share the ordered camera socket.
// Begin staging outside the scientific domain. On a sudden jump finish
// the uncommitted prefix before the first camera that can sample it.
// Ice has 12 independently framed segments, asteroids one record. Never
// splice a camera into a segment or publish an incomplete snapshot.
import {performance} from 'node:perf_hooks'
import {command} from './world-stamp.mjs'

let enabled=false
export function scopeUpdates(opt){enabled=opt===true}
export function localUpdates(){return enabled}

// Low bits must be in the worker's ordered stream before this camera.
// Bits shifted by two may be spread over future turns. Distances in Mm.
// Uncharted legacy poses remain conservative for both particle systems.
export function demand(v){
  if(v.sector==null||!v.pos||v.pos.length!==3)return 3
  const [x,y,z]=v.pos
  if(v.sector===5){
    const d2=(x+.0452)**2+(y-.0142)**2+(z-.062)**2
    return d2<5.7**2?2:d2<12**2?8:0
  }
  if(v.sector!==1)return 0
  const a=x-24,b=y-6,c=z-69
  const r2=a*a+b*b+c*c
  if(r2<=18**2||r2>=36**2)return 0
  // Match rings.hpp::Ring and flight.mjs::ringFrame. The solver is
  // sampled at |height|<.0041 and radius in (18.931,34.989).
  // Rotation compensation is about the same axis. Even allowing
  // float camera fallbacks, the 10 km slab includes every such view.
  const h=-.28*a+.94*b+.20*c
  if(h*h>=.62**2*1.002)return 0
  return h*h<.010**2*1.002&&r2>18.8**2&&r2<35.1**2?1:4
}
export function visibility(v){
  const mask=demand(v)
  return (mask|mask>>2)&3
}

export class TimelineFeed{
  constructor(prime,initial=null,clock=()=>performance.now(),later=setTimeout){
    this.prime=prime
    this.initial=initial
    this.clock=clock
    this.later=later
    this.records=new WeakMap()
    this.skipped=0;this.bytes=0;this.resumes=0;this.replayed=0
    this.paced=0;this.urgent=0;this.discarded=0
  }
  write(n,state,b,start,replay=false){
    if(n.sock.destroyed)return
    if(start!=null){
      if(start<=state.last)return
      state.last=start
    }
    this.bytes+=b.length
    if(replay)this.replayed+=b.length
    command(n.sock,b)
  }
  join(n){
    const state={last:-Infinity,open:-Infinity,behind:true,queue:null}
    this.records.set(n,state)
    if(!enabled)return this.follow(n)
    // An asteroid record also selects hull scale for distant peers.
    this.initial?.((b,start)=>this.write(n,state,b,start,true))
  }
  abandon(state){
    // Leave last at the most recently written commit. If the socket
    // held a partial knot, the next replay starts again at offset zero.
    if(state.queue)this.discarded+=state.queue.length
    state.queue=null
    state.behind=true
  }
  warm(n){
    const state=this.records.get(n)
    if(!state||n.sock.destroyed)return
    state.open=this.clock()+950
    if(!state.behind||state.queue)return
    const queue=[]
    this.prime((b,start)=>queue.push([b,start,true]),state.last)
    this.resumes++
    state.behind=false
    if(!queue.length)return
    state.queue=queue
    const pump=()=>{
      if(state.queue!==queue||this.records.get(n)!==state||n.sock.destroyed)return
      if(enabled&&this.clock()>state.open)return this.abandon(state)
      if(n.sock.writableLength>65536)return this.later(pump,9)
      const [bytes,start,replay]=queue.shift()
      this.write(n,state,bytes,start,replay)
      this.paced+=bytes.length
      // Send a tiny commit together with its final segment.
      if(queue.length&&queue[0][0].length<=64){
        this.paced+=queue[0][0].length
        this.write(n,state,...queue.shift())
      }
      if(!queue.length){state.queue=null;return}
      this.later(pump,bytes.length>32768?18:5)
    }
    this.later(pump,1+((n.id||0)*7)%13)
  }
  follow(n){
    const state=this.records.get(n)
    if(!state||n.sock.destroyed)return
    state.open=this.clock()+950
    if(state.queue){
      for(const row of state.queue){
        this.urgent+=row[0].length
        this.write(n,state,...row)
      }
      state.queue=null
    }
    if(!state.behind)return
    this.prime((b,start)=>{
      this.urgent+=b.length
      this.write(n,state,b,start,true)
    },state.last)
    state.behind=false
    this.resumes++
  }
  send(n,b,start){
    const state=this.records.get(n)
    if(!state||n.sock.destroyed)return
    if(this.initial&&state.last===-Infinity&&start!=null&&!state.queue)return this.write(n,state,b,start)
    if(enabled&&this.clock()>state.open){
      this.skipped+=b.length
      this.abandon(state)
      return
    }
    if(state.queue){
      // A stalled socket must not retain an unbounded physics history.
      if(state.queue.length>=144){this.abandon(state);state.open=-Infinity;return}
      state.queue.push([b,start,false])
      return
    }
    if(state.behind)this.follow(n)
    this.write(n,state,b,start)
  }
  stats(){return {scoped:enabled,bytes:this.bytes,saved:this.skipped,replayed:this.replayed,
    resumes:this.resumes,paced:this.paced,urgent:this.urgent,discarded:this.discarded}}
}
