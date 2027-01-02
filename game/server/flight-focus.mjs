// A frame is identified by its camera number, never by the next picture
// that happened to arrive. Browser and gateway clocks have different origins.
const clean=(o,keys)=>Object.fromEntries(keys.split(' ').filter(k=>o?.[k]!=null).map(k=>[k,o[k]]))
const closest=(a,moment)=>a.reduce((best,x)=>!best||Math.abs(x.unixMs-moment)<Math.abs(best.unixMs-moment)?x:best,null)
function utilization(a,b){
  const before=a?.ticks?.[0],after=b?.ticks?.[0]
  if(!before||!after||before.length<8||after.length<8||b.unixMs<=a.unixMs)return
  const d=after.slice(0,8).map((v,i)=>v-before[i])
  const total=d.reduce((s,n)=>s+n,0)
  if(total<=0||d.some(n=>n<0))return
  return {span:b.unixMs-a.unixMs,busy:100*(total-d[3]-d[4]-d[7])/total,steal:100*d[7]/total}
}
function vmDetail(id,packets,code,at,end){
  if(!Number.isInteger(id))return
  const rows=packets.flatMap(p=>p.rows.filter(m=>m.vm===id&&!m.unavailable).flatMap(m=>m.after?[m,m.after]:[m]))
    .filter(m=>Math.abs(m.unixMs-at)<10000).sort((a,b)=>a.unixMs-b.unixMs)
  const vm=closest(rows,at),machine={id}
  if(vm){
    const before=rows.findLast(m=>m.unixMs<=at),after=rows.find(m=>m.unixMs>at)
    Object.assign(machine,{cpu:vm.cpu?.['model name'],vcpus:vm.vcpus,offset:vm.unixMs-at,
      usage:utilization(before,after),load:vm.load?.[0],memoryKiB:vm.tasks?.worker?.VmRSS})
  }
  for(const p of code){
    const worker=p.rows.find(m=>m.vm===id&&m.role==='worker'&&!m.unavailable&&(m.since??p.since)<=end&&(m.until??p.until)>=at)
    if(!worker)continue
    const read=k=>worker.counters?.[k]?.[0]
    const first=worker.top?.find(([key])=>worker.symbols?.[key]&&!worker.symbols[key].includes('[unresolved]'))
    const cycles=read('cycles:u'),instructions=read('instructions:u'),cache=read('cache-references:u'),misses=read('cache-misses:u')
    machine.profile={samples:worker.samples,span:(worker.until??p.until)-(worker.since??p.since),
      ipc:cycles>0&&instructions!=null?instructions/cycles:undefined,miss:cache>0&&misses!=null?100*misses/cache:undefined,
      first:first&&worker.symbols[first[0]],hits:first?.[1]}
    break
  }
  return machine
}
export async function inspect(summary,focus,events){
  const views=new Map(),settings=new Map(),packets=[],code=[],gateway=[]
  for await(const row of events){
    const {frame,kind}=row
    if(kind==='settings')settings.set(row.value.id,row.value)
    else if(kind==='camera')views.set(frame,{camera:row})
    else if(kind==='page'&&['present','paint'].includes(row.sample.type)){
      const v=views.get(row.sample.frame)
      if(v)v[row.sample.type==='present'?'page':'paint']=row.sample
    }else if(['draw','send','ack','drop'].includes(kind)&&views.has(frame))views.get(frame)[kind]=row
    else if(kind==='machines')packets.push(row)
    else if(kind==='machineCode')code.push(row)
    else if(kind==='second')gateway.push(row)
  }
  const list=[...views.values()]
  const view=focus.frame?views.get(focus.frame):list.find(v=>v.camera.ms>=focus.at)??list.at(-1)
  if(!view)throw Error('No matching frame')
  const {camera,draw,send,page,drop,ack,paint}=view
  const {frame,ms,pose}=camera,vm=draw?.slowest?.[0]
  const second=gateway.find(v=>v.ms>=ms)
  const setting=settings.get(page?.settings)??settings.get(camera.settings)
  const prev=list.at(Math.max(0,list.indexOf(view)-1)).camera.frame
  const next=list[list.indexOf(view)+1]?.camera.frame
  return {frame,at:ms,release:summary.release,prev:prev!==frame?prev:undefined,next,
    state:camera.state,mode:pose.mode,place:pose.place,pos:pose.pos,forward:pose.forward,zoom:pose.zoom,
    w:pose.w,h:pose.h,waiting:camera.waiting,
    setting:clean(setting,'id name width samples edges ditherWidth palette vmLimits'),
    render:clean(draw,'renderMs cpuMs slowest areas'),workers:draw?.machines?.length,
    tileCpuMs:draw?.machines?.reduce((sum,m)=>sum+m[3],0),
    paint:clean(paint,'readMs copyMs readbackMs averageMs shadeMs putMs'),
    network:clean(send,'gatherMs encodeMs bytes codec buffered'),ack:ack?.age,
    browser:clean(page,'fps displayInterval inputAge decodeTime paintMs drawTime uiMs packetMs holdTime'),
    shown:!!page,sent:!!send,drop:drop?.reason,
    loop:second?.gateway?.loopDelayMs?.[2],link:second?.gateway?.vms?.find(x=>x.id===vm)?.link?.ms,
    machine:vmDetail(vm,packets,code,summary.started+ms,summary.started+(draw?.ms??ms))}
}
