// "New places" in the Destinations panel. The list comes from the server and holds only what is switched on there.
window.periSites=({$,text,control,toast,releaseAll,icon,setPanel,setDestination,bodies})=>{
  const box=document.createElement('div');box.hidden=true;box.id='newPlaces'
  $('targets').before(box)
  let generation=0,failed=false
  function load(retryOnly=false){
    if(retryOnly&&!failed)return
    failed=false
    const request=++generation
    box.hidden=true
    box.replaceChildren()
    fetch('/sites.json',{cache:'no-store'}).then(r=>{
      if(!r.ok)throw Error('Missing destinations')
      return r.json()
    }).then(list=>{
      if(request!==generation)return
      if(!Array.isArray(list)||!list.length)return
      const names=['Pelagos','Aurelia','Cinder','Vesper','Glacia']
      const h=document.createElement('div');h.className='cap';text(h,'New places');box.append(h)
      for(const s of [...list].sort((a,b)=>a.body-b.body)){
        const b=document.createElement('button');b.type='button';b.className='tetherFlight';b.dataset.site=s.id;b.title=s.text||s.note
        b.innerHTML='<i></i><b></b><small></small>'+icon('arrow')
        text(b.querySelector('b'),s.name);text(b.querySelector('small'),names[s.body]+' · '+s.note+(s.ship?' · view from the ship, walking comes later':''))
        b.onclick=()=>{
          if(request!==generation||!bodies()?.[s.body])return
          releaseAll();setDestination(s.body)
          control('travel',performance.now(),{site:s.id})
          setPanel();toast(names[s.body]+' · '+s.name)
        }
        box.append(b)
      }
      box.hidden=false
    }).catch(()=>{if(request===generation)failed=true})
  }
  load()
  return load
}
