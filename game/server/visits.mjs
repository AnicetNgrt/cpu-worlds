// Notes on every visit, for whoever wants to know how well the game runs for its players: visits.jsonl in the gateway's own folder, one line per open page every 10 s
// and one at its end. Nothing in it says who it was: a visit has a random name that ends with it. The two newest files are kept, 20 MB each.
import {appendFile,rename,stat} from 'node:fs/promises'
import {randomBytes} from 'node:crypto'
import {nearest} from './sites.mjs'
const FILE='visits.jsonl',MOST=20e6,EVERY=10000,BACK=60000
const WHY=['age95','lateR','lateL','lateD','lateP','lag95','decode95']      // from the page's own last report: how old the pictures are, and how many came late because of drawing, the way, decoding, the page
const ended=new Map()      // whose page closed in the last minute, in memory only: a page that comes back soon was loaded again or had lost its connection
let writing=Promise.resolve(),told=false
function write(line){
  writing=writing.then(async()=>{
    if((await stat(FILE).catch(()=>null))?.size>MOST)await rename(FILE,FILE+'.1')
    await appendFile(FILE,JSON.stringify(line)+'\n',{mode:0o600})
  }).catch(e=>{if(!told){told=true;console.warn('Notes on visits cannot be written:',e.message)}})
}
const at=()=>new Date().toISOString().slice(0,19)+'Z'
export function begin(c,now){
  for(const [who,t] of ended)if(now-t>BACK)ended.delete(who)
  const before=ended.get(c.socket.player)
  c.visit={name:randomBytes(4).toString('hex'),begun:now,shown:0,last:null,gap:0,first:null}
  write({at:at(),visit:c.visit.name,begins:true,...(before===undefined?{}:{afterSeconds:Math.round((now-before)/100)/10})})
}
/** The page says that it has shown n more whole pictures. */
export function picture(c,now,n){
  const v=c.visit;if(!v)return
  v.first??=now-v.begun;v.shown+=n
  if(v.last!==null)v.gap=Math.max(v.gap,now-v.last)
  v.last=now
}
/** A page that is hidden gets no pictures: that is not a gap. */
export function hidden(c){if(c.visit)c.visit.last=null}
function note(c,now,bodies,since){
  const v=c.visit,p=c.p,body=bodies[p.near],open=v.last===null?0:now-v.last
  const line={at:at(),visit:v.name,seconds:Math.round((now-v.begun)/1000),place:nearest(p.pos,body),body:body?.name??p.near,metres:Math.round(p.agl*1e6),moves:p.mode,
    pictures:Math.round(v.shown/Math.max(.001,since/1000)*100)/100,gapMs:Math.round(Math.max(v.gap,open)),firstMs:v.first===null?null:Math.round(v.first),hidden:!!c.pause,...Object.fromEntries(WHY.filter(k=>c.client?.[k]!==undefined).map(k=>[k,c.client[k]]))}
  v.shown=0;v.gap=0
  return line
}
export function notes(pilots,bodies,now){
  let before=now()
  setInterval(()=>{const t=now();for(const c of pilots)if(c.visit)write(note(c,t,bodies,Math.min(t-before,t-c.visit.begun)));before=t},EVERY).unref()
  /** code: 1001 the page was closed or loaded again, 1006 the connection broke, 1000 the page or the gateway ended it. */
  return function end(c,code){
    const t=now();if(!c.visit)return
    write({...note(c,t,bodies,Math.min(t-before,t-c.visit.begun)),ends:code===1001?'closed or loaded again':code===1006?'connection lost':c.departing?'left':'ended by us, '+code})
    if(c.socket.player)ended.set(c.socket.player,t)
    c.visit=null
  }
}
