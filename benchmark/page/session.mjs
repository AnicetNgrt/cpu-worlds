import {fmt,names,node,seconds} from './data.mjs'

export function layout(n,portrait=false) {
  if(n===2) return portrait ? ['stack',960,1080] : ['pair',1920,540]
  if(n===3) return ['trio',1280,1080]
  if(n===4) return ['four',1920,1080]
  return ['five',1920,900]
}
export function geometry(i,w,h,count=5) {
  if(count===2) return w>h?[i*w/2,0,w/2,h]:[0,i*h/2,w,h/2]
  const top=count===3?1:2, lower=i>=top, n=lower?count-top:top
  const cut=h*(count-top)/count
  return [(lower?i-top:i)*w/n,lower?cut:0,w/n,lower?h-cut:cut]
}
const el=k=>document.getElementById(k)
const fullscreen=stage=>{
  const task=document.fullscreenElement?document.exitFullscreen():stage.requestFullscreen()
  task?.catch(()=>{})
}

// The same scenario in several languages side by side. The fastest plays at game speed, the others as much slower as they draw.
export function comparisonPlayer(onClose) {
  const dialog=el('film'), stage=el('film-stage'), canvas=el('canvas'), ctx=canvas.getContext('2d',{alpha:false})
  const status=el('film-status'), seek=el('seek'), play=el('play'), labels=el('captions')
  let active=null
  function stop() {
    if(!active) return
    const s=active
    active=null
    cancelAnimationFrame(s.animation)
    for(const {v} of s.tracks) {v.pause();v.removeAttribute('src');v.load()}
    ctx.clearRect(0,0,canvas.width,canvas.height)
    labels.replaceChildren()
    if(document.fullscreenElement===stage) document.exitFullscreen()?.catch(()=>{})
    if(dialog.open) dialog.close()
    onClose()
  }
  function fit(s) {
    const [format,width,height]=layout(s.tracks.length, matchMedia('(max-aspect-ratio: 1/1)').matches)
    if(s.format===format)return
    s.format=dialog.dataset.layout=format
    canvas.width=width
    canvas.height=height
  }
  function frame(s,now) {
    if(s!==active) return
    const ready=s.tracks.every(t=>t.v.readyState>=2)
    if(ready && !s.end) s.end=seek.max=Math.max(...s.tracks.map(t=>t.v.duration/t.speed))
    if(ready && s.running) s.at=Math.min(s.end,s.at+Math.max(0,now-s.last)/1000)
    s.last=now
    for(const [i,t] of s.tracks.entries()) {
      const want=Math.min(s.at*t.speed,(t.v.duration||0)-1/24), smooth=t.speed>=1/16  // browsers play no slower than that
      const moving=ready && s.running && smooth && want<t.v.duration-.1
      if(ready && !t.v.seeking && Math.abs(t.v.currentTime-want)>(moving?.25:1/48)) t.v.currentTime=Math.max(0,want)
      if(moving && t.v.paused) t.v.play().catch(()=>{})
      if(!moving && !t.v.paused) t.v.pause()
      if(t.v.readyState>=2) ctx.drawImage(t.v,...geometry(i,canvas.width,canvas.height,s.tracks.length))
    }
    if(!s.failed) status.textContent=ready?'':'Loading…'
    if(s.end) {
      if(s.at>=s.end) s.running=false
      seek.value=s.at
      el('elapsed').textContent=seconds(s.at)+' / '+seconds(s.end)
      play.textContent=s.at>=s.end?'Replay':s.running?'Pause':'Play'
    }
    s.animation=requestAnimationFrame(t=>frame(s,t))
  }
  window.addEventListener('resize',()=>{if(active) fit(active)})
  function open(scene,films) {
    stop()
    const s=active={at:0,running:true,last:performance.now(),end:0,tracks:films.map(f=>{
      const v=document.createElement('video')
      v.muted=v.playsInline=true
      v.preload='auto'
      v.onerror=()=>{if(s===active){s.failed=true;status.textContent='Recording unavailable'}}
      v.src=f.url
      v.defaultPlaybackRate=v.playbackRate=Math.max(1/16,f.fps/films[0].fps)
      return {v,speed:f.fps/films[0].fps}
    })}
    seek.value=seek.max=0
    el('elapsed').textContent=''
    el('film-name').textContent=scene.title+' · '+films.length+' of 5 · At actual relative speed · Mean FPS over 10 runs'
    for(const [i,f] of films.entries()) {
      const tile=node('div'), label=node('span',names[f.language]+' ')
      const percent=i?Math.min(99.9,Math.round(1000*f.fps/films[0].fps)/10):100
      label.append(node('small',fmt(f.fps)+' FPS · '+fmt(percent)+'%'))
      label.title='Mean FPS as a percentage of the fastest'
      tile.append(label)
      labels.append(tile)
    }
    fit(s)
    dialog.showModal()
    frame(s,s.last)
  }
  play.onclick=()=>{
    const s=active
    if(!s?.end) return
    if(s.at>=s.end) {s.at=0;s.running=true}
    else s.running=!s.running
  }
  canvas.onclick=()=>play.click()
  const go=t=>{if(active?.end) active.at=Math.max(0,Math.min(active.end,t))}
  seek.oninput=()=>go(+seek.value)
  el('exit').onclick=stop
  el('expand').hidden=!stage.requestFullscreen
  el('expand').onclick=()=>fullscreen(stage)
  dialog.oncancel=e=>{e.preventDefault();stop()}
  dialog.onkeydown=e=>{
    if(e.key===' ' && e.target.tagName!=='BUTTON') {e.preventDefault();play.click()}
    if(e.target!==seek && ['ArrowRight','ArrowLeft'].includes(e.key)) {e.preventDefault();go(+seek.value+(e.key==='ArrowRight'?1:-1))}
  }
  return {open,stop}
}

// One recording, at game speed.
export function singlePlayer(onClose) {
  const dialog=el('baseline'), stage=el('baseline-stage'), title=el('baseline-title'), status=el('baseline-status')
  const play=el('baseline-play'), seek=el('baseline-seek'), v=stage.querySelector('video')
  let open=false, hideTimer
  function show() {
    clearTimeout(hideTimer)
    stage.classList.remove('quiet')
    if(open && !v.paused) hideTimer=setTimeout(()=>{if(open && !v.paused) stage.classList.add('quiet')},2200)
  }
  function draw() {
    const d=v.duration||0
    seek.max=d
    seek.value=v.currentTime
    el('baseline-time').textContent=seconds(v.currentTime)+' / '+seconds(d)
    play.textContent=v.ended?'Replay':v.paused?'Play':'Pause'
  }
  function stop() {
    if(!open) return
    open=false
    clearTimeout(hideTimer)
    v.pause()
    v.removeAttribute('src')
    v.load()
    if(document.fullscreenElement===stage) document.exitFullscreen()?.catch(()=>{})
    if(dialog.open) dialog.close()
    status.textContent=''
    onClose()
  }
  const start=()=>v.play()?.catch(()=>{draw();show()})
  const toggle=()=>v.paused?start():v.pause()
  v.onplaying=()=>{status.textContent='';draw();show()}
  v.onpause=v.onended=()=>{if(open){draw();show()}}
  v.onloadeddata=()=>{status.textContent='';draw()}
  v.onwaiting=()=>{if(open) status.textContent='Loading…'}
  v.ontimeupdate=()=>{if(open) draw()}
  v.onerror=()=>{if(open) status.textContent='Recording unavailable'}
  v.onclick=()=>stage.classList.contains('quiet')?show():toggle()
  play.onclick=toggle
  seek.oninput=()=>{v.currentTime=+seek.value}
  el('baseline-exit').onclick=stop
  el('baseline-expand').hidden=!stage.requestFullscreen
  el('baseline-expand').onclick=()=>fullscreen(stage)
  stage.onpointermove=e=>{if(e.pointerType==='mouse') show()}
  stage.onfocusin=show
  dialog.oncancel=e=>{e.preventDefault();stop()}
  dialog.onkeydown=e=>{
    show()
    if(e.key===' ' && e.target.tagName!=='BUTTON') {e.preventDefault();toggle()}
    if(e.target!==seek && ['ArrowRight','ArrowLeft'].includes(e.key)) {e.preventDefault();v.currentTime+=e.key==='ArrowRight'?5:-5}
  }
  return {stop,open(scene,film) {
    stop()
    open=true
    title.textContent=names[film.language]+' · '+scene.title
    status.textContent='Loading…'
    v.src=film.url
    dialog.showModal()
    play.focus?.({preventScroll:true})
    start()
    show()
  }}
}
