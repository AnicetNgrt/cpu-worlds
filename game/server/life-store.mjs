import {solid} from './plate-store.mjs'
import {readFileSync,statSync} from 'node:fs'

// Eight fractional vegetation pools in two fixed planes. The optional
// third plane contains soil water, thirst, dry-season stress and snow.
function load(path){
  if(path===undefined){
    if(!solid)return null
    path='maps/life.pve'
    if(!statSync(path,{throwIfNoEntry:false})?.isFile())return null
  }else if(path==='')return null
  else if(!statSync(path).isFile())throw new Error('invalid PERI_BIOSPHERE file')
  const buffer=readFileSync(path)
  if(buffer.byteLength<128||buffer.byteLength%4)throw new Error('truncated PERI_BIOSPHERE')
  const s=new Uint32Array(buffer.buffer,buffer.byteOffset,buffer.byteLength/4)
  const [signature,layout,body,n,radius,sea,layers,cells,epochs,years,check,model]=s
  const legacy=(model===7702||model===7703)&&s[13]===0x3159454c
  const balance=model===7704&&s[13]===0x3259454c
  const seasonal=legacy||balance
  if(seasonal){
    let crc=0x811c9dc5
    for(let i=13;i<=30;i++){
      if(i>13&&s[i]>128000)throw new Error('invalid biosphere temperature')
      crc=Math.imul(crc^s[i],0x01000193)
    }
    if((crc>>>0)!==s[31])throw new Error('invalid biosphere climate')
  }
  if(signature!==0x31455650||layout!==1||body!==0||radius!==10000000||sea!==7790||
     layers!==(model>=7703?3:2)||n<256||n>4096||n%2||cells!==(n+2)**2||
     (!seasonal&&model!==7701)||!solid||s[12]!==solid.check||s.length!==32+layers*cells)throw new Error('invalid PERI_BIOSPHERE schema')
  let h=0x811c9dc5
  for(let i=32;i<s.length;i++)h=Math.imul(h^s[i],0x01000193)
  if((h>>>0)!==check)throw new Error('invalid PERI_BIOSPHERE payload')
  // Same temperature crossings, units and rounding as native Map.
  const limit=millidegrees=>{
    const q=64000+millidegrees
    for(let i=0;i<16;i++){
      const lo=s[14+i],hi=s[15+i]
      if(lo>=q&&q>hi)return Math.fround(Math.sqrt((i+(lo-q)/(lo-hi))/16))
    }
    return s[14]<q?0:1
  }
  const edge=balance?limit(-5400):.865
  const inner=balance?Math.min(limit(7800),Math.max(0,Math.fround(edge-Math.fround(.033)))):.647
  const span=balance?Math.max(Math.fround(.0001),Math.fround(edge-inner)):.218
  return {n,width:n+2,epochs,years,check,model,seasonal,edge,span,thermal:seasonal?s.subarray(14,31):null,trees:s.subarray(32,32+cells),herbs:s.subarray(32+cells,32+2*cells),
          regime:model>=7703?s.subarray(32+2*cells):null}
}

export const life=load(process.env.PERI_BIOSPHERE)

// This axis is shared with the native ephemeris. It affects root acceptance
// and growth only. The coordinates used to address solid terrain stay fixed.
export function rootedLatitude(n){
  if(!life?.seasonal)return n[1]
  return n[0]*.4300017810761546-n[1]*.793849441986747-n[2]*.4300017810761546
}

export function treeCollar(latitude){
  if(life?.model===7704){
    const f=Math.fround
    const d=f(life.edge-Math.abs(f(latitude)))
    const w=Math.min(1,Math.max(0,f(d/life.span)))
    return f(f(w*w)*f(3-2*w))
  }
  const x=Math.min(1,Math.max(0,(.865-Math.abs(latitude))/.218))
  return x*x*(3-2*x)
}
