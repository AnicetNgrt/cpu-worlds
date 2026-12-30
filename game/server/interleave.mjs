// Two independent camera pipelines. Each keeps its own reference pictures
// on a stable subset of the fleet. Only the transport and display are shared.
// Neither a slow encoder nor a late predecessor can hold the other pipeline.
export function makeBanks(c,r,list,cfg){
  const shared=cfg.regionWindow===true&&cfg.windowBatch===true&&r.count===12&&!cfg.cutBalance
  if(cfg.regionBanks!==2||!c.twoBanks||!cfg.elastic||!c.elastic||r.ports||r.resize||
     cfg.guardBands||cfg.regionDepth!==1||cfg.regionLead||cfg.regionMosaic||cfg.regionFlow||
     r.count>12||list.length<(shared?1:2)*r.count)return null
  const byId=new Map(list.map((n,k)=>[n.id,k%2]))
  const pipelines=[0,1].map(id=>{
    const machines=list.filter(n=>byId.get(n.id)===id)
    const parts=r.parts.map((s,k)=>({index:k,bank:id,node:machines[k%machines.length],waiting:0,reset:true,readyAt:s.readyAt}))
    return {id,parts,count:r.count}
  })
  return {pipelines,byId,next:0}
}
export function readyBank(banks){
  for(const id of [banks.next,1-banks.next]){
    const p=banks.pipelines[id]
    if(p.parts.every(s=>!s.waiting))return p
  }
  return null
}
export function acquire(r,pool,key){
  const b=r.banks,track=readyBank(b)
  if(!track||!pool.length)throw Error('Missing camera capacity')
  b.next=1-track.id
  track.cuts=r.cuts
  for(const p of track.parts)p.socket=r.parts[p.index].socket
  if(key)for(const bank of b.pipelines)for(const p of bank.parts)p.reset=true
  // Preserve membership when an unrelated worker vanishes. A whole
  // failed cohort can borrow live nodes after restarting its own GOP.
  for(const n of pool)if(!b.byId.has(n.id))b.byId.set(n.id,n.id%2)
  const mine=pool.filter(n=>b.byId.get(n.id)===track.id)
  return {track,allowed:mine.length?mine:pool}
}
// An older index-zero reply may arrive after the next camera was already
// displayed. It still has to be decoded. It cannot consume a new ACK credit.
export function noteSent(c,frame,time){
  if(frame>c.ack){
    c.outstanding.push({id:frame,time})
    if(frame<c.sent)c.outstanding.sort((a,b)=>a.id-b.id)
    if(c.outstanding.length>128)c.outstanding.shift()
  }
  c.sent=Math.max(c.sent,frame)
}
