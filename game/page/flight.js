(()=>{
'use strict';

const $ = id => document.getElementById(id);
const all = selector => document.querySelectorAll(selector);
let view=$('view');
const scene=view.parentElement;
// Inside the outer page of the plain address the words behind the # stand in ITS address.
const args=new URLSearchParams((location.hash||(location.pathname==='/index.html'&&parent!==window&&parent===top?parent.location.hash:'')).slice(1));
// A survey link starts an ordinary server-guided approach exactly once.
// Ignore unknown fragments. Reconnecting never steals the pilot's controls.
let firstRoute=args.get('flight');
const target=args.get('blit');
const wantVideo=target==='video';
let allowVideo=wantVideo&&window.isSecureContext&&typeof window.MediaStreamTrackGenerator==='function'&&
  typeof window.VideoDecoder==='function'&&typeof window.VideoFrame?.prototype.clone==='function'&&
  typeof HTMLVideoElement.prototype.requestVideoFrameCallback==='function';
const videoStats={submitted:0,presented:0,callbacks:0,skipped:0,discarded:0,unmatched:0,
  active:false,reason:wantVideo&&!allowVideo?'unsupported':''};
let videoSurface=null;
function removeSurface(s){
  s.el.pause();
  s.el.srcObject=null;
  s.el.remove();
  s.track.stop();
  try{s.writer.abort().catch(()=>{})}catch{}
}
// Switch surfaces only after a complete replacement frame is available.
// The old source stays paused until the next decoder produces a real image.
function showSurface(s){
  if(videoSurface===s) return;
  if(videoSurface)removeSurface(videoSurface);
  if(s){
    view.removeAttribute('id');view.hidden=true;
    s.el.id='view';s.el.removeAttribute('style');
  }else{
    view.id='view';view.hidden=false;
  }
  videoSurface=s;
  videoStats.active=!!s;
}
const preferTransfer=target==='bitmap'||(!target && window.VideoDecoder && window.EncodedVideoChunk);
let transfer=null,replacement=null,blitFallbacks=wantVideo&&!allowVideo?1:0;
if(preferTransfer && globalThis.OffscreenCanvas && OffscreenCanvas.prototype.transferToImageBitmap &&
   typeof globalThis.createImageBitmap==='function' && globalThis.ImageBitmapRenderingContext?.prototype.transferFromImageBitmap){
  try{transfer=view.getContext('bitmaprenderer',{alpha:false})}catch{}
}
let ctx=transfer||view.getContext('2d',{alpha:false,...(target==='cpu'?{willReadFrequently:true}:{})});
let blit=transfer?'bitmap':target==='convert'?'convert':'direct';
function directFallback(){
  if(blit==='direct') return;
  if(transfer){
    // A canvas cannot switch context types. Keep the current image visible
    // until its replacement has successfully drawn a whole frame.
    replacement=view.cloneNode(false);
    ctx=replacement.getContext('2d',{alpha:false});
    transfer=null;
  }
  blit='direct';
  blitFallbacks++;
}
if(transfer) view.addEventListener('contextlost',directFallback,{once:true});
const trace = $('history').getContext('2d');
const text = (e,v)=>{
  const value=String(v);
  if(e.firstChild?.nodeType===3 && e.childNodes.length===1){
    if(e.firstChild.data!==value) e.firstChild.data=value;
  }else if(e.textContent!==value) e.textContent=value;
};
const icon = name => '<svg aria-hidden="true"><use href="#'+name+'"/></svg>';
const fmt = new Intl.NumberFormat('en-US',{maximumFractionDigits:0});
const km = d => fmt.format(1000*d)+' km';
const sub = (a,b)=>a.map((v,i)=>v-b[i]);
const dot = (a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
const distance = (a,b)=>Math.hypot(...sub(a,b));
const ringNorth=[-.28,.94,.20].map(v=>v/Math.hypot(-.28,.94,.20));
function ringHeight(f){
  if(f.near!==1||!f.bodies[1]?.rings||(f.mode!=='ring'&&f.mode!=='manual'))return;
  const r=sub(f.pos,f.bodies[1].pos);
  const h=dot(r,ringNorth);
  if(Math.abs(h)>.62)return;
  const d=dot(r,r)-h*h;
  // Physical edge radii in rings.hpp. The wider drift blend remains continuous.
  if(d<18.94*18.94||d>34.98*34.98)return;
  const metres=Math.abs(h)*1e6;
  if(metres<.5)return 'Ring plane · 0 m';
  const unit=metres<1000?fmt.format(Math.round(metres))+' m':km(Math.abs(h));
  return 'Ring plane '+(h>0?'+':'−')+unit;
}
const frontierSites=[
  {world:2,slugs:['ravel','court','ore','mine','launch','solar','shift','tanks'],names:['Ravel','Court','Ore line','Works','Launch','Solar','Shift','Tanks']}
];
const havenNames=['haven','ferry','breakwater','freight','arcade','overlook','market','roofs'];
const portNames=['quay','pier','arrivals','refinery','strand','tram','exchange','underworks'];
const modes={rail:'Aboard · Look around',terminal:'Spacelift',cabin:'Lift · Look around',horizon:'Nadir · Orbital survey',habitat:'Solenne Quay',kestrel:'Kestrel drift',manual:'Free flight',approach:'Approach',orbit:'Orbit',surface:'Surface pass',descent:'Descending',ring:'Ring crossing',rendezvous:'Rendezvous',formation:'Formation'};
const bodyColors=['#45a9cd','#ecaa64','#b8a599','#dc626b','#82dcec','#69edfd'];
const station=body=>!body?.reference&&(body?.kind==='station'||body?.id===5);
const vortex=body=>body?.id===1&&!!body.stormEye;
const palette=['#ff9062','#5cd7da','#ca94ff','#f4ce69','#86a9ff','#80eeaa','#f17da9','#bfc981'];
const tone=id=>palette[id]||'hsl('+Math.round(id*137.508%360)+' 72% 67%)';
const decoder=new TextDecoder();
let ws, data, ack=0, dx=0, dy=0, retries=0, lastDisplay=0, toastTimer, unhideTimer;
let panel='', inspecting=false, overlay=true, drag=null, stick=null, destination=null;
let names=true;
let chart='strips', selected=null, pinned=null, timeline=[], cursor=0;
let cameraHistory=null;
let megabits=0;
let fps=0, decodeTime=0, lastUpdate=0;
const keys=new Set(), joystick=new Set(), pushes=new Map();
let collectReceipts=null;
// Per-flight handles stay in this document's memory. Never put them into
// a URL, browser storage, debug traces or peer metadata.
let flightChange=null,flightOffer=null,continuity=null,leaving=false,lostAt=0,halted='';
// How long the gateway keeps this ship's place after a loss. An older one names only its 45 s.
const placeKept=r=>Number.isSafeInteger(r.keep)&&r.keep>=45000&&r.keep<=600000?r.keep:45000;
// peri-flight-shell/v1. Every window opened at the plain address has a relay, /index.html opened by itself has none.
let parked=location.pathname==='/wake-stage.html'||window.frameElement?.preparingFlight===true;
const renewal=(()=>{
  if(!window.frameElement||parent!==top||!['/','/index.html'].includes(parent.location.pathname))return;
  // The outer page's script may come after this one: asked again with every picture until it is there. Without it the game runs, it only does not renew itself.
  let relay=null,told=false;
  const linked=()=>relay??=window.frameElement?.beginPeriFlight?.(document)??null;
  linked();
  // Unlike control state, physical holds survive a network releaseAll().
  const down=new Set();
  let first,want,stable=0,touched=performance.now(),seen=0,retiring=false;
  const touch=event=>{
    touched=performance.now();
    const id=event.code||event.pointerId;
    if(event.type==='keydown'||event.type==='pointerdown')down.add(id);
    if(event.type==='keyup'||event.type==='pointerup'||event.type==='pointercancel')down.delete(id);
  };
  for(const type of ['pointerdown','pointermove','pointerup','pointercancel','keydown','keyup','wheel','blur','focus'])
    window.addEventListener(type,touch,{capture:true,passive:true});
  function quiet(frame){
    const lens=zoom?.state();
    return (frame?.mode==='manual'||frame?.mode==='habitat')&&!frame.deck&&frame.following==null&&frame.target==null&&frame.speed<=1e-8&&
      !lens?.up&&!(lens?.shown>1.001)&&!document.hidden&&document.hasFocus()&&!document.fullscreenElement&&
      !panel&&!inspecting&&!flightChange&&!flightOffer&&!firstRoute&&!leaving&&ws?.readyState===1&&continuity&&
      !down.size&&!keys.size&&!joystick.size&&!pushes.size&&!drag&&!stick&&!document.querySelector('dialog[open]')&&
      !document.activeElement?.matches('input:not([type=range]):not([type=checkbox]),textarea');
  }
  return {
    get retiring(){return retiring},
    wait(){
      // Do not replace a working client with a partial static download.
      if(!window.periDecodeJPEG||!window.periMeta||!window.periTiles||!window.periAim||!window.periZoom||
         [...document.querySelectorAll('link[rel=stylesheet]')].some(link=>!link.sheet?.cssRules.length)||!linked())return;
      relay.ready((key,until)=>{
        if(!parked||!relay.install())return;
        parked=false;
        firstRoute=null;
        flightChange={network:true,key,until};
        if(!document.hidden)connect();
      });
    },
    see(frame){
      if(!told&&linked()){told=true;relay.painted()}
      const version=frame.version;
      if(typeof version!=='string'||!/^[-.a-zA-Z0-9_]{1,80}$/.test(version))return;
      if(!first)first=version;
      const now=performance.now();
      if(version!==want||now-seen>1500)stable=now;
      seen=now;
      want=version;
      if(version===first||!relay||!quiet(frame)){stable=now;return}
      // Begin the handover at the first safe frame after an update.
      // Recheck the complete front, focus and physical controls AFTER loading.
      relay.prepare(version,start=>{
        const at=performance.now();
        if(at-seen>1500||data?.version!==version||!quiet(data))return false;
        const {key,grace}=continuity,until=Date.now()+grace;
        retiring=leaving=true;
        ws.addEventListener('close',()=>start(key,until),{once:true});
        ws.close(4001,'New version');
        return true;
      });
    }
  };
})();
const send=m=>{
  if(flightChange||!ws||ws.readyState!==1)return;
  if(m.ack!==undefined)collectReceipts?.(m);
  ws.send(JSON.stringify(m));
};
/* Same clock for all pilots. Server capability is announced on the main socket. */
function bindDaylight(transmit){
  const root=document.getElementById('daylight');
  if(!root)return null;
  const step=document.getElementById('dayCycle');
  const label=document.getElementById('dayRate');
  const status=document.getElementById('dayStatus');
  const choices=[...root.querySelectorAll('[data-day-rate]')];
  const rates=[1,2,5,10,30];
  const help=[document.getElementById('dayHint'),document.getElementById('dayKeys'),document.getElementById('dayNote')];
  let revision=-1,selected=1;
  function show(value){
    selected=value;
    label.textContent=value+'×';
    root.dataset.rate=String(value);
    for(const button of choices)button.setAttribute('aria-pressed',String(+button.dataset.dayRate===value));
    const next=rates[(rates.indexOf(value)+1)%rates.length];
    step.title='Shared daylight '+value+'× · Click or press . for '+next+'× · 0 returns to 1×';
    step.setAttribute('aria-label','Shared daylight '+value+'×. Cycle to '+next+'×');
  }
  function change(value){
    if(revision<0||document.hidden||!rates.includes(value)||value===selected)return;
    if(transmit(value))show(value);
  }
  const cycle=()=>change(rates[(rates.indexOf(selected)+1)%rates.length]);
  root.addEventListener('click',event=>{
    const button=event.target.closest('button');
    if(!button||!root.contains(button))return;
    if(button===step)cycle();
    else change(+button.dataset.dayRate);
    // Pointer use should not turn a subsequent thrust key into a button press.
    if(event.detail&&document.activeElement===button)button.blur();
  });
  return {
    receive(clock){
      if(!clock||!rates.includes(clock.rate)||typeof clock.yours!=='boolean'||
         !Number.isSafeInteger(clock.revision)||clock.revision<0||clock.revision<revision||
         !Number.isFinite(clock.offset)||!(clock.controller===null||Number.isSafeInteger(clock.controller)))return;
      revision=clock.revision;
      const rate=clock.rate;
      show(rate);
      root.dataset.owner=rate===1?'normal':clock.yours?'self':'peer';
      const who=rate===1?'Normal speed':clock.yours?'Set by you':'Set by another pilot';
      status.textContent='Daylight '+rate+'× for everyone. '+who+'.';
      root.hidden=false;
      for(const item of help)if(item)item.hidden=false;
    },
    key(event){
      const code=event.code;
      if(revision<0||event.defaultPrevented||event.isComposing||event.altKey||event.metaKey||
         event.ctrlKey||event.shiftKey||!['Period','Digit0'].includes(code))return false;
      const target=event.target;
      if(target?.isContentEditable||target?.closest?.('input,textarea,select,[role="textbox"],[contenteditable]'))return false;
      event.preventDefault();
      if(!event.repeat){if(code==='Period')cycle();else change(1)}
      return true;
    },
    clear(){
      revision=-1;selected=1;
      root.hidden=true;
      for(const item of help)if(item)item.hidden=true;
      status.textContent='';
    }
  };
}
const daylight=bindDaylight(value=>{
  if(leaving||flightChange||!ws||ws.readyState!==1)return false;
  send({dayRate:value});
  return true;
});
const ink=window.periPaint(args,send);
const bench=args.has('bench');
const codecTrace=args.get('codecTrace')==='1';
const trackView=bench&&args.has('trackView');
// A single full-resolution surface keeps every cut on the same display
// transform and supports live window changes. Layers remain an explicit
// comparison, as does direct software conversion of each decoded crop.
const composition=args.get('compose')==='layers'?'layers':args.get('compose')==='rgba'?'rgba':'canvas';
const aimLevel=0,aim=null;      // Present only the camera supplied by the renderer.
const player=window.VideoDecoder&&window.EncodedVideoChunk?window.periVideo(view):null;
// Binoculars. Idle until the gateway sends a magnification with its frames.
const zoom=window.periZoom?.create({window,document,scene,
  // The regional player mounts its current picture beside #view. Reused
  // fronts can differ from the packet's newly decoded staging canvas.
  surface:()=>ink.surface||(player?.canvas.isConnected?player.canvas:videoSurface?.el||(retireRegion&&scene.querySelector('[data-peri-tiles]'))||view),
  menu:()=>!!panel,
  calm:matchMedia('(prefers-reduced-motion:reduce)').matches,
  send:()=>control(),
  look:(x,y)=>{
    if(!lookAt)lookAt=performance.now();
    dx+=x;dy+=y;
    aim?.moved(lookAt);
    flushLook();
  },
  endDrag:()=>{if(dx||dy)control();drag=null}
});
const screenClock=args.get('clock')||'display';
const guardClock=args.get('wake');
const screenDelay=Math.min(32,Math.max(0,Number(args.get('rest'))||0));
let refreshTicket=false,restTicket=0;
function nextRefresh(ready=false){
  if(refreshTicket)return;
  if(ready&&restTicket&&screenClock==='ready'){clearTimeout(restTicket);restTicket=0}
  if(restTicket)return;
  const queue=()=>{restTicket=0;refreshTicket=true;requestAnimationFrame(refreshLoop)};
  const delay=ready&&screenClock==='ready'?0:screenClock==='ready'?24:screenDelay;
  if(delay&&lastStamp!==null)restTicket=setTimeout(queue,delay);
  else queue();
}
let hw=args.get('decode')==='soft'?'prefer-software':args.get('decode')==='gpu'?'prefer-hardware':undefined;
let trialSoftware=false,attemptedSoftware=false;
let cropDeadline=0,cropPending=false;
let multi=args.get('paths')==='2';
const initialCount=Number(args.get('bands'));
const validCount=n=>Number.isSafeInteger(n)&&n>=2&&n<=24;
// Old shared links embedded their contemporary CPU layout. A normal
// flight follows the current fleet. Preserve explicit experiments, the
// single-stream opt-out and manual choices made in the control panel.
const fixedCount=bench||args.get('lockBands')==='1'||args.get('elastic')==='0';
let tileCount=fixedCount&&validCount(initialCount)?initialCount:0;
if(tileCount)multi=false;
let elastic=!multi&&args.get('elastic')!=='0'&&!(args.has('bands')&&initialCount<=1);
let autoRegions=elastic&&!tileCount;
// An explicit single path is a user choice. Remember only a transient fallback.
// A transient outage may suppress both video paths. Never require either one to recover first.
const allowRegionReturn=args.get('regionReturn')!=='0';
let regionReturn=null;
const regionalWait=allowRegionReturn?8000:0,arrivalWait=allowRegionReturn?12000:0;
// A picture that is still being drawn is not a dead stream. While the gateway answers our echo and the newest picture has
// not arrived whole, wait past the gateway's own 15 s clock for lost orders before throwing it away. 0: always 8 s, as before.
const regionPatience=allowRegionReturn?Math.min(30000,Math.max(0,Number(args.get('regionPatience')??17000)||0)):0;
const probeWait=n=>Math.min(30000,5000*2**Math.min(3,n));
const topology=()=>({elastic:elastic&&!multi,bands:autoRegions?0:tileCount,paths:multi?2:1});
let tileStats=()=>null,regionStats=()=>null;
let between=null;      // moves the newest drawn pictures to where the player looks now (tiles.js, periBetween); never beside aim, which does the same with one bigger picture
const regionEvents=[];
// Why the strips were started anew, [ms, reason, ms since the last shown picture]; outlives a reconnect.
const restartLog=[];
// Only an explicitly fixed layout should survive the region toggle.
let preferredBands=tileCount,bandSource=tileCount?1:0,prepareDelivery=()=>{};
const option=(key,values)=>values.includes(args.get(key))?args.get(key):values[0];
const flags=Object.freeze({
  pace:option('pace',allowVideo?['eager','phase','adaptive','latest']:transfer?['phase','adaptive','latest','eager']:['adaptive','phase','latest','eager']),
  input:option('input',['fast','legacy']),
  ack:option('ack',['decode','display']),
  delta:typeof window.periDecodeJPEG==='function' && args.get('delta')!=='0',
  reuse:args.get('reuse')!=='0'
});
const rawPointer=flags.input==='fast' && args.get('raw')!=='0' &&
  window.isSecureContext && 'onpointerrawupdate' in window;
const shortPulse=flags.input==='fast' && args.get('pulse')!=='0';
let previousVX=0,previousVY=0;
const capabilities={lateStrips:1,merge:true,reuse:flags.reuse,...(flags.delta?{delta:1}:{})};
if(location.protocol==='https:'){capabilities.handoff=1;capabilities.recovery=1}
if(aim)capabilities.guard=aimLevel;
else if(composition!=='layers'&&args.get('moving')!=='0')capabilities.movingColumns=1;
if(capabilities.movingColumns&&args.get('shape')!=='0')capabilities.resizeRegions=1;
if(capabilities.resizeRegions&&args.get('balance')!=='0')capabilities.resizeTwelve=1;
if(capabilities.resizeTwelve&&args.get('half')!=='0')capabilities.halfMotion=1;
if(capabilities.resizeTwelve&&args.get('balance24')!=='0')capabilities.resizeTwentyFour=1;
// How many machines draw this pilot's view: a minimum and a maximum from 1 to 128. The gateway announces it, checks it and
// says how many it has and how many really gave pixels. Without that announcement the controls stay hidden and nothing changes.
function bindMachines(transmit){
  const root=document.getElementById('vmChoice');
  if(!root)return null;
  const TOP=128,store='peri-machines',get=id=>document.getElementById(id);
  const slide=[get('vmMin'),get('vmMax')],type=[get('vmMinCount'),get('vmMaxCount')],note=get('vmNote');
  const valid=v=>Array.isArray(v)&&v.length===2&&v.every(x=>Number.isInteger(x)&&x>=1&&x<=TOP)&&v[0]<=v[1];
  let choice=null,told=null,timer=0;
  try{const v=JSON.parse(localStorage.getItem(store));if(valid(v))choice=v}catch{}
  function show(){
    const auto=valid(told?.auto)?told.auto:null,v=choice??auto??[1,TOP];
    for(const i of [0,1]){
      slide[i].value=v[i];
      if(document.activeElement!==type[i])type[i].value=v[i];
    }
    root.toggleAttribute('data-auto',!choice);
    if(!told)return;
    const have=told.have,n=real(),parts=[(told.connected??have)+' connected, '+(n===null?'number drawing not known':n+' drawing now')];
    if(!choice){const all=told.connected||have;parts.push(auto?'automatic, up to '+Math.min(auto[1],all)+' of '+all:'automatic');if(auto)parts.push('Min and Max can be set from 1 to '+TOP)}
    else if(Math.min(choice[1],have)<told.strips)parts.push('in strips');
    const line=parts.join(' · ');
    if(note.textContent!==line)note.textContent=line;
  }
  // The gateway's number, 0 included; null = not known (an older gateway does not say so: there 0 means none yet).
  const real=()=>told&&(told.known??told.drew>0)?told.drew:null;
  function tell(){timer=0;transmit(choice??0)}
  function set(next,now=false){
    choice=next;
    try{if(next)localStorage.setItem(store,JSON.stringify(next));else localStorage.removeItem(store)}catch{}
    show();
    // While a control is dragged, at most one message every 120 ms, and always the last value.
    if(now){clearTimeout(timer);tell()}else timer||=setTimeout(tell,120);
  }
  function move(i,x){
    if(!Number.isFinite(x))return;
    const v=[...(choice??[1,TOP])];
    v[i]=Math.max(1,Math.min(TOP,Math.round(x)));
    if(v[0]>v[1])v[1-i]=v[i];
    set(v);
  }
  for(const i of [0,1]){
    slide[i].addEventListener('input',()=>move(i,+slide[i].value));
    // A number counts once it is finished: 12 must not pass through 1.
    type[i].addEventListener('change',()=>{if(type[i].value!=='')move(i,+type[i].value);type[i].value=(choice??[1,TOP])[i]});
    type[i].addEventListener('blur',show);
  }
  get('vmAuto').addEventListener('click',()=>set(null,true));
  // Keys for the controls must not steer or jump. All other flight keys keep working beside the sliders.
  const mine=/^(Arrow|Page|Home$|End$)/,typing=/^(Digit|Numpad|Arrow|Backspace$|Delete$|Enter$|Minus$|Period$|Home$|End$)/;
  root.addEventListener('keydown',event=>{
    const number=event.target.type==='number';
    if(event.target.type==='range'?mine.test(event.code):number&&typing.test(event.code))event.stopPropagation();
    if(!number||event.code!=='Enter'&&event.code!=='NumpadEnter')return;
    if(event.target.value!=='')move(type.indexOf(event.target),+event.target.value);      // also when the number is the one already shown
    event.target.blur();
  });
  // After the mouse or a finger the next flight key belongs to the flight again.
  for(const s of slide)s.addEventListener('pointerup',()=>setTimeout(()=>s.blur()));
  show();
  return {
    value:()=>choice??0,
    drew:real,
    have:()=>told?.connected||told?.have||0,
    cores:()=>Number.isSafeInteger(told?.vcpu)&&told.vcpu>0?told.vcpu:0,
    receive(m){
      if(!m||![m.have,m.drew,m.strips].every(x=>Number.isSafeInteger(x)&&x>=0)||!m.have){told=null;root.hidden=true;return}
      told=m;root.hidden=false;show();
      if(!pinned&&data?.elastic&&!$('allocation').hidden)text($('quota'),(real()??data.elastic.active)+' / '+(told.connected||told.have));
      if(!pinned&&data?.workers)headline(data);
    },
    clear(){told=null;root.hidden=true}
  };
}
const machines=bindMachines(value=>{
  capabilities.vms=value;
  // During a handover the gateway takes no messages, and it can freeze before its held notification arrives.
  const offer=flightOffer??flightChange;
  if(offer&&!offer.network)offer.vmChanged=true;
  send({vms:value});
});
if(machines)capabilities.vms=machines.value();
// The frame names only the owners of strips; the gateway tells how many machines really drew it. Pinned frames keep their own count.
const really=()=>pinned?null:machines?.drew()??null,drawing=own=>really()??own;
function headline(f){
  const n=drawing(f.workers.length),cores=really()!==null&&n!==f.workers.length?machines.cores():f.workers.reduce((n,w)=>n+w.cores,0);
  text($('summary'),'Boat · '+n+(n===1?' VM · ':' VMs · ')+cores+' vCPU');
}
if(args.get('mux')!=='0')capabilities.regionMux=1;
if(args.get('banks')!=='0')capabilities.cameraBanks=2;
if(args.get('egress')==='1'&&capabilities.regionMux)capabilities.toWorker=1;
if(window.periMeta?.version===1&&args.get('metadata')!=='0')capabilities.metadata=1;
let metadataErrors=0;
// The gateway joins the strips itself and sends whole pictures (video.js). The older one sends every strip on its own (tiles.js).
const isWhole=f=>f?.config!==undefined;
const isAVC=f=>f?.codec==='h264'||/^avc1\./i.test(f?.codec);
const codecLabel=f=>isAVC(f)?'H.264':f?.delta?'JPEG · delta':f?.merged?'JPEG · merged':'JPEG · strips';
const clamp=(x,lo,hi)=>Math.max(lo,Math.min(x,hi));
const rounded=x=>Number.isFinite(x)?Math.round(10*x)/10:null;
const percentile=(xs,p)=>{
  if(!xs.length) return null;
  const sorted=xs.slice().sort((a,b)=>a-b);
  return sorted[Math.max(0,Math.ceil(sorted.length*p)-1)];
};
function remember(list,item,capacity){
  list.push(item);
  if(list.length>capacity) list.shift();
}
const inputClock=new Float64Array(4096);
const samples=[],ticks=[],inputs=[],history=[],pendingInputs=[],commands=[];
let seq=0, received=0, decoded=0, displayed=0, reused=0, drops=0, shown=0;
let recent=null,lastDraw=null,lastPaint=0,lastCallback=0,lastStamp=null,lastImageStamp=null;
let canAVC=false, decoderFailure=false, resetStream=()=>{}, presentReady=()=>{};
let avcFaults=0,avcReason='pending';
function streamStatus(){
  const region=regionStats();
  const bandMode=({request:1,opening:1,ready:2,decoding:2,refreshing:2,active:3,retrying:4,fallback:5})[region?.phase]||0;
  return {avc:decoderFailure?3:!canAVC?0:hw==='prefer-software'?2:1,avcFaults,
    bandMode,bandChoice:autoRegions?0:tileCount?bandSource:3,bandCount:data?.shard?.count||0,bandRetries:(region?.linkRetries||0)+(region?.retries||0),bandWhy:restartLog.length?restartLog:null,
    elastic:Number(elastic&&!multi)};
}
let streamPreference='auto',lastEventSeq=0,lastControl=-Infinity,lastLook=-Infinity;
let lastAck=0,lastAckTime=-Infinity,ackTimer=0,lookTimer=0,lookAt=0,media=0,pageOwn=0;      // pageOwn: ms from the last strip of a picture being here to the picture being whole, the page's own work without the way
let lastRx=0,ping=null,refresh=1000/60,summary=null,lastWasReuse=false,stallReported=false;
// A complete regional image may outlive its WebSocket and its decoder.
// Transfer ownership only after the next surface has actually mounted.
let retireRegion=null;
function regionalFront(next){
  if(retireRegion===next)return;
  const previous=retireRegion;
  retireRegion=next;
  previous?.();
}
let beforeReconnect=0,connections=0;
let shotSeq=0,lastCamera=null;
let tickDisplay=0;
const clockAge=(s,now)=>s>0 && s<=seq && seq-s<inputClock.length ? now-inputClock[s%inputClock.length] : null;
const stats=()=>{
  const s=samples.at(-1);
  return {
    received, decoded, displayed, reused, drops, fps, frame:s?.frame, batch:s?.batch, seq:s?.seq,
    stateFrame:data?.frame, stateSeq:data?.seq, codec:codecLabel(data), mbps:megabits,
    bytes:s?.bytes, headerBytes:s?.headerBytes,metadata:s?.metadata,metadataErrors,decodeTime:s?.decodeTime,outputTime:s?.outputTime,drawTime:s?.drawTime, displayInterval:s?.displayInterval,
    inputAge:s?.inputAge, width:data?.w, height:data?.h, version:data?.version,
    mode:data?.mode, name:data?.name, me:data?.me, pilotCount:data?data.peers.length+1:0,
    ack,shown,ping,refreshMs:refresh,sourceMs:s?.sourceMs,holdTime:s?.holdTime,pace:flags.pace,flags,blit,blitFallbacks,rawPointer,shortPulse,
    native:data?.native===true,convertTime:s?.convertTime,reconnects:Math.max(0,connections-1),paths:data?.paths||1,acceleration:hw||'default',
    connected:ws?.readyState===1,bench,tiles:tileStats(),video:player?.stats(),regions:regionStats(),avcReason,...streamStatus(),
    allocation:data?.elastic?{...data.elastic}:null,...(aim?{aim:aim.stats()}:{}),...(wantVideo?{video:{...videoStats}}:{})
  };
};
const copyAfter=(list,since)=>structuredClone(since?list.filter(x=>x.at>=since):list);
Object.defineProperty(window,'perihelion',{value:Object.freeze({
  stats, samples:since=>copyAfter(samples,since), current:()=>structuredClone(data),
  ticks:since=>copyAfter(ticks,since), inputs:since=>copyAfter(inputs,since),
  commands:since=>copyAfter(commands,since),
  regionEvents:since=>copyAfter(regionEvents,since),
  summary:()=>structuredClone(summary)
})});
// Inspector history includes repeated JPEG updates. New image samples are
// counted once per animation-frame boundary, never once per received packet.
function record(frame,s){
  if(frame.elastic){
    const previous=history.at(-1)?.frame;
    if(bench)s.elastic=frame.elastic;
    if(frame.shard&&previous?.shard?.run===frame.shard.run){
      for(const [i,row] of frame.strips.entries()){
        const old=previous.strips[i];
        if(old&&old.y===row.y&&old.h===row.h&&old.x===row.x&&old.w===row.w&&old.worker!==row.worker)
          (s.moved??=[]).push({i,y:row.y,h:row.h,...(row.w!=null?{x:row.x,w:row.w}:null),from:old.worker,to:row.worker});
      }
    }
  }
  const entry={frame,s,fps,megabits};
  remember(history,entry,128);
  return entry;
}
// delivery-timing:begin
// Where did a late picture wait? Pure arithmetic on numbers passed in: no
// clock, DOM or network. frame.t and frame.ms are both on the gateway clock,
// so received-(t+ms) is delivery time plus one unknown clock offset. The
// lowest recent value is that offset. It may rise by 100 ppm, which follows
// clock drift without absorbing a standing queue. frame.t is a 120 Hz tick,
// so one sample carries up to 8.4 ms of rounding.
function deliveryTimer(){
  const size=4096,lags=new Float64Array(size),leak=1e-4,queued=20,late=50,freeze=50;
  let base,seen,lastArrival,count,busyBytes,busyMs,tickAt,stallUntil,stalled;
  let pace,render,delivery,decode,display,R,L,D,P;
  const window=()=>{count=busyBytes=busyMs=R=L=D=P=0};
  function reset(){
    base=seen=lastArrival=tickAt=pace=NaN;
    stallUntil=-Infinity;stalled=render=delivery=decode=display=0;
    window();
  }
  reset();
  return {
    reset,
    // One call per animation callback. A long silence means the page was
    // frozen, and packets handled just after it only look late.
    tick(now){
      if(now-tickAt>freeze){stalled+=now-tickAt;stallUntil=now+freeze}
      tickAt=now;
    },
    // One call per received tile, in arrival order. Two camera banks can
    // interleave freely, because each tile carries its own camera time.
    sample(received,t,ms,bytes){
      const gap=received-lastArrival;
      lastArrival=received;
      const raw=received-t*1000-ms;
      if(!(raw-raw===0)||received<=stallUntil||received-tickAt>freeze)return;
      const floor=base+leak*(received-seen);
      base=floor<raw?floor:raw;
      seen=received;
      const lag=raw-base;
      lags[count++%size]=lag;
      // This tile was already queued when the previous one arrived, so the
      // path was delivering throughout the gap between them.
      if(lag>queued&&lag>=gap){busyBytes+=bytes;busyMs+=gap}
    },
    // One call per new picture shown. The last tile to arrive decided when
    // it could be shown, so its four waits add up to the whole delay.
    shown(now,interval,frame,receivedAt,readyAt){
      const frozen=stalled;
      stalled=0;
      let received=receivedAt,ms=frame.ms;
      const shards=frame.shards;
      if(shards)for(let i=0;i<shards.length;i++){
        const s=shards[i];
        if(!i||s.receivedAt>received){received=s.receivedAt;ms=s.serverMs}
      }
      const isLate=interval>late;
      if(isLate&&frozen*2>=interval){P++;return}
      const l=Math.max(0,received-frame.t*1000-ms-base),d=readyAt-received,p=now-readyAt;
      const sum=ms+l+d+p;
      if(frame.native!==true||frame.egress!=null||!(sum-sum===0))return;
      if(pace!==pace){pace=interval;render=ms;delivery=l;decode=d;display=p}
      if(isLate){
        let r1=ms,l1=l,d1=d,p1=p;
        if(interval>1.5*pace){
          // A sudden gap: look for the wait that grew.
          const r2=ms-render,l2=l-delivery,d2=d-decode,p2=p-display;
          if(Math.max(r2,l2,d2,p2)>=.25*(interval-pace)){r1=r2;l1=l2;d1=d2;p1=p2}
        }
        // Otherwise it is steadily slow: take the longest wait.
        if(r1>=l1&&r1>=d1&&r1>=p1)R++;
        else if(l1>=d1&&l1>=p1)L++;
        else if(d1>=p1)D++;
        else P++;
      }
      pace+=.1*(interval-pace);render+=.1*(ms-render);delivery+=.1*(l-delivery);
      decode+=.1*(d-decode);display+=.1*(p-display);
    },
    // Once a second. Absent fields mean "not measured", never zero.
    flush(out){
      const n=Math.min(count,size);
      if(n){
        const sorted=lags.subarray(0,n).sort();
        out.lag50=Math.round(10*sorted[Math.floor(.5*(n-1))])/10;
        out.lag95=Math.round(10*sorted[Math.ceil(.95*(n-1))])/10;
      }
      if(busyMs>=20)out.busyMbps=Math.round(.08*busyBytes/busyMs)/10;
      out.lateR=R;out.lateL=L;out.lateD=D;out.lateP=P;
      window();
      return out;
    }
  };
}
// delivery-timing:end
// Numeric scene for telemetry: 20 x (world + 1) + flight mode, 0 if unknown.
// Append new modes at the end so that saved codes keep their meaning.
const sceneModes=['rail','terminal','cabin','horizon','habitat','kestrel','manual','approach','orbit','surface','descent','ring','rendezvous','formation'];
const sceneCode=f=>f?20*(Number.isInteger(f.near)&&f.near>=0&&f.near<50?f.near+1:0)+sceneModes.indexOf(f.mode)+1:0;
const timing=deliveryTimer();
function newWindow(now){
  return {start:now,rx:0,bytes:0,shown:0,gaps:[],rxGaps:[],ages:[],decode:[],holds:[],raf:[],
    arrivals:[],links:[],codecs:[],compositions:[],outputs:[],presents:[],draws:[],
    stalls:0,initialDrops:drops,initialReuse:reused};
}
let period=newWindow(performance.now());
function report(){
  if(!ws||ws.readyState!==1||document.hidden) return;
  const now=performance.now(),b=period,span=now-b.start;
  if(span<500) return;
  const rate=n=>rounded(1000*n/span);
  const p95=xs=>rounded(percentile(xs,.95));
  const ongoing=lastPaint&&!lastWasReuse?now-lastPaint:0;
  summary={span:Math.round(span),rx:rate(b.rx),fps:rate(b.shown),mbps:rounded(.008*b.bytes/span),
    rafMs:rounded(percentile(b.raf,.5)),gap95:p95(b.gaps),gapMax:rounded(Math.max(ongoing,...b.gaps)),
    stalls:b.stalls,age95:p95(b.ages),decode95:p95(b.decode),hold95:p95(b.holds),
    arrival95:p95(b.arrivals),link95:p95(b.links),codec95:p95(b.codecs),
    compose95:p95(b.compositions),output95:p95(b.outputs),present95:p95(b.presents),draw95:p95(b.draws),
    drops:drops-b.initialDrops,reused:reused-b.initialReuse,pace:flags.pace,ping:rounded(ping),
    rx95:p95(b.rxGaps),rxMax:rounded(Math.max(lastRx?now-lastRx:0,...b.rxGaps)),...streamStatus()};
  timing.flush(summary);summary.scene=sceneCode(data);
  // Measure the stable viewport, never the source bitmap or the whole monitor.
  const rect=scene.getBoundingClientRect(),scale=window.devicePixelRatio||1;
  summary.drawWidth=Math.round(rect.width*scale);
  summary.drawHeight=Math.round(rect.height*scale);
  megabits=summary.mbps;
  period=newWindow(now);
  send({client:summary,ping:now});
}
function measureRx(time,bytes){
  const gap=lastRx?time-lastRx:0;
  if(lastRx) period.rxGaps.push(gap);
  lastRx=time;
  period.rx++;period.bytes+=bytes;
  return gap;
}
function markPresented(now,stamp){
  const s=recent;
  s.at=now;
  s.presentTime=now-s.readyAt;
  period.presents.push(s.presentTime);
  period.draws.push(s.drawTime);
  s.rafAt=stamp;
  s.rafInterval=lastImageStamp===null?0:stamp-lastImageStamp;
  s.reconnected=!!beforeReconnect;
  s.displayInterval=lastPaint?now-lastPaint:beforeReconnect?now-beforeReconnect:0;
  beforeReconnect=0;
  s.inputAge=clockAge(s.seq,now);
  s.afterStatic=lastWasReuse;
  s.cameraInterval=lastCamera===null?0:s.captureMs-lastCamera;
  lastCamera=s.captureMs;
  lastImageStamp=stamp;
  shown=s.frame;shotSeq=s.seq;
  if(flags.ack==='display'&&!s.path) acknowledge(shown);
  if(!lastWasReuse && (lastPaint||s.reconnected)){
    period.gaps.push(s.displayInterval);
    if(!stallReported&&s.displayInterval>40) period.stalls++;
    if(lastPaint&&data)timing.shown(now,s.displayInterval,data,s.receivedAt,s.readyAt);
  }
  if(s.inputAge!==null) period.ages.push(s.inputAge);
  period.holds.push(s.holdTime);
  period.shown++;
  stallReported=false;lastWasReuse=!!data?.same;
  lastPaint=now;
  displayed++;
  // Resolve each actual input edge on the first presented camera snapshot
  // containing it. Heartbeat age is a different measurement.
  while(pendingInputs.length&&pendingInputs[0].seq<=s.seq){
    const entry=pendingInputs.shift();
    remember(inputs,{...entry,at:now,frame:s.frame,latency:now-entry.eventAt,afterSend:now-entry.sentAt,
      ...(s.blit==='video'?{presentedAt:s.presentedAt,compositorLatency:s.presentedAt-entry.eventAt}:{} )},bench?12000:600);
  }
  remember(samples,s,bench?12000:600);
  renewal?.see(data);
  let first=samples.length-1;
  while(first>0 && samples[first].displayInterval>0 && now-samples[first-1].at<1000) first--;
  fps=now>samples[first].at?1000*(samples.length-first-1)/(now-samples[first].at):0;
  if(lastDraw){
    lastDraw.fps=fps;
    // Keep a pinned response after the input ring has rolled over. Do not
    // change the historical sample, stats or report payloads.
    lastDraw.response=inputs.at(-1);
    if(inspecting)queueInspector();
  }
}
function clearClock(){
  cancelInspector();
  if(keepMeter)$('flightMeter').hidden=true;
  aim?.reset();
  between?.reset();
  lastPaint=lastRx=lastCallback=0;
  tickDisplay=displayed;
  lastStamp=lastImageStamp=lastCamera=null;
  lastWasReuse=stallReported=false;
  recent=lastDraw=summary=null;
  fps=0;
  pendingInputs.length=0;
  period=newWindow(performance.now());
  timing.reset();
}
function refreshLoop(stamp){
  refreshTicket=false;
  nextRefresh();
  if(document.hidden||!ws||ws.readyState!==1||!connections) return;
  const start=performance.now();
  const gap=lastStamp===null?0:stamp-lastStamp, callbackGap=lastCallback?start-lastCallback:0;
  lastStamp=stamp;lastCallback=start;
  timing.tick(start);
  if(gap>0){
    period.raf.push(gap);
    const tracking=flags.pace==='phase';
    if(period.raf.length%(tracking?3:12)===0){
      // Follow changing display modes without interpreting one missed
      // callback as a new refresh rate.
      const base=tracking?percentile(period.raf.slice(-6),.4):percentile(period.raf,.25);
      if(base>=3 && base<=50) refresh=base;
    }
  }
  zoom?.frame(start);
  if((dx||dy)&&flags.input==='fast') flushLook();
  // rVFC is independent of requestAnimationFrame. Attribute its callbacks
  // to the next tick without adding a second presentation.
  const before=tickDisplay;
  presentReady(stamp,start);
  if(aim?.paint(dx,dy,false)&&data&&!$('hud').hidden)project(data);
  between?.keys(start,k=>keys.has(k));
  if(between?.paint(start,dx,dy)&&data&&!$('hud').hidden)project(data);
  if(screenClock==='ready'&&presentReady.hasMore?.())nextRefresh(true);
  if(recent && !recent.at) markPresented(performance.now(),stamp);
  const now=performance.now();
  const idle=lastPaint?now-lastPaint:0;
  if(idle>40&&!stallReported&&!lastWasReuse){
    period.stalls++;stallReported=true;
  }
  // The estimator resets after a reconnect, the measured timeline does
  // not. Preserve the actual timestamp delta across those boundaries.
  const measured=ticks.length?stamp-ticks[ticks.length-1].stamp:0;
  remember(ticks,{at:now,stamp,gap:measured,callbackGap,work:now-start,fresh:before!==displayed,
    frame:shown,stateFrame:data?.frame,seq:shotSeq,inputAge:clockAge(shotSeq,now),
    ...(bench&&aim?{aim:aim.stats()}:{}),
    ...(trackView&&data?{rendered:data.forward,facing:(aim?.camera(data)||data).forward,pending:[dx,dy]}:{}),
    imageAge:idle,static:lastWasReuse,rxGap:lastRx?now-lastRx:0},bench?12000:600);
  tickDisplay=displayed;
}
// Send true control transitions immediately. A decoded-frame acknowledgement
// may release a server slot without inventing a new control sequence.
function control(kind='',eventAt=0,action=null){
  if(flightChange||!ws||ws.readyState!==1||document.hidden) return;
  const now=performance.now(),look=!!(dx||dy);
  const at=eventAt||lookAt||now;
  const validTime=at<=now && now-at<5000?at:now;
  seq++;
  inputClock[seq%inputClock.length]=now;
  const m={ack,shown,media,pageOwn,seq,dx,dy,level:$('level').getAttribute('aria-pressed')==='true',keys:[...new Set([...keys,...joystick,...pushes.values()])]};
  if(look && flags.input==='fast'){
    const gap=now-lastLook,span=clamp(gap,8,25);
    m.lookMs=span;
    if(shortPulse){
      // Preserve the full interval of a steady pan. As the hand accelerates
      // or eases off, shorten only the time to apply confirmed movement.
      const vx=dx/span,vy=dy/span;
      const speed=Math.hypot(vx,vy),prior=Math.hypot(previousVX,previousVY);
      if(gap>=40 || vx*previousVX+vy*previousVY<-.5*speed*prior){
        m.lookEdge=true;
        m.lookMs=8;
      }else{
        // Ignore small changes in sample timing and pixel rounding.
        const change=Math.hypot(vx-previousVX,vy-previousVY)/Math.max(.0002,speed,prior);
        m.lookMs=Math.max(8,span*(1-.625*clamp((change-.25)*2.5,0,1)));
      }
      previousVX=vx;previousVY=vy;
    }
  }
  if(action) Object.assign(m,action);
  if(zoom){
    if(kind==='travel') zoom.lower();
    Object.assign(m,zoom.message());
  }
  if(kind||look){
    if(kind || now-lastLook>65) lastEventSeq=seq;
    const edge={kind:kind||'look',seq,eventAt:validTime,sentAt:now,epoch:connections};
    remember(pendingInputs,edge,1024);
    if(bench) remember(commands,{...edge,at:now,...(trackView?{dx,dy}:{})},12000);
  }
  if(look) lastLook=now;
  if(look){aim?.input(seq,dx,dy);between?.input(seq,dx,dy)}
  lastAck=ack;lastAckTime=lastControl=now;
  clearTimeout(ackTimer);ackTimer=0;
  clearTimeout(lookTimer);lookTimer=0;
  dx=dy=lookAt=0;
  send(m);
}
function acknowledge(frame){
  ack=Math.max(frame,ack);
  if(flags.input==='legacy'||lastAck>=ack||ackTimer) return;
  const delay=1000/120-(performance.now()-lastAckTime);
  if(delay>.25){
    ackTimer=setTimeout(()=>{ackTimer=0;acknowledge(ack)},Math.ceil(delay));
    return;
  }
  lastAck=ack;lastAckTime=performance.now();
  if(lastAckTime-lastControl>=16 && (!(dx||dy)||lastAckTime-lastLook>=8)) control();
  else send({ack,shown,media,pageOwn});
}
function flushLook(){
  if(!(dx||dy)||flags.input==='legacy') return;
  const delay=1000/120-(performance.now()-lastLook);
  if(delay<=.25) control();
  else if(!lookTimer) lookTimer=setTimeout(()=>{lookTimer=0;flushLook()},Math.ceil(delay));
}
function status(s){
  if($('status').hidden!==!s) $('status').hidden=!s;
  if(s){
    $('status').classList.toggle('recover',!!data);
    text($('status').lastElementChild,s);
  }
}
// All visible scene pixels come from the cluster. Both codecs use the same
// camera metadata and the same full-resolution canvas. No local ray tracing.
async function supportsAVC(preference,codedWidth=1920,codedHeight=1080,codec='avc1.42C02A'){
  if(!window.isSecureContext || !window.VideoDecoder || !window.EncodedVideoChunk) return false;
  try{
    const result=await VideoDecoder.isConfigSupported({
      codec,codedWidth,codedHeight,optimizeForLatency:true,...(preference?{hardwareAcceleration:preference}:{})
    });
    return result.supported;
  }catch{return false}
}
// Count decoder work on the critical path of an actual complete picture.
// Slow worker replies and early decodes hidden by transport do not qualify.
// Ignore the first twelve pictures of each generation and require several
// independent stalls before trying a different decoder preference.
function decoderPressure(){
  let generation,seen=0,last=0;
  const recent=[];
  return (packet,now)=>{
    const bands=packet.frame.shards,run=packet.frame.shard.run;
    if(run!==generation||now-last>1800){
      generation=run;seen=0;recent.length=0;
    }
    last=now;
    if(++seen<=12||!Array.isArray(bands)||bands.length<8)return false;
    const limit=packet.lastReceivedAt+20;
    const stalled=bands.some(b=>!b.key&&b.decodedAt>=limit&&b.codecMs>=32);
    recent.push(stalled?now:0);
    if(recent.length>12)recent.shift();
    return stalled&&recent.filter(t=>t&&now-t<2000).length>=3;
  };
}
function connect(){
  if(leaving||parked)return;
  if(flightChange&&Date.now()>=flightChange.until){
    flightChange=null;
    toast('Flight recovery expired');
  }
  const recovering=!!flightChange,returning=!!flightChange?.network;
  const socket=new WebSocket((location.protocol==='https:'?'wss://':'ws://')+location.host+(returning?'/return':recovering?'/resume':'/ws'));
  ws=socket;
  ws.binaryType='arraybuffer';
  let active=0, pending=null, done=0, epoch=0, jpegSource=null;
  let sink=null;
  const converting=new Set();
  let deferred=null;
  let kind='', lastRequest=-Infinity,poll=0,side=null,softwareDeadline=0;
  const channels=[0,1].map(()=>({video:null,profile:'',resets:0,waiting:new Map()}));
  const current=(packet,instance)=>channels[packet.frame.path||0].video===instance;
  let lastReady=0,sourceMs=1000/60,previousTime=null,jitter=0,assembly=null,baseDelay=null;
  const ready=[], sourceDeltas=[];
  let shownAtFault=-1;
  player?.use({
    key:requestKey,
    // One fault costs a key picture. Only a decoder that shows nothing in between is given up.
    failed(reason){
      const {shown}=player.stats();
      if(shown===shownAtFault)return fallback(reason);
      shownAtFault=shown;player.restart();requestKey();
    },
    decoded(packet,time){
      decoded++;
      period.decode.push(time-packet.started);period.codecs.push(packet.codecMs);period.compositions.push(0);
      media=rounded(time-packet.receivedAt);pageOwn=media;
      if(lastReady)jitter=.87*jitter+.13*Math.min(45,Math.abs(time-lastReady-sourceMs));
      lastReady=time;
    }
  });
  let lastEcho=0,wave={run:null,frame:0,seen:new Set(),whole:0,at:0};
  let regionRun=null,regionLinks=0,regionBands=0,firstRegion=0,regionDeadline=0,regionBurst=0,regionSince=0;
  const region={phase:'off',attempts:0,retries:0,linkRetries:0,opened:0,reason:null,confirmed:false};
  const retryMs=[100,340,900];
  let firstDisplayCount=0,unanswered=0;
  const links=new Map();
  // A lost direct path can be replaced while its exact outstanding prefix
  // travels on the primary channel. A late close on a retired socket must
  // not trigger a new attempt on its replacement.
  let bridge=null;
  function replacePath(offer){
    if(!bridge||!offer||!region.confirmed||regionRun!==offer.run||
       offer.serial!==bridge.serial+1||offer.serial>4||
       typeof offer.ticket!=='string'||!Number.isInteger(offer.index)||
       offer.index<1||offer.index>=bridge.n)return;
    const index=offer.index,old=bridge.byIndex.get(index);
    bridge.serial=offer.serial;
    bridge.pending=true;
    if(old){
      clearTimeout(links.get(old));
      links.delete(old);
      bridge.byIndex.delete(index);
      old.onopen=old.onclose=old.onerror=old.onmessage=null;
      old.close();
      region.opened--;
    }
    region.linkRetries++;
    regionEvent('bridge',{index,serial:offer.serial});
    openBand(index,offer.ticket,false,true);
  }

  let repair=null,alignedRun=null;
  // Optional return-path trial. Attach the latest per-chain positions to a
  // control or complete-frame ACK already going out. Never defer that ACK,
  // any key transition or a pointer impulse to wait for a receipt.
  collectReceipts=m=>{
    const r=repair;
    if(!r?.coalesce||!r.timer||!r.stats.open||socket!==ws)return;
    clearTimeout(r.timer);r.timer=0;
    m.rr=regionRun;
    m.receipts=progress(r);
    r.stats.reports++;r.stats.combined++;
  };
  function progress(r){
    if(!r.feedback)return r.positions;
    // A copy waiting for an AVC predecessor can still become useful.
    // Report its outcome and its count together so the gateway never
    // sees more new successes than newly resolved copies.
    let resolved=r.stats.received;
    if(r.stats.queued)for(const chain of r.pending||[])for(const item of chain.values()){
      if(item.copy)resolved--;
    }
    return [...r.positions,r.stats.useful,resolved];
  }
  let emitters;
  regionStats=()=>({...region,automatic:autoRegions,requested:tileCount,run:regionRun,channels:regionLinks,
    egress:emitters?{size:emitters.links.length,opened:emitters.ready,packets:emitters.count,
        bytes:emitters.bytes,late:emitters.late,byWorker:{...emitters.meter}}:undefined,
    repair:repair?{...repair.stats}:undefined});
  function regionEvent(event,extra){
    // Keep diagnostics on the QA page only. No endpoint, ticket or error text.
    if(bench)remember(regionEvents,{at:rounded(performance.now()),epoch:connections,event,
      count:tileCount,run:regionRun,...extra},64);
  }
  // A single gateway-notified cold city camera can exceed the ordinary
  // stall timer. Never reset decoder references only for this known wait.
  // This guard cannot complete a camera, send an ACK, or extend itself.
  let cityFrame=0,cityUntil=0,cityAfter=0;
  function cityNotice(c,now){
    if(cityFrame||done<cityAfter||!region.confirmed||regionRun===null||c.run!==regionRun||
       document.hidden||regionBands!==12&&regionBands!==24||
       region.phase!=='active'&&region.phase!=='ready'&&region.phase!=='decoding'||
       !Number.isSafeInteger(c.frame)||c.frame<=done||
       !Number.isSafeInteger(c.ms)||c.ms<1||c.ms>10000)return;
    cityAfter=cityFrame=c.frame;
    cityUntil=now+c.ms;
    regionEvent('cityOpening',{frame:c.frame,ms:c.ms});
  }
  function cityEnd(event,frame){
    if(!cityFrame)return;
    regionEvent(event,{frame:cityFrame,complete:frame});
    cityFrame=cityUntil=0;
  }
  // Still worth waiting for: the main link answered within 3 s and no picture newer than the shown one is complete here.
  // A complete picture that does not appear is a decoder fault and keeps the short limit, counted from its completion.
  function regionLimit(now){
    if(!regionPatience||now-Math.max(lastEcho,wave.at)>3000)return regionalWait||2600;
    if(wave.run===regionRun&&wave.whole>lastDisplay)return Math.min(regionPatience+regionalWait,wave.whole-lastDisplay+regionalWait);
    return Math.max(regionalWait,regionPatience);
  }
  function noteShard(run,index,frame,now){
    wave.at=now;
    // whole: when the FIRST complete picture since the last shown one arrived. A newer picture must not clear it.
    if(run!==wave.run||wave.whole<=lastDisplay)wave.whole=0;
    if(run!==wave.run||frame>wave.frame){wave.run=run;wave.frame=frame;wave.seen.clear()}
    if(frame===wave.frame){wave.seen.add(index);if(!wave.whole&&wave.seen.size===regionBands)wave.whole=now}
  }
  function regionPhase(phase,timeout=0){
    if(cityFrame&&phase==='refreshing')cityEnd('cityCancelled');
    if(phase==='active')firstDisplayCount=displayed;
    region.phase=phase;
    regionSince=performance.now();
    regionDeadline=timeout?regionSince+timeout:0;
  }
  function requestRegions(retry=false){
    region.attempts++;
    if(retry)region.retries++;
    else{regionBurst=unanswered=0;region.reason=null}
    // Older gateways may never offer automatic regions. Keep displaying
    // their whole video until an actual fanout has established a target.
    const initial=!tileCount&&autoRegions&&allowRegionReturn;
    regionPhase('request',tileCount?1800:initial?probeWait(unanswered++):0);
    regionEvent(retry?'retry':'request');
  }
  let manySoftware=false,cropRetried=false;
  let fresh=null,probing=false;
  const pressure=args.get('decode')==='adaptive'?decoderPressure():null;
  async function trySoftware(packet){
    if(attemptedSoftware||probing||hw||!fresh||fresh.active||!repair?.pending||!repair.stats.open||
       !pressure(packet,performance.now()))return;
    const pending=fresh,run=regionRun,media=epoch;
    probing=true;
    try{
      // Check each current coded plane, including its invisible guards.
      // A software preference is a hint, not a decoder identity.
      const planes=new Map();
      for(const b of packet.frame.shards){
        const w=b.w?b.left+b.w+b.right:packet.frame.w,h=b.top+b.h+b.bottom;
        planes.set(w+'x'+h,[w,h]);
      }
      const tests=await Promise.all([...planes.values()].map(([w,h])=>
        supportsAVC('prefer-software',w,h,packet.frame.avc)));
      if(pending!==fresh||run!==regionRun||media!==epoch||hw||!repair?.stats.open||
         attemptedSoftware||socket!==ws)return;
      if(tests.includes(false)){attemptedSoftware=true;return}
      recoverDecoder(true);
    }finally{probing=false}
  }
  function recoverDecoder(software=false){
    if(bridge?.pending||!fresh||fresh.active||fresh.serial>=4||!repair?.pending||multi||document.hidden||
       !tileCount||!region.confirmed||region.phase!=='active'||socket!==ws||
       socket.readyState!==1||performance.now()<fresh.next)return false;
    invalidate();
    if(software){
      attemptedSoftware=trialSoftware=true;
      hw='prefer-software';
      tiles.setAcceleration(hw);
      regionEvent('software',{reason:'decoderPressure'});
    }
    // invalidate frees staged pictures and decoder generations, retaining
    // the most recently displayed surface. Transport receipts remain wire
    // receipts. Only a new, presented camera can release a display credit.
    kind='bands';
    fresh.active=true;
    fresh.serial++;
    fresh.frame=0;fresh.started=new Set();
    fresh.next=performance.now()+2600;
    for(const pending of repair.pending)pending.clear();
    repair.held=0;
    repair.stats.queued=0;
    regionPhase('refreshing',arrivalWait||1650);
    regionEvent('keyRequest',{serial:fresh.serial});
    send({keyframe:true,refresh:{run:regionRun,serial:fresh.serial}});
    return true;
  }
  function isFreshStart(frame){
    if(!fresh?.active||!frame?.shard)return false;
    const {index,refresh}=frame.shard;
    if(fresh.started.has(index)||refresh!==fresh.serial||!frame.key||
       !Number.isSafeInteger(frame.frame)||frame.frame<=done||
       fresh.frame&&fresh.frame!==frame.frame)return false;
    fresh.frame=frame.frame;
    fresh.started.add(index);
    return true;
  }

  function detachBands(){
    if(cityFrame)cityEnd('cityCancelled');
    cityAfter=0;
    fresh=null;
    closeWorkers();
    alignedRun=null;
    regionRun=null;regionLinks=0;regionBands=0;firstRegion=0;
    region.opened=0;region.confirmed=false;
    if(repair){
      clearTimeout(repair.timer);
      clearTimeout(repair.retry);
      const channel=repair.channel;
      channel.onopen=channel.onclose=channel.onerror=channel.onmessage=null;
      channel.close();repair=null;
    }
    for(const [channel,timer] of links){
      clearTimeout(timer);
      channel.onopen=channel.onclose=channel.onerror=channel.onmessage=null;
      channel.close();
    }
    links.clear();bridge=null;
    // Discard pending cameras from the retired generation. reset() keeps
    // the front image until a whole new camera can replace it.
    if(kind==='bands')invalidate();
    if(manySoftware&&trialSoftware){
      trialSoftware=false;
      hw=undefined;
      tiles.setAcceleration(hw);
    }
  }
  function planReturn(reason){
    if(!allowRegionReturn||!tiles||!canAVC||decoderFailure||multi||streamPreference==='jpeg'||
       !['workers','connect','closed','disconnected','joinTimeout','stalled','retired',
         'requestTimeout','openingTimeout','readyTimeout','decodingTimeout','refreshingTimeout','reorderLimit'].includes(reason)){
      regionReturn=null;
      return;
    }
    const tries=regionReturn?.tries||0,wait=[2000,5000,10000,15000,30000][Math.min(tries,4)],now=performance.now();
    regionReturn={tries,reason,automatic:autoRegions,count:tileCount,elastic,
      due:now+wait,latest:now+probeWait(tries),frame:done,at:0,seen:0};
    regionEvent('returnWaiting',{wait,tries,reason});
  }
  function canProbe(){
    return socket===ws&&socket.readyState===1&&socket.bufferedAmount<=65536&&!document.hidden&&
      !leaving&&!flightChange&&tiles&&canAVC&&!decoderFailure&&!multi&&streamPreference!=='jpeg';
  }
  function probeReturn(){
    const p=regionReturn;
    if(!p||region.phase!=='fallback'||!canProbe())return;
    const s=samples.at(-1),now=performance.now();
    // Fast path after three whole AVC pictures. A worker can time out
    // before ANY picture is ready. Never depend on its success to retry.
    if(now<p.latest){
      if(kind!=='h264'||!s||s.epoch!==connections||s.frame!==data?.frame||s.frame<=p.frame||
         !isAVC(data)||data.shard||data.same||!(data.maxBands>=(p.automatic?2:p.count))||
         now-s.at>1000)return;
      if(s.at-p.at>6000)p.seen=0;
      p.frame=s.frame;p.at=s.at;p.seen++;
      if(p.seen<3||now<p.due)return;
    }
    // Keep the full AVC decoder, current front, credits and input intact.
    // The usual receive path owns the changeover on the first new region.
    p.tries++;
    tileCount=p.count;autoRegions=p.automatic;elastic=p.elastic;
    regionBurst=retryMs.length;
    requestRegions(true);
    regionEvent('returnProbe',{tries:p.tries});
    send(topology());
  }
  function recoverRegions(reason,extra){
    if(socket!==ws||socket.readyState!==1||!tileCount||region.phase==='retrying')return;
    if(cropPending){
      // A geometry fault cannot downgrade a shared flight to a single seat.
      regionEvent('interrupted',{reason:'bandCrop'});
      socket.close(4001,'Renew video channels');
      return;
    }
    region.reason=reason;
    restartLog.push([Math.round(performance.now()),reason,Math.round(performance.now()-lastDisplay)]);if(restartLog.length>8)restartLog.shift();
    regionEvent('interrupted',{reason,...extra});
    // A long wait alone cannot refill the burst budget. Only
    // confirmed presentation progress in this active run can do that.
    if(region.phase==='active'&&(allowRegionReturn?
       displayed-firstDisplayCount>=8&&lastPaint-regionSince>=8000:
       performance.now()-regionSince>=8000)){
      regionBurst=0;regionReturn=null;
    }
    detachBands();
    // Only the auxiliary links are renegotiated. Keep the primary socket,
    // player, control sequence, and single-stream video live through retries.
    send({elastic:false,bands:0,paths:1,keyframe:true});
    if(reason!=='bandCrop'&&regionBurst<retryMs.length){
      regionPhase('retrying',retryMs[regionBurst++]);
      return;
    }
    cropPending=false;
    if(reason==='bandCrop'||extra?.crop)cropDeadline=performance.now()+3000;
    regionEvent('fallback',{reason});
    regionPhase('fallback');
    planReturn(reason);
    tileCount=0;elastic=autoRegions=false;
    toast(regionReturn?'Retrying regions automatically. The last complete view stays visible.':
      'Using one video link. Retry regions in the cluster panel.');
  }
  function checkRegions(){
    if(kind==='video')return;
    // A throttled animation clock is not evidence of a failed AVC link.
    // Give a complete pending camera one last chance before a media reset.
    if(ready.length&&performance.now()-lastDisplay>2000)presentReady.watch?.(performance.now());
    if(cityFrame){
      if(done>=cityFrame)cityEnd('cityReady',done);
      else if(performance.now()<cityUntil)return true;
      else cityEnd('cityExpired');
    }
    if(region.phase==='active'&&performance.now()-lastDisplay>regionLimit(performance.now())){
      recoverRegions('stalled');
      return !!regionalWait;
    }
    if(regionReturn&&region.phase==='fallback')probeReturn();
    if(!regionDeadline||performance.now()<regionDeadline)return;
    if(regionPatience&&(region.phase==='decoding'||region.phase==='ready')&&performance.now()-Math.max(lastEcho,wave.at)<=3000&&
       !(wave.run===regionRun&&wave.whole&&performance.now()-wave.whole>2600)&&
       performance.now()<regionDeadline+Math.max(0,regionPatience-regionalWait))return;
    if(!tileCount){
      // No workers at initial negotiation can mean no offer at all. Older
      // gateways may support only whole video. Do not disturb a live one.
      if(region.phase==='request'&&autoRegions&&allowRegionReturn&&canProbe()){
        if(samples.at(-1)?.epoch===connections&&!(data?.maxBands>=2)&&performance.now()-lastDisplay<2600)return;
        requestRegions(true);
        send(topology());
        return true;
      }
      return;
    }
    if(region.phase==='retrying'){
      requestRegions(true);
      send({...topology(),keyframe:true});
    }else recoverRegions(region.phase+'Timeout');
  }
  function retrySoftware(reason){
    avcFaults++;
    avcReason=reason;
    if(hw==='prefer-software'||!canAVC||!window.VideoDecoder||!window.EncodedVideoChunk)return false;
    hw='prefer-software';
    tiles?.setAcceleration?.(hw);
    player?.accelerate(hw);
    regionEvent('software',{reason});
    return true;
  }
  function recoverBandCrop(){
    if(socket!==ws||socket.readyState!==1||regionRun===null)return;
    cropPending=true;regionReturn=null;
    attemptedSoftware=true;trialSoftware=false;
    hw=hw==='prefer-software'?undefined:'prefer-software';
    tiles?.setAcceleration?.(hw);
    regionEvent('bandCrop');
    if(!recoverDecoder())socket.close(4001,'Renew video channels');
  }
  function abortRegions(error,source,fault){
    if(regionRun===null)return;
    if(source==='decode'&&trialSoftware){
      avcFaults++;
      avcReason='bandDecoder';
      attemptedSoftware=true;
      trialSoftware=false;
      hw=undefined;
      tiles.setAcceleration(hw);
      regionEvent('decoderRestored');
    }else if(source==='decode')retrySoftware('bandDecoder');
    if(fault)region.lastFault=fault;
    if(source==='presentation'&&['displaced-decoded-overlap','unexpected-display-crop','wrong-decoded-dimensions',
        'incomplete-display-band'].includes(fault?.code)){
      recoverBandCrop();
      return;
    }
    // A reference failure cannot be repaired by selecting a different decoder.
    // Keep the complete front surface until every chain starts on a new IDR.
    if(source==='reference'){
      if(!recoverDecoder())recoverRegions('reference',fault?{fault}:undefined);
      return;
    }
    if(source==='decode'&&recoverDecoder())return;
    const reason=source==='decode'?'decoder':source==='packet'?'packet':'presentation';
    recoverRegions(reason,fault?{fault}:undefined);
  }
  const tiles=typeof window.periTiles==='function'?window.periTiles({
    mode:composition,
    // Regions may finish independently, but only one complete pose reaches the display.
    fragments:null,
    movingColumns:capabilities.movingColumns===1,
    resizeRegions:capabilities.resizeRegions===1,
    acceleration:hw,codecTrace,
    onError:abortRegions,
    onAck:packet=>{if(valid(packet)&&packet.id<=done)acknowledge(packet.id)},
    onReady:(packet,presenter)=>stage(packet,[presenter])
  }):null;
  tileStats=()=>tiles?.stats()||null;
  between=aim?null:tiles?.between??null;
  function closeWorkers(){
    const prior=emitters;
    emitters=null;
    if(!prior)return;
    clearTimeout(prior.timer);
    for(const s of prior.links){
      s.onmessage=s.onopen=s.onclose=s.onerror=null;
      s.close();
    }
  }
  function openWorkers(run,ports){
    if(!capabilities.toWorker||!Array.isArray(ports)||!ports.length||ports.length>24)
      return send({workerReady:run,live:false});
    const state=emitters={links:[],ready:0,count:0,bytes:0,meter:{},late:0,chains:[]};
    function lost(){
      if(emitters!==state||regionRun!==run)return;
      closeWorkers();
      capabilities.toWorker=0;
      regionEvent('egressClosed');
      send({workerReady:run,live:false});
    }
    state.lost=lost;
    state.timer=setTimeout(lost,3600);
    for(const {worker,url,proof} of ports){
      if(!Number.isSafeInteger(worker)||worker<1||state.meter[worker]!==undefined||
          typeof proof!=='string'||proof.length>120)return lost();
      let s,up=false;
      try{
        const u=new URL(url);
        if(u.protocol!=='https:'||!u.hostname.endsWith('.on.boat.dev')||u.port||u.username||u.password||!u.searchParams.get('_token'))return lost();
        u.protocol='wss:';u.pathname='/stream';
        s=new WebSocket(u);
      }catch{return lost()}
      state.links.push(s);state.meter[worker]=0;
      s.binaryType='arraybuffer';
      s.onerror=s.onclose=lost;
      s.onopen=()=>s.send(proof);
      s.onmessage=e=>{
        if(emitters!==state||regionRun!==run)return;
        if(!up){
          if(e.data!=='ready')return lost();
          up=true;
          if(++state.ready===ports.length){
            clearTimeout(state.timer);regionEvent('direct');
            send({workerReady:run,live:true});
          }
          return;
        }
        if(typeof e.data==='string'||state.ready!==ports.length)return lost();
        state.count++;state.bytes+=e.data.byteLength;state.meter[worker]++;
        receive(e,0,0);
      };
    }
  }
  function addBands(fanout){
    // A previous choice can arrive after a second, faster menu click.
    if(!Array.isArray(fanout.keys))return;
    const connections=fanout.keys.length+1;
    const n=fanout.count??connections;
    if(connections>n||connections<n&&!capabilities.regionMux)return;
    if(!validCount(n)||!Number.isSafeInteger(fanout.run)||!['request','opening'].includes(region.phase)||
       regionRun===fanout.run||multi||streamPreference==='jpeg'||decoderFailure)return;
    if(autoRegions)tileCount=n;
    if(n!==tileCount)return;
    if(!tiles)return recoverRegions('unavailable');
    detachBands();
    regionRun=fanout.run;regionLinks=connections;regionBands=n;
    // Choose once before any of the new run's keyframes arrive. A single
    // connection can carry several independent decoder reference chains.
    if(manySoftware&&n>=12&&!hw&&!attemptedSoftware){
      trialSoftware=true;
      hw='prefer-software';
      tiles.setAcceleration(hw);
      regionEvent('software',{reason:'parallel'});
    }
    // With 12 cuts, resize requires cut balancing. The server can
    // advertise repair with balancing only on a single decoder bank.
    alignedRun=n===12&&fanout.resize===1&&fanout.repair&&!fanout.ports&&
        capabilities.resizeTwelve===1&&composition==='canvas'?regionRun:null;
    tiles?.permitResize?.(fanout.resize===1?regionRun:null);
    regionPhase('opening',Math.max(regionalWait,fanout.ports?4600:2600,connections*230));
    regionEvent('offer');
    if(fanout.repair?.refresh&&fanout.repair.ordered&&!fanout.ports&&args.get('refresh')!=='0')
      fresh={active:false,serial:0,next:0};
    if(fanout.ports)openWorkers(fanout.run,fanout.ports);
    if(fanout.repair?.bridge===true&&fanout.repair.ordered&&args.get('repair')!=='0'&&
       args.get('steer')!=='0'&&args.get('bridge')!=='0'){
      bridge={n:connections,serial:0,byIndex:new Map()};
    }
    for(const [i,ticket] of fanout.keys.entries()){
      if(regionRun!==fanout.run)break;
      openBand(i+1,ticket,false);
    }
    if(regionRun===fanout.run&&fanout.repair?.ticket&&args.get('repair')!=='0')
      openRepair(fanout.repair,n);
  }
  function openRepair(offer,count,attempt=0){
    const {ticket,every,feedback,ordered,coalesce,rearm,serial}=offer;
    let channel;
    try{channel=new WebSocket((location.protocol==='https:'?'wss://':'ws://')+location.host+'/band')}
    catch{return}
    channel.binaryType='arraybuffer';
    const reorder=ordered===true&&args.get('steer')!=='0';
    const combine=coalesce===true&&args.get('coalesce')!=='0';
    const renew=rearm===true&&Number.isInteger(serial)&&serial>=0&&args.get('rearm')!=='0';
    // The logical streams keep advancing on the six direct sockets. A
    // replacement spare must inherit their actual AVC reference positions,
    // any packets waiting for predecessors and cumulative feedback.
    const prior=repair;
    const r=repair={channel,serial,renew,requested:false,positions:prior?.positions||Array(count).fill(0),
      timer:0,retry:0,feedback,coalesce:combine,
      pending:reorder?(prior?.pending||Array.from({length:count},()=>new Map())):null,held:prior?.held||0,
      every:clamp(every||8,4,50),stats:prior?.stats||{open:false,received:0,bytes:0,useful:0,moved:0,duplicate:0,holes:0,reports:0,
        ...(renew?{renewals:0}:null),...(combine?{coalescing:true,combined:0}:null),
        ...(reorder?{ordered:true,delayed:0,depth:0,peakBytes:0,queued:0,waitMax:0}:null)}};
    r.stats.attempt=attempt;
    channel.onopen=()=>{
      if(repair!==r)return;
      channel.send(JSON.stringify({ticket,...(reorder?{ordered:true}:null)}));
      if(offer.relief===true&&reorder&&args.get('relief')!=='0')
        channel.send(JSON.stringify({ready:1}));
      if(renew&&serial>0)r.stats.renewals++;
      r.stats.open=true;regionEvent('repairOpen',renew?{serial}:null);
    };
    channel.onmessage=e=>{if(repair===r&&typeof e.data!=='string')receive(e,0,-1)};
    channel.onclose=e=>{
      if(repair!==r)return;
      clearTimeout(r.timer);r.timer=0;
      if(!r.stats.open&&attempt<2){
        // No ticket was sent on failed WebSocket handshakes. Stagger a
        // retry after the primary group instead of racing all links again.
        regionEvent('repairRetry',{attempt:attempt+1});
        r.retry=setTimeout(()=>{
          if(repair===r)openRepair(offer,count,attempt+1);
        },180+350*attempt);
      }else if(renew&&serial<4){
        r.retry=setTimeout(()=>{
          if(repair===r)requestSpare(r);
        },[420,1200,3000,6200][serial]);
      }
      r.stats.open=false;regionEvent('repairClosed',{code:e?.code});
    };
    channel.onerror=()=>{};
  }
  function requestSpare(r){
    if(socket!==ws||ws.readyState!==1||regionRun===null||r.requested)return;
    // The spare can fail while independent direct links are still opening.
    // Wait for this layout's confirmation before requesting a fresh ticket.
    if(!region.confirmed){r.awaitingReady=true;return}
    r.awaitingReady=false;r.requested=true;
    send({renew:{run:regionRun,serial:r.serial}});
    regionEvent('repairRenew',{serial:r.serial});
  }
  function receipt(r,index,id,copy){
    r.positions[index]=id;
    if(copy)r.stats.useful++;
    // A later reference can win the network race but cannot enter AVC
    // before its predecessor. Resume in logical order, keeping the packet's
    // original arrival time. Retire obsolete data on a fresh IDR.
    const pending=r.pending?.[index];
    if(pending?.size){
      for(const [prev,item] of pending){
        if(prev>id)continue;
        pending.delete(prev);
        r.held-=item.e.data.byteLength;
        r.stats.queued--;
        if(prev===id){
          receive(item.e,item.path,item.bandIndex,item);
          break;
        }
      }
    }
    // Transport progress confirms receipt, never presentation. A single
    // short array covers all sibling paths. Only stage() releases credits.
    if(r.timer||!r.stats.open)return;
    r.timer=setTimeout(()=>{
      r.timer=0;
      if(repair!==r||r.channel.readyState!==1||r.channel.bufferedAmount>4096)return;
      // A stalled complete-camera ACK must never prevent hole reporting.
      // Keep every cumulative receipt on the same ordered connection.
      if(r.coalesce){
        if(socket!==ws||ws.readyState!==1||ws.bufferedAmount>4096)return;
        send({rr:regionRun,receipts:progress(r)});
      }else r.channel.send(JSON.stringify(progress(r)));
      r.stats.reports++;
    },r.coalesce?Math.max(18,r.every):r.every);
  }
  function openBand(index,ticket,retried,joining=false){
    let channel,opened=false;
    try{channel=new WebSocket((location.protocol==='https:'?'wss://':'ws://')+location.host+'/band')}
    catch{return recoverRegions('connect',{index})}
    channel.binaryType='arraybuffer';
    links.set(channel,0);
    bridge?.byIndex.set(index,channel);
    channel.onopen=()=>{
      if(!links.has(channel))return;
      opened=true;
      region.opened++;
      regionEvent('open',{index});
      channel.send(JSON.stringify(bridge?{ticket,bridge:true}:{ticket}));
    };
    channel.onmessage=e=>{if(links.has(channel))receive(e,0,index)};
    channel.onerror=()=>{if(links.has(channel))regionEvent('error',{index})};
    channel.onclose=e=>{
      if(!links.has(channel))return;
      // If the WSS handshake never opened no ticket has been sent. Replace
      // only this side once. After a send, only fresh tickets may be used.
      if(opened&&bridge&&region.confirmed){
        // A ticket can be travelling from the server at the same time as
        // this close event. Keep every other socket and the displayed image.
        links.set(channel,setTimeout(()=>{
          if(links.has(channel))recoverRegions('closed',{index,code:e.code});
        },1800));
        regionEvent('bridgeWait',{index});
        return;
      }
      if(!opened&&!retried&&e.code===1006&&(region.phase==='opening'||joining)){
        channel.onopen=channel.onclose=channel.onerror=channel.onmessage=null;
        links.set(channel,setTimeout(()=>{
          if(!links.delete(channel))return;
          region.linkRetries++;
          regionEvent('linkRetry',{index,code:1006});
          openBand(index,ticket,true,joining);
        },60+index*20));
      }else recoverRegions('closed',{index,code:e.code});
    };
  }
  const valid=p=>socket===ws && socket.readyState===1 && p.epoch===epoch && !document.hidden;
  function dispose(item,drop=false){
    for(const image of item.images) image.close();
    if(drop) drops++;
  }
  function closeChannel(channel){
    if(channel.video && channel.video.state!=='closed') channel.video.close();
    channel.video=null;
    channel.profile='';
    channel.waiting.clear();
  }
  function closeSide(){
    if(!side) return;
    side.close();
    side=null;
    closeChannel(channels[1]);
  }
  prepareDelivery=()=>{
    if(!multi)closeSide();
    if(!tileCount||tileCount!==regionBands||regionLinks!==links.size+1){
      detachBands();
      if((tileCount||autoRegions)&&streamPreference!=='jpeg'&&canAVC)requestRegions();
      else regionPhase('off');
    }
  };
  function clearVideo(){
    if(deferred){deferred.image.close();deferred=null;drops++}
    for(const job of converting){
      job.image.close();job.image=null;drops++;
    }
    converting.clear();
    for(const channel of channels) closeChannel(channel);
  }
  function invalidate(){
    epoch++;
    tiles?.reset();
    player?.restart();
    stopSink();
    if(blit==='video')blit='direct';
    pending=jpegSource=null;
    while(ready.length) dispose(ready.pop(),true);
    clearVideo();
    kind='';
    sourceDeltas.length=0;lastReady=0;previousTime=baseDelay=null;jitter=0;
    lastRequest=-Infinity;
  }
  function requestKey(){
    if(performance.now()-lastRequest<400 || document.hidden) return;
    lastRequest=performance.now();
    send({keyframe:true});
  }
  function fallback(reason='decoder'){
    if(socket!==ws) return;
    closeSide();
    invalidate();
    if(decoderFailure) return;
    softwareDeadline=0;
    if(reason!=='cropTimeout'&&retrySoftware(reason)){
      // The control connection and existing band tickets remain valid.
      // Request a clean reference on the same primary video chain.
      for(const ch of channels)ch.resets=0;
      softwareDeadline=performance.now()+2200;
      send({keyframe:true});
      return;
    }
    cropDeadline=0;cropPending=false;
    decoderFailure=true;
    regionReturn=null;
    streamPreference='jpeg';
    multi=false;tileCount=0;autoRegions=elastic;prepareDelivery();
    send({...capabilities,...topology(),codec:'jpeg',codecs:['jpeg'],keyframe:true});
    toast('Switched to JPEG');
  }
  resetStream=()=>{
    if(regionReturn){regionReturn.seen=0;regionReturn.frame=done;regionReturn.at=0}
    if(cityFrame)cityEnd('cityCancelled');
    invalidate();
    // Hidden tabs do not receive image data and may suspend timers.
    if(!document.hidden&&regionDeadline&&region.phase!=='retrying')regionDeadline=performance.now()+(arrivalWait||2200);
  };
  // A connection that never opens, or a return that is never answered, must not use up the time.
  // The gateway's longest check of a return takes about 6 s.
  const resumeTimeout=setTimeout(()=>{if(recovering||socket.readyState===0)socket.close()},
    recovering&&!returning?Math.max(1,flightChange.until-Date.now()):10000);
  ws.onopen=()=>{
    if(recovering)socket.send(JSON.stringify({[returning?'return':'resume']:flightChange.key,pause:document.hidden}));
    else start();
  };
  async function start(){
    connections++;
    machines?.clear();
    if(connections>1)refreshSites?.();
    cameraHistory=null;
    clearClock();
    ack=lastAck=shown=shotSeq=lastEventSeq=media=pageOwn=0;
    lastDisplay=performance.now();
    megabits=0;if(!recovering)selected=pinned=null;ping=null;
    history.length=0;
    canAVC=false;
    send({...capabilities,elastic:elastic&&!multi,bands:0,codecs:['jpeg'],ping:lastDisplay,
      ...ink.request,
      ...(recovering?{pause:document.hidden,keyframe:true}:{})});
    control();
    if(document.hidden) send({pause:true});
    poll=setInterval(()=>{
      if(document.hidden) return;
      if(cropDeadline&&performance.now()>cropDeadline&&socket===ws&&socket.readyState===1&&
         !flightChange&&!multi&&!autoRegions&&!tileCount&&!decoderFailure){
        cropDeadline=0;
        fallback('cropTimeout');return;
      }
      const opening=checkRegions();
      if(softwareDeadline&&performance.now()>softwareDeadline)fallback('noReference');
      if(sink){
        const oldest=sink.pending.values().next().value?.drawStart??sink.held?.time;
        if(performance.now()-oldest>(sink.lastCount?650:1500))failSink(sink,'stalled');
      }
      const conversion=converting.values().next().value;
      if(conversion && performance.now()-conversion.packet.videoAt>200){
        // A conversion promise may never settle after a driver failure.
        // Present the original frames in order and ignore late completions.
        directFallback();
        const jobs=[...converting];
        if(deferred) jobs.push(deferred);
        converting.clear();deferred=null;
        for(const job of jobs){
          const original=job.image;job.image=null;
          if(current(job.packet,job.instance) && valid(job.packet)) stage(job.packet,[original]);
          else original.close();
        }
      }
      const stale=channel=>performance.now()-channel.waiting.values().next().value?.receivedAt>2200;
      if(stale(channels[1])) closeSide();
      if(kind==='video'){if(performance.now()-player.oldest()>2200)fallback('stalled')}
      else if(stale(channels[0])) fallback('stalled');
      else if(!opening&&!(regionalWait&&tileCount&&regionDeadline)&&
              performance.now()-lastDisplay>(regionalWait&&region.confirmed?regionLimit(performance.now()):2600))requestKey();
    },250);
    let supports=await supportsAVC(hw);
    if(!supports&&hw!=='prefer-software'&&await supportsAVC('prefer-software')){
      if(socket!==ws||socket.readyState!==1)return;
      hw='prefer-software';
      avcFaults++;
      tiles?.setAcceleration?.(hw);
      supports=true;
    }
    if(supports&&!hw&&!attemptedSoftware&&(args.get('decode')==='parallel'||(!bench&&!args.has('decode'))))
      manySoftware=await supportsAVC('prefer-software');
    if(socket!==ws || socket.readyState!==1) return;
    canAVC=supports;
    if(!decoderFailure)avcReason=supports?'ready':!window.isSecureContext?'insecure':
      !window.VideoDecoder||!window.EncodedVideoChunk?'unavailable':'unsupported';
    if(canAVC && !decoderFailure){
      const negotiation={...capabilities,...topology(),codecs:['jpeg','h264']};
      if((tileCount||autoRegions)&&tiles&&streamPreference!=='jpeg')requestRegions();
      if(regionReturn&&!tileCount&&!autoRegions&&tiles&&streamPreference!=='jpeg'){
        regionReturn.frame=0;regionReturn.seen=0;regionReturn.at=0;
        regionBurst=retryMs.length;region.reason=regionReturn.reason;
        regionPhase('fallback');
      }
      if(!tiles)negotiation.bands=0;
      if(streamPreference!=='auto') negotiation.codec=streamPreference;
      send(negotiation);
    }
  }
  ws.onclose=e=>{
    clearTimeout(resumeTimeout);
    if(socket!==ws)return;
    daylight?.clear();
    if(flightOffer&&e.code===1012)flightChange=flightOffer;
    // 1001 is the other side going away, as in a restart. This page's own leaving sets the flag.
    if(!leaving&&!flightChange&&continuity&&![1000,1008].includes(e.code)){
      flightChange={network:true,key:continuity.key,until:Date.now()+continuity.grace};
    }
    continuity=flightOffer=null;
    clearTimeout(flightChange?.notice);
    if(tileCount)regionEvent('primaryClosed',{code:e?.code});
    regionPhase('off');
    detachBands();
    // Drop old decoders and tickets, keeping the complete front surface until
    // a replacement frame can actually be displayed, on every kind of return.
    closeSide();
    clearInterval(poll);
    clearTimeout(ackTimer);ackTimer=0;
    invalidate();
    if(leaving)return;
    if(!document.hidden&&lastPaint)beforeReconnect=lastPaint;
    clearClock();
    releaseAll();
    if(flightChange&&e.code===1008){
      flightChange=null;
      retries=0;
      toast('Flight recovery unavailable');
    }
    status(flightChange?'Resuming flight':'Reconnecting to the cluster');
    // Five minutes of tries at most 1.5 s apart, spread by chance so that pages do not come together.
    lostAt||=Date.now();
    const delay=Math.min(Date.now()-lostAt<300000?1200:6400,120*Math.pow(1.7,retries++))*(.75+Math.random()*.5);
    setTimeout(connect,delay);
  };
  function openSide(join){
    if(!multi||side||typeof join!=='string'||decoderFailure||streamPreference==='jpeg') return;
    const channel=new WebSocket((location.protocol==='https:'?'wss://':'ws://')+location.host+'/aux');
    side=channel;
    channel.binaryType='arraybuffer';
    channel.onopen=()=>channel.send(JSON.stringify({join}));
    channel.onmessage=e=>{if(channel===side&&typeof e.data!=='string')receive(e,1)};
    channel.onclose=()=>{if(channel===side)closeSide()};
  }
  ws.onmessage=e=>receive(e,0);
  function receive(e,path,bandIndex=0,staged=null){
    if(socket!==ws)return;
    if(typeof e.data==='string'){
      if(path===0&&bandIndex===0&&e.data.startsWith('{"loadMap":')){try{window.periLoadMap?.receive(JSON.parse(e.data).loadMap)}catch{}return}
      try{
        const {machines:vms,cityOpening,dayClock,recovery,handoff,checkLane,echo,join,stopped,fanout,spare,retired,regionReady,regionUnavailable,regionReason}=JSON.parse(e.data),now=performance.now();
        if(cityOpening&&path===0&&bandIndex===0&&e.target===socket)cityNotice(cityOpening,now);
        if(dayClock&&path===0)daylight?.receive(dayClock);
        if(stopped){status(halted='This view cannot be drawn. Turn or fly on, the picture then comes back.');return}
        if(vms!==undefined&&path===0&&bandIndex===0){machines?.receive(vms);return}
        if(recovery&&path===0&&location.protocol==='https:'){
          if(returning&&flightChange?.network&&recovery.back===true){
            clearTimeout(resumeTimeout);
            continuity={key:flightChange.key,grace:placeKept(recovery)};
            releaseAll();
            flightChange=null;
            start();
          }else if(!flightChange&&typeof recovery.key==='string'&&/^[\w-]{43}$/.test(recovery.key)&&recovery.grace===45000){
            continuity={key:recovery.key,grace:placeKept(recovery)};
          }
          return;
        }
        if(handoff&&!flightChange?.network&&path===0&&location.protocol==='https:'){
          if(!flightChange&&handoff.stage==='prepare'&&typeof handoff.key==='string'&&/^[\w-]{43}$/.test(handoff.key)){
            // A sleeping peer can defer an update. Keep steering normally
            // until the gateway confirms that the entire group is ready.
            flightOffer={key:handoff.key,until:Date.now()+55000};
            socket.send(JSON.stringify({hold:handoff.key}));
          }else if(flightOffer&&handoff.stage==='held'){
            flightChange=flightOffer;
            flightOffer=null;
            flightChange.notice=setTimeout(()=>status('Updating flight'),350);
          }else if(handoff.stage==='cancel'){
            flightOffer=null;
            if(!flightChange)return;
            clearTimeout(flightChange.notice);
            // A newer change still on its 120 ms timer will send itself.
            const again=flightChange.vmChanged&&JSON.stringify(capabilities.vms)===JSON.stringify(machines?.value());
            flightChange=null;
            status('');
            send({pause:document.hidden,keyframe:true,...(again?{vms:capabilities.vms}:{})});
            control();
          }else if(flightChange&&recovering&&handoff.stage==='resumed'){
            clearTimeout(resumeTimeout);
            releaseAll();
            flightChange=null;
            start();
          }
          return;
        }
        if(checkLane){
          const route=repair?.channel;
          if(Array.isArray(checkLane)&&checkLane.length===3&&checkLane.every(Number.isSafeInteger)&&
             checkLane[0]===regionRun&&checkLane[1]===bandIndex&&route?.readyState===1&&route.bufferedAmount<4096)
            route.send(JSON.stringify({route:checkLane}));
          return;
        }
        if(fanout)addBands(fanout);
        if(bridge){
          const {replacePath:next,pathReady}=JSON.parse(e.data);
          if(next)replacePath(next);
          if(pathReady&&pathReady.run===regionRun&&pathReady.serial===bridge?.serial){
            bridge.pending=false;
            regionEvent('pathReady',{index:pathReady.index,serial:pathReady.serial});
          }
        }
        if(spare?.ticket&&repair?.requested&&repair.renew&&!repair.stats.open&&
           spare.run===regionRun&&spare.count===tileCount&&spare.serial===repair.serial+1){
          repair.requested=false;
          openRepair(spare,spare.count);
        }
        if(regionRun!==null&&regionReady?.run===regionRun&&regionReady.count===tileCount){
          region.confirmed=true;
          if(repair?.awaitingReady)requestSpare(repair);
          regionEvent('confirmed');
          if(region.phase==='opening')regionPhase('ready',arrivalWait||2200);
        }
        if(retired===regionRun&&regionRun!==null){
          const reason=['disconnected','joinTimeout','replaced','disabled'].includes(regionReason)?regionReason:'retired';
          if(reason==='replaced'){
            regionEvent('replaced');
            detachBands();
            regionPhase('request',1800);
          }else recoverRegions(reason);
        }
        if(validCount(regionUnavailable?.count)&&region.phase==='request'&&(regionUnavailable.count===tileCount||autoRegions)){
          if(autoRegions)tileCount=regionUnavailable.count;
          const reason=regionUnavailable.reason;
          recoverRegions(['disabled','codec','workers'].includes(reason)?reason:'unavailable');
        }
        if(join)openSide(join);
        if(Number.isFinite(echo)&&echo>0&&echo<=now){ping=now-echo;lastEcho=now}
      }catch{}
      return;
    }
    if(document.hidden)return;
    const bytes=e.data, receivedAt=staged?.receivedAt??performance.now();
    const rxGap=staged?staged.rxGap:measureRx(receivedAt,bytes.byteLength);
    if(!staged)received++;
    try{
      const n=staged?.n??new DataView(bytes).getUint32(0,true);
      const header=new Uint8Array(bytes,4,n);
      const packed=header[0]===0x50;
      let frame=staged?.frame;
      if(!frame){
        if(packed){
          try{frame=window.periMeta.decode(header)}
          catch{
            metadataErrors++;
            if(capabilities.metadata){
              capabilities.metadata=0;
              send({metadata:0,keyframe:true});
            }
            throw Error('Unsupported packet metadata');
          }
        }else frame=JSON.parse(decoder.decode(header));
      }
      // A patch of the surround (tiles.js, periBetween): no picture, nothing is confirmed for it.
      if(frame.surround){between?.patch(frame,new Uint8Array(bytes,4+n));return}
      if((frame.path||0)!==path||!Number.isSafeInteger(frame.frame))throw Error('Invalid camera');
      if(!staged){
        // A repair copy was sent later than its header says, and a worker's
        // own port reports a different clock. Neither can be timed here.
        const cut=frame.shard,route=cut?.tx??cut?.index;
        const timed=frame.native===true&&frame.egress==null&&
          !(cut&&repair&&(route<0?route:route%regionLinks)!==bandIndex);
        timing.sample(receivedAt,timed?frame.t:NaN,frame.ms,bytes.byteLength);
      }
      let copy=false;
      if(frame.shard){
        const {run,index,prev,tx=index}=frame.shard;
        if(run!==regionRun||!regionLinks||!Number.isSafeInteger(index)||index<0||index>=regionBands||
          index%regionLinks!==bandIndex&&(!repair||!Number.isSafeInteger(prev)))return;
        if(emitters){
          // A new owner begins with an IDR. Its ordered socket may pass
          // the previous worker's last reply in transit. That old packet
          // cannot advance the new chain and must not reset its decoder.
          const worker=frame.egress,prior=emitters.chains[index];
          if(!Number.isSafeInteger(frame.frame)||!Number.isSafeInteger(worker)||!emitters.meter[worker])
            return emitters.lost();
          if(prior&&frame.frame<=prior.id){emitters.late++;return}
          if(prior?.worker!==worker&&!frame.key)return emitters.lost();
          emitters.chains[index]={worker,id:frame.frame};
        }
        if(repair){
          const last=repair.positions[index];
          if(!Number.isSafeInteger(last))return;
          copy=(tx<0?tx:tx%regionLinks)!==bandIndex;
          if(!staged){
            if(copy){
              repair.stats.received++;
              repair.stats.bytes+=bytes.byteLength;
            }else if(tx!==index)repair.stats.moved++;
          }
          if(frame.frame<=last){repair.stats.duplicate++;return}
          const pending=repair.pending?.[index];
          const mark=isFreshStart(frame);
          if(!mark&&pending&&prev>last){
            if(!Number.isSafeInteger(prev)||prev>=frame.frame)return recoverRegions('badOrder');
            if(pending.has(prev)){repair.stats.duplicate++;return}
            if(pending.size>=8||repair.held+bytes.byteLength>8e6)return recoverRegions('reorderLimit');
            pending.set(prev,{e,path,bandIndex,frame,n,receivedAt,rxGap,copy});
            repair.held+=bytes.byteLength;
            repair.stats.delayed++;
            repair.stats.queued++;
            repair.stats.depth=Math.max(repair.stats.depth,pending.size);
            repair.stats.peakBytes=Math.max(repair.stats.peakBytes,repair.held);
            return;
          }
          if(fresh?.active&&!fresh.started.has(index))return;
          // A copy must be the exact successor of our decoder reference,
          // or an independent IDR. The original socket remains ordered.
          if(frame.shard.ref===undefined&&!frame.key&&((copy&&!last)||((copy||prev>0)&&prev!==last))){
            repair.stats.holes++;
            if(!recoverDecoder())recoverRegions('reference');
            return;
          }
        }else if(bandIndex===-1)return;
        noteShard(run,index,frame.frame,receivedAt);
        if(!firstRegion){
          firstRegion=frame.frame;
          regionPhase('decoding',arrivalWait||2200);
          regionEvent('firstPacket',{index:bandIndex,frame:frame.frame});
        }
      }else if(bandIndex||firstRegion&&frame.frame<firstRegion)return;
      const codec=frame.shard?'bands':isWhole(frame)?'video':isAVC(frame)?'h264':'jpeg';
      if(path&&codec!=='h264')return closeSide();
      if(codec==='jpeg'&&side&&kind==='h264'){
        if(frame.frame<=done){acknowledge(frame.frame);return}
        closeSide();
      }
      if(kind!==codec){
        if(codec==='video'){if(decoderFailure)return;regionPhase('off');detachBands();regionReturn=null}
        invalidate();
        kind=codec;
        if(allowVideo&&kind==='h264')blit='video';
      }
      const captureMs=Number.isFinite(frame.t)?frame.t*1000:receivedAt;
      if(previousTime!==null){
        const dt=captureMs-previousTime;
        if(dt>=3&&dt<125){
          remember(sourceDeltas,dt,27);
          // Sample once per advancing camera. Sampling every sixth packet
          // can lock the estimate to startup forever on 6/12/24-way feeds.
          sourceMs=percentile(sourceDeltas,.5);
        }
      }
      if(previousTime===null||captureMs>previousTime)previousTime=captureMs;
      const packet={bytes:bytes.byteLength,headerBytes:4+n,metadata:packed?1:0,frame,id:frame.frame,receivedAt,epoch,rxGap,captureMs};
      if(frame.same){
        if(!jpegSource || frame.w!==jpegSource.frame.w || frame.h!==jpegSource.frame.h) return requestKey();
        if(jpegSource.drawn) repeat(packet);
        else{
          jpegSource.repeat=packet;
          if(jpegSource.ready && flags.ack==='decode') acknowledge(frame.frame);
        }
        return;
      }
      let payload=new Uint8Array(bytes,4+n);
      if(frame.edgeCount){
        const count=Math.ceil(frame.edgeCount*frame.edgePercent/100);
        if(count*4>payload.length||count>frame.w*frame.h/4)return requestKey();
        // The header length can be unaligned. Keep the small list with
        // this decoded frame, without retaining the encoded picture.
        const value=new Uint32Array(payload.slice(0,count*4).buffer);
        Object.defineProperty(frame,'edgeSamples',{value});
        payload=payload.subarray(count*4);
      }
      if(codec==='video')return player.push(packet,payload);
      if(frame.shard){
        packet.started=performance.now();
        if(staged&&repair){
          packet.orderMs=packet.started-packet.receivedAt;
          repair.stats.waitMax=Math.max(repair.stats.waitMax,rounded(packet.orderMs));
        }
        if(copy)packet.repaired=true;
        if(tiles.push(packet,payload)&&repair)receipt(repair,frame.shard.index,frame.frame,copy);
        return;
      }
      if(codec==='h264') return decodeVideo(packet,payload);
      // Delta chains must advance on every packet, even when decoder pressure
      // later makes us discard this particular full image. The hook's cache
      // can outlive a socket. Never let a reference cross a reconnect,
      // dimension change, hidden tab, failed patch or codec switch.
      const base=jpegSource?.frame;
      if(frame.delta && (!flags.delta || !frame.merged || !base?.merged ||
         base.frame!==frame.delta.from || frame.w!==base.w || frame.h!==base.h))
        throw Error('Missing JPEG reference');
      packet.payload=frame.merged&&flags.delta ? window.periDecodeJPEG(frame,payload)??payload : payload;
      if(frame.delta && (!(packet.payload instanceof Uint8Array) || packet.payload.byteLength!==frame.delta.n))
        throw Error('Incomplete JPEG reconstruction');
      jpegSource=packet;
      if(active<2) decodeJPEG(packet);
      else{
        if(pending) drops++;
        pending=packet;
      }
    }catch{
      jpegSource=null;drops++;
      requestKey();
    }
  };
  function repeat(packet){
    if(!valid(packet) || packet.id<=done) return;
    done=packet.id;
    data=packet.frame;
    acknowledge(data.frame);
    tiles?.clearLight?.();
    reused++;lastWasReuse=true;
    lastDisplay=performance.now();
    if(lastDisplay-lastPaint>=1000) fps=0;
    const s={frame:data.frame,batch:data.batch,seq:data.seq,bytes:packet.bytes,
      decodeTime:0,renderTime:data.ms,receivedAt:packet.receivedAt,at:lastDisplay,inputAge:clockAge(data.seq,lastDisplay)};
    record(data,s);
    status(halted='');
    update(data,lastDisplay);
  }
  // Transfer ownership of complete images to the presentation queue. Bounded
  // to two full decoded frames, including a possible one-refresh reserve.
  function alignedCamera(f){
    return f.shard.bank===undefined&&f.shard.count===12&&f.w===1920&&f.h===1080&&
        f.shards.every(s=>!s.atlas&&[s.x,s.y,s.w,s.h].every(v=>Number.isSafeInteger(v)&&v%8===0));
  }
  function completeNative(f){
    return f.native===true&&f.shard?.all===1&&!f.shard.skip?.length&&!f.same&&
        Array.isArray(f.shards)&&f.shards.length===f.shard.count&&f.shards.every(s=>!s.half);
  }
  function stage(packet,images){
    const time=performance.now(),item={packet,images,time};
    // Older frames from a slow path can still be valid decoder references.
    // Release that path's own credit even if a newer frame is on screen.
    if(valid(packet)&&packet.frame.path===1&&side?.readyState===1){
      side.send(JSON.stringify({ack:packet.id,media:rounded(time-packet.receivedAt)}));
    }
    if(valid(packet)&&packet.id<=done&&!packet.frame.path)acknowledge(packet.id);
    if(!valid(packet) || packet.id<=done) return dispose(item,true);
    decoded++;
    period.decode.push(time-packet.started);
    if(packet.frame.shard){
      period.arrivals.push(packet.arrivalMs);
      period.links.push(packet.linkMs);
      // Transport on the other paths overlaps decode. Measure the actual
      // tail after the last required region arrives separately from both.
      packet.outputMs=time-(packet.lastReceivedAt??packet.receivedAt+packet.arrivalMs);
      period.outputs.push(packet.outputMs);
    }
    if(Number.isFinite(packet.codecMs))period.codecs.push(packet.codecMs);
    period.compositions.push(packet.composeMs??0);
    packet.ready=true;
    if(flags.pace==='phase'){
      // Clocks have different origins. Only the change from recent arrivals
      // is meaningful, so the estimate also tolerates unknown clock skew.
      const lag=time-packet.captureMs;
      baseDelay=baseDelay===null||time-lastReady>200?lag:baseDelay+.1*clamp(lag-baseDelay,-18,18);
    }
    if(!packet.frame.path){
      if(packet.frame.frame>ack){media=rounded(time-packet.receivedAt);pageOwn=rounded(time-(packet.lastReceivedAt??packet.receivedAt))}
      if(flags.ack==='decode') acknowledge(packet.repeat?.frame.frame??packet.frame.frame);
    }
    if(lastReady) jitter=.87*jitter+.13*Math.min(45,Math.abs((time-lastReady)-sourceMs));
    lastReady=time;
    if(flags.pace==='eager'&&(!wantVideo||blit==='video'||args.get('pace')==='eager')) return paint(item);
    const i=ready.findIndex(x=>x.packet.id>packet.id);
    if(i===-1) ready.push(item);
    else ready.splice(i,0,item);
    const limit=flags.pace==='latest'?1:2;
    while(ready.length>limit) dispose(ready.shift(),true);
    // On a single bank these complete rectangles cover every decoder
    // stream. Subsequent crop changes preserve whole 8-pixel cells.
    if(alignedRun!==null&&alignedRun===regionRun&&repair&&
        ready.length===2&&ready[1]===item){
      const {packet:old,images:prior}=ready[0];
      if(old.epoch===packet.epoch&&old.id<packet.id&&completeNative(packet.frame)&&
          completeNative(old.frame)&&old.frame.shard.run===packet.frame.shard.run&&
          packet.frame.shard.run===alignedRun&&alignedCamera(old.frame)&&alignedCamera(packet.frame)&&
          prior.length===1&&typeof prior[0]?.show==='function'&&
          typeof prior[0]?.close==='function')prior[0].close();
    }
    if(screenClock==='ready')nextRefresh(true);
  }
  presentReady=(stamp,now)=>{
    const next=kind==='video'?player.show(!!ink.sourceWidth):null;
    if(next){
      regionalFront(null);showSurface(null);
      complete({packet:next.packet,time:next.time,images:[]},now,performance.now());
      acknowledge(next.packet.id);
    }
    if(!ready.length) return;
    const newest=ready.at(-1),n=newest.packet;
    // The tile assembler verified coverage before staging this complete camera.
    // Present the newest one on this refresh. Leave no older camera in reserve.
    const f=n.frame;
    if(completeNative(f)){
      while(ready.length>1) dispose(ready.shift(),true);
      return paint(ready.shift());
    }
    const age=clockAge(n.frame.seq,now);
    const elapsed=lastImageStamp===null?Infinity:stamp-lastImageStamp;
    const firstResponse=lastEventSeq>shotSeq && n.frame.seq>=lastEventSeq;
    // Do not intentionally hold a new input response or replay an old view.
    const tracking=flags.pace==='phase';
    const relative=tracking?now-n.captureMs-baseDelay:0;
    const ahead=tracking && sourceMs>=refresh*.55 && relative+refresh<sourceMs;
    const smooth=(tracking||flags.pace==='adaptive') && !firstResponse && !lastWasReuse &&
      (sourceMs>=refresh*.9||ahead) && sourceMs<=50 && elapsed<=Math.max(1.8*sourceMs,1.5*refresh) &&
      now-n.receivedAt<42 && (age===null||age<105);
    if(ready.length===2){
      const a=ready[0],step=n.captureMs-a.packet.captureMs;
      const sequential=a.packet.captureMs>lastCamera && a.packet.captureMs-lastCamera<sourceMs*1.6;
      // Preserve a frame pair only when it represents two regular camera
      // steps compressed by a burst of arrivals. A backlog never grows.
      const keep=smooth && sequential && jitter>1.1 && step>sourceMs*.4 && step<sourceMs*1.7 &&
        now-a.time<Math.min(27,1.55*refresh) && now-newest.time<.9*refresh;
      if(!keep) dispose(ready.shift(),true);
    }else if(smooth && sourceMs>refresh*1.45 &&
             // During a recovery the rolling median can still describe a
             // slow view. Never round a short camera step up an extra tick.
             (!n.frame.shard || n.captureMs-lastCamera>elapsed+.5*refresh) &&
             (elapsed+refresh*.96<sourceMs || (tracking && elapsed+refresh*.46<sourceMs &&
              relative<Math.min(.12*refresh,.28*jitter))) &&
             now-newest.time<Math.min(11,.8*refresh)){
      // Hold for at most one refresh when a scan fits before the next
      // camera step. Phase tracking can also hold an unusually early image
      // at fractional ratios, without rounding every interval upwards.
      return;
    }
    paint(ready.shift());
  };
  presentReady.hasMore=()=>ready.length>0||kind==='video'&&player.waiting()>0;
  presentReady.watch=(now)=>{
    if(!ready.length||document.hidden||blit==='video'||guardClock==='0'||screenClock!=='display')return;
    // Animation callbacks can stop while socket events and timers continue.
    // Keep at most one complete, current camera mounted. A replacement
    // before rAF counts as a drop, never an observed display or input reply.
    const bands=!!ready.at(-1).packet.frame.shard;
    const fast=refresh<=10.5||guardClock==='1';
    const missed=fast?Math.max(23,3*refresh):Math.min(96,Math.max(60,4*refresh));
    if(!bands&&(!lastCallback||!fast||recent&&!recent.at))return;
    if(now-(lastCallback||lastDisplay||ready[0].time)<missed)return;
    if(recent&&!recent.at&&now-lastDisplay<32)return;
    while(ready.length>1)dispose(ready.shift(),true);
    paint(ready.shift());
    if(recent&&!recent.at)recent.callbackWake=true;
  };
  function paint(item){
    const {packet,images,time}=item;
    if(!valid(packet) || packet.id<=done) return dispose(item,true);
    if(packet.frame.shard){
      const at=performance.now();
      try{
        if(images[0].show(view)===false)return;
        regionalFront(tiles.hide);
        showSurface(null);
        player?.hide();
        if(pressure&&!attemptedSoftware)trySoftware(packet);
        if(region.phase!=='active'){
          if(fresh?.active){
            fresh.active=false;
            regionEvent('keyReady',{serial:fresh.serial,start:fresh.frame,frame:packet.id,count:fresh.started.size});
            fresh.started=null;
          }
          regionPhase('active');
          regionEvent('shown',{frame:packet.id});
        }
        complete(item,at,performance.now(),{blit:tileStats()?.mode||'layers',
          bandCount:packet.frame.shard.count,spread:packet.shardSpread,bandRun:packet.frame.shard.run,
          arrivalTime:packet.arrivalMs,linkSpread:packet.linkMs,assemblyTime:packet.assemblyMs,outputTime:packet.outputMs,
          ...(bench||codecTrace?{bandTimings:packet.frame.shards,placement:packet.frame.placement}:null),
          ...(bench&&packet.frame.repair?.gate?{routing:packet.frame.repair.gate.active}:null)});
      }catch(e){abortRegions(e)}
      finally{dispose(item)}
      return;
    }
    if(blit==='video'&&isAVC(packet.frame))return sendVideo(item);
    const {frame,id,receivedAt,started}=packet;
    const drawStart=performance.now();
    try{
      // One visible blit per image. All source strips have already decoded
      // and passed geometry checks. A failed strip cannot leak half a view.
      let image=images[0];
      if(images.length>1){
        if(!assembly || assembly.width!==frame.w || assembly.height!==frame.h){
          assembly=transfer?new OffscreenCanvas(frame.w,frame.h):document.createElement('canvas');
          assembly.width=frame.w;assembly.height=frame.h;
        }
        const buffer=assembly.getContext('2d',{alpha:false});
        for(let i=0;i<images.length;i++) buffer.drawImage(images[i],0,frame.strips[i].y);
        image=transfer?assembly.transferToImageBitmap():assembly;
        if(transfer) images.push(image);
      }
      if(transfer){
        try{
          if(view.width!==frame.w || view.height!==frame.h){
            view.width=frame.w;view.height=frame.h;
          }
          ctx.transferFromImageBitmap(image);
        }catch{directFallback()}
      }
      if(!transfer){
        const canvas=replacement||view;
        if(canvas.width!==frame.w || canvas.height!==frame.h){
          canvas.width=frame.w;canvas.height=frame.h;
        }
        ctx.drawImage(image,0,0);
        if(replacement){
          view.replaceWith(replacement);
          view=replacement;
          replacement=null;
        }
      }
    }catch{
      drops++;
      directFallback();
      if(jpegSource===packet) jpegSource=null;
      requestKey();
      return;
    }finally{dispose(item)}
    regionalFront(null);
    showSurface(null);
    player?.hide();
    complete(item,drawStart,performance.now());
  }
  function complete({packet,time,images},drawStart,now,extra){
    const {frame,id,receivedAt,started}=packet;
    if(recent && !recent.at) drops++;
    if(socket===ws&&!frame.shard)cropDeadline=0;
    if(socket===ws&&frame.shard)cropPending=false;
    lastDisplay=now;
    done=id;
    if(cityFrame&&id>=cityFrame)cityEnd('cityReady',id);
    softwareDeadline=0;
    data=frame;
    shownView=frame;
    // A whole-stream frame follows the same decoded packet, including the
    // media track's actual presentation callback. JPEG has no light data.
    if(!frame.shard&&!isWhole(frame))tiles?.showLight?.(packet,videoSurface?.el||view);
    copyBands=isWhole(frame)?player.copy:frame.shard?tiles.copyShown:tiles?.copyLight;
    ink.paint(frame,copyLitScene,fps);
    zoom?.display(frame);
    aim?.display(frame,images?.[0]?.layer,dx,dy);
    {const age=clockAge(frame.seq,now);between?.see(frame,packet.captureMs,age===null?NaN:now-age)}
    decodeTime=time-started;
    recent={frame:frame.frame,batch:frame.batch,seq:frame.seq,epoch:connections,path:frame.path||0,bytes:packet.bytes,headerBytes:packet.headerBytes,metadata:packet.metadata,codec:codecLabel(frame),
        codecTime:packet.codecMs,composeTime:packet.composeMs??0,sourceMs,
        decodeTime,drawTime:now-drawStart,renderTime:frame.ms,readyAt:time,holdTime:drawStart-time,blit,native:frame.native===true,limit:frame.limit,
      convertTime:packet.videoAt===undefined?0:time-packet.videoAt,
      queueTime:started-receivedAt,receivedAt,drawnAt:now,rxGap:packet.rxGap,captureMs:packet.captureMs,
      rescuedRows:frame.strips.reduce((a,s)=>a+(s.rescuedFrom!=null?equivalentRows(s,frame.w):0),0),...extra};
    lastDraw=record(frame,recent);
    retries=lostAt=0;
    status(halted='');
    update(frame,now);
    if(firstRoute&&!flightChange){
      const request=firstRoute;
      firstRoute=null;
      if(request==='rings') dive();
      else if(request==='horizon') flyNadir();
      else if(request==='kestrel') flyBinary();
      else if(request==='river') flyRiver();
      else if(request==='cave'||request==='lake') flyBasin(request);
      else if(request==='shore') flyShore();
      else if(request==='forest') flyForest();
      else if(request==='aurora') flyAurora();
      else if(request==='conjunction'||request==='moonrise') flySkyway(request);
      else if(frontierSites.some(site=>site.slugs.includes(request))){
        const site=frontierSites.find(site=>site.slugs.includes(request));
        flyOutpost(site.world,site.slugs.indexOf(request));
      }
      else if(havenNames.includes(request))flyHaven(havenNames.indexOf(request));
      else if(portNames.includes(request))flyPort(portNames.indexOf(request));
      else if(/^land[0-4]$/.test(request)) land(Number(request.at(-1)));
      else if(request==='yard') go(5,true);
      else if(request==='kalyx') flyCarrier();
      else if(cableStops.some(([k])=>k===request))cableFlight(request);
      else if(/^fleet-[0-4]-[0-4]-[0-4]$/.test(request))flyFleet(...request.split('-').slice(1).map(Number));
      else if(/^surface[0-5]$/.test(request)) go(Number(request.at(-1)),true);
      else if(/^orbit[0-5]$/.test(request)) go(Number(request.at(-1)));
    }
    packet.drawn=true;
    if(packet.repeat) repeat(packet.repeat);
    packet.repeat=null;
  }
  // The generator takes ownership of native VideoFrames. A clone shares
  // the source buffer and exists only for recovery if playback stalls.
  // Pending metadata contains no image or encoded byte arrays.
  function stopSink(){
    const s=sink;
    if(!s)return;
    sink=null;
    s.el.cancelVideoFrameCallback(s.ticket);
    s.el.pause();
    if(s.held)dispose(s.held,true);
    if(s.spare)dispose(s.spare);
    drops+=s.pending.size;
    s.pending.clear();
    if(videoSurface!==s)removeSurface(s);
  }
  function failSink(s,why){
    if(s!==sink)return;
    tiles?.clearLight?.();
    const rescue=s?.held||s?.spare;
    if(s?.held)s.held=null;
    else if(s?.spare){
      s.spare=null;
      s.pending.delete(s.pts);
    }
    stopSink();
    allowVideo=false;
    videoStats.reason=why;
    directFallback();
    if(rescue)paint(rescue);
    else requestKey();
  }
  function onVideo(s,stamp,m){
    if(sink!==s)return;
    const at=performance.now(),pts=Math.round(m.mediaTime*1e6);
    // Chromium can emit an initial black track sample before the first
    // source timestamp. Leave the prior real frame on screen in that case.
    if(!pts&&!s.previous){
      s.lastCount=m.presentedFrames;
      s.ticket=s.el.requestVideoFrameCallback(s.observe);
      return;
    }
    const entry=s.pending.get(pts);
    const count=Math.max(0,m.presentedFrames-s.lastCount);
    s.lastCount=m.presentedFrames;
    videoStats.presented+=count;
    videoStats.callbacks++;
    // A missed callback might represent a real compositor presentation.
    // Never invent an ID, an input response or a deadline for that event.
    const missed=Math.max(0,count-1);
    videoStats.skipped+=missed;
    if(!entry||!count||!valid(entry.packet)||entry.packet.id<=done){
      videoStats.unmatched++;
      return failSink(s,'timestamp');
    }
    const {packet,drawStart}=entry;
    if(m.width!==packet.frame.w||m.height!==packet.frame.h)return failSink(s,'dimensions');
    let replaced=0,credit=0;
    for(const [key,r] of s.pending){
      s.pending.delete(key);
      if(key===pts)break;
      replaced++;
      if(!r.packet.frame.path)credit=r.packet.id;
    }
    const discarded=Math.max(0,replaced-missed);
    drops+=discarded;
    videoStats.discarded+=discarded;
    if(s.spare&&s.spare.packet===packet){dispose(s.spare);s.spare=null}
    s.ticket=s.el.requestVideoFrameCallback(s.observe);
    if(videoSurface!==s){showSurface(s);regionalFront(null)}
    const presentation=m.presentationTime;
    const extra={
      videoTimestamp:pts,videoSubmittedAt:drawStart,videoCallbackAt:at,
      videoFrames:m.presentedFrames,videoMissed:missed,videoDiscarded:discarded,
      presentedAt:presentation,expectedDisplayAt:m.expectedDisplayTime,
      presentationInterval:s.previous===null?0:presentation-s.previous,
      compositorAge:clockAge(packet.frame.seq,presentation),compositorDelay:presentation-drawStart,
      callbackLag:at-presentation,drawTime:entry.writeCost
    };
    s.previous=presentation;
    complete(entry,drawStart,at,extra);
    markPresented(at,stamp);
    if(credit&&flags.ack==='display')acknowledge(credit);
  }
  function startSink(frame){
    const el=document.createElement('video');
    el.autoplay=true;el.playsInline=true;el.muted=true;
    el.disablePictureInPicture=true;
    el.width=frame.w;el.height=frame.h;
    el.setAttribute('aria-label',view.getAttribute('aria-label'));
    // Start the video below the previous surface and reveal it atomically
    // from the first callback, so switching never paints a blank rectangle.
    el.style.cssText='position:absolute;inset:0;width:100%;height:100%;object-fit:cover;pointer-events:none';
    const track=new MediaStreamTrackGenerator({kind:'video'});
    const s=sink={el,track,writer:track.writable.getWriter(),pending:new Map(),held:null,spare:null,
      lastId:0,pts:-1,lastCount:0,previous:null,writing:true};
    s.observe=(now,m)=>onVideo(s,now,m);
    el.onerror=()=>failSink(s,'element');
    track.onended=()=>failSink(s,'track');
    // The element does not consume tracks synchronously on assignment.
    // Wait for attachment so a single first keyframe is sufficient.
    el.addEventListener('loadstart',()=>{
      if(sink!==s)return;
      s.writing=false;
      const next=s.held;
      if(next){s.held=null;paint(next)}
    },{once:true});
    el.srcObject=new MediaStream([track]);
    scene.prepend(el);
    s.ticket=el.requestVideoFrameCallback(s.observe);
    el.play().catch(()=>failSink(s,'play'));
    return s;
  }
  function sendVideo(item){
    const {packet,images,time}=item;
    let s=sink;
    if(!s){
      try{s=startSink(packet.frame)}
      catch{
        failSink(sink,'generator');
        return paint(item);
      }
    }
    if(packet.id<=s.lastId||packet.id<=(s.held?.packet.id||0)) return dispose(item,true);
    if(s.writing){
      if(s.held)dispose(s.held,true);
      s.held=item;
      return;
    }
    let image=images[0];
    if(s.pending.size>=48||image.timestamp<=s.pts){
      s.held=item;
      return failSink(s,s.pending.size>=48?'backlog':'order');
    }
    try{
      if(s.spare)dispose(s.spare);
      s.spare=null;
      s.spare={time,packet,images:[image.clone()]};
      s.pts=image.timestamp;
      s.lastId=packet.id;
      s.writing=true;
      const meta={packet,time,drawStart:performance.now()};
      s.pending.set(s.pts,meta);
      const submitted=s.writer.write(image);
      meta.writeCost=performance.now()-meta.drawStart;
      videoStats.submitted++;
      submitted.then(()=>{
        image.close();
        if(sink!==s)return;
        s.writing=false;
        const next=s.held;
        if(next){s.held=null;paint(next)}
      },()=>{
        image.close();failSink(s,'writer');
      });
    }catch{
      if(s.spare)image.close();
      else s.held=item;
      failSink(s,'submit');
    }
  }
  async function decodeJPEG(packet){
    active++;
    packet.started=performance.now();
    let images=[];
    try{
      const {frame,payload}=packet;
      const parts=frame.merged?[{y:0,h:frame.h,n:payload.byteLength}]:frame.strips;
      let offset=0,y=0;
      const chunks=parts.map(s=>{
        if(s.y!==y || s.h<=0 || s.n<=0 || offset+s.n>payload.byteLength) throw Error('Invalid strip geometry');
        y+=s.h;
        const chunk=payload.subarray(offset,offset+s.n);
        offset+=s.n;
        return chunk;
      });
      if(y!==frame.h || offset!==payload.byteLength) throw Error('Incomplete frame');
      const results=await Promise.allSettled(chunks.map(async (chunk,i)=>{
        const source=new Blob([chunk],{type:'image/jpeg'}),queued=performance.now();
        images[i]=await createImageBitmap(source);
        packet.codecMs=Math.max(packet.codecMs||0,performance.now()-queued);
      }));
      if(results.some(p=>p.status==='rejected') ||
         images.some((img,i)=>img.width!==frame.w || img.height!==parts[i].h)) throw Error('Invalid JPEG');
      const complete=images;images=[];
      stage(packet,complete);
    }catch{
      drops++;
      if(jpegSource===packet){jpegSource=null;requestKey()}
    }finally{
      packet.payload=null;
      for(const image of images) if(image) image.close();
      active--;
      if(pending && socket===ws){
        const next=pending;pending=null;
        decodeJPEG(next);
      }
    }
  }
  // A direct VideoFrame draw can synchronously convert a 1080p YUV image
  // during the display callback. The bitmap paths prepare a complete image
  // before presentation. Bound work after decode and keep reference frames
  // intact in the video decoder.
  async function convertVideo(packet,image,instance){
    if(converting.size>=2){
      if(deferred){deferred.image.close();drops++}
      deferred={packet,image,instance};
      return;
    }
    const job={packet,image,instance};
    converting.add(job);
    try{
      const started=performance.now();
      const bitmap=await createImageBitmap(image);
      packet.composeMs=performance.now()-started;
      if(!job.image||!current(packet,instance)||!valid(packet)) bitmap.close();
      else if(bitmap.width!==packet.frame.w||bitmap.height!==packet.frame.h){
        bitmap.close();
        throw Error('Incomplete video bitmap');
      }else stage(packet,[bitmap]);
    }catch{
      if(job.image && current(packet,instance) && valid(packet)){
        directFallback();
        const original=job.image;job.image=null;
        stage(packet,[original]);
      }
    }finally{
      job.image?.close();
      if(converting.delete(job) && deferred){
        const next=deferred;deferred=null;
        if(!current(next.packet,next.instance)) next.image.close();
        else if(blit==='direct') stage(next.packet,[next.image]);
        else convertVideo(next.packet,next.image,next.instance);
      }
    }
  }
  function decodeVideo(packet,payload){
    if(decoderFailure) return;
    if(!window.VideoDecoder || !window.EncodedVideoChunk) return fallback('unavailable');
    const {frame,id}=packet;
    const channel=channels[frame.path||0],waiting=channel.waiting;
    const fail=reason=>frame.path?closeSide():fallback(reason);
    if(frame.avcAvailable!==true && !(frame.native===true && frame.avcAvailable!==false)) return fallback('disabled');
    const codec=frame.codec==='h264'?(frame.avc||'avc1.42C02A'):frame.codec;
    const profile=codec+'-'+frame.w+'x'+frame.h;
    // Never skip an undecoded reference frame and continue the same chain.
    if(profile!==channel.profile || waiting.size>=12){
      if(waiting.size>=12 && ++channel.resets>2) return fail('backlog');
      closeChannel(channel);
      if(!frame.key) return requestKey();
    }
    try{
      if(!channel.video){
        const instance=new VideoDecoder({
          output(image){
            const decodedAt=performance.now();
            if(channel.video!==instance){image.close();return}
            const p=waiting.get(image.timestamp);
            if(!p){image.close();return}
            p.codecMs=decodedAt-p.queuedAt;
            waiting.delete(image.timestamp);
            const v=image.visibleRect;
            if(image.displayWidth!==p.frame.w||image.displayHeight!==p.frame.h||
               !(image.codedWidth==null||p.frame.w<=image.codedWidth)||
               !(image.codedHeight==null||p.frame.h<=image.codedHeight)||
               image.rotation||image.flip||v&&(v.width!==p.frame.w||v.height!==p.frame.h||
                 !Number.isSafeInteger(v.x)||!Number.isSafeInteger(v.y)||v.x<0||v.y<0||
                 !(image.codedWidth==null||v.x+v.width<=image.codedWidth)||
                 !(image.codedHeight==null||v.y+v.height<=image.codedHeight))){
              image.close();fail('dimensions');return;
            }
            channel.resets=0;
            if(blit==='direct'||blit==='video') stage(p,[image]);
            else{
              p.videoAt=performance.now();
              convertVideo(p,image,instance);
            }
          },
          error(){if(channel.video===instance) fail()}
        });
        channel.video=instance;
        channel.profile=profile;
        instance.configure({codec,codedWidth:frame.w,codedHeight:frame.h,colorSpace:{fullRange:true,matrix:'smpte170m',primaries:'bt709',transfer:'bt709'},optimizeForLatency:true,...(hw?{hardwareAcceleration:hw}:{})});
      }
      // Keep native media timestamps at the recorded capture cadence.
      // Independent decoders each have their own reference queue.
      let timestamp=blit==='video'?Math.max(1,Math.round(packet.captureMs*1000)):id*1000;
      while(waiting.has(timestamp))timestamp++;
      if(tiles?.readLight)payload=tiles.readLight(packet,payload);
      const chunk=new EncodedVideoChunk({type:frame.key?'key':'delta',timestamp,data:payload});
      packet.started=performance.now();
      waiting.set(chunk.timestamp,packet);
      packet.queuedAt=performance.now();
      channel.video.decode(chunk);
    }catch{fail()}
  }
}
function toast(msg){
  text($('toast'),msg);
  $('toast').hidden=false;
  clearTimeout(toastTimer);
  toastTimer=setTimeout(()=>$('toast').hidden=true,2400);
}
function setPanel(name=''){
  if(name==='destinations')refreshSites?.(true);
  if(name==='paint')releaseAll();
  panel=name;
  $('panel').hidden=!name;
  for(const s of all('#panel section')) s.hidden=s.id!==name;
  for(const b of all('[data-panel]:not([data-panel=cluster])')) b.setAttribute('aria-expanded',b.dataset.panel===name);
  if(name){
    $('hud').hidden=false;
    $('unhide').hidden=true;
    text($('title'),{destinations:'Destinations',armada:'Orbital fleet',terminals:'Space elevator',paint:'Pixel art',help:'Flight controls',crew:'Pilots'}[name]);
    $('panel').scrollTop=0;
    $(name).scrollTop=0;
    if(data) detail(data);
  }
}
function dock(open){
  if(!open)cancelInspector();
  inspecting=open;
  $('inspector').hidden=$('cluster').hidden=!open;
  document.querySelector('[data-panel=cluster]').setAttribute('aria-expanded',open);
  if(open){
    $('inspector').scrollTop=0;
    $('hud').hidden=false;
    $('unhide').hidden=true;
    if(data) detail(data);
  }else{
    clearOverlay();
    selected=pinned=null;
  }
  if(keepMeter)updateMeter(performance.now());
}
function toggle(name){
  if(name==='cluster') dock(!inspecting);
  else setPanel(panel===name?'':name);
}
function hud(){
  setPanel();
  if(!window.periLoadMap?.hide())$('hud').hidden=!$('hud').hidden;
  $('unhide').hidden=!$('hud').hidden;
  if($('hud').hidden) showEye();
}
function showEye(){
  if(!matchMedia('(pointer:coarse)').matches) return;
  $('unhide').classList.add('active');
  clearTimeout(unhideTimer);
  unhideTimer=setTimeout(()=>$('unhide').classList.remove('active'),2000);
}
async function fullscreen(){
  try{
    if(document.fullscreenElement) await document.exitFullscreen();
    else if(document.documentElement.requestFullscreen) await document.documentElement.requestFullscreen();
    else toast('Use your browser’s fullscreen control');
  }catch{toast('Fullscreen is unavailable in this browser')};
}
const nearestSettlement=document.createElement('button');
nearestSettlement.className='tetherFlight';
nearestSettlement.hidden=true;
nearestSettlement.innerHTML='<i></i><b>Nearest settlement</b><small></small>'+icon('arrow');
nearestSettlement.onclick=()=>{
  const body=data?.bodies.find(b=>b.id===data.near&&b.towns);
  if(!body)return;
  releaseAll();
  destination=body.id;
  control('travel',performance.now(),{town:'nearest',dest:body.id});
  setPanel();
  toast(body.name+' · Nearest settlement');
};
$('targets').before(nearestSettlement);
const refreshSites=window.periSites?.({$,text,control,toast,releaseAll,setPanel,setDestination:v=>destination=v,bodies:()=>data?.bodies,near:()=>data?.near});
const cableStops=[
  ['estuary','Aster','Ocean city',0],
  ['gantry','Ocean gantry','Transfer ring',0],
  ['flyover','Freight piers','Cargo district',0],
  ['quaywall','Waterline','From the bay',0],
  ['skyrail','Aster shuttle','Ride inside · Free look',0],
  ['skywalk','Promenade','Pedestrian bridge',0],
  ['avenue','Seafront','Street traffic',0],
  ['platform','Departure gate','At the platform',0],
  ['climber','Observation car','Ride inside · Free look',0],
  ['highwire','High station','Above the atmosphere',0],
  ['caldera','Caldera','Lunar terminal',2],
  ['summit','Caldera skyline','From above',2],
  ['liftyard','Freight yard','Industrial rim',2],
  ['lunarrail','Caldera shuttle','Ride inside · Free look',2],
  ['ashwalk','Ash bridge','Pedestrians',2],
  ['avenue2','Caldera Arc','Street traffic',2],
  ['lunarport','Departure gate','At the platform',2]
];
function cableVisible(key,body){
  return !!body?.tether&&(!body.cableStops||body.cableStops.includes(key))
}
function cableFlight(request){
  const stop=cableStops.find(([key])=>key===request);
  if(!stop||!cableVisible(request,data?.bodies?.[0]))return false;
  releaseAll();
  destination=stop[3];
  control('travel',performance.now(),{terminal:request});
  setPanel();
  toast(stop[1]+' · '+stop[2]);
  return true;
}
if($('tetherMenu')){
  $('tetherMenu').onclick=()=>setPanel('terminals');
  $('tetherBack').onclick=()=>setPanel('destinations');
  for(const [i,[key,label,caption]] of cableStops.entries()){
    if(i===0||key==='climber'||key==='caldera'){
      const h=document.createElement('div');h.className='cap';
      h.dataset.cableGroup=i===0?'sea':key==='climber'?'line':'moon';
      text(h,i===0?'Pelagos':key==='climber'?'10,000 km cable':'Cinder');
      $('terminals').append(h);
    }
    const b=document.createElement('button');
    b.className='tetherFlight';b.dataset.cable=key;
    b.innerHTML='<i></i><b></b><small></small>'+icon('arrow');
    text(b.querySelector('b'),label);
    text(b.querySelector('small'),caption);
    b.onclick=()=>cableFlight(key);
    $('terminals').append(b);
  }
}
function syncCableMenu(body){
  const button=$('tetherMenu');
  if(!button)return;
  const stamp=body?.tether?(body.cableStops?.join(',')??'*'):'-';
  if(button.dataset.stops===stamp)return;
  button.dataset.stops=stamp;
  const groups=new Set();
  for(const entry of $('terminals').querySelectorAll('[data-cable]')){
    const key=entry.dataset.cable;
    entry.hidden=!cableVisible(key,body);
    if(!entry.hidden)groups.add(key==='climber'||key==='highwire'?'line':cableStops.find(q=>q[0]===key)[3]===2?'moon':'sea');
  }
  for(const h of $('terminals').querySelectorAll('[data-cable-group]'))h.hidden=!groups.has(h.dataset.cableGroup);
  button.hidden=!groups.size;
  if(button.hidden&&panel==='terminals')setPanel('destinations');
}
const flyBy=['Lead ship','Docking bay','Escort','Capital','Ferry quay'];
const capitals=[
  ['Seed vault',72000,'M2 14l5-3 7-5 12-1 12 4 7 4 8 3-8 3-7 4-12 4-12-1-7-5-5-3zM15 14L21 8l9 1 7 4-11-1zM15 18l6 6 9-1 7-4-11 1zM2 16h51'],
  ['Reservoir ship',52500,'M2 13h7l5-5h22l8 5 9 3-9 3-8 5H14l-5-5H2zM15 8v16M22 8v16M29 8v16M36 8v16M4 16h49'],
  ['Orbital mill',64000,'M2 13h4V6h33v5h5v2l9 3-9 3v5H14v-5H2zM7 10h28v4H7zM18 18h17v4H18zM37 9v14'],
  ['Solar forge',58000,'M2 14h8l-1-6 7 5-2-8 9 8-2-10 9 10V4l8 9 15 3-15 3-8 9v-9l-9 10 2-10-9 8 2-8-7 5 1-6H2zM3 16h50'],
  ['Interferometer',76500,'M2 14h8L16 7l12-3 20 4-18-1-13 6 29 1 7 2-7 2-29 1 13 6 18-1-20 4-12-3-6-7H2zM4 16h49M38 7v18']
];
const hullProfiles=[
  ['Garden liner',2112,'M2 14h5l4-3h30l8 3 6 2-6 2-8 3H11l-4-3H2zM16 5h4v22h-4zM34 5h4v22h-4zM25 14h5m-5 4h5M3 16h48'],
  ['Lift tanker',1584,'M3 13h8v6H3zM11 16h42l-4 4h-5V10h5l4 6M13 11q0-4 4-4h21q4 0 4 4t-4 4H17q-4 0-4-4zM13 21q0-4 4-4h21q4 0 4 4t-4 4H17q-4 0-4-4zM22 7v18m11-18v18'],
  ['Rail tender',1248,'M2 12h41l9 4-9 4H2v-3h36v-2H2zM11 12V6h12v6M11 20v6h12v-6m7-8V8h7v4m-7 8v4h7v-4M7 9v14'],
  ['Solar foundry',1800,'M3 13h34l5-3 10 5v2l-10 5-5-3H3zM12 5h21v8H12zm0 14h21v8H12zM19 5v22M26 5v22M4 16h38'],
  ['Survey array',1440,'M3 13h35v6H3zM13 13V6h13v7m-13 6v7h13v-7m-6-13v20M47 4q-18 12 0 24zM47 10l7 6-7 6M8 10v12']
];
let flyBySite=3;
function flyFleet(world,index,site){
  const name=data?.bodies[world]?.fleet?.[index];
  if(!name||!flyBy[site])return;
  releaseAll();
  destination=world;
  control('travel',performance.now(),{fleet:{world,index,site}});
  setPanel();
  toast(name+' · '+flyBy[site]);
}
function openFleet(world,back){
  const planet=data?.bodies[world];
  if(!planet?.fleet?.length)return;
  text($('fleetWorld'),planet.name);
  $('armada').style.setProperty('--tone',bodyColors[world]);
  const top=$('destinations').scrollTop;
  $('fleetBack').onclick=()=>{
    setPanel('destinations');
    $('destinations').scrollTop=top;
    back.focus({preventScroll:true});
  };
  const rows=$('fleetShips');
  rows.replaceChildren();
  const views=[];
  for(const [index,name] of planet.fleet.entries()){
    const entry=document.createElement('button');
    // Match the style and longitudinal hull dimension in habitat-fleet.mjs.
    const style=(world+2*index)%5,key=(7*world+13*index+23)%29;
    entry.innerHTML='<svg viewBox="0 0 56 32" aria-hidden="true"><path/></svg><span><b></b><small></small></span><i></i>'+icon('arrow');
    text(entry.querySelector('b'),name);
    views.push(site=>{
      const [role,half,path]=(site>=3?capitals:hullProfiles)[style];
      const flagship=site>=3&&index===4;
      const metres=flagship?[2020000,3040000,370000,2660000,2200000][world]:
        2*(half+(site>=3?1650*(key%7-3):35*(key%5-2)));
      entry.querySelector('svg path').setAttribute('d',path);
      text(entry.querySelector('small'),flagship?'Flagship · '+role:role);
      text(entry.querySelector('i'),(metres/1000).toFixed(flagship?0:site>=3?1:2)+' km');
    });
    entry.onclick=()=>flyFleet(world,index,flyBySite);
    if(index===4)rows.prepend(entry);else rows.append(entry);
  }
  function select(index){
    flyBySite=index;
    for(const el of all('#flyBy button'))el.setAttribute('aria-pressed',Number(el.dataset.site)===index);
    for(const update of views)update(index);
  }
  for(const el of all('#flyBy button'))el.onclick=()=>select(Number(el.dataset.site));
  select(flyBySite);
  setPanel('armada');
  $('fleetBack').focus({preventScroll:true});
}
function withFleet(row,b){
  if(!b.fleet?.length)return row;
  const group=document.createElement('div'),open=document.createElement('button');
  open.className='fleetLink';
  open.dataset.world=b.id;
  open.setAttribute('aria-label',b.name+' orbital fleet');
  open.setAttribute('aria-controls','armada');
  open.innerHTML='<svg viewBox="0 0 26 20" aria-hidden="true"><path d="M2 2l9 4-9 2 2-3zM2 12l9 4-9 2 2-3zM13 6l11 4-11 4 2-4z"/></svg>Orbital fleet <span>'+b.fleet.length+' formations</span>'+icon('arrow');
  open.onclick=()=>openFleet(b.id,open);
  group.append(row,open);
  return group;
}
function flyCarrier(){
  if(!data?.bodies[5]?.carrier)return;
  releaseAll();
  destination=5;
  control('travel',performance.now(),{carrier:1});
  setPanel();
  toast('Carrier approach · Kalyx');
}
function go(id,low=false){
  if(!data) return;
  const b=data.bodies.find(b=>b.id===id);
  if(!b||b.reference) return;
  const returnToRim=vortex(b)&&data.mode==='manual'&&data.agl<.15;
  if(low&&!returnToRim&&b.descent&&data.near===id&&(data.mode==='surface'||data.agl<(vortex(b)?.36:.33)))return land(id);
  releaseAll();
  destination=id;
  control('travel',performance.now(),low?{surface:id}:{jump:id});
  setPanel();
  toast((low?station(b)?'Station pass · ':vortex(b)?'Storm pass · ':'Surface pass · ':'Approaching ')+b.name);
}
function land(id=data?.target??data?.near){
  const b=data?.bodies.find(b=>b.id===id);
  if(!b?.descent)return;
  releaseAll();
  destination=id;
  control('travel',performance.now(),{land:id});
  setPanel();
  toast((vortex(b)?'Into the eye · ':b.descent==='clouds'?'Into the clouds · ':'Descending · ')+b.name);
}
function flyNadir(){
  if(!data?.bodies[5]?.horizon)return;
  releaseAll();
  destination=null;
  control('travel',performance.now(),{horizon:1});
  setPanel();
  toast('Nadir · Black hole');
}
function flyBinary(){
  if(!data?.bodies[5]?.kestrel)return;
  releaseAll();
  destination=null;
  control('travel',performance.now(),{kestrel:1});
  setPanel();
  toast('Kestrel · Binary survey');
}
function flyBasin(place){
  if(!data?.bodies[0]?.[place+'s'])return;
  releaseAll();
  destination=0;
  control('travel',performance.now(),{[place]:1});
  setPanel();
  toast(place==='lake'?'Lake Orra · Pelagos':'Limestone galleries · Pelagos');
}
function flyRiver(){
  if(!data?.bodies[0]?.river) return;
  releaseAll();
  destination=0;
  control('travel',performance.now(),{river:1});
  setPanel();
  toast('River landing · Pelagos');
}
function flyShore(){
  if(!data?.bodies[0]?.shore) return;
  releaseAll();
  destination=0;
  control('travel',performance.now(),{shore:1});
  setPanel();
  toast('Tide line · Pelagos');
}
function flyOutpost(world,site=0){
  const b=data?.bodies?.[world],name=b?.ports?.[site];
  if(!name)return;
  releaseAll();
  destination=world;
  control('travel',performance.now(),{settlement:{world,site}});
  setPanel();
  toast(name+' · '+b.name);
}
function flyHaven(which=0){
  const name=data?.bodies?.[0]?.ports?.[which];
  if(!name)return;
  releaseAll();
  destination=0;
  control('travel',performance.now(),{settlement:{world:0,site:which}});
  setPanel();
  toast(name+' · Pelagos');
}
function flyPort(which=0){
  const name=data?.bodies[1]?.ports?.[which]||data?.bodies[1]?.habitats?.[which];
  if(!name)return;
  releaseAll();
  destination=1;
  control('travel',performance.now(),which<4?{habitat:which}:{settlement:{world:1,site:which}});
  setPanel();
  toast(name+' · Aurelia');
}
function flySkyway(request){
  const id=request==='moonrise'?2:0;
  if(data?.bodies[id]?.skyway!==request) return;
  releaseAll();
  destination=id;
  control('travel',performance.now(),{skyway:request});
  setPanel();
  toast(id?'Pelagos over Cinder':'Aurelia over Pelagos');
}
function flyAurora(){
  if(!data?.bodies[4]?.aurora) return;
  releaseAll();
  destination=4;
  control('travel',performance.now(),{aurora:1});
  setPanel();
  toast('Southern lights · Glacia');
}
function flyForest(){
  if(!data?.bodies[0]?.forest) return;
  releaseAll();
  destination=0;
  control('travel',performance.now(),{forest:1});
  setPanel();
  toast('Forest clearing · Pelagos');
}
function dive(){
  if(!data?.bodies[1]?.rings) return;
  releaseAll();
  destination=1;
  control('travel',performance.now(),{ring:1});
  setPanel();
  toast('Crossing Aurelia’s rings · C down · Space up · Z assist');
}
function toggleNames(){
  names=!names;
  $('names').setAttribute('aria-pressed',names);
  if(data) project(data);
}
function follow(id){
  const peer=data?.peers.find(p=>p.id===id);
  if(!peer) return;
  releaseAll();
  destination=null;
  control('travel',performance.now(),{follow:id});
  setPanel();
  toast('Rendezvous · '+peer.name);
}
function reset(){
  releaseAll();
  destination=null;
  control('travel',performance.now(),{reset:true});
  setPanel();
  toast('Returning to start');
}
const movement=new Set(['KeyW','KeyS','KeyA','KeyD','KeyQ','KeyE','KeyC','ShiftLeft','ShiftRight','ControlLeft','ControlRight','Space','ArrowUp','ArrowDown','ArrowRight','ArrowLeft']);
function toggleLevel(){
  const level=$('level').getAttribute('aria-pressed')!=='true';
  $('level').setAttribute('aria-pressed',String(level));
  control('level',performance.now(),{level});
  toast(level?'Flight assist · Approach braking and auto-level':'Manual flight · Free roll');
}
$('level').onclick=toggleLevel;
window.periLoadMap?.bind(send);
$('loadMap').onclick=()=>window.periLoadMap?.next();
// Save the player's last rendered image and the physical camera for that image.
// Deliberately omit the HUD, client-side turn prediction, peers, IDs and URLs.
// No capture work until the player invokes Save view.
let shownView=null, copyBands=null, savingView=false;
function copyLitScene(dest,w,h){
  if(isWhole(shownView))return player.copyLit(dest,w,h);
  else if(shownView.shard)return copyBands(dest,w,h);
  else{
    dest.drawImage(videoSurface?.el||view,0,0,w,h);
    return copyBands?.(dest,w,h);
  }
}
function localPose(f){
  const vector=v=>[v?.[0],v?.[1],v?.[2]];
  const pose={w:f.w,h:f.h,t:f.t,tanHalf:f.tanHalf,near:Number.isInteger(f.near)?f.near:null,pos:vector(f.pos),
    forward:vector(f.forward),right:vector(f.right),up:vector(f.up)};
  if(![pose.w,pose.h,pose.t,pose.tanHalf,...pose.pos,...pose.forward,
    ...pose.right,...pose.up].every(Number.isFinite))throw Error('Incomplete camera');
  return pose;
}
function withPose(png,pose){
  // PNG tEXt before the fixed 12-byte IEND. The camera payload is ASCII.
  const text=new TextEncoder().encode('PerihelionCamera\0'+JSON.stringify(pose));
  const chunk=new Uint8Array(12+text.length);
  const fields=new DataView(chunk.buffer);
  fields.setUint32(0,text.length);
  chunk.set([116,69,88,116],4);
  chunk.set(text,8);
  let crc=-1;
  for(let i=4;i<chunk.length-4;i++){
    crc^=chunk[i];
    for(let n=0;n<8;n++)crc=(crc>>>1)^((crc&1)?0xedb88320:0);
  }
  fields.setUint32(chunk.length-4,~crc);
  return new Blob([png.slice(0,-12),chunk,png.slice(-12)],{type:'image/png'});
}
async function saveView(){
  if(savingView)return;
  if(!shownView)return toast('Waiting for a picture');
  savingView=true;
  try{
    const pose=localPose(shownView);
    const out=document.createElement('canvas');
    const painted=ink.surface;
    if(painted){pose.w=painted.width;pose.h=painted.height}
    out.width=pose.w;out.height=pose.h;
    const dest=out.getContext('2d',{alpha:false});
    if(painted)dest.drawImage(painted,0,0);
    else if(shownView.shard||isWhole(shownView))copyBands(dest,pose.w,pose.h);
    else{
      dest.drawImage(videoSurface?.el||view,0,0,pose.w,pose.h);
      copyBands?.(dest,pose.w,pose.h);
    }
    const png=await new Promise(resolve=>out.toBlob(resolve,'image/png'));
    if(!png||png.type!=='image/png')throw Error('PNG unavailable');
    const link=document.createElement('a');
    link.download='Perihelion-'+new Date().toISOString().replace(/[:.]/g,'-')+'.png';
    link.href=URL.createObjectURL(withPose(png,pose));
    try{link.click()}finally{setTimeout(()=>URL.revokeObjectURL(link.href),60000)}
    toast('Saving view and game camera to PNG');
  }catch{toast('Could not save this view. Try again on the next picture.')}
  finally{savingView=false}
}
const photo=document.createElement('button');
photo.id='saveView';
photo.type='button';
photo.className='row';
photo.title='Download the rendered picture and its in-game camera. Nothing is uploaded.';
photo.innerHTML='<svg aria-hidden="true" viewBox="0 0 24 24"><path d="M3 7h4l2-3h6l2 3h4v13H3Z"/><circle cx="12" cy="13" r="4"/></svg>Save view<kbd>F8</kbd>';
$('hide')?.after(photo);
photo.onclick=e=>{if(e.isTrusted)saveView()};
const shortcuts={F7:()=>toggle('paint'),Backquote:()=>window.periLoadMap?.next(),IntlBackslash:()=>window.periLoadMap?.next(),KeyZ:toggleLevel,KeyM:()=>toggle('destinations'),KeyG:()=>toggle('cluster'),KeyP:()=>toggle('crew'),Slash:()=>toggle('help'),KeyL:()=>go(data?.target??data?.near,true),KeyX:()=>land(),KeyB:dive,KeyJ:flyRiver,BracketLeft:()=>flyBasin('cave'),BracketRight:()=>flyBasin('lake'),KeyU:flyShore,KeyV:flyForest,KeyT:()=>flyPort(),KeyI:()=>flyHaven(),Backslash:()=>flyOutpost(2),KeyY:flyAurora,KeyK:flyBinary,KeyO:flyNadir,KeyF:fullscreen,KeyH:hud,KeyN:toggleNames,KeyR:reset,Escape:()=>{if($('hud').hidden) hud();else if(panel) setPanel();else dock(false)}};
window.addEventListener('keydown',e=>{
  if(daylight?.key(e))return;
  if(e.metaKey||e.altKey||e.ctrlKey&&!movement.has(e.code)) return;
  if(e.target===$('history') && ['ArrowLeft','ArrowRight','End'].includes(e.code)){
    if(!e.repeat||e.code!=='End') pin(e.code==='End'?null:(pinned?cursor:timeline.length-1)+(e.code==='ArrowRight'?1:-1));
    e.preventDefault();
    return;
  }
  if(movement.has(e.code)){
    if(e.code==='Space' && e.target.matches('button:focus-visible')) return;
    e.preventDefault();
    if(!keys.has(e.code)){keys.add(e.code);control('press',e.timeStamp)}
    return;
  }
  if(e.repeat) return;
  if(e.code==='F8'&&e.isTrusted){e.preventDefault();saveView();return}
  if(/^Digit[1-9]$/.test(e.code)) go(+e.code.slice(-1)-1);
  else if(shortcuts[e.code]){ e.preventDefault();shortcuts[e.code](); }
});
window.addEventListener('keyup',e=>{if(keys.delete(e.code)) control('release',e.timeStamp)});
function releaseAll(){
  const held=keys.size || joystick.size || pushes.size;
  zoom?.release();
  const settle=shortPulse&&drag?.moved?{lookEdge:true}:null;
  keys.clear();joystick.clear();pushes.clear();drag=stick=null;
  clearTimeout(lookTimer);lookTimer=0;
  $('stick').children[1].style.transform='';
  for(const b of all('[data-thrust]')) b.classList.remove('on');
  control(held?'release':'',0,settle);
  dx=dy=lookAt=0;
}
window.addEventListener('blur',releaseAll);
window.addEventListener('pagehide',e=>{
  if(e.persisted)return;
  leaving=true;
  continuity=null;
  send({depart:true});
});
document.addEventListener('visibilitychange',()=>{
  if(!ws&&!document.hidden)connect();
  releaseAll();
  beforeReconnect=0;
  resetStream();
  clearClock();
  send(document.hidden?{pause:true}:{...capabilities,pause:false,keyframe:true});
  if(!document.hidden){lastDisplay=performance.now();megabits=0;control()}
});
document.addEventListener('fullscreenchange',()=>{
  $('full').innerHTML=icon(document.fullscreenElement?'windowed':'fullscreen');
});
// Capture on the stable parent so a context fallback cannot drop a drag.
scene.onpointerdown=e=>{
  if(e.pointerType==='mouse'&&e.button===0&&drag?.id===e.pointerId)endDrag(e);
  if(e.target!==(videoSurface?.el||view)||drag||e.button!==0) return;
  if(panel) setPanel();
  if($('hud').hidden) showEye();
  // The window handlers also cover failed capture and canvas replacement.
  try{scene.setPointerCapture(e.pointerId)}catch{}
  drag={id:e.pointerId,x:e.clientX,y:e.clientY,stamp:e.timeStamp,raw:-1};
};
function pan(e){
  if(!drag||drag.id!==e.pointerId)return;
  // Capture can fail and the button can then be released outside the page.
  if(e.pointerType==='mouse' && e.type!=='pointerup' && !(e.buttons&1))return endDrag(e);
  const {clientX:x,clientY:y,timeStamp:t}=e;
  // Process each absolute endpoint once. Coalesced pointermove callbacks
  // can arrive after newer raw samples or precede the matching raw update.
  if(t<drag.stamp || (e.type==='pointermove' && t<=drag.raw))return;
  drag.stamp=t;
  if(e.type==='pointerrawupdate')drag.raw=t;
  if(x===drag.x && y===drag.y)return;
  const scale=1.65/Math.max(310,Math.min(innerHeight,innerWidth));
  if(!lookAt)lookAt=t;
  const turn=[(x-drag.x)*scale,(y-drag.y)*scale],[lx,ly]=zoom?zoom.pan(...turn):turn;
  dx+=lx;
  dy+=ly;
  aim?.moved(t);
  drag.moved=true;
  drag.x=x;drag.y=y;
  if(!dx&&!dy)lookAt=0;
  if(e.type!=='pointerup')flushLook();
}
function endDrag(e){
  if(drag?.id!==e.pointerId)return;
  if(e.type==='pointerup')pan(e);
  if(shortPulse&&drag.moved)control('',0,{lookEdge:true});
  else if(dx||dy)control();
  drag=null;
}
if(rawPointer)window.addEventListener('pointerrawupdate',pan,{passive:true,capture:true});
window.addEventListener('pointermove',pan,{passive:true,capture:true});
window.addEventListener('pointerup',endDrag,true);
window.addEventListener('pointercancel',endDrag,true);
// A mouse can lose capture while still pressed. The existing window-level
// move and up handlers can finish that drag. Release on cancellation, blur,
// loss without a held button, or the first buttons-up movement.
scene.onlostpointercapture=e=>{
  if(e.pointerType==='mouse'&&(e.buttons&1))return;
  endDrag(e);
};
$('stick').onpointerdown=e=>{
  if(stick!==null) return;
  stick=e.pointerId;
  $('stick').setPointerCapture(stick);
  $('stick').onpointermove(e);
};
$('stick').onpointermove=e=>{
  if(e.pointerId!==stick) return;
  const box=$('stick').getBoundingClientRect();
  const x=e.clientX-box.x-box.width/2,y=e.clientY-box.y-box.height/2;
  const fac=30/Math.max(30,Math.hypot(x,y));
  $('stick').children[1].style.transform='translate('+x*fac+'px,'+y*fac+'px)';
  const old=Array.from(joystick).join();
  joystick.clear();
  if(Math.abs(x*fac)>10) joystick.add(x<0?'KeyA':'KeyD');
  if(Math.abs(y*fac)>10) joystick.add(y<0?'KeyW':'KeyS');
  if(joystick.size) zoom?.lower();
  if(old!==Array.from(joystick).join()) control('stick',e.timeStamp);
};
$('stick').onlostpointercapture=()=>{
  joystick.clear();stick=null;
  $('stick').children[1].style.transform='';
  control('release',performance.now());
};
for(const b of all('[data-thrust]')){
  b.onpointerdown=e=>{zoom?.lower();b.setPointerCapture(e.pointerId);pushes.set(e.pointerId,b.dataset.thrust);b.classList.add('on');control('press',e.timeStamp)};
  b.onlostpointercapture=e=>{pushes.delete(e.pointerId);b.classList.remove('on');control('release',e.timeStamp)};
}
for(const b of all('[data-panel]')) b.onclick=()=>toggle(b.dataset.panel);
$('exit').onclick=()=>setPanel();
$('clusterExit').onclick=()=>dock(false);
$('full').onclick=fullscreen;
$('hide').onclick=$('unhide').onclick=hud;
$('names').onclick=toggleNames;
$('descend').onclick=()=>go(data?.target??destination??data?.near,true);
function delivery(bands,dual=false,automatic=false,source=2){
  if((bands||dual)&&!canAVC)return;
  if(bands&&(!window.periTiles||bands>(data?.maxBands??0)))return;
  if(regionReturn){
    regionReturn=null;
    if(!bands&&!dual&&!automatic&&!tileCount&&!autoRegions)prepareDelivery();
  }
  if(bands===tileCount&&dual===multi&&autoRegions===automatic&&!decoderFailure)return;
  cropDeadline=0;cropPending=false;
  autoRegions=automatic;
  elastic=automatic||(!dual&&bands>1&&args.get('elastic')!=='0');
  if(!automatic||!data?.shard)tileCount=bands;
  if(automatic||bands)preferredBands=bands;
  if(bands)bandSource=source;
  multi=dual;
  if((bands||dual||automatic)&&streamPreference==='jpeg')streamPreference=automatic?'auto':'h264';
  decoderFailure=false;
  prepareDelivery();
  send({...capabilities,...topology(),codec:streamPreference,codecs:canAVC?['jpeg','h264']:['jpeg'],keyframe:true});
  toast(automatic?'Automatic CPU allocation':bands?'Opening '+bands+' CPU regions':multi?'Alternating two video paths':'Returning to one video path');
  if(data) detail(data);
}
$('pathToggle').onclick=()=>delivery(0,!multi);
$('regionToggle').onclick=()=>{
  if(tileCount||autoRegions)return delivery(0);
  if(preferredBands&&preferredBands<=data?.maxBands)return delivery(preferredBands,false,false,bandSource);
  delivery(0,false,true);
};
$('transport').ontoggle=()=>{if(data&&$('transport').open)detail(data)};
for(const b of all('[data-bands]'))b.onclick=()=>{
  if(!b.disabled)delivery(Number(b.dataset.bands)||0,false,b.dataset.bands==='auto');
};
$('dive').onclick=dive;
$('resetFlight').onclick=reset;
$('overlay').onclick=()=>{
  overlay=pinned?true:!overlay;
  if(pinned) pin(null);
  $('overlay').setAttribute('aria-pressed',overlay);
  if(!overlay) clearOverlay();
  else if(data) boundaries(data);
};

function initTargets(bodies){
  if($('tetherMenu'))$('tetherMenu').hidden=!bodies[0]?.tether;
  $('targets').dataset.armada=String(!!bodies[0]?.fleet);
  if(panel==='armada')setPanel('destinations');
  $('targets').dataset.vortex=String(vortex(bodies[1]));
  $('targets').replaceChildren();
  text($('lastKey'),bodies.filter(b=>!b.reference).length);
  $('targets').dataset.reference=String(!!bodies[5]?.reference);
  for(const name of ['lake','cave'])$(name+'Label').hidden=$(name+'Key').hidden=!bodies[0]?.[name+'s'];
  $('riverLabel').hidden=$('riverKey').hidden=!bodies[0]?.river;
  $('shoreLabel').hidden=$('shoreKey').hidden=!bodies[0]?.shore;
  $('ravelLabel').hidden=$('ravelKey').hidden=!bodies[2]?.ports?.length;
  $('havenLabel').hidden=$('havenKey').hidden=!bodies[0]?.ports?.length;
  $('quayLabel').hidden=$('quayKey').hidden=!bodies[1]?.habitats;
  $('auroraLabel').hidden=$('auroraKey').hidden=!bodies[4]?.aurora;
  $('forestLabel').hidden=$('forestKey').hidden=!bodies[0]?.forest;
  $('beltLabel').hidden=$('beltKey').hidden=!bodies[1]?.rings;
  $('openStorm').hidden=!bodies[1]?.stormEye;
  $('beyond').hidden=$('holeKey').hidden=$('holeLabel').hidden=!bodies[5]?.horizon;
  $('flyNadir').onclick=flyNadir;
  $('openTrack').hidden=$('pairLabel').hidden=$('pairKey').hidden=!bodies[5]?.kestrel;
  $('landHint').hidden=$('landKey').hidden=!bodies.some(b=>b.descent);
  for(const b of bodies){
    const row=document.createElement('div');
    row.className='target';
    row.style.setProperty('--tone',bodyColors[b.id]);
    row.innerHTML='<button class="jump"><kbd></kbd><i class="glyph'+(b.id===1?' ring':'')+'"></i><div><span></span><small></small></div>'+icon('arrow')+'</button><button class="land">'+icon('surface')+'Surface</button>';
    text(row.querySelector('kbd'),b.id+1);
    text(row.querySelector('span'),b.name);
    row.querySelector('small').id='dist'+b.id;
    row.firstChild.title='Orbit '+b.name;
    row.lastChild.title='Surface pass · '+b.name;
    if(vortex(b)){
      row.lastChild.title='Visit the Great Spot on '+b.name;
      row.lastChild.innerHTML=icon('surface')+'Storm';
    }
    if(station(b)){
      row.querySelector('.glyph').outerHTML='<svg class="habitat"><use href="#station"/></svg>';
      row.lastChild.title='Station pass · '+b.name;
      row.lastChild.innerHTML=icon('station')+'Inspect';
    }
    if(b.id===5&&b.carrier){
      row.classList.add('shipyard');
      const link=document.createElement('button');
      link.className='river ship';
      link.title='Approach the Kalyx processing carrier';
      link.innerHTML=icon('pilot')+'Kalyx';
      link.onclick=flyCarrier;
      row.lastChild.before(link);
    }
    if(b.id===5 && b.kestrel){
      const link=document.createElement('button');
      link.className='rings';
      link.title='Approach the active binary asteroid (K)';
      link.innerHTML=icon('planet')+'Kestrel';
      link.onclick=flyBinary;
      row.lastChild.before(link);
    }
    if(b.id===0 && b.river){
      const link=document.createElement('button');
      link.className='river';
      link.title='Land beside a river on Pelagos (J)';
      link.innerHTML=icon('water')+'River';
      link.onclick=flyRiver;
      row.lastChild.before(link);
    }
    if(b.id===0 && b.shore){
      const link=document.createElement('button');
      link.className='river shore';
      link.title='Land at the tide line on Pelagos (U)';
      link.innerHTML=icon('water')+'Shore';
      link.onclick=flyShore;
      row.lastChild.before(link);
    }
    if(b.skyway){
      const link=document.createElement('button');
      link.className='river aurora';
      link.title=b.id?'Watch Pelagos from Cinder':'Look toward Aurelia above the cloud tops';
      link.innerHTML=icon('planet')+(b.id?'Moonrise':'Conjunction');
      link.onclick=()=>flySkyway(b.skyway);
      row.lastChild.before(link);
    }
    if(b.id===4 && b.aurora){
      const link=document.createElement('button');
      link.className='river aurora';
      link.title='Approach the southern lights on Glacia (Y)';
      link.innerHTML=icon('planet')+'Aurora';
      link.onclick=flyAurora;
      row.lastChild.before(link);
    }
    if(b.id===0 && b.forest){
      const link=document.createElement('button');
      link.className='river forest';
      link.title='Descend to a forest clearing on Pelagos (V)';
      link.innerHTML=icon('canopy')+'Forest';
      link.onclick=flyForest;
      row.lastChild.before(link);
    }
    if(b.id===0)for(const [place,name,title,key] of [['cave','Caves','Limestone galleries','['],['lake','Lake','Lake Orra',']']]){
      if(!b[place+'s'])continue;
      row.classList.add('basins');
      const link=document.createElement('button');
      link.className='river '+place;
      link.title=title+' ('+key+')';
      link.innerHTML=icon(place==='cave'?'planet':'water')+name;
      link.onclick=()=>flyBasin(place);
      row.lastChild.before(link);
    }
    if(b.id===0&&b.ports?.length){
      row.classList.add('reach');
      const labels=['Haven','Ferry','Breakwater','Freight','Arcade','Overlook','Market','Roofs'];
      for(const [which,title] of labels.slice(0,b.ports.length).entries()){
        const link=document.createElement('button');
        link.title=b.ports[which]+(which?'':' (I)');
        link.dataset.haven=which;
        link.className='river landing';
        link.innerHTML=icon(['skyline','nav','water','derrick','pilot','planet','pilot','skyline'][which])+title;
        link.onclick=()=>flyHaven(which);
        row.lastChild.before(link);
      }
    }
    const complex=frontierSites.find(q=>q.world===b.id);
    if(complex&&b.ports?.length){
      row.classList.add('outpost');
      for(const [which,title] of complex.names.slice(0,b.ports.length).entries()){
        const link=document.createElement('button');
        link.title=b.ports[which];
        link.dataset.outpost=which;
        link.className='river industrial';
        link.innerHTML=icon(['skyline','planet','nav','derrick','nav','planet','pilot','derrick'][which])+title;
        link.onclick=()=>flyOutpost(b.id,which);
        row.lastChild.before(link);
      }
    }
    if(b.id===1 && b.rings){
      const link=document.createElement('button');
      link.className='rings';
      link.title='Dive through Aurelia’s rings (B)';
      link.innerHTML=icon('planet')+'Rings';
      link.onclick=dive;
      row.lastChild.before(link);
    }
    if(b.id===1&&b.habitats?.length>=3){
      row.classList.add('harbor');
      const ports=b.ports||b.habitats;
      for(const [which,title] of ['Quay','Pier','Arrivals','Refinery','Strand','Tram','Exchange','Works'].slice(0,ports.length).entries()){
        const link=document.createElement('button');
        link.title=ports[which]+(which?'':' (T)');
        link.dataset.port=which;
        link.className=which>=4?'river quay metro':'river quay';
        link.innerHTML=icon(['skyline','nav','pilot','derrick','pilot','nav','skyline','derrick'][which])+title;
        link.onclick=()=>flyPort(which);
        row.lastChild.before(link);
      }
    }
    if(b.reference){
      row.firstChild.hidden=true
      row.lastChild.hidden=true
      row.hidden=!b.kestrel
    }
    row.firstChild.onclick=()=>go(b.id);
    row.lastChild.onclick=()=>go(b.id,true);
    $('targets').append(withFleet(row,b));
  }
}
const markers=new Map();
function project(f){
  if(aim)f=aim.camera(f);
  else if(between)f=between.camera(f);
  // Match object-fit:cover, including the cropped field of view on phones.
  const width=innerWidth,height=innerHeight;
  const scale=Math.max(width/f.w,height/f.h);
  const focal=f.h*scale/(2*f.tanHalf);
  const seen=new Set(), accepted=[];
  function label(item,peer){
    if(!peer&&item.reference)return;
    const delta=sub(item.pos,f.pos),depth=dot(f.forward,delta);
    if(depth<=0 || (peer && item.id===f.me)) return;
    const dist=Math.hypot(...delta);
    if(!peer && dist<item.radius*1.6) return;
    let x=width*.5+dot(f.right,delta)*focal/depth;
    let y=height*.5-dot(f.up,delta)*focal/depth;
    if(!peer && f.mode==='orbit' && Math.abs(x-width*.5)<40 && Math.abs(y-height*.5)<40) return;
    const habitat=!peer&&station(item);
    const radius=habitat?focal*item.radius/depth+4:0;
    const north=habitat && x+radius>width-148 && x-radius<148;
    const west=!north && x+radius>width-148;
    if(north) y-=radius*.8;
    else x+=west?-radius:radius;
    if(x<12||x>width-12||y<105||y>height-85) return;
    if(accepted.some(a=>Math.abs(a.x-x)<132&&Math.abs(a.y-y)<50)) return;
    for(const body of f.bodies){
      if(!peer && body.id===item.id) continue;
      const d=sub(body.pos,f.pos),a=dot(d,delta)/dist;
      if(a>0 && a<dist && dot(d,d)-a*a<body.radius**2) return;
    }
    const key=(peer?'p':'b')+item.id;
    accepted.push({x,y});seen.add(key);
    let b=markers.get(key);
    if(!b){
      b=document.createElement(peer?'div':'button');
      b.className=peer?'marker peer':habitat?'marker station':'marker';
      b.innerHTML='<span></span><small></small>';
      text(b.firstChild,item.name);
      if(!peer){ b.onclick=()=>go(item.id); b.title='Fly to '+item.name; }
      markers.set(key,b);
      $('markers').append(b);
    }
    text(b.lastChild,km(dist-(item.radius||0)));
    const px=Math.round(x+(north?0:west?-50:50)),py=Math.round(y-(north?11:17));
    if(b.px!==px||b.py!==py||b.west!==west||b.north!==north){
      b.px=px;b.py=py;b.west=west;b.north=north;
      b.classList.toggle('west',west);
      b.classList.toggle('north',north);
      const shift=north?'-50%,-100%':west?'-100%,-50%':'0,-50%';
      b.style.transform='translate('+px+'px,'+py+'px) translate('+shift+')';
    }
  }
  for(const p of f.peers) label(p,true);
  if(names) for(const b of f.bodies) label(b,false);
  for(const [k,e] of markers) if(!seen.has(k)){e.remove();markers.delete(k)}
}
function update(f,now){
  if($('targets').dataset.reference!==String(!!f.bodies[5]?.reference) ||
    $('targets').dataset.armada!==String(!!f.bodies[0]?.fleet) ||
    $('targets').childElementCount!==f.bodies.length || $('beltKey').hidden===!!f.bodies[1]?.rings ||
    $('lakeKey').hidden===!!f.bodies[0]?.lakes || $('caveKey').hidden===!!f.bodies[0]?.caves ||
    $('riverKey').hidden===!!f.bodies[0]?.river || $('shoreKey').hidden===!!f.bodies[0]?.shore ||
    $('ravelKey').hidden===!!f.bodies[2]?.ports?.length ||
    $('havenKey').hidden===!!f.bodies[0]?.ports?.length || $('quayKey').hidden===!!f.bodies[1]?.habitats || $('auroraKey').hidden===!!f.bodies[4]?.aurora || $('forestKey').hidden===!!f.bodies[0]?.forest || $('targets').dataset.vortex!==String(vortex(f.bodies[1]))) initTargets(f.bodies);
  syncCableMenu(f.bodies[0]);
  if($('hud').hidden) return;
  project(f);
  text($('degrees'),String(Math.round(f.heading)%360).padStart(3,'0')+'°');
  const phase=130-f.heading*2;
  $('ticks').style.backgroundPosition=phase+'px 0,'+phase+'px bottom';
  const autonav=f.mode==='orbit'||f.mode==='surface'||f.mode==='ring'||f.mode==='descent';
  const local=f.agl<.36&&f.bodies.find(b=>b.id===f.near&&b.descent);
  const planet=autonav?f.bodies.find(b=>!b.reference&&b.id===(f.target??destination)):local;
  const leader=f.following&&f.peers.find(p=>p.id===f.following);
  const focus=planet||leader;
  const pass=station(planet) && f.mode==='surface';
  const storm=vortex(planet);
  let state=pass?'Station pass':modes[f.mode]||f.mode;
  if(f.mode==='habitat'&&f.near===0)state='Haven Reach';
  if(f.mode==='habitat'&&f.near>=2)state=f.bodies[f.near]?.ports?.[0]||'Settlement';
  if(f.mode==='habitat'&&f.place!=null)state=f.place||modes.manual;
  if(storm&&planet===local){
    if(f.mode==='surface')state='Storm rim';
    else if(f.mode==='descent')state='Storm dive';
    else if(f.mode==='manual'){
      const radial=sub(f.pos,planet.pos),r=Math.hypot(...radial);
      state=dot(radial,planet.stormEye)>r*.99991?'Storm eye':'Cloud flight';
    }
  }
  const cabin=f.deck;
  const cue=cabin==='out'?'Exiting · Free flight':
    cabin==='boarding'?'Boarding · Look around':
    cabin==='platform'?'Waiting for doors · WASD to fly':
    typeof cabin==='string'&&cabin.startsWith('pickup')?'Boarding in '+cabin.slice(6)+' s · WASD to fly':
    cabin==='open'?'Doors open · Space to exit':
    cabin==='rail'?'WASD walk · Space to exit':
    cabin==='lift'?'Space to exit · Shift+W to hurry to the gate':
    cabin==='queue'?'Waiting for the gate · C to stay':
    cabin==='next'?'Exit at next stop · C to stay':
    Number.isFinite(cabin)?'Exit in '+cabin+' s · C to stay':'';
  text($('mode'),cue||(focus?focus.name+' · ':'')+state);
  $('clearance').hidden=!planet;
  if(planet){
    const gapToHull=station(planet)&&f.near===planet.id;
    const height=gapToHull||planet===local&&!storm?Math.max(0,f.agl):Math.max(0,distance(planet.pos,f.pos)-planet.radius);
    const units=storm&&height<.1?(height*1000).toFixed(1)+' km':height<.001?(height<.00001?(height*1e6).toFixed(1):fmt.format(height*1e6))+' m':km(height);
    let pressure='';
    if(storm&&height<=.214){
      const h=height*1000,T=Math.max(111,165*(1-.248*(h-48)/46));
      const cold=Math.max(0,h-(48+(1-111/165)*46/.248));
      const bar=Math.exp(Math.log(T/165)/.248-cold*165/111/46);
      pressure=' · '+(bar<.1?Math.round(bar*1000)+' mbar':bar.toFixed(2)+' bar');
    }
    text($('clearance'),(station(planet)?'Range ':planet===local&&!storm?'Above surface ':'Alt ')+units+pressure);
  }
  const pair=f.bodies[5]?.kestrel&&distance(f.pos,[-.0452,.0142,.062])<.075;
  if(pair&&!planet){
    $('clearance').hidden=false;
    text($('clearance'),'Barycenter '+(distance(f.pos,[-.0452,.0142,.062])*1000).toFixed(2)+' km');
  }
  const ring=ringHeight(f);
  if(ring){
    $('clearance').hidden=false;
    text($('clearance'),ring);
  }
  const hole=f.bodies[5]?.horizon;
  const rs=hole?distance(f.pos,hole.pos)/hole.radius:Infinity;
  if(rs<1e6){
    $('clearance').hidden=false;
    text($('clearance'),(rs<100?rs.toFixed(2):fmt.format(rs))+' Rₛ · '+(rs<100?'Nadir':'Transit'));
    if(f.mode==='manual')text($('mode'),'Nadir · Free flight');
  }
  const metres=(!!local||pair)&&f.speed<.001;
  const warp=f.speed>=299.792458;
  text($('speedUnit'),warp?'c':metres?'m/s':'km/s');
  text($('speed'),fmt.format(f.speed*(warp?1/299.792458:metres?1e6:1000)));
  $('throttle').firstChild.style.width=Math.max(2,Math.min(158,158*f.speed/52.8))+'px';
  const landing=local&&f.mode==='surface';
  const cloudFlight=storm&&planet===local&&f.mode==='manual';
  const near=cloudFlight||autonav&&!!planet&&(f.mode==='orbit'||landing);
  $('dive').hidden=!(near&&!cloudFlight&&planet?.rings);
  $('descend').hidden=!near;
  if(near){
    if(storm){
      const rim=cloudFlight&&f.agl<.15;
      const eye=landing||cloudFlight&&!rim;
      text($('descend').lastChild,rim?'Rim':eye?'Enter eye':'Storm');
      $('descend').title=eye?'Descend into the Great Spot (X)':'Fly over the Great Spot (L)';
    }else{
      text($('descend').lastChild,station(planet)?'Inspect':landing?planet.descent==='clouds'?'Clouds':'Land':'Surface');
      $('descend').title=station(planet)?'Fly past Meridian':landing?'Descend from the low pass (X)':'Fly toward the surface';
    }
  }
  $('foot').classList.toggle('near',near);
  text($('pilots'),f.peers.length+(f.peers.some(p=>p.id===f.me)?0:1));
  if(inspecting && overlay && !pinned) boundaries(f);
  // Keep the live overlay above on every frame. Inspector metadata can
  // refresh at four Hz. Navigation and direct interactions stay immediate.
  if(panel && now-lastUpdate>150){detail(f,false);lastUpdate=now}
  if(inspecting&&f.same)queueInspector();
}
const bars=[];
function clearOverlay(){while(bars.length) bars.pop().remove()}
function boundaries(f){
  const width=innerWidth,height=innerHeight;
  const scale=Math.max(width/f.w,height/f.h);
  const offset=(height-f.h*scale)/2;
  while(bars.length>f.strips.length) bars.pop().remove();
  f.strips.forEach((s,i)=>{
    if(!bars[i]){
      const e=document.createElement('div');
      e.className='strip';
      e.append(document.createElement('span'));
      $('hud').prepend(e);bars.push(e);
    }
    const e=bars[i];
    const top=offset+s.y*scale,size=s.h*scale;
    const box=s.w!=null, left=box?(width-f.w*scale)/2+(s.x||0)*scale:0;
    const span=box?s.w*scale:width;
    if(e.y!==top||e.size!==size||e.width!==width||e.x!==left||e.span!==span||e.box!==box){
      e.y=top;e.size=size;e.width=width;e.x=left;e.span=span;e.box=box;
      e.style.top=top+'px';
      e.style.height=size+'px';
      e.style.left=left+'px';
      e.style.width=span+'px';
      e.classList.toggle('box',box);
      const avoidDock=width>730&&(top+size*.5<110||top+size*.5>height-150);
      e.firstChild.style.left=box?Math.max(0,-left)+'px':avoidDock?'min(330px, 30vw)':'0';
    }
    if(e.owner!==s.worker||e.selected!==selected){
      e.owner=s.worker;e.selected=selected;
      e.style.setProperty('--tone',tone(s.worker));
      e.classList.toggle('dim',selected!==null && s.worker!==selected);
      e.classList.toggle('focus',selected===s.worker);
    }
    const rescued=s.rescuedFrom!=null;
    e.classList.toggle('rescued',rescued);
    text(e.firstChild,'VM '+s.worker+(rescued?' covered '+s.rescuedFrom:'')+'  /  '+(box?s.w+'×'+s.h:range(s))+'  /  '+s.ms.toFixed(1)+' ms');
  });
}
// Only live, automatic panel updates are deferred. The presentation
// callback records the actual first response and completes before this task.
// Read the latest observed entry when it runs, even if motion just stopped.
let inspectorTask=0,inspectorAt=-Infinity;
function cancelInspector(){
  if(inspectorTask)clearTimeout(inspectorTask);
  inspectorTask=0;
}
function queueInspector(){
  if(inspectorTask||pinned||document.hidden||$('hud').hidden)return;
  inspectorTask=setTimeout(()=>{
    inspectorTask=0;
    if(!inspecting||pinned||document.hidden||$('hud').hidden)return;
    const entry=history.findLast(e=>e.s?.at);
    if(entry)inspect(entry);
  },Math.max(0,250+inspectorAt-performance.now()));
}
function detail(f,interactive=true){
  if(panel==='destinations'){
    const local=f.bodies.find(b=>b.id===f.near&&b.towns);
    nearestSettlement.hidden=!local;
    if(local)text(nearestSettlement.querySelector('small'),local.name);
    const range=d=>d>149597?fmt.format(d/149597.87)+' AU':km(d);
    for(const b of f.bodies) text($('dist'+b.id),range(distance(f.pos,b.pos)-b.radius));
    const hole=f.bodies[5]?.horizon;
    if(hole)text($('rangeNadir'),'Black hole · '+range(distance(f.pos,hole.pos)-hole.radius));
  }
  if(panel==='crew'){
    const list=[{id:f.me,name:f.name,pos:f.pos},...f.peers.filter(p=>p.id!==f.me)];
    const roster=$('roster');
    const ids=list.map(p=>p.id).join(',');
    if(roster.dataset.ids!==ids){
      roster.dataset.ids=ids;
      roster.replaceChildren(...list.map(p=>{
        const e=document.createElement('div');
        e.className='member';
        e.innerHTML=icon('nav')+'<span></span><span></span>';
        text(e.children[1],p.name);
        if(p.id!==f.me) {
          const button=document.createElement('button');
          button.title='Join formation with '+p.name;
          button.onclick=()=>follow(p.id);
          e.append(button);
        }
        return e;
      }));
    }
    list.forEach((p,i)=>{
      const e=roster.children[i];
      text(e.children[2],p.id===f.me?'You':km(distance(p.pos,f.pos)));
      if(p.id!==f.me){
        const current=f.following===p.id;
        const b=e.lastChild;
        b.disabled=current;
        text(b,current?'Following':'Follow');
      }
    });
    text($('rendezvous'),list.length===1?'Pilots using the same private link appear here.':'Follow a pilot to fly in formation. Steer or move to break away.');
  }
  if(inspecting&&overlay&&!pinned&&!bars.length)boundaries(f);
  if(inspecting&&interactive) inspect(history.at(-1) || {frame:f,s:recent,fps,megabits});
}

// The inspector keeps metadata only. Pinning a timeline column never freezes
// the flight controls or queues old scene images for the live canvas.
function pin(index){
  if(index===null || !timeline.length){
    pinned=null;
  }else{
    cursor=Math.max(0,Math.min(index,timeline.length-1));
    pinned=timeline[cursor];
    clearOverlay();
  }
  if(data) detail(data);
}
function isolate(id){
  selected=selected===id?null:id;
  if(data&&inspecting&&overlay&&!pinned)boundaries(data);
  if(data) detail(data);
}
for(const b of all('[data-chart]')) b.onclick=()=>{
  chart=b.dataset.chart;
  for(const tab of all('[data-chart]')) tab.setAttribute('aria-pressed',tab===b);
  if(data) detail(data);
};
for(const b of all('[data-codec]')) b.onclick=()=>{
  if(b.disabled) return;
  regionReturn=null;
  cropDeadline=0;cropPending=false;
  streamPreference=b.dataset.codec;
  decoderFailure=false;
  if(streamPreference==='jpeg'){
    multi=false;tileCount=0;autoRegions=elastic;prepareDelivery();
  }else if(autoRegions&&regionStats()?.phase==='off'){
    prepareDelivery();
  }
  send({...capabilities,...topology(),codec:streamPreference,codecs:canAVC?['jpeg','h264']:['jpeg'],keyframe:true});
  if(data) detail(data);
};
$('history').onclick=e=>{
  const box=e.currentTarget.getBoundingClientRect();
  pin(Math.floor((e.clientX-box.x)/box.width*128)-128+timeline.length);
};
$('live').onclick=()=>pin(null);
let rescueRecord=null;
$('rescues').onclick=()=>{
  if(pinned) return pin(null);
  timeline=history.slice();
  const i=timeline.indexOf(rescueRecord);
  if(i>=0) pin(i);
};
function drawTimeline(){
  trace.clearRect(0,0,640,152);
  if(!pinned) timeline=history.slice();
  // X is the last 128 accepted updates. Y is either actual source image row
  // or per-VM share of available core time, sampled by the server.
  const start=(128-timeline.length)*5;
  if(chart==='load'){
    trace.fillStyle='#ffffff1a';
    for(let i=1;i<4;i++) trace.fillRect(0,i*38,640,1);
    const workers=new Set(timeline.flatMap(x=>x.frame.workers.map(w=>w.id)));
    for(const id of workers){
      trace.beginPath();
      trace.lineWidth=2.5;
      trace.strokeStyle=tone(id);
      trace.globalAlpha=selected===null || selected===id?1:.22;
      let prev=false;
      timeline.forEach(({frame},i)=>{
        const w=frame.workers.find(w=>w.id===id);
        if(w) trace[prev?'lineTo':'moveTo'](start+i*5+2,150-w.load*148);
        prev=!!w;
      });
      trace.stroke();
    }
  }else{
    timeline.forEach(({frame,s:sample},i)=>{
      const boxes=frame.strips.some(s=>s.w!=null);
      let area=0;
      for(const s of frame.strips){
        const y=Math.round((boxes?area:s.y)*152/frame.h);
        area+=equivalentRows(s,frame.w);
        const end=Math.round((boxes?area:s.y+s.h)*152/frame.h);
        trace.fillStyle=tone(s.worker);
        const load=frame.workers.find(w=>w.id===s.worker)?.load??1;
        trace.globalAlpha=(selected===null || s.worker===selected) ? .36+.64*load : .14;
        trace.fillRect(start+i*5,y,5,Math.max(1,end-y-1));
        if(s.rescuedFrom!=null){
          trace.fillStyle='#ffe0a2';trace.globalAlpha=1;
          trace.fillRect(start+i*5,y,5,Math.min(3,Math.max(1,end-y)));
        }
        if(sample?.moved?.some(m=>m.y===s.y&&m.x===s.x)){
          trace.fillStyle='#e2f5ff';trace.globalAlpha=1;
          trace.fillRect(start+i*5,y,3,Math.max(2,end-y-1));
        }
      }
    });
  }
  trace.globalAlpha=1;
  if(pinned){
    trace.fillStyle='#fff';
    trace.fillRect(start+cursor*5+1,0,3,152);
  }
}
const range=s=>(s.w==null?'':'x '+(s.x||0)+'–'+((s.x||0)+s.w-1)+' · y ')+s.y+'–'+(s.y+s.h-1);
const equivalentRows=(s,width)=>s.w==null?s.h:s.w*s.h/width;
const areaText=(rows,height)=>(100*rows/height).toFixed(1)+'%';
function visibleRows(f,w,p){
  if(p.id===f.me&&w.otherBatch==null)return f.strips.filter(s=>s.worker===w.id);
  if(!f.shard||!p.strips)return p.strips;
  // Peer cuts can differ from ours. Remove only the guard rows on their
  // interior boundaries. The full-image edges never contain guard rows.
  const pad=Math.max(0,...(f.shards||[f.shard]).map(s=>Math.max(s.top,s.bottom)));
  return p.strips.map(s=>{
    // Rectangular cuts report visible bounds, so all four guards are
    // already excluded from peer and local area.
    if(s.w!=null)return s;
    const top=s.y>0?pad:0,bottom=s.y+s.h<f.h?pad:0;
    return {...s,y:s.y+top,h:s.h-top-bottom};
  });
}
function drawMix(f){
  const players=new Map();
  for(const w of f.workers){
    for(const p of w.players){
      if(!players.has(p.id)) players.set(p.id,{id:p.id,name:p.id===f.me?'You':p.name,bands:[]});
      const bands=players.get(p.id).bands;
      const rows=p.id===f.me?f.strips.filter(s=>s.worker===w.id):visibleRows(f,w,p)||[];
      for(const s of rows) bands.push({x:s.x,w:s.w,y:s.y,h:s.h,rescuedFrom:s.rescuedFrom,id:w.id});
    }
  }
  const lanes=$('lanes');
  const sorted=[...players.values()].sort((a,b)=>(b.id===f.me)-(a.id===f.me) || a.id-b.id);
  const signature=JSON.stringify(sorted);
  if(lanes.dataset.map!==signature){
    lanes.dataset.map=signature;
    lanes.replaceChildren(...sorted.map(p=>{
      const lane=document.createElement('div'), label=document.createElement('span'), row=document.createElement('div');
      lane.className='lane';
      text(label,p.name);
      const boxes=p.bands.some(s=>s.w!=null);
      if(boxes)row.className='regions';
      for(const s of p.bands){
        const tile=document.createElement('button');
        tile.dataset.node=s.id;
        tile.title=p.name+' · VM '+s.id+(s.rescuedFrom!=null?' covered VM '+s.rescuedFrom:'')+(s.w!=null?' · ':' · rows ')+range(s);
        tile.classList.toggle('rescued',s.rescuedFrom!=null);
        tile.setAttribute('aria-label',tile.title);
        if(boxes){
          tile.style.top=(s.y/f.h*100)+'%';
          tile.style.height=(s.h/f.h*100)+'%';
          tile.style.left=((s.x||0)/f.w*100)+'%';
          tile.style.width=((s.w??f.w)/f.w*100)+'%';
        }else{
          tile.style.left=(s.y/f.h*100)+'%';
          tile.style.width=(s.h/f.h*100)+'%';
        }
        tile.style.background=tone(s.id);
        tile.onclick=()=>isolate(s.id);
        row.append(tile);
      }
      lane.append(label,row);
      return lane;
    }));
  }
  for(const tile of all('.lane button')) tile.classList.toggle('dim',selected!==null && +tile.dataset.node!==selected);
}
// Trace anonymous CPU completions while flying. A separate foreground tab
// otherwise hides the flight and drops the pilot from the active scheduler.
async function traceCameras(f){
  const box=$('cameraHistory'), now=performance.now();
  if(pinned||chart!=='mix'||!f.peers.some(p=>p.id!==f.me)){
    cameraHistory=null;
    box.hidden=true;
    return;
  }
  if(document.hidden||$('hud').hidden)return;
  const h=cameraHistory??={lanes:[],since:0,at:-Infinity};
  if(now-h.at<660||h.polling)return;
  if(now-h.at>2200){h.lanes=[];h.since=0;box.hidden=true}
  h.polling=true;
  h.at=now;
  try{
    const r=await fetch('/fleet?duet='+h.since,{cache:'no-store',signal:AbortSignal.timeout(1800)});
    if(!r.ok)throw Error();
    const {tracks}=await r.json();
    if(h!==cameraHistory||!inspecting||pinned||chart!=='mix'||document.hidden)return;
    if(tracks?.lanes?.length!==2){h.lanes=[];box.hidden=true;return}
    if(tracks.now<h.since)h.lanes=[];
    h.since=tracks.now;
    const from=h.since-4000;
    h.lanes=tracks.lanes.map((lane,i)=>{
      const prev=h.lanes[i];
      const events=prev?.seat===lane.seat?prev.events:[];
      return {seat:lane.seat,events:events.concat(lane.events).filter(e=>e[0]>=from)};
    });
    const canvas=$('cameraBars'), ctx=canvas.getContext('2d');
    const meetings=new Map(), joint=new Set();
    ctx.clearRect(0,0,600,112);
    ctx.fillStyle='#ffffff2a';
    for(let i=1;i<=3;i++)ctx.fillRect(150*i,0,1,112);
    for(const [lane,{events}] of h.lanes.entries()){
      for(const [done,at,batch,,cuts] of events){
        const x=Math.min(597,Math.round((done-from)*.15)), key=at+'/'+batch;
        // The narrow samples show area by worker. The full map and the
        // overlay preserve the two-dimensional source coordinates.
        let area=0;
        for(const [,rows,id,mixed,,,,w=1920] of cuts){
          const a=Math.round(area*48/(1920*1080));
          area+=rows*w;
          const b=Math.round(area*48/(1920*1080));
          ctx.globalAlpha=selected===null||selected===id?1:.22;
          ctx.fillStyle=tone(id);
          ctx.fillRect(x,64*lane+a,2,b-a);
          ctx.globalAlpha=1;
          if(!mixed)continue;
          const link=key+'/'+id;
          if(!lane)meetings.set(link,x);
          else if(meetings.has(link)&&!joint.has(key)){
            joint.add(key);
            ctx.beginPath();ctx.moveTo(meetings.get(link)+1,48);ctx.lineTo(x+1,64);
            ctx.strokeStyle='#ffffffae';ctx.stroke();
          }
        }
      }
    }
    text($('cameraCount'),tracks.count===2?'Two active pilots':'First two of '+tracks.count+' pilots');
    text($('cameraMix'),h.lanes.some(l=>!l.events.length)?'Listening…':joint.size+' shared '+(joint.size===1?'batch':'batches'));
    box.hidden=false;
  }catch{if(cameraHistory===h)box.hidden=true}
  finally{h.polling=false}
}
function drawWorkers(f){
  const root=$('workers');
  const ids=f.workers.map(w=>w.id).join(',');
  if(root.dataset.ids!==ids){
    root.dataset.ids=ids;
    root.replaceChildren(...f.workers.map(w=>{
      const e=document.createElement('button');
      e.className='node';
      e.style.setProperty('--tone',tone(w.id));
      e.innerHTML='<span class="line"><b></b><span></span></span><span class="bar"><i></i></span><small></small><span class="breakdown" hidden></span>';
      text(e.querySelector('b'),'VM '+w.id);
      e.onclick=()=>isolate(w.id);
      e.title='Isolate VM '+w.id+' and inspect its row allocations';
      return e;
    }));
  }
  f.workers.forEach((w,i)=>{
    const e=root.children[i];
    e.setAttribute('aria-pressed',selected===w.id);
    text(e.querySelector('.line span'),w.ms.toFixed(1)+' ms · '+w.mp.toFixed(1)+' MP/s · '+Math.round(w.load*100)+'%');
    e.querySelector('i').style.width=Math.min(100,w.load*100)+'%';
    const peerName=p=>p.id===f.me?'You':p.name;
    const suffix=w.otherBatch!=null?' · batch '+w.otherBatch:'';
    const allocation=p=>{
      const cuts=f.shard?visibleRows(f,w,p):null;
      const rows=cuts?.reduce((n,s)=>n+equivalentRows(s,f.w),0)??p.rows;
      return cuts?.some(c=>c.w!=null)?areaText(rows,f.h)+' of view':rows+' rows';
    };
    text(e.querySelector('small'),(w.players.map(p=>peerName(p)+' '+allocation(p)).join('   /   ')||'Idle')+suffix);
    e.lastChild.hidden=selected!==w.id;
    if(selected===w.id){
      const timings=f.strips.filter(s=>s.worker===w.id);
      const sum=key=>timings.reduce((n,s)=>n+(s[key]||0),0).toFixed(1);
      const lines=w.players.filter(p=>p.strips).map(p=>peerName(p)+' · '+visibleRows(f,w,p).map(range).join(', '));
      for(const band of f.shards||[]){
        if(band.worker!==w.id)continue;
        const name='Band '+(band.index+1);
        const sides=band.w!=null?' + '+((band.left||0)+(band.right||0))+' guard columns':'';
        lines.push(name+' · '+(band.top+band.bottom)+' guard rows'+sides+' · '+band.codecMs.toFixed(1)+' ms to codec callback');
        if(band.tx!=null&&band.tx>=0&&band.tx!==band.index)lines.push(name+' · primary link '+(band.tx+1));
        if(band.pilots>1)lines.push(name+' · shared command with '+(band.pilots-1)+(band.pilots===2?' other pilot':' other pilots'));
        if(band.queued>0)lines.push(name+' · queued behind '+band.queued+(band.queued===1?' peer job':' peer jobs'));
        if(band.rescueStart!=null)lines.push(name+' · backup CPU started at '+band.rescueStart.toFixed(1)+' ms');
        if(band.repaired)lines.push(name+' · recovered on the spare link');
      }
      for(const s of timings) if(s.rescuedFrom!=null) lines.push('Covered VM '+s.rescuedFrom+(s.w!=null?' · ':' · rows ')+range(s));
      if(timings.length) lines.push('Your strips · '+sum('ms')+' ms render + '+sum('encode')+' ms encode');
      if(w.rtt!==undefined) lines.push(w.cores+' vCPU · '+w.rtt.toFixed(1)+' ms round trip');
      text(e.lastChild,lines.join('\n'));
    }
  });
}
let movedRecord=null;
const scaleTrace=$('scaleTrack').getContext('2d');
$('reassignment').onclick=()=>{
  if(!pinned)timeline=history.slice();
  const i=timeline.indexOf(movedRecord);
  if(i>=0)pin(i);
};
function drawAllocation(f){
  const a=f.elastic;
  $('allocation').hidden=!a;
  if(!a)return;
  const list=pinned?timeline:history;
  const reason=({compute:'CPU demand',link:'Link limit',headroom:'Spare capacity',steady:'Steady',queue:'Queued',sampling:'Sampling'})[a.reason]||'Adaptive';
  const real=really();      // machines whose pixels are in the picture; a.active only knows the owners of strips
  text($('quota'),real!==null?real+' / '+machines.have():a.active+' / '+a.pool);
  if(real!==null)a.drew=real;
  $('quota').title=(real!==null?'Machines that drew your last picture / available':'Active VMs for your view / available pool')+' · target '+a.limit+
    (f.placement?.plan==='exclusive'?' · dedicated team':f.placement?.plan==='spill'?' · one shared VM':'');
  text($('scaling'),reason+' · '+a.ms.toFixed(1)+' ms');
  text($('pressure'),Math.round(100*a.pressure)+'% budget');
  $('pressure').dataset.high=a.pressure>1;
  $('pressure').title='Rendering demand as a share of the frame budget';
  const ctx=scaleTrace,dx=2.5;
  ctx.clearRect(0,0,320,52);
  let prev=null,drew;
  for(let i=0;i<list.length;i++){
    const e=list[i].frame.elastic;
    if(!e)continue;
    drew=e.drew??drew;const active=drew??e.active;
    const x=(128-list.length+i)*dx;
    const h=clamp(active/Math.max(1,e.pool)*44,2,44);
    ctx.fillStyle=e.pressure>1?'#e69e7059':'#63d3c649';
    ctx.fillRect(x,50-h,dx,h);
    const jump=prev===null?0:active-prev;
    ctx.fillStyle=jump>0?'#84ffd5':jump<0?'#ff9b67':'#67dad0';
    if(jump)ctx.fillRect(x,50-h,dx*1.6,Math.max(3,Math.abs(jump)*44/e.pool)*(jump>0?1:-1));
    ctx.fillRect(x,48-h,dx,3);
    prev=active;
  }
  if(pinned){
    ctx.fillStyle='white';
    ctx.fillRect((128-list.length+cursor)*dx,0,2,52);
  }
  movedRecord=pinned||list.findLast(v=>v.s?.moved?.length);
  const changes=movedRecord?.s?.moved;
  $('reassignment').hidden=!changes?.length;
  if(changes?.length){
    const labels=changes.map(m=>(m.w!=null?'':'Rows ')+range(m)+' · VM '+m.from+' → '+m.to);
    text($('reassignment'),'#'+movedRecord.frame.frame+' · '+(pinned?labels.join(' / '):labels[0]+(changes.length>1?' +'+(changes.length-1):'')));
    $('reassignment').title=labels.join('\n');
  }
}
// Region server durations share a dispatch origin. Browser timestamps share
// a different origin. For each cut, subtract only intervals in one clock.
// If the first possible delivery had no transit time, this is the minimum
// interval still needed after the last server completion. A common transit
// delay is unobservable. Never add codec time or the raw arrival spread.
// Count time with at least one active conversion. Include waits once.
function conversionTime(shards,after=-Infinity){
  if(!shards?.length)return null;
  let intervals=[];
  for(const row of shards){
    const t=row?.readyAt,d=row?.convertMs;
    if(!Number.isFinite(t)||!Number.isFinite(d)||d<0||t<d)return null;
    if(t>after&&d)intervals.push([t-d,t]);
  }
  intervals.sort((a,b)=>a[0]-b[0]);
  let total=0,end=after;
  for(const [a,b] of intervals){
    if(b<=end)continue;
    total+=b-Math.max(a,end);
    end=b;
  }
  return total;
}
function framePath(f,s){
  if(f.same||!s||![f.ms,s.at,s.readyAt,s.receivedAt].every(Number.isFinite))return null;
  const rows=f.shards;
  const batch=f.ms,arrivals=s.bandCount?s.arrivalTime:0,last=s.receivedAt+arrivals;
  if(!Number.isFinite(arrivals))return null;
  if(batch<0||arrivals<0||!Number.isFinite(last)||s.readyAt<last-.1||s.at<s.readyAt-.1)return null;
  let link=null,spread=null,peak=0,codec=null,least=Infinity,most=-Infinity;
  let lastServer,callbackTail=0;
  if(rows?.length>1&&rows.length===s.bandCount){
    let shared=true;
    for(const row of rows){
      // A slow callback that completed before the other regions arrived
      // cannot explain a long wait after the last packet.
      if(Number.isFinite(row.queuedAt)&&Number.isFinite(row.decodedAt)){
        callbackTail=Math.max(callbackTail,row.decodedAt-Math.max(row.queuedAt,last));
        if(row.codecMs>(codec?.codecMs??0))codec=row;
      }
      // Direct egress reports a worker-local duration and no gateway RTT.
      if(!Number.isFinite(row.workerRTT)||!Number.isFinite(row.serverMs)||!Number.isFinite(row.receivedAt)){
        shared=false;
        continue;
      }
      if(!lastServer||row.serverMs>lastServer.serverMs)lastServer=row;
      const difference=(last-row.receivedAt)-(batch-row.serverMs);
      least=Math.min(least,difference);
      most=Math.max(most,difference);
    }
    if(shared){
      peak=lastServer.serviceMs||0;
      link=Math.max(0,most);
      spread=most-least;
    }
  }
  // Use only the interval after the *last* required packet. decodeTime
  // starts with the first region and includes work still in progress at
  // the server. Keep that legacy field on all telemetry interfaces.
  const finish=Math.max(0,s.readyAt-last),show=Math.max(0,s.at-s.readyAt);
  const end=batch+(link??0),span=Math.max(1,end+finish+show);
  const decode=link!==null&&codec?{start:end+(codec.queuedAt-last),width:codec.decodedAt-codec.queuedAt}:null;
  const longest=Number.isFinite(s.codecTime)?s.codecTime:codec?.codecMs;
  const launch=link!==null?lastServer?.rescueStart:null;
  const converts=rows?.length===s.bandCount;
  const during=converts?conversionTime(rows,last):null;
  const serverLabel=f.shard&&link===null?'VM span':'Server';
  // The sequence is normally a heartbeat. Unknown time can be before
  // dispatch, or common to every arriving region. Do not assign it to
  // either direction and never treat it as control-event latency.
  const remainder=Number.isFinite(s.inputAge)&&s.seq>0&&s.inputAge>=end+finish+show-.1?
    Math.max(0,s.inputAge-end-finish-show):null;
  const outside=link!==null?batch-lastServer.workerRTT:null;
  const transit=link!==null?lastServer.workerRTT-peak:null;
  let hint='Mixed timing';
  if(link>Math.max(16,batch,finish,show)*1.15)hint='Likely delivery wait';
  else if(finish>Math.max(16,batch,link,show)*1.15)
    hint=during>=finish*.7?'Region conversion wait':callbackTail>=finish*.7?'Codec callback wait':'Browser finish wait';
  else if(show>Math.max(16,batch,link,finish)*1.15)hint='Likely display wait';
  else if(batch>Math.max(16,link,finish,show)*1.15)
    hint=launch>=batch*.5?'Late backup start':peak>=batch*.7?'Worker time leads':
      transit>=batch*.6?'VM round-trip wait':outside>=batch*.6?'Outside VM trip':
      serverLabel==='Server'?'Server time leads':'VM span leads';
  return {batch,arrivals,link,spread,finish,show,span,decode,hint,longest,launch,lastServer,during,
    total:converts?conversionTime(rows):null,remainder,serverLabel};
}
const pathGaps=new Float64Array(120);
function frameTail(sample){
  let count=0;
  const end=sample?samples.lastIndexOf(sample):samples.length-1;
  for(let i=end;i>=0&&i>end-120;i--){
    const s=samples[i];
    if(!(s.displayInterval>0))break;
    if(!s.afterStatic)pathGaps[count++]=s.displayInterval;
  }
  if(!count)return null;
  pathGaps.subarray(0,count).sort();
  return pathGaps[Math.ceil(.95*count)-1];
}
function pathTime(value){
  if(!Number.isFinite(value))return '–';
  if(value>=1000)return (value/1000).toFixed(2)+' s';
  return (value>0&&value<.5?'<1':Math.round(value))+' ms';
}
// Use the last server result, not the last packet to reach the viewer.
// One VM can run several commands. The aggregate worker sum is not the
// duration of that last command, so take both clocks from the same region.
function showVM(f,path){
  let id,work,trip;
  if(path.link!==null){
    const last=path.lastServer;
    id=last.worker;work=last.serviceMs;trip=last.workerRTT;
  }else if(!f.shard&&f.workers?.length===1){
    const w=f.workers[0];
    id=w.id;work=w.ms;trip=w.rtt;
  }
  const measured=Number.isInteger(id)&&Number.isFinite(work)&&work>=0;
  $('pathVM').hidden=$('vmScope').hidden=!measured;
  if(!measured)return;
  const known=Number.isFinite(trip)&&trip>0&&trip>=work;
  const backup=Number.isFinite(path.launch);
  text($('vmLast'),(f.shard?'Last VM ':'VM ')+id);
  $('vmStart').hidden=!backup;
  if(backup)text($('vmStart'),'Band '+(path.lastServer.index+1)+' · backup started at +'+path.launch.toFixed(1)+' ms');
  text($('vmSpan'),work.toFixed(1)+' ms elapsed'+(known?' / '+trip.toFixed(1)+' ms trip':''));
  $('vmTrip').hidden=!known;
  if(known)$('vmWork').style.width=(100*work/trip).toFixed(2)+'%';
  text($('vmScope'),(f.shard?'Last VM supplied the final server result. ':'')+
    'VM time includes scheduling stalls. '+
    (known?'The round trip adds '+exactMs(trip-work)+' in transit and queues. '+
      (f.shard&&path.batch>=trip?'Dispatch and handling outside that trip took '+exactMs(path.batch-trip)+'.':''):
      'The round trip is unknown.'));
}
function exactMs(v){
  return Number.isFinite(v)&&v>=0?v.toFixed(1)+' ms':'–';
}
function deliveryMin(v){
  if(!Number.isFinite(v))return '–';
  // Always round the lower bound downward, including fractional seconds.
  return '≥'+(v>=1000?(Math.floor(v/10)/100).toFixed(2)+' s':Math.floor(v*10)/10+' ms');
}
// Optional in-flight view. Read one completed history entry at the existing
// one-second report tick. Nothing here runs on packet, decode or rAF paths.
let keepMeter=false;
function updateMeter(now){
  const card=$('flightMeter');
  if(!keepMeter||inspecting||document.hidden||$('hud').hidden||!lastPaint){
    card.hidden=true;
    return;
  }
  const entry=history.findLast(e=>e.s?.at);
  const path=entry&&framePath(entry.frame,entry.s);
  if(!path){card.hidden=true;return}
  const {s}=entry,idle=now-lastPaint;
  const fps=idle>=1000?0:entry.fps;
  text($('miniRate'),Number.isFinite(fps)?fps.toFixed(1)+' fps'+(between?' · '+between.rate(now)+' shown':''):'–');
  text($('miniGap'),idle>=500?'Holding '+pathTime(idle):'Gap '+pathTime(s.displayInterval>0?s.displayInterval:null));
  text($('miniServerLabel'),path.serverLabel);
  const stage=(name,n)=>{
    text($('mini'+name),name==='Link'?deliveryMin(n):pathTime(n));
    $('mini'+name+'Band').style.width=clamp(100*(n??0)/path.span,0,100).toFixed(2)+'%';
  };
  stage('Server',path.batch);
  stage('Link',path.link);
  stage('Ready',path.finish);
  stage('Show',path.show);
  card.hidden=false;
}
$('meterToggle').onclick=()=>{
  keepMeter=!keepMeter;
  $('meterToggle').setAttribute('aria-pressed',keepMeter);
  updateMeter(performance.now());
};
function showPath(f,s,tail,reply){
  const box=$('myPath'),path=framePath(f,s);
  text($('decode'),path?path.finish.toFixed(1):'–');
  text($('serverLabel'),path?.serverLabel??'Server');
  box.hidden=!path;
  if(!path)return;
  box.removeAttribute('data-hold');
  const {batch,link,finish,show,span,spread,arrivals,decode}=path;
  text($('pathServerLabel'),path.serverLabel);
  text($('pathBalance'),path.remainder===null?'Common travel time cannot be measured here.':
    'Of the '+exactMs(s.inputAge)+' control packet age, '+exactMs(path.remainder)+
    ' is unassigned. This can include time before dispatch and transit shared by all packets.');
  text($('pathHint'),path.hint);
  text($('pathTail'),(s.displayInterval>0?'Gap '+pathTime(s.displayInterval)+' · ':'')+'P95 '+pathTime(tail));
  const part=n=>clamp(100*n/span,0,100).toFixed(2)+'%';
  const band=(name,n)=>{
    $(name+'Band').style.width=part(n??0);
    const label=name==='link'?deliveryMin(n):pathTime(n);
    text($('path'+name[0].toUpperCase()+name.slice(1)),label);
  };
  band('batch',batch);
  band('link',link);
  band('finish',finish);
  band('show',show);
  const rx=$('receiveBand'),codec=$('codecBand');
  rx.style.left=part(batch+link-arrivals);
  rx.style.width=part(link===null?0:arrivals);
  codec.style.left=part(decode?.start??0);
  codec.style.width=part(decode?.width??0);
  showVM(f,path);
  // Only actual controls enter inputs. The regular sequence heartbeat's
  // age is a different measurement. Never use a later reply on a pinned row.
  const last=reply??inputs.findLast(r=>r.at<=s.at&&r.seq<=s.seq&&r.epoch===s.epoch);
  const known=last&&last.epoch===s.epoch&&last.seq<=s.seq&&last.at<=s.at;
  text($('pathInput'),exactMs(known?last.latency:null));
  text($('pathResponse'),known?'Last control first shown on frame '+last.frame+'.':'No confirmed input by this frame.');
  text($('pathSpread'),s.bandCount?exactMs(arrivals):'One image');
  text($('pathCodec'),exactMs(path.longest));
  text($('pathScope'),'Frame '+f.frame+' · '+(link===null?'No comparable region clocks. Delivery is unknown.':
    'Blue marks the arrival interval. Spread after removing server timing is '+pathTime(spread)+'.')+
    (decode?' White marks the longest decoder callback interval.':'')+
    (path.during===null?'':' Region conversion spans '+exactMs(path.total)+' in all, including '+exactMs(path.during)+' after the final packet. Overlaps count once.'));
  return path;
}
// During a long hold the normal inspector receives no new frames. Reuse
// the existing one-second report tick, without a new timer or history.
function refreshPathWatch(now){
  if(!inspecting||pinned||document.hidden||$('hud').hidden||$('myPath').hidden||
     !lastPaint||lastWasReuse||now-lastPaint<500)return;
  $('myPath').setAttribute('data-hold','');
  text($('pathHint'),'Holding '+pathTime(now-lastPaint));
  if(now-lastPaint>=1000){
    text($('rate'),'0.0');
    const compact=$('compactRate');
    text(compact,compact.textContent.replace(/^.*? fps/,'0.0 fps'));
  }
}
function inspect(entry){
  // paint() records metadata before the presentation callback. Use the
  // newest observed image for all figures together, including pinned rows.
  cancelInspector();
  inspectorAt=performance.now();
  const observed=pinned||(!entry.s?.at&&history.findLast(r=>r.s?.at))||entry;
  const {frame:f,s,fps:rate,megabits:rx}=observed;
  const tail=frameTail(f.same?null:s);
  const path=showPath(f,s,tail,observed.response);
  if(selected!==null && !f.workers.some(w=>w.id===selected)) selected=null;
  text($('rate'),rate?rate.toFixed(1):f.same?'0.0':'–');
  const count=drawing(new Set(f.strips.map(s=>s.worker)).size);
  text($('compactRate'),$('rate').textContent+' fps · '+(between&&!pinned?between.rate(performance.now())+' shown · ':'')+count+(count===1?' VM':' VMs'));
  text($('render'),path?path.batch.toFixed(1):'–');
  text($('throughput'),rx?rx.toFixed(rx>=100?0:1):'–');
  text($('frame'),(pinned?'Pinned ':f.same?'Reused ':'Frame ')+f.frame);
  const allocation=f.shard?f.shard.count+' regions':f.native?'VM '+f.strips[0].worker+' full frame':f.strips.length+(f.strips.length===1?' strip':' strips');
  text($('resolution'),f.w+' × '+f.h+' · '+allocation);
  headline(f);
  drawAllocation(f);
  rescueRecord=pinned||history.findLast(r=>r.s?.rescuedRows);
  const rescued=rescueRecord?.s?.rescuedRows;
  $('rescues').hidden=!rescued;
  if(rescued){
    const routes=new Set(rescueRecord.frame.strips.filter(s=>s.rescuedFrom!=null).map(s=>'VM '+s.rescuedFrom+' → '+s.worker));
    const covered=rescueRecord.frame.strips.some(s=>s.w!=null)?areaText(rescued,rescueRecord.frame.h):rescued+' rows';
    text($('rescues'),'#'+rescueRecord.frame.frame+' · '+covered+' recovered · '+[...routes].join(', '));
  }
  text($('version'),codecLabel(f)+' · Batch '+f.batch+' · '+f.version);
  $('live').disabled=!pinned;
  text($('live'),pinned?'Back to live':chart==='mix'?'Bottom →':'Latest →');
  text($('chartHelp'),chart==='mix'?'Image rows · top to bottom':pinned?'Use ← → to step':chart==='load'?'Busy cores (%) · click to pin':'Rows by worker · click to pin');
  if(chart!=='load'&&f.strips.some(s=>s.w!=null))
    text($('chartHelp'),chart==='mix'?'Visible regions by pilot':pinned?'Use ← → to step':'Area by worker · click to pin');
  $('history').hidden=chart==='mix';
  $('lanes').hidden=chart!=='mix';
  $('openDuet').hidden=chart!=='mix';
  if(chart==='mix'||cameraHistory)traceCameras(f);
  $('overlay').setAttribute('aria-pressed',overlay&&!pinned);
  if(chart==='mix') drawMix(f); else drawTimeline();
  drawWorkers(f);
  if($('transport').open){
    for(const b of all('[data-codec]')){
      b.disabled=b.dataset.codec==='h264'&&(!canAVC || data?.avcAvailable!==true);
      b.setAttribute('aria-pressed',b.dataset.codec===streamPreference);
    }
    text($('codec'),codecLabel(f));
    const relay=$('pathToggle');
    relay.hidden=!(data?.pairable||data?.paths===2);
    relay.disabled=!canAVC;
    relay.setAttribute('aria-pressed',String(multi));
    text(relay.children[1],multi?(data?.paths===2?'Two active':'Connecting'):'Off');
    const maxBands=canAVC&&window.periTiles?data?.maxBands||0:0;
    $('regionOptions').hidden=maxBands<2&&!tileCount;
    $('regionToggle').setAttribute('aria-pressed',String(!!tileCount||autoRegions));
    for(const b of all('[data-bands]')){
      const n=+b.dataset.bands;
      b.hidden=n>maxBands;
      b.setAttribute('aria-pressed',String(autoRegions?b.dataset.bands==='auto':n===tileCount));
    }
    const region=regionStats();
    const status=streamStatus();
    text($('decoderState'),status.avc===3?'JPEG fallback · '+avcReason:
      !status.avc?'H.264 '+avcReason:status.avc===2?'Software requested':hw==='prefer-hardware'?'Hardware requested':'WebCodecs · auto');
    text($('regionState'),(status.bandCount||0)+' active · '+status.bandRetries+' retries');
    text($('regionHint'),region?.phase==='fallback'?(regionReturn?
      'One video link. Retrying regions automatically. Choose Off to stop.':
      'One video link active. Select a region count to retry.'):
      !canAVC?'This browser is receiving JPEG. H.264 decoding is unavailable.':
      !tileCount&&autoRegions?'Automatic CPU allocation for your view.':
      !tileCount?'One video link. Choose Auto to adapt to demand.':
      region?.phase==='active'?tileCount+' regions on '+(region.channels||tileCount)+' links.'+(data?.guard?' Quick turns active.':''):
      region?.reason?'Reconnecting '+tileCount+' regions…':'Opening '+tileCount+' regions…');
    $('spreadLabel').hidden=$('regionSpread').hidden=!f.shard;
    $('cpuRescueLabel').hidden=$('cpuRescue').hidden=!f.rescue;
    if(f.rescue)text($('cpuRescue'),f.rescue.wins+' / '+f.rescue.started);
    $('replayLabel').hidden=$('replayCost').hidden=!f.repair;
    if(f.repair)text($('replayCost'),f.repair.original?'+'+(100*f.repair.bytes/f.repair.original).toFixed(1)+'%':'–');
    const wire=region?.repair;
    $('winsLabel').hidden=$('wireWins').hidden=pinned||!wire?.open;
    if(wire?.open){
      text($('wireWins'),wire.useful+' / '+wire.received);
      $('wireWins').title=wire.renewals?'Spare replacements · '+wire.renewals:'First arrivals over the spare link';
    }
    $('routeLabel').hidden=$('routeStats').hidden=pinned||!wire?.ordered;
    if(wire?.ordered){
      const label=$('routeStats'), gate=f.repair?.gate;
      text(label,wire.moved+' / '+wire.delayed);
      label.title=(gate?(gate.active?'Routing around delays':'Normal paths')+' · ':'')+
        (wire.queued||0)+' awaiting a reference · '+wire.waitMax+' ms longest wait';
    }
    $('returnLabel').hidden=$('returnStats').hidden=pinned||!wire?.coalescing;
    if(wire?.coalescing)text($('returnStats'),wire.combined+' / '+wire.reports);
    $('creditLabel').hidden=$('credit').hidden=!f.shard||!f.limit;
    if(f.limit)text($('credit'),f.limit+(f.repair?.draining?' · draining':''));
    if(f.shard)text($('regionSpread'),Number.isFinite(s?.spread)?s.spread.toFixed(1)+' ms':'–');
    text($('serverRate'),f.fps===undefined?'–':f.fps.toFixed(1)+' fps');
    text($('conversion'),f.avcMs===undefined?'–':f.avcMs.toFixed(1)+' ms');
    text($('ackMs'),f.ackMs===undefined?'–':f.ackMs.toFixed(0)+' ms');
    text($('counts'),received+' / '+decoded+' / '+displayed);
    text($('reused'),reused);
    text($('age'),s?.inputAge==null?'–':s.inputAge.toFixed(1)+' ms');
    const ms=n=>Number.isFinite(n)?n.toFixed(1)+' ms':'–';
    $('linkLabel').hidden=$('linkSpread').hidden=!f.shard;
    if(f.shard)text($('linkSpread'),ms(summary?.link95));
    text($('composeCost'),ms(summary?.codec95)+' / '+ms(summary?.compose95));
    $('regionWallLabel').hidden=$('regionWall').hidden=path?.total==null;
    text($('regionWall'),ms(path?.total));
    $('postLinkLabel').hidden=$('postLinkCost').hidden=!f.shard;
    text($('postLinkCost'),ms(summary?.output95));
    text($('presentCost'),ms(summary?.present95));
    text($('ping'),ms(ping));
    text($('arrivals'),ms(summary?.rx95));
    text($('waiting'),ms(summary?.hold95));
    text($('stalls'),summary?.stalls??'–');
    text($('p95'),tail?tail.toFixed(1)+' ms':'–');
  }
}

if(flags.input==='legacy') setInterval(control,25);
else setInterval(()=>{
  const now=performance.now();
  if(now-lastControl>=15.5)control();
  if(now-lastCallback>22)presentReady.watch?.(now);
},8);
nextRefresh();
setInterval(()=>{
  report();
  if(inspecting)refreshPathWatch(performance.now());
  else if(keepMeter)updateMeter(performance.now());
  if(!flightChange&&ws?.readyState===1 && !document.hidden && performance.now()-lastDisplay>3500){
    fps=0;
    status(halted||'Waiting for render workers');
  }
},1000);
// A background link that has never been viewed owns no pilot or worker.
if(parked)renewal?.wait();
else if(!document.hidden)connect();
})();
