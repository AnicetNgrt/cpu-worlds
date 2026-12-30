import {civMovedOut} from './civ-course.mjs'
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
// PERI_CIV_WAY_BACK=1: the way back: Space always leads out, and through no wall and no roof. It is the way the player came in on, on the ground, on a deck or wedged in the air.
// The last 60 places he passed are kept, half a metre or more apart; loops are cut out, so that trying every key in a pocket does not push out the way that led into it.
// Space held for a second without moving 5 cm: he is led back 2 m along his own places at 3 m/s, and on as long as he holds Space and still cannot rise. He stops where another player would come too near.
const add=(a,b,k)=>[a[0]+b[0]*k,a[1]+b[1]*k,a[2]+b[2]*k],far=(a,b)=>{const d=add(a,b,-1);return Math.sqrt(dot(d,d))}
const kept=new WeakMap()
export const wayBack=process.env.PERI_CIV_WAY_BACK==='1'?(p,old,body,dt,guard,others,space,over,peerFrom)=>{
  let m=kept.get(p)
  if(p.mode!=='manual'||p.plan||p.ride||p.passenger||p.platform||p.outer){if(m)kept.delete(p);return false}
  if(civMovedOut(p)){if(m)kept.delete(p);return false}                 // PERI_CIV_OUT_THROUGH=1: he is being moved out of a trap; the way that led into it is forgotten
  if(!m||m.body!==body.id){m={body:body.id,places:[],at:old,held:0,wait:1,left:0};kept.set(p,m)}
  const L=m.places,up=p.keys?.has('Space')
  if(!up){m.left=0;m.held=0;m.wait=1}
  if(!(m.left>0)){
    const last=L[L.length-1],g=last?far(old,last):1
    if(g>1e-4)L.length=0                                              // over 100 m in one step: not a way he flew
    // Places 10 cm apart: the straight line between places farther apart cuts corners, and whoever ends on a wall is let through it by the guard.
    if(g>.1e-6){
      // back at an earlier place, and the guard lets him go straight to it: what lies between was a loop
      for(let i=0;i<L.length-8;i++)if(far(old,L[i])<.5e-6){const q={mode:'manual',pos:L[i],velocity:[0,0,0]};guard(q,old,body,1/30);if(far(q.pos,L[i])<1e-12){L.length=i+1;break}}
      if(!L.length||far(old,L[L.length-1])>.1e-6){L.push(old);if(L.length>300)L.shift()}
    }
    if(!up)return false
    if(far(old,m.at)>5e-8){m.at=old;m.held=0;if(m.wait<1)m.wait=Math.min(1,m.wait+dt);return false}
    m.held+=dt;if(m.held<m.wait||!L.length)return false
    m.left=2e-6
  }
  let rest=Math.min(m.left,3e-6*dt),at=old
  while(L.length&&rest>0){
    const to=L[L.length-1],l=far(to,at)
    if(l>rest){at=add(at,add(to,at,-1),rest/l);m.left-=rest;rest=0}else{at=to;L.pop();rest-=l;m.left-=l}
  }
  // The straight line between two places can cut a hump of ground, and whoever starts a step under the ground is put up to standing height unasked, through any roof.
  // So he stays 15 cm over it, raised through the guard; where a roof forbids that, he goes to the next place itself, where he has been before.
  if(over(at)<.15e-6){
    const x=add(at,body.pos,-1),q={mode:'manual',pos:add(at,x,(.15e-6-over(at))/Math.sqrt(dot(x,x))),velocity:[0,0,0]};guard(q,at,body,1/30)
    if(over(q.pos)>over(at))at=q.pos
    while(over(at)<.02e-6&&L.length)at=L.pop()
    if(L.length&&far(at,L[L.length-1])<.4e-6)L.pop()                   // the place itself lies under the ground: being over it is enough
    if(over(at)<0)return false
  }
  for(const o of others??[])if(o!==p&&o.sector===p.sector){
    const s=space?.(o)
    if(!s)continue
    // Project the whole relative step, including any travel the other ship already made this tick.
    const a=add(old,peerFrom?.(o)??o.pos,-1),b=add(at,o.pos,-1),v=add(b,a,-1)
    const close=add(a,v,Math.max(0,Math.min(1,-dot(a,v)/Math.max(1e-30,dot(v,v)))))
    if(dot(close,close)<Math.min(s*s,dot(a,a))||far(at,o.pos)<Math.min(s,far(old,o.pos))){L.push(at);at=old;break}
  }
  if(!L.length||m.left<1e-12){m.left=0;m.held=0;m.wait=.3;m.at=at;if(!L.length)L.push(at)}
  p.pos=at;p.velocity=[0,0,0]
  return true
}:null
