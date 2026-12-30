// cfg.cutBalance.rest (absent: nothing here runs). The layout of the strips while the camera stands still.
// predictive.mjs asks for the same large gain however long the view lasts. At rest a gain counts for every picture still to come and a change costs once, so here
// the gain asked for falls with the time at rest, and a change is taken only if gain x expected pictures is more than what the last changes really cost.
// What decides is the dearest strip against the mean, whatever the pattern: columns (or rows) of free width, each cut at free heights.
// {after:1500, steps:[[0,.18,3],[3000,.12,5],[8000,.08,8],[20000,.05,14]], cost:.3, most:400}   steps: ms at rest, gain asked for, pictures measured since the last change
import {windows} from './windows.mjs'
import {supplyRatio} from './supply.mjs'
import {staticRate} from './worker-rate.mjs'
import {currentRate} from './relative-rate.mjs'
import {normalizedFrame} from './fresh.mjs'
import {drawsPolygons} from './share.mjs'
const GW=120,GH=68,STEPS=[[0,.18,3],[3000,.12,5],[8000,.08,8],[20000,.05,14]]
const clip=(x,l,h)=>Math.max(l,Math.min(h,x)),mean=a=>a.reduce((s,x)=>s+x,0)/a.length,middle=a=>[...a].sort((x,y)=>x-y)[a.length>>1],yes=x=>Number.isFinite(x)&&x>0
export const camera=v=>v.pos&&v.up?[v.pos.slice(),v.forward.slice(),v.up.slice(),v.tanHalf]:null
const apart=(a,b)=>Math.hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2]),still=(a,b)=>!!a&&!!b&&1e6*apart(a[0],b[0])<.03&&Math.max(apart(a[1],b[1]),apart(a[2],b[2]),Math.abs(a[3]-b[3]))<5e-4      // as in share.mjs: 3 cm, 0.03 degrees
// The strips by columns (axis 0) or rows (axis 1), if every group reaches from edge to edge and the groups lie side by side
export function groups(cuts,axis){
  const [a,s,b,t]=axis?['y','h','x','w']:['x','w','y','h'],full=axis?1080:1920,deep=axis?1920:1080,m=new Map()
  for(const c of cuts){const k=c[a]+' '+c[s];m.has(k)?m.get(k).push(c):m.set(k,[c])}
  const l=[...m.values()].sort((x,y)=>x[0][a]-y[0][a]);let at=0
  for(const g of l){if(g[0][a]!==at)return null;at+=g[0][s];g.sort((x,y)=>x[b]-y[b]);let d=0;for(const c of g){if(c[b]!==d)return null;d+=c[t]}if(d!==deep)return null}
  return at===full?l:null
}
// Work per cell of 16 x 16 as sums from the corner, padding of one cell included when a strip is asked for
function sums(heat){const S=new Float64Array((GW+1)*(GH+1));for(let y=0;y<GH;y++){let row=0;for(let x=0;x<GW;x++){row+=heat[y*GW+x];S[(y+1)*(GW+1)+x+1]=S[y*(GW+1)+x+1]+row}}return S}
const area=(S,x0,y0,x1,y1)=>{x0=Math.max(0,x0-1);y0=Math.max(0,y0-1);x1=Math.min(GW,x1+1);y1=Math.min(GH,y1+1);const W=GW+1;return S[y1*W+x1]-S[y0*W+x1]-S[y1*W+x0]+S[y0*W+x0]}
// One group: heights so that its slowest strip is as fast as possible. Returns the borders and that time.
function inside(S,axis,a0,a1,caps,least,most){
  const deep=axis?GW:GH,k=caps.length,load=(d0,d1)=>axis?area(S,d0,a0,d1,a1):area(S,a0,d0,a1,d1)
  const whole=load(0,deep),power=caps.reduce((x,y)=>x+y,0);let lo=0,hi=Math.max(1e-9,8*whole/Math.min(...caps)),best=null
  const fits=T=>{const e=[0];for(let i=0;i<k;i++){const from=e[i],left=k-1-i,top=Math.min(deep-left*least,from+most);let l=Math.max(from+least,deep-left*most),h=top;if(l>h||load(from,l)/caps[i]>T)return null
    while(l<h){const m=l+h+1>>1;if(load(from,m)/caps[i]<=T)l=m;else h=m-1}
    e.push(l)}return e[k]===deep?e:null}
  // Taking as much as fits from the top leaves the last strip small; the same limit from below, and the middle of both, evens that out.
  if(!fits(hi))return null
  lo=whole/power*.8;for(let i=0;i<14;i++){const m=(lo+hi)/2,e=fits(m);if(e){hi=m;best=e}else lo=m}
  best??=fits(hi);return {edges:best,peak:hi}
}
const sizes=(n,span)=>[Math.max(4,Math.ceil(.45*span/n)),Math.min(span,Math.ceil(2*span/n))]
export function propose(now,heat,caps,cols=4){
  const S=sums(heat),plain=windows(now.length,{regionColumns:cols,regionPad:16}),list=[];from(now,'');if(plain&&plain.some((c,i)=>!same(c,now[i])))from(plain,', from the plain grid');return list      // the plain grid too: a layout can have run into a corner its own pattern does not lead out of
  function from(cuts,tail){
  const free=true
  for(const axis of [0,1]){
    const G=groups(cuts,axis);if(!G)continue
    const span=axis?GH:GW,deep=axis?GW:GH,g=G.length,[a,s]=axis?['y','h']:['x','w'],C=G.map(l=>l.map(c=>caps[c.index])),lim=G.map(l=>sizes(l.length,deep)),[least,most]=sizes(g,span)
    const memo=new Map(),one=(j,x0,x1)=>{const k=j*16384+x0*128+x1;let r=memo.get(k);if(r===undefined)memo.set(k,r=inside(S,axis,x0,x1,C[j],...lim[j]));return r}
    let E=[0,...G.map(l=>Math.min(span,Math.ceil((l[0][a]+l[0][s])/16)))];const value=e=>{const p=[];for(let j=0;j<g;j++){if(e[j+1]-e[j]<least&&free||e[j+1]<=e[j])return null;const r=one(j,e[j],e[j+1]);if(!r)return null;p.push(r.peak)}return {top:Math.max(...p),sum:p.reduce((x,y)=>x+y*y,0)}}
    const add=(e,k)=>{const v=value(e);if(!v)return;const rects=Array(cuts.length);for(const [j,l] of G.entries()){const r=one(j,e[j],e[j+1]);for(const [i,c] of l.entries()){const p=16*e[j],q=(j===g-1?(axis?1080:1920):16*e[j+1])-p,u=16*r.edges[i],w=(i===l.length-1?(axis?1920:1080):16*r.edges[i+1])-u;rects[c.index]=axis?[u,p,w,q]:[p,u,q,w]}}
      const made=windows(cuts.length,{regionWindows:rects,regionPad:16});if(!made)return;const peak=Math.max(...made.map((c,i)=>price(S,c)/caps[i])),changed=made.filter((c,i)=>!same(c,now[i])).length;list.push({cuts:made,peak,changed,way:k+tail})}
    add(E,axis?'rows, inner borders':'columns, inner borders')
    if(g<2||!free)continue
    // Widths: first the share of the work each group can take, then every border step by step as long as the slowest group gets faster.
    {const line=[0];for(let i=0;i<span;i++)line.push(line[i]+(axis?S[(i+1)*(GW+1)+GW]-S[i*(GW+1)+GW]:S[GH*(GW+1)+i+1]-S[GH*(GW+1)+i]));const all=C.flat().reduce((x,y)=>x+y,0);let want=0;const e=[0];for(let j=0;j<g-1;j++){want+=C[j].reduce((x,y)=>x+y,0)/all*line[span];let i=e[j];while(i<span&&line[i]<want)i++;e.push(clip(i,Math.max(e[j]+least,span-(g-1-j)*most),Math.min(e[j]+most,span-(g-1-j)*least)))}e.push(span);if(value(e))E=e}
    let v=value(E);if(!v)continue
    for(let round=0;round<24;round++){let better=null;for(let j=1;j<g;j++)for(const d of [-4,-1,1,4]){const e=E.slice();e[j]+=d;const w=e[j]-e[j-1]>=least&&e[j+1]-e[j]>=least&&e[j]-e[j-1]<=most&&e[j+1]-e[j]<=most&&value(e);if(w&&(w.top<v.top*.999||w.top<=v.top&&w.sum<v.sum*.999)&&(!better||w.top<better.w.top||w.top===better.w.top&&w.sum<better.w.sum))better={e,w}}if(!better)break;E=better.e;v=better.w}
    add(E,axis?'rows':'columns')
  }
  }
}
const same=(a,b)=>a.x===b.x&&a.y===b.y&&a.w===b.w&&a.h===b.h
const cells=c=>[c.x/16,c.y/16,(c.x+c.w)/16,Math.ceil((c.y+c.h)/16)],price=(S,c)=>area(S,...cells(c))
export const restStats={}
const note=k=>{restStats[k]=(restStats[k]??0)+1}
// null: today's rule decides. false: at rest, nothing to do. true: new borders are in r.cuts.
export function restFit(c,r,v,cfg,time){
  const o=cfg.cutBalance.rest,d=r.demand,n=r.count;if(!o||drawsPolygons(c.p?.id)){r.resting=r.moving=null;return null}
  if(n!==12&&n!==24||!r.resize||!(n===24?c.resizeTwentyFour&&cfg.cutBalance.wide:c.resizeTwelve)||r.guard||r.banks||r.flex||r.ports||r.shelter||r.crop||cfg.regionFlow||cfg.regionLead||cfg.regionMosaic||cfg.regionWindows||cfg.regionLayout||(cfg.regionPad??16)!==16||
     v.w!==1920||v.h!==1080||r.cuts?.length!==n||r.cuts.some(s=>!s.w||s.atlas)||r.parts.length!==n)return null
  const s=r.resting??={cost:null,trust:1},cam=camera(v);if(!still(s.cam,cam)){Object.assign(s,{cam,speed:new Map(),since:time,pictures:0,list:[],took:[],heat:null,best:null,strict:0,trial:null,frame:d?.frame,key:null,owners:null,governs:false});if(!o.move)return null}      // measured against the view the rest began with: slow drift ends it too
  if(r.prediction?.trial&&!s.governs)return null
  if(time-s.since<(o.after??1500))return o.move?moveFit(r,cfg,time,o.move,s):null
  if(!d||r.parts.some(p=>p.waiting||p.handoff||!p.node?.windows))return false
  if(d.frame===s.frame||!Number.isSafeInteger(d.frame))return false
  s.governs=true;s.frame=d.frame;s.pictures++
  const nodes=r.parts.map(p=>p.node);if(new Set(nodes).size!==n||d.active<n||d.reason==='link'||d.work.length!==n||!d.work.every(yes)){s.list=[];return false}
  if(s.owners?.some((x,i)=>x!==nodes[i])){s.list=[];s.took=[]}s.owners=nodes
  if(s.key){s.key=false;s.first=d.took;return false}                       // the first picture after a change has fresh streams: its time is the cost, not a measurement of the layout
  const rate=x=>cfg.relativeRate===true?currentRate(x,cfg,time):staticRate(x,cfg)??1,cap=nodes.map(x=>rate(x)*x.cores**(cfg.elasticPower??.92)*supplyRatio(x,cfg,time)*(s.speed?.get(x)??1)),seen=cfg.cutBalance.normalized&&normalizedFrame(r,cfg,time),work=d.work.map((w,i)=>seen?seen.work[i]:w*rate(nodes[i]))
  if(!work.every(yes)||!cap.every(yes))return false
  s.list.push(work.map((w,i)=>w/cap[i]));s.took.push(d.took??0);if(s.list.length>40){s.list.shift();s.took.shift()}
  const k=s.list.length,est=cap.map((_,i)=>mean(s.list.map(l=>l[i]))),peak=Math.max(...est),rested=time-s.since,steps=o.steps??STEPS;let [,ask,need]=steps[0];for(const x of steps)if(rested>=x[0]&&k>=x[2])[,ask,need]=x      // the lowest step both the time and the number of pictures allow: slow pictures wait at a higher one, not for good
  // Measured noise: how much the times of the same strips differ from picture to picture, for the mean of the k pictures so far. No gain below `noise` times that is believed, and no change is judged before.
  const jumps=[];for(let t=1;t<k;t++)for(let i=0;i<n;i++)jumps.push(Math.abs(s.list[t][i]-s.list[t-1][i])/est[i])
  const doubt=(o.noise??0)*(k>1?middle(jumps)/.954/k**.5:0);ask=Math.max(ask,doubt)
  // A change is judged by what was measured afterwards. Not better than the best layout known: back to that one, and from then on twice the gain is asked for in this view.
  if(s.trial){
    if(k<Math.max(4,s.trial.need)||k<30&&doubt>Math.max(.02,s.trial.gain/2))return false
    const was=s.trial,cost=Math.max(0,(s.first??0)-middle(s.took));s.cost=s.cost===null?cost/was.share:.6*s.cost+.4*cost/was.share;s.trial=null
    s.trust=clip(.5*s.trust+.5*(1-peak/was.peak)/was.gain,.25,1);note(peak<was.peak?'better':'worse')
    if(peak>=was.peak*.985){s.strict++;if(peak>was.peak*1.02&&!was.back){learn(s,r.cuts,est,cap,nodes);note('back');return change(r,d,s,was.cuts,time,{cuts:r.cuts,peak,gain:1-was.peak/peak,share:1,need,back:true})}}
  }
  if(k<need||s.strict>=3)return false
  ask*=2**s.strict;if(1-mean(est)/peak<ask)return false                     // the dearest strip against the mean: no layout can gain more than this
  if(s.tried===r.cuts&&k<s.next)return false;s.tried=r.cuts;s.next=k+4      // the same layout is not computed anew at every picture
  learn(s,r.cuts,est,cap,nodes);const left=Math.min(s.pictures,o.most??400),cost=s.cost??(o.cost??.3)*peak;let pick=null
  for(const p of propose(r.cuts,s.heat,cap,r.columns>=2&&n%r.columns===0?r.columns:4)){const gain=(1-p.peak/peak)*s.trust,net=gain*peak*left-cost*p.changed/n;if(gain>=ask&&net>0&&(!pick||net>pick.net))pick={...p,gain,net}}
  if(!pick){note('no gain');if(process.env.REST_DEBUG)console.error('REST',Math.round(time),n,'peak',peak.toFixed(1),'mean',mean(est).toFixed(1),'ask',ask,'trust',s.trust.toFixed(2),'cost',Math.round(cost),'left',left,propose(r.cuts,s.heat,cap).map(p=>p.way+' '+p.peak.toFixed(1)+' '+p.changed).join('; '),r.cuts.map(c=>[c.x,c.y,c.w,c.h].join()).join(' '));return false}
  note(pick.way);return change(r,d,s,pick.cuts,time,{cuts:r.cuts,peak,gain:1-pick.peak/peak,share:pick.changed/n,need})
}
// The cost map of this view: at first even inside every strip, then every new layout corrects the cells of its strips by what was measured.
function learn(s,cuts,est,cap,nodes){
  if(!s.heat){s.heat=new Float64Array(GW*GH);for(const [i,c] of cuts.entries()){const [a,b,x,y]=cells(c),e=est[i]*cap[i]/((c.w+c.left+c.right)*(c.h+c.top+c.bottom))*256;for(let q=b;q<y;q++)for(let p=a;p<x;p++)s.heat[q*GW+p]=e}s.fitted=cuts;return}
  // A strip that took longer than its cells say: half of it is put down to the cells, half to its machine. Its time in this layout comes out right either way, and the next change tells them apart.
  if(cuts!==s.fitted){const S=sums(s.heat);for(const [i,c] of cuts.entries()){const f=clip(est[i]*cap[i]/price(S,c),.5,2)**.5;s.speed.set(nodes[i],clip((s.speed.get(nodes[i])??1)/f,.4,2.5));cap[i]/=f}s.fitted=cuts}
  for(let turn=0;turn<3;turn++){const S=sums(s.heat);for(const [i,c] of cuts.entries()){const f=clip(est[i]*cap[i]/price(S,c),.4,2.5),[a,b,x,y]=cells(c);for(let q=b;q<y;q++)for(let p=a;p<x;p++)s.heat[q*GW+p]*=f}}
}
function change(r,d,s,cuts,time,trial){
  for(const [i,p] of r.parts.entries()){const a=r.cuts[i],b=cuts[i];if(a.x!==b.x||a.y!==b.y||a.w!==b.w||a.h!==b.h)p.reset=true}
  r.cuts=cuts;d.work=[];d.rev++;r.previousLease=null;s.trial=trial;s.list=[];s.took=[];s.key=true;s.first=null;s.changes=(s.changes??0)+1;note('changes')
  if(r.prediction){r.prediction.trial=null;r.prediction.votes=0;r.prediction.until=Math.max(r.prediction.until??0,time+2200);r.prediction.anchor=r.prediction.pose}
  return true
}
// cfg.cutBalance.rest.move (absent: in motion today's rule decides). {factor:2, least:.06, spans:[4,8,16,32,64], pause:3000, cost:.3}
// While the camera moves, a layout has to be good for the pictures it will last, not for the last one. How long that is, is read off the strips themselves: their times over the last k pictures against
// the k before, with the same layout. That difference is the measured noise (machines, scene and turn together); the gain has to be `factor` times as large and has to pay for the change within k pictures.
// A quiet view passes with k = 4, a turning one only with the average over a long stretch, a restless one not at all. What the last changes really brought (trust) scales every promise.
function moveFit(r,cfg,time,o,s){
  const d=r.demand,n=r.count,spans=o.spans??[4,8,16,32,64],m=r.moving??={list:[],took:[],trust:1,cost:null,last:-Infinity,at:time}
  if(!d||d.frame===m.frame||!Number.isSafeInteger(d.frame)||r.parts.some(p=>p.waiting||p.handoff||!p.node?.windows))return false
  m.frame=d.frame;m.trust=Math.min(1,m.trust+Math.max(0,time-m.at)/(o.recover??60000));m.at=time
  const nodes=r.parts.map(p=>p.node),fresh=()=>{m.list=[];m.took=[];m.trial=null;if(m.cuts!==r.cuts)m.base=null;m.cuts=r.cuts;m.owners=nodes;return false}
  if(m.cuts!==r.cuts||m.owners?.some((x,i)=>x!==nodes[i])||new Set(nodes).size!==n)return fresh()
  if(d.active<n||d.reason==='link'||d.work.length!==n||!d.work.every(yes))return false
  if(m.key){m.key=false;m.first=d.took;return false}
  const rate=x=>cfg.relativeRate===true?currentRate(x,cfg,time):staticRate(x,cfg)??1,cap=nodes.map(x=>rate(x)*x.cores**(cfg.elasticPower??.92)*supplyRatio(x,cfg,time)),seen=cfg.cutBalance.normalized&&normalizedFrame(r,cfg,time),work=d.work.map((w,i)=>seen?seen.work[i]:w*rate(nodes[i]))
  if(!work.every(yes)||!cap.every(yes))return false
  const L=m.list;L.push(work.map((w,i)=>w/cap[i]));m.took.push(d.took??0);if(L.length>2*spans.at(-1)){L.shift();m.took.shift()}
  const total=L.length,over=(k,back=0)=>cap.map((_,i)=>{let a=0;for(let t=total-back-k;t<total-back;t++)a+=L[t][i];return a/k});m.seen=(m.seen??0)+1
  if(m.trial&&total>=m.trial.k){const t=m.trial,e=over(t.k),got=1-Math.max(...e)/mean(e)/t.even,cost=Math.max(0,(m.first??0)-middle(m.took))/t.share;m.trial=null;m.cost=m.cost===null?cost:.6*m.cost+.4*cost;m.trust=clip(.5*m.trust+.5*got/t.gain,.05,1);note(got>0?'moving: better':'moving: worse')}
  // The layout the movement began with stays in mind with its usual unevenness (dearest strip against the mean). A layout chosen since then that has fallen behind it is given up for it.
  const now=L[total-1],even=Math.max(...now)/mean(now),b=m.base??={cuts:r.cuts,even,n:0}
  if(b.cuts===r.cuts){b.n++;b.even+=(even-b.even)/Math.min(b.n,o.memory??60)}
  else if(total>=(o.check??8)&&time-m.last>=(o.pause??3000)){const last=L.slice(-(o.check??8)),e=mean(last.map(l=>Math.max(...l)/mean(l)));if(e>b.even*(o.behind??1)){note('moving: back to the first');m.trust=Math.max(.05,m.trust/2);m.trial=null;m.list=[];m.took=[];m.key=true;m.first=null;m.last=time;m.cuts=b.cuts;return change(r,d,s,b.cuts,time,null)}}
  if(m.trial||time-m.last<(o.pause??3000)||b.n<(o.known??0))return false
  let pick=null
  for(const k of [...spans].reverse()){                                        // from the longest stretch down, and no further once one says no: a short calm inside an unsteady view is no reason
    if(total<2*k)continue
    if(m.seen%Math.max(2,spans[0]/2))break                                        // long stretches change slowly: look at them less often
    const est=over(k),was=over(k,k),a=mean(est),b=mean(was),peak=Math.max(...est),noise=mean(est.map((x,i)=>(x/a-was[i]/b)**2))**.5,ask=Math.max(o.least??.06,(o.factor??2)*noise)
    if(1-a/peak<ask)break
    const h={heat:m.heat?.slice(),fitted:r.cuts,speed:new Map()};learn(h,r.cuts,est,cap,nodes);const cost=(m.cost??(o.cost??.3)*peak)
    for(const p of propose(r.cuts,h.heat,cap,r.columns>=2&&n%r.columns===0?r.columns:4)){const gain=(1-p.peak/peak)*m.trust,net=gain*peak-cost*p.changed/n/k;if(gain>=ask&&net>0&&(!pick||net>pick.net))pick={...p,gain,net,k,heat:h.heat,even:peak/a,peak0:peak}}
  }
  if(!pick)return false
  note('moving: over '+pick.k);m.heat=pick.heat;m.trial={k:pick.k,even:pick.even,gain:1-pick.peak/pick.peak0,share:pick.changed/n};m.list=[];m.took=[];m.key=true;m.first=null;m.last=time;m.cuts=pick.cuts
  return change(r,d,s,pick.cuts,time,null)
}
