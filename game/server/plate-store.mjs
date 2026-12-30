import {readFileSync,statSync} from 'node:fs'

// The optional worker map carries cell-centred residuals, catchment
// routing and groundwater supply. The deployment verifies SHA-256.
// This word checksum also catches truncation before the first query.
function load(path){
  if(path===undefined){
    path='maps/pelagos.pcr'
    if(!statSync(path,{throwIfNoEntry:false})?.isFile())return null
  }else if(path==='')return null
  else if(!statSync(path).isFile())throw new Error('invalid PERI_CRUST file')
  const buffer=readFileSync(path)
  if(buffer.byteLength<128||buffer.byteLength%4)throw new Error('truncated PERI_CRUST')
  const s=new Uint32Array(buffer.buffer,buffer.byteOffset,buffer.byteLength/4)
  const [signature,layout,body,n,radius,sea,layers,cells,epochs,years,check,model]=s
  if(signature!==0x31534c50||layout!==1||body!==0||radius!==10000000||sea!==7790||
     layers!==2||n<256||n>8192||n%2||cells!==(n+2)**2||
     model!==7302||s.length!==32+layers*cells)throw new Error('invalid PERI_CRUST schema')
  let h=0x811c9dc5
  for(let i=32;i<s.length;i++)h=Math.imul(h^s[i],0x01000193)
  if((h>>>0)!==check)throw new Error('invalid PERI_CRUST payload')
  return {n,width:n+2,epochs,years,check,model,bed:s.subarray(32,32+cells),channels:s.subarray(32+cells)}
}

export const solid=load(process.env.PERI_CRUST)
