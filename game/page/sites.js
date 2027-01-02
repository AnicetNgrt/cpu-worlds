// One searchable index for installed sites, orbits and live gateway actions.
// Buttons retain their site IDs even while filtered (also used by test pilots).
window.periSites=({$,icon,control,releaseAll,setPanel,setDestination,toast,near})=>{
  const search=$('findPlace'),results=$('results'),worlds=$('worlds'),kinds=$('kinds')
  const filterWorld=$('filterWorld'),filterKind=$('filterKind')
  const plain=s=>s.normalize('NFD').replace(/[\u0300-\u036f]/g,'').toLowerCase().replace(/[-_]/g,' ')
  const symbols={Flight:'nav',Nature:'tree',Places:'skyline',Space:'ship'}
  const shortcuts={shore:'U',forest:'V'},mapped=new Map()
  let rows=[],bodies=[],sites=[],actions=[],world=null,kind='',request=0,active=-1,shown=[],failure=false
  function button(label,run){
    const b=document.createElement('button')
    b.type='button';b.textContent=label;b.onclick=run
    return b
  }
  function entry(name,body,type,run,shortcut='',extra=''){
    const b=button('',()=>run(b))
    const label=document.createElement('span'),planet=document.createElement('small')
    b.innerHTML=icon(symbols[type]);label.textContent=name;planet.textContent=body
    b.append(label,planet)
    if(shortcut){const key=document.createElement('kbd');key.textContent=shortcut;b.append(key)}
    return {name,body,type,b,shortcut,key:plain([name,body,type,extra].join(' '))}
  }
  function filters(root,picker,values,choose){
    function apply(id){search.value='';choose(id);show()}
    picker.replaceChildren(...values.map(([id,label])=>new Option(id?label:root===worlds?'All worlds':'All types',id??'')))
    picker.onchange=()=>apply(values[picker.selectedIndex][0])
    root.replaceChildren(...values.map(([id,label])=>{
      const b=button(label,()=>apply(id))
      b.dataset.value=id??''
      return b
    }))
  }
  function rebuild(){
    const names=bodies.filter(b=>!b.reference)
    filters(worlds,filterWorld,[[null,'System'],...names.map(b=>[b.name,b.name])],w=>world=w)
    filters(kinds,filterKind,[['','All'],...Object.keys(symbols).map(k=>[k,k])],k=>kind=k)
    mapped.clear()
    const places=sites.flatMap(s=>{
      const body=bodies.find(b=>b.id===s.body&&!b.reference)
      if(!body)return []
      const type=s.category||(/^Nature\b/.test(s.note)?'Nature':/^(Sky|On board|Orbit|Planet rings)\b/.test(s.note)?'Space':'Places')
      const shortcut=shortcuts[s.shortcut]
      const row=entry(s.name,body.name,type,()=>{
        releaseAll();setDestination(s.body);control('travel',performance.now(),{site:s.id})
        setPanel();toast(body.name+' · '+s.name)
      },shortcut,[s.id,s.tags?.join(' ')].join(' '))
      if(shortcut)mapped.set(shortcut,row.b)
      row.b.dataset.site=s.id
      return [row]
    })
    rows=[...places,...actions.filter(r=>!mapped.has(r.shortcut))]
    results.replaceChildren(...rows.map(r=>r.b))
    show()
  }
  function select(index){
    shown[active]?.b.removeAttribute('data-current')
    active=index
    const row=shown[index]
    if(row){
      row.b.dataset.current=''
      row.b.scrollIntoView({block:'nearest'})
      search.setAttribute('aria-activedescendant',row.b.id)
    }else search.removeAttribute('aria-activedescendant')
  }
  function show(){
    const query=plain(search.value.trim()),words=query?query.split(/\s+/):[]
    $('clearSearch').hidden=!query
    for(const [root,picker,value] of [[worlds,filterWorld,world],[kinds,filterKind,kind]]){
      picker.value=query?'':value??''
      for(const b of root.children)b.setAttribute('aria-pressed',String(b.dataset.value===picker.value))
    }
    for(const [i,r] of rows.entries()){
      r.b.id='destination-'+i
      r.b.hidden=query?!words.every(w=>r.key.includes(w)):!!(world&&r.body!==world||kind&&r.type!==kind)
      r.b.removeAttribute('data-current')
    }
    function rank(row){
      if(query)return plain(row.name)===query?0:plain(row.name).startsWith(query)?1:2
      // Show local maneuvers first on one world. Keep repeated Land
      // and Orbit rows below the named places in the system list.
      return Number((row.type==='Flight')!==!!world)
    }
    shown=rows.filter(r=>!r.b.hidden).sort((a,b)=>rank(a)-rank(b)||a.name.localeCompare(b.name)||a.body.localeCompare(b.body))
    results.append(...shown.map(r=>r.b))
    $('resultCount').textContent=shown.length+' route'+(shown.length===1?'':'s')
    $('noPlaces').hidden=!!shown.length&&!failure
    $('noPlaces').textContent=failure?'Place list unavailable. Reopen to retry.':'No matches. Try another world or name.'
    results.scrollTop=0;select(-1)
    if(query&&shown.length)select(0)
  }
  function clear(){search.value='';show();search.focus()}
  $('clearSearch').onclick=clear
  search.oninput=show
  search.addEventListener('keydown',e=>{
    if(e.key==='Escape'&&!search.value)return
    if(!search.value&&/^Digit[1-9]$/.test(e.code)){e.preventDefault();return}
    if(e.key==='F7'||e.key==='F8')return
    e.stopPropagation()
    if(e.isComposing)return
    if(e.key==='Escape'){e.preventDefault();clear()}
    if(e.key==='Enter'){e.preventDefault();shown[Math.max(active,0)]?.b.click()}
    if(e.key==='ArrowDown'||e.key==='ArrowUp'){
      e.preventDefault()
      if(shown.length)select(active<0?(e.key==='ArrowDown'?0:shown.length-1):(active+(e.key==='ArrowDown'?1:-1)+shown.length)%shown.length)
    }
  })
  results.addEventListener('keydown',e=>{
    if(!['ArrowDown','ArrowUp'].includes(e.key))return
    e.preventDefault();e.stopPropagation()
    const i=shown.findIndex(r=>r.b===e.target)
    shown[(i+(e.key==='ArrowDown'?1:-1)+shown.length)%shown.length]?.b.focus()
  })
  async function load(){
    const id=++request
    try{
      const answer=await fetch('/sites.json',{cache:'no-store'})
      if(!answer.ok)throw Error()
      const list=await answer.json()
      if(!Array.isArray(list))throw Error()
      if(id!==request)return
      sites=list;failure=false
    }catch{if(id!==request)return;failure=true;sites=[]}
    rebuild()
  }
  load()
  return {
    load,
    shortcut(key){
      const b=mapped.get(key)
      if(b)b.click()
      return !!b
    },
    update(next,rows){
      bodies=next
      actions=rows.map(({name,world,type,run,key,extra,cable})=>{
        const row=entry(name,world,type,run,key,extra)
        if(cable)row.b.dataset.cable=cable
        return row
      })
      rebuild()
    },
    open(){
      search.value='';kind=''
      world=bodies.find(b=>b.id===near()&&!b.reference)?.name??null
      show()
      if(failure)load()
      if(!matchMedia('(pointer:coarse)').matches)search.focus({preventScroll:true})
    }
  }
}
