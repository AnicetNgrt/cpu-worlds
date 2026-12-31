import {fmt,follow,names,node,roles,RUNS} from './data.mjs'
import {draw} from './frontier.mjs'
import {comparisonPlayer,singlePlayer} from './session.mjs'

const el=k=>document.getElementById(k)
const list=JSON.parse(el('registry').content.textContent).scenarios
const registry=new Map(list.map(row=>[row.id,row]))
const language=el('languages'), table=el('results'), graph=el('chart')
const rowElements=new Map(), headers=new Map()
let live=null, last='', painted='', sortedBy='', descending=false, orderChanged=true, locked=false
const closed=()=>{
  if(!locked && location.hash.startsWith('#scene=')) history.replaceState(null,'',location.pathname+location.search)
}
const comparison=comparisonPlayer(closed), single=singlePlayer(closed)
// Every language that has a video of this scenario, the fastest first.
function films(id){
  const row=live?.rows.get(id)
  return roles.filter(r=>row?.get(r)?.video).map(r=>({language:r,url:'videos/'+row.get(r).video,fps:row.get(r).score?.fps,code:row.get(r).score?.code}))
}
function filmFromHash(){
  const id=/^#scene=play-([a-z0-9][a-z0-9_-]{0,127})$/.exec(location.hash)?.[1]
  // Speeds are only compared when they belong to the same version of the game.
  const found=id&&registry.has(id)?films(id):[], same=found.filter(f=>f.fps).map((f,_,all)=>all.filter(g=>g.code===f.code)).sort((a,b)=>b.length-a.length)[0]??[]
  const timed=same.sort((a,b)=>b.fps-a.fps)
  locked=true
  comparison.stop();single.stop()
  if(timed.length>1)comparison.open(registry.get(id),timed)
  else if(found.length)single.open(registry.get(id),timed[0]??found[0])
  locked=false
}
window.addEventListener('hashchange',filmFromHash)
function progress(done,total,caption){
  const bar=node('progress')
  bar.max=total
  bar.value=done
  bar.setAttribute('aria-label',caption)
  return bar
}
function line(scene, entry, film){
  const tr=entry.tr
  if (film===entry.film && tr.children.length) return
  const label=node('th')
  label.scope='row'
  if(film){
    const button=node('button','▶ '+scene.title)
    button.type='button'
    button.title=film
    button.setAttribute('aria-label',film+' · '+scene.title)
    button.onclick=()=>{
      history.replaceState(null,'',location.pathname+location.search+'#scene=play-'+scene.id)
      filmFromHash()
    }
    label.append(button)
  } else label.textContent=scene.title
  label.append(node('small',fmt(scene.seconds)+' s'+(scene.lighting?' · '+scene.lighting:'')))
  if(tr.children.length) tr.firstChild.replaceWith(label)
  else tr.append(label)
  entry.film=film
}
function cellText(td,c,enabled,role){
  const count=c?.completed??0
  td.replaceChildren()
  if(!enabled){
    td.dataset.result='pending'
    td.textContent='—'
    td.title=live?'Not started yet':'No numbers yet'
  } else if(c?.score){
    td.dataset.result='final'
    td.textContent=fmt(c.score.fps)
    td.title='Mean FPS · '+fmt(c.score.uncertainty_pct)+'% uncertainty'
  } else {
    td.dataset.result=count?'partial':'empty'
    td.textContent=count+' / '+RUNS
    td.title=count+' of ten runs done'
    if(count) td.append(progress(count,RUNS,td.title))
  }
  if(c?.wrong) td.title+=' · '+c.wrong+(c.wrong>1?' runs':' run')+' with wrong pictures'
  td.setAttribute('aria-label',names[role]+' '+td.textContent+' · '+td.title)
}
function order(){
  const query=el('lookup').value.trim().toLowerCase()
  let scenes=list
  if(sortedBy) {
    const value=s=>{
      const c=live?.rows.get(s.id)?.get(sortedBy)
      return c?.score ? 11+c.score.fps : c?.completed??0
    }
    scenes=[...list].sort((a,b)=>(descending?-1:1)*(sortedBy==='title'
      ? a.title.localeCompare(b.title) : value(a)-value(b)))
  }
  let visible=0
  for(const s of scenes){
    const tr=rowElements.get(s.id).tr
    const hide=!!query && !(s.title+' '+s.id+' '+(s.lighting||'')).toLowerCase().includes(query)
    if(orderChanged) table.append(tr)
    if(tr.hidden!==hide) tr.hidden=hide
    if(!hide) visible++
  }
  orderChanged=false
  el('visible').textContent=visible===list.length?visible:visible+' / '+list.length
  el('no-results').hidden=visible>0
}
for(const key of ['title',...roles]){
  const h=node('th'), button=node('button',key==='title'?'Scenario · FPS':names[key])
  h.scope='col'
  button.onclick=()=>{
    descending=sortedBy===key?!descending:key!=='title'
    sortedBy=key
    for(const t of headers.values()) t.removeAttribute('aria-sort')
    h.setAttribute('aria-sort',descending?'descending':'ascending')
    orderChanged=true
    order()
  }
  h.append(button)
  language.append(h)
  headers.set(key,h)
}
for(const scene of list) {
  const entry={tr:node('tr'),cells:[],keys:[]}
  line(scene,entry,undefined)
  entry.tr.id='row-'+scene.id
  for(const role of roles) {const td=node('td');entry.tr.append(td);entry.cells.push(td)}
  rowElements.set(scene.id,entry)
}
el('lookup').addEventListener('input',order)
function waiting(){
  if(!live)return 'Waiting for the first numbers'
  if(live.drawing.length)return 'No score yet. Running now: '+live.drawing[0]
  if(live.waiting)return 'No score yet. '+fmt(live.waiting)+(live.waiting===1?' run waits':' runs wait')+' for a VM'
  return 'No score yet. Nothing is running at the moment'
}
function redraw(){draw(graph,live?.points||[],waiting())}
function summary(connected){
  el('scope').replaceChildren('Game performance')
  if(!connected)el('scope').append(node('small',live?'Connection lost · These are the last numbers':'Connecting…'))
  if(live?.running!=null)el('scope').append(node('small',fmt(live.running)+(live.running===1?' game job running':' game jobs running')))
  if(live?.vms!=null)el('scope').append(node('small',fmt(live.vms)+' / 400 active VMs'))
  el('total').textContent=live?fmt(live.completed)+' / '+fmt(list.length*roles.length*RUNS)+' runs done':''
  el('matches').textContent=live?fmt(live.all)+' scenarios with all five':''
  el('pace').hidden=!live?.rate
  el('pace').textContent=live?.rate?fmt(Math.round(live.rate*60))+' runs/hour':''
  const stages=el('phases')
  stages.replaceChildren()
  for (const [name,s] of Object.entries(live?.stages??{})) {
    const span=node('span',name+' ')
    span.append(node('b',fmt(s.done)+' / '+fmt(s.total)),progress(s.done,s.total,name))
    if (s.running) span.append(node('small',fmt(s.running)+' running'))
    stages.append(span)
  }
  stages.hidden=!live
}
function refresh(state,connected){
  const stamp=JSON.stringify([connected,state&&{...state,rows:[...state.rows].map(([k,v])=>[k,[...v]]),started:[...state.started],behind:[...state.behind]}])
  if(last===stamp)return
  const first=!live
  last=stamp
  live=state
  summary(connected)
  const chartState=JSON.stringify([live?.points,waiting()])
  if(chartState!==painted){painted=chartState;redraw()}
  const enabled=roles.map(r=>!!live?.started.has(r))
  for (const [i,r] of roles.entries()) {
    const h=headers.get(r)
    h.toggleAttribute('data-pending',!enabled[i])
    h.toggleAttribute('data-behind',!!live?.behind.has(r))
    h.title=live?.behind.has(r)?'Mean FPS on the version before. The new one is not measured yet':enabled[i]?'Runs done out of ten, then mean FPS':live?'Not started yet':'No numbers yet'
  }
  for(const scene of list) {
    const entry=rowElements.get(scene.id), n=films(scene.id).length
    line(scene,entry,n>1?'Compare '+n+' of 5 languages':n?'Play the recording':undefined)
    for(const [i,r] of roles.entries()) {
      const c=live?.rows.get(scene.id)?.get(r)
      const mark=enabled[i]?JSON.stringify(c||{}):live?'pending':'offline'
      if(mark===entry.keys[i])continue
      entry.keys[i]=mark
      cellText(entry.cells[i],c,enabled[i],r)
      if(sortedBy===r) orderChanged=true
    }
  }
  order()
  if(first && live) filmFromHash()
}
new ResizeObserver(redraw).observe(graph)
refresh(null,false)
follow(list,refresh)
