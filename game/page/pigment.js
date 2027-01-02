// Final screen pass, after the game has lit the scene. The software shader
// works on the camera grid. Its only possible outputs are entries in the ink
// table. Nothing gets filtered or converted to video after this pass.
;(()=>{
'use strict'
const map=[
  '100f26 191d3a 1c395e 235577 317692 3999a8 73c49e bccb85 f8e1ae fffbdb',
  '100f26 241633 3c2948 344954 3f736a 589454 9eae43 f0be67 fdc98e fffbdb',
  '100f26 26172b 542647 80395a b45251 d97652 eca350 e6d773 e7f5a2 fffbdb'
].map(s=>s.split(' '))
const films=[
  {id:'map',name:'Königsberg',colors:[...new Set(map.flat())]},
  {id:'winter',name:'Boat New Year',colors:'0b0d2c 162358 1e3180 263fa9 4e65c7 8198de c5d8f7 fefefe'.split(' ')}
]
const bayer=[0,12,3,15,8,4,11,7,2,14,1,13,10,6,9,5]
const dot=(r,g,b)=>.236*r+.548*g+.216*b
function smooth(lo,hi,x){
  const q=Math.min(1,Math.max(0,(x-lo)/(hi-lo)))
  return q*q*(3-2*q)
}
function rgb(hex){
  const n=parseInt(hex,16)
  return [n>>16,(n>>8)&255,n&255]
}
function ink(hex){
  return new Uint32Array(new Uint8Array([...rgb(hex),255]).buffer)[0]
}
// Each boundary in a ramp has a position and a width. Ordered hatching is
// confined to those boundaries so that the middle of each step is flat.
function film(id){
  if(id==='winter'){
    const levels=[.834,1.457,2.149,3.591,4.713,5.837,7.045]
    const widths=[.631,.846,.991,1.152,1.32,1.498,1.567]
    return [{ink:films[1].colors.map(ink),stops:levels.map((x,i)=>[x,widths[i]*1.153])}]
  }
  return map.map(row=>({ink:row.map(ink),stops:row.slice(1).map((_,i)=>[i+.5,1])}))
}

// Pick a separate monotone lighting ramp for each material hue. Only the
// palette load does perceptual color matching. A large palette costs the
// same per shaded pixel as a small one.
const axes=32
function lab(r,g,b){
  const linear=x=>x<10.315?x/3294.6:((x/255+.055)/1.055)**2.4
  const x=linear(r),y=linear(g),z=linear(b)
  const l=Math.cbrt(.41222147*x+.53633254*y+.05144599*z)
  const m=Math.cbrt(.21190350*x+.68069955*y+.10739696*z)
  const s=Math.cbrt(.08830246*x+.28171884*y+.62997870*z)
  return [.21045426*l+.79361779*m-.00407205*s,
    1.97799850*l-2.42859221*m+.45059371*s,
    .02590404*l+.78277177*m-.80867577*s]
}
let hueTable
function materialHues(){
  if(hueTable)return hueTable
  hueTable=new Uint8Array(32768)
  for(let i=0;i<32768;i++){
    const [l,a,b]=lab((i>>10)*8+4,((i>>5)&31)*8+4,(i&31)*8+4)
    const chroma=Math.hypot(a,b)/(.35+.65*l)
    const h=(axes+Math.round(Math.atan2(b,a)*axes/(2*Math.PI)))%axes
    hueTable[i]=chroma<.025?0:1+h+(chroma<.092?0:axes)
  }
  return hueTable
}
function imported(colors){
  const stock=colors.map(hex=>{
    const [l,a,b]=lab(...rgb(hex))
    return {l,a,b,ink:ink(hex)}
  }).sort((a,b)=>a.l-b.l)
  const first=stock[0].l, span=stock.at(-1).l-first
  // Stretch to the actual range, even when all of the inks are dark.
  // Very close lightnesses mostly describe a change in hue.
  for(const p of stock)p.y=span>1e-6?(p.l-first)/span:.5
  const steps=Math.min(13,Math.max(3,Math.round(2+1.6*Math.sqrt(stock.length))))
  const ramps=[]
  for(let i=0;i<=2*axes;i++){
    const angle=(i-1)*Math.PI*2/axes, s=i===0?0:i>axes?.166:.074
    const a=s*Math.cos(angle),b=s*Math.sin(angle)
    // The chroma penalty is constant along the lightness axis. Nearest
    // colors therefore never get darker as the light on a surface rises.
    const penalties=stock.map(p=>1.36*((p.a-a)**2+(p.b-b)**2))
    const row=[]
    for(let j=0;j<steps;j++){
      const light=j/(steps-1)
      let best=Infinity,chosen
      for(let k=0;k<stock.length;k++){
        const d=penalties[k]+(stock[k].y-light)**2
        if(d<best){best=d;chosen=stock[k]}
      }
      if(chosen!==row.at(-1))row.push(chosen)
    }
    const stops=row.slice(1).map((p,k)=>{
      const lo=row[k].y,hi=p.y
      return [(lo+hi)*4.5,Math.min(11,Math.max(.7,9*(hi-lo)))*(row.length<4?1.38:1)]
    })
    ramps.push({ink:row.map(p=>p.ink),stops})
  }
  return {ramps,hues:materialHues()}
}

const steps=256, gates=32, pitch=steps*gates
function buildTable(ramps,winter){
  const table=new Uint32Array(ramps.length*pitch)
  const strength=.14+.69*.531
  for(let t=0;t<ramps.length;t++){
    const row=ramps[t]
    for(let i=0;i<steps;i++){
      // The game camera has already exposed the light. Leave room at the
      // top of the film ramps for a reflection to outshine a white beach.
      // Use one fixed curve so crossing into shade never changes exposure.
      const z=i/255
      const v=(winter?.695:.846)*z+.039*smooth(.06,.26,z)+.13*smooth(.58,.98,z)
      const mid=smooth(.068,.43,v)*(1-smooth(.494,.91,v))
      const q=Math.min(9,Math.max(0,(v-.034)*10.5-.067*mid+.112*smooth(.56,.84,v)))
      const x=winter?9*Math.pow(q/9,.98):q
      for(let j=0;j<gates;j++){
        const d=((j+.5)/gates-.5)*strength*(.77+.26*mid)
        let k=0
        while(k<row.stops.length&&x>=row.stops[k][0]+d*row.stops[k][1])k++
        table[t*pitch+j*steps+i]=row.ink[k]
      }
    }
  }
  return table
}

// Run a flat brush across the paper once, with a narrow broken tip.
// Reuse the marks in each orientation. No random choices during a flight.
let strokes
function brush(){
  if(strokes)return strokes
  const marks=new Int16Array(128*128)
  let seed=237891
  function draw(){seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed/4294967296}
  function layer(count,length,thickness,amount){
    for(let i=0;i<count;i++){
      const x=draw()*128|0,y=draw()*128|0,n=length*(.6+.84*draw())|0
      const width=1+(draw()*thickness|0),slope=draw()*.32-.16
      const p=Math.round((draw()-.5)*amount)
      for(let j=0;j<n;j++){
        const top=y+Math.round(j*slope),tip=j>n*.68
        for(let k=0;k<width;k++){
          if(tip&&k&&k+j>=n)break
          const at=((top+k)&127)*128+((x+j)&127)
          marks[at]+=tip?p>>1:p
        }
      }
    }
  }
  layer(440,14,5,21)
  layer(1740,6,2,31)
  layer(1300,3,1,16)
  return strokes=marks
}
// Same ordered screen as the films. The marks move a boundary between
// two inks, never the light itself or the colors on a finished picture.
function paper(w,h){
  const veil=new Uint8Array(w*h),order=new Uint8Array(w*h*4)
  const marks=brush(),area=w*h
  const press=(i,d)=>Math.min(31,Math.max(0,Math.round(15.5+(d-15.5)*.61+.62*marks[i])))
  for(let y=0,i=0;y<h;y++)for(let x=0;x<w;x++,i++){
    const v=h-y-1, gate=bayer[(x&3)+4*(v&3)]
    const hatch=(x+v*3)&7
    const d=Math.floor(1.526*(gate+.5)+.948*(hatch+.5))
    const u=(x+(v>>3))&127
    order[i]=press(((v-(x>>2))&127)*128+u,d)
    order[i+area]=press(((v+(x>>5))&127)*128+u,d)
    order[i+2*area]=press(((x-(v>>5))&127)*128+((v+(x>>3))&127),d)
    order[i+3*area]=d
    const edge=smooth(.15,.83,Math.hypot((x+.5-w*.5)/h,(y+.5-h*.5)/h))
    veil[i]=Math.round(255-24*edge*edge)
  }
  return {veil,order}
}
function compile(palette,w,h){
  const winter=palette.id==='winter',city=palette.id==='map'
  const custom=winter||city?null:imported(palette.colors)
  const table=buildTable(custom?.ramps||film(palette.id),winter)
  const {veil,order}=paper(w,h),tone=new Uint8ClampedArray(w*h),track=new Uint8Array(w*h)
  return function shade(image){
    const src=image.data, pixels=new Uint32Array(src.buffer,src.byteOffset,w*h)
    for(let i=0,p=0;i<tone.length;i++,p+=4){
      const r=src[p],g=src[p+1],b=src[p+2],hi=Math.max(r,g,b)
      const value=dot(r,g,b)*.843+hi*.157
      tone[i]=value*veil[i]/255
      if(city){
        const gate=(order[i+3*tone.length]-16)/32
        const hot=r-Math.max(.88*b,.94*g),sea=g-.69*b-.216*r
        track[i]=hi-Math.min(r,g,b)<.13*hi?0:hot+16*gate>13?2:sea+9*gate>4.85?1:0
      }else if(custom)track[i]=custom.hues[(r>>3)*1024+(g>>3)*32+(b>>3)]
    }
    for(let y=0,i=0;y<h;y++)for(let x=0;x<w;x++,i++){
      const v=tone[i]
      // A one-pixel difference of the lit surface gives the darker side of
      // a silhouette its line. Keep sky and broad faces free of outlines.
      const west=x?tone[i-1]:v,east=x<w-1?tone[i+1]:v
      const north=y?tone[i-w]:v,south=y<h-1?tone[i+w]:v
      // Cluster faint differences. Reserve the key line for a real edge.
      const lap=4*v-north-south-west-east
      const edge=Math.max(-27,Math.min(16,lap*.154-Math.max(-6,Math.min(6,.28*lap))))
      const dx=Math.abs(west-east),dy=Math.abs(north-south)
      // Paint along a contour, with the fine ordered screen alone on
      // silhouettes. The latter preserves wires, branches and pin lights.
      const direction=dx+dy>=52?3:dy>2*dx+6?1:dx>2*dy+6?2:0
      const light=Math.max(0,Math.min(255,Math.round(v+edge)))
      pixels[i]=table[track[i]*pitch+order[i+direction*tone.length]*steps+light]
    }
    return image
  }
}
window.periPigment={films,compile}
})()
