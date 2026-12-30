// Claims live in moving deck coordinates. One train can have covered
// several metres since the preceding pilot ticked. Compare positions
// on its own floor before choosing a standing place.
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const sub=(a,b)=>a.map((v,i)=>v-b[i])
const len=a=>Math.hypot(...a)
const safe=.409
// A guide can invite a rider from the opposite floor. The passenger's
// global pilot number is unchanged when they use another local deck.
export const deckSlot=(p,a=p.passenger??p.plan)=>a?.ticket?.slot??p.slot
export function ticketFor(p,leader){
  const a=leader?.passenger??(leader?.plan?.attached?leader.plan:null)
  if(a?.tag==null||a.queued||a.crossing)return
  const level=deckSlot(leader,a)>=8
  const slot=a.terminal==='climber'?p.slot%8+(level?8:0):p.slot
  return {terminal:a.terminal,tag:a.tag,slot,pilot:leader.id}
}
function onDeck(p,q,a,d){
  if(q===p)return
  const b=q.passenger??q.plan
  if(!b||a.terminal!==b.terminal||d.lift&&(deckSlot(p,a)>=8)!==(deckSlot(q,b)>=8))return
  const at=b.attached?b:b.berth
  if(at?.u!=null&&at.tag===d.tag)return at
}
const room=(a,b)=>Math.hypot(a.u-b.u,a.v-b.v)
function position(preferred,feet,d,side){
  if(!feet.some(b=>room(preferred,b)<safe))return preferred
  const choices=[]
  if(d.lift){
    const angle=Math.atan2(d.v,d.u)
    for(let i=1;i<=20;i++)for(const turn of [side,-side]){
      const a=angle+i*.176*turn
      choices.push({u:3.1*Math.cos(a),v:3.1*Math.sin(a)})
    }
  }else{
    const limit=.5*d.length-1.855
    for(const dir of [1,-1])choices.push({u:dir*limit,v:0})
    for(const b of feet)for(const dir of [side,-side]){
      for(const size of [.485,.425,.399]){
        const u=b.u+dir*Math.sqrt(Math.max(0,size*size-b.v*b.v))
        if(Math.abs(u)<=limit)choices.push({u,v:0})
      }
    }
  }
  choices.sort((x,y)=>room(d,x)-room(d,y))
  for(const clearance of [.414,.393]){
    const seat=choices.find(q=>feet.every(b=>room(q,b)>=clearance))
    if(seat)return seat
  }
  return null
}
export function boarding(p,a,pose,others){
  const d=pose.deck
  if(!d)return pose
  const feet=[]
  for(const q of others){
    const at=onDeck(p,q,a,d)
    if(at)feet.push(at)
  }
  const rel=sub(p.pos,pose.eye),side=dot(rel,d.dx)<0?-1:1
  const ticket=a.berth&&a.berth.tag===d.tag?a.berth:d
  const spot=position(ticket,feet,d,side)
  if(!spot)return null
  a.berth={tag:d.tag,u:spot.u,v:spot.v,shared:feet.length>0}
  if(spot===d)return pose
  const move=x=>x.map((v,i)=>v+1e-6*((spot.u-d.u)*d.dx[i]+(spot.v-d.v)*d.dz[i]))
  return {...pose,eye:move(pose.eye),aim:move(pose.aim)}
}
// Keep the final approach speed tied to the intended distance. Mixing
// positions directly makes the last few metres scale with the distance
// a fast climber has travelled over the entire flight.
export function rendezvous(a,pose,eye){
  const from=sub(a.start.eye,pose.eye),range=Math.max(.001,a.range)
  const distance=len(from)
  if(distance<1e-11)return eye
  const delta=sub(eye,pose.eye)
  const fraction=Math.min(1,len(delta)/distance)
  const ratio=Math.hypot(1,distance*1e6/range)*Math.SQRT1_2
  const factor=1/(fraction+(1-fraction)*ratio)
  const remain=len(delta)*factor*1e6
  a.berth.near=remain<10
  const d=pose.deck
  if(a.berth.near)Object.assign(a.berth,{eye:pose.eye,dx:d.dx,dz:d.dz,up:pose.up})
  if(a.berth.shared&&!d.lift&&remain<d.length&&remain>1e-8){
    // Take out the motion along the aisle before reaching a standing
    // passenger. Rotate in the live lateral plane at constant range.
    const u=Math.max(0,Math.min(1,(remain-.21*d.length)/(.79*d.length)))
    const forward=dot(delta,d.dx),up=dot(delta,pose.up),side=dot(delta,d.dz)
    const run=forward*u*u*(3-2*u)
    const offset=Math.hypot(up,side)
    const width=Math.sqrt(Math.max(0,dot(delta,delta)-run*run))
    const h=offset>1e-10?up/offset:0,v=offset>1e-10?side/offset:d.side
    return pose.eye.map((q,i)=>q+factor*(run*d.dx[i]+width*(h*pose.up[i]+v*d.dz[i])))
  }
  return pose.eye.map((v,i)=>v+factor*delta[i])
}
export function carriedPeers(p,others){
  const {berth,terminal}=p.plan
  return others.map(q=>{
    const b=q.passenger??q.plan
    if(q!==p&&!b?.attached&&b?.ingress?.local&&b.terminal===terminal&&b.berth?.tag===berth.tag){
      const [u,y,v]=b.ingress.local
      const pos=berth.eye.map((w,i)=>w+1e-6*((u-berth.u)*berth.dx[i]+y*berth.up[i]+(v-berth.v)*berth.dz[i]))
      return {...q,pos}
    }
    if(q===p||!b?.attached||b.terminal!==terminal||b.tag!==berth.tag||b.u==null)return q
    const x=b.u-berth.u,z=b.v-berth.v
    const y=terminal==='climber'?4.12*(Number(deckSlot(p)>=8)-Number(deckSlot(q,b)>=8)):0
    const pos=berth.eye.map((v,i)=>v+1e-6*(berth.dx[i]*x+berth.up[i]*y+berth.dz[i]*z))
    return {...q,pos}
  })
}
