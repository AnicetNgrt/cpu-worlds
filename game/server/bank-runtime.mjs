// Installed inside the world owner's existing gateway process.
// Initialization is independent of the networking and warm-up of workers.
import {constants,openSync,readFileSync,closeSync,fstatSync,realpathSync,lstatSync} from 'node:fs'
import {join,resolve} from 'node:path'
import {createPublicKey} from 'node:crypto'
import {performance} from 'node:perf_hooks'
import {Journal} from './bank-journal.mjs'
import {GatewayHandoff} from './bank-gateway-handoff.mjs'
import {ReleaseOperator,endpoint} from './bank-operator.mjs'
import {keepStandby} from './bank-render-routing.mjs'

const check=(value,why)=>{if(!value)throw Error(why)}

function file(path) {
  const fd=openSync(path,constants.O_RDONLY|constants.O_NOFOLLOW)
  try {
    const st=fstatSync(fd)
    check(st.isFile()&&st.size>0&&st.size<=65536&&st.nlink===1&&
      st.uid===process.getuid()&&!(st.mode&0o022),'unsafe deployment record')
    return readFileSync(fd)
  } finally {closeSync(fd)}
}

export function startGateway({directory,primary,standby,reference=1,statesFor,drawsSame,drawnBus,at,
    reserve=keepStandby,activate,report=message=>console.warn('renderer switch:',message)}) {
  check(directory,'PERI_BANK_DIRECTORY is required for this gateway')
  const root=resolve(directory)
  const st=lstatSync(root)
  check(st.isDirectory()&&realpathSync(root)===root&&st.uid===process.getuid()&&
    !(st.mode&0o077),'unsafe deployment directory')
  const {audience,standbyIds,primaryIds=[]}=JSON.parse(file(join(root,'roster.json')))
  check(Array.isArray(standbyIds)&&standbyIds.length>0&&standbyIds.length<=256&&
    standbyIds.every(id=>Number.isSafeInteger(id)&&id>0&&id<=500&&id!==reference)&&
    new Set(standbyIds).size===standbyIds.length,'invalid reserved roster')
  check(Array.isArray(primaryIds) && primaryIds.length<=256 &&
    primaryIds.every(id=>Number.isSafeInteger(id)&&id>0&&id<=500&&id!==reference&&!standbyIds.includes(id)) &&
    new Set(primaryIds).size===primaryIds.length,'invalid primary roster')
  // Quarantine the complete list before a single helper can connect.
  reserve(standbyIds)
  const restrict=ids=>{
    check(ids.every(id=>standbyIds.includes(id)),'unreserved bank identity')
    reserve(ids)
  }
  const pub=file(join(root,'operator.pub'))
  check(pub.toString('utf8').startsWith('-----BEGIN PUBLIC KEY-----'),'public verification key required')
  const publicKey=createPublicKey(pub)
  const journal=new Journal(root)
  const api=new GatewayHandoff({primary,standby,reference,statesFor,drawsSame,drawnBus,at,
    journal,reserve:restrict,activate,isStandby:id=>standbyIds.includes(id)||!(primary.has(id)||primaryIds.includes(id))})
  api.recover()
  // Only a local status request builds the diagnostic inventory. Keep
  // socket addresses, field contents and player identifiers out of it.
  function role(ids,nodes) {
    const report={expected:ids.length,connected:0,waiting:[],syncing:[],
      solving:[],unconfirmed:[],ready:0,programs:{},cores:{}}
    for(const id of ids){
      const n=nodes.get(id)
      if(!n||n.sock?.destroyed!==false){report.waiting.push(id);continue}
      report.connected++
      const print=/^[0-9a-f]{32}$/.test(n.realPrint)?n.realPrint:'unknown'
      ;(report.programs[print]??=[]).push(id)
      report.cores[id]=n.cores
      if(n.syncing)report.syncing.push(id)
      if(n.solving)report.solving.push(id)
      if(!n.fieldProof?.ready||n.fieldProof?.queue?.length)report.unconfirmed.push(id)
      else if(!n.solving&&!n.syncing&&print!=='unknown')report.ready++
    }
    return report
  }
  const observe=()=>({reference:role([reference],primary),primary:role(primaryIds,primary),
    standby:role(standbyIds,standby),errors,fault})
  const owner=new ReleaseOperator({handoff:api,publicKey,audience,observe})
  const ready=endpoint(root,owner)
  let fault='',next=0,errors=0,version=''
  function fail(e){
    errors++
    const message=String(e?.code||e?.message||'handoff failed').slice(0,128)
    if(message!==fault)report(message)
    fault=message
  }
  ready.then(s=>s.on('error',fail),fail)
  return Object.freeze({
    ready,
    status:()=>({...api.status(),errors,fault}),
    // Invoked at the gateway's existing admission boundary. No timer
    // loop, network round trip, worker start or per-pixel work.
    step(now=performance.now()) {
      const ref=primary.get(reference)
      const current=(ref?.activeFields?.join(',')??'')+'/'+(ref?.bus?.join(',')??'')
      if(now<next&&version===current)return
      version=current
      next=now+100
      try{api.sample();fault=''}catch(e){fail(e)}
    }
  })
}
