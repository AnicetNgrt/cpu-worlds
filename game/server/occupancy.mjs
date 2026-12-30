// A flight is a world actor. A connection is one observer and control source.
// Keep a lost link's body on the same simulation timeline as the other pilots.
import {randomBytes,createHash} from 'node:crypto'
import {performance} from 'node:perf_hooks'
import {serialize,deserialize} from 'node:v8'
import {readFileSync,writeFileSync,lstatSync,existsSync,unlinkSync,renameSync} from 'node:fs'
import {writeFile,rename} from 'node:fs/promises'
import {restore as restoreZoom} from './zoom.mjs'
import {armada} from './habitat-fleet.mjs'
import {domain} from './ephemeris.mjs'
import {worldSecond} from './clock.mjs'
import {spawn} from './flight.mjs'

// grace: how long a lost ship keeps its seat and its body in the world.
// keep: how long its place stays saved after that, without either.
const grace=45000, limit=16, keep=600000, most=64, size=4*1024*1024
const digest=key=>createHash('sha256').update(key).digest('hex')
const vector=v=>Array.isArray(v)&&v.length===3&&v.every(Number.isFinite)
const sound=p=>Number.isSafeInteger(p?.id)&&p.id>0&&p.keys instanceof Set&&p.pressed instanceof Set&&
  Number.isFinite(p.tanHalf)&&[p.pos,p.forward,p.up,p.right,p.velocity].every(vector)

// Saved objects point at the ephemeris singletons. Bind them to the live ones.
function rebind(data,catalog){
  const live=new Map(),seen=new Set()
  if(data.catalog?.length!==catalog.length)return false
  for(let i=0;i<catalog.length;i++){
    const a=data.catalog[i],b=catalog[i]
    if(a.id!==b.id||a.name!==b.name||a.radius!==b.radius||a.pos.length!==3||!a.pos.every((v,n)=>v===b.pos[n]))return false
    live.set(a,b)
    live.set(a.pos,b.pos)
  }
  const walk=x=>{
    if(!x||typeof x!=='object')return x
    if(live.has(x))return live.get(x)
    if(seen.has(x)||x instanceof Set||ArrayBuffer.isView(x))return x
    seen.add(x)
    for(const k of Object.keys(x))x[k]=walk(x[k])
    return x
  }
  for(const s of data.seats)walk(s.p)
  return true
}

// A moving deck has gone on without its passenger, and an old course is no
// longer true. Stand still at the same point, looking the same way.
function settle(p,age){
  const a=p.plan,riding=p.ride||p.passenger||p.platform||a?.fleet||a?.attached||
    a?.landing?.slip&&a.landing.done!==true||['cabin','rail'].includes(p.mode)
  if(riding||age>grace){
    if(riding||a||p.following!=null||p.escort){
      p.ride=p.passenger=p.platform=p.terminal=p.ticket=p.town=null
      p.plan=p.following=p.escort=null
      p.mode='manual'
    }
    p.order=p.fleetOrder=null
    p.velocity=[0,0,0]
    p.speed=p.thrustTime=p.boostTime=0
  }
  p.keys.clear()
  p.pressed.clear()
  p.dx=p.dy=p.lookLeft=0
}
// What goes into a file of saved players, and nothing else.
const FIELDS=[
  'id','slot','name',                                                              // who
  'pos','sector','outer','near','mode','alt','agl','height','range','instrumentTime',          // where
  'forward','up','right','heading','autoLevel','tanHalf','tanHalf0','zoom','zoomGoal','zoomRate',  // which way, how close
  'gaze','gazeUp','gazeBody','gazePoint','gazeRange','gazeDirty',
  'velocity','speed','motion','shutter',                                           // how fast
  'landedSite','townBerth','town','outfit','foot','platform','passenger','terminal','ticket','penned','civFloor',     // on what
  'beltSide','cableSide','ringSide','release','recoverSign','lane','laneFrom','laneGoal','laneHome','lanePlane','siteLane',
  'plan','order','fleetOrder','following','escort','calm','peek','resetRequested',  // on the way to where, and looking aside meanwhile
  'keys','pressed','dx','dy','lookLeft','thrustTime','boostTime'                    // every return empties these, but looks for them
]
// Left out on purpose: made anew within a step or two, over within a second, or reset by every return.
const LEFT=['clockPace','clockWas','went','gains','thrustInput','thrustScale','takeover','wedge','glide','ride',
  'gazeDx','gazeDy','gazeHome','gazeTurn','gazeWait','zoomAsk','zoomCalm','zoomLook','zoomMost','zoomOpen','zoomPace','zoomTo','zoomWhy']
const KNOWN=new Set([...FIELDS,...LEFT]),strange=new Set()
const word=v=>v===null||typeof v==='boolean'||typeof v==='number'||typeof v==='string'&&v.length<=200
const plain=v=>word(v)||Array.isArray(v)&&v.length<=16&&v.every(word)
const told_=new Set()
/** The state of one player for a file. Its parts are the player's own, not copies. Of a ship it rides, which one and when: a return puts it aboard again (settle). */
export function savedState(p){
  const s={}
  for(const k of FIELDS)if(p[k]!==undefined)s[k]=p[k]
  for(const k of Object.keys(p))if(!KNOWN.has(k)&&p[k]!==undefined){
    const keep=plain(p[k]);if(keep)s[k]=p[k]
    if(p[k]!==null&&!strange.has(k+keep)&&strange.size<200){strange.add(k+keep);console.warn(keep?'A field of a player is on no list, saved as it is:':'A field of a player is on no list and NOT saved:',k.slice(0,40))}
  }
  if(p.ride)s.ride={visit:p.ride.visit,t:p.ride.ship?.t??p.ride.t,name:p.ride.ship?.q?.name??p.ride.name,...(p.ride.pace!=null?{pace:p.ride.pace}:{})}
  if(p.plan?.fleet)s.plan={body:p.plan.body,fleet:p.plan.fleet}
  if(p.plan?.castoff&&p.ride)s.plan=null      // leaving that ship: ride says it all
  return s
}
/** After a file could not be written: the same player with every field that can be. It then stands still at its place. Null: not even a place is left. */
export function soundState(s){
  const q={},lost=[]
  for(const k of Object.keys(s))try{if(serialize(s[k]).length>size/8)throw 0;q[k]=s[k]}catch{lost.push(k)}
  for(const k of lost)if(!told_.has(k)&&told_.size<200){told_.add(k);console.warn('A place is saved without its field',k)}
  if(!lost.length)return s
  q.keys=new Set();q.pressed=new Set()
  if(!sound(q))return null
  const ride=q.ride
  q.plan??={};settle(q,Infinity)
  if(ride)q.ride=ride
  return q
}
// ---- who rode a ship when his place was saved, or was on the way to one, is not left where the ship was: it has moved on.
// What to take up again, read before settle lets go of it. Null: nothing to do with ships.
function rode(p){
  try{const r=p.ride,to=p.plan?.fleet??null;return r||to?{ride:r?{...r}:null,to,seated:p.mode==='formation'&&!p.plan}:null}catch{return {ride:null,to:null,seated:false}}
}
const known=v=>armada.enabled&&Number.isInteger(v?.site)&&v.site>=0&&v.site<5&&!!armada.at(v.world,v.index,0)
// The ship of the saved moment, if the place still belongs to it: the next step carries him from there to the ship of now (rotate in habitat-helm.mjs).
function sameShip(p,r,t){
  if(!known(r?.visit))return null
  const at=r.ship?.t??r.t;if(!Number.isFinite(at)||at>t+5||t-at>keep*.001+60)return null
  const {world,index}=r.visit,ship=armada.at(world,index,at);if(r.name!=null&&r.name!==ship.q.name)return null
  if(p.near!==world||p.outer||!(Math.hypot(...armada.local(ship,p.pos))<3*ship.q.capital.h+29000))return null
  return {ship,visit:r.visit,...(Number.isInteger(r.pace)?{pace:r.pace}:{})}
}
// In this order: the very place aboard; his berth on that ship as it flies now; the place where newcomers start. Nothing here may stop the server.
function reboard(p,was,t,age,others){
  try{
    let r=null;try{r=sameShip(p,was.ride,t)}catch{}
    const v=was.to??was.ride?.visit,whole=known(v)&&(was.ride?.name==null||was.ride.name===armada.at(v.world,v.index,0).q.name)
    if(was.to&&age<=grace&&whole){if(r)p.ride=r;p.order={dest:v.world,low:false,fleet:v};return 'on his way again'}      // the trip goes on
    if(r&&!was.to){p.ride=r;if(was.seated)p.mode='formation';return 'aboard again'}
    if(whole){
      const b=armada.frame(v.world,v.index,v.site,p.slot,t);if(![b.pos,b.forward,b.up,b.right].every(vector))throw 0
      Object.assign(p,{pos:b.pos,forward:b.forward,up:b.up,right:b.right,near:v.world,sector:domain(v.world),outer:false,mode:'formation',ride:{ship:b.ship,visit:v}});return 'at his berth'
    }
  }catch{}
  try{const {name,id}=p;Object.assign(p,{ride:null,order:null,plan:null,fleetOrder:null},spawn(id,others),{name});return 'at the start'}catch{return 'left where he was'}
}
function potentiallySeen(p,q){
  // A following pilot can be looking away briefly, including across charts.
  if(p.following===q.id||p.order?.follow===q.id||p.plan?.followAfter===q.id)return true
  if(p.sector!==q.sector)return false
  const x=q.pos[0]-p.pos[0],y=q.pos[1]-p.pos[1],z=q.pos[2]-p.pos[2]
  // Circumscribe the view and a 64 metre body. This gate intentionally
  // overestimates visibility and is independent of fog, depth and LOD.
  // The lens can look away while the ship continues along its course.
  const sight=p.gaze??p.forward
  const forward=x*sight[0]+y*sight[1]+z*sight[2]
  const depth=forward+64e-6
  if(depth<0)return false
  const lateral=depth*Math.hypot(1,16/9)*p.tanHalf+64e-6
  return x*x+y*y+z*z-forward*forward<=lateral*lateral
}

export function presence(pilots,join,now=()=>performance.now(),policy={}){
  // Keys are per-page, in RAM only. No transport/encoder objects are kept
  // after a disconnect. A pilot may have at most one live input source.
  const codes=new Map(),active=new WeakMap(),away=new Set()
  // Places without a seat, by the hash of their key. The file holds no key.
  const kept=new Map()
  let writing=false,again=false,told=false,gone=false
  const readAt=new Map()
  function put(proof,seat){
    kept.delete(proof)
    kept.set(proof,seat)
    while(kept.size>most)kept.delete(kept.keys().next().value)
  }
  function expireKept(at=Date.now()){
    for(const [proof,s] of kept)if(at>=s.until)kept.delete(proof)
  }
  // Everything that could still come back, from now on. Null: nobody.
  function snapshot(){
    const at=Date.now(),seats=[]
    expireKept(at)
    for(const c of pilots){
      const key=active.get(c)
      if(key&&!c.departing)seats.push({p:savedState(c.p),origin:c.origin,proof:digest(key),left:at,until:at+keep})
    }
    for(const a of away)if(a.key)seats.push({p:savedState(a.p),origin:a.origin,proof:digest(a.key),left:a.left,until:a.left+keep})
    for(const [proof,s] of kept)seats.push({p:savedState(s.p),origin:s.origin,proof,left:s.left,until:s.until})
    if(!seats.length)return null
    const w=policy.world()
    const whole=seats=>{
      const bytes=serialize({schema:1,clock:w.clock,features:w.features,catalog:w.catalog,seats})
      if(bytes.length>size)throw Error('too large')
      return bytes
    }
    try{return whole(seats)}catch{}
    // Somebody's state cannot be written. Each one by itself, so that nobody else loses a place by it.
    const good=[]
    for(const s of seats){const p=soundState(s.p);if(p)good.push({...s,p})}
    return good.length?whole(good):null
  }
  function trouble(error){
    if(!told)console.warn('Places not saved:',error.message)
    told=true
  }
  async function save(){
    if(!policy.file)return
    if(writing){again=true;return}
    writing=true
    try{
      const bytes=snapshot()
      if(bytes){
        await writeFile(policy.file+'.new',bytes,{mode:0o600})
        if(!gone){await rename(policy.file+'.new',policy.file);owned=true}
      }else if(owned&&existsSync(policy.file)){unlinkSync(policy.file);owned=false}
    }catch(error){trouble(error)}
    writing=false
    if(again){again=false;save()}
  }
  // The service is being stopped. No other turn follows this one.
  function saveNow(){
    if(!policy.file)return
    try{
      const bytes=snapshot()
      if(!bytes)return
      writeFileSync(policy.file+'.end',bytes,{mode:0o600})
      renameSync(policy.file+'.end',policy.file)
    }catch(error){trouble(error)}
  }
  // Another gateway goes on with these flights. It finds the places in the file when their pages knock there, so nothing is
  // held or written here from now on, and whoever still knocks here is sent to knock again.
  function handOver(){
    saveNow()
    gone=true
    owned=false
    kept.clear()
    for(const a of away)forget(a)
    for(const c of pilots){codes.delete(active.get(c));active.delete(c)}
  }
  // The places of the gateways that ran before, or run beside this one, as they are now.
  function takeOver(){
    for(const file of policy.beside){
      try{
        const at=lstatSync(file).mtimeMs
        if(at===readAt.get(file))continue
        readAt.set(file,at)
      }catch{continue}
      const found=restore(file)
      gone=false
      policy.found?.(found,file)
    }
  }
  // A file of another world stays untouched until this process has a place
  // of its own to write: the version it belongs to may be started again.
  let owned=false
  function restore(file=policy.file){
    if(!file||!existsSync(file))return []
    const found=[]
    try{
      const s=lstatSync(file)
      if(!s.isFile()||s.size>size||(process.getuid&&(s.uid!==process.getuid()||s.mode&0o077)))throw Error('file refused')
      const w=policy.world(),data=deserialize(readFileSync(file)),at=Date.now()
      if(data.schema!==1||data.clock!==w.clock||data.features!==w.features||!Array.isArray(data.seats)||
         !rebind(data,w.catalog))throw Error('another world')
      const ids=new Set()
      for(const {p,origin,proof,left,until} of data.seats){
        if(!sound(p)||ids.has(p.id)||typeof origin!=='string'||!origin.startsWith('https://')||!/^[0-9a-f]{64}$/.test(proof)||
           !Number.isSafeInteger(left)||left>at||!(until>at)||until>left+keep)continue
        ids.add(p.id)
        if(kept.get(proof)?.left>=left)continue
        restoreZoom(p)
        put(proof,{p,origin,left,until})
        found.push(p)
      }
      if(file===policy.file)owned=true
      console.log('Places kept across the restart:',found.length)
    }catch(error){console.warn('Kept places not taken over:',error.message)}
    return found
  }
  function issue(c){
    if(c.departing||c.socket.readyState!==1||active.has(c)||!c.origin?.startsWith('https://'))return
    gone=false
    const key=randomBytes(32).toString('base64url')
    active.set(c,key)
    codes.set(key,c)
    // A page loaded before this version knows only the first two fields.
    c.socket.send(JSON.stringify({recovery:{key,grace,...(policy.file?{keep}:{})}}))
    save()
  }
  function forget(a){
    if(a.key){codes.delete(a.key);a.key=undefined}
  }
  function sweep(){
    if(!away.size)return
    const at=now()
    for(const a of away){
      if(a.key&&at<a.until)continue
      if(a.key){
        if(policy.file)put(digest(a.key),{p:a.p,origin:a.origin,left:a.left,until:a.left+keep,body:a})
        forget(a)
      }
      // Let a departed traveller finish the part of a trip anyone can see.
      // Delay retirement through quick glances and momentary sector changes.
      if(pilots.size){
        let watched=false
        for(const c of pilots)if(!c.pause&&potentiallySeen(c.p,a.p)){watched=true;break}
        if(watched){a.lastSeen=at;continue}
        if(at-a.lastSeen<1800)continue
      }
      away.delete(a)
    }
  }
  // A validated reconnect can reach us before the previous primary has
  // noticed a broken downlink. The old primary remains the only input
  // source throughout the check. No candidate can install a new pilot.
  const checks=new Map(), cooldown=new WeakMap()
  function checkReturn(c,socket,claim,retry){
    const from=c.socket
    if(!policy.check?.()||policy.blocked?.()||checks.has(c)||!pilots.has(c)||
       c.departing||from?.readyState!==1||typeof from.ping!=='function'||
       typeof socket.ping!=='function'||now()<(cooldown.get(c)||0))return retry()

    // Allow several measured round trips on slower paths. Timers are
    // chained so one late turn cannot compress the three observations.
    const spacing=Math.max(600,Math.min(1400,Math.ceil(1.35*(c.ackDelay||0))))
    const challenges=new Set()
    let timer,round=0,replies=0,latest,last=-Infinity
    function remove(){
      if(checks.get(c)!==handle)return false
      checks.delete(c)
      clearTimeout(timer)
      from.off('message',active)
      from.off('pong',active)
      socket.off('pong',echo)
      socket.off('close',remove)
      socket.off('message',active)
      return true
    }
    function active(){
      if(remove())retry()
    }
    function echo(bytes){
      if(bytes.length===12&&challenges.delete(bytes.toString('hex'))){
        replies++
        last=now()
      }
    }
    function open(){
      return checks.get(c)===handle&&pilots.has(c)&&!c.departing&&from.readyState===1&&
        socket.readyState===1&&policy.check?.()&&!policy.blocked?.()
    }
    function expire(){
      if(!open()||replies<2||challenges.has(latest)||now()-last>1.5*spacing)return active()
      // Only a proved, still-live return path can shorten the heartbeat
      // timeout. Transfer remains contingent on leave() running first.
      timer=setTimeout(active,1000)
      try{from.terminate()}catch{active()}
    }
    function poll(){
      if(!open())return active()
      if(round++===3){
        // Yield at least one poll turn for a delayed pong or ordinary
        // control packet arriving at the edge of the deadline.
        timer=setTimeout(expire,40)
        return
      }
      const nonce=randomBytes(12)
      latest=nonce.toString('hex')
      challenges.add(latest)
      timer=setTimeout(poll,spacing)
      try{from.ping();socket.ping(nonce)}catch{active()}
    }
    const handle={
      cancel:active,
      closed(){if(remove())claim()},
      // A responding return can shorten an expired button hold. Admission
      // still needs all three rounds and the actual old transport close.
      responsive:()=>open()&&replies>0&&!challenges.has(latest)&&now()-last<=1.5*spacing
    }
    checks.set(c,handle)
    cooldown.set(c,now()+350)
    from.once('message',active)
    from.once('pong',active)
    socket.on('pong',echo)
    socket.once('close',remove)
    socket.once('message',active)
    poll()
  }
  function leave(c,transferred=false){
    const key=active.get(c)
    active.delete(c)
    if(key)codes.delete(key)
    if(transferred){checks.get(c)?.cancel();return}
    const allow=key&&!c.departing
    if(!allow&&!pilots.size){checks.get(c)?.cancel();sweep();return}
    const at=now()
    const actor={p:c.p,pause:true,lastSeen:at}
    if(allow){
      actor.origin=c.origin
      actor.until=at+grace
      actor.left=Date.now()
      actor.key=key
      codes.set(key,actor)
    }
    away.add(actor)
    sweep()
    checks.get(c)?.closed()
    save()
  }
  function attach(socket,origin){
    const timeout=setTimeout(()=>socket.terminate(),3000).unref()
    socket.once('close',()=>clearTimeout(timeout))
    socket.once('error',()=>socket.terminate())
    socket.once('message',(data,binary)=>{
      clearTimeout(timeout)
      const deny=()=>socket.close(1008,'Flight unavailable')
      if(binary||data.length>256||!origin?.startsWith('https://'))return deny()
      let msg
      try{msg=JSON.parse(data)}catch{return deny()}
      const key=msg?.return
      if(typeof key!=='string'||key.length!==43||typeof msg.pause!=='boolean')return deny()
      const retry=()=>{if(socket.readyState===1)socket.close(1013,'Returning')}
      function claim(){
        sweep()
        const a=codes.get(key)
        if(!a){
          if(policy.beside)takeOver()
          expireKept()
          const proof=digest(key),s=kept.get(proof)
          if(gone)return retry()
          if(!s||s.origin!==origin)return deny()
          if(socket.readyState!==1)return
          // Its body may still be in the world, in somebody's view.
          const body=away.has(s.body)
          if(policy.blocked?.()||!body&&pilots.size+away.size>=limit)return retry()
          away.delete(s.body)
          kept.delete(proof)
          const was=rode(s.p),age=Date.now()-s.left
          settle(s.p,age)
          const others=[...pilots,...away].map(c=>c.p)
          while(others.some(q=>q.slot===s.p.slot))s.p.slot++
          if(others.some(q=>q.id===s.p.id))s.p.id=1+Math.max(...others.map(q=>q.id),...[...kept.values()].map(k=>k.p.id))
          if(was)console.log('A place on a ship:',reboard(s.p,was,worldSecond(now()*.001),age,others))
          return seat(s.p,body)
        }
        if(a.origin!==origin)return deny()
        if(socket.readyState!==1)return
        if(policy.blocked?.())return retry()
        if(!away.has(a))return checkReturn(a,socket,claim,retry)
        away.delete(a)
        seat(a.p,true)
      }
      function seat(p,present){
        const c=join(socket,origin,p,msg.pause,present)
        // Keep the handle across this round trip. A second drop before the
        // reply must not strand the player between two keys.
        active.set(c,key)
        codes.set(key,c)
        socket.send(JSON.stringify({recovery:{back:true,...(policy.file?{keep}:{})}}))
        save()
      }
      claim()
    })
  }
  return {issue,attach,leave,sweep,save,saveNow,restore,handOver,
    // Numbers of saved ships are not given to newcomers.
    get top(){let n=0;for(const s of kept.values())n=Math.max(n,s.p.id);return n},
    get kept(){return kept.size},
    members(extra=[]){return [...pilots,...away,...extra]},
    admits(waiting=0){sweep();return pilots.size+away.size+waiting<limit},
    get checking(){return checks.size},
    returning(c){return checks.get(c)?.responsive()===true},
    get reserved(){return away.size}}
}
