// helpers.mjs   machines that only help with pieces (PERI_HELPERS=1, off by default). They live in a list of their own: they own no strip, have no vote on the
// world's state, and are not counted by any layout or release check. keys/helpers.json is read again whenever it changes, without a restart:
//   {"base":29,"from":30,"to":128,"authorities":["keys/helpers-1.crt"],"members":{"30":"SHA-256 fingerprint of its certificate"}}
// An authority may only name its own numbers: old certificates 1..base, helper certificates from..to and only those listed. Taking a member out ends its connections.
import {readFileSync,statSync} from 'node:fs'
import {X509Certificate} from 'node:crypto'
export const on=process.env.PERI_HELPERS==='1'
export const helpers=new Map()
const FILE='keys/helpers.json',BASE=29,open=new Set(),servers=new Set()
let list=null,stamp=null,told=null
const pems=t=>(t.match(/-----BEGIN CERTIFICATE-----[\s\S]+?-----END CERTIFICATE-----/g)??[]).map(x=>new X509Certificate(x))
const signed=(c,authorities)=>authorities.some(a=>c.checkIssued(a)&&c.verify(a.publicKey))
function read(){
  let s;try{s=statSync(FILE)}catch{s=null}
  const now=s?s.mtimeMs+'.'+s.size+'.'+s.ino:''
  if(now===stamp)return
  let next
  try{
    if(!s)throw Error('not there')
    const {base,from,to,authorities,members}=JSON.parse(readFileSync(FILE,'utf8'))
    if(![base,from,to].every(Number.isInteger)||base<1||from<=base||to<from||to>500||!Array.isArray(authorities)||!members||typeof members!=='object')throw Error('fields')
    const texts=authorities.map(f=>readFileSync(f,'utf8')),certs=texts.flatMap(pems)
    if(certs.length!==authorities.length)throw Error('one certificate per file')
    next={base,from,to,texts,certs,members}
  }catch(e){      // a list that cannot be read changes nothing: the last good one stays, and it is tried again every second. To take everybody out, write a list with empty members
    if(told!==now){told=now;console.error('Helper list cannot be read,',list?'the last good one stays:':'no helper is let in:',e.message)}
    return
  }
  stamp=now;told=null;list=next
  for(const x of servers)x()
  for(const x of open)if(!list||list.members[x.id]!==x.cert.fingerprint256||!signed(x.cert,list.certs))x.sock.destroy()
  console.log('Helpers allowed',list?Object.keys(list.members).length:0)
}
/** TLS server that also trusts the helper authorities and follows changes of the list. Off: exactly tls.createServer. */
export function serve(tls,options,accept){
  if(!on)return tls.createServer(options,accept)
  read()
  const ca=()=>[options.ca,...(list?.texts??[])].filter(x=>String(x)),server=tls.createServer({...options,ca:ca()},accept)
  servers.add(()=>server.setSecureContext({key:options.key,cert:options.cert,ca:ca(),minVersion:options.minVersion}))
  server.oldAuthorities=pems(String(options.ca))
  return server
}
if(on)setInterval(read,1000).unref()
// one line a minute per number: a refused machine asks again about twice a second
const said=new Map()
function refused(what,id){
  const k=what+(id>=0&&id<=500?id:''),now=Date.now(),m=said.get(k)??{at:-1e9,more:0}
  if(now-m.at<6e4){m.more++;return}
  console.warn(what+' refused',id,...(m.more?['and',m.more,'more times']:[]));m.at=now;m.more=0;said.set(k,m)
}
/** Who is this? {id,helper} or null. `names` is the pattern this port has always asked for. */
export function known(sock,server,names){
  const cn=sock.getPeerCertificate().subject?.CN
  if(!sock.authorized||!names.test(cn))return null
  const id=+cn.slice(5)
  if(!on)return {id,helper:false}
  const cert=sock.getPeerX509Certificate()
  if(!cert)return null
  if(list&&signed(cert,list.certs)){
    if(id<list.from||id>list.to||list.members[id]!==cert.fingerprint256){refused('Helper',id);return null}
    const x={id,cert,sock};open.add(x);sock.once('close',()=>open.delete(x))
    return {id,helper:true}
  }
  if(!signed(cert,server?.oldAuthorities??[])||id>(list?.base??BASE)){refused('Machine',id);return null}
  return {id,helper:false}
}
export function* everyone(nodes){yield* nodes.values();yield* helpers.values()}
export const find=(nodes,id)=>nodes?.get(id)??helpers.get(id)
/** Both lists seen as one, for the sharing of pieces only. */
export const both=nodes=>({get:id=>find(nodes,id),values:()=>everyone(nodes),get size(){return nodes.size+helpers.size}})
