import {fmt,names} from './data.mjs'

export function leaders(points) {
  return points.filter(x=>!points.some(y=>y.fps>=x.fps && y.uncertainty_pct<=x.uncertainty_pct &&
    (y.fps>x.fps || y.uncertainty_pct<x.uncertainty_pct))).sort((a,b)=>a.uncertainty_pct-b.uncertainty_pct)
}
export function draw(svg,points,category) {
  const hint = document.getElementById('reading')
  const empty = document.getElementById('no-points')
  hint.hidden = true
  empty.textContent = category
  empty.hidden = !!points.length
  svg.parentNode.dataset.empty = String(!points.length)
  const W=svg.clientWidth || 320,H=svg.clientHeight || 240
  svg.setAttribute('viewBox','0 0 '+W+' '+H)
  svg.replaceChildren()
  function put(parent,tag,attributes,text) {
    const g=document.createElementNS('http://www.w3.org/2000/svg',tag)
    for (const [k,v] of Object.entries(attributes)) g.setAttribute(k,v)
    if (text!==undefined) g.textContent=text
    parent.append(g)
    return g
  }
  if (!points.length) {svg.setAttribute('aria-label',category);return}
  const n=points[0].scenarios
  const label=points.length+' of 5 languages · '+fmt(n)+' shared '+(n===1?'scenario':'scenarios')
  const description=label+'. '+points.map(p=>names[p.language]).join(', ')+'. Higher FPS and lower uncertainty are better.'
  svg.setAttribute('aria-label',description)
  const cohort=put(svg,'text',{x:W-4,y:10,'text-anchor':'end',class:'cohort'},label)
  put(cohort,'title',{},description)
  const left=41, right=W-12, top=36, bottom=H-24
  const Y=Math.max(...points.map(p=>p.fps))*1.12
  const X=Math.max(...points.map(p=>p.uncertainty_pct))*1.12 || 1
  const x=p=>left+p.uncertainty_pct/X*(right-left)
  const y=p=>bottom-p.fps/Y*(bottom-top)
  const tick=v=>v ? String(+v.toPrecision(3)) : '0'
  for(let i=0;i<=4;i++) {
    const a=top+(bottom-top)*i/4,b=left+(right-left)*i/4
    put(svg,'line',{x1:left,x2:right,y1:a,y2:a,stroke:'#30363d'})
    put(svg,'text',{x:left-7,y:a+4,'text-anchor':'end'},tick(Y*(4-i)/4))
    put(svg,'text',{x:b,y:bottom+17,'text-anchor':i===4?'end':'middle'},tick(X*i/4))
  }
  const winners=leaders(points)
  put(svg,'polyline',{points:winners.map(p=>[x(p),y(p)].join(',')).join(' '),fill:'none',stroke:'#77e1d3','stroke-width':1.6})
  const occupied=[]
  for(const p of points) {
    const win=winners.includes(p), title=names[p.language]
    const note=title+' · '+fmt(p.fps)+' FPS · '+fmt(p.uncertainty_pct)+'% uncertainty'
    const g=put(svg,'g',{class:'mark'+(win?' lead':''),role:'img',tabindex:'0','aria-label':note})
    const px=x(p),py=y(p), w=title.length*8.3+4
    let best
    for(const dir of [1,-1]) for(let i=0;i<31;i++) {
      const cx=px+(dir===1 ? 11 : -11-w)
      const cy=py+(i%2?-1:1)*Math.ceil(i/2)*17
      if(cx<left-3 || cx+w>W-1 || cy<27 || cy>bottom-6) continue
      const collides=occupied.some(r=>cx<r.x+r.w+2 && r.x<cx+w+2 && Math.abs(r.y-cy)<16) ||
        points.some(q=>x(q)>cx-6 && x(q)<cx+w+6 && Math.abs(y(q)-cy)<12)
      if(!collides && (!best || i<best.i)) best={x:cx,y:cy,w,i}
    }
    const label=best || {x:left+7,y:top+occupied.length*16,w}
    occupied.push(label)
    if(Math.abs(label.y-py)>1) put(g,'line',{x1:px,y1:py,x2:label.x+(label.x<px?w:0),y2:label.y,stroke:'#777f89'})
    put(g,'circle',{cx:px,cy:py,r:4.7,fill:win?'#77e1d3':'#abb3bc'})
    put(g,'text',{x:label.x,y:label.y+4},title)
    put(g,'title',{},note)
    for (const type of ['mouseenter','focus','click']) g.addEventListener(type,()=>{hint.textContent=note;hint.hidden=false})
    for (const type of ['mouseleave','blur']) g.addEventListener(type,()=>{hint.hidden=true})
  }
}
