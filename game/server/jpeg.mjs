/**
 * Combine independently encoded MCU-aligned strips by splicing entropy scans.
 * libjpeg inserts DRI every iMCU row. The entropy predictors restart there so
 * tile choices do not affect a single output pixel or a single compressed byte.
 * Accept only baseline JPEG from the authenticated render workers.
 */
const rst = Array.from({length:8},(_,i)=>Buffer.from([255,208+i]))
const eoi = Buffer.from([255,217])
function parse(b){
  let sof=0, dri=0, pos=2
  if(b.readUInt16BE()!==0xffd8||b.readUInt16BE(b.length-2)!==0xffd9)throw Error('JPEG boundaries')
  while(b[pos]===255){
    const type=b[pos+1], size=b.readUInt16BE(pos+2)
    if(size<2||pos+2+size>b.length-2)break
    if(type===192)sof=pos
    if(type===221)dri=b.readUInt16BE(pos+4)
    if(type===218&&sof&&dri){
      const offset=pos+size+2
      return {offset,sof,h:b.readUInt16BE(sof+5),w:b.readUInt16BE(sof+7),dri}
    }
    pos+=2+size
  }
  throw Error('Expected interleaved sequential JPEG with restart markers')
}

export function mergeJPEG(tiles,width,height,bounds=null){
  let y=0, block=0, offset=0, start=0
  const parts=[]
  for(const t of tiles){
    const b=t.data, header=parse(b)
    if(t.y!==y||t.h!==header.h||header.w!==width||header.dri!==Math.ceil(width/16)||y%16)
      throw Error('Noncontiguous JPEG strips')
    offset=header.offset
    if(!y){
      const first=Buffer.from(b.subarray(0,offset))
      first.writeUInt16BE(height,header.sof+5)
      parts.push(first)
      start=offset
      if(bounds)bounds.push(0)
    }else parts.push(rst[(block-1)&7])
    const scan=b.subarray(offset,-2)
    const n=Math.ceil(t.h/16)
    // Scan bytes 0xff are stuffed unless they introduce a marker.
    // Searching for the next expected two-byte sequence skips stuffed values.
    let cursor=0
    for(let i=0;i<n-1;i++){
      const j=scan.indexOf(rst[i&7],cursor)
      if(j<0)throw Error('Missing restart interval')
      scan[j+1]=208+((block+i)&7)
      cursor=j+2
      if(bounds)bounds.push(start+cursor)
    }
    parts.push(scan)
    start+=scan.length+2
    if(bounds)bounds.push(start)
    block+=n
    y+=t.h
  }
  if(y!==height)throw Error('Incomplete frame')
  parts.push(eoi)
  return parts
}
