// Flies and walks at every place with the game's own movement code (server/flight.mjs), without pictures, on a clock of its own.
//   node game/test/travel.mjs [place ...] [--trace] [--jobs N]      needs the gateway's data files (data.json), see README.md
// Per place: menu trip, ten walks and a jump, dive from 3000 km by hand to the ground, climb back out.
// Faults: under the ground, stuck for 2 s, a jump in speed or position. Prints one line per place, ends with 1 if there is a fault.
import {spawn as run} from 'node:child_process'
import {existsSync, readFileSync} from 'node:fs'
import {createInterface} from 'node:readline'
import {availableParallelism, freemem} from 'node:os'
import {fileURLToPath} from 'node:url'
const root = fileURLToPath(new URL('..', import.meta.url)).replace(/\/$/, ''), args = process.argv.slice(2)
const load = f => JSON.parse(readFileSync(root + '/' + f, 'utf8'))
const cities = load('config.json').cities, settings = load('settings/gateway.json')
const all = [...cities, ...settings.PERI_MENU_MORE.split(',')], trace = args.includes('--trace')

if (args[0] !== '--one') {
  const env = {...process.env, PERI_SITES: cities.join(','), PERI_CURVE_INLINE: '1'}, missing = new Set
  for (const [k, v] of Object.entries(settings)) {
    env[k] = String(v).replaceAll('{game}', root)
    for (const f of env[k].split(':')) if (f.startsWith(root + '/maps') && !existsSync(f.split('@')[0])) missing.add(k)
  }
  if (missing.size) { console.error('Data files are missing for ' + [...missing].join(', ')); process.exit(2) }
  const jobs = args.includes('--jobs') ? +args[args.indexOf('--jobs') + 1] : Math.max(1, Math.min(availableParallelism(), Math.floor(freemem() / 4.4e9)))
  const names = args.filter(a => all.includes(a)), queue = names.length ? names : [...all], began = Date.now(), rows = []
  await Promise.all(Array.from({length: Math.min(jobs, queue.length)}, () => new Promise(done => { // each process loads the world once, about 10 s
    let id, limit, err = '', p
    const finish = r => {
      clearTimeout(limit); rows.push(r)
      console.log((r.faults.length ? 'FAULT ' : 'ok    ') + r.id.padEnd(17) + (r.numbers ?? '') + r.faults.map(f => `\n        ${f.part}: ${f.what}${f.times > 1 ? ' x' + f.times : ''}  ${f.more}`).join(''))
    }
    const next = () => { id = queue.shift(); if (!id) return p.stdin.end(); limit = setTimeout(() => p.kill('SIGKILL'), 100e3); p.stdin.write(id + '\n') }
    const start = () => {
      p = run(process.execPath, [fileURLToPath(import.meta.url), '--one', ...trace ? ['--trace'] : []], {env})
      createInterface(p.stdout).on('line', l => { if (l.startsWith('RESULT ')) { finish(JSON.parse(l.slice(7))); next() } else console.log(l) })
      p.stderr.on('data', d => err = (err + d).slice(-3000))
      p.on('close', (code, signal) => {
        if (!id) return done()
        finish({id, faults: [{part: 'start', what: 'crash', more: err.trim().split('\n').slice(-6).join(' | ') + ' exit ' + (signal ?? code)}]})
        if (queue.length && rows.some(r => r.numbers)) start(); else { id = null; done() }
      })
      next()
    }
    start()
  })))
  const kinds = {}; for (const r of rows) for (const k of new Set(r.faults.map(f => f.what))) kinds[k] = (kinds[k] ?? 0) + 1
  console.log(`\n${rows.filter(r => !r.faults.length).length} of ${rows.length} places without a fault. Places with: ${Object.entries(kinds).map(([k, n]) => k + ' ' + n).join(', ') || 'none'}. ${((Date.now() - began) / 1000).toFixed(0)} s`)
  process.exit(rows.some(r => r.faults.length) ? 1 : 0)
}

console.log = (...a) => console.error(...a)
const F = await import('../server/flight.mjs'), {find} = await import('../server/sites.mjs')
const say = s => process.stdout.write(s + '\n'), rate = 120, dt = 1 / rate // the game's own step, STEP in server/main.mjs
let faults = [], numbers = []
const sub = (a, b) => a.map((v, i) => v - b[i]), len = a => Math.hypot(...a), dot = (a, b) => a.reduce((s, v, i) => s + v * b[i], 0)
const unit = a => { const l = len(a); return a.map(v => v / l) }, cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]
let time = 20000, part = '', p, held = [], last = null
const fault = (what, more) => { const f = faults.find(f => f.part === part && f.what === what); if (f) f.times++; else faults.push({part, what, more, times: 1}) }
const height = () => { const b = F.bodies[p.near]; return F.heightAt(p, sub(p.pos, b.pos).map(v => v * 1e6)) } // metres of eye above the drawn ground
const place = () => { const b = F.bodies[p.near]; return `t ${(time - 20000).toFixed(1)} s, height ${height().toFixed(2)} m, ${(p.speed * 1e6).toFixed(1)} m/s, mode ${p.mode}, body ${p.near}, at ${sub(p.pos, b.pos).map(v => (v * 1e6).toFixed(1)).join(' ')}` }
function step(keys, look = {}) {
  if (keys.join() !== held.join() || look.dx || look.dy) { F.control(p, {keys, dx: look.dx ?? 0, dy: look.dy ?? 0}); held = keys }
  const pos = p.pos, sector = p.sector, near = p.near
  time += dt; F.tick(p, dt, [], time)
  const h = height(), moved = sector === p.sector ? len(sub(p.pos, pos)) * 1e6 / dt : null
  if (h < 0.3 && F.bodies[p.near].descent === 'ground') fault('under the ground', place())
  // a jump: the speed of one step to the next changes by more than half its size and by more than an eye would forgive at that height
  if (last !== null && moved !== null && last.near === near) {
    const more = moved - last.v
    if (more > 6 + .5 * last.v && more > .15 * h) fault('jump', `${last.v.toFixed(1)} to ${moved.toFixed(1)} m/s in one step, ` + place())
  }
  last = moved === null ? null : {v: moved, near}
  return {h, v: moved}
}
const settle = (ms = 300) => new Promise(done => setTimeout(done, ms)) // the data of a town arrives from other threads: let it in
const hold = (seconds, keys, each) => { for (let i = 0; i < seconds * rate; i++) { const r = step(keys); if (each?.(r, i)) return i / rate } return null }
const turnTo = (heading, pitch = 0) => { p.dx = p.dy = 0; step([], {dx: heading, dy: pitch}) }
let logged = -1
const log = () => { if (trace && Math.floor(time * 2) !== logged) { logged = Math.floor(time * 2); say(part + ' ' + place()) } }

await settle(3000) // as in the gateway: doorsteps and walls are there and the trip planner is warm before the first player
for await (const id of createInterface(process.stdin)) {
  faults = []; numbers = []; held = []; last = null; time = 20000
  const site = find(id), body = F.bodies[site.body]
  p = F.spawn(1); F.tick(p, dt, [], time)
  hold(1, [])
  part = 'trip'
  let peak = 0, route = ''
  F.control(p, {site: id})
  let took = hold(40, [], r => {
    log(); peak = Math.max(peak, r.h)
    if (p.plan?.lift) route = 'the old route'
    if (peak > 1e5 && r.h < 3 && p.speed > .1) fault('through a planet', place())
    return !p.plan && !p.order
  })
  if (route) fault('stops on the way', route)
  if (took === null) fault('no arrival', place())
  else numbers.push(`trip ${took.toFixed(1)} s`)
  const {sector} = p
  await settle()
  const off = len(sub(p.pos, site.eye.map((v, i) => v + body.pos[i]))) * 1e6

  part = 'down'
  took = hold(12, ['KeyC'], (r, i) => { log(); return i > 30 && (r.h < 2.6 || r.v < .3) })
  if (took === null && !site.floats) fault('slow', 'not down after 12 s, ' + place())
  numbers.push(took === null ? 'down in more than 12 s' : `down in ${took.toFixed(1)} s`)

  part = 'walk'
  let far = 0, top = 0
  for (let k = 0; k < 10; k++) {
    const from = p.pos; hold(2.5, ['KeyW'], r => { log(); top = Math.max(top, r.v ?? 0) }); const d = len(sub(p.pos, from)) * 1e6; far += d
    if (d < .3) { // blocked ahead is fair, blocked all round is not
      let best = 0
      for (const keys of [['KeyS'], ['KeyA'], ['KeyD'], ['Space']]) { const at = p.pos; hold(2, keys); best = Math.max(best, len(sub(p.pos, at)) * 1e6) }
      if (best < .3) fault('stuck', place())
    }
    hold(.2, []); turnTo(2.4)
  }
  numbers.push(`walked ${far.toFixed(0)} m, at most ${top.toFixed(1)} m/s, at the end ${height().toFixed(1)} m up`)

  part = 'jump up'
  { const from = p.pos; hold(1.5, ['Space'], () => log()); if (len(sub(p.pos, from)) < .3e-6 && p.mode === 'manual') fault('stuck', place()); hold(1.5, ['KeyC'], () => log()) }

  // by hand from 3000 km straight above the place, nose on it
  for (const [name, keys] of [['dive', ['KeyW']], ['fast dive', ['KeyW', 'ShiftLeft']]]) {
    part = name
    const up = unit(site.eye), high = body.radius + 3, forward = up.map(v => -v), right = unit(cross(up, [0.3, 0.9, 0.2]))
    p = F.spawn(1); held = []; last = null; step([])
    Object.assign(p, {pos: up.map((v, i) => body.pos[i] + v * high), near: site.body, sector, forward, right, up: cross(forward, right), mode: 'manual', velocity: [0, 0, 0], speed: 0})
    last = null; hold(.2, []); await settle()
    let since = 0
    const t = hold(60, keys, (r, i) => { log(); since = r.v < .5 ? since + 1 : 0; return i > rate && (r.h < (site.body === 1 ? 3010 : 3) || since > 2 * rate) })
    numbers.push(`${name} ${t === null ? '>60' : t.toFixed(1)} s to ${height().toFixed(0)} m`)
    if (t === null) fault('slow', '60 s were not enough, ' + place())
    if (name === 'fast dive') continue
    part = 'climb'
    const c = hold(60, ['Space', 'ShiftLeft'], r => { log(); return r.h > 1e6 })
    numbers.push(`climb ${c === null ? '>60' : c.toFixed(1)} s`)
    if (c === null) fault('slow', '60 s were not enough, ' + place())
    hold(1, []) // letting go at full speed
  }
  say('RESULT ' + JSON.stringify({id, faults, numbers: numbers.join(', ') + `, set down ${off.toFixed(0)} m from the spot`}))
}
process.exit(0)
