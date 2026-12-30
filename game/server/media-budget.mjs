// Additional credit ceiling for a congested regional viewer. A decoded
// picture is timed from its last shard, so a long render or a late shard
// zero does not inflate the delivery sample. The history belongs to this
// generation only. Dispatched jobs and their AVC chains remain untouched.
export function receiveBudget(cfg,time,p,first,bytes,ack,dt,count){
  if(!cfg.feedback?.mediaBudget)return
  if(p.budget?.cfg!==cfg||p.acks<=1)
    p.budget={cfg,until:0,heavy:0,clean:0,history:[],byteCost:0,period:0}
  const b=p.budget
  // Only measure throughput while successive cameras overlap on the
  // wire. Include the bytes and picture count of cumulative receipts.
  if(p.acks>=2&&dt>0&&dt<1600&&bytes>2048&&first<=time-dt+10){
    b.history.push([bytes,dt,count])
    if(b.history.length>7)b.history.shift()
    let period=0,volume=0,cameras=0
    for(const [size,ms,n] of b.history){volume+=size;period+=ms;cameras+=n}
    b.byteCost=period/volume
    b.period=period/cameras
    b.sample=time
  }
  if(ack>110&&ack>p.base+45){
    b.clean=0
    if(++b.heavy>=2)b.until=time+1200
  }else{
    b.heavy=0
    if(++b.clean>=5)b.until=0
  }
}

export function cameraAllowance(c,cfg,time){
  const r=c.tiles,p=r?.pulse,b=p?.budget
  if(!cfg.feedback?.mediaBudget||!r?.live||r.ports||r.refresh||c.needIDR||c.resetLane||
      b?.cfg!==cfg||b.until<=time)return Infinity
  // Allow a third command to overlap receipt of the first two. When
  // those bytes alone are likely to take over two ordinary intervals
  // to drain, wait for a receipt or the existing emergency timeout.
  if(!b.byteCost||time-b.sample>1500)return 3
  let bytes=0,first=Infinity
  for(const f of p.records.values())if(f.at!=null){
    bytes+=f.bytes
    first=Math.min(first,f.first)
  }
  const elapsed=Math.max(0,time-Math.max(p.last,first))
  return bytes*b.byteCost-elapsed>Math.max(120,2*b.period)?2:3
}
