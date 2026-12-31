// The ground that towns were built on, for a world whose land changed under them (PERI_GLACIA_TOWNS, read by game/scene/render/glacia.hpp): how much higher it was, one number for every 2 m in a square of 2 km round each town.
// node town_ground.mjs measure OUT TOWN...            with the settings of one version in the environment and GAME = its folder, once for the version of the towns and once for the new one
// node town_ground.mjs join BEFORE AFTER FILE TOWN... the difference of both, falling to 0 over the last 200 m
import {readFileSync, writeFileSync} from 'node:fs'
const N = 1024, STEP = 2, RIM = 200, R = 11e6, [mode, ...a] = process.argv.slice(2)
if (mode === 'measure') {
  const [out, ...towns] = a, S = process.env.GAME + '/server', {find} = await import(S + '/sites.mjs'), {surfaceHeight} = await import(S + '/surface.mjs')
  for (const id of towns) {
    const site = find(id), l = Math.hypot(...site.eye), c = site.eye.map(v => v / l), k = Math.hypot(c[0], c[2]), e = [c[2] / k, 0, -c[0] / k], n = [c[1] * e[2], c[2] * e[0] - c[0] * e[2], -c[1] * e[0]], high = new Float64Array(N * N + 3)
    high.set(c)
    for (let j = 0; j < N; j++) for (let i = 0; i < N; i++) {
      const u = (i - N / 2) * STEP / R, v = (j - N / 2) * STEP / R, q = c.map((w, s) => w + e[s] * u + n[s] * v), m = Math.hypot(...q)
      high[3 + j * N + i] = surfaceHeight(site.body, q[0] / m, q[1] / m, q[2] / m, {}, 0) * 1e6
    }
    writeFileSync(`${out}/${id}.high`, new Uint8Array(high.buffer))
  }
  process.exit(0)
}
const [before, after, file, ...towns] = a, words = 32 + towns.length * (8 + N * N), data = new ArrayBuffer(words * 4), all = new Uint32Array(data), read = p => { const b = readFileSync(p); return new Float64Array(b.buffer.slice(b.byteOffset, b.byteOffset + b.length)) }
towns.forEach((id, t) => {
  const old = read(`${before}/${id}.high`), now = read(`${after}/${id}.high`), at = 32 + t * (8 + N * N), rise = new Float32Array(data, (at + 8) * 4, N * N), want = new Float64Array(N * N)
  new Float64Array(data, at * 4, 3).set(now.subarray(0, 3)); let most = 0
  for (let j = 0; j < N; j++) for (let i = 0; i < N; i++) {
    const s = Math.min(1, Math.max(0, (N / 2 - 2 - Math.max(Math.abs(i - N / 2), Math.abs(j - N / 2))) * STEP / RIM)), d = old[3 + j * N + i] - now[3 + j * N + i]
    most = Math.max(most, Math.abs(d)); want[j * N + i] = d * s * s * (3 - 2 * s)
  }
  rise.set(want)       // the game lays a smooth sheet over these numbers: they are chosen so that it goes through the heights
  for (let round = 0; round < 6; round++) {
    const had = rise.slice(), row = (i, j) => .125 * (had[j * N + i - 1] + had[j * N + i + 1]) + .75 * had[j * N + i]
    for (let j = 1; j < N - 1; j++) for (let i = 1; i < N - 1; i++) rise[j * N + i] = had[j * N + i] + want[j * N + i] - (.125 * (row(i, j - 1) + row(i, j + 1)) + .75 * row(i, j))
  }
  console.log(id, 'the ground was at most', most.toFixed(2), 'm higher or lower')
})
let sum = 0x811c9dc5; for (let k = 32; k < words; k++) sum = Math.imul(sum ^ all[k], 0x01000193) >>> 0
all.set([0x54414c47, 1, towns.length, N, STEP, words, sum]); writeFileSync(file, new Uint8Array(data))
