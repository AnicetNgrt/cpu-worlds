import {createRequire} from 'node:module'
import {existsSync} from 'node:fs'
// An explicit empty setting selects a world without a solved cover map.
// Never approximate the native sampler if a map is active.
const path=process.env.PERI_COVER
const requested=path==null ? existsSync('maps/pelagos.pco') : Boolean(path)
const native=requested?createRequire(import.meta.url)('./cover.node'):null
export const liveCover=Boolean(native)
export const shoreCover=liveCover&&Number("1")>0
export const groundSupply=shoreCover?native.bank:null
export const availableStem=shoreCover?native.availableStem:null
if(shoreCover&&(!native.shore||!groundSupply||!availableStem))throw new Error('Alluvial succession needs the matching cover module')
export function occupied(n,opening,amount,bank){
  if(shoreCover&&bank)return native.shore(n[0],n[1],n[2],opening,bank.available,bank.loss)
  return native?native.accept(n[0],n[1],n[2],opening):.013+.845*amount
}
