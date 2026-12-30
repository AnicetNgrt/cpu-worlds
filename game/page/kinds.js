// "By planet and kind": a second way to the places, as a page of its own. Today's list stays as it is. Grouped by planet, landscape, culture or function.
// A group's heading narrows the list to that group; what was chosen stands above the list and can be taken back.
// The list comes from the server and holds only what the running version draws. Runs after sites.js.
// Whatever fails in here: this page closes, its button goes, and today's list is shown.
{const today=window.periSites;window.periSites=game=>{const refresh=today?.(game);try{window.periKinds(game)}catch(e){console.warn('Grouped menu off:',e?.message)};return refresh}}
window.periKinds=({$,text,control,toast,releaseAll,icon,setPanel,setDestination,bodies})=>{
  const safe=f=>(...a)=>{try{const r=f(...a);return r?.catch?r.catch(fail):r}catch(e){fail(e)}}
  function fail(e){console.warn('Grouped menu off:',e?.message);clearTimeout(timer);const was=!page.hidden;open.hidden=page.hidden=true;list=[];if(was)setPanel('destinations')}
  const PAGE='newPlacesPage',names=['Pelagos','Aurelia','Cinder','Vesper','Glacia'],NONE='Not recorded',MANY=6
  const fields=[['planet','Planet','All planets'],['landscape','Landscape','All landscapes'],['culture','Culture','All cultures'],['function','Function','All functions']]
  const make=(tag,cls,label)=>{const n=document.createElement(tag);if(cls)n.className=cls;if(label!=null)text(n,label);if(tag==='button')n.type='button';return n}
  const upper=v=>v?v[0].toUpperCase()+v.slice(1):NONE
  const value=(s,f)=>f==='planet'?names[s.body]:upper(s[f])
  const dark=s=>s.night==null?'':s.night>0?'night, sun in '+(s.night<60?'1 min':Math.round(s.night/60)+' min'):'night'
  const order=(a,b)=>a.body-b.body||(a.name<b.name?-1:a.name>b.name?1:0)
  let list=[],by='planet',timer=0,line=[]                 // line: what the arrow keys walk through, top to bottom
  const chosen=new Map(),badges=new Map(),tabs={}

  const open=make('button','row');open.id='newPlacesOpen';open.hidden=true
  open.innerHTML='<span>By planet and kind<small></small></span>'+icon('arrow')
  ;($('newPlaces')??$('targets')).before(open)
  const page=make('section');page.id=PAGE;page.hidden=true;page.setAttribute('aria-label','Places by planet and kind')
  const back=make('button','npBack','\u2190'),bar=make('div','npTabs'),only=make('select','npOnly'),box=make('div','npList')
  bar.setAttribute('role','group');bar.setAttribute('aria-label','Group by');only.setAttribute('aria-label','Show only')
  for(const [f,label] of fields){const b=tabs[f]=make('button','',label);b.onclick=safe(()=>{chosen.delete(f);by=f;show()});bar.append(b)}
  // The way back stands in the title's own row and is only shown with this page (places.css): no height lost on a phone
  back.title='Back';back.setAttribute('aria-label','Back');$('title').before(back)
  page.append(bar,only,box);$('panel').append(page)

  function groups(rows,f){
    const n=new Map();for(const s of rows){const v=value(s,f);n.has(v)?n.get(v).push(s):n.set(v,[s])}
    return [...n].sort(([a,p],[b,q])=>f==='planet'?p[0].body-q[0].body:(a===NONE)-(b===NONE)||q.length-p.length||(a<b?-1:1))
  }
  function narrow(f,v){
    // The next level is the first question that still divides what is left
    chosen.set(f,v);const rest=list.filter(s=>[...chosen].every(([g,w])=>value(s,g)===w))
    by=(fields.find(([g])=>!chosen.has(g)&&groups(rest,g).length>1)||fields.find(([g])=>!chosen.has(g))||[f])[0];show()
  }
  function show(){
    const rows=list.filter(s=>[...chosen].every(([f,v])=>value(s,f)===v)).sort(order),sets=groups(rows,by),out=[]
    for(const [f] of fields)tabs[f].setAttribute('aria-pressed',String(f===by))
    const all=fields.find(([f])=>f===by)[2]
    only.replaceChildren(...[['',all],...(chosen.has(by)?[]:sets).map(([v,r])=>[v,v+' ('+r.length+')'])].map(([v,label])=>{const o=make('option','',label);o.value=v;return o}))
    only.value='';only.hidden=sets.length<2;badges.clear();line=[]
    if(chosen.size){
      const p=make('div','npChosen')
      for(const [f,v] of chosen){
        const b=make('button','',v+' ×');b.setAttribute('aria-label',v+'. '+fields.find(([g])=>g===f)[2]+' again')
        b.onclick=safe(()=>{chosen.delete(f);by=f;show();line[0]?.focus({preventScroll:true})});p.append(b);line.push(b)
      }
      out.push(p)
    }
    const ship=rows.length>0&&rows.every(s=>s.ship)
    if(ship)out.push(make('p','npNote','You see these places from the ship. Walking comes later.'))
    // More than MANY places: one level at a time, only the headings. A tap opens one of them.
    const level=sets.length>1&&rows.length>MANY
    for(const [v,r] of sets){
      const several=sets.length>1,h=make(several?'button':'div',level?'npHead npLevel':'npHead')
      h.append(make('span','',v),make('i','',String(r.length)))
      if(several){h.setAttribute('aria-label','Only '+v+', '+r.length+(r.length>1?' places':' place'));h.onclick=safe(()=>{narrow(by,v);box.scrollTop=0;line[0]?.focus({preventScroll:true})});line.push(h)}
      out.push(h);if(!level)for(const s of r){const b=entry(s,ship);out.push(b);line.push(b)}
    }
    box.className='npList'+(rows.length<=6?' npRoomy':'')
    box.replaceChildren(...out)
  }
  function entry(s,ship){
    const b=make('button','npEntry');b.dataset.site=s.id;b.title=s.text||s.note||s.name
    const badge=make('em','',dark(s));badges.set(s.id,badge)
    // Held sideways there are no headings: then the first word, the group, is shown as well
    const facts=make('small');facts.append(make('span','npGroup',value(s,by)+' · '),make('span','',[...fields.filter(([f])=>f!==by&&value(s,f)!==NONE).map(([f])=>value(s,f)),s.people>0?s.people.toLocaleString('en')+' people':''].filter(Boolean).join(' · ')))
    b.append(make('b','',s.name),badge,facts)
    if(s.text)b.append(make('span','npText',s.text))
    if(s.ship&&!ship)b.append(make('small','npShip','View from the ship, walking comes later'))
    b.onclick=safe(()=>{
      if(!bodies()?.[s.body])return
      releaseAll();setDestination(s.body)
      control('travel',performance.now(),{site:s.id})
      setPanel();toast([names[s.body],s.name,dark(s)].filter(Boolean).join(' · '))
    })
    return b
  }
  only.onchange=safe(()=>{if(only.value)narrow(by,only.value);box.scrollTop=0})

  // Arrow keys fly the ship everywhere else. Here they walk through the page; W A S D and all other keys keep their meaning.
  // A click on a heading or the panel background can leave focus on the document.
  // Reserve arrows while this page is visible, keeping other panels independent.
  document.addEventListener('keydown',safe(e=>{
    if(page.hidden||e.defaultPrevented||!(e.target===document.body||$('panel').contains(e.target)))return
    if(e.altKey||e.ctrlKey||e.metaKey||!/^(Arrow(Up|Down|Left|Right)|Home|End)$/.test(e.code))return
    e.stopPropagation();if(e.target===only)return
    e.preventDefault()
    const tab=fields.findIndex(([f])=>tabs[f]===e.target),at=line.indexOf(e.target),go=n=>n?.focus()
    const ahead=e.code==='ArrowDown'||e.code==='ArrowRight'
    if(tab>=0&&/Left|Right/.test(e.code)){const n=tabs[fields[(tab+(ahead?1:3))%4][0]];n.onclick();go(n)}
    else if(e.code==='Home')go(line[0])
    else if(e.code==='End')go(line.at(-1))
    else if(tab>=0||at<0)go(ahead?line[0]:tab>=0?back:tabs[by])
    else go(at+(ahead?1:-1)<0?tabs[by]:line[at+(ahead?1:-1)])
  }))
  const load=()=>fetch('/kinds.json',{cache:'no-store'}).then(r=>r.ok?r.json():null).then(l=>Array.isArray(l)?l:null).catch(()=>null)
  const label=()=>{open.hidden=!list.length;text(open.querySelector('small'),list.length+(list.length===1?' place':' places')+' by planet, landscape, culture and function')}
  // While the page is open the night marks change in place and the buttons stay where the finger is. Only another list, after a new version, is drawn anew.
  const again=safe(async()=>{
    clearTimeout(timer);if(page.hidden)return
    const l=await load()
    if(l&&l.map(s=>s.id).join()!==list.map(s=>s.id).join()){list=l;chosen.clear();by='planet';label();if(!page.hidden)list.length?show():setPanel('destinations')}
    else for(const s of l||[]){const old=list.find(q=>q.id===s.id);if(!old)continue;old.night=s.night;if(badges.has(s.id))text(badges.get(s.id),dark(old))}
    clearTimeout(timer);if(!page.hidden)timer=setTimeout(again,20000)
  })
  open.onclick=safe(()=>{chosen.clear();by='planet';show();setPanel(PAGE);text($('title'),'Places');box.scrollTop=0;tabs[by].focus({preventScroll:true});again()})
  back.onclick=safe(()=>{                                 // one level up; from the top level to today's list
    const last=[...chosen.keys()].at(-1)
    if(last){chosen.delete(last);by=last;show();box.scrollTop=0;return}
    clearTimeout(timer);setPanel('destinations');open.focus({preventScroll:true})
  })
  load().then(l=>{if(l){list=l;label()}}).catch(fail)
}
