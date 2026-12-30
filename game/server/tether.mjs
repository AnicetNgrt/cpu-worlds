// Gateway mirror of the immutable lifting-line snapshot used by renderers.
// The two anchors are in the common Pelagos/Cinder rotating chart. Public
// flight coordinates are Mm. The cable, deck plans and all survey data are m.
import {readFile} from 'node:fs/promises'
import {crc32} from 'node:zlib'
import {pin} from './meshwire.mjs'
import * as rail from './rail.mjs'
export {active as trunk} from './trunk-contact.mjs'
import {retired as removal} from './retirement.mjs'
export const lineOnly=!!(removal&64)
export {riding} from './rail.mjs'
import {forward,inverse} from './ephemeris.mjs'
export const enabled=true
const {cos,PI,max,min}=Math
export const span=21377558.32643195-10007790.-1427683.174
export const x=[-.7071067811865476,0,-.7071067811865476]
export const up=[.5613363236699855,.6081143506424843,-.5613363236699855]
export const z=[.4300017810761546,-.793849441986747,-.4300017810761546]
const axis=[x,up,z]
const shift=(a,b,w)=>[a[0]+b[0]*w,a[1]+b[1]*w,a[2]+b[2]*w]
const sub=(a,b)=>shift(a,b,-1)
const homes=shift([-17e6,-10e6,36e6],up,10007790.)
export const toGlobal=p=>shift([0,0,0],shift(homes,forward(axis,p),1),1e-6)
export const toLocal=p=>inverse(axis,sub(p.map(u=>u*1e6),homes))
const poses={
    estuary:[0,'Aster from above','skyline'],
    gantry:[0,'Tidal exchange','exchange'],
    flyover:[0,'Harbor boulevard','viaduct'],
    quaywall:[0,'Waterline','waterline'],
    skyrail:[0,'Aster shuttle',null,null],
    skywalk:[0,'Aster promenade','promenade'],
    avenue:[0,'Aster seafront','avenue'],
    platform:[0,'Aster departure gate','station'],
    lunarrail:[2,'Caldera shuttle',null,null],
    ashwalk:[2,'Caldera pedestrian bridge','promenade'],
    avenue2:[2,'Caldera Arc','avenue'],
    lunarport:[2,'Caldera departure gate','station'],
    summit:[2,'Caldera from above','skyline'],
    caldera:[2,'Lunar exchange','exchange'],
    liftyard:[2,'Lunar parade','panorama'],
    highwire:[0,'Service platform',[59,7,-73],[0,0,0]],
    climber:[0,'Observation car',null,null]
}
// Retiring a city disables its own trips. The guide rails themselves
// still carry the line, but no service or boarding gate is advertised.
const transit=new Set(['skyrail','lunarrail','platform','lunarport','gantry','caldera'])
export function retired(key){
    if(typeof key!=='string'||!Object.hasOwn(poses,key))return false
    if(key==='highwire'||key==='climber')return lineOnly
    return !!(removal&(poses[key][0]===2?32:16))||(lineOnly&&transit.has(key))
}
export const sites=Object.entries(poses).filter(([id])=>!retired(id)).map(([id,[body,name]])=>({id,body,name}))
export function request(key){
    if(!enabled||typeof key!=='string'||!Object.hasOwn(poses,key)||retired(key))return null
    return {dest:poses[key][0],low:true,terminal:key}
}
const position=Array.from({length:257},(_,i)=>span*(.23*i/256+.385*(1-cos(PI*i/256))))
let pending=null,readCount=0
const records=[]
export function insert(when,serial,b,session=0){
    if(b.length!==8288||b.readUInt32LE(0)!==0x3154464c||b.readUInt32LE(4)!==serial||!Number.isFinite(when))
       throw Error('Invalid cable state')
    const stamp=b.readDoubleLE(16)
    if(!Number.isFinite(stamp)||stamp<0)throw Error('Invalid cable clock')
    if(records.length&&when<=records.at(-1).when)return false
    records.push({when,b,stamp,serial,session})
    if(records.length>6)records.shift()
    return true
}
// Never hold up a camera for the gateway's local file read. This sample
// is published ahead of its use, like the identical record on each CPU.
async function loadLine(info){
    const b=await readFile(pin(info))
    if(b.length!==info.n||crc32(b)!==info.crc||b.length!==8288||b.readUInt32LE(0)!==0x3154464c||
       b.readUInt32LE(4)!==info.seq||b.readDoubleLE(16)!==(info.seq-1)*40)
        throw Error('Invalid cable checksum')
    return b
}
export function receive(info,when,before){
    if(!enabled||info.c!==5||pending===info)return
    pending=info
    const prior=before?.parts?.[0],last=records.at(-1)
    const held=prior&&last?.session===prior.session&&last.serial===prior.seq
    return Promise.all([loadLine(info),prior&&!held?loadLine(prior):null]).then(([b,raw])=>{
        if(pending!==info)return
        if(prior&&(!held||last.when!==before.at)){
            records.length=0
            insert(before.at,prior.seq,raw??last.b,prior.session)
        }
        insert(when,info.seq,b,info.session)
    }).catch(e=>{
        if(pending===info)pending=null
        if(++readCount<=3)console.warn('Cabin clock unavailable',e.code??e.message)
    })
}
export function line(when){
    if(!records.length)return null
    let j=0
    while(j+1<records.length&&records[j].when<when)j++
    const b=records[j],a=when>=b.when?b:records[max(0,j-1)]
    const u=a===b?0:(when-a.when)/(b.when-a.when)
    const h=b.stamp-a.stamp,t=u*u*(3-2*u),l=h*u*(1-u)*(1-u),r=h*u*u*(u-1)
    function value(k,d){
        const o=64+k*32+d*4
        const m=a.b.readFloatLE(o)
        return m+t*(b.b.readFloatLE(o)-m)+l*a.b.readFloatLE(o+12)+r*b.b.readFloatLE(o+12)
    }
    const y=k=>position[k]+value(k,1)
    const point=k=>[value(k,0),y(k),value(k,2)]
    function segment(s){
        let lo=0,hi=256
        while(hi-lo>1){
            const i=(hi+lo)>>1
            if(y(i)<s)lo=i
            else hi=i
        }
        return hi
    }
    function on(s){
        const hi=segment(s),p=point(hi-1),delta=sub(point(hi),p)
        return shift(p,delta,(s-p[1])/delta[1])
    }
    function section(s){
        const i=segment(s),offset=64+32*i+24
        const area=a.b.readFloatLE(offset)*(1-u)+b.b.readFloatLE(offset)*u
        return {air:y(i)<218000||y(i-1)>span-48000,taper:Math.sqrt(max(0,area)/(8*PI))}
    }
    // The line is affine between adjacent guide knots. Include both
    // exterior knots to bound the displacement over a long flight step.
    function bounds(low,high,box){
        const first=segment(low)-1,last=segment(high)
        for(let i=first;i<=last;i++){
            const x=value(i,0),z=value(i,2)
            box[0]=min(box[0],x);box[1]=max(box[1],x)
            box[2]=min(box[2],z);box[3]=max(box[3],z)
        }
    }
    return {time:a.stamp+h*u,on,point,section,bounds}
}
// Match the native schedule through the end bearing and transfer
// plate. Join the original cruise with the same velocity and acceleration.
const release=8,join=28.75,interval=join-release,rate=PI/6800
const distance=span*.5*(1-cos(rate*join))-55
const velocity=span*.5*rate*Math.sin(rate*join)*interval
const acceleration=span*.5*rate*rate*cos(rate*join)*interval*interval
const cubic=10*distance-4*velocity+.5*acceleration
const quartic=-15*distance+7*velocity-acceleration
const quintic=6*distance-3*velocity+.5*acceleration
export function carriage(id,t){
    const phase=(t+14080*id/12)%14080
    const down=phase>=7040
    const d=min(6800,phase-(down?7040:0))
    const approach=min(d,6800-d)
    if(approach<join){
        const h=max(0,(approach-release)/interval)
        const height=55+h*h*h*(cubic+h*(quartic+h*quintic))
        return down!==(d>3400)?span-height:height
    }
    return span*.5-(down?-1:1)*span*.5*cos(PI*d/6800)
}
// An end bogie translates on two crossbeams during the stop. Rollers
// engage the return guideway before acceleration resumes. Keep the
// vehicle facing the same way, including at the change of direction.
export function track(id,t){
    const phase=(t+14080*id/12)%14080
    const u=max(0,min(1,(phase%7040-6860)/120))
    return (phase<7040?9.4:-9.4)*(1-2*u*u*u*(10+u*(6*u-15)))
}
// A pair of short airlock releases straddles the lateral change of
// guideway. At either extreme the end bearing clips against its berth
// for another eight SI seconds on both sides of the nominal stop.
export function lock(id,t){
    const phase=(t+14080*id/12+7040-6792)%7040
    const leg=phase<188?phase:phase-188
    const u=max(0,min(1,min(leg-4,64-leg)/8))
    return {gate:u*u*(3-2*u),ready:leg>=12&&leg<=20,
            arrival:(leg<=20?max(0,12-leg):phase<188?200-phase:7052-phase)/40}
}
export function guide(key,slot,time,stay){
    if(retired(key))return null
    let [body,,pos,fix]=poses[key]
    if(typeof pos==='string'){
        const view=stay.visit??=rail.visit(body===0?8:9,pos,slot)
        if(!view)return null
        pos=view[0];fix=view[1];slot=0
    }
    let onBoard,heading,deck
    if(rail.riding(key)){
        const view=rail.camera(key,time,slot,stay.attached,stay.vehicle??stay.tag)
        if(!view)return null
        pos=view[0];fix=view[1];onBoard=view[2];deck=view[3];slot=0
    }
    let center=[0,body?span:0,0],mirror=body?-1:1
    if(key==='highwire'||key==='climber'){
        const s=line(time)
        if(!s)return null
        if(key==='climber'){
            if(stay.index==null){
                const phase=(s.time+40*5.4)%14080
                let best=Infinity
                for(let i=0;i<12;i++){
                    let d=Math.abs(2650-(phase+14080*i/12)%14080)
                    if(d<best){best=d;stay.index=i}
                }
            }
            center=s.on(carriage(stay.index,s.time))
            // Same physical passenger deck as lift::Gallery. Eight
            // window bays per deck, facing the earthward horizon. The
            // occupied floor stays level through a change in direction.
            // Start looking outboard towards the actual limb. The
            // observed horizon moves with altitude, the passenger's
            // heading does not. Steering remains relative to the deck.
            const a=(slot%8+.5)*PI/4
            const ux=cos(a),uz=Math.sin(a)
            const floor=slot>=8?-4.12:0
            const dip=Math.acos(10007790/(10007790+max(0,center[1])))
            const pitch=min(.89,dip+.035)
            pos=[track(stay.index,s.time)+3.10*ux,floor,3.10*uz]
            fix=[pos[0]+5.1*ux,pos[1]-5.1*Math.tan(pitch),pos[2]+5.1*uz]
            heading=forward(axis,[ux,0,uz])
            deck={u:3.10*ux,v:3.10*uz,dx:[1,0,0],dz:[0,0,1],lift:true,
                  tag:stay.index,...lock(stay.index,s.time)}
            slot=0
        }else center=s.on(Math.round(span*.78/3072)*3072+32)
    }
    const at=v=>toGlobal(shift(center,[v[0],v[1]*mirror,v[2]*mirror],1))
    const offset=slot?22*Math.ceil(slot*.5)*(slot%2?1:-1):0
    let eye=pos.slice()
    if(slot){
        let dx=pos[0]-fix[0],dz=pos[2]-fix[2],d=Math.hypot(dx,dz)||1
        eye[0]+=offset*dz/d;eye[2]-=offset*dx/d
        eye[1]+=slot*3
    }
    const normal=onBoard?forward(axis,[onBoard[0],mirror*onBoard[1],mirror*onBoard[2]]):up.map(x=>mirror*x)
    if(deck){
        const vector=([a,b,c])=>forward(axis,[a,b*mirror,c*mirror])
        deck.dx=vector(deck.dx)
        deck.dz=vector(deck.dz)
    }
    return {eye:at(eye),aim:at(fix),up:normal,heading,local:eye,center,body,deck,
        urban:key!=='climber'&&key!=='highwire'}
}
export function active(p){
    return enabled&&p.sector===0&&!p.outer
}
export function near(p){
    if(!active(p))return false
    const [x,y,z]=toLocal(p.pos)
    return y> -2300&&y<span+2300&&x*x+z*z<3.6e4**2
}
export function limit(p,speed){
    if(!active(p))return speed
    const [x,y,z]=toLocal(p.pos)
    const radius=Math.hypot(x,z)
    if(radius>4.e4||y< -3400||y>span+3400)return speed
    const h=min(y,span-y)
    // Keep fine thrust near human scale even when hundreds of km above
    // either datum. A boost always remains available.
    const wire=12+.60*max(0,radius-20)
    const city=(removal&(y>span*.5?32:16))?Infinity:9+.20*max(0,h-22)+1.4*max(0,h-460)+max(0,radius-31200)
    return min(speed,max(2.2,min(wire,city))*1.e-6)
}
