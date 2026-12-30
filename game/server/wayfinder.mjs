// Ask the co-located renderer for wet approaches once at startup. This
// path uses its exact hulls and cross-sections, including the curvature
// correction and current generator seed. The gateway holds just the list.
import {execFile} from 'node:child_process'
import {existsSync} from 'node:fs'
import {isMainThread} from 'node:worker_threads'
let banks=[]
export function loadBanks(rows){
    const solved=rows.trim().split(/\r?\n/).map(s=>s.trim().split(/\s+/).map(Number))
    if(!solved.length||solved.some(a=>a.length!==7||a.some(v=>!Number.isFinite(v))||a[6]<=0))
        throw Error('Invalid shoreline')
    banks=solved.map(a=>({eye:a.slice(0,3),aim:a.slice(3,6),score:a[6]}))
}
if(isMainThread&&process.env.PERI_FABRIC==='1'&&existsSync('./worker')){
    execFile('./worker',['--harbor-survey'],{timeout:18000,maxBuffer:4<<20},(err,data)=>{
        try{
            if(err)throw err
            loadBanks(data)
        }catch{console.warn('Harbor survey unavailable. Using viaduct outlook.')}
    })
}
function waterfront(car,scale,assigned){
    const [x,,z]=car.origin
    let best=-Infinity,winner=null
    for(const entry of banks){
        if(assigned.has(entry))continue
        const dx=entry.eye[0]-x,dz=entry.eye[2]-z
        const score=entry.score/(1+(dx*dx+dz*dz)/(scale*scale))
        if(score>best){best=score;winner=entry}
    }
    if(!winner)return null
    assigned.add(winner)
    return [winner.eye,winner.aim]
}
// A guide is surveyed once on the committed transit field of each city.
// All positions below use the same metre frame as sim/transfer.hpp. Scores
// are length ratios or counts. No actor, link number or site is a waypoint.
const {hypot,sin,cos,min,max,sqrt}=Math
const slots=16
// Resolve the vehicle envelope from two simultaneous, opposing cars.
// The line is symmetrical, so their separation plus twice the distance
// needed to reach this speed is the minimum end-to-end running length.
// In the last jerk ramp the extra travel is at most v * h / 2 per car.
// Select only a crossing with a unique envelope for the passenger view.
export function carriage(b,p,conservative=false){
    const [dx,dy,dz]=[4,8,12].map(j=>(b.readInt32LE(p+28+j)-b.readInt32LE(p+j))/8192)
    const v=b.readUInt16LE(p+20)/256,a=1.18,h=a/.92
    const ran=v<.5*h*a?v*sqrt(2*v/.92)/3:v*v/(2*a)+a*h*h/24
    const d=sqrt(max(0,dx*dx+dy*dy+dz*dz-3.04**2))+2*ran
    const high=d+v*h+.15
    // The survey uses horizontal spans at 170 and 370 m. The two
    // stopping margins total 16.4 m plus the car length.
    const length=d>339?21.6:d>144&&high<331?15.6:high<137?10.8:conservative?(high<331?15.6:21.6):0
    if(!length)return null
    const yaw=b.readInt16LE(p+16)*Math.PI/32768
    return {length,side:dz*sin(yaw)-dx*cos(yaw)>0?-1:1}
}
function actor(b,p){
    const tag=b.readUInt32LE(p),angle=b.readInt16LE(p+16)*(Math.PI/32768)
    return {tag,lane:b.readUInt16LE(p+24),origin:[4,8,12].map(i=>b.readInt32LE(p+i)/8192),
        axis:[sin(angle),cos(angle)],action:b[p+26],load:b[p+27]/255}
}
function move({origin:[x,y,z],axis:[a,c]},forward,high,right){
    return [x+a*forward-c*right,y+high,z+c*forward+a*right]
}
const stand=(v,d,h,w,t)=>[move(v,d,h,w),move(v,0,t,0)]
function choose(bank,score,b,p,byRoad=true){
    if(bank.length===slots&&score<=bank[slots-1].score)return
    const lane=b.readUInt16LE(p+24)
    if(byRoad){
        const at=bank.findIndex(row=>row.lane===lane)
        if(at>=0){
            if(bank[at].score>=score)return
            bank.splice(at,1)
        }
    }
    let i=bank.length
    while(i&&score>bank[i-1].score)i--
    bank.splice(i,0,{score,lane,p})
    if(bank.length>slots)bank.pop()
}
export function discover(b){
    const foot=[],avenue=[],stops=[],rails=[]
    // Each bus in the census belongs to one built street. This second
    // moment is insensitive to the number of people rendering that day.
    const count=new Uint32Array(65536)
    let streets=0,moment=0
    for(let p=96;p<b.length;p+=28){
        const kind=b[p+3]>>>4
        if(kind===0)count[b.readUInt16LE(p+24)]++
        if(kind!==3)continue
        const x=b.readInt32LE(p+4)/8192,z=b.readInt32LE(p+12)/8192
        moment+=x*x+z*z;streets++
    }
    const scale=streets?sqrt(moment/streets):0
    const core=max(1,.08*scale)
    for(let p=96;p<b.length;p+=28){
        const kind=b[p+3]>>>4
        if(kind!==0&&kind!==3&&kind!==4)continue
        const x=b.readInt32LE(p+4)/8192,z=b.readInt32LE(p+12)/8192
        const r2=x*x+z*z,central=1/(1+r2/(core*core))
        const flow=min(1,count[b.readUInt16LE(p+24)]/40)
        if(kind===0){
            // A moving foot passenger identifies a walkable strip.
            choose(foot,central*(.35+flow),b,p)
        }else if(kind===3){
            const speed=b.readUInt16LE(p+20)/256
            choose(avenue,central*(.64+min(1,speed/9)),b,p)
        }else{
            const load=b[p+27]/255,boarding=b[p+26]===3
            choose(stops,central*(.08+flow+load)*(boarding?3:.17),b,p)
            // Consecutive odd/even car IDs are the two directions of one
            // line. Prefer an actual long open crossing through a busy core.
            if(!(b[p]&1)||p+56>b.length||b.readUInt32LE(p)+1!==b.readUInt32LE(p+28)
               ||b.readUInt16LE(p+24)!==b.readUInt16LE(p+52))continue
            const dx=b.readInt32LE(p+32)/8192-x,dz=b.readInt32LE(p+40)/8192-z
            const run=hypot(dx,dz)
            if(!carriage(b,p))continue
            choose(rails,run*(.18+.82*central)*(.64+.36*flow+.21*load),b,p)
        }
    }
    if(!rails.length)throw Error('Missing guideway pair')
    const decode=bank=>bank.map(u=>actor(b,u.p))
    const cars=decode(rails),train=cars[0],walk=decode(foot),street=decode(avenue),station=decode(stops)
    const deck=carriage(b,rails[0].p)
    const at=(a,k)=>a[k%a.length]??train
    let loaded=null,piers=[]
    const visit=(view,slot)=>{
        if(view==='promenade')return stand(at(walk,slot),-4.6,1.73,.35,1.18)
        if(view==='avenue')return stand(at(street,slot),-18,4.35,-1.7,1.8)
        if(view==='station')return stand(at(station,slot),10.5,2.52,5.63,1.78)
        const car=at(cars,slot),[x,h,z]=car.origin
        const radius=max(1,hypot(x,z)),alt=max(1,scale*.034)
        const hub=[0,Math.abs(h)*1.25,0]
        if(view==='skyline'){
            const q=alt*1.6/radius
            return [[x*q,alt+h,z*q],hub]
        }
        if(view==='exchange')return [move(car,-alt*.15,alt*.21,-alt*.27),hub]
        if(view==='viaduct')return [move(car,-96,37,-12),move(car,123,27,0)]
        if(view==='waterline'){
            if(loaded!==banks){
                const assigned=new Set()
                piers=cars.map(v=>waterfront(v,core*.33,assigned))
                loaded=banks
            }
            return piers[slot%cars.length]??stand(car,-20,12,-5,2.4)
        }
        if(view==='panorama')return [move(car,-alt*1.23,alt*.52,alt*.28),hub]
        throw Error('Unknown visit')
    }
    // Keep distinct physical services. Select once when a new trip
    // starts and retain that exact actor throughout the journey.
    const services=cars.map(({tag:key,axis},i)=>({key,axis,deck:carriage(b,rails[i].p)}))
    return {key:train.tag,axis:train.axis,scale,visit,deck,services}
}
