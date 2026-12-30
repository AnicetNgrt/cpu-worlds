// The places in the Destinations panel. The list comes from the server: what is switched on there, with a note of its landscape, culture and use.
// Five planets as tabs, opened at the one the pilot is at, and a search over all of them: every place is two or three clicks away.
window.periSites=({$,text,control,toast,releaseAll,setPanel,setDestination,bodies,near})=>{
  const names=['Pelagos','Aurelia','Cinder','Vesper','Glacia'],make=(tag,cls)=>{const n=document.createElement(tag);if(cls)n.className=cls;return n}
  const box=make('div'),find=make('input'),tabs=make('div','planets'),grid=make('div','places'),none=make('p')
  box.id='newPlaces';box.hidden=true
  find.type='search';find.placeholder='Find a place: harbour, ice, carver…';find.autocomplete='off';find.setAttribute('aria-label','Find a place');find.setAttribute('enterkeyhint','go')
  tabs.setAttribute('role','group');tabs.setAttribute('aria-label','Planet')
  text(none,'No place matches.');none.hidden=true
  box.append(find,tabs,grid,none);$('destinations').prepend(box)
  let list=[],planet=0,asked=0
  const plain=s=>s.normalize('NFD').replace(/[\u0300-\u036f]/g,'').toLowerCase()
  function fly(s){
    if(!bodies()?.[s.body])return
    releaseAll();find.value='';find.blur();setDestination(s.body)
    control('travel',performance.now(),{site:s.id})
    setPanel();toast(names[s.body]+' · '+s.name)
  }
  function show(){
    const words=plain(find.value).split(/\s+/).filter(Boolean)
    for(const b of tabs.children)b.setAttribute('aria-pressed',String(!words.length&&+b.dataset.body===planet))
    // A name that begins with the word stands before one that only mentions it.
    const later=s=>words.length&&!plain(s.name).startsWith(words[0])
    let any=false
    for(const s of [...list].sort((a,b)=>later(a)-later(b))){
      s.button.hidden=!(words.length?words.every(w=>s.key.includes(w)):s.body===planet);any||=!s.button.hidden
      text(s.button.lastChild,words.length?names[s.body]:s.note.replace(/^(Nature|Sky) · /,'').split(' · ')[0]);grid.append(s.button)
    }
    none.hidden=any
  }
  find.oninput=show
  // What is typed here must not steer the ship.
  find.addEventListener('keydown',e=>{
    if(e.code==='Escape'&&!find.value)return find.blur()
    e.stopPropagation()
    if(e.code==='Escape'){e.preventDefault();find.value='';show()}
    else if(e.code==='Enter'||e.code==='NumpadEnter')grid.querySelector('button:not([hidden])')?.click()
  })
  function load(){
    const request=++asked
    fetch('/sites.json',{cache:'no-store'}).then(r=>r.ok?r.json():Promise.reject()).then(l=>{
      if(request!==asked||!Array.isArray(l)||!l.length)return
      // Every place has its button all the time, scripts find it as #newPlaces button[data-site="ID"].
      list=l.sort((a,b)=>a.name.localeCompare(b.name)).map(s=>{
        const button=make('button');button.type='button';button.dataset.site=s.id;button.title=s.text||s.note
        button.append(s.name,make('small'));button.onclick=()=>fly(s)
        return {...s,button,key:plain([s.name,names[s.body],s.note].join(' '))}
      })
      grid.replaceChildren()
      tabs.replaceChildren(...names.flatMap((name,body)=>{
        const n=list.filter(s=>s.body===body).length;if(!n)return []
        const b=make('button'),count=make('small');b.type='button';b.dataset.body=body;text(count,String(n));b.append(name,count)
        b.onclick=()=>{planet=body;find.value='';show()}
        return b
      }))
      box.hidden=false;show()
    }).catch(()=>{})
  }
  load()
  // opened: the panel comes up. Else a new connection, perhaps to a new version with other places.
  return opened=>{
    if(!opened||!list.length)return load()
    const at=near();if(list.some(s=>s.body===at))planet=at
    show()
  }
}
