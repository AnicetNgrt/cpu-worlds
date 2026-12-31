// Pack ice, icebergs and shelves under people's feet: the picture's own rule (banquise.node). PERI_ICE_SEA=1, exactly when the picture has it. Not set, or no module: exactly 0.
import {createRequire} from 'node:module'
import {spawnSync} from 'node:child_process'
import {fileURLToPath} from 'node:url'
import {worldSecond} from './clock.mjs'
import {solarTime} from './daylight.mjs'
let native=null
if(process.env.PERI_ICE_SEA==='1')try{
  // The rule reads the same two maps as the picture. Without them it answers with ice kilometres high, so then: no ice, and a line in the log.
  if(!process.env.PERI_BIOSPHERE||!process.env.PERI_CRUST)throw Error('PERI_BIOSPHERE and PERI_CRUST must name the maps of the picture')
  // a map that is missing or belongs to another program ends the whole process while the module loads, so a child process tries it first
  const file=fileURLToPath(new URL('./banquise.node',import.meta.url)),t0=spawnSync(process.execPath,['-e','require(process.argv[1]).height(new Float64Array([0,1e7,0,0,0,0,0,0]))',file],{timeout:20000,encoding:'utf8',execArgv:[]})
  if(t0.status!==0)throw Error('the module does not start: '+String(t0.stderr||t0.error||'').replace(/\s+/g,' ').slice(0,160))
  native=createRequire(import.meta.url)('./banquise.node');const t=new Float64Array(8);t[1]=1e7;native.height(t)
  if(!(t[6]>=0&&t[6]<2000))throw Error('a height of '+t[6]+' m on the equator')
}catch(e){native=null;console.error('banquise: PERI_ICE_SEA left out, no ice to stand on: '+e.message)}
export const iceOn=!!native
const p=new Float64Array(8),fixed=process.env.TEST_ICE_CLOCK?+process.env.TEST_ICE_CLOCK:null
// metres of ice over the land (or over the water) at this direction; land: metres over the water
export function seaIce(x,y,z,land){if(!native)return 0;const k=1e7/Math.sqrt(x*x+y*y+z*z);p[1]=x*k;p[2]=y*k;p[3]=z*k;p[4]=land;p[5]=solarTime(fixed??worldSecond(performance.now()*.001));native.height(p);return p[6]}
