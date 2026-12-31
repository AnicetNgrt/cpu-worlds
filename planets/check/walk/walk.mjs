// Walks through all places with the game's own movement code and asks its ground, floors and walls. walk.py starts it, with the settings of the version in the environment and GAME = its folder.
// node walk.mjs plan OUT < place names    OUT/PLACE.json: what was found, and OUT/PLACE/*.json: cameras for game/draw/views.mjs, large pictures and small ones along the way
// node walk.mjs feet OUT < place names    OUT/PLACE.points (doubles: x y z in metres from the planet's middle) -> OUT/PLACE.floors: metres from each point up to the floor that carries feet there, no number on water
import {mkdirSync, readFileSync, writeFileSync} from 'node:fs'
import {createInterface} from 'node:readline'
import {basename} from 'node:path'
const [mode, out] = process.argv.slice(2), S = process.env.GAME + '/server'
console.log = (...a) => console.error(...a)
const F = await import(S + '/flight.mjs'), {find, nearest, visit} = await import(S + '/sites.mjs'), W = await import(S + '/civ-course.mjs'), L = await import(S + '/civ-land.mjs'), {trunksNear} = await import(S + '/trees.mjs')
const {surfaceHeight} = await import(S + '/surface.mjs'), {position, directions} = await import(S + '/ephemeris.mjs')
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2], add = (a, b, k = 1) => a.map((v, i) => v + b[i] * k), len = a => Math.hypot(...a), unit = a => a.map(v => v / len(a))
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]], rad = Math.PI / 180, EYE = 1.85, SEA = 7790, dt = 1 / 120
const settle = ms => new Promise(done => setTimeout(done, ms)), round = (v, k = 100) => Math.round(v * k) / k
const frame = up => { const e = unit(cross(Math.abs(up[1]) > .95 ? [1, 0, 0] : [0, 1, 0], up)); return [e, cross(up, e)] }
const turned = (up, a) => { const [e, n] = frame(up); return add(e.map(v => v * Math.cos(a)), n, Math.sin(a)) }
const pilot = body => { const p = F.spawn(1); F.tick(p, dt, [], 20000); p.near = body; return p }
// metres from the planet's middle: the land as nature made it, the ground that towns have changed, and whether water stands there
const solid = body => F.bodies[body].descent === 'ground', R = body => F.bodies[body].radius * 1e6
const land = (body, at) => { const n = unit(at), i = {}, h = surfaceHeight(body, ...n, i, 0) * 1e6; return {h, wet: body === 0 && (h <= SEA + .05 || Math.abs(h - (i.alt ?? 0)) < .05 && (i.wet > .5 || i.lakeDepth > .1))} }
const floor = (p, body, at) => { const free = F.heightAt(p, at), deck = W.civOver(body, at); return Math.min(free, deck) }  // from a point down to what carries him

for await (const id of createInterface(process.stdin)) {
  if (!id) continue
  if (mode === 'feet') {
    const body = find(id).body, b = readFileSync(`${out}/${id}.points`), q = new Float64Array(b.buffer.slice(b.byteOffset, b.byteOffset + b.byteLength)), p = pilot(body), r = new Float64Array(q.length / 3)
    W.civAt(body, [q[0], q[1], q[2]]); await settle(4000)
    for (let i = 0; i < r.length; i++) { const at = [q[3 * i], q[3 * i + 1], q[3 * i + 2]]; const l = land(body, at); const eye = add(at, unit(at), EYE), line = W.civAt(body, eye)?.course(eye, {hull: [[0, 0, 0, .02]], margin: 0}).predict(unit(at).map(v => -v), 40, 1), ball = W.civOver(body, eye)
      r[i] = solid(body) && l.wet && Math.abs(len(at) - R(body) - l.h) < 4 || ball < 40 && ball < (line?.distance ?? 40) - .3 ? NaN : EYE - floor(p, body, eye); if (r[i] > 1.5) r[i] = NaN } // not on water, nor where something hangs at the height of the eyes, nor closer than 0.3 m to something higher than a step: no body fits there
    writeFileSync(`${out}/${id}.floors`, Buffer.from(r.buffer)); process.stdout.write('DONE ' + id + '\n'); continue
  }
  const site = find(id), body = site.body, planet = F.bodies[body], found = {id, body, floats: !!site.floats, spots: [], steps: []}, m = v => v.map(x => x * 1e6)
  mkdirSync(`${out}/${id}`, {recursive: true})
  const height = p => F.heightAt(p, m(add(p.pos, planet.pos, -1)))
  let time = 20000
  // 1. Every spot the menu can lead to, as it is found: how high, how much room, a way out
  const look = (at, p) => {
    const up = unit(at), h = floor(p, body, at), over = q => F.heightAt(p, q), side = Array.from({length: 8}, (_, k) => W.civWay(at, body, turned(up, k * Math.PI / 4), 12) ?? 12), above = W.civWay(at, body, up, 12) ?? 12
    return {height: round(h), room: round(W.civGap(at, body, 3)?.gap ?? 3), sides: side.map(v => round(v, 10)), above: round(above, 10), fault: W.civFault(body, at, over, false)}
  }
  const p0 = pilot(body), all = [site, ...(site.days ?? [])]
  W.civAt(body, m(site.eye)); await settle(2500)
  for (const [i, s] of all.slice(0, 60).entries()) { const at = i ? s.eye : m(s.eye); if (solid(body)) { const h = land(body, at).h + 12, l = len(at) - R(body); if (l < h) at.splice(0, 3, ...unit(at).map(v => v * (R(body) + h))) } found.spots.push({...look(at, p0), wet: solid(body) && land(body, at).wet, at: at.map(v => round(v, 1000))}) } // days are in metres; the game lifts a low eye to 12 m
  // 2. The trip, down to the ground, and twenty stretches on foot, turning like a visitor
  const p = F.spawn(1); let held = ''
  const step = keys => { if (keys.join() !== held) { F.control(p, {keys, dx: 0, dy: 0}); held = keys.join() } time += dt; F.tick(p, dt, [], time) }
  const hold = (s, keys, stop) => { for (let i = 0; i < s / dt; i++) { step(keys); if (stop?.(i)) return true } return false }
  hold(1, []); F.control(p, {site: id}); const came = hold(40, [], () => !p.plan && !p.order); await settle(600)
  const here = () => m(add(p.pos, planet.pos, -1))
  found.arrives = came; found.arrival = {at: here(), ...look(here(), p)}
  const cameras = []
  const camera = (name, eye, forward, up, t, w, h, tanHalf) => {
    const right = unit(cross(up, forward)), pos = add(planet.pos, eye, 1e-6); cameras.push(name)
    writeFileSync(`${out}/${id}/${name}.json`, JSON.stringify({t, pos, forward, right, up: cross(forward, right), near: body, dayStamp: null, tanHalf, w, h}))
  }
  const aimed = (from, to, up) => { const f = unit(add(to, from, -1)); return Math.abs(dot(f, up)) > .995 ? unit(add(f, turned(up, 0), .1)) : f }
  hold(14, ['KeyC'], i => i > 60 && height(p) < 2.6)
  const level = turn => { const u = unit(here()), flat = unit(add(p.forward, u, -dot(p.forward, u))), f = add(flat.map(v => v * Math.cos(turn)), cross(u, flat), Math.sin(turn)); if (Number.isFinite(f[0])) { p.forward = f; p.right = unit(cross(u, f)); p.up = cross(f, p.right); p.velocity = [0, 0, 0] } }
  // Eight stretches from the spot of the menu, then twelve in the streets: the paving nearest to twelve spots drawn by lot, the same ones for every version
  const middle = m(site.aim), town = W.civAt(body, here()) ?? W.civAt(body, middle), streets = []
  const open = at => { const v = unit(at); return !((W.civWay(at, body, v, 6) ?? 6) < 6) && [0, 1, 2, 3, 4, 5, 6, 7].filter(k => (W.civWay(at, body, turned(v, k * Math.PI / 4), 3) ?? 3) >= 3).length > 3 }
  if (L.thresholds) {
    const u = unit(middle), [e, n] = frame(u), near = []
    for (const d of L.thresholds.decks) if (!d.lost && d.id === body && dot(u, d.way) > Math.cos(4000 / R(body))) for (let c = 0; c < d.floor.length; c += 11) {
      const f = d.floor; if (4 * f[c + 4] * f[c + 5] < 3 || Math.abs(f[c + 7]) > .4) continue
      const X = f[c] + d.eo, Y = f[c + 6] + d.uo + EYE, Z = f[c + 1] + d.no, at = [0, 1, 2].map(k => X * d.e[k] + Y * d.u[k] + Z * d.n[k]), v = add(at, middle, -1); near.push([dot(v, e), dot(v, n), at])
    }
    let seed = 5; const draw = () => (seed = Math.imul(seed, 1103515245) + 12345 | 0, (seed >>> 8) / 16777216), reach = Math.min(700, 1.2 * (town?.radius ?? 700))
    if (near.length) for (let k = 0; k < 200 && streets.length < 12; k++) {
      const a = draw() * 6.283185307, l = reach * Math.sqrt(draw()), x = l * Math.cos(a), z = l * Math.sin(a); let best = null, least = 1e9
      for (const q of near) { const d = Math.hypot(q[0] - x, q[1] - z); if (d < least) { least = d; best = q } }
      if (!streets.includes(best[2]) && (W.civGap(best[2], body, 1)?.gap ?? 1) > .7 && open(best[2])) streets.push(best[2])
    }
  }
  for (let k = 0; k < 20; k++) {
    if (k >= 8 && streets.length) { const at = streets[(k - 8) % streets.length]; p.pos = add(planet.pos, at, 1e-6); p.velocity = [0, 0, 0]; p.speed = 0; step([]) }
    level(k && 2.4)
    const from = here(); let low = 99; hold(1.6, ['KeyW'], () => { low = Math.min(low, floor(p, body, here())); return false }); const at = here(), way = len(add(at, from, -1)), up = unit(at), q = look(at, p); let free = way
    if (way < .3) for (const key of ['KeyS', 'KeyA', 'KeyD', 'Space']) { const a = here(); hold(1, [key]); free = Math.max(free, len(add(here(), a, -1))) }
    found.steps.push({...q, wet: solid(body) && land(body, here()).wet && Math.abs(len(here()) - R(body) - land(body, here()).h) < 5, at: here().map(v => round(v, 100)), carried: round(floor(p, body, here())), way: round(way), free: round(free), lowest: round(low)})
    const e = here(), u = unit(e), flat = unit(add(p.forward, u, -dot(p.forward, u)))
    camera(`foot-${String(k).padStart(2, '0')}`, e, unit(add(u, flat, -.02).map(v => -v)), flat, time, 32, 32, .06)
    if (k % 2 === 0) camera(`step-${String(k).padStart(2, '0')}`, e, unit(add(flat, u, -.22)), u, time, 256, 144, .7)
  }
  const room = at => { const v = unit(at); let sum = 0; for (let k = 0; k < 16; k++) sum += Math.min(25, W.civWay(at, body, turned(v, k * .3927), 25) ?? 25); return sum }
  const foot = streets.map(at => [room(at), at]).sort((a, b) => b[0] - a[0])[0]?.[1] ?? here()
  // 3. What the town is made of: its floors, its houses, the gap under its walls, its water
  const a = m(site.aim), centre = site.floats ? a : (() => { const u = unit(a); return u.map(v => v * (R(body) + Math.max(land(body, a).h, 0))) })(), up = unit(centre), [E, N] = frame(up)
  const mine = at => nearest(at.map(v => v * 1e-6), {id: body, pos: [0, 0, 0]}).id === id  // neighbours share streets: each counts at the place it is nearest to
  const spread = (x, z) => { const q = unit(add(add(centre, E, x), N, z)); return q }
  if (town && solid(body)) {
    const c = {columns: 0, built: 0, low: 0, buried: 0, floating: [], flooded: 0}, reach = Math.min(600, town.radius), thin = {hull: [[0, 0, 0, .05]], margin: 0}
    let seed = 11; const draw = () => (seed = Math.imul(seed, 1103515245) + 12345 | 0, (seed >>> 8) / 16777216)
    for (let i = 0; i < 6000; i++) {
      const r = reach * Math.sqrt(draw()), t = draw() * 6.283185307, q = spread(r * Math.cos(t), r * Math.sin(t)), l = land(body, q), ground = F.heightAt(p0, q.map(v => v * (R(body) + l.h + 40))) , h = l.h + 40 - ground, at = q.map(v => v * (R(body) + h + .12)); c.columns++
      const course = town.course(at, thin), roof = course.predict(q, 40, 1); if (!roof) { if ((town.nearest(at, .5)?.gap ?? 1) < .01) c.built++; continue } c.built++
      if (l.wet && h < SEA + .05) { if (roof.distance > .5 && roof.distance < 6 && Array.from({length: 16}, (_, k) => town.course(add(at, q, .8), thin).predict(turned(q, k * Math.PI / 8), 8, 1)).filter(Boolean).length > 13) c.flooded++; continue }  // walls all round, but for a door and a window: open water between the piles of a pier is no flood
      const g = roof.distance + .12; if (g > .3 && g < 1.9 && -dot(roof.normal, q) > .7) { c.low++; if (c.floating.length < 12) c.floating.push([round(g), ...at.map(v => round(v, 10))]) }
    }
    found.columns = c
  }
  if (L.thresholds && solid(body)) { // paved floors: how steep, over what, under water
    const s = {metres: 0, steep: 0, steepest: 0, bridges: 0, nothing: 0, buried: 0, sunk: 0, edge: 0, water: 0, worst: null}
    for (const d of L.thresholds.decks) {
      if (d.lost || d.id !== body || dot(up, d.way) < Math.cos(6000 / R(body))) continue
      const f = d.floor, count = f.length / 11, every = Math.max(1, Math.floor(count / 6000))
      for (let i = 0; i < count; i += every) {
        const c = i * 11, area = 4 * f[c + 4] * f[c + 5], slope = Math.abs(f[c + 7]), way = Math.atan(slope) / rad, half = f[c + 4] * 2; if (!(area > .5)) continue
        const X = f[c] + d.eo, Y = f[c + 6] + d.uo, Z = f[c + 1] + d.no, at = [0, 1, 2].map(k => X * d.e[k] + Y * d.u[k] + Z * d.n[k]), top = len(at) - R(body), l = land(body, at), gap = top - l.h; if (!mine(at)) continue; s.metres += area
        if (way > 20 && half > 1.5) { s.steep += area; if (way > s.steepest) { s.steepest = round(way, 10); s.worst = at.map(v => round(v, 10)) } }
        if (gap < -.3) s.buried += area
        if (body === 0 && top < SEA - .05) s.sunk += area
        if (body === 0 && top < SEA + 4 && l.wet) s.water += area
        if (gap > 3) { s.bridges += area; if (!l.wet && gap < 60 && len(at) && Math.abs(land(body, add(at, turned(unit(at), 0), 25)).h - l.h) < .5 && Math.abs(land(body, add(at, turned(unit(at), 1.57), 25)).h - l.h) < .5) s.nothing += area }
      }
    }
    for (const k of ['metres', 'steep', 'bridges', 'nothing', 'buried', 'sunk', 'water']) s[k] = Math.round(s[k]); found.streets = s
  }
  const folder = (process.env.PERI_CIV_NEAR_OF ?? '').split(':')[(process.env.PERI_CIV_NEAR ?? '').split(':').findIndex(f => town?.file === f)]
  found.town = town ? {radius: Math.round(town.radius), parts: town.parts ?? 0} : null
  // written down one by one in some towns: houses (x, level of the street, z, turn, width, depth, foot of the foundation, height; the door is on the side of -depth), ways (two ends, width, a number whose lowest bit says stairs), landing pads and berths
  const index = process.env.PERI_CIV_PLACES, houses = {all: 0, floating: 0, buried: 0, worst: []}, doors = {all: 0, under: 0, over: 0, shut: 0, worst: []}, stairs = {all: 0, steep: 0, steepest: 0, ends: 0, air: 0, ground: 0, worst: []}, pads = {all: 0, off: 0, tilted: 0, roof: 0, worst: []}, berths = {all: 0, dry: 0, far: 0, worst: []}
  const entries = [], spot = at => at.map(v => round(v, 10)), above_ = (at, eye) => eye - floor(p0, body, add(at, unit(at), eye)) // metres from a point up to the floor there, seen from `eye` metres over the point
  if (index && solid(body)) for (const line of readFileSync(index, 'utf8').split('\n')) {
    const [kind, , path] = line.split(' '), home = `${index.replace(/[^/]*$/, '')}${path}/`; if (kind !== 'place') continue
    const read = f => { try { return readFileSync(home + f, 'utf8') } catch { return '' } }, text = read('place.txt')
    const first = text.slice(0, 1200).split('\n'), o = first.find(l => l.startsWith('origin '))?.split(' ').slice(1, 4).map(Number), x = first.find(l => l.startsWith('axes '))?.split(' ').slice(1).map(Number)
    if (!o || !x || len(add(o, centre, -1)) > 9000) continue
    const world = (X, Y, Z) => [0, 1, 2].map(k => o[k] + X * x[k] + Y * x[3 + k] + Z * x[6 + k]), rows = k => text.split('\n' + k + ' ').slice(1).map(l => l.split('\n')[0].split(' ').map(Number))
    const listed = rows('house')
    for (let i = 0; i < listed.length; i += Math.max(1, Math.floor(listed.length / 3000))) {
      const [hx, hy, hz, spin, w, d, low] = listed[i], at = (a, b, y) => world(hx + a * Math.cos(spin) + b * Math.sin(spin), y, hz - a * Math.sin(spin) + b * Math.cos(spin))
      if (!mine(at(0, 0, hy))) continue
      const under = [], round_ = []; for (const [a, b] of [[-.5, -.5], [.5, -.5], [-.5, .5], [.5, .5]]) { const q = at(a * w, b * d, low); under.push(len(q) - R(body) - land(body, q).h) }
      for (const [a, b] of [[0, -.5], [0, .5], [-.5, 0], [.5, 0]]) round_.push(above_(at(a * w + Math.sign(a), b * d + Math.sign(b), hy), 2))
      houses.all++; const air = Math.max(...under)
      if (air > .3) { houses.floating++; houses.worst.push([round(air), ...spot(at(0, 0, hy))]) }
      if (Math.min(...round_) > .5) houses.buried++
      if (listed.length < 20) continue // a single one stands for the whole town
      const door = at(0, -d / 2 - 1.2, hy), step = above_(door, 2); doors.all++; entries.push(door)
      if (step > .5) doors.under++; else if (step < -.6) doors.over++; else if ((W.civGap(add(door, unit(door), Math.max(step, 0) + 1), body, 1)?.gap ?? 1) < .3) { doors.shut++; continue } else continue
      doors.worst.push([round(step), ...spot(door)])
    }
    const ways = rows('way'), grid = new Map(), cell = (X, Z) => Math.floor(X / 4) * 65536 + Math.floor(Z / 4)
    if (ways.some(v => v[7] & 1)) ways.forEach((v, i) => { const n = Math.max(1, Math.ceil(Math.hypot(v[3] - v[0], v[5] - v[2]))); for (let k = 0; k <= n; k++) { const t = k / n, q = [v[0] + (v[3] - v[0]) * t, v[1] + (v[4] - v[1]) * t, v[2] + (v[5] - v[2]) * t, v[6] / 2, i], c = cell(q[0], q[2]); grid.has(c) ? grid.get(c).push(q) : grid.set(c, [q]) } })
    const flights = ways.map((v, i) => [v, i]).filter(([v]) => v[7] & 1), every = Math.max(1, Math.floor(flights.length / 4000))
    for (let f = 0; f < flights.length; f += every) {
      const [v, i] = flights[f], run = Math.hypot(v[3] - v[0], v[5] - v[2]), way = Math.atan2(Math.abs(v[4] - v[1]), run) / rad; if (!mine(world(v[0], v[1], v[2]))) continue
      stairs.all++; if (way > 35) { stairs.steep++; if (way > stairs.steepest) stairs.steepest = round(way, 10) }
      for (const [X, Y, Z, s] of [[v[0], v[1], v[2], -1], [v[3], v[4], v[5], 1]]) { // an end that meets no other way must meet the ground or a floor
        let met = false; for (let a = -1; a < 2 && !met; a++) for (let b = -1; b < 2 && !met; b++) met = (grid.get(cell(X + 4 * a, Z + 4 * b)) ?? []).some(q => q[4] !== i && Math.abs(q[1] - Y) < .6 && Math.hypot(q[0] - X, q[2] - Z) < q[3] + 1)
        if (met || run < .1) continue
        const end = world(X + s * (v[3] - v[0]) / run, Y, Z + s * (v[5] - v[2]) / run), step = above_(end, 2); stairs.ends++
        if (step < -.6) stairs.air++; else if (step > .6) stairs.ground++; else continue
        stairs.worst.push([round(step), ...spot(end)])
      }
    }
    for (const l of read('air/flights.tab').split('\n')) { const [k, X, Y, Z] = l.split(' '); if (k !== 'pad') continue
      const at = world(+X, +Y, -Z); if (!mine(at)) continue // z runs to the south in this file
      const u = unit(at), ring = [5, 9].flatMap(r => Array.from({length: 8}, (_, k) => above_(add(at, turned(u, k * .7854), r), 2))).sort((a, b) => a - b), level = ring[8], roof = (W.civWay(add(at, u, 12), body, u, 60) ?? 60) < 60; pads.all++ // round it: a craft may stand on it
      if (Math.abs(level) > .5) pads.off++; else if (ring[12] - ring[4] > 1) pads.tilted++; else if (!roof) continue; if (roof) pads.roof++
      pads.worst.push([round(level), ...spot(at)])
    }
    for (const l of read('berths.tsv').split('\n').slice(1)) { const v = l.split('\t').map(Number); if (v.length < 15) continue
      const u = unit([v[4], v[5], v[6]]), at = u.map(k => k * (R(body) + SEA)), quay = unit([v[10], v[11], v[12]]); if (!mine(at)) continue
      berths.all++; const dry = !land(body, at).wet, reach = Array.from({length: 24}, (_, k) => above_(add(at, quay, k + 1), 6)).some(h => h > .3 && h < 5.5); if (dry) berths.dry++; if (!reach) berths.far++; if (dry || !reach) berths.worst.push(spot(at))
    }
  }
  for (const [n, d] of Object.entries({doors, stairs, pads, berths})) if (d.all) { d.worst = d.worst.sort((a, b) => Math.abs(b[0]) - Math.abs(a[0])).slice(0, 5); found[n] = d }
  if (houses.all) { houses.worst = houses.worst.sort((a, b) => b[0] - a[0]).slice(0, 5); found.houses = houses }
  // 4. The large pictures: at the hour whose sun stands 35 degrees high, and at night
  const hour = (sun, up) => { let best = 20000, off = 99; for (let k = 0; k < 4000; k++) for (const s of [1, -1]) { const t = 945571 + s * k * 30, high = Math.max(...directions(position(body, t)).map(d => dot(d, up))), e = Math.abs(Math.asin(Math.max(-1, Math.min(1, high))) / rad - sun); if (e < off - .01) { off = e; best = t } if (off < 1.5) return best } return best }
  const day = hour(35, up), night = hour(-20, up), from = unit(add(m(site.eye), up, -dot(m(site.eye), up)).map((v, i) => v - add(centre, up, -dot(centre, up))[i])), back = Number.isFinite(from[0]) ? from : E
  const clear = eye => { if (!solid(body)) return eye; const u = unit(eye), h = len(eye) - R(body), g = land(body, eye).h; return h < g + 3 ? u.map(v => v * (R(body) + g + 3)) : eye }
  const far = (d, down) => clear(add(add(centre, back, d * Math.cos(down * rad)), up, d * Math.sin(down * rad)))
  const large = (name, eye, to, t) => { const u = unit(eye); camera(name, eye, aimed(eye, to, u), u, t, 1920, 1080, .55) }
  const size = site.floats ? Math.max(1, Math.min(20, (site.radius ?? 1000) / 1500)) : 1
  large('2km-day', far(2000 * size, 25), centre, day); const near = [200, 300, 450, 700, 1000, 1500].map(d => far(d * size, 22)).find(q => (W.civWay(q, body, unit(add(centre, q, -1)), 80) ?? 80) >= 80 && !W.civFault(body, q, q => 99, false)) ?? m(site.eye); large('200m-day', near, centre, day); large('200m-night', near, centre, night)
  // where it ends: the nearest way out over dry land, seen from 45 m outside, 9 m up
  let edge = null
  if (town && solid(body)) for (let k = 0; k < 16; k++) for (let d = 0, empty = -99; d < Math.min(2500, edge?.d ?? 1e9); d += 15) {
    const q = spread(d * Math.cos(k * .3927), d * Math.sin(k * .3927)), l = land(body, q), at = q.map(v => v * (R(body) + l.h + 2)); if (l.wet) { if (empty > 0) empty = 0; continue }
    if ((town.nearest(at, 30)?.gap ?? 30) < 30 || (W.civWay(at, body, q, 40) ?? 40) < 40 || room(at) < 350) empty = 0; else if (++empty === 3) { edge = {d, k, at}; break }
  }
  found.edge = edge && edge.d
  { const at = edge?.at ?? far(60, 8), u = unit(at), h = Math.max(land(body, at).h, 0); large('edge-day', solid(body) ? u.map(v => v * (R(body) + h + 9)) : at, centre, day) }
  { const u = unit(foot); for (const [n, t] of [['ground-day', hour(35, u)], ['ground-night', hour(-20, u)]]) { let f = turned(u, 0), best = -1; for (let k = 0; k < 16; k++) { const d = turned(u, k * .3927), w = (W.civWay(foot, body, d, 60) ?? 60) + 12 * dot(d, unit(add(centre, foot, -1))); if (w > best) { best = w; f = d } } large(n, foot, add(foot, add(f, u, -.06), 10), t) } }
  // 5. Wild trees that stop a body, those in a street, a wall or a doorway first: sixteen of them, seen from 5 m
  if (body === 0 && !site.floats) {
    const middle = unit(town ? centre : found.arrival.at), at = trunksNear(middle.map(v => v * (R(0) + land(0, middle).h)), town ? Math.min(400, town.radius) : 60).filter(q => q.height > 3 && (!town || mine(q.base))), t = hour(35, up), seen = []
    for (const q of at) { const chest = add(q.base, q.up, 1.5), floor_ = W.civOver(body, chest); q.stray = entries.some(e => len(add(e, q.base, -1)) < 1 + q.girth) ? 'door' : (W.civGap(chest, body, 2)?.gap ?? 2) < q.girth ? 'wall' : Math.abs(1.5 - floor_) < .5 ? 'street' : null }
    const strays = at.filter(q => q.stray).slice(0, 8), rest = at.filter(q => !q.stray), few = rest.filter((_, k) => k % Math.ceil(rest.length / (16 - strays.length)) === 0)
    for (const {base, up: u, height, girth, stray} of [...strays, ...few]) {
      const chest = add(base, u, 1.6), way = Array.from({length: 8}, (_, k) => turned(u, k * .7854)).find(d => { const eye = add(chest, d, 5); return (W.civWay(chest, body, d, 6) ?? 6) >= 6 && land(0, eye).h < len(eye) - R(0) - .8 }); if (!way) continue
      camera(`trunk-${String(seen.length).padStart(2, '0')}`, add(chest, way, 5), way.map(v => -v), u, t, 64, 64, .16); seen.push({at: spot(base), height: round(height), girth: round(girth), stray})
    }
    if (seen.length) found.trunks = {all: at.length, strays: at.filter(q => q.stray).length, seen}
  }
  // 6. Every spot of the menu entry, as a player arrives there: how high over the ground, and what stands before the eye
  { const seen = []; for (const o of [{eye: m(site.eye), aim: m(site.aim)}, ...(site.days ?? [])]) {
    const v = visit({...site, days: null, eye: o.eye.map(v => v * 1e-6), aim: o.aim.map(v => v * 1e-6)}, F.bodies[body], 0, n => site.floats ? -1 : surfaceHeight(body, ...n, null, 0)), at = v.eye.map((q, i) => (q - F.bodies[body].pos[i]) * 1e6), u = unit(at)
    camera(`view-${String(seen.length).padStart(3, '0')}`, at, unit(v.aim.map((q, i) => q - v.eye[i])), u, hour(35, u), 64, 36, .55); seen.push({at: spot(at), over: site.floats || !solid(body) ? null : round(len(at) - R(body) - land(body, at).h)})
  } found.views = seen }
  // 7. The shore nearest to the arrival: sixteen lines across it, 8 m apart, each seen from above by day. Lines over quays and floors are left out
  if (body === 0 && !site.floats) {
    const over = q => land(0, q).h - SEA, start = found.arrival.at, u = unit(start), dry = over(start) > 0, on = (at, way, d) => { const q = unit(add(at, way, d)); return q.map(v => v * (R(0) + SEA)) }
    const meet = (at, way, from, to, step) => { for (let d = from; Math.abs(d - from) < Math.abs(to - from); d += step) if (over(on(at, way, d)) > 0 !== over(on(at, way, d + step)) > 0) { let a = d, b = d + step; for (let i = 0; i < 12; i++) { const c = (a + b) / 2; if (over(on(at, way, c)) > 0 === over(on(at, way, a)) > 0) a = c; else b = c } return a } return null }
    let best = null; for (let k = 0; k < 32; k++) { const way = turned(u, k * .19635), d = meet(start, way, 0, Math.min(400, best?.d ?? 400), 2); if (d !== null && Math.abs(land(0, on(start, way, d + (dry ? 3 : -3))).h - SEA) < 40) best = {d, at: on(start, way, d)} }
    if (best) {
      const v = unit(best.at); let inland = [0, 0, 0]; for (let k = 0; k < 16; k++) { const w = turned(v, k * .3927); inland = add(inland, w, over(on(best.at, w, 8)) > 0 ? 1 : -1) }
      inland = unit(inland); const along = cross(v, inland), t = hour(35, v); found.shore = []
      for (let k = -8; Number.isFinite(along[0]) && k < 8; k++) {
        const from = on(best.at, along, 8 * k), near = [meet(from, inland, 0, 60, 1), meet(from, inland, 0, -60, -1)].filter(d => d !== null).sort((a, b) => Math.abs(a) - Math.abs(b))[0]; if (near === undefined) continue
        const line = on(from, inland, near), ground = d => { const q = unit(add(line, inland, d)); return q.map(m => m * (R(0) + land(0, q).h)) }; if (over(ground(3)) <= 0 || [1, 4, 9].some(d => Math.abs(above_(ground(d), 30)) > .5)) continue
        const mid = ground(10), eye = add(mid, unit(mid), 40), name = `shore-${String(found.shore.length).padStart(2, '0')}`; found.shore.push({line, inland}); camera(name, eye, unit(mid).map(m => -m), cross(unit(mid), inland), t, 160, 16, .05)
      }
    }
  }
  found.cameras = cameras
  writeFileSync(`${out}/${id}.json`, JSON.stringify(found)); process.stdout.write('DONE ' + id + '\n')
}
process.exit(0)
