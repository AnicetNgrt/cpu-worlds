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
const {count,printer,lab,blend,swatch,brush}=root.periMixtures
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
  const ramps=winter?[palette.colors.map(swatch)]:map.map(a=>a.map(swatch))
  for(let k=0;k<256;k++){
    const q=grade(k/255,winter)
    const points=ramps.map(row=>timeOfDay(row,winter?blue(q):staircase(q)))
    fit(points[0],table,k*pitch,solid)
    for(let n=1;n<tracks;n++){
      const target=blend(points[0],points[n<=3?1:2],((n-1)%3+1)/3)
      fit(target,table,(n*256+k)*pitch,solid)
    }
  }
  return {table,solid}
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
  const {fit,stock}=printer(palette.colors)
  const first=stock[0].l,range=stock.at(-1).l-first
  const levels=Math.min(14,Math.max(5,Math.round(2+1.6*Math.sqrt(stock.length))))
  const table=new Uint32Array(slots*(3*axes+1)*pitch)
  const solid=new Uint32Array(slots*(3*axes+1))
  const level=new Uint8Array(256)
  for(let i=0;i<256;i++){
    level[i]=Math.round((slots-1)*staircase(i*levels/255)/levels)
  }
  for(let n=0;n<=axes*3;n++){
    const angle=(n-1)*Math.PI*2/axes,c=n===0?0:n<=axes?.052:n<=2*axes?.115:.208
    const a=c*Math.cos(angle),b=c*Math.sin(angle)
    for(let j=0;j<slots;j++){
      fit({l:first+range*j/(slots-1),a,b},table,(n*slots+j)*pitch,solid)
    }
  }
  return {table,solid,level,...coordinates()}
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
      if(!signal.aborted&&data?.table?.length===slots*(3*axes+1)*pitch&&data.solid)palettes.set(p,data)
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
function paper(w,h){
  const area=w*h,veil=new Uint8Array(area),ink=new Int8Array(area*3)
  const pattern=new Uint8Array(area*count*2),marks=brush()
  for(let y=0,i=0;y<h;y++)for(let x=0;x<w;x++,i++){
    const u=(x+(y>>4))&127,v=(y-(x>>4))&127
    // A broad underpainting and a shorter slanting stroke. The sheen
    // runs along, rather than across, the direction of a reflection.
    const wash=marks[((y>>1)&127)*128+((x>>1)&127)]
    ink[i]=Math.round(wash*.31+marks[((v+(x>>2))&127)*128+u]*.30)
    ink[i+area]=Math.round(marks[v*128+u]*.31)
    ink[i+2*area]=Math.round(marks[u*128+v]*.31)
    // Double the short dimension of each woven mark, keep glints long.
    const across=((x>>1)&3)+4*(y&3)
    pattern[i]=across
    pattern[i+area]=across
    pattern[i+2*area]=((x>>2)&3)+4*(y&3)
    pattern[i+3*area]=(x&3)+4*((y>>2)&3)
    pattern[i+4*area]=across
    pattern[i+5*area]=(x&3)+4*(y&3)
    const base=i+area*count,block=((x>>1)&3)+4*((y>>1)&3)
    pattern[base]=block;pattern[base+area]=block
    pattern[base+2*area]=((x>>2)&3)+4*((y>>1)&3)
    pattern[base+3*area]=((x>>1)&3)+4*((y>>2)&3)
    pattern[base+4*area]=block;pattern[base+5*area]=across
    const edge=smooth(.15,.83,Math.hypot((x+.5-w*.5)/h,(y+.5-h*.5)/h))
    veil[i]=Math.round(255-24*edge*edge)
  }
  return {veil,ink,pattern}
}

// Only unconnected colors can change in this pass. Once two pixels
// touch, neither can be taken from its neighbor by a later correction.
function join(pixels,tone,track,w,h){
  for(let y=0,i=0;y<h;y++)for(let x=0;x<w;x++,i++){
    const p=pixels[i]
    if(x&&pixels[i-1]===p||x+1<w&&pixels[i+1]===p||
       y&&pixels[i-w]===p||y+1<h&&pixels[i+w]===p)continue
    const l=tone[i],k=track[i]
    let best=Infinity,index=i
    // Prefer a neighbor on the same side of both a hue and a value cut.
    for(let d=0;d<4;d++){
      if(d===0?!x:d===1?x+1===w:d===2?!y:y+1===h)continue
      const j=d===0?i-1:d===1?i+1:d===2?i-w:i+w
      const cost=Math.abs(l-tone[j])+(k===track[j]?0:9)
      if(cost<best){best=cost;index=j}
    }
    pixels[i]=pixels[index]
  }
}

function compile(palette,w,h){
  const city=palette.id==='map',custom=!city&&palette.id!=='winter'
  const {table,solid,light,hues,level}=paletteTable(palette)
  const {veil,ink,pattern}=paper(w,h),area=w*h
  const tone=new Uint8ClampedArray(area),track=new Uint8Array(area)
  const accents=new Uint32Array(area)
  return function shade(image,glow,dither=1){
    const offset=dither===2?count*area:0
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
    const energy=glow?.data,cols=glow?.width
    for(let y=0,i=0;y<h;y++)for(let x=0;x<w;x++,i++){
      const v=tone[i],l=x?tone[i-1]:v,r=x+1<w?tone[i+1]:v
      const u=y?tone[i-w]:v,d=y+1<h?tone[i+w]:v
      const dx=Math.abs(l-v)+Math.abs(r-v),dy=Math.abs(u-v)+Math.abs(d-v)
      const lap=4*v-l-r-u-d
      const delta=Math.max(l,r,u,d)-Math.min(l,r,u,d)
      const peak=v-Math.max(l,r,u,d),pit=Math.min(l,r,u,d)-v
      // The game sends light above display white on its own 8-pixel
      // grid. Images without a light channel still carry local contrast.
      const k=4*((y>>3)*cols+(x>>3))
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
        stroke=ink[i]-lap*.177
      }
      const lum=Math.max(0,Math.min(255,Math.round(v+stroke*(custom?Math.min(1,v/40,(255-v)/40):1))))
      const bin=custom?track[i]*slots+level[lum]:track[i]*256+lum
      const cell=bin*count+m
      pixels[i]=dither?table[16*cell+pattern[offset+i+m*area]]:solid[bin]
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
    return image
  }
}
if(worker){
  self.onmessage=({data})=>{
    const result=imported(data)
    self.postMessage(result,Object.values(result).map(a=>a.buffer))
  }
}else window.periPigment={films,compile,prepare}
})()
