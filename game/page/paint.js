// Display choices belong to this pilot and survive a gateway handoff.
;(()=>{
'use strict'
const $=id=>document.getElementById(id)
const store='perihelion.pixelArt.v1'
const sizes=[960,640,480,384,320,192]
// The interface always uses the finest selectable raster. Use the same
// cover scale as the view, down to one CSS pixel per grid point.
const inks=window.consoleInks={}
const touch=matchMedia('(pointer:coarse)')
const viewport=(window.frameElement?parent:window).visualViewport
function sizeDesk(){
  const pitch=Math.max(innerWidth,innerHeight*16/9)/sizes[0]
  // On small touchscreens give one grid cell enough physical room for
  // lettering. Keep at least 200 cells across for the compact controls.
  const floor=touch.matches?Math.min(1.5,innerWidth/200,innerHeight/200):1
  inks.scale=Math.max(1,floor,pitch)
  const root=document.documentElement
  root.style.setProperty('--scale',inks.scale)
  root.style.setProperty('--grid-w',Math.round(innerWidth/inks.scale)+'px')
  root.style.setProperty('--grid-h',Math.round(innerHeight/inks.scale)+'px')
  // Safe areas and the keyboard belong to the outer flight window.
  const frame=window.frameElement?parent.document.documentElement:root
  const style=getComputedStyle(frame)
  let usable=innerWidth/inks.scale
  for(const side of ['left','right','top','bottom']){
    const px=parseFloat(style.getPropertyValue('--safe-'+side))||0
    const inset=Math.max(6,Math.ceil(px/inks.scale))
    if(side==='left'||side==='right')usable-=inset
    root.style.setProperty('--'+side,inset+'px')
  }
  const visible=viewport?.scale===1?Math.min(innerHeight,viewport.height):innerHeight
  root.style.setProperty('--available',Math.floor(visible/inks.scale)+'px')
  root.classList.toggle('compact',usable<540)
  root.classList.toggle('narrow',usable<324)
  root.classList.toggle('short',visible/inks.scale<280)
}
sizeDesk()
addEventListener('resize',sizeDesk)
viewport?.addEventListener('resize',sizeDesk)
touch.addEventListener('change',sizeDesk)
function desktop(colors){
  // Select existing inks by linear luminance. Two-ink palettes use the
  // same foreground/background pair for the bevels as for the lettering.
  const table=(colors??['000000','555555','888888','c0c0c0','ffffff']).map(hex=>{
    const [r,g,b]=hex.match(/../g).map(x=>parseInt(x,16)/255).map(x=>x<=.04045?x/12.92:((x+.055)/1.055)**2.4)
    return {hex:'#'+hex,y:.2126*r+.7152*g+.0722*b}
  }).sort((a,b)=>a.y-b.y)
  const lo=table[0],hi=table.at(-1),contrast=(hi.y+.05)/(lo.y+.05)
  if(contrast<3)return desktop(null)
  const pick=t=>table.reduce((a,b)=>Math.abs(a.y-t)<=Math.abs(b.y-t)?a:b).hex
  const ramp=table.map(c=>c.hex)
  inks.tone=id=>ramp[1+Math.abs(Math.trunc(Number(id)||0))%(ramp.length-1)]
  const roles={dark:lo.hex,light:hi.hex,face:contrast<7?hi.hex:pick(Math.max(.52*hi.y,4.5*(lo.y+.05)-.05)),
    shade:contrast<7?lo.hex:pick(.1*hi.y),mid:pick(.23*hi.y)}
  Object.assign(inks,roles)
  for(const [role,color] of Object.entries(roles))document.documentElement.style.setProperty('--'+role,color)
}
const slugPattern=/^[a-z0-9][a-z0-9_-]*$/
const source='https://lospec.com/palette-list/'
function identifier(text){
  let s=text.trim().toLowerCase()
  if(/^https?:\/\/|^(www\.)?lospec\.com\//.test(s)){
    let u
    try{u=new URL(s.includes('://')?s:'https://'+s)}catch{return ''}
    if(!['lospec.com','www.lospec.com'].includes(u.hostname)||!u.pathname.startsWith('/palette-list/'))return ''
    s=u.pathname.slice(14)
  }
  s=s.replace(/\/$/,'').replace(/\.(json|hex|csv)$/,'')
  return slugPattern.test(s)?s:''
}
function validate(p){
  return p && typeof p.name==='string' && Array.isArray(p.colors) && p.colors.length>0 &&
    p.colors.every(c=>typeof c==='string'&&/^[a-f0-9]{6}$/i.test(c))
}
const sizeLabel=w=>w+' × '+w*9/16
const {films,compile,prepare,average}=window.periPigment
window.periPaint=function(args,request){
  let stored={}
  try{stored=JSON.parse(localStorage.getItem(store))||{}}catch{}
  const saved=Array.isArray(stored.saved)?stored.saved.filter(p=>validate(p)&&typeof p.id==='string'&&p.id.startsWith('lospec:')&&slugPattern.test(p.id.slice(7))).slice(0,5):[]
  const find=id=>[...films,...saved].find(p=>p.id===id)
  let width=args.has('pixels')?Number(args.get('pixels')):args.has('bench')?0:stored.width
  if(!sizes.includes(width))width=0
  let selected=find(args.get('palette'))||find(stored.palette)||films[0]
  const option=(key,fallback)=>args.has(key)?Number(args.get(key)):fallback
  const percent=(n,min,fallback)=>Number.isInteger(n)&&n>=min&&n<=100?n:fallback
  const old=n=>n===0?0:n===2?36:24
  let samples=option('samples',stored.samples)
  if(![1,4,8,16].includes(samples))samples=4
  let edges=percent(option('edges',stored.edges),1,10)
  const prior=args.has('dither')?old(option('dither')):stored.ditherWidth??old(stored.dither)
  let dither=percent(option('ditherWidth',prior),0,24)
  const sampleButtons=$('sampleChoices').querySelectorAll('button')
  const edgeRange=$('inkEdges'),ditherRange=$('inkDither')
  const side=()=>Math.ceil(Math.sqrt(samples))
  const settings=()=>({pixelWidth:width*side(),pixelSamples:samples,edgePercent:edges})
  let last=width||(sizes.includes(stored.last)?stored.last:480)
  let shader,paper,press,context,reduced,loading,shown
  const screen=document.createElement('canvas')
  screen.id='pixelScreen'
  screen.setAttribute('aria-hidden','true')
  const paletteList=$('inkChoices'),grid=$('pixelSizes'),box=$('lospecSlug')
  const notice=$('inkNotice'),trigger=document.querySelector('[data-panel="paint"]')
  const panel=$('paint'),rate=$('paintPerf')
  let updateAt=0,unpaintAt=0,cameraPending=false
  function cameraStatus(frame){
    const source=width*side()
    cameraPending=!!width&&(frame?.w!==source||frame.pixelSamples!==samples||
      samples>1&&frame.edgePercent!==edges)
    const label=$('sampleCost')
    const text=!width?'Pick a size or a palette to start.':cameraPending?
      'Updating '+sizeLabel(source)+'…':'The cluster renders '+sizeLabel(source)+'.'
    if(label.textContent!==text)label.textContent=text
  }
  let changed,live,used
  function persist(){
    changed?.()
    try{localStorage.setItem(store,JSON.stringify({width,last,ditherWidth:dither,samples,edges,palette:selected.id,saved}))}
    catch{notice.textContent='This palette works for this flight. Browser storage is full or disabled.'}
  }
  function format(){
    desktop(width?selected.colors:null)
    for(const b of grid.querySelectorAll('button'))b.setAttribute('aria-pressed',+b.dataset.width===width)
    for(const b of sampleButtons)b.setAttribute('aria-pressed',+b.dataset.samples===samples)
    for(const b of grid.querySelectorAll('[data-width]:not([data-width="0"])'))
      b.title='Render '+sizeLabel(side()*b.dataset.width)+' on the cluster'
    edgeRange.value=edges
    edgeRange.disabled=samples===1
    ditherRange.value=dither
    cameraStatus(shown?.[0])
    $('inkEdgeValue').value=edges+'%'
    $('inkDitherValue').value=dither?dither+'%':'0% · Off'
    edgeRange.setAttribute('aria-valuetext',edges+' percent of edges')
    ditherRange.setAttribute('aria-valuetext',dither?dither+' percent':'Off')
    $('inkEdgeHint').textContent=samples===1?'Every pixel already uses one sample.':
      edges===100?'Use one sample on every depth edge.':'Use one sample on the closest '+edges+'% of edges.'
    for(const b of paletteList.children)b.setAttribute('aria-pressed',width>0&&selected.id===b.dataset.ink)
    trigger.classList.toggle('painted',!!width)
    trigger.title=width?selected.name+' · '+sizeLabel(width)+' (F7)':'Pixel art (F7)'
    $('paintMode').textContent=width?width+'px':'Pixels'
    document.body.classList.toggle('inking',!!width)
  }
  let preparing
  function prime(p){
    preparing?.abort()
    const controller=preparing=new AbortController()
    const pending=prepare(p,controller.signal)
    if(!pending){preparing=null;return}
    notice.textContent='Mixing '+p.colors.length+' colors…'
    pending.then(()=>{
      if(preparing!==controller)return
      preparing=null
      notice.textContent=''
      if(width&&shown)paint(...shown)
    })
  }
  function choose(w,p=selected){
    loading?.abort();loading=null
    notice.textContent=''
    if(width!==w||selected!==p)shader=null
    selected=p
    if(w)prime(p)
    else {preparing?.abort();preparing=null}
    if(width!==w){
      width=w
      if(w)last=w
      // Keep the last crisp picture until a full-size packet replaces it.
      else unpaintAt=performance.now()+900
      request(settings())
    }
    persist();format()
    if(width&&shown)paint(...shown)
  }
  function tune(count,nearest,band){
    const camera=count!==samples||nearest!==edges&&count>1
    const repaint=band!==dither
    samples=count;edges=nearest;dither=band
    if(!width)return choose(last)
    if(camera)request(settings())
    persist();format()
    if(repaint&&shown)paint(...shown)
  }
  for(const b of sampleButtons)b.onclick=()=>tune(+b.dataset.samples,edges,dither)
  edgeRange.oninput=()=>tune(samples,+edgeRange.value,dither)
  ditherRange.oninput=()=>tune(samples,edges,+ditherRange.value)
  $('resetInk').onclick=()=>tune(4,10,24)
  for(const range of [edgeRange,ditherRange]){
    range.addEventListener('keydown',e=>{
      if(/^(Arrow|Page|Home$|End$)/.test(e.code))e.stopPropagation()
    })
    range.addEventListener('pointerup',()=>setTimeout(()=>range.blur()))
  }
  for(const w of [0,...sizes]){
    const b=document.createElement('button')
    b.type='button';b.dataset.width=w
    b.textContent=w?sizeLabel(w):'Original 1920 × 1080'
    b.onclick=()=>choose(w)
    grid.append(b)
  }
  function paletteButtons(){
    paletteList.replaceChildren()
    for(const p of [...films,...saved]){
      const b=document.createElement('button'),name=document.createElement('span')
      const count=document.createElement('span'),row=document.createElement('span')
      b.type='button';b.dataset.ink=p.id
      name.textContent=p.name;count.textContent=p.colors.length+(p.colors.length===1?' color':' colors')
      row.className='swatches';row.setAttribute('aria-hidden','true')
      b.title=p.author?p.name+' by '+p.author:p.name
      // Only shorten the swatch preview. The shader receives every ink.
      const n=Math.min(64,p.colors.length)
      for(let i=0;i<n;i++){
        const c=document.createElement('i')
        c.style.backgroundColor='#'+p.colors[n===1?0:Math.round((p.colors.length-1)*i/(n-1))]
        row.append(c)
      }
      b.append(name,count,row)
      b.onclick=()=>choose(width||last,p)
      paletteList.append(b)
    }
  }
  $('lospecForm').onsubmit=async e=>{
    e.preventDefault()
    loading?.abort();loading=null
    const slug=identifier(box.value)
    if(!slug){notice.textContent='Paste a Lospec palette link or enter its slug.';return}
    const controller=loading=new AbortController()
    const stop=setTimeout(()=>controller.abort(),12000)
    notice.textContent='Loading palette…'
    try{
      const answer=await fetch(source+slug+'.json',{credentials:'omit',referrerPolicy:'no-referrer',redirect:'error',signal:controller.signal})
      if(!answer.ok)throw Error(String(answer.status))
      const data=await answer.json()
      if(loading!==controller)return
      if(!validate(data))throw Error('colors')
      const p={name:data.name,id:'lospec:'+slug,colors:data.colors,author:typeof data.author==='string'?data.author:''}
      clearTimeout(stop)
      notice.textContent='Mixing '+p.colors.length+' colors…'
      await prepare(p,controller.signal)
      if(loading!==controller)return
      const i=saved.findIndex(q=>q.id===p.id)
      if(i>=0)saved.splice(i,1)
      saved.unshift(p);saved.length=Math.min(5,saved.length)
      paletteButtons();choose(width||last,p)
      box.value='';box.blur()
      if(!notice.textContent)notice.textContent=p.name+(p.author?' by '+p.author:'')+' applied.'
    }catch(error){
      if(loading===controller)notice.textContent=error.message==='404'?'Palette not found. Check the Lospec link.':
        error.message==='colors'?'This palette has no valid colors.':'Could not load this palette. Try again.'
    }finally{
      clearTimeout(stop)
      if(loading===controller)loading=null
    }
  }
  // Flight shortcuts like H and the daylight keys do not belong to the text field.
  box.addEventListener('keydown',e=>{
    if(e.key==='Escape'||e.code==='F7'||e.code==='F8')box.blur()
    else e.stopPropagation()
  })
  box.addEventListener('focus',()=>box.select())
  paletteButtons();format()
  if(width)prime(selected)
  let profile
  function replay(value){
    if(value===used||!value&&!live)return
    if(value){
      if((value.width!==0&&!sizes.includes(value.width))||![1,4,8,16].includes(value.samples))return
      live??={width,selected,samples,edges,dither}
      const original=find(value.palette)
      let palette=original
      if(value.colors?.length&&(!original||original.colors.join()!==value.colors.join())){
        const archived={name:value.name||'Recorded',id:value.palette,colors:value.colors}
        if(validate(archived))palette=archived
      }
      selected=palette||films[0];width=value.width;samples=value.samples
      edges=percent(value.edges,1,10);dither=percent(value.ditherWidth,0,24)
      used=value
    }else{
      ;({width,selected,samples,edges,dither}=live)
      used=live=null
    }
    preparing?.abort();preparing=null
    shader=null
    if(width)prime(selected)
    else unpaintAt=0
    format()
  }
  function paint(frame,copy,fps){
    shown=[frame,copy,fps]
    if(cameraPending)cameraStatus(frame)
    if(!panel.hidden&&performance.now()>=updateAt){
      const n=frame.workers?.length
      rate.textContent=(fps?Math.round(fps)+' FPS':'')+(n&&fps?' · '+n+(n===1?' VM':' VMs'):'')
      updateAt=performance.now()+400
    }
    if(!width){
      if(screen.isConnected&&(frame.w===1920||performance.now()>=unpaintAt)){
        screen.remove();paper=press=context=reduced=null
      }
      return
    }
    if(preparing)return
    const h=width*9/16
    // Keep the last complete picture during an encoder handoff. Never
    // invent extra samples by scaling a packet from a different raster.
    const scale=side()
    if(frame.w!==scale*width||frame.h!==scale*h||frame.pixelSamples&&frame.pixelSamples!==samples)return
    if(!press||paper.width!==frame.w){
      paper=document.createElement('canvas');paper.width=frame.w;paper.height=frame.h
      press=paper.getContext('2d',{alpha:false,willReadFrequently:true})
    }
    if(!reduced||screen.width!==width){
      screen.width=width;screen.height=h
      reduced=press.createImageData(width,h)
      context=screen.getContext('2d',{alpha:false})
    }
    if(!shader)shader=compile(selected,width,h)
    press.imageSmoothingEnabled=false
    const start=profile?performance.now():0
    const glow=copy(press,frame.w,frame.h)
    const copied=profile?performance.now():0
    const sample=press.getImageData(0,0,frame.w,frame.h)
    const read=profile?performance.now():0
    const grid=average(sample,reduced,samples,frame.edgeSamples)
    const mean=profile?performance.now():0
    const painted=shader(grid,glow,dither,scale)
    const end=profile?performance.now():0
    context.putImageData(painted,0,0)
    if(profile)profile({readMs:read-start,copyMs:copied-start,readbackMs:read-copied,
      averageMs:mean-read,shadeMs:end-mean,putMs:performance.now()-end})
    if(!screen.isConnected)$('status').before(screen)
  }
  return {
    observe(fn){changed=fn},
    measure(fn){profile=fn},
    get settings(){return {width,samples,edges,ditherWidth:dither,palette:selected.id,name:selected.name.slice(0,70),colors:selected.colors}},
    replay,
    get replaying(){return !!live},
    get sourceWidth(){return side()*width},
    get request(){return width?settings():{}},
    paint,
    get surface(){return screen.isConnected?screen:null}
  }
}
})()
