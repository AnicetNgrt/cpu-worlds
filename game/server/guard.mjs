// guard.mjs   one spot of the world must not end machine after machine. What was open on a machine whose connection ended by itself is a "suspect": it goes on alone, to one machine at a time.
// Ends that one too, the spot is held back (previous picture, else the neighbours' colour) for 30 s, then ONE machine tries again; lost too: 2 minutes, then always 10 (a lost machine is away for 4 to 11 minutes).
// A spot is a rectangle of the picture with the eye it was seen from; under another eye close by it is looked for where it lay on the screen and where its direction has gone. It belongs to no player and no picture.
import {matrix} from './turn.mjs'
export const counts={deaths:0,ours:0,storms:0,suspects:0,blocked:0,blockedStrips:0,tries:0,cleared:0,heldPieces:0,heldStrips:0,heldWhole:0,filledStrips:0,fillMissed:0,plain:0,most:0,now:0}
const PAUSE=[30e3,120e3,600e3],REMEMBER=1800e3,FORGET=60e3,ALONE=2000,FAR=40,AROUND=1000,TRY=1500,TRYSTRIP=5000,MANY=1500
export const spots=new Set()
let deaths=[],quietTill=0,version=0,indexes=[]
const metres=(a,b)=>1e6*Math.hypot(a[0][0]-b[0][0],a[0][1]-b[0][1],a[0][2]-b[0][2])
const over=(a,b,g)=>Math.min(a[0]+a[2],b[0]+b[2]+g)-Math.max(a[0],b[0]-g)>0&&Math.min(a[1]+a[3],b[1]+b[3]+g)-Math.max(a[1],b[1]-g)>0
const shared=(a,b)=>Math.max(0,Math.min(a[0]+a[2],b[0]+b[2])-Math.max(a[0],b[0]))*Math.max(0,Math.min(a[1]+a[3],b[1]+b[3])-Math.max(a[1],b[1]))
// Where the spot lies under this eye: [rectangles, room around them, metres]. Kept for the last eye asked.
function where(s,cam){
  if(s.askedFor===cam)return s.asked
  s.askedFor=cam;const d=metres(s.cam,cam);if(!(d<FAR))return s.asked=null
  const l=[s.rect],[x,y,w,h]=s.rect,m=matrix(s.cam,cam),X=x+w/2,Y=y+h/2,z=m[6]*X+m[7]*Y+m[8]
  if(z>.05){const a=(m[0]*X+m[1]*Y+m[2])/z-X,b=(m[3]*X+m[4]*Y+m[5])/z-Y;if(Math.hypot(a,b)>.5)l.push([x+a,y+b,w,h]);if(Math.hypot(a,b)>1000)l.shift()}else l.shift()      // turned far: only where its direction has gone, not the old place on the screen
  if(!l.length)return s.asked=null
  return s.asked=[l,d<.5&&l.length===1?0:Math.min(170,8+4*d),d]
}
function hits(s,kind,rect,cam){
  if(s.kind!==kind)return false;const p=where(s,cam);if(!p)return false
  if(kind==='strip')return p[0].some(r=>shared(r,rect)>=.5*Math.min(r[2]*r[3],rect[2]*rect[3]))
  return p[0].some(r=>over(rect,r,p[1]))
}
/** all: also what one loss 2 s ago has marked. That goes out as usual again, but a second loss still counts. */
export function find(kind,rect,cam,t,all=false){
  let l=[];if(!spots.size||!cam)return l
  const want=s=>all||s.n>1||t-s.first<ALONE
  if(kind==='piece'){      // by squares of the picture: hundreds of spots, thousands of pieces
    let index=indexes.find(x=>x.cam===cam);if(!index||index.version!==version||t-index.at>1000){
      for(const s of spots)if(t-s.last>(s.n>1?REMEMBER:FORGET)){spots.delete(s);counts.now=spots.size}
      const cells=new Map();for(const s of spots)if(s.kind==='piece'){const p=where(s,cam);if(p)for(const [x,y,w,h] of p[0])for(let r=Math.max(0,Math.floor((y-p[1])/64));r<=Math.min(16,Math.floor((y+h+p[1])/64));r++)for(let c=Math.max(0,Math.floor((x-p[1])/128));c<=Math.min(14,Math.floor((x+w+p[1])/128));c++){const k=r*15+c,a=cells.get(k);if(!a)cells.set(k,new Map([[s,p]]));else a.set(s,p)}}
      indexes=indexes.filter(x=>x.cam!==cam).slice(-7);indexes.push(index={cam,version,at:t,cells})
    }
    if(!index.cells.size)return l
    for(let r=rect[1]>>6;r<=rect[1]+rect[3]-1>>6;r++)for(let c=rect[0]>>7;c<=rect[0]+rect[2]-1>>7;c++)for(const [s,p] of index.cells.get(r*15+c)??[])if(want(s)&&!l.includes(s)&&p[0].some(q=>over(rect,q,p[1])))l.push(s)
    return l
  }
  for(const s of spots)if(t-s.last>(s.n>1?REMEMBER:FORGET)){spots.delete(s);counts.now=spots.size}else if(want(s)&&hits(s,kind,rect,cam))l.push(s)
  return l
}
/** Held back altogether: two machines are gone and the pause is not over. (From 40 m on the spot is not found any more.) */
export const stopped=(s,cam,t)=>s.n>1&&t<s.until
export const trying=(s,t)=>!!s.trial&&t-s.trial.at<(s.kind==='strip'?TRYSTRIP:TRY)      // a strip: until its outcome is known (stripDone, lost, gaveUp)
/** After a pause only one spot at a time in the whole fleet. */
export const mayTry=(l,t)=>!l.some(s=>trying(s,t))&&(!l.some(s=>s.n>1)||![...spots].some(s=>s.n>1&&trying(s,t)))
export function tryOn(l,node,t){for(const s of l)s.trial={node,at:t};counts.tries++}
export function clear(l){for(const s of l)if(spots.delete(s))counts.cleared++;version++;counts.now=spots.size}
// A try broken off by the next picture: whoever has begun (something of its list has come back; the try stands first in it), drew half a second and is still there has not been ended by it. Then one loss more is needed again.
export function free(l,node,t,begun){for(const s of l)if(s.trial?.node===node){if(s.n>1&&begun&&t-s.trial.at>500){s.n=1;s.first=s.last=t}s.trial=null}}
/** Ended without telling anything about the spot: called off, or this server closed the connection. */
export function gaveUp(node){for(const s of spots)if(s.trial?.node===node)s.trial=null}
export function stripDone(node,rect,cam,t){for(const s of spots)if(s.kind==='strip'&&s.trial?.node===node)clear([s]);came('strip',rect,cam,t)}
/** A held strip came back coded from filled pieces: so its order alone ends nobody, and every picture may have it. */
export function filledDone(node,rect,cam,t){gaveUp(node);if(rect)for(const s of find('strip',rect,cam,t,true))if(s.n>1)s.fillOk=true}
/** Is this rectangle of a picture drawn as a whole (jpeg strips, the wide coarse picture) to be left out now? */
export const barred=(rect,cam,t)=>find('piece',rect,cam,t,true).some(s=>stopped(s,cam,t))||find('strip',rect,cam,t).some(s=>stopped(s,cam,t)||trying(s,t))
/** Drawn in the ordinary way by a machine that is still there: one earlier loss is no suspicion any more. */
export function came(kind,rect,cam,t){
  if(!rect||!cam)return;const l=find(kind,rect,cam,t,true).filter(s=>s.n===1&&(kind==='strip'||where(s,cam)[0].some(([x,y,w,h])=>x+w/2>=rect[0]&&x+w/2<rect[0]+rect[2]&&y+h/2>=rect[1]&&y+h/2<rect[1]+rect[3])))
  if(l.length)clear(l)
}
/** A machine's connection ended by itself. items: what was open there, {kind,rect,cam,second,guard}. size: machines there are. */
export function lost(node,items,size,t){
  deaths=deaths.filter(d=>t-d.at<MANY);const one={at:t,alone:true,was:[]};if(t>=quietTill)deaths.push(one);counts.deaths++
  const met=new Map(),fresh=[]
  for(const i of items){
    if(!i.cam)continue
    const l=i.guard?i.guard.filter(s=>spots.has(s)):find(i.kind,i.rect,i.cam,t,true)
    if(!l.length)fresh.push(i);else for(const s of l){const a=met.get(s);if(a)a.push(i);else met.set(s,[i])}
  }
  one.alone=!met.size
  // Another eye, a loss again, and close by there is a spot that has ended two or more: the same one only if a piece was open exactly where that spot lies under the new eye (or lay on the screen). Never by nearness alone.
  for(const s of spots)if(s.n>1&&!met.has(s)&&fresh.length&&t-s.last>MANY&&t>=quietTill){
    const l=fresh.filter(i=>{const d=i.kind===s.kind?metres(s.cam,i.cam):0;return d>=FAR&&d<AROUND});if(!l.length)continue
    const m=matrix(s.cam,l[0].cam),[x,y,w,h]=s.rect,X=x+w/2,Y=y+h/2,z=m[6]*X+m[7]*Y+m[8],at=[[X,Y]];if(z>.05)at.push([(m[0]*X+m[1]*Y+m[2])/z,(m[3]*X+m[4]*Y+m[5])/z])
    const off=i=>Math.min(...at.map(([a,b])=>Math.hypot(Math.max(i.rect[0]-a,0,a-i.rect[0]-i.rect[2]),Math.max(i.rect[1]-b,0,b-i.rect[1]-i.rect[3]))))
    const near=l.map(i=>[off(i),i]).filter(e=>e[0]===0).map(e=>e[1]);if(!near.length)continue
    met.set(s,near);for(const i of near)fresh.splice(fresh.indexOf(i),1)
  }
  // Many at once with nothing in common is a cut network or a release, no spot: what these moments have marked is taken back.
  // A spot that three machines or more had in common stays, and so does every loss that met a spot already there: a storm must not switch the guard off.
  version++
  if(t>=quietTill&&deaths.filter(d=>d.alone).length>Math.max(4,.08*size)){
    counts.storms++;quietTill=t+MANY
    for(const d of deaths.reverse())for(const [s,was] of d.was.reverse())if(s.n<3){if(was)Object.assign(s,was);else spots.delete(s)}
    deaths=[];counts.now=spots.size;return
  }
  if(t<quietTill)fresh.length=0
  for(const [s,l] of met){
    one.was.push([s,{n:s.n,until:s.until,rect:s.rect,cam:s.cam,last:s.last,trial:null,askedFor:null}])
    let x=1e9,y=1e9,X=0,Y=0;for(const {rect:[a,b,w,h]} of l){x=Math.min(x,a);y=Math.min(y,b);X=Math.max(X,a+w);Y=Math.max(Y,b+h)}
    // Seen from the same place, only what both had open stays in question.
    const p=where(s,l[0].cam);if(p&&p[1]===0){const [a,b,w,h]=s.rect,c=Math.max(x,a),d=Math.max(y,b),C=Math.min(X,a+w),D=Math.min(Y,b+h);if(C>c&&D>d){x=c;y=d;X=C;Y=D}}
    s.n++;s.rect=[x,y,X-x,Y-y];s.cam=l[0].cam;s.askedFor=null;s.last=t;s.trial=null;s.fillOk=false;s.until=t+PAUSE[Math.min(s.n,4)-2];if(s.n>counts.most)counts.most=s.n
    if(l.some(i=>i.filled))s.noFill=s.until      // even without drawing anything of the scene: no order at all until the pause is over
    const n=s.n,{second}=l[0];setTimeout(()=>{if(!spots.has(s)||s.n!==n)return
      if(n===2)counts[s.kind==='strip'?'blockedStrips':'blocked']++
      console.log('Guard: '+s.kind+' '+s.rect.map(Math.round).join(',')+' held back after '+n+' machines, eye '+s.cam[0].map(v=>Number(v).toFixed(4)).join(',')+', world second '+Math.round(second??0)+', pause '+Math.round((s.until-t)/1e3)+' s')},MANY+100).unref?.()
  }
  for(const i of fresh){if(spots.size>=600)break;const s={kind:i.kind,rect:i.rect,cam:i.cam,n:1,first:t,until:0,last:t,trial:null,askedFor:null,asked:null};spots.add(s);one.was.push([s,null]);counts.suspects++}
  counts.now=spots.size
}
