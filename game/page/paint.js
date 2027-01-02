// Display choices belong to this pilot and survive a gateway handoff.
;(()=>{
'use strict'
const $=id=>document.getElementById(id)
const store='perihelion.pixelArt.v1'
const sizes=[960,640,480,384,320,192]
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
  const mode=args.has('dither')?Number(args.get('dither')):stored.dither
  let dither=[0,1,2].includes(mode)?mode:1
  const modes=$('ditherModes').querySelectorAll('button')
  let last=width||(sizes.includes(stored.last)?stored.last:480)
  let shader,paper,press,context,reduced,loading,shown
  const screen=document.createElement('canvas')
  screen.id='pixelScreen'
  screen.setAttribute('aria-hidden','true')
  const paletteList=$('inkChoices'),grid=$('pixelSizes'),box=$('lospecSlug')
  const notice=$('inkNotice'),trigger=document.querySelector('[data-panel="paint"]')
  const panel=$('paint'),rate=$('paintPerf')
  let updateAt=0,unpaintAt=0
  function persist(){
    try{localStorage.setItem(store,JSON.stringify({width,last,dither,palette:selected.id,saved}))}
    catch{notice.textContent='This palette works for this flight. Browser storage is full or disabled.'}
  }
  function format(){
    for(const b of grid.querySelectorAll('button'))b.setAttribute('aria-pressed',+b.dataset.width===width)
    for(const b of modes)b.setAttribute('aria-pressed',+b.dataset.dither===dither)
    for(const b of paletteList.children)b.setAttribute('aria-pressed',width>0&&selected.id===b.dataset.ink)
    trigger.classList.toggle('painted',!!width)
    trigger.title=width?selected.name+' · '+sizeLabel(width)+' (F7)':'Pixel art (F7)'
    $('paintMode').textContent=width?sizeLabel(width):'Pixel art'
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
      request({pixelWidth:2*w})
    }
    persist();format()
    if(width&&shown)paint(...shown)
  }
  for(const b of modes)b.onclick=()=>{
    dither=+b.dataset.dither
    choose(width||last)
  }
  for(const w of [0,...sizes]){
    const b=document.createElement('button')
    b.type='button';b.dataset.width=w
    if(w)b.title='Average four samples from '+sizeLabel(2*w)+' per pixel'
    b.textContent=w?sizeLabel(w):'Original · 1920 × 1080'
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
  function paint(frame,copy,fps){
    shown=[frame,copy,fps]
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
    if(frame.w!==2*width||frame.h!==2*h)return
    if(!shader){
      if(!press||screen.width!==width){
        screen.width=width;screen.height=h
        paper=document.createElement('canvas');paper.width=2*width;paper.height=2*h
        press=paper.getContext('2d',{alpha:false,willReadFrequently:true})
        reduced=press.createImageData(width,h)
        context=screen.getContext('2d',{alpha:false})
      }
      shader=compile(selected,width,h)
    }
    press.imageSmoothingEnabled=false
    const glow=copy(press,frame.w,frame.h)
    const sample=press.getImageData(0,0,frame.w,frame.h)
    context.putImageData(shader(average(sample,reduced),glow,dither),0,0)
    if(!screen.isConnected)$('status').before(screen)
  }
  return {
    get sourceWidth(){return 2*width},
    paint,
    get surface(){return screen.isConnected?screen:null}
  }
}
})()
