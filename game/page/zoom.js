// Binoculars, 1x to 1000x. This file only turns gestures into one number, the
// wanted magnification. The server moves the lens and renders every picture.
// Four ticks show the requested field inside the current picture. Only a new
// camera can change the image or move its markers. Without `zoom` in the frame data (gateway
// switch PERI_ZOOM off) no event is touched and the page behaves as before.
;(()=>{
'use strict'
const KEY='Comma'                      // the one place to change the key
const MAX=1000,TOP=Math.log2(MAX)     // the server may set a lower limit, see display()
const NOTCH=Math.log2(1.25)            // one wheel notch or one arrow tap
const HOLD=2.5                         // doublings per second for a held arrow
const HOLD_AFTER=180                   // ms before a tap becomes a hold
const PINCH=1.8                        // a pinch counts this much, in log scale
const SCROLL=.007                      // doublings per pixel of two-finger scroll
const PINCH_START=.06                  // doublings before a pinch raises them
const RUNOUT=.12                       // s
const REST=Math.log2(1.05)             // below this the display says 1.0x
const SLIP=300                         // ms, see slip()
// Shift and Control do nothing by themselves while they are up.
const STEER=new Set(['KeyW','KeyA','KeyS','KeyD','KeyQ','KeyE','KeyC','Space'])
const clamp=(x,a,b)=>Math.max(a,Math.min(b,x))
const ease=x=>x*x*(3-2*x)

// Mouse wheels send whole notches. Trackpads send small or uneven steps. A
// free-spinning wheel can look like a trackpad: then it only zooms once up.
function notches(e){
  if(e.deltaMode===1)return e.deltaY/3
  if(e.deltaMode===2)return e.deltaY
  if(e.deltaX)return 0
  const old=Math.abs(e.wheelDeltaY||0)
  if(old>=120&&old%120===0&&Math.abs(e.deltaY)>=50&&Math.abs(e.deltaY)*3!==old)return Math.sign(e.deltaY)*old/120
  return 0
}
function format(m){return (m<9.95?m.toFixed(1):String(Math.round(m)))+'×'}
function range(d){                     // server unit: 1000 km
  if(!Number.isFinite(d))return ''
  const m=d*1e6
  if(m<1000)return Math.round(m)+' m'
  if(m<1e5)return (m/1000).toFixed(1)+' km'
  if(m<1e9)return Math.round(m/1000).toLocaleString('en-US')+' km'
  return (m/1e9).toFixed(2)+' million km'
}

// host: {window, document, scene, surface(), menu(), send(), look(dx,dy), endDrag(), calm}
function create(host){
  const win=host.window,doc=host.document
  let on=false,frame=null,shown=1,max=MAX,top=TOP
  let up=false,level=0,kept=3          // log2. First raise: 8x.
  let speed=0,last=0,sent=1,glass=0
  let calm=host.calm===true
  let hold=null,wheelSum=0,wheelStart=0
  let pinchSum=0,pinchAt=-Infinity,usedAt=-Infinity
  let why='',limit=0
  let slipKey='',slipAt=-Infinity
  const owned=new Set(),fingers=new Map()
  let pinch=null,pinched=-Infinity,gesture=0,ui=null,noteAt=-Infinity
  const goal=()=>!up?1:level>=top-1e-6?max:2**level

  function raise(at=kept){
    if(!on||up)return
    if(max<1.5){                       // the server allows no zoom at this place
      tell()
      return
    }
    up=true;level=clamp(at,0,top);speed=0;usedAt=last
    if(at>top)tell()
  }
  // Why it stops here. Only where the server gives a reason.
  function tell(){
    if(!ui||!why&&max>=1.5)return
    const most=limit>=1?limit:max
    ui.note.textContent=most>=1.5?'Up to '+Number(most.toFixed(1))+'× here for now':why==='place'?'No zoom here yet':'No zoom towards gas planets yet'
    ui.note.hidden=false;noteAt=last
  }
  // The requested narrower view, assuming the same aim. The displayed
  // image and the markers keep their true projection until a reply.
  function target(g){
    if(!ui)return
    const here=format(shown),there=up?format(g):here
    put(ui.value,here===there?here:here+' → '+there)
    const inset=up&&g>shown*1.04?50*(1-shown/g):0
    if(ui.inset===inset)return
    ui.inset=inset
    ui.target.hidden=!inset
    if(inset)ui.target.style.inset=inset.toFixed(4)+'%'
  }
  function lower(){
    if(!up)return
    if(level>.1)kept=level
    up=false;speed=0;hold=null;pinchSum=wheelSum=0
  }
  function move(by){
    const next=level+by
    // At 1x the trackpad's own run-out must not keep them up.
    if(level>0||by>0)usedAt=Math.max(usedAt,last)
    level=clamp(next,0,top)
    if(level!==next){
      speed=0                          // exact stop at both ends
      if(next>top)tell()
    }
  }

  const blocked=t=>!!t?.closest?.('#panel,#inspector,button,a,input,select,textarea,[data-scroll]')
  // Place markers are buttons lying on the picture. A tap is theirs, a wheel or a second finger is not.
  const onMark=t=>t?.closest?.('#markers')?.id==='markers'
  const onView=t=>t===host.surface()||t===host.scene||(!!t&&host.scene.contains?.(t)&&(onMark(t)||!blocked(t)))

  // While a menu is open nothing zooms, wherever the pointer is.
  const menu=()=>host.menu?.()===true
  // A pinch or Ctrl+wheel on the picture or its buttons must not enlarge the
  // page. In menus and text the browser keeps it. Ctrl with + - 0 is always the
  // browser's, see key().
  const pageOwns=t=>!!t?.closest?.('#panel,#inspector,input,textarea,select,[contenteditable]')
  function wheel(e){
    if(!on)return
    if(e.ctrlKey&&!pageOwns(e.target))e.preventDefault()
    if(menu()||!onView(e.target))return
    const now=e.timeStamp,n=notches(e)
    if(e.ctrlKey){                     // trackpad pinch, or Ctrl with a wheel
      return pinchBy(n?-n*NOTCH:clamp(-e.deltaY/100/Math.LN2*PINCH,-.6,.6),now)
    }
    if(!e.deltaY)return
    if(!up){
      if(n>=0){wheelSum=0;return}      // only wheel up, only a real wheel
      if(now-wheelStart>600){wheelSum=0;wheelStart=now}
      wheelSum-=n
      e.preventDefault()
      if(wheelSum<1.5)return           // one stray notch does nothing
      raise(0);move(wheelSum*NOTCH);wheelSum=0
      return
    }
    e.preventDefault()
    // The system already adds run-out to a two-finger scroll.
    speed=0
    move(n?-n*NOTCH:clamp(-e.deltaY*SCROLL,-.6,.6))
  }
  function pinchBy(by,now){
    if(!up){
      if(now-pinchAt>400)pinchSum=0
      pinchAt=now
      pinchSum=Math.max(0,pinchSum+by)
      if(pinchSum<PINCH_START)return
      raise(0);move(pinchSum);pinchSum=0
      return
    }
    const dt=clamp((now-pinchAt)/1000,.004,.1)
    pinchAt=now
    move(by)
    if(level>0&&level<top)speed+=(clamp(by/dt,-14,14)-speed)*(1-Math.exp(-dt/.05))
  }

  // Touch. The stick and the thrust buttons keep their own fingers.
  function down(e){
    if(!on||e.pointerType!=='touch'||menu()||!onView(e.target))return
    if(pinch){e.stopPropagation();return}
    fingers.set(e.pointerId,[e.clientX,e.clientY])
    if(fingers.size!==2)return
    host.endDrag()
    e.stopPropagation()
    const [a,b]=[...fingers.values()]
    pinch={gap:Math.max(24,Math.hypot(a[0]-b[0],a[1]-b[1])),mid:[(a[0]+b[0])/2,(a[1]+b[1])/2]}
    speed=0;pinchSum=0;pinchAt=e.timeStamp;pinched=Infinity
  }
  // Fingers that zoomed must not also fly to the marker they started or ended on.
  function click(e){if(onMark(e.target)&&e.timeStamp-pinched<400){e.preventDefault();e.stopImmediatePropagation()}}
  function drag(e){
    const f=fingers.get(e.pointerId)
    if(!f)return
    f[0]=e.clientX;f[1]=e.clientY
    if(!pinch)return
    const [a,b]=[...fingers.values()],gap=Math.max(24,Math.hypot(a[0]-b[0],a[1]-b[1]))
    pinch.mid=[(a[0]+b[0])/2,(a[1]+b[1])/2]
    const by=Math.log2(gap/pinch.gap)*PINCH
    pinch.gap=gap
    if(by)pinchBy(by,e.timeStamp)
  }
  function lift(e){
    if(!fingers.delete(e.pointerId)||!pinch)return
    if(e.timeStamp-pinchAt>80)speed=0  // fingers rested before leaving
    pinch=null;pinched=e.timeStamp
    fingers.clear()                    // the finger left over does not steer
  }
  // Safari on a Mac sends gesture events for a trackpad pinch. On a phone they
  // come on top of the pointers, so only page zoom is prevented there.
  function gestureEvent(e){
    if(!on||pageOwns(e.target))return
    e.preventDefault()
    if(fingers.size||pinch||menu()||!onView(e.target))return
    if(e.type==='gesturestart'){gesture=Math.log2(e.scale||1);pinchAt=e.timeStamp;pinchSum=0;return}
    const s=Math.log2(e.scale||1)
    if(e.type==='gesturechange')pinchBy((s-gesture)*PINCH,e.timeStamp)
    gesture=s
  }

  // Comma sits beside the clock's full stop. If one follows the other within
  // SLIP, only the first counts. Runs before every other key handler.
  function slip(e){
    if(e.code!==KEY&&e.code!=='Period')return false
    const other=slipKey&&slipKey!==e.code&&e.timeStamp-slipAt<SLIP
    if(!other){slipKey=e.code;slipAt=e.timeStamp}
    return other
  }
  function key(e){
    if(!on||e.metaKey||e.altKey||e.ctrlKey)return
    if(e.target?.matches?.('input,textarea,select,[contenteditable]'))return
    const eat=()=>{e.preventDefault();e.stopImmediatePropagation()}
    if(menu()){
      if(owned.has(e.code))return eat() // held since before the menu opened
      if(up&&STEER.has(e.code))lower()
      return
    }
    if(slip(e))return eat()
    if(e.code===KEY){
      eat()
      if(!e.repeat)up?lower():raise()
      return
    }
    // Plus and minus by the printed character, so every keyboard layout works.
    const way=e.code==='ArrowUp'||e.code==='NumpadAdd'||e.key==='+'||e.key==='='?1:
      e.code==='ArrowDown'||e.code==='NumpadSubtract'||e.key==='-'||e.key==='_'?-1:0
    if(way){
      if(owned.has(e.code))return eat() // also after lowering, until released
      if(!up)return
      eat()
      owned.add(e.code)
      speed=0
      hold={code:e.code,way,at:e.timeStamp,given:0}
      move(way*NOTCH)
      return
    }
    if(!up)return
    // Steering is never done through the lens: put it down, then steer.
    if(STEER.has(e.code)&&!(e.code==='Space'&&e.target?.matches?.('button:focus-visible')))lower()
  }
  // Key releases always reach the flight controls. A key pressed there before
  // the binoculars went up must not stay pressed.
  function keyUp(e){
    if(!owned.delete(e.code))return
    if(hold?.code===e.code){
      // On a stuttering page a picture can come between the release and this
      // event. Take back what was zoomed after the key had really been let go.
      const held=e.timeStamp-hold.at-HOLD_AFTER,extra=hold.given-Math.max(0,held)/1000*HOLD
      if(extra>0)move(-hold.way*extra)
      // Run-out grows with the hold, so a slow tap does not suddenly jump.
      if(held>0)speed=hold.way*HOLD*.6*Math.min(1,held/300)
      hold=null
    }
  }
  function release(){if(pinch)pinched=last;hold=null;owned.clear();fingers.clear();pinch=null;speed=0}

  // Apply this drag once at the magnification of the picture under the pointer.
  function pan(x,y){
    return on&&shown>1?[x/shown,y/shown]:[x,y]
  }

  // Once per screen refresh.
  function step(now){
    const real=last?clamp((now-last)/1000,0,1):0,dt=Math.min(real,.1)
    last=now
    if(!on)return
    if(up){
      if(menu()){hold=null;pinch=null;speed=0}
      if(hold&&now-hold.at>HOLD_AFTER){
        const old=level
        move(hold.way*HOLD*Math.min(dt,(now-hold.at-HOLD_AFTER)/1000))
        hold.given+=Math.abs(level-old)
      }
      else if(speed&&!pinch&&now-pinchAt>24){
        if(calm)speed=0
        move(speed*dt)
        speed*=Math.exp(-dt/RUNOUT)
        if(Math.abs(speed)<.02)speed=0
      }
      // Back at 1x they go down by themselves, but never in the middle of a
      // gesture, or a held arrow would suddenly turn the ship's nose.
      // REST: whatever is shown as 1.0x counts, also a rounding remainder.
      if(level<REST&&!speed&&!hold&&!pinch&&now-usedAt>250)lower()
    }
    const want=up?1:0
    glass=calm?want:clamp(glass+Math.sign(want-glass)*dt/(up?.25:.35),0,1)
    const g=goal()
    if(g!==sent)host.send()            // message() marks it as sent
    paint(g)
  }
  function message(){
    if(!on)return null
    sent=goal()
    return {zoom:sent}
  }
  // A new picture from the server. It alone says how far we are zoomed in.
  function display(f){
    const next=Number.isFinite(f?.zoom)?Math.max(1,f.zoom):0
    if(!next){
      if(on){
        on=false;up=false;glass=0;shown=1;release()
        pinchSum=wheelSum=0;slipKey='';pinched=-Infinity
        // A release can keep this tab but remove its lens controls.
        if(ui){
          paint(1)
          host.scene.style.removeProperty?.('--ocular')
          for(const node of ui.added)node.remove()
          if(ui.markers?.style.touchAction==='none')ui.markers.style.touchAction=ui.touchAction
          ui=null
        }
      }
      frame=f
      return
    }
    const most=f.zoomMax>=1&&f.zoomMax<=MAX?f.zoomMax:MAX
    why=f.zoomWhy==='place'||f.zoomWhy==='gas'?f.zoomWhy:'';limit=f.zoomLimit||0
    if(most!==max){
      const cut=up&&level>Math.log2(most)+1e-6
      max=most;top=Math.log2(max);level=Math.min(level,top);ruler()
      if(cut)tell();else if(!why&&ui)ui.note.hidden=true
    }
    if(!on){on=true;shown=next;build()}
    // Keep what lies between the fingers between the fingers.
    if(pinch&&up&&next!==shown){
      const w=win.innerWidth,h=win.innerHeight,scale=Math.max(w/f.w,h/f.h)
      const tan=2*f.tanHalf*next/(f.h*scale),k=tan*(1/shown-1/next)
      host.look((pinch.mid[0]-w/2)*k,(pinch.mid[1]-h/2)*k)
    }
    shown=next;frame=f
    if(glass>0)target(goal())
  }

  function build(){
    if(ui||!doc?.createElement)return
    const el=doc.createElement('div')
    el.id='glass';el.hidden=true
    el.innerHTML='<div class="edge"></div><div class="veil"></div><div class="field" aria-hidden="true" hidden></div><div class="read" role="group" aria-label="Binoculars"><b aria-label="Magnification"></b><div class="scale" aria-hidden="true"><i></i></div><small></small></div>'
    const note=doc.createElement('div')
    note.id='glassNote';note.hidden=true;note.setAttribute?.('role','status')
    host.scene.append(el,note)
    ui={el,note,target:el.querySelector('.field'),added:[el,note],value:el.querySelector('b'),mark:el.querySelector('i'),scale:el.querySelector('.scale'),far:el.querySelector('small'),veil:el.querySelector('.veil')}
    ruler()
    // Without this a phone's browser takes a pinch that starts on a marker for itself.
    const marks=doc.getElementById('markers')
    if(marks?.style){
      ui.markers=marks;ui.touchAction=marks.style.touchAction
      marks.style.touchAction='none'
    }
    const touch=doc.getElementById('touch')
    if(touch){
      const b=doc.createElement('button')
      b.id='glassButton';b.type='button'
      b.setAttribute('aria-label','Binoculars');b.setAttribute('aria-pressed','false')
      b.innerHTML='<svg aria-hidden="true" viewBox="0 0 24 24"><circle cx="6.5" cy="16" r="4.5"/><circle cx="17.5" cy="16" r="4.5"/><path d="M2.5 13.5 6 5h3v8m12.500.5L18 5h-3v8M11 15h2"/></svg><small>Zoom</small>'
      b.onclick=()=>up?lower():raise()
      b.title='Binoculars'
      touch.append(b);ui.added.push(b);ui.button=b;ui.power=b.querySelector('small')
    }
    const nav=doc.querySelector?.('header nav')
    if(nav&&typeof nav.prepend==='function'){
      const b=doc.createElement('button')
      b.id='glassToggle';b.type='button'
      b.setAttribute('aria-label','Binoculars');b.setAttribute('aria-pressed','false')
      b.setAttribute('aria-keyshortcuts',',')
      b.innerHTML='<svg aria-hidden="true" viewBox="0 0 24 24"><circle cx="6.5" cy="16" r="4.5"/><circle cx="17.5" cy="16" r="4.5"/><path d="M2.5 13.5 6 5h3v8m12.5.5L18 5h-3v8M11 15h2"/></svg>'
      b.onclick=()=>up?lower():raise()
      b.title='Binoculars (,) · scroll or use ↑ and ↓'
      nav.prepend(b);ui.added.push(b)
      ui.toggle=b
    }
    const list=doc.getElementById('commands')
    if(list){
      const row=(name,html)=>{
        const a=doc.createElement('dt'),b=doc.createElement('dd')
        a.textContent=name;b.innerHTML=html;list.append(a,b);ui.added.push(a,b);return b
      }
      const k=row('Binoculars','<kbd>,</kbd> pinch or wheel up').querySelector('kbd')
      row('Zoom, once they are up','<kbd>↑</kbd><kbd>↓</kbd> or <kbd>+</kbd><kbd>-</kbd>, pinch, scroll')
      const keys=[k,row('Back to 1×','<kbd>,</kbd> again, or steer').querySelector('kbd')]
      const hint=doc.getElementById('hint')
      if(hint){
        const s=doc.createElement('span')
        s.id='glassHint';s.innerHTML='<kbd>,</kbd>Zoom';hint.append(s);ui.added.push(s)
        keys.push(s.querySelector('kbd'))
      }
      // Show the character this keyboard really has on that key.
      win.navigator?.keyboard?.getLayoutMap?.().then(m=>{const c=m.get(KEY);if(c)for(const e of keys)e.textContent=c},()=>{})
    }
    // Phones do not show the list of keys, only this text.
    const help=doc.querySelector?.('.touch-help')
    if(help){
      const tip=doc.createElement('span')
      tip.textContent=' Spread two fingers to zoom in, pinch to zoom out, or tap Zoom.'
      help.append(tip);ui.added.push(tip)
    }
    const level=doc.getElementById('level')
    if(level){
      const b=doc.createElement('button')
      b.id='glassCalm';b.className='row';b.type='button'
      b.setAttribute('aria-pressed',String(calm))
      b.innerHTML='Calm zoom, less motion<i class="switch"></i>'
      b.onclick=()=>{calm=!calm;b.setAttribute('aria-pressed',String(calm))}
      level.after(b);ui.added.push(b)
    }
  }
  // Marks at 1, 10, 100 and at the limit. One too close to the limit is left out.
  function ruler(){
    if(!ui)return
    for(const e of ui.scale.querySelectorAll('span'))e.remove()
    for(const v of [1,10,100,max]){
      const at=top?Math.log2(v)/top:0
      if(v!==max&&at>.86||v===max&&!top)continue
      const e=doc.createElement('span')
      e.textContent=String(v<10?Math.round(v*10)/10:Math.round(v));e.style.left=(100*at).toFixed(2)+'%'
      ui.scale.append(e)
    }
  }
  function put(e,v){if(e.textContent!==v)e.textContent=v}
  function paint(g){
    if(!ui)return
    if(!ui.note.hidden&&last-noteAt>2600)ui.note.hidden=true
    const visible=glass>0
    if(ui.el.hidden===visible)ui.el.hidden=!visible
    const o=ease(glass).toFixed(3)
    if(ui.o!==o){ui.o=o;host.scene.style.setProperty('--ocular',o)}
    if(ui.up!==up){ui.up=up;host.scene.classList.toggle('glassUp',up);ui.button?.setAttribute('aria-pressed',String(up));ui.toggle?.setAttribute('aria-pressed',String(up))}
    // Calm: the flight between far magnifications happens behind a dark lens.
    const away=calm&&Math.abs(Math.log2(shown/g))>1
    if(ui.away!==away){ui.away=away;ui.veil.style.opacity=away?'1':'0'}
    if(ui.power)put(ui.power,up?format(shown):'Zoom')
    if(!visible)return
    target(g)
    ui.mark.style.left=(100*Math.min(1,top?Math.log2(shown)/top:0)).toFixed(2)+'%'
    put(ui.far,range(frame?.zoomRange))
  }

  const wide={capture:true},active={capture:true,passive:false}
  win.addEventListener('keydown',key,wide)
  win.addEventListener('keyup',keyUp,wide)
  win.addEventListener('wheel',wheel,active)
  win.addEventListener('click',click,wide)
  win.addEventListener('pointerdown',down,wide)
  win.addEventListener('pointermove',drag,wide)
  win.addEventListener('pointerup',lift,wide)
  win.addEventListener('pointercancel',lift,wide)
  for(const t of ['gesturestart','gesturechange','gestureend'])win.addEventListener(t,gestureEvent,active)
  return {
    frame:step,display,message,pan,lower,raise,release,
    // For the cabin: 0 = as usual, 1 = gone. Give it the unzoomed lens.
    binoculars:()=>ease(glass),
    tanHalf0:f=>f.tanHalf*(Number.isFinite(f.zoom)?f.zoom:1),
    state:()=>({on,up,level,goal:goal(),shown,glass,speed,kept,calm,max,why,guess:Math.log(shown)})
  }
}
globalThis.periZoom=Object.freeze({create,notches,format,range,KEY,MAX})
})()
