// Everything on screen besides the picture. H hides all of it.
const PLANETS = ['Pelagos', 'Aurelia', 'Cinder', 'Vesper', 'Glacia'];
const css = `
.ui{position:fixed;inset:0;pointer-events:none;color:#fff;font:14px system-ui,sans-serif;text-shadow:0 0 3px #000}
.ui.hidden{display:none}
.ui button,.ui input{pointer-events:auto;font:inherit;color:inherit;background:#0008;border:0;border-radius:6px;padding:8px 12px;min-height:36px;touch-action:manipulation}
.ui button:hover,.ui button.on{background:#fff3}
.ui .line{position:absolute;left:max(12px,env(safe-area-inset-left));bottom:max(10px,env(safe-area-inset-bottom));font-variant-numeric:tabular-nums}
.ui .open{position:absolute;right:max(10px,env(safe-area-inset-right));top:max(10px,env(safe-area-inset-top))}
.ui .menu{position:absolute;right:max(10px,env(safe-area-inset-right));top:calc(max(10px,env(safe-area-inset-top)) + 44px);width:min(320px,86vw);max-height:78%;overflow:auto;pointer-events:auto;touch-action:pan-y;background:#000a;border-radius:8px;padding:8px;box-sizing:border-box}
.ui .menu[hidden]{display:none}
.ui .row{display:flex;flex-wrap:wrap;gap:6px;margin-bottom:8px;align-items:center}
.ui .places button{flex:1 1 100%;text-align:left}
.ui input{width:56px}`;
const make = (tag, set = {}, ...inside) => { const e = Object.assign(document.createElement(tag), set); e.append(...inside); return e; };
const metres = m => m < 1000 ? `${m.toFixed(m < 10 ? 1 : 0)} m` : m < 1e6 ? `${(m / 1000).toFixed(m < 1e4 ? 1 : 0)} km` : `${Math.round(m / 1000).toLocaleString('en')} km`;

export function screen(keep, status, send, element) {
  keep.ui ??= {hidden: false, heatmap: false, planet: 0, min: 1, max: 20, touched: false};
  const my = keep.ui, line = make('div', {className: 'line'}), places = make('div', {className: 'row places'}), planets = make('div', {className: 'row'});
  const heat = make('button', {textContent: 'Heatmap', onclick: () => heatmap()});
  const count = name => make('input', {type: 'number', min: 1, max: 24, value: my[name], ariaLabel: `${name} VMs`, onchange(e) {
    my[name] = Math.max(1, Math.min(24, +e.target.value || 1));
    if (my.min > my.max) my[name === 'min' ? 'max' : 'min'] = my[name];
    min.value = my.min;
    max.value = my.max;
    vms();
  }});
  const min = count('min'), max = count('max');
  const vms = () => { my.touched = true; send(`vms ${my.min} ${my.max}`); };
  const menu = make('div', {className: 'menu', hidden: true}, planets, places, make('div', {className: 'row'}, 'VMs', min, '–', max, heat));
  const open = make('button', {className: 'open', textContent: '☰', ariaLabel: 'Menu', onclick: () => { menu.hidden = !menu.hidden; if (!menu.hidden) document.exitPointerLock?.(); }});
  const root = make('div', {className: 'ui'}, make('style', {textContent: css}), line, open, menu);
  const heatmap = (on = !my.heatmap) => { my.heatmap = on; heat.classList.toggle('on', on); send(`heatmap ${+on}`); };
  const full = document.documentElement.requestFullscreen ? () => document.fullscreenElement ? document.exitFullscreen() : document.documentElement.requestFullscreen()
    : document.documentElement.webkitRequestFullscreen ? () => document.webkitFullscreenElement ? document.webkitExitFullscreen() : document.documentElement.webkitRequestFullscreen() : null;
  if (full) menu.lastChild.append(make('button', {textContent: '⛶', ariaLabel: 'Full screen', onclick: full}));

  let list = [];
  const show = planet => {
    my.planet = planet;
    planets.replaceChildren(...PLANETS.map((name, i) => make('button', {textContent: name, className: i === planet ? 'on' : '', onclick: () => show(i)})));
    const go = (name, command) => make('button', {textContent: name, onclick: () => { send(command); menu.hidden = true; element.focus(); }});
    places.replaceChildren(go('Space', `go ${planet} 2e7`), go('Clouds', `go ${planet} 8000`), go('Ground', `go ${planet} 2`), ...list.filter(p => p.planet === PLANETS[planet]).map(p => go(p.name, `place ${p.id}`)));
  };
  show(my.planet);
  fetch('places.json').then(r => r.json()).then(l => { list = l; show(my.planet); }).catch(() => {});

  root.classList.toggle('hidden', my.hidden);
  if (my.heatmap) heatmap(true);
  if (my.touched) vms();
  document.body.append(root);
  return {
    key(code) {
      if (code === 'KeyH') root.classList.toggle('hidden', my.hidden = !my.hidden);
      else if (code === 'KeyM') heatmap();
      else if (code === 'KeyF') full?.();
      else if (code === 'Tab') open.click();
      else return false;
      return true;
    },
    close() { menu.hidden = true; },
    update() {
      const now = performance.now();
      let fps = 0;
      for (let i = keep.shown.length - 1; i >= 0 && now - keep.shown[i].at < 1000; i--) fps++;
      line.textContent = `${PLANETS[status.planet] ?? ''}  ${metres(status.height ?? 0)}  ×${(status.zoom ?? 1).toFixed(status.zoom < 10 ? 1 : 0)}  ${fps} fps`;
    },
    stop() { root.remove(); },
  };
}
