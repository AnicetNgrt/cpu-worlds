// The same two published knots and guarded Hermite curve as citizens.hpp.
// Track a bounded sample of guideways. No per-pilot reads or city reconstruction.
import {readFile} from 'node:fs/promises'
import {crc32} from 'node:zlib'
import {pin,cityCode} from './meshwire.mjs'

import {discover} from './wayfinder.mjs'
import {retired} from './retirement.mjs'
const retiredRail=c=>!!(retired&(64|(c===9?32:16)))

const routes=[[8,'skyrail'],[9,'lunarrail']]
const maps=new Map()
export function visit(c,view,slot=0){
    if(retired&(c===9?32:16))return null
    return maps.get(c)?.guide.visit(view,slot)??null
}
const car=c=>routes.find(a=>a[0]===c)
const channel=key=>routes.find(a=>a[1]===key)?.[0]
export const riding=key=>channel(key)!==undefined&&!retiredRail(channel(key))
const history=new Map(), pending=new Map()
const clip=(x,l=0,h=1)=>Math.min(h,Math.max(x,l))
const nearby=(a,b)=>a.map((v,i)=>v-b[i])

export function knot(c,b,seq,at,session=0){
    if(!car(c)||!Number.isFinite(at)||b.length<96||b.readUInt32LE(0)!==0x31564f4d||
       b.readUInt32LE(4)!==1||b.readUInt32LE(12)!==cityCode(c)||b.readUInt32LE(8)!==seq||
       b.readUInt32LE(20)*28+96!==b.length)throw Error('Missing transit sample')
    let survey=maps.get(c)
    // Socket generations are not new routes. A train selected afresh
    // from a moving fleet can be several kilometres from a saved rider.
    const seed=b.readUInt32LE(80),network=b.readUInt32LE(84)
    if(!survey||survey.network!==network||survey.seed!==seed){
        survey={guide:discover(b),seed,network}
        maps.set(c,survey)
    }
    const [main,...others]=survey.guide.services
    const lead=read(b,main,seq,at)
    if(!lead)throw Error('Guideway unavailable')
    if(others.length)lead.services=others.map(q=>read(b,q,seq,at)).filter(Boolean)
    // Keep only the contiguous tram class for free flight contact.
    // Release the much larger pedestrian and road census immediately.
    const begin=lower(b,96,0x40000000),end=lower(b,96,0x50000000)
    if(begin<end)lead.trams=Buffer.from(b.subarray(begin,end))
    return lead
}
function lower(b,start,key){
    let i=0,j=(b.length-start)/28
    while(i<j){
        const m=(i+j)>>>1
        if(b.readUInt32LE(start+28*m)<key)i=m+1
        else j=m
    }
    return start+28*i
}
function read(b,{key,axis,deck},seq,at){
    const p=lower(b,96,key)
    if(p===b.length||b.readUInt32LE(p)!==key)return
    const ang=Math.PI/32768
    const yaw=b.readInt16LE(p+16)*ang,pitch=b.readInt16LE(p+18)*ang
    const speed=b.readUInt16LE(p+20)/256
    const pos=[4,8,12].map(i=>b.readInt32LE(i+p)/8192)
    const v=[Math.sin(yaw)*Math.cos(pitch),Math.sin(pitch),Math.cos(yaw)*Math.cos(pitch)].map(x=>speed*x)
    // The slot frame is fixed to the line, even when the signed
    // direction in a new motion record points at the other terminal.
    const facing=axis[0]*Math.sin(yaw)+axis[1]*Math.cos(yaw)
    let opposite
    if(p+56<=b.length&&b.readUInt32LE(p+28)===key+1){
        const dx=b.readInt32LE(p+32)/8192-pos[0],dz=b.readInt32LE(p+40)/8192-pos[2]
        opposite=dx*Math.sin(yaw)+dz*Math.cos(yaw)
    }
    return {pos,v,at,seq,key,axis,grade:pitch*(facing<0?-1:1),deck,opposite,speed,
            gate:clip(b.readUInt16LE(p+22)/1024)}
}
function service(k,id){
    if(!k||id==null||k.key===id)return k
    return k.services?.find(car=>car.key===id)
}
// An observation is a commitment to one physical shuttle. Rank a
// finite set of surveyed services by ETA before leaving the current
// position. Never switch a passenger to a more convenient vehicle.
// The signed separation of each symmetric pair distinguishes the two
// halves of the run. Invert the jerk and constant acceleration phases
// in metro::Motion. Only the live door signal can admit a passenger.
export function nextService(key,time,from,slot=0,count=1,platform=false){
    if(retiredRail(channel(key)))return
    const list=history.get(channel(key))
    if(!list?.length)return
    const j=list.findIndex(k=>k.at>=time)
    const i=j<0?list.length-1:j
    const now=list[i]
    if(!now.services?.length)return now.key
    let winner=now.key,best=Infinity
    for(const k of [now,...now.services]){
        if(!Number.isFinite(k.opposite))continue
        const before=service(list[i-1],k.key)
        const {length}=k.deck
        const range=Math.hypot(...nearby(k.pos,from))
        const arrival=Math.max(3.55,.61+.345*Math.log1p(range/3))+(platform?.44:0)
        const group=Math.floor((count-1)*.5)*.8
        const latest=(length>20?9.6:6.6)-group
        const v=k.speed,a=1.18,h=a/.92
        const until=v<.5*h*a?Math.sqrt(2*v/.92):v/a+h*.5
        const left=k.at-time
        let next
        if(k.observed&&before?.gate<=k.gate&&time+arrival-k.opened<latest)next=k.opened-time
        else if(k.gate>0&&k.gate<.985&&before?.gate<k.gate)next=left+1.2
        else if(v>0&&k.opposite<=0)next=left+until+1.2
        else if(v===0&&k.gate===0&&before?.speed>0)next=left+1.2
        // An unobserved opening can be in its last few frames. A
        // pedestrian waiting at a fixed gate would miss the whole run.
        // Prefer a complete exchange with a known arrival.
        else if(k.gate>.985&&!k.observed&&before?.gate===k.gate)next=arrival+(platform?34:8)
        else{
            const ran=v<.5*h*a?v*until/3:v*v/(2*a)+a*h*h/24
            const run=Math.abs(k.opposite)+2*ran
            const top=Math.min(19.5,.5*a*(Math.sqrt(h*h+4*run/a)-h))
            const duration=run/Math.max(.5,top)+top/a+h
            next=left+Math.max(until,duration-until)+1.2
        }
        const row=Math.ceil(slot/2)*Math.min(.858,(.5*length-1.92)/8)
        const walk=Math.abs(.5*length-2.816-row)/1.57
        // Prefer a complete exchange. A door already open on departure
        // can be closing by the time the last traveller reaches it.
        const late=Math.max(0,arrival-next)
        const exchange=1.28+1.92*walk+group
        const hurry=Math.max(0,late+exchange-(length>20?7.3:4.3))
        const cost=Math.max(arrival,next)+.86*walk+.47*late+1.4*hurry+.26*Math.log1p(range/550)
        if(cost<best){best=cost;winner=k.key}
    }
    return winner
}
export function sample(a,b,time){
    if(!b)return null
    if(!a||time>=b.at)return b.pos
    const dt=b.at-a.at
    if(time<=a.at||!(dt>0))return a.pos
    const w=clip((time-a.at)/dt),u=1-w,delta=nearby(b.pos,a.pos)
    return delta.map((d,i)=>{
        if(Math.abs(d)<.00015)return a.pos[i]+w*d
        const l=clip(a.v[i]*dt/d,0,2.1),r=clip(b.v[i]*dt/d,0,2.1)
        return a.pos[i]+d*w*(w*(3-2*w)+u*(u*l-w*r))
    })
}
// Bracket one authoritative instant. The camera and the external
// collision sweep use identical knots, including publication stalls.
export function bracket(c,time){
    const list=history.get(c)
    if(!list?.length)return
    const j=list.findIndex(k=>k.at>=time)
    const i=j<0?list.length-1:j
    return [list[i-1]??list[i],list[i]]
}

// Only the lead renderer's already committed copy can be used. The shared
// gateway never blocks a pilot or a simulation step awaiting file I/O.
export function insert(c,at,k,session){
    if(!car(c)||!k||k.at!==at||!Number.isFinite(at))throw Error('Missing transit knot')
    const list=history.get(c)||[]
    if(list.length&&list.at(-1).at>=at)return false
    if(list.at(-1)?.session!==session)list.length=0
    // Keep the opening time after its first two knots leave history.
    // A boarding stride starts on the far side of the door. Reserve
    // enough time to clear the moving leaf before starting that stride.
    const prior=list.at(-1)
    function stamp(q){
        const prev=service(prior,q.key)
        const open=q.gate>.985
        const opened=open?prev?.opened??at:null
        const observed=open&&(prev?.observed||prev?.gate<=.985)
        return {...q,session,opened,observed}
    }
    const record=stamp(k)
    if(k.services)record.services=k.services.filter(q=>q.at===at).map(stamp)
    list.push(record)
    if(list.length>6)list.shift()
    history.set(c,list)
    return true
}
let errors=0
async function loadKnot(info){
    const b=await readFile(pin(info))
    if(b.length!==info.n||crc32(b)!==info.crc)throw Error('Transit checksum')
    return b
}
export function receive(info,at,before){
    const c=info.c
    if(!car(c)||pending.get(c)===info)return
    pending.set(c,info)
    const prior=before?.parts?.[0],last=history.get(c)?.at(-1)
    const held=prior&&last?.session===prior.session&&last.seq===prior.seq
    return Promise.all([loadKnot(info),prior&&!held?loadKnot(prior):null]).then(([b,raw])=>{
        if(pending.get(c)!==info)return
        const rebase=q=>({...q,at:before.at})
        const anchor=raw?knot(c,raw,prior.seq,before.at,prior.session):held?
            {...rebase(last),services:last.services?.map(rebase)}:null
        const k=knot(c,b,info.seq,at,info.session)
        // A rejoining renderer receives the two current files. Mirror
        // both timestamps atomically before a passenger can observe them.
        if(anchor&&(!held||last.at!==before.at)){
            history.set(c,[])
            insert(c,before.at,anchor,prior.session)
        }
        insert(c,at,k,info.session)
    }).catch(e=>{
        if(pending.get(c)===info)pending.delete(c)
        if(++errors<=3)console.warn('Unable to follow transit',e.code??e.message)
    })
}
export function camera(key,time,slot,attached=false,id){
    if(retiredRail(channel(key)))return null
    const c=channel(key),list=history.get(c)
    // A renderer holds its last committed car when publication pauses.
    // Keep an existing passenger on that floor for precisely as long.
    if(!list?.length||(!attached&&list.at(-1).at+2<time))return null
    const j=list.findIndex(k=>k.at>=time)
    const i=j<0?list.length-1:j
    const b=service(list[i],id)
    if(!b)return null
    const a=service(list[i-1],id)??b
    const p=sample(a,b,time)
    // The reversible drive changes heading at a stop. The optical frame
    // stays fixed to the guideway so the camera never spins on reversal.
    const [x,z]=b.axis
    // Inside the clear centre aisle, 1.397 m above the floor slab.
    // Keep a standing passenger clear of the two occupied bench rows.
    // Use the same Axes::roll as the rendered carriage. The passenger
    // height is normal to the tilted floor, including at the far doors.
    const grade=b.grade??0, g=Math.sin(grade), h=Math.cos(grade)
    const point=(along,above,across)=>{
        const advance=h*along-g*above
        return [p[0]+x*advance-z*across,p[1]+g*along+h*above,p[2]+z*advance+x*across]
    }
    const row=slot?Math.ceil(slot/2)*(slot%2?1:-1):0
    // Use the full clear length on longer rolling stock. Keep the end
    // pair away from the driving console and the steps at the portal.
    const deck=b.deck??{length:10.8,side:-1}
    const u=row*Math.min(.858,(.5*deck.length-1.92)/8)
    const side=slot%2?1:-1
    const fraction=b.at>a.at?clip((time-a.at)/(b.at-a.at)):1
    const gate=(a.gate??0)+((b.gate??0)-(a.gate??0))*fraction
    const ready=gate>.985&&a.gate<=b.gate&&time<=b.at+.55
    const entry=ready&&time-b.opened<(deck.length>20?9.6:6.6)
    return [point(u,1.811,0),point(u+2.8,1.56,side*1.52),[-g*x,h,-g*z],
            {u,v:0,dx:[x*h,g,z*h],dz:[-z,0,x],...deck,ready,entry,gate,tag:b.key}]
}
