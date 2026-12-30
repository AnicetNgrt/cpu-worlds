// Optional startup check for signed civil charts. A deck can already
// carry a restored pilot before the first client requests a camera.
import {setTimeout as delay} from 'node:timers/promises'

export async function settleCharts(){
  const requested=name=>(process.env[name]||'').split(':').filter(Boolean)
  const land=requested('PERI_CIV_LAND'),paving=requested('PERI_CIV_PAVING'),near=requested('PERI_CIV_NEAR')
  let prime=null
  const readers=[]
  if(land.length||paving.length){
    const c=await import('./civ-land.mjs')
    if(land.length)readers.push(['land',land,c.civLandState])
    if(process.env.PERI_CIV_PIN==='2')prime=c.thresholds?.places
    if(paving.length)readers.push(['paving',paving,c.civPavingState])
  }
  if(near.length){
    const c=await import('./civ-course.mjs')
    readers.push(['solid',near,c.civCities])
    for(const entry of c.civCities())if(!entry.bytes)c.civAt(entry.body,entry.origin)
  }
  const until=performance.now()+8000
  for(;;){
    let pending=''
    for(const [kind,files,state] of readers){
      const rows=state()
      if(rows.length!==files.length||rows.some((q,i)=>q.file!==files[i]))
        throw Error('A declared '+kind+' collision chart was rejected')
      if(rows.some(q=>!(q.bytes>0)))pending=kind
    }
    if(!pending)break
    if(performance.now()>=until)throw Error('Waiting for '+pending+' collision charts timed out')
    await delay(8)
  }
  // A first native bank query also initializes the fixed geological maps.
  // Read only stationary survey bearings, before releasing the portal.
  if(prime?.some(p=>p.id===0)){
    const {groundSupply}=await import('./cover.mjs')
    if(groundSupply)for(const p of prime)if(p.id===0)groundSupply(...p.way)
  }
}
