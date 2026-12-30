// Flight binds the key left of 1 and the existing inspector action to next().
// Temperatures are the planner's learned field. Tile clocks never colour the map.
window.periLoadMap=(()=>{
  const W=1920,H=1080,byId=id=>document.getElementById(id)
  let send,on=false,frame=0,last=0,retry,layer,hud,eye,wasHidden,wasEye,observer
  let heat,areas=[],owners=[],stamp=0,grid,pixels

  // Keep the hue of a machine across disconnected pieces and new partitions.
  function colour(id){
    const key=String(id),n=key.match(/^(?:W)?(\d+)$/i)
    let seed=0
    if(n)seed=Number(n[1])>>>0
    else for(const c of key)seed=(Math.imul(seed,31)+c.charCodeAt(0))>>>0
    return 'hsl('+Math.round((seed*137.507764+209)%360)+' 92% '+[55,64,46][seed%3]+'%)'
  }
  function field(h){
    if(!h)return
    const {w,h:rows,cell,data}=h
    if(!Number.isInteger(w)||!Number.isInteger(rows)||w<1||rows<1||w>512||rows>512||
       !Number.isFinite(cell)||cell<=0||typeof data!=='string'||data.length>360000)return
    let values
    try{values=atob(data)}catch{return}
    if(values.length!==w*rows)return
    const now=performance.now(),same=heat&&w===heat.w&&rows===heat.rows&&cell===heat.cell
    const a=same?1-Math.exp(-Math.max(1,now-stamp)/180):1
    const x=same?heat.x:new Float32Array(w*rows)
    for(let i=0;i<x.length;i++)x[i]+=a*(values.charCodeAt(i)-x[i])
    heat={w,rows,cell,x};stamp=now
    if(!grid)grid=document.createElement('canvas')
    if(!pixels||grid.width!==w||grid.height!==rows){
      grid.width=w;grid.height=rows
      pixels=grid.getContext('2d').createImageData(w,rows)
    }
    // A small binomial filter in cell space respects the edge of the viewport.
    // It never blurs the actual scene or the ownership boundary.
    const d=pixels.data
    for(let j=0,i=0;j<rows;j++)for(let k=0;k<w;k++,i++){
      const l=k?1:0,r=k+1<w?1:0,u=j?i-w:i,b=j+1<rows?i+w:i
      const t=(x[u-l]+2*x[u]+x[u+r]+2*x[i-l]+4*x[i]+2*x[i+r]+x[b-l]+2*x[b]+x[b+r])/4080
      const warm=Math.min(1,Math.max(0,(t-.15)*1.6))
      d[4*i]=24+231*warm
      d[4*i+1]=39+58*t+140*t*t
      d[4*i+2]=128+48*t-130*warm
      d[4*i+3]=72-82*t+153*t*t
    }
    grid.getContext('2d').putImageData(pixels,0,0)
  }

  function outlines(list){
    if(!Array.isArray(list))return []
    let left=8*120*68
    const paths=new Map()
    for(const a of list.slice(0,120*68)){
      const p=a?.points
      if(a?.id==null||a.id==='no machine'||!Array.isArray(p)||p.length<6||p.length%2||
         p.length>left||!p.every(Number.isFinite))continue
      left-=p.length
      const id=String(a.id),path=paths.get(id)||new Path2D()
      path.moveTo(p[0],p[1])
      for(let i=2;i<p.length;i+=2)path.lineTo(p[i],p[i+1])
      path.closePath()
      paths.set(id,path)
    }
    return Array.from(paths,([id,path])=>[colour(id),path])
  }

  // Completed pieces carry their actual maker, including a helper that won
  // a race. Coalesce each machine into one fill, with no tile grid or labels.
  function delivered(parts){
    const paths=new Map()
    for(const part of parts){
      const a=part?.cells
      if(!Array.isArray(a)||a.length%6)continue
      for(let i=0;i<a.length;i+=6){
        const x=a[i],y=a[i+1],w=a[i+2],h=a[i+3],owner=a[i+5]
        if(!Number.isFinite(x+y+w+h)||w<=0||h<=0||owner==null||owner===0||!(a[i+4]>0))continue
        const id=String(owner),path=paths.get(id)||new Path2D()
        path.rect(x,y,w,h);paths.set(id,path)
      }
    }
    return Array.from(paths,([id,path])=>[colour(id),path])
  }

  function paint(){
    frame=0
    if(!on)return
    // The active decoder can replace the display while the map is open.
    const view=byId('view')
    if(!view)return
    const b=view.getBoundingClientRect(),d=Math.min(2,window.devicePixelRatio||1)
    const k=(getComputedStyle(view).objectFit==='cover'?Math.max:Math.min)(b.width/W,b.height/H)
    if(!(k>0))return
    const w=Math.round(b.width*d),h=Math.round(b.height*d)
    if(layer.width!==w||layer.height!==h){layer.width=w;layer.height=h}
    for(const key of ['left','top','width','height'])if(layer.style[key]!==b[key]+'px')layer.style[key]=b[key]+'px'
    const c=layer.getContext('2d')
    c.clearRect(0,0,w,h);c.save()
    c.setTransform(d*k,0,0,d*k,d*(b.width-W*k)/2,d*(b.height-H*k)/2)
    c.beginPath();c.rect(0,0,W,H);c.clip()
    c.globalAlpha=.42
    for(const [ink,path] of areas){c.fillStyle=ink;c.fill(path,'evenodd')}
    // Replace the tentative tint wherever the completed picture reports an owner.
    c.globalCompositeOperation='copy'
    for(const [ink,path] of owners){
      c.save();c.clip(path);c.fillStyle=ink;c.fillRect(0,0,W,H);c.restore()
    }
    c.globalCompositeOperation='source-over';c.globalAlpha=1
    if(heat){
      c.imageSmoothingEnabled=true;c.imageSmoothingQuality='high'
      c.drawImage(grid,0,0,heat.w*heat.cell,heat.rows*heat.cell)
    }
    c.restore()
  }
  function redraw(){if(on&&!frame)frame=requestAnimationFrame(paint)}
  function close(restore=true){
    if(!on)return
    on=false;clearInterval(retry);observer.disconnect()
    cancelAnimationFrame(frame);frame=0
    layer.remove();layer=heat=pixels=grid=null;areas=[];owners=[]
    if(restore){hud.hidden=wasHidden;eye.hidden=wasEye}
    send?.({loadMap:0})
  }
  function next(){
    if(on)return close()
    hud=byId('hud');eye=byId('unhide')
    wasHidden=hud.hidden;wasEye=eye.hidden
    layer=document.createElement('canvas');layer.setAttribute('aria-hidden','true')
    layer.style.cssText='position:fixed;pointer-events:none'
    hud.before(layer);hud.hidden=eye.hidden=true;on=true
    observer=new MutationObserver(()=>{if(on&&!hud.hidden)close(false)})
    observer.observe(hud,{attributes:true,attributeFilter:['hidden']})
    last=performance.now()
    retry=setInterval(()=>{if(performance.now()-last>=3000)send?.({loadMap:1})},3000)
    send?.({loadMap:1})
  }
  addEventListener('resize',redraw)
  addEventListener('keydown',e=>{
    if(on&&!e.repeat&&!e.altKey&&!e.ctrlKey&&!e.metaKey&&e.code==='Escape'){
      e.preventDefault();e.stopImmediatePropagation();close()
    }
  },true)
  // The existing menu can also open the view on devices without keyboards.
  addEventListener('click',e=>{
    if(on&&e.pointerType==='touch'&&e.target.closest?.('#view,[data-peri-tiles]'))close()
  })
  return {
    bind(f){send=f;if(on)send({loadMap:1})},
    next,
    // H: the map goes too, and nothing comes back
    hide(){if(!on)return false;close(false);eye.hidden=false;return true},
    receive(m){
      if(!on||!m||typeof m!=='object')return
      if(m.heat)field(m.heat)
      if(Array.isArray(m.areas))areas=outlines(m.areas)
      if(Array.isArray(m.parts))owners=delivered(m.parts)
      if(heat||areas.length||owners.length){last=performance.now();redraw()}
    },
    get mode(){return on?3:0}
  }
})()
