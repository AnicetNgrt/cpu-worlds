// Final screen pass, after the game has lit the scene. The software shader
// works on the camera grid. Its only possible outputs are entries in the ink
// table. Nothing gets filtered or converted to video after this pass.
;(()=>{
'use strict'
const worker=typeof window==='undefined'
if(worker)importScripts('mixtures.js')
const root=worker?self:window
const map=[
  '100f26 191d3a 1c395e 235577 317692 3999a8 73c49e bccb85 f8e1ae fffbdb',
  '100f26 241633 3c2948 344954 3f736a 589454 9eae43 f0be67 fdc98e fffbdb',
  '100f26 26172b 542647 80395a b45251 d97652 eca350 e6d773 e7f5a2 fffbdb'
].map(s=>s.split(' '))
const films=[
  {id:'map',name:'Königsberg',colors:[...new Set(map.flat())]},
  {id:'winter',name:'Boat New Year',colors:'0b0d2c 162358 1e3180 263fa9 4e65c7 8198de c5d8f7 fefefe'.split(' ')}
]
const dot=(r,g,b)=>.236*r+.548*g+.216*b
function smooth(lo,hi,x){
  const q=Math.min(1,Math.max(0,(x-lo)/(hi-lo)))
  return q*q*(3-2*q)
}
const {count,printer,lab,blend,swatch,brush,pairs}=root.periMixtures
const pitch=16*count,axes=20,slots=49
// Fixed color temperature and exposure across cuts. Neighboring colors can
// combine on the turns of a staircase, leaving its central planes solid.
function grade(z,winter){
  const v=(winter?.695:.846)*z+.039*smooth(.06,.26,z)+.13*smooth(.58,.98,z)
  const mid=smooth(.068,.43,v)*(1-smooth(.494,.91,v))
  const q=Math.min(9,Math.max(0,(v-.034)*10.5-.067*mid+.112*smooth(.56,.84,v)))
  return winter?9*Math.pow(q/9,.98):q
}
function staircase(x){
  const n=Math.floor(x)
  return n+smooth(.137,.863,x-n)
}
const cuts=[.834,1.457,2.149,3.591,4.713,5.837,7.045]
const widths=[.631,.846,.991,1.152,1.32,1.498,1.567]
function blue(q){
  let y=0
  for(let i=0;i<cuts.length;i++){
    const r=widths[i]*.305
    y+=smooth(cuts[i]-r,cuts[i]+r,q)
  }
  return y
}
function timeOfDay(row,x){
  const i=Math.floor(x)
  return blend(row[i],row[Math.min(i+1,row.length-1)],x-i)
}
// Keep the films' pigments. Prepare warm and cool reflected hues between
// the three painted ramps so a material change need not be a hard seam.
function film(palette){
  const winter=palette.id==='winter'
  const {fit}=printer(palette.colors)
  const tracks=winter?1:7
  const table=new Uint32Array(256*tracks*pitch)
  const solid=new Uint32Array(256*tracks)
  const ends=new Uint32Array(solid.length*2)
  const ramps=winter?[palette.colors.map(swatch)]:map.map(a=>a.map(swatch))
  for(let k=0;k<256;k++){
    const q=grade(k/255,winter)
    const points=ramps.map(row=>timeOfDay(row,winter?blue(q):staircase(q)))
    fit(points[0],table,k*pitch,solid,ends)
    for(let n=1;n<tracks;n++){
      const target=blend(points[0],points[n<=3?1:2],((n-1)%3+1)/3)
      fit(target,table,(n*256+k)*pitch,solid,ends)
    }
  }
  return {table,ends,solid}
}
// The lightness and chroma coordinates of the incoming stream are common
// to every imported palette. The colors, mixtures and steps are not.
let source
function coordinates(){
  if(source)return source
  const light=new Uint8Array(32768),hues=new Uint8Array(32768)
  for(let i=0;i<32768;i++){
    const [l,a,b]=lab((i>>10)*8+4,((i>>5)&31)*8+4,(i&31)*8+4)
    const chroma=Math.hypot(a,b)
    const h=(axes+Math.round(Math.atan2(b,a)*axes/(2*Math.PI)))%axes
    hues[i]=chroma<.022?0:1+h+(chroma<.082?0:chroma<.16?axes:2*axes)
    light[i]=Math.round(255*l)
  }
  return source={light,hues}
}
function imported(palette){
  const {fit,stock}=printer(palette.colors,true)
  const levels=Math.min(14,Math.max(5,Math.round(2+1.6*Math.sqrt(stock.length))))
  const table=new Uint32Array(slots*(3*axes+1)*pitch)
  const solid=new Uint32Array(slots*(3*axes+1))
  const ends=new Uint32Array(solid.length*2)
  const level=new Uint8Array(256)
  for(let i=0;i<256;i++){
    level[i]=Math.round((slots-1)*staircase(i*levels/255)/levels)
  }
  for(let n=0;n<=axes*3;n++){
    const angle=(n-1)*Math.PI*2/axes,c=n===0?0:n<=axes?.052:n<=2*axes?.115:.208
    const a=c*Math.cos(angle),b=c*Math.sin(angle)
    for(let j=0;j<slots;j++){
      fit({l:j/(slots-1),a,b},table,(n*slots+j)*pitch,solid,ends)
    }
  }
  return {table,ends,solid,level,...coordinates()}
}
const palettes=new WeakMap()
function paletteTable(p){
  let data=palettes.get(p)
  if(!data){
    data=p.id==='map'||p.id==='winter'?film(p):imported(p)
    palettes.set(p,data)
  }
  return data
}
// Imported palettes can contain hundreds of colors. Compile them in a
// separate worker while the current picture keeps moving. The same code
// also works in browsers without workers and in the offline image tests.
function prepare(p,signal){
  if(palettes.has(p)||films.includes(p)||typeof Worker==='undefined')return
  return new Promise(resolve=>{
    let worker,timer,done=false
    function finish(data){
      if(done)return
      done=true
      clearTimeout(timer)
      worker?.terminate()
      signal.removeEventListener('abort',cancel)
      if(!signal.aborted&&data?.table?.length===slots*(3*axes+1)*pitch&&data.solid&&data.ends?.length===2*data.solid.length)palettes.set(p,data)
      // A stale script during a live release falls back to local compile.
      if(!signal.aborted&&!palettes.has(p))paletteTable(p)
      resolve()
    }
    const cancel=()=>finish()
    if(signal.aborted){cancel();return}
    signal.addEventListener('abort',cancel,{once:true})
    try{
      worker=new Worker(new URL('pigment.js',document.baseURI),{name:'palette-mixing'})
      worker.onmessage=e=>finish(e.data)
      worker.onerror=e=>{e.preventDefault();finish()}
      worker.onmessageerror=cancel
      timer=setTimeout(cancel,30000)
      worker.postMessage(p)
    }catch{finish()}
  })
}
// Sample the fully lit camera. Add alternating byte lanes independently,
// leaving room for 16 full-intensity values. Round each channel only once.
function average(source,target,samples=4,nearest){
  const {width:w,height:h,data:dst}=target,src=source.data
  if(samples===1){dst.set(src);return target}
  const side=samples===4?2:samples===8?3:4,area=side*side
  const from=new Uint32Array(src.buffer,src.byteOffset,w*h*area)
  const into=new Uint32Array(dst.buffer,dst.byteOffset,w*h)
  const stride=side*w,mask=0x00ff00ff,round=0x00010001*(samples>>1)
  if(side===2){
    for(let y=0,k=0;y<h;y++){
      for(let x=0,i=2*y*stride;x<w;x++,i+=2){
        const a=from[i],b=from[i+1],c=from[i+stride],d=from[i+stride+1]
        const lo=(a&mask)+(b&mask)+(c&mask)+(d&mask)+round
        const hi=((a>>>8)&mask)+((b>>>8)&mask)+((c>>>8)&mask)+((d>>>8)&mask)+round
        into[k++]=((lo>>>2)&mask)|(((hi>>>2)&mask)<<8)
      }
    }
  }else{
    const shift=side===3?3:4
    for(let y=0,k=0;y<h;y++){
      for(let x=0,i=side*y*stride;x<w;x++,i+=side){
        let lo=round,hi=round
        for(let row=0,j=i;row<side;row++,j+=stride){
          for(let col=0;col<side;col++){
            if(side===3&&row===1&&col===1)continue
            const v=from[j+col]
            lo+=v&mask
            hi+=(v>>>8)&mask
          }
        }
        into[k++]=((lo>>>shift)&mask)|(((hi>>>shift)&mask)<<8)
      }
    }
  }
  // On a selected edge keep the closest surface. A sparse pass avoids a
  // branch per pixel in the main loop and never blends two surfaces here.
  if(nearest)for(let j=0;j<nearest.length;j++){
    const key=nearest[j],i=key/area|0,q=key%area
    if(i<into.length)into[i]=from[((i/w|0)*side+(q/side|0))*stride+(i%w)*side+q%side]
  }
  return target
}
function paper(w,h){
  const area=w*h,veil=new Uint8Array(area),ink=new Int8Array(area*3)
  const marks=brush()
  for(let y=0,i=0;y<h;y++)for(let x=0;x<w;x++,i++){
    const u=(x+(y>>4))&127,v=(y-(x>>4))&127
    // A broad underpainting and a shorter slanting stroke. The sheen
    // runs along, rather than across, the direction of a reflection.
    const wash=marks[((y>>1)&127)*128+((x>>1)&127)]
    ink[i]=Math.round(wash*.31+marks[((v+(x>>2))&127)*128+u]*.30)
    ink[i+area]=Math.round(marks[v*128+u]*.31)
    ink[i+2*area]=Math.round(marks[u*128+v]*.31)
    const edge=smooth(.15,.83,Math.hypot((x+.5-w*.5)/h,(y+.5-h*.5)/h))
    veil[i]=Math.round(255-24*edge*edge)
  }
  return {veil,ink}
}

// Fill wide fringes from both directions, stopping at changes of ink.
// This chamfer pass keeps rays with slightly different slopes from
// leaving long, isolated streaks. A distance of 10 is one grid step.
function extend(base,w,h,{left,source}){
  const end=w*h-1
  for(const step of [1,-1]){
    const dy=w*step
    for(let y=1;y<h-1;y++){
      let i=step===1?y*w+1:end-y*w-1
      for(let x=1;x<w-1;x++,i+=step){
        const a=base[i]
        let k=i,v=left[i]
        const l=i-step,u=i-dy
        if(left[l]-10>v&&base[l]===a){v=left[l]-10;k=l}
        if(left[u]-10>v&&base[u]===a){v=left[u]-10;k=u}
        if(left[u-1]-14>v&&base[u-1]===a){v=left[u-1]-14;k=u-1}
        if(left[u+1]-14>v&&base[u+1]===a){v=left[u+1]-14;k=u+1}
        if(k!==i){left[i]=v;source[i]=source[k]}
      }
    }
  }
}

// Trace the flat runs on both sides of each cut in the solid picture.
// A narrow run sets a tighter limit on the band, even if the other ink
// extends to the horizon. Store proposals separately so one edge cannot
// change the spacing or direction measured at the next edge.
function borders(base,tone,cell,priority,draft,points,w,h,percent,stride,table,ends,wide){
  // Percent of the shorter run on either side of the boundary. Preserve
  // the old 4 and 6 pixel caps at 24 and 36 percent. Above that, let
  // broad gradients open up to their full width at the end of the dial.
  const fraction=percent*.01
  const reach=percent<=36?Math.max(18,Math.ceil(.5/fraction)):Math.ceil(18*64/Math.max(1,100-percent))
  const axial=Math.max(1,Math.round(reach*fraction))
  const diagonal=Math.round(axial*Math.SQRT1_2),oblique=Math.round(axial*2/Math.sqrt(5))
  let used=0
  priority.fill(0)
  if(wide)wide.left.fill(0)
  function mark(i,rank,color){
    if(!priority[i])points[used++]=i
    else if(priority[i]<=rank)return
    priority[i]=rank
    draft[i]=color
  }
  function cut(i,axis,cross,room,side){
    const a=base[i],j=i+axis,b=base[j]
    if(Math.abs(tone[i]-tone[j])>23)return
    // The two rows flanking an edge tell us its tilt. Trace the normal
    // at slopes 0, 1/2 or 1, reflected and transposed as needed.
    const u=base[i-cross],v=base[j-cross],p=base[i+cross],q=base[j+cross]
    const before=(u===a)+(v===a)-(u===b)-(v===b)
    const after=(p===a)+(q===a)-(p===b)-(q===b)
    const slope=before-after,s=Math.abs(slope)>>1
    if(slope<0)cross=-cross
    if(s)room=Math.min(room,side)
    room=Math.min(reach,room)
    let n=1
    for(;n<room;n++){
      const t=axis*n+cross*((n*s+1)>>1)
      if(base[i-t]!==a||base[j+t]!==b)break
    }
    if(n<3)return
    // Both the run and the band use the same normal steps. Convert only
    // the physical cap, since diagonal steps are longer than axial ones.
    const limit=s===2?diagonal:s===1?oblique:axial
    const width=Math.min(limit,Math.round(n*fraction))
    if(!width)return
    const ca=cell[i]>>4,cb=cell[j]>>4
    const na=(ca/count)|0,nb=(cb/count)|0
    const ma=ca%count,mb=cb%count
    const tip=ma===mb?ma:ma===4||mb===4?4:ma===0||mb===0?0:1
    // Share one mixture across the turn of the gradient. An optimized
    // third ink belongs here only if its light lies between these two
    // solids. Across hue tracks the two local colors define the blend.
    const middle=(na+nb+1)>>1,lo=ends[2*middle],hi=ends[2*middle+1]
    const fitted=((a===lo&&b===hi)||(a===hi&&b===lo))&&
      Math.floor(na/stride)===Math.floor(nb/stride)
    const at=16*(count*middle+tip)
    const dark=tone[i]===tone[j]?a<b:tone[i]<tone[j]
    const first=dark?a:b,last=dark?b:a,mask=pairs[tip]
    if(wide&&width>6){
      const distance=Math.min(10*axial,Math.round(width*(s===2?14:s?11:10)))
      if(wide.left[i]<distance){wide.left[i]=distance;wide.source[i]=(j<<4)|(tip<<1)|dark}
      if(wide.left[j]<distance){wide.left[j]=distance;wide.source[j]=(i<<4)|(tip<<1)|!dark}
    }
    for(let k=0;k<Math.min(6,width);k++){
      const t=axis*k+cross*((k*s+1)>>1),l=i-t,r=j+t
      const x=cell[l]&15,y=cell[r]&15
      const outer=k>0&&k===width-1
      if(outer||!fitted){
        // At the fringe retain three parts of the ground to one of the
        // other color. These masks nest on the same one-pixel grid.
        const f=outer?(dark?1:-1):0
        mark(l,k+1,mask[1+f][x]?last:first)
        mark(r,k+1,mask[1-f][y]?last:first)
      }else{
        mark(l,k+1,table[at+x])
        mark(r,k+1,table[at+y])
      }
    }
  }
  for(let y=1;y<h-1;y++){
    const row=y*w,height=Math.min(y+1,h-y)
    for(let x=1;x<w-1;x++){
      const i=row+x,p=base[i]
      if(p!==base[i+1]&&x>=2&&x<w-3)cut(i,1,w,Math.min(x+1,w-1-x),height)
      if(p!==base[i+w]&&y>=2&&y<h-3)cut(i,w,1,Math.min(y+1,h-1-y),Math.min(x+1,w-x))
    }
  }
  if(wide){
    extend(base,w,h,wide)
    for(let i=0;i<base.length;i++)if(wide.left[i]>0&&!priority[i]){
      const recipe=wide.source[i],p=base[i],q=base[recipe>>>4]
      const dark=recipe&1,mask=pairs[(recipe>>1)&7][dark?2:0]
      mark(i,7,mask[cell[i]&15]?(dark?q:p):(dark?p:q))
    }
  }
  return used
}

// A thin shape immediately outside the band may rely on one inside
// pixel for support. Never take that last neighbor away. Every proposed
// change is strictly inside the picture and every flat area stays fixed.
function print(pixels,priority,draft,indices,used,w){
  function stranded(i,p){
    if(priority[i]||pixels[i]!==p||pixels[i-w]===p||pixels[i+w]===p)return false
    const x=i%w
    return (!x||pixels[i-1]!==p)&&(x+1===w||pixels[i+1]!==p)
  }
  for(let n=0;n<used;n++){
    const i=indices[n],p=pixels[i],q=draft[i]
    if(q===p)continue
    pixels[i]=q
    if(stranded(i-1,p)||stranded(i+1,p)||stranded(i-w,p)||stranded(i+w,p))pixels[i]=p
  }
}

// Only unconnected colors can change in this pass. Once two pixels
// touch, neither can be taken from its neighbor by a later correction.
function join(pixels,tone,track,w,h,indices=null,used=w*h){
  for(let n=0;n<used;n++){
    const i=indices?indices[n]:n,p=pixels[i],x=i%w
    if(x&&pixels[i-1]===p||x+1<w&&pixels[i+1]===p||
       pixels[i-w]===p||pixels[i+w]===p)continue
    // At half tone a checker touches at its corners.
    if(indices&&(x&&(p===pixels[i-w-1]||p===pixels[i+w-1])||
      x+1<w&&(p===pixels[i-w+1]||p===pixels[i+w+1])))continue
    const l=tone[i],k=track[i]
    let best=Infinity,index=i
    // Prefer a neighbor on the same side of both a hue and a value cut.
    for(let d=0;d<4;d++){
      if(d===0?!x:d===1?x+1===w:d===2?i<w:i+w>=w*h)continue
      const j=d===0?i-1:d===1?i+1:d===2?i-w:i+w
      const cost=Math.abs(l-tone[j])+(k===track[j]?0:9)
      if(cost<best){best=cost;index=j}
    }
    pixels[i]=pixels[index]
  }
}

function compile(palette,w,h){
  const city=palette.id==='map',custom=!city&&palette.id!=='winter'
  const {table,ends,solid,light,hues,level}=paletteTable(palette)
  const {veil,ink}=paper(w,h),area=w*h
  const tone=new Uint8ClampedArray(area),track=new Uint8Array(area)
  const accents=new Uint32Array(area),cell=new Uint32Array(area)
  const draft=new Uint32Array(area),priority=new Uint8Array(area)
  let spread
  return function shade(image,glow,dither=24,side=2){
    const src=image.data,pixels=new Uint32Array(src.buffer,src.byteOffset,area)
    for(let i=0,p=0;i<area;i++,p+=4){
      const r=src[p],g=src[p+1],b=src[p+2],hi=Math.max(r,g,b)
      if(custom){
        const index=(r>>3)*1024+(g>>3)*32+(b>>3)
        tone[i]=light[index]
        track[i]=hues[index]
      }else{
        tone[i]=(dot(r,g,b)*.843+hi*.157)*veil[i]/255
        if(city){
          const hot=r-Math.max(.88*b,.94*g),sea=g-.69*b-.216*r
          const chroma=hi-Math.min(r,g,b)
          track[i]=chroma<.105*hi?0:hot>7?hot>22?6:hot>13?5:4:sea>2?sea>9?3:sea>5?2:1:0
        }
      }
    }
    let points=0
    const energy=glow?.data,cols=glow?.width,center=(side-1)>>1
    for(let y=0,i=0;y<h;y++)for(let x=0;x<w;x++,i++){
      const v=tone[i],l=x?tone[i-1]:v,r=x+1<w?tone[i+1]:v
      const u=y?tone[i-w]:v,d=y+1<h?tone[i+w]:v
      const dx=Math.abs(l-v)+Math.abs(r-v),dy=Math.abs(u-v)+Math.abs(d-v)
      const lap=4*v-l-r-u-d
      const delta=Math.max(l,r,u,d)-Math.min(l,r,u,d)
      const peak=v-Math.max(l,r,u,d),pit=Math.min(l,r,u,d)-v
      // Light above display white is recorded every eight camera pixels.
      const k=4*(((y*side+center)>>3)*cols+((x*side+center)>>3))
      const radiant=energy&&v>150&&(energy[k]+energy[k+1]+energy[k+2]>12)
      let m,stroke
      if(radiant||peak>31||v>=210&&lap>52){
        m=4;stroke=Math.min(13,Math.max(0,lap*.13))
      }else if(delta>55||dx+dy>113){
        m=5;stroke=Math.max(-28,Math.min(15,lap*.16))
      }else if(dy>dx*2+9){
        m=2;stroke=ink[i+area]+lap*.10
      }else if(dx>dy*2+9){
        m=3;stroke=ink[i+2*area]+lap*.10
      }else{
        m=dx+dy>22?1:0
        stroke=ink[i]*(m?.76:.54)-lap*.177
      }
      const lum=Math.max(0,Math.min(255,Math.round(v+stroke*(custom?Math.min(1,v/40,(255-v)/40):1))))
      const bin=custom?track[i]*slots+level[lum]:track[i]*256+lum
      cell[i]=16*(bin*count+m)+(x&3)+((y&3)<<2)
      pixels[i]=solid[bin]
      // Make a pin light, eye or deep notch a controlled two-pixel dash.
      if((peak>51||pit>55)&&x&&x+1<w&&y&&y+1<h)accents[points++]=i
    }
    for(let a=0;a<points;a++){
      const i=accents[a],p=pixels[i]
      if(p===pixels[i-1]||p===pixels[i+1]||p===pixels[i-w]||p===pixels[i+w])continue
      const v=tone[i]
      let j=Math.abs(v-tone[i-1])<Math.abs(v-tone[i+1])?i-1:i+1
      if(Math.abs(v-tone[i-w])+5<Math.abs(v-tone[j]))j=i-w
      if(Math.abs(v-tone[i+w])+5<Math.abs(v-tone[j]))j=i+w
      pixels[j]=p
    }
    join(pixels,tone,track,w,h)
    if(dither){
      const wide=dither>36
      if(wide&&!spread)spread={left:new Int16Array(area),source:new Uint32Array(area)}
      const used=borders(pixels,tone,cell,priority,draft,accents,w,h,dither,custom?slots:256,table,ends,wide&&spread)
      print(pixels,priority,draft,accents,used,w)
      join(pixels,tone,track,w,h,accents,used)
    }
    return image
  }
}
if(worker){
  self.onmessage=({data})=>{
    const result=imported(data)
    self.postMessage(result,Object.values(result).map(a=>a.buffer))
  }
}else window.periPigment={films,compile,prepare,average}
})()
