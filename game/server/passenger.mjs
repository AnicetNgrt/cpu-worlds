// Positions in metres on the physical vehicle. The generator and the
// gateway use the same portal offsets, centre aisle and platform lips.
import {deckSlot} from './boarding.mjs'
const clip=(x,l,h)=>Math.max(l,Math.min(x,h))
const toward=(x,target,gap)=>x+clip(target-x,-gap,gap)
const {abs,hypot,sin,cos,atan2,PI}=Math
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const delta=(a,b)=>atan2(sin(a-b),cos(a-b))
const angle=3*PI/8
const halfAisle=.102,ringInner=2.709,ringOuter=3.138
const platform=1.727,landing=5.18
const gate=2.49,passing=.326
// Rig::step moves the sole backwards by this stride each full cycle.
// Integrate each increment only, including the last step on the apron.
const pace=(distance,speed)=>distance/clip(.57+.57*speed,.85,1.48)

// Two streams can reach a door from opposite sides. Reserve the turn
// for the person now closest to the sill, then by pilot number for
// ties. A late request cannot displace someone already at the door.
function waitTurn(p,a,d,others,to){
    if(!a.queued)return false
    const x=d.lift?ringOuter*cos(a.end):to
    const z=d.lift?ringOuter*sin(a.end):.55*d.side
    const distance=b=>d.lift?hypot(b.u-x,b.v-z):abs(b.u-x)+abs(b.v-z)
    const here=distance(a)
    return others.some(q=>{
        if(q===p||!together(p,q))return false
        const b=riding(q)
        if(b.end!==a.end)return false
        if(b.crossing)return d.lift?hypot(b.u,b.v)<3.7:abs(b.v)<.85
        const gap=distance(b)-here
        return b.queued&&(gap<-.00001||abs(gap)<=.00001&&q.id<p.id)
    })
}

// Keep one continuous path from the passenger's present foot position.
// The narrow aisle gives way to a vestibule at either end. The other
// half of the door stays free for passengers travelling the other way.
function train(p,a,d,du,dv,dt,distance,others){
    const door=d.length*.5-gate-passing
    const end=a.end??(a.u<0?-1:1)
    if(a.queued)a.end=end
    const to=end*door
    const previous=a.v*d.side
    let z=previous
    if(!a.crossing){
        const hold=waitTurn(p,a,d,others,to)
        const waitAt=to+.445*(Math.sign(a.u-to)||-end)
        const x=a.queued?toward(a.u,hold?waitAt:to,distance):a.u+du*distance
        const extent=.5*d.length-1.819
        if(a.queued||z<=halfAisle+.001)a.u=clip(x,-extent,extent)
        const field=abs(a.u-to)
        const enter=a.queued||dv*d.side>.1
        const sill=field<.21&&enter
        if(sill&&!a.queued)a.u=toward(a.u,to,dt*1.03*(1-abs(du)))
        const step=a.queued?(!hold&&field<.19?distance:0):dv*d.side*distance
        z=toward(previous,clip(z+step,-halfAisle,field<.21?.55:halfAisle),distance)
        // Once through the safety line, clear the moving leaves on
        // the same stride. Never stop in the closing pocket.
        if(!hold&&z>.49&&d.ready&&sill&&abs(a.u-to)<.061)a.crossing=true
    }
    if(a.crossing){
        a.u=toward(a.u,to,dt*.77)
        z=Math.min(platform,previous+2.01*dt)
    }
    a.v=z*d.side
    return z>=platform
}
function lift(p,a,d,du,dv,dt,distance,others){
    let r=hypot(a.u,a.v),theta=atan2(a.v,a.u)
    const radial=du*cos(theta)+dv*sin(theta)
    const tangent=dv*cos(theta)-du*sin(theta)
    const target=a.end??(cos(angle-theta)>=0?angle:angle-PI)
    if(a.queued)a.end=target
    let gap=delta(target,theta)
    if(!a.crossing){
        const hold=waitTurn(p,a,d,others,target)
        a.waiting=hold
        const advance=hold?Math.min(distance,Math.max(0,abs(gap)*r-.51)):distance
        const walk=a.queued?clip(gap,-advance/r,advance/r):tangent*distance/r
        theta+=walk
        gap=delta(target,theta)
        const aligned=abs(gap)*r<.28
        const out=a.queued||radial>.16
        r=clip(r+distance*(a.queued?1:radial),ringInner,ringOuter)
        if(!hold&&aligned&&out){
            theta+=clip(gap,-.28*dt,.28*dt)
            if(abs(delta(target,theta))<.021&&r>3.084&&d.ready){
                a.end=target
                a.crossing=true
            }
        }
    }
    if(a.crossing){
        theta+=clip(delta(target,theta),-.28*dt,.28*dt)
        r=Math.min(landing,r+2.29*dt)
    }
    a.u=cos(theta)*r
    a.v=sin(theta)*r
    return r>=landing
}
const riding=p=>p.passenger??(p.plan?.attached?p.plan:null)
export function together(p,q){
    const a=riding(p),b=riding(q)
    if(!a||!b||a.terminal!==b.terminal||a.u==null||b.u==null||a.tag!==b.tag)return false
    return a.terminal!=='climber'||(deckSlot(p,a)>=8)===(deckSlot(q,b)>=8)
}
// Use coordinates on the shared deck for personal space. A stale
// inertial position from the previous pilot update can be hundreds of
// metres from the floor on a fast crossing. Never push a passenger
// vertically through it. Two passing travellers keep opposite sides.
function pass(p,a,d,dt,u,v,others){
    let lane=0,parallel=0,queue=false
    const moving=a.moving,theta=atan2(a.v,a.u)
    for(const q of others){
        if(q===p||!together(p,q))continue
        const b=riding(q)
        const gap=hypot(a.u-b.u,a.v-b.v)
        if(gap>1.16)continue
        if(d.lift&&!moving&&b.queued&&b.end!=null&&abs(delta(b.end,theta))<.205){
            // Yield the gate to someone leaving the observation deck.
            const r=hypot(a.u,a.v),turn=theta+(delta(b.end,theta)>0?-1:1)*dt*1.14/r
            a.u=r*cos(turn);a.v=r*sin(turn)
        }
        if(a.crossing)continue
        if(b.crossing||a.queued&&b.queued&&a.end===b.end){
            if(gap<.394&&gap<hypot(u-b.u,v-b.v))queue=true
            if(!d.lift&&!b.crossing&&abs(u-b.u)<.394&&abs(v-b.v)>.16&&abs(b.v)<.211)
                parallel=Math.sign(d.side*(v-b.v))
        }else if(moving!==b.moving)lane=moving?1:-1
        else if(!moving&&!lane&&gap<.413){
            const apart=d.lift?hypot(b.u,b.v)-hypot(a.u,a.v):d.side*(a.v-b.v)
            lane=apart>0||apart===0&&p.id<q.id?1:-1
        }
        else if(moving){
            if(a.way*b.way<0)lane=a.way
            else if(gap<.455&&gap<hypot(u-b.u,v-b.v))queue=true
        }
    }
    if(a.crossing)return
    // Keep an established shoulder-to-shoulder pass ahead of a more
    // distant person's request to use the other side of the aisle.
    if(parallel)lane=parallel
    if(d.lift&&lane&&!(a.queued&&abs(delta(a.end,theta))<.037)){
        const r=toward(hypot(u,v),lane>0?ringInner:ringOuter,dt*1.02)
        const turn=atan2(a.v,a.u)
        a.u=r*cos(turn);a.v=r*sin(turn)
    }else if(!d.lift&&abs(a.v)<.21){
        if(lane)a.v=toward(v,d.side*lane*.201,dt*.994)
        else if(!moving)a.v=toward(v,0,dt*.602)
    }
    if(queue&&!d.lift&&a.queued){
        // Two people abreast may both have room to move ahead even
        // while a simultaneous return to the centre would interlock.
        // Alongside the sill, take the lateral step first if needed.
        const clear=(x,z)=>others.every(q=>{
            if(q===p||!together(p,q))return true
            const b=riding(q)
            return hypot(x-b.u,z-b.v)>=Math.min(.394,hypot(u-b.u,v-b.v))
        })
        if(a.u!==u&&clear(a.u,v)){a.v=v;queue=false}
        else if(clear(u,a.v)){a.u=u;queue=false}
        else if(lane&&v!==a.v){
            // Make room for a sidestep in a crowded file. Stay
            // within the aisle, and retain every neighbour's gap.
            const portal=a.end*(.5*d.length-gate-passing)
            const x=toward(u,portal,.95*dt)
            if(clear(x,a.v)){a.u=x;queue=false}
        }
    }
    if(queue){
        a.u=u;a.v=v
    }
    if(moving&&!queue){
        for(const q of others){
            if(q===p||!together(p,q))continue
            const b=riding(q)
            const gap=hypot(a.u-b.u,a.v-b.v)
            if(gap>.388||gap>=hypot(u-b.u,v-b.v))continue
            if(d.lift){
                const r=hypot(a.u,a.v)/hypot(u,v)
                a.u=u*r;a.v=v*r
            }else a.u=u
        }
    }
}
// A reserved incoming door uses the same floor as the surrounding
// passengers. Yield by one normal walking stride, only while idle.
function giveWay(p,a,d,dt,others){
    let move,claim=Infinity
    for(const q of others){
        if(q===p||q.id>=claim)continue
        const order=q.plan?.ingress?.moves?.[p.id]
        if(order==null||q.plan.terminal!==a.terminal||q.plan.berth?.tag!==d.tag)continue
        if(d.lift&&(deckSlot(p,a)>=8)!==(deckSlot(q)>=8))continue
        move=order
        claim=q.id
    }
    if(move==null)return
    let u,v
    if(d.lift){
        const angle=atan2(a.v,a.u),r=hypot(a.u,a.v)
        const step=1.28*dt/r
        const bearing=angle+clip(delta(move,angle),-step,step)
        u=r*cos(bearing);v=r*sin(bearing)
    }else{
        u=toward(a.u,move,1.28*dt)
        v=a.v
    }
    for(const q of others){
        if(q===p||!together(p,q))continue
        const b=riding(q)
        if(hypot(u-b.u,v-b.v)<Math.min(.395,hypot(a.u-b.u,a.v-b.v)))return
    }
    a.u=u;a.v=v
}
export function step(p,a,pose,dt,x,y,z,fast,others=[]){
    const d=pose.deck
    a.u??=d.u
    a.v??=d.v
    a.tag=d.tag
    const oldU=a.u,oldV=a.v
    if(!a.crossing){
        if(y>0)a.queued=true
        if(y<0){a.queued=false;a.end=null}
    }
    // Project the head direction on the floor, retaining walk speed
    // when looking up, down or backwards. At the pole use head right.
    let u=dot(p.forward,d.dx),v=dot(p.forward,d.dz),h=hypot(u,v)
    if(h<.002){u=-dot(p.right,d.dz);v=dot(p.right,d.dx);h=hypot(u,v)}
    h=Math.max(1.e-9,h)*Math.max(1,hypot(x,z))
    const along=(u*z+v*x)/h,across=(v*z-u*x)/h
    const distance=dt*(fast?2.16:a.queued?1.69:1.52)
    const done=(d.lift?lift:train)(p,a,d,along,across,dt,distance,others)
    a.moving=!!(x||z||a.queued||a.crossing)
    if(!a.moving&&others.length)giveWay(p,a,d,dt,others)
    a.way=Math.sign(d.lift?oldU*a.v-oldV*a.u:a.u-oldU)
    if(others.length>1||others.length&&others[0]!==p)pass(p,a,d,dt,oldU,oldV,others)
    const dx=(a.u-d.u)*1.e-6,dz=(a.v-d.v)*1.e-6
    p.pos=pose.eye.map((x,i)=>x+d.dx[i]*dx+d.dz[i]*dz)
    // Follow soles in the moving reference frame, independent of the
    // potentially enormous inertial velocity of an observation car.
    // The existing private walk payload has an unused negative half.
    // Keep a quarter cycle clear of integer rounding at either end.
    const uStep=a.u-oldU,vStep=a.v-oldV
    let travel=hypot(uStep,vStep)
    const tag=d.lift?(done?65548:65536+d.tag):(d.tag&65535)
    let heading=d.lift?atan2(uStep,vStep):atan2(vStep*d.side,-uStep*d.side)
    if(d.lift&&travel>1.e-8){
        const r=hypot(a.u,a.v)
        if(abs(r-hypot(oldU,oldV))<1.e-7){
            // Use the tangent at the current foot position. A chord
            // would leave the shoes half a tick behind on the bend.
            const turn=atan2(oldU*a.v-oldV*a.u,oldU*a.u+oldV*a.v)
            const sign=Math.sign(turn)
            travel=abs(turn)*r
            heading=atan2(-a.v*sign,a.u*sign)
        }
    }
    a.phase=((a.phase||0)+pace(travel,travel/dt))%1
    a.foot=[-tag-.25-.5*a.phase,travel/dt,heading]
    a.ready=d.ready
    a.arrival=d.arrival
    return done
}
// Turn clear of the door along the stationary platform after stepping
// off the sill. Reserve a place on the level apron for each passenger.
// The train may already be pulling away by the time they reach it.
export function dismount(p,a,d,others){
    const pad={pos:p.pos,foot:a.foot,phase:a.phase}
    const along=d.lift?Math.sign(a.u):-Math.sign(a.u)
    const across=d.lift?Math.sign(a.v):d.side
    const axis=d.dx.map(v=>v*along)
    const outward=d.dz.map(v=>v*across)
    const at=(x,z)=>p.pos.map((v,i)=>v+(x*axis[i]+z*outward[i])*1.e-6)
    // Reserve room for a coat, shoulders and bag at every head angle.
    // Both aprons stagger the rows to use the whole supported width.
    const solo=!others.some(q=>q!==p&&(riding(q)||q.platform))
    const available=(x,z)=>{
        const target=at(x,z)
        return !others.some(q=>{
            const t=q.platform?.target
            return t&&hypot(t[0]-target[0],t[1]-target[1],t[2]-target[2])<.684e-6
        })
    }
    const reserve=(x,z)=>{
        pad.target=at(x,z)
        // Take a diagonal step before the turn. Otherwise a shoulder
        // would pass through the nearest pilot in the staggered row.
        // At the outermost column the exchange queue needs that strip.
        const corner=!d.lift&&z&&x>.92 ? .49 : 0
        pad.steps=[{axis,left:x-corner,heading:d.lift?atan2(along,0):atan2(0,-along*d.side)}]
        if(corner)pad.steps.push({axis:axis.map((v,i)=>(v+outward[i])*Math.SQRT1_2),
            left:corner*Math.SQRT2,heading:atan2(1,-along*d.side)})
        if(z)pad.steps.push({axis:outward,left:z-corner,heading:d.lift?atan2(0,across):PI*.5})
        return pad
    }
    if(d.lift){
        // The wing belongs to one gate on one floor. Work back from
        // its far end so a newcomer never walks through the queue.
        if(solo)return reserve(1.121,.666)
        for(let i=0;i<8;i++){
            const row=1-(i&1)
            const x=2.76-.708*(i>>1)-.223*row,z=.666*row
            if(available(x,z))return reserve(x,z)
        }
    }else{
        // The two portals on a short car share one 6/5/6 apron.
        // Fill the rear rows first. Keep both approaches to the front
        // row clear for those still walking from the opposite portal.
        if(solo)return reserve(.829,1.214)
        // Leave the spare place between the two files. No simultaneous
        // approach needs to cross its opposite number to reach a place.
        let held=d.length<12?1+others.filter(q=>q!==p&&together(p,q)&&riding(q).u*a.u<0).length:0
        let dx=0,dz=-1
        for(let i=10;i>=0;i--){
            const x=.829+.351*i
            for(const z of (i&1)?[.607]:[1.214,0]){
                if(!available(x,z))continue
                if(held){held--;continue}
                if(z>dz){dx=x;dz=z}
            }
        }
        if(dz>=0)return reserve(dx,dz)
    }
    return pad
}
export function walkOff(p,dt){
    const a=p.platform,leg=a.steps?.[0]
    if(!leg){a.foot[1]=0;return}
    const distance=Math.min(1.59*dt,leg.left)
    p.pos=a.pos=a.pos.map((v,i)=>v+leg.axis[i]*distance*1.e-6)
    a.phase=(a.phase+pace(distance,distance/dt))%1
    a.foot=[-Math.floor(-a.foot[0])-.25-.5*a.phase,distance/dt,leg.heading]
    leg.left-=distance
    if(leg.left<1.e-8)a.steps.shift()
}
export function cue(p){
    const plan=p.plan
    if(plan?.ingress?.crossing)return 'boarding'
    if(plan?.terminal==='climber'&&!plan.attached&&plan.waitForCar>0)
        return 'pickup'+Math.ceil(plan.waitForCar)
    if(plan?.ingress?.staged)return 'platform'
    const a=p.passenger??(p.plan?.attached?p.plan:null)
    if(!a)return
    const lift=a.terminal==='climber'
    if(a.crossing)return 'out'
    if(a.queued&&lift&&a.waiting)return 'queue'
    if(a.queued)return lift?Math.max(1,Math.ceil(a.arrival||0)):'next'
    if(a.ready)return 'open'
    return lift?'lift':'rail'
}
