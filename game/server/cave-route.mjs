import {voids,caveAt,caveColumn,fieldCave,localCave,sweepCave} from "./caverns.mjs"
import {surfaceHeight} from "./surface.mjs"

// These gates lie at sixteen distinct solved entrances. With any other
// atlas, only the measured geometry is active until it has a new survey.
export const passages=voids?.checksum===0xc7c81e23?[
  [-0.4129385626790619,0.2658816153778406,-0.8710847892465007,0.3898054430931888,-0.7613869603807885,-0.5180170007799226],
  [-0.8257913365548802,-0.4457263084934764,0.34553831392145634,0.48995715414856755,-0.798724345355989,0.3492583674506357],
  [-0.502557255510337,0.42421391018528903,-0.7533118632672829,0.5042379247054892,-0.49433744770633287,-0.7080781052143119],
  [-0.6466249676552406,0.045043381547395185,0.7614770154007505,0.6633690401234333,0.2504055527781164,0.705151455889868],
  [-0.3361343160923903,0.3853128145176324,-0.8593880127821204,0.8750548669344134,0.3222497010806585,-0.3611566280823634],
  [-0.6504581783407037,0.6988510936336525,0.29750849930168577,-0.12385103068536223,-0.36905764477451775,0.9211174610393938],
  [-0.43623212467457306,0.25549050000717943,-0.8628013315984099,0.15893555033246362,-0.8829554476180369,-0.44173427347461874],
  [-0.36033352061971163,0.6158290172544949,-0.7006528208928917,0.6759290379515063,-0.19137858233189453,-0.7116840407642885],
  [-0.48658375150240485,0.5055164919995015,-0.7125232130186103,0.7829224649498119,0.018397708450136843,-0.6218471984343857],
  [-0.15127853347696213,0.6489364610686446,0.7456515773501476,0.41296283230995734,-0.662208448435635,0.6252532846383193],
  [-0.7531816878148124,-0.6307624209486428,-0.1866979203404186,0.4733581607681628,-0.8723119616231586,0.1224903802073406],
  [-0.9709202624369214,-0.2144518832258684,-0.10641538314688409,-0.03642559857236964,-0.9987063381189789,0.03547993756511384],
  [-0.24326048626969424,0.545751255374305,-0.8018602765302705,0.9038589465134337,0.1808332133785327,-0.3877349013782741],
  [-0.8963219622159265,-0.31556291775591505,0.3114915488207744,-0.13813773166666335,-0.29597322758463657,-0.9451549162138034],
  [-0.5615722069009041,0.4385065262686244,0.7016756250977175,-0.5057038325124767,-0.8570249551830625,0.09885271860532016],
  [-0.3601920196890434,0.5260158776918857,-0.7704342965940463,-0.5492714481138307,-0.7812721869239474,-0.29650404082576653]
]:voids?.checksum===0xbf978d91?[
  [-0.41293869600979044,0.26588188344035174,-0.8710846442200352,0.3964046145160384,-0.7686024301356084,-0.5021092370988887],
  [-0.8257911035598684,-0.44572658833485984,0.34553850976807404,0.5695632851937172,-0.7627887874559202,0.3061877363495589],
  [-0.6232330537504583,0.3141417902807488,-0.7161672264995685,0.6578712180773859,-0.16082477000771098,-0.7357586926277824],
  [-0.6504623163950753,0.6988448969132831,0.2975140080873763,-0.09860569069362093,-0.3486389925236662,0.9320556692896177],
  [-0.47211382318342726,0.414930052214577,-0.7777799108541797,0.570498002309678,-0.46356399389777503,-0.6779678848752425],
  [-0.4362321244043449,0.2554904995323927,-0.8628013318756298,0.15198080941860873,-0.8777394144413966,-0.45439559186301404],
  [-0.3603337496256664,0.6158290674276977,-0.7006526590200309,0.659330399717776,-0.15580199078046336,-0.7355332512380675],
  [-0.3880902550509535,0.2671489532873175,-0.8820529409802886,0.3267121975962556,-0.7125714065282096,-0.6208873734746376],
  [-0.38859091045609123,0.355631112725576,-0.8500138916349984,0.8535004016983412,0.005132761021530031,-0.5210669045958168],
  [-0.7531864701224894,-0.6307554417745457,-0.18670220645782928,0.5179397144815094,-0.8449227739806247,0.1335812792710827],
  [-0.2432604862459919,0.5457512553745462,-0.8018602765372971,0.9331806402623232,0.14097544412793553,-0.33060522801754333],
  [-0.1370013595961068,0.2968527898145997,-0.9450444691378853,0.7869977427877674,0.6115794934392794,-0.0812716189792799],
  [-0.9352107754757302,-0.32995965119156784,-0.12848125941016633,0.33540817609348234,-0.9328265880018405,0.1316659110266891],
  [-0.7030239125698338,0.3730780103626228,0.6054503914763535,0.5394616941999658,0.8415595299317414,0.02754338526704699],
  [-0.5615730877172521,0.4385047202642575,0.7016760487986435,-0.5664274045443339,-0.819519741804747,0.08687570531196069],
  [-0.36019202716581317,0.5260161069192267,-0.770434136592949,-0.5440774713018447,-0.762257145777666,-0.35063335399342194]
]:[]
const scale=(a,w)=>a.map(v=>v*w)
const add=(a,b,t=1)=>a.map((v,k)=>v+b[k]*t)
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const length=x=>Math.sqrt(dot(x,x))
const local=(p,body)=>scale(add(p,body.pos,-1),1e6)
const world=(p,body)=>add(body.pos,p,1e-6)
const floors=[0,-.741,-1.424]
const guard=.426
function first(q,a,b,radius=guard){
  let nearest=null
  for(const height of floors){
    const shift=scale(q.b,height)
    const col=sweepCave(0,add(a,shift),add(b,shift),radius)
    if(col&&(!nearest||col.t<nearest.t)){
      col.point=add(col.point,shift,-1)
      nearest=col
    }
  }
  return nearest
}

// A changed bed or a peer can push a saved pilot into a stone lip.
// Only inspect an already displaced eye. Find the first free interval
// above it, then use the flight sweep to settle against the actual rock.
export function caveRise(eye,body,up){
  if(!voids)return 0
  const p=local(eye,body),q=caveAt(0,p,1536)
  if(!q)return 0
  const room=(point,r)=>floors.every(h=>fieldCave(q,...localCave(q,add(point,q.b,h)))>=r)
  if(room(p,guard))return 0
  const radius=guard+.0027
  // The atlas extent is bounded by 158 cells on either side of q.p.
  const step=Math.min(.25,q.step*.25),stop=318*q.step+4
  for(let h=step;h<=stop;h+=step){
    const above=add(p,up,h)
    if(!room(above,radius))continue
    const contact=first(q,above,p,radius)
    return (contact?h*(1-contact.t):h)*1.e-6
  }
  return stop*1.e-6
}

// Sweep three stations spanning the pilot. Preserve the tangential
// component of each step, including slides into a second wall. This is
// the only solid added by the cave atlas. The natural terrain remains
// under the roof, with no ceiling clamp to the column's outer height.
export function slideCaves(p,previous,body){
  if(!voids||p.near!==0||p.alt>.03||p.pos===previous)return false
  let a=local(previous,body),b=local(p.pos,body)
  let delta=add(b,a,-1)
  const size=length(delta)
  if(size<1.e-8)return false
  let q=caveAt(0,a,560+size)
  if(!q)return false
  let touched=false
  for(let turn=0;turn<5;turn++){
    const nearest=first(q,a,b)
    if(!nearest){
      if(!touched)return false
      a=b
      break
    }
    touched=true
    const n=nearest.normal
    if(!n||dot(n,n)<.02)break
    let inset=Math.min(.09,.0027+Math.max(0,-nearest.gap))
    let point=add(nearest.point,n,inset)
    const rest=add(b,point,-1)
    let tangent=add(rest,n,-Math.min(0,dot(rest,n)))
    let speed=dot(p.velocity,n)
    if(speed<0)p.velocity=add(p.velocity,n,-speed)
    a=point
    if(length(tangent)<1e-5)break
    b=add(point,tangent)
  }
  p.pos=world(a,body)
  return true
}

export function caveGap(p,body){
  if(!voids||p.near!==0||p.alt>.021)return p.agl
  const gap=caveColumn(0,local(p.pos,body))
  return gap?Math.min(p.agl,gap.floor*1e-6):p.agl
}

// Try a clear line out through a side portal or roof window before an
// automatic takeoff. The search runs on a navigation order, never on a
// normal manual tick. Reject passages blocked by the original terrain.
const trialAngles=[0,Math.PI,Math.PI/2,-Math.PI/2,...Array.from({length:28},(_,i)=>(i+1+Math.floor(i/7))*Math.PI/16)]
function exits(q,eye){
  const summit=add(eye,q.b,276)
  return !sweepCave(0,add(eye,q.b,-1.424),summit,guard+1.e-7)
}
function floor(p){return length(p)-10000000-surfaceHeight(0,...p,null,0)*1e6}
function reachable(q,eye,point){
  if(first(q,eye,point,guard+.0000001))return false
  const d=add(point,eye,-1)
  for(let i=1,n=Math.max(2,Math.ceil(length(d)*.493));i<=n;i++){
    const p=add(eye,d,i/n)
    if(floor(p)<1.849999)return false
  }
  return true
}
function exitCandidate(q,eye,r,theta,dh){
  const u=Math.cos(theta)*r,v=Math.sin(theta)*r
  return add(add(add(eye,q.a,u),q.c,v),q.b,u*q.dx+v*q.dz+dh)
}
function daylight(q,eye){
  for(const r of [2.4,6,12,23,39,66,103,143]){
    for(const theta of trialAngles){
      for(const dh of [.118*r,2,.341*r]){
        let p=exitCandidate(q,eye,r,theta,dh)
        const coords=localCave(q,p)
        if(fieldCave(q,...coords)<.75||!exits(q,p))continue
        if(first(q,eye,p,guard))continue
        const base=floor(p)
        if(base<2.31)p=add(p,q.b,2.38-base)
        if(reachable(q,eye,p))return p
      }
    }
  }
  return null
}
export function caveLaunch(p,body){
  if(!voids||body.id!==0||p.alt>.024)return null
  const eye=local(p.pos,body),q=caveAt(0,eye)
  if(!q||exits(q,eye))return null
  const path=[eye]
  let start=eye
  // At the apex of a narrow vault, make room for a horizontal
  // turn first. Never choose this descent if there is another
  // layer of stone below the pilot.
  const ceiling=caveColumn(0,eye)
  const room=Math.min(ceiling?.floor??Infinity,floor(eye))
  if(ceiling?.ceiling<3.7&&room>4.5){
    const lower=add(eye,q.b,-Math.min((room-2.85)*.7,8.5))
    if(reachable(q,eye,lower)){path.push(lower);start=lower}
  }
  let finish=daylight(q,start)
  // Around a bend, prefer a broad passage that can fit a turn.
  if(!finish){
    let attempts=0
    const possible=[]
    for(const r of [6,14,24,3])for(const theta of trialAngles.slice(0,18)){
      for(const lift of [1.50,-1.50,0]){
        const v=exitCandidate(q,start,r,theta,lift)
        const room=fieldCave(q,...localCave(q,v))
        if(room<1.01||first(q,start,v,guard))continue
        possible.push({v,w:Math.min(room,9)+Math.min(r*.195,3.8)})
      }
    }
    possible.sort((a,b)=>b.w-a.w)
    const tried=[]
    for(const {v:knee} of possible){
      if(tried.some(p=>length(add(p,knee,-1))<5.2)||!reachable(q,start,knee))continue
      finish=daylight(q,knee)
      if(finish){path.push(knee);break}
      tried.push(knee)
      if(++attempts>=6)break
    }
  }
  if(!finish&&start!==eye){path.pop();finish=daylight(q,eye)}
  if(!finish)return null
  path.push(finish)
  const points=path.map(v=>world(v,body))
  return {points,index:0,time:0}
}
export function slideLaunch(p,trip,dt){
  const {points,index}=trip
  const a=points[index],b=points[index+1],d=add(b,a,-1)
  const lengthInMeters=length(d)*1e6
  const duration=.46+lengthInMeters/42
  const t=Math.min(1,(trip.time+=dt)/duration)
  p.pos=add(a,d,t*t*(3-2*t))
  if(t===1){trip.time=0;trip.index++}
  return trip.index===points.length-1
}
