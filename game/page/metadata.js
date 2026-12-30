// Metadata v1 is a packet-local optimization. Both ends must agree on every
// positional key, symbol and value tag. A wire change requires a new version.
;(()=>{
'use strict'
// Optional metadata-only wire codec. Decoding requires no previous packet,
// previous browser generation, host identity or camera sequence. AVC access
// units remain separate. The first byte '[' identifies a compact JSON tuple,
// and '{' continues to mean ordinary JSON. Unknown fields pass through.
const one=(write,read)=>({write,read})
const list=codec=>one(xs=>xs.map(codec.write),xs=>xs.map(codec.read))

function shape(fields,children={}){
  const keys=fields.split(' '),idx=new Set(keys)
  const nested=keys.map(k=>children[k])
  const groups=Math.ceil(keys.length/30)
  const write=o=>{
    if(!o||Array.isArray(o)||typeof o!=='object')return o
    const a=Array(groups).fill(0)
    for(let i=0;i<keys.length;i++){
      const v=o[keys[i]]
      if(v===undefined)continue
      a[Math.floor(i/30)]|=1<<(i%30)
      a.push(v!=null&&nested[i]?nested[i].write(v):v)
    }
    // A sparse unknown tail allows independent upgrades of the gateway
    // and client. Keep these objects under their original JSON semantics.
    if(Object.keys(o).length>a.length-groups){
      let tail
      for(const k of Object.keys(o))if(!idx.has(k)&&o[k]!==undefined){
        if(!tail)tail=Object.create(null)
        tail[k]=o[k]
      }
      if(tail)a.push(tail)
    }
    return a
  }
  const read=a=>{
    if(!Array.isArray(a))return a
    const o={}
    let cursor=groups
    for(let i=0;i<keys.length;i++){
      if(a[Math.floor(i/30)]&(1<<(i%30))){
        const value=a[cursor++]
        o[keys[i]]=value!=null&&nested[i]?nested[i].read(value):value
      }
    }
    if(![a.length,a.length-1].includes(cursor))throw Error('Incomplete wire tuple')
    if(cursor===a.length)return o
    return {...o,...a[cursor]}
  }
  return one(write,read)
}

const rect=shape('x y w h rescuedFrom')
const player=shape('id name rows strips',{strips:list(rect)})
const worker=shape('id cores ms rtt load mp players',{players:list(player)})
const strip=shape('worker x y w h n ms encode rescuedFrom')
const shard=shape('index count x y w h top bottom left right run queued prev reply replies tx issue race rescueStart')
const planet=shape('id name pos radius descent stormEye rings')
const peer=shape('id name pos forward up')
const placement=shape('policy plan team peers revision pressure ratio service')
const elastic=shape('active pool limit reason pressure ms queue switches moves team planned')
const repair=shape('alarms copies bytes original lost reports busy swaps moved restores')
const single=shape('frame batch t seq w h me merged native codec key avc ms workers strips shard avcMs jpegDecode avcEncode avcAvailable ackMs quality limit maxBands pairable fps',
  {workers:list(worker),strips:list(strip),shard})
const primary=shape('frame batch t seq w h me merged native codec key avc ms workers strips shard avcMs jpegDecode avcEncode avcAvailable ackMs quality limit maxBands pairable fps world version name pos forward up right tanHalf speed heading near alt agl mode target following peers bodies placement elastic repair',
  {workers:list(worker),strips:list(strip),shard,peers:list(peer),bodies:list(planet),placement,elastic,repair})
const utf8=new TextEncoder()
const decode=new TextDecoder()
function tuple(o){
  if(!o?.shard||o.codec!=='h264')return o
  const channel=o.shard.index?1:2
  const token=(channel===1?single:primary).write(o)
  token.unshift(channel)
  return token
}
function stringify(o){return JSON.stringify(tuple(o))}
function parse(text){return expand(JSON.parse(text))}
function expand(a){
  if(!Array.isArray(a))return a
  if(a[0]!==1&&a[0]!==2)throw Error('Unknown wire tuple')
  const h=(a[0]===1?single:primary).read(a.slice(1))
  if(!h?.shard||!h.workers||!h.strips||!Number.isInteger(h.frame))throw Error('Missing frame fields')
  return h
}
// Binary candidate. Keep a version signature distinct from JSON and use only
// with negotiated peers. Common values use one byte. Exact IEEE-754 doubles
// remain doubles whenever decimal scaling would change the original number.
const symbols=['h264','avc1.42C02A','hybrid','batch','exclusive','compute','headroom','link',
    'manual','orbit','approach','descent','surface','formation','ring','rendezvous']
const codes=new Map(symbols.map((v,i)=>[v,192+i]))
const prefix=[0x50,0x52,1]
const maxHeader=65535
const work=new Uint8Array(maxHeader)
const view=new DataView(work.buffer)
function emit(value,pos,depth){
  if(depth>10||pos+10>maxHeader)throw Error('Use JSON fallback')
  if(value===null){work[pos]=208;return pos+1}
  if(value===false){work[pos]=209;return pos+1}
  if(value===true){work[pos]=210;return pos+1}
  if(typeof value==='number'){
    if(value>=0&&value<=127&&value===Math.floor(value)){work[pos]=value;return pos+1}
    if(value>=0&&value<=65535&&value===Math.floor(value)){
      work[pos]=211;view.setUint16(pos+1,value,true);return pos+3
    }
    const cents=Math.round(value*100)
    if(cents>=-32768&&cents<=32767&&cents/100===value){
      work[pos]=212;view.setInt16(pos+1,cents,true);return pos+3
    }
    if(value>=0&&value<=4294967295&&value===Math.floor(value)){
      work[pos]=213;view.setUint32(pos+1,value,true);return pos+5
    }
    if(!Number.isFinite(value)){work[pos]=208;return pos+1}
    work[pos]=214;view.setFloat64(pos+1,value,true);return pos+9
  }
  if(Array.isArray(value)){
    if(value.length>255)throw Error('Use JSON fallback')
    if(value.length<32)work[pos++]=128+value.length
    else{work[pos++]=215;work[pos++]=value.length}
    for(const element of value)pos=emit(element,pos,depth+1)
    return pos
  }
  const object=typeof value!=='string'
  if(!object){
    const tag=codes.get(value)
    if(tag!==undefined){work[pos]=tag;return pos+1}
  }
  const s=object?JSON.stringify(value):value
  if(!object&&s.length<32){
    let i=0
    for(;i<s.length;i++){
      const c=s.charCodeAt(i)
      if(c>127)break
      work[pos+1+i]=c
    }
    if(i===s.length){
      if(pos+i+1>maxHeader)throw Error('Use JSON fallback')
      work[pos]=160+i
      return pos+i+1
    }
  }
  // The v1 reader strips a leading BOM. A lone surrogate is lost by UTF-8.
  // Keep old readers compatible by falling back to escaped JSON for these packets.
  if(!object&&(s.charCodeAt(0)===0xfeff||/[\uD800-\uDFFF]/u.test(s)))throw Error('Use JSON fallback')
  const bytes=utf8.encode(s)
  if(bytes.length+pos+3>maxHeader)throw Error('Use JSON fallback')
  work[pos]=object?217:216
  view.setUint16(pos+1,bytes.length,true)
  work.set(bytes,pos+3)
  return pos+3+bytes.length
}
function binaryHeader(o){
  if(o?.codec==='h264'&&o.shard){
    try{
      work.set(prefix)
      return work.slice(0,emit(tuple(o),prefix.length,0))
    }catch{}
  }
  return utf8.encode(JSON.stringify(o))
}
function openHeader(data){
  if(data[0]!==prefix[0])return parse(decode.decode(data))
  if(data[1]!==prefix[1]||data[2]!==prefix[2]||data.length>maxHeader)throw Error('Bad header')
  let pos=prefix.length
  const reader=new DataView(data.buffer,data.byteOffset,data.byteLength)
  function read(depth){
    if(depth>10||pos>=data.length)throw Error('Truncated header')
    const tag=data[pos++]
    if(tag<128)return tag
    if(tag<160||tag===215){
      const size=tag===215?reader.getUint8(pos++):tag-128
      const array=[]
      for(let i=0;i<size;i++)array.push(read(depth+1))
      return array
    }
    if(tag<192||tag===216||tag===217){
      const len=tag<192?tag-160:reader.getUint16(pos,true)
      if(tag>=216)pos+=2
      if(pos+len>data.length)throw Error('Truncated field')
      const s=decode.decode(data.subarray(pos,pos+len))
      pos+=len
      return tag===217?JSON.parse(s):s
    }
    if(tag<208)return symbols[tag-192]
    if(tag===208)return null
    if(tag===209)return false
    if(tag===210)return true
    if(tag===211){pos+=2;return reader.getUint16(pos-2,true)}
    if(tag===212){pos+=2;return reader.getInt16(pos-2,true)/100}
    if(tag===213){pos+=4;return reader.getUint32(pos-4,true)}
    if(tag===214){pos+=8;return reader.getFloat64(pos-8,true)}
    throw Error('Unknown field tag')
  }
  const result=expand(read(0))
  if(pos!==data.length)throw Error('Unexpected header length')
  return result
}

globalThis.periMeta=Object.freeze({version:1,encode:binaryHeader,decode:openHeader})
})()
