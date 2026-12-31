export const roles = ['cpp', 'odin', 'blood', 'ftlc', 'rattle']
export const names = {cpp:'C++', odin:'Odin', blood:'Blood', ftlc:'FTLC', rattle:'Rattle'}
export const fmt = n => n.toLocaleString('en-US', {maximumFractionDigits:2})
export const seconds = t => String(Math.floor(t/60)) + ':' + String(Math.floor(t%60)).padStart(2,'0')
export const node = (tag, text) => {
  const x = document.createElement(tag)
  if (text !== undefined) x.textContent = text
  return x
}
export const RUNS = 10

// From the queue's data.json to what the page shows. rows: scenario -> language -> {completed, score, video}
export function project(data, list) {
  const rows = new Map(), started = new Set()
  let completed = 0
  for (const f of data.flights) {
    const row = new Map()
    for (const role of roles) {
      const [done, wanted] = f.runs?.[role] ?? [0, 0]
      if (wanted || f.fps[role] > 0) started.add(role)
      if (!wanted && !f.video?.[role] && !(f.fps[role] > 0)) continue
      const c = {completed: Math.min(done, RUNS), video: f.video?.[role], wrong: f.wrong?.[role] ?? 0}
      if (f.fps[role] > 0) c.score = {fps: f.fps[role], code: f.code?.[role], uncertainty_pct: f.unsure?.[role] ?? 0}
      row.set(role, c)
      completed += c.completed
    }
    rows.set(f.id, row)
  }
  const points = roles.filter(r => data.totals?.[r]?.[0] > 0 && data.totals[r][1] != null)
    .map(r => ({language: r, fps: data.totals[r][0], uncertainty_pct: data.totals[r][1], scenarios: data.shared}))
  const all = list.filter(s => roles.every(r => rows.get(s.id)?.get(r)?.score)).length
  const filmed = list.filter(s => rows.get(s.id)?.get('cpp')?.video).length
  const title = new Map(list.map(s => [s.id, s.title]))
  const drawing = (data.drawing ?? []).map(d => {
    const [id, role] = d.split(' in ')
    return (title.get(id) ?? id) + ' in ' + (names[role] ?? 'C++')  // a check of the next version is C++ too
  })
  return {rows, started, behind: new Set(data.behind), completed, points, all, drawing, vms: data.vms, running: data.running, rate: data.rate, waiting: Math.max(0, data.runs - data.done - (data.running ?? 0)), stages: {
    'Setup': {done: started.size, total: roles.length},
    'Game inputs': {done: data.known, total: list.length},
    'Reference': {done: filmed, total: list.length},
    'Timed runs': {done: completed, total: list.length * roles.length * RUNS, running: data.running},
  }}
}

// Asks every 2 seconds. When nobody answers, the last numbers stay and the page says so.
export function follow(list, receive) {
  let timer, busy = false, live = null
  async function poll() {
    if (busy || document.hidden) return
    busy = true
    clearTimeout(timer)
    try {
      const r = await fetch('data.json', {cache:'no-store', credentials:'same-origin', signal:AbortSignal.timeout(8000)})
      if (!r.ok) throw Error(r.status)
      receive(live = project(await r.json(), list), true)
    } catch { receive(live, false) }
    busy = false
    timer = setTimeout(poll, 2000)
  }
  document.addEventListener('visibilitychange', poll)
  window.addEventListener('pageshow', poll)
  window.addEventListener('online', poll)
  poll()
}
