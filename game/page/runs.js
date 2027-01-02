// The page records only in-game state. No raw keystrokes, URL, credentials,
// typed text, images or private browser history enter a measurement.
;(()=>{
'use strict'
const $=id=>document.getElementById(id)
const now=()=>performance.now()
const round=n=>Math.round(n*100)/100
const elapsed=ms=>{
  const n=Math.floor(Math.max(0,ms)/1000)
  return Math.floor(n/60)+':'+String(n%60).padStart(2,'0')
}
const put=(id,t)=>{const a=$(id);if(a.textContent!==t)a.textContent=t}
const random=()=>Array.from(crypto.getRandomValues(new Uint8Array(24)),b=>b.toString(16).padStart(2,'0')).join('')
function browserKey(){
  try{
    const key='perihelion.flightBook',value=localStorage.getItem(key)
    if(/^[0-9a-f]{48}$/.test(value))return value
    const id=random()
    localStorage.setItem(key,id)
    return id
  }catch{
    put('runNotice','Browser storage is disabled. Save a trace before closing this tab.')
    return random()
  }
}
// In supporting browsers the JS self-profiler samples this document.
// Retain function names, line numbers and caller chains only.
function codeSampler(queue){
  let enabled=false,profiler,timer,observer
  function start(){
    if(!enabled||profiler||!window.Profiler)return
    try{
      profiler=new Profiler({sampleInterval:10,maxBufferSize:500})
      timer=setTimeout(()=>finish(),3100)
    }catch{queue({type:'profiler',at:now(),available:false})}
  }
  async function finish(){
    clearTimeout(timer)
    const p=profiler
    if(!p||p.stopped)return
    profiler=null
    try{
      const data=await p.stop()
      const counts=new Map()
      for(const sample of data.samples){
        let key='',id=sample.stackId
        for(let i=0;i<8&&id!=null;i++){
          const s=data.stacks[id],f=s&&data.frames[s.frameId]
          if(!f)break
          const name=(f.name||'anonymous').slice(0,64)
          key+=(key?' ← ':'')+name+'@'+(f.line||0)
          id=s.parentId
        }
        if(key)counts.set(key,1+(counts.get(key)||0))
      }
      const top=[...counts].sort((a,b)=>b[1]-a[1]).slice(0,30)
      for(let i=0;i<Math.max(1,top.length);i+=3)
        queue({type:'js',at:now(),period:p.sampleInterval,samples:data.samples.length,offset:i,stacks:top.slice(i,i+3)})
    }catch{}finally{start()}
  }
  return value=>{
    if(enabled===value)return
    enabled=value
    if(!enabled){observer?.disconnect();finish();return}
    start()
    try{
      const type=PerformanceObserver.supportedEntryTypes.includes('long-animation-frame')?'long-animation-frame':'longtask'
      observer=new PerformanceObserver(entries=>{
        for(const e of entries.getEntries()){
          const scripts=e.scripts?.slice(0,8).map(s=>[(s.sourceFunctionName||'').slice(0,64),s.duration,s.forcedStyleAndLayoutDuration])
          queue({type,at:e.startTime,duration:e.duration,blocking:e.blockingDuration,renderStart:e.renderStart,scripts})
        }
      })
      observer.observe({type})
    }catch{}
  }
}
window.periRuns=function({args,send,ink,read,notify,open,close,allowed}){
  const pane=$('runs'),choice=$('runChoice'),slider=$('runFrom'),state=$('runState')
  const book=allowed?browserKey():null,trip=random(),palettes=new Set()
  const sendLog=flightLog=>send({flightLog})
  const history=new Map(),looks=new Map()
  let present=[],size=0,connected=false,failed=false,deep=false,current='',selected='',lastSettings='',revision=0
  let points=[],progress,playing=false,opened=false,profiler,requested=false,readyAt=0,saving=false
  const chart=$('runChart'),ctx=chart.getContext('2d')
  function flush(){
    if(!present.length)return
    sendLog({samples:present});size=0;present=[]
  }
  // The gateway's control packet limit is 4096 bytes. Do not let a batch
  // of performance samples turn a slow frame into a disconnect.
  function queue(sample){
    if(!connected)return
    const str=JSON.stringify(sample)
    const bytes=/[^\x00-\x7f]/.test(str)?new TextEncoder().encode(str).length:str.length
    if(bytes>3700)return
    if(bytes+size>3700||present.length>=32)flush()
    present.push(sample);size+=bytes+1
  }
  profiler=codeSampler(queue)
  function settings(){
    if(!connected||ink.replaying)return
    const {colors,...paint}=ink.settings
    const value={...read(),...paint,viewport:[innerWidth,innerHeight,devicePixelRatio],hidden:document.hidden,
      fullscreen:!!document.fullscreenElement,hud:!$('hud').hidden,assist:$('level').getAttribute('aria-pressed')==='true'}
    const text=JSON.stringify(value)
    if(lastSettings===text)return
    if(!palettes.has(paint.palette)){
      palettes.add(paint.palette)
      for(let k=0;k<colors.length;k+=360)sendLog({id:paint.palette,offset:k,colors:colors.slice(k,k+360)})
    }
    lastSettings=text
    sendLog({at:now(),settings:{id:++revision,...value}})
  }
  function controls(){
    const ready=connected&&!failed&&current
    state.className=ready?deep?'profiling':'saving':''
    state.textContent=failed?'Recording interrupted':!ready?'Connecting…':deep?'Profiling this flight':'Saving automatically'
    $('runButton').classList.toggle('sampling',deep)
    $('runButton').querySelector('i').hidden=!deep
    $('runDeep').setAttribute('aria-pressed',deep)
    $('runDeep').querySelector('span').textContent=deep?'Stop profiling':'Start profiling'
    $('runDeep').disabled=$('runMark').disabled=!ready
    const have=selected&&history.get(selected)?.frames
    $('runPack').disabled=$('runSave').disabled=!have||saving
    $('runRetry').disabled=!have||!!playing||!ready
    $('leaveRetry').hidden=!playing
  }
  function connect(){
    if(!allowed)return
    connected=true;failed=false;present=[];size=0;current=selected='';lastSettings='';revision=0;readyAt=now()
    deep=false;profiler(false);playing=false;looks.clear();palettes.clear()
    points=[];progress=null;slider.value=0;put('runNotice','')
    ink.replay(null)
    sendLog({book,trip,at:now(),page:document.querySelector('meta[name=flight-code]')?.content})
    settings()
    queue({type:'browser',at:now(),timeOrigin:performance.timeOrigin,threads:navigator.hardwareConcurrency,
      memoryGiB:navigator.deviceMemory,video:!!window.VideoDecoder,profiler:!!window.Profiler,offscreen:!!window.OffscreenCanvas})
    controls()
    if(requested)sendLog({deep:true})
  }
  function disconnect(){
    connected=false;deep=false;profiler(false);playing=false
    controls()
  }
  function presentFrame(s,fps){
    if(!connected)return
    const row={type:'present',settings:s.retrySettings??revision,frame:s.frame,at:s.at,seq:s.seq,fps:round(fps)}
    for(const k of ['displayInterval','inputAge','readyAt','rafAt','rafInterval','cameraInterval','captureMs','renderTime','rxGap',
      'queueTime','receivedAt','presentTime','holdTime','decodeTime','codecTime','composeTime','sourceMs','outputTime',
      'convertTime','drawTime','drawnAt','presentedAt','lightMs','paintMs','uiMs','packetMs','headerBytes','bytes'])
      if(Number.isFinite(s[k]))row[k]=round(s[k])
    queue(row)
  }
  function changeDeep(){
    if(!connected||failed)return
    requested=!deep
    sendLog({deep:requested})
    flush()
  }
  function flag(){if(connected){flush();sendLog({marker:true,at:now()})}}
  $('runDeep').onclick=changeDeep
  $('runMark').onclick=flag
  const selectedFlight=()=>history.get(selected)
  function hot(list){
    $('runHot').hidden=!list?.length
    const box=$('runHot').querySelector('dl')
    box.replaceChildren()
    let last
    for(const {role,name,count} of list||[]){
      if(role!==last){
        const dt=document.createElement('dt')
        dt.textContent={worker:'Renderer',dealer:'Video and scheduling',gateway:'Gateway',page:'Browser'}[role]||role
        box.append(dt);last=role
      }
      const dd=document.createElement('dd'),s=document.createElement('span')
      s.textContent=name.replace(/^[^!]+!/,'').split('(')[0]
      dd.title=name+' · '+count+' samples'
      dd.append(s,document.createTextNode(count.toLocaleString()))
      box.append(dd)
    }
  }

  function seek(){
    const at=+slider.value
    const here=points.find(p=>p[0]>=at)??points.at(-1)
    put('runMoment',elapsed(at))
    put('runAt',here?Math.round(here[1])+' FPS · '+here[2]+' ms gap':'')
    slider.setAttribute('aria-valuetext',elapsed(at))
    $('runPlot').style.setProperty('--seek',Math.min(99.6,100*at/Math.max(1,+slider.max))+'%')
  }
  slider.oninput=seek
  $('runPlot').onclick=e=>{
    const rect=chart.getBoundingClientRect()
    slider.value=+slider.max*(e.clientX-rect.left)/rect.width
    seek()
  }
  function draw(){
    const r=selectedFlight()
    if(!r)return
    const ms=Math.round(r.seconds*1000)
    slider.max=Math.max(1,ms-1)
    put('runFrames',r.shown.toLocaleString()+' frames · '+elapsed(ms))
    const peak=Math.max(6,...points.map(p=>p[1]))
    const value=selected===current?progress?.fps:null
    put('runRate',value!=null?Math.round(value)+' FPS':Math.round(r.shown/Math.max(.001,r.seconds))+' FPS avg')
    const h=chart.height,w=chart.width,d=Math.max(1,ms)
    ctx.clearRect(0,0,w,h)
    const {light,shade,face}=window.consoleInks
    ctx.fillStyle=shade
    for(const f of [.25,.5,.75])ctx.fillRect(0,f*h,w,1)
    const gap=points.reduce((best,p)=>p[2]>(best?.[2]??0)?p:best,null)
    let x=0
    for(const p of points){
      const end=Math.min(w,Math.ceil(w*p[0]/d)),level=Math.max(1,Math.round((h-6)*p[1]/peak))
      ctx.fillStyle=p[3]?face:light
      ctx.fillRect(x,h-level,Math.max(1,end-x-1),level)
      if(p===gap&&p[2]>=75){
        const middle=Math.floor((x+end)/2)
        ctx.fillStyle=light
        for(let i=0;i<3;i++)ctx.fillRect(middle-2+i,i,5-2*i,1)
      }
      x=end
    }
    $('runSlow').disabled=!gap
    $('runSlow').onclick=()=>{slider.value=Math.max(0,(gap[4]??gap[0])-gap[2]-1500);seek()}
    put('runSlow',gap?'Before '+gap[2]+' ms gap':'Before largest gap')
    $('runBookmark').hidden=r.marker==null
    $('runBookmark').onclick=()=>{slider.value=Math.max(0,r.marker-2500);seek()}
    hot(r.hot)
    seek();controls()
  }
  function select(id){
    if(selected!==id){points=[];slider.value=0}
    selected=id;choice.value=id
    if(id)sendLog({chart:id})
    draw()
  }
  function list(flights){
    for(const f of flights)history.set(f.id,f)
    const previous=choice.value
    choice.replaceChildren()
    const sorted=[...history.values()].sort((a,b)=>b.started-a.started)
    for(const f of sorted){
      const title=f.id===current?'Current flight':new Date(f.started).toLocaleString(undefined,
        {month:'short',day:'numeric',hour:'2-digit',minute:'2-digit',second:'2-digit'})
      const option=new Option(title+(f.place?' · '+f.place:'')+(f.profiled?' · Profiled':''),f.id)
      choice.add(option)
    }
    if(flights.length===40)choice.add(new Option('Load earlier flights…','earlier'))
    if(!selected||!history.has(selected))select(history.has(current)?current:sorted[0]?.id||'')
    else if(previous==='earlier')select(flights[0]?.id||selected)
    else select(selected)
  }
  choice.onchange=()=>{
    if(choice.value==='earlier')sendLog({list:true,before:choice.options[choice.length-2].value})
    else select(choice.value)
  }
  pane.addEventListener('keydown',e=>{
    if(e.target.matches('select,input')&&!['F6','F7','F8','F9','Escape'].includes(e.code))e.stopPropagation()
  })
  $('runSave').onclick=()=>save(false)
  $('runPack').onclick=()=>save(true)
  async function save(pack){
    if(!selected||saving)return
    saving=true;controls();flush()
    const id=selected,from=pack?+slider.value:undefined
    put('runNotice',pack?'Gathering the original world…':'Preparing trace…')
    try{
      const response=await fetch('/flight-trace',{method:'POST',headers:{'Content-Type':'application/json'},
        body:JSON.stringify({book,id,from}),redirect:'error',cache:'no-store',referrerPolicy:'no-referrer'})
      if(!response.ok)throw Error()
      const length=Number(response.headers.get('content-length'))
      if(pack&&length)put('runNotice','Downloading '+Math.ceil(length/1048576)+' MB…')
      const blob=await response.blob()
      const a=document.createElement('a')
      a.href=URL.createObjectURL(blob)
      a.download=pack?'replay-'+id+'-'+from+'.tar':'flight-'+id+'.jsonl.gz'
      a.click()
      setTimeout(()=>URL.revokeObjectURL(a.href),60000)
      put('runNotice',(pack?'Replay files ready':'Trace ready')+' · '+(blob.size/1048576).toFixed(2)+' MB')
    }catch{
      put('runNotice',pack?'World data unavailable here. Try a different time or a more recent flight.':'Could not save this trace. Try again after the next frame.')
    }finally{saving=false;controls()}
  }
  $('runRetry').onclick=()=>{
    if(!selected||playing||!current)return
    flush()
    sendLog({retry:selected,from:+slider.value})
    put('runNotice','Loading flight…')
  }
  function stop(){
    if(!playing)return false
    sendLog({stop:true});return true
  }
  $('leaveRetry').onclick=stop
  function panel(){
    if(!allowed)return
    sendLog({list:true})
    if(selected)sendLog({chart:selected})
    controls()
  }
  function receive(m){
    if(m.id){
      current=m.id;failed=false
      history.set(current,{id:current,started:m.at,seconds:0,shown:0,frames:0})
      selected=current;controls()
      if(!opened&&args.has('runs')){opened=true;open()}
      else if(!pane.hidden)panel()
    }
    if(m.error){failed=m.error.startsWith('Storage');put('runNotice',m.error);controls()}
    if('deep' in m){
      const changed=deep!==m.deep
      deep=m.deep
      if(!m.id)requested=deep
      profiler(deep&&!document.hidden);controls()
      if(changed)notify(deep?'Deep profiling started · F6 to stop':'Profiling stopped · flight still recording')
    }
    if(m.progress){
      progress=m.progress
      const r=history.get(current)
      if(!r)return
      Object.assign(r,{seconds:progress.time/1000,shown:progress.shown,frames:progress.frame,hot:progress.hot})
      if(progress.missing)put('runNotice','Some world inputs are missing. The camera and timings are saved.')
      put('runClock',elapsed(progress.time))
      put('runProgress',deep?(progress.code?progress.code.toLocaleString()+' native samples':'Gathering code samples…'):
        (progress.bytes/1048576).toFixed(2)+' MB saved')
      if(!pane.hidden){
        if(!choice.options.length||!history.has(choice.options[0]?.value))sendLog({list:true})
        if(selected===current){
          points.push([progress.time,progress.fps,progress.max,deep])
          if(points.length>300)sendLog({chart:current})
          draw()
        }
      }
    }
    if(m.flights)list(m.flights)
    if(m.chart===selected&&m.points){points=m.points;draw()}
    if(m.marked!==undefined){
      if(history.has(current))history.get(current).marker=m.ms??progress?.time
      notify('Marked frame '+m.marked)
      if(!pane.hidden)draw()
    }
    if(m.look)looks.set(m.look.id,m.look)
    if(m.playing){
      playing=m.playing
      put('runNotice','')
      controls();close()
      notify('Replaying the saved camera · Esc to stop')
    }
    if(m.done){
      if(!playing)put('runNotice',m.done)
      playing=false;controls()
      notify(m.done)
    }
  }
  function frame(f){
    if(f.retry){
      const value=looks.get(f.retry.settings)
      if(value)ink.replay(value)
    }else if(ink.replaying){ink.replay(null);settings()}
  }
  if(allowed){
    addEventListener('resize',settings)
    addEventListener('pagehide',flush)
    document.addEventListener('visibilitychange',()=>{
      profiler(deep&&!document.hidden)
      settings();flush()
    })
    setInterval(()=>{
      if(!connected)return
      if(!current&&now()-readyAt>6000){failed=true;put('runNotice','Waiting for a recording gateway.');controls()}
      settings();flush()
    },250)
    ink.observe(settings)
  }
  controls()
  return {connect,disconnect,receive,presentFrame,frame,settings,flush,queue,panel,flag,stop,changeDeep,get deep(){return deep}}
}
})()
