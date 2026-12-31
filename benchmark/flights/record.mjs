// Makes the benchmark's flights: one struct Camera (game/scene/core.h) for each picture, 24 a second, from routes, with the gateway's own travel and controls.
//   node benchmark/flights/record.mjs ROUTES.json OUT [id ...] [--jobs N] [--recordings DIR] [--trace]      on a VM with the gateway's data files, see README.md
//   node benchmark/flights/record.mjs --check FOLDER      which recorded flights lie less than 1.5 m over the land or under it, or stay in the leaves of a tree for a second
// Both take --game DIR: the folder `game` of another version, with its maps, encoder and .node files
// Nothing here sets a camera while a flight is recorded: it presses keys, moves the mouse, turns the zoom and picks from the menu, as a player does.
import {spawn as run} from 'node:child_process'
import {createInterface} from 'node:readline'
import {mkdirSync, readFileSync, readdirSync, writeFileSync} from 'node:fs'
import {availableParallelism, freemem} from 'node:os'
import {resolve} from 'node:path'
import {fileURLToPath} from 'node:url'
const args = process.argv.slice(2), one = args[0] === '--one', check = args[0] === '--check'
const option = (name, none) => { const i = args.indexOf(name); return i < 0 ? none : args.splice(i, 2)[1] }
const recordings = resolve(option('--recordings', '.')) // the folder of the older flights that `from.flight` names
const root = resolve(option('--game', fileURLToPath(new URL('../../game', import.meta.url))))
const jobs = +option('--jobs', Math.max(1, Math.min(availableParallelism(), Math.floor(freemem() / 4.4e9)))), trace = args.includes('--trace')
const load = f => JSON.parse(readFileSync(f, 'utf8'))
const [routesFile, out, ...only] = args.filter(a => !a.startsWith('--'))

if (!one) {
  const env = {...process.env, PERI_SITES: load(root + '/config.json').cities.join(','), PERI_CURVE_INLINE: '1', PERI_ZOOM: '1'}
  for (const [k, v] of Object.entries(load(root + '/settings/gateway.json'))) env[k] = String(v).replaceAll('{game}', root)
  env.PERI_CIV_RANGE = env.PERI_CIV_RANGE.split(':').map(km => Math.max(km, 150)).join(':') // the walls of the widest city end 50 km from its middle in the game; no flight may go through what lies farther out
  delete env.PERI_ORIGIN_MS // the hour is the route's, not the live game's
  if (check) process.exit(await new Promise(done => run(process.execPath, [fileURLToPath(import.meta.url), '--one', '--check', routesFile, '--game', root], {env, stdio: 'inherit'}).on('close', done)))
  mkdirSync(out, {recursive: true})
  const queue = load(routesFile).filter(r => !only.length || only.includes(r.id))
  let wrong = only.length ? only.length - queue.length : 0
  await Promise.all(Array.from({length: Math.min(jobs, queue.length)}, () => new Promise(done => { // each process loads the world once, about 10 s
    const p = run(process.execPath, [fileURLToPath(import.meta.url), '--one', routesFile, out, '--game', root, '--recordings', recordings, ...trace ? ['--trace'] : []], {env, stdio: ['pipe', 'pipe', 'inherit']})
    let now
    const next = () => { now = queue.shift(); now ? p.stdin.write(now.id + '\n') : p.stdin.end() }
    createInterface(p.stdout).on('line', l => { console.log(l); if (l.startsWith('{')) { if (JSON.parse(l).faults.length) wrong++; next() } })
    p.on('close', code => { if (now) { console.log(`${now.id}: the recorder ended with ${code}`); wrong++ } done() })
    next()
  })))
  process.exit(wrong ? 1 : 0)
}

console.log = (...a) => console.error(...a)
const say = s => process.stdout.write(s + '\n')
const F = await import(root + '/server/flight.mjs'), {find, sunny} = await import(root + '/server/sites.mjs')
const {axes} = await import(root + '/server/zoom.mjs'), {cameras} = await import(root + '/server/pool.mjs')
const {skyClock} = await import(root + '/server/daylight.mjs'), {cameraSpace} = await import(root + '/server/interplanetary.mjs')
const {position, directions, domain} = await import(root + '/server/ephemeris.mjs'), rides = await import(root + '/server/aboard.mjs')
const {civGap, civWay} = await import(root + '/server/civ-course.mjs'), {trunksNear} = await import(root + '/server/trees.mjs')
const STEEP = .2 // radians that the nose goes over the horizon in order to climb; the key for up does the rest
const CAMERA = 736, LEAD = 8, RATE = 24, STEPS = 5, dt = 1 / (RATE * STEPS) // pictures before the first that counts, pictures a second, steps of the game for each: 120 a second as in server/main.mjs
const add = (a, b, k = 1) => a.map((v, i) => v + b[i] * k), sub = (a, b) => add(a, b, -1), dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2], mul = (a, k) => a.map(v => v * k)
const len = a => Math.hypot(...a), unit = a => mul(a, 1 / len(a)), cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]
const clamp = (x, a, b) => Math.max(a, Math.min(b, x)), DEG = 180 / Math.PI, flat = (v, up) => unit(add(v, up, -dot(v, up)))
let p, time, held, turn, numbers, walker = {at: NaN}

const bodiesNow = () => p.sector == null ? F.bodies : cameraSpace(F.bodies, p.sector, time).bodies
const upHere = () => unit(sub(p.pos, F.bodies[p.near].pos))
const height = () => F.heightAt(p, mul(sub(p.pos, F.bodies[p.near].pos), 1e6)) // metres of the eye above the drawn ground
// Degrees of the higher of the two suns over the horizon; one that another world hides does not count.
function sun(body, up) {
  const here = position(body, time), r = F.bodies[body].radius
  const worlds = F.bodies.filter(b => b.id < 5 && b.id !== body).map(b => { const d = sub(position(b.id, time).center, here.center); return {r: b.radius, at: sub(here.local.map(f => dot(f, d) * 1e-6), mul(up, r))} })
  const seen = directions(here).filter(d => !worlds.some(w => dot(w.at, d) > 0 && len(sub(w.at, mul(d, dot(w.at, d)))) < w.r * 1.2))
  return seen.length ? Math.asin(clamp(Math.max(...seen.map(d => dot(d, up))), -1, 1)) * DEG : -5
}
// A place in nature may have several spots, and the trip picks one: the one that the player is at.
function spot(id) {
  if (id === 'walk-town') { if (!(Math.abs(time - walker.at) < 2)) walker = {at: time, spot: sunny(find(id), time)}; return walker.spot } // the walking mine is somewhere else every second
  const s = find(id), away = o => len(sub(add(F.bodies[s.body].pos, o.eye), p.pos))
  return (s.days ?? []).map(d => ({...s, eye: mul(d.eye, 1e-6), aim: mul(d.aim, 1e-6)})).sort((a, b) => away(a) - away(b))[0] ?? s
}

function step(keys = [], look = null, zoom = 1) {
  const said = {}
  if (keys.join() !== held.keys) { said.keys = keys; held.keys = keys.join() }
  if (zoom !== held.zoom) said.zoom = held.zoom = zoom
  if (look) { said.dx = look[0]; said.dy = -look[1] }
  if (Object.keys(said).length) F.control(p, said)
  time += dt; F.tick(p, dt, [], time)
}
function camera() { // as view() in server/main.mjs, for a player who is alone
  const a = axes(p), date = F.stormDate(p, time), local = p.sector != null ? cameraSpace(F.bodies, p.sector, date) : null
  const frame = skyClock.frame(time), dayStamp = date === time ? frame : {offset: skyClock.time(date) - time, speed: frame?.speed ?? 1}
  const cars = rides.ready ? rides.cars(p, []) : null
  return cameras([{t: time, w: 1920, h: 1080, pos: a.pos, forward: a.forward, up: a.up, right: a.right, tanHalf: a.tanHalf, shutter: a.shutter, near: a.near, alt: a.alt, peers: [], bodies: local?.bodies ?? F.bodies,
    ...dayStamp ? {dayStamp} : null, ...cars ? {cars} : null, ...local ? {sector: p.sector, outer: p.outer} : null}], true)
}

// ---- what a player looks at: {site} its middle, with `rise` metres above it; {body} a world, or `limb` degrees over its edge ahead; {turn, pitch} degrees from where the nose was when the step began, over the horizon
function goal(look, begun) {
  if (look.site) { const s = spot(look.site), b = F.bodies[s.body].pos; return unit(sub(add(add(b, look.eye ? s.eye : s.aim), unit(s.aim), (look.rise ?? 0) * 1e-6), p.pos)) }
  if (look.body !== undefined) {
    const b = bodiesNow()[look.body], to = sub(b.pos, p.pos), mid = unit(to); if (look.limb === undefined) return mid
    const edge = Math.asin(Math.min(1, b.radius / len(to))) + look.limb / DEG, along = flat(begun, mid)
    return add(mul(mid, Math.cos(edge)), along, Math.sin(edge))
  }
  const up = upHere(), ahead = flat(begun, up), side = cross(up, ahead), h = (look.turn ?? 0) / DEG, v = (look.pitch ?? 0) / DEG
  return add(mul(add(mul(ahead, Math.cos(h)), side, Math.sin(h)), Math.cos(v)), up, Math.sin(v))
}
// `pan` leads the look past its goal, in degrees: [right, up] at the beginning of the step, then at its end.
function lead(to, pan, part) {
  if (!pan) return to
  const up = upHere(), q = part * part * (3 - 2 * part), h = (pan[0] + (pan[2] - pan[0]) * q) / DEG, v = (pan[1] + (pan[3] - pan[1]) * q) / DEG
  const side = unit(cross(up, to)), over = cross(to, side)
  return unit(add(add(to, side, Math.tan(h)), over, Math.tan(v)))
}
// Is there land between the player and the place he looks at? Never for a place that is under the ground itself.
function hidden(id) {
  const s = spot(id), b = F.bodies[p.near]; if (s.body !== p.near || b.descent !== 'ground' || height() > range(id) * .3) return false
  const at = sub(p.pos, b.pos), way = sub(add(s.aim, unit(s.aim), 1e-5), at), free = f => F.heightAt(p, mul(add(at, way, f), 1e6)) > 0
  return free(1) && ![.1, .2, .3, .4, .5, .6, .7, .8, .9, .96].every(free)
}
// The slope that keeps the player `metres` above the ground that comes in the next three seconds.
function climb(metres) {
  const up = upHere(), speed = len(p.velocity) * 1e6, ahead = flat(speed > 5 ? p.velocity : axes(p).forward, up), v = 30 + speed
  return Math.atan(clamp(Math.max(...[.6, 1.4, 3].map(s => (metres - F.heightAt(p, mul(add(sub(p.pos, F.bodies[p.near].pos), ahead, v * s * 1e-6), 1e6))) / (v * s))), -clamp(height() / 6000, .25, .8), .8))
}
// The keys that lead away from a wall nearer than `keep` metres, or from one that he would reach within a second and a half. null: nothing is near
function away(keep) {
  const at = mul(sub(p.pos, F.bodies[p.near].pos), 1e6), a = axes(p), v = len(p.velocity) * 1e6, wall = civGap(at, p.near, keep * 1.5 + v)
  if (wall) { numbers.first ??= wall.gap; numbers.closest = Math.min(numbers.closest, wall.gap) }
  const way = wall && v > 1 ? civWay(at, p.near, unit(p.velocity), keep + v * 1.5) : null
  if (!wall || wall.gap > keep && way == null) return null
  return [dot(wall.normal, a.right) > 0 ? 'KeyD' : 'KeyA', ...dot(wall.normal, upHere()) > -.3 ? ['Space'] : []]
}
// The hand on the mouse: it speeds up and slows down softly, and slower through a long lens.
function steer(look, begun, part, slope) {
  const a = axes(p), up = upHere()
  let to = lead(goal(look, begun), look.pan, part)
  if (slope !== null) { const rise = look.site ? Math.max(Math.min(slope, STEEP), Math.asin(clamp(dot(to, up), -1, 1))) : Math.min(slope, STEEP) + (look.pitch ?? 0) / DEG; to = add(mul(flat(to, up), Math.cos(rise)), up, Math.sin(rise)) }
  const x = dot(to, a.right), y = dot(to, a.up), z = dot(to, a.forward)
  let yaw = Math.atan2(x, z) / .45, pitch = Math.atan2(y, Math.hypot(x, z)) / .45
  const most = (look.speed ?? 32) / DEG / Math.sqrt(p.zoom ?? 1), k = Math.min(1, most / Math.max(1e-9, Math.hypot(yaw, pitch)))
  yaw *= k; pitch *= k
  const change = Math.hypot(yaw - turn[0], pitch - turn[1]), most2 = 70 / DEG * dt / Math.sqrt(p.zoom ?? 1), q = Math.min(1, most2 / Math.max(1e-12, change))
  turn = [turn[0] + (yaw - turn[0]) * q, turn[1] + (pitch - turn[1]) * q]
  return [turn[0] * dt, turn[1] * dt]
}
const range = id => { const s = spot(id); return len(sub(add(F.bodies[s.body].pos, s.aim), p.pos)) * 1e6 }
const travels = () => p.mode !== 'orbit' && p.mode !== 'surface' && !!(p.order || p.plan || p.mode === 'approach' || p.mode === 'descent')

const hash = text => { let h = 2166136261; for (const c of text) h = Math.imul(h ^ c.charCodeAt(0), 16777619) >>> 0; return h }

// The first moment from a place in time that belongs to the route's name (or to its `hour`, any word, for one with better light), at which every place of it has the sun as high as the route wants while the
// player is there. A day takes minutes, so it matters when he comes.
function moment(route, tries) {
  const legs = [route.from, ...route.do.filter(s => s.go?.site).map(s => s.go)], [low, top] = route.sun ?? [18, 65], places = []
  legs.forEach((s, i) => { const at = find(s.site ?? s.over); if (at) for (const t of i + 1 === legs.length ? [i ? 12 : 0, 20, 34] : [30 * i / legs.length, 30 * i / legs.length + 5]) places.push({t, body: at.body, up: unit(at.eye)}) })
  const h = hash(route.hour ?? route.id) + tries * 7919
  let best = -1e9, at = 0
  for (let k = 0; k < 2400; k++) {
    time = 20000 + (h % 600000 + k * 47) % 600000
    const now = time, off = Math.min(0, ...places.map(s => { time = now + s.t; const v = sun(s.body, s.up); return Math.min(v - low, top - v) }))
    if (off > best) { best = off; at = now }
    if (off === 0) break
  }
  return {at, best}
}

function begin(from) {
  p = F.spawn(1); held = {keys: '', zoom: 1}; turn = [0, 0]; step()
  if (from.site || from.menu) {
    F.control(p, from.menu ?? {site: from.site})
    let n = 0; do step(); while (travels() && ++n < 60 / dt)
    return
  }
  // by hand above a place of a world: metres high, looking along the ground or down
  const s = find(from.over), b = F.bodies[s.body], up = unit(s.eye), north = flat(sub(s.aim, s.eye), up), side = cross(up, north), w = (from.way ?? 0) / DEG
  const go = add(mul(north, Math.cos(w)), side, Math.sin(w)), a = (from.away ?? 0) / (b.radius * 1e6), n = unit(add(mul(up, Math.cos(a)), go, -Math.sin(a))), ahead = flat(go, n), d = (from.pitch ?? 0) / DEG
  const forward = unit(add(mul(ahead, Math.cos(d)), n, Math.sin(d))), right = unit(cross(n, forward))
  const at = metres => add(b.pos, n, b.radius + metres * 1e-6)
  Object.assign(p, {pos: at(from.metres), near: s.body, sector: domain(s.body), forward, right, up: cross(forward, right), mode: 'manual', plan: null, order: null, velocity: [0, 0, 0], speed: 0, landedSite: null})
  step(); if (F.bodies[s.body].descent === 'ground') { const h = height(); p.pos = add(p.pos, n, (from.metres - h) * 1e-6) } // metres above the ground there
  step()
}
// What a recorded picture says: its world, its place, and its metres over the land, 1000 km where there is none
const body = (b, k) => b.readInt32LE(k * CAMERA + 708)
function place(b, k) {
  const coarse = [0, 1, 2].map(i => b.readFloatLE(k * CAMERA + 16 + 4 * i)), w = body(b, k); if (w < 0) return coarse
  const exact = add(F.bodies[w].pos, [0, 1, 2].map(i => b.readDoubleLE(k * CAMERA + 712 + 8 * i))) // the exact place beside its world, if that is what the camera has
  return len(sub(exact, coarse)) < 1e-4 ? exact : coarse
}
function metres(b, k) {
  const near = body(b, k), pos = place(b, k)
  return near >= 0 && F.bodies[near].descent === 'ground' ? F.heightAt({near, pos, sector: domain(near)}, mul(sub(pos, F.bodies[near].pos), 1e6)) : 1e6
}
// Is the camera in the leaves of a tree? They reach about 18% of its height out from the stem. Trees stand on Pelagos only.
function leaves(b, k, over) {
  if (body(b, k) !== 0 || over > 70) return false
  const at = mul(sub(place(b, k), F.bodies[0].pos), 1e6)
  return trunksNear(at, 8).some(t => { const rise = dot(sub(at, t.base), t.up) / t.height; return rise > .2 && rise < 1.1 && t.segments.some(({a, b}) => { const way = sub(b, a); return len(sub(at, add(a, way, clamp(dot(sub(at, a), way) / dot(way, way), 0, 1)))) < t.height * .18 }) })
}
// The first picture from which he stays in leaves for a second, looked at four times a second; -1: he only brushes past
function overgrown(b, heights) {
  let run = 0
  for (let k = 0; k < heights.length; k += 6) { run = leaves(b, k, heights[k]) ? run + 1 : 0; if (run === 4) return k - 18 }
  return -1
}
// Carries on where the last picture of a recorded flight stands, with its speed and its lens. Gives its pictures.
function resume(file) {
  const b = readFileSync(file), n = b.length / CAMERA, three = (o, k) => [0, 1, 2].map(i => b.readFloatLE(k * CAMERA + o + 4 * i)), near = k => body(b, k), at = k => place(b, k)
  const last = n - 1, w = near(last), pos = at(last), sector = w < 0 ? -16 - w : domain(w), forward = unit(three(28, last))
  p = F.spawn(1); held = {keys: '', zoom: 1}; turn = [0, 0]; time = b.readFloatLE(last * CAMERA + 8) + b.readFloatLE(last * CAMERA + 680) - dt; step()
  const zoom = Math.max(1, p.tanHalf / b.readFloatLE(last * CAMERA + 12)), right = unit(sub(three(40, last), mul(forward, dot(three(40, last), forward))))
  Object.assign(p, {pos, sector, forward, right, up: cross(forward, right), mode: 'manual', plan: null, order: null, speed: 0, landedSite: null, zoom, zoomGoal: zoom,
    near: w >= 0 ? w : F.bodies.filter(o => o.id < 5 && domain(o.id) === sector).sort((x, y) => len(sub(pos, x.pos)) - len(sub(pos, y.pos)))[0]?.id ?? 0, velocity: near(last - 1) === w ? mul(sub(pos, at(last - 1)), RATE) : [0, 0, 0]})
  held.zoom = zoom
  if (b.readFloatLE(last * CAMERA + 688) === 42421) p.visitLight = [p.near, b.readFloatLE(last * CAMERA + 692)] // the hour that the game had moved for this visitor
  const over = Array.from({length: n}, (_, k) => metres(b, k)), tree = overgrown(b, over) >= 0
  if (tree || over.some(h => h < 1.5)) { // the land was made anew since then, or a tree has grown there: nothing stays of such pictures, he flies there from 40 m over the new land, or from above the wood
    const up = unit(sub(p.pos, F.bodies[w].pos)), ahead = flat(p.forward, up), right = unit(cross(up, ahead))
    Object.assign(p, {pos: add(p.pos, up, ((tree ? 70 : 40) - over[last]) * 1e-6), forward: ahead, right, up: cross(ahead, right), velocity: [0, 0, 0], zoom: 1, zoomGoal: 1}); held.zoom = 1
    return []
  }
  return Array.from({length: n}, (_, k) => b.subarray(k * CAMERA, (k + 1) * CAMERA))
}
// What a player does next at a place where a recorded flight ends: he looks through his binoculars a moment longer, then goes round the place, towards it, and back and up until he sees all of it. On open
// ground, and where nothing of the old pictures stays, he flies on low, first to one side, then to the other. The id decides which.
function onward(route, old) {
  const side = hash(route.id) & 1 ? 1 : -1, across = side > 0 ? 'KeyD' : 'KeyA', zoom = p.zoom ?? 1
  const glass = look => zoom > 1.2 ? [{seconds: 1.5, zoom, look}] : []
  if (route.place && old && range(route.place) < 2e5) { // a place in nature may stand elsewhere than when the flight was recorded
    const look = pan => ({site: route.place, ...pan && {pan}})
    const s = spot(route.place), over = at => F.heightAt(p, mul(at, 1e6)), up = unit(s.aim), rock = s.body === p.near && (over(add(s.aim, up, 1e-5)) < 0 || over(add(s.aim, flat(sub(s.aim, s.eye), up), 6e-5)) < -30) // cut into the rock, or a cliff stands 60 m behind: it has one side only
    if (rock) return [...glass(look()), {keys: ['KeyS'], look: look([0, 0, 5 * side, 1])}] // straight back: from above he would only see the edge
    return [...glass(look()), {seconds: 4, keys: [across], look: look()}, {seconds: 3, keys: ['KeyW'], look: look()}, {keys: ['KeyS', 'Space'], top: s.floats || s.body !== p.near ? Infinity : 500, look: look([0, 0, 5 * side, 1])}]
  }
  const h = clamp(height(), 15, 60)
  return [...glass({turn: 0, pitch: 0}), {seconds: 6, keys: ['KeyW'], height: h, look: {turn: 25 * side, pitch: -4}}, {keys: ['KeyW'], height: h * 2, look: {turn: -40 * side, pitch: -5}}]
}
const settle = ms => new Promise(done => setTimeout(done, ms)) // the data of a town arrives from other threads

async function record(route, tries = 0) {
  const pictures = LEAD + (route.seconds ?? 30) * RATE, faults = [], events = [], tape = []
  numbers = {low: 1e12, closest: 1e3, fastest: 0, turning: 0, still: 0}
  if (route.from.flight) { tape.push(...resume(`${recordings}/${route.from.flight}`)); await settle(400) }
  else {
    const {at, best} = moment(route, tries)
    time = at - 45; begin(route.from); await settle(400); while (time < at - 1) step()
    if (best < 0) faults.push(`the sun is ${(-best).toFixed(0)} degrees off`)
  }
  const parts = route.do ?? onward(route, tape.length), start = time, last = parts.findLastIndex(s => s.go?.site), day = last >= 0 && (route.sun?.[1] ?? 65) > 0
  let k = -1, since = 0, lasts = 1, far = 0, aside = false, off = 0, lost = 0, slope = null, floor = 0, wall = null, begun = p.forward, still = 0, before = null, dark = false
  const next = () => {
    k++; since = 0; aside = false; off = lost = 0; slope = wall = null; begun = axes(p).forward
    const s = parts[k]
    events.push([tape.length - LEAD, s.go ? 'go ' + Object.values(s.go) : (s.keys ?? []).join('+') + (s.zoom ? ' zoom ' + s.zoom : '') + ' ' + JSON.stringify(s.look ?? '')])
    if (s.go) { F.control(p, {zoom: 1, keys: []}); held = {keys: '', zoom: 1}; F.control(p, s.go); turn = [0, 0] }
  }
  next()
  for (let i = tape.length; i < pictures; i++) {
    for (let n = 0; n < STEPS; n++) {
      let s = parts[k]
      const h = s.below ? height() : 0
      if (k + 1 < parts.length && (s.go ? since > 12 && !travels() || since * dt >= s.seconds : since * dt >= s.seconds || h < s.below)) { next(); s = parts[k] }
      if (s.go) step()
      else {
        const keys = [...s.keys ?? []]
        if (s.look?.site && keys.includes('KeyW') && !s.below) { // nobody flies into what he looks at: at 45% of the distance he goes round it
          const gap = range(s.look.site); if (since === 0) far = gap
          if (gap < (s.near ?? far * .45)) aside = true
          if (aside) keys.splice(0, keys.length, 'KeyD')
        }
        if (s.look?.site && s.keys && (s.keys.includes('KeyS') || route.from.flight)) { // and nobody goes away until he has lost it: he stops further off and takes his binoculars
          const gap = range(s.look.site); if (since === 0) far = gap
          if (gap > far * (s.back ?? (s.keys.includes('KeyS') ? 1.7 : 1.4))) off ||= since + 1
          if (off) keys.length = 0
        }
        if (n === 0 && route.from.flight && s.look?.site && keys.length === 1 && 'KeyA KeyD'.includes(keys[0]) && !lost && hidden(s.look.site)) lost = since + 1 // round the place it went out of sight: back the other way
        if (lost && keys[0] === 'KeyA') keys[0] = 'KeyD'; else if (lost && keys[0] === 'KeyD') keys[0] = 'KeyA'
        if (since === 0) floor = Math.min(150, height() * .7)
        if (n === 0 && keys.length) { slope = s.height || !s.below ? climb(s.height ?? floor) : null; if (s.look?.site && !s.below && (!lost || since > lost + 1.5 / dt) && hidden(s.look.site)) slope = Math.max(slope, .5); wall = away(s.keep ?? 15) }
        if (keys.includes('Space') && F.bodies[p.near].descent === 'ground' && height() > s.top) keys.splice(keys.indexOf('Space'), 1) // no higher, there may be clouds
        if (wall && !off) keys.splice(0, keys.length, ...wall)
        if (!off && slope > (keys.includes('KeyW') && s.height ? STEEP : 0) && !keys.includes('Space')) keys.push('Space') // sideways he keeps his height with the key for up, forwards first with the nose
        if (since === 0) lasts = Math.max(1, k + 1 < parts.length ? s.seconds : (pictures - i) / RATE)
        step(keys, s.look ? steer(s.look, begun, Math.min(1, since * dt / lasts), s.height && keys.includes('KeyW') ? slope : null) : null, s.zoom ?? (off ? Math.min(2.6, 1.3 + (since - off) * dt * .2) : 1))
      }
      since++
    }
    tape.push(camera())
    if (i % 24 === 0) await settle(5)
    if (i % 12 === 0 && day && k > last && !travels()) { // the game moves the hour for its visitors, sometimes into the shadow of another world
      const now = time; time = F.stormDate(p, time); dark ||= sun(p.near, upHere()) < 3; time = now
    }
    const a = axes(p), h = height()
    numbers.low = Math.min(numbers.low, h)
    if (F.bodies[p.near].descent === 'ground' && h < .3) faults.push(`picture ${i - LEAD}: ${h.toFixed(2)} m above the ground`)
    if (before && before.sector === p.sector) {
      const moved = len(sub(p.pos, before.pos)) * 1e6 * RATE, turned = Math.atan2(len(cross(a.forward, before.forward)), dot(a.forward, before.forward)) * DEG * RATE
      numbers.fastest = Math.max(numbers.fastest, moved); if (turned > numbers.turning && p.zoom === 1 && tape.length - LEAD - events.at(-1)[0] > 12) { // putting the binoculars down swings the view back to the nose at once, that is the game's way
          numbers.turning = turned; numbers.when = i - LEAD }
      still = moved < .3 && turned * (p.zoom ?? 1) < .3 && p.zoom === before.zoom ? still + 1 : 0; numbers.still = Math.max(numbers.still, still)
      if (trace && i % 12 === 0) say(`  ${((i - LEAD) / RATE).toFixed(1).padStart(5)} s  ${p.mode.padEnd(9)} near ${p.near} sector ${p.sector}  height ${h < 1e4 ? h.toFixed(1) + ' m' : (h / 1e3).toFixed(0) + ' km'}  ${(moved < 1e4 ? moved.toFixed(1) + ' m/s' : (moved / 1e3).toFixed(0) + ' km/s').padStart(12)}  turns ${turned.toFixed(0)}/s  zoom ${(p.zoom ?? 1).toFixed(1)}  sun ${sun(p.near, upHere()).toFixed(0)}`)
    }
    before = {pos: p.pos, forward: a.forward, sector: p.sector, zoom: p.zoom}
  }
  if (dark && tries < 9) return record(route, tries + 1)
  if (dark) faults.push('it is dark where he arrives')
  if (k + 1 < parts.length) faults.push(`only ${k + 1} of ${parts.length} parts of the route were flown`)
  if (numbers.still > RATE * 1.5) faults.push(`stands still for ${(numbers.still / RATE).toFixed(1)} s`)
  if (numbers.closest < Math.min(3, route.from.flight ? numbers.first - .3 : 3)) faults.push(`comes as near as ${numbers.closest.toFixed(1)} m to a wall`)
  if (numbers.turning > 120) faults.push(`turns by ${numbers.turning.toFixed(0)} degrees a second in picture ${numbers.when}`)
  const flown = Buffer.concat(tape), tree = overgrown(flown, tape.map((_, k) => metres(flown, k)))
  if (tree >= 0) faults.push(`picture ${tree - LEAD}: in the leaves of a tree`)
  writeFileSync(`${out}/${route.id}`, flown)
  say(JSON.stringify({id: route.id, ...route.place && {away_m: Math.round(range(route.place))}, time: Math.round(start), events, low_m: +numbers.low.toFixed(1), closest_m: +numbers.closest.toFixed(1), fastest_kms: +(numbers.fastest / 1e3).toFixed(1), turning: Math.round(numbers.turning), faults: [...new Set(faults)].slice(0, 5)}))
}
await settle(3000) // doorsteps and walls are there and the trip planner is warm, as before the gateway's first player
if (args.includes('--check')) {
  let wrong = 0, low = 1e6
  for (const id of readdirSync(routesFile)) {
    const b = readFileSync(`${routesFile}/${id}`), all = Array.from({length: b.length / CAMERA}, (_, k) => metres(b, k)), under = all.filter(h => h < 1.5), least = Math.min(...all)
    const tree = overgrown(b, all)
    if (under.length) say(`${id}: ${under.length} pictures under 1.5 m, the first is ${all.findIndex(h => h < 1.5) - LEAD}, the lowest ${least.toFixed(1)} m`)
    if (tree >= 0) say(`${id}: in the leaves of a tree from picture ${tree - LEAD}`)
    if (under.length || tree >= 0) wrong++
    low = Math.min(low, least)
  }
  say(`${wrong} flights in the land or in a tree, the lowest camera of all ${low.toFixed(1)} m`)
  process.exit(wrong ? 1 : 0)
}
const routes = load(routesFile)
for await (const id of createInterface(process.stdin)) await record(routes.find(r => r.id === id))
process.exit(0)
