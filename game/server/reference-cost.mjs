// A resize can turn a predicted CPU saving into a full-camera IDR.
// The delivery rate alone cannot distinguish a slow CPU from a slow
// path. Charge that rate only after excess delay has actually appeared.
export function referenceCost(r,cfg,time){
  const p=r?.pulse,b=p?.budget
  if(cfg.feedback?.reference!==true||!cfg.feedback.mediaBudget||!r.live||r.banks||r.ports||
      b?.cfg!==cfg||p.acks<3||!(b.byteCost>0)||!(b.period>0)||
      !(time>=b.sample&&time-b.sample<=1500))return
  const pressure=b.until>time||p.lag>Math.max(24,.25*p.base)
  return {pressure,perByte:b.byteCost,keyDensity:.16,headroom:Math.min(120,Math.max(50,b.period))}
}
export function resizeCharge(r,cuts,cfg,time){
  const quote=referenceCost(r,cfg,time)
  if(!quote?.pressure)return
  let pixels=0,keys=0
  for(let i=0;i<cuts.length;i++){
    const a=r.cuts[i],b=cuts[i]
    if(r.parts[i].reset||a.x===b.x&&a.y===b.y&&a.w===b.w&&a.h===b.h)continue
    pixels+=(b.w+(b.left||0)+(b.right||0))*(b.h+(b.top||0)+(b.bottom||0))
    keys++
  }
  const bytes=pixels*quote.keyDensity
  const cost=bytes*quote.perByte
  if(cost>quote.headroom)return {keys,bytes:Math.round(bytes),ms:Math.round(cost)}
}
