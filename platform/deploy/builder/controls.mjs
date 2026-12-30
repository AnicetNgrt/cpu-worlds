// Does a version still fly as before? One test player stands, walks, turns, climbs, stops, rides in the cable car and gets out of it again.
//   controls.mjs URL      one line of JSON: for each step the pictures per second, the longest gap and what the player did, and `wrong`: what does not fit
// The page itself measures from the key to the first picture that contains it.
import {browser} from './browser.mjs';
import {on} from './remote.mjs';

const url = process.argv[2], front = new URL(url).hostname, sleep = ms => new Promise(r => setTimeout(r, ms)), PLACE = 'garden-town', TURN = 1.45; // radians per second, as in game/server/flight.mjs
const busy = async () => { const v = (await on(front, `grep '^cpu ' /proc/stat`)).split(/ +/).slice(1, 9).map(Number); return {all: v.reduce((a, b) => a + b), idle: v[3] + v[4]}; };
const cores = +await on(front, 'nproc'), chrome = await browser(url), found = {}, wrong = [], round = (v, n = 2) => v == null ? null : +v.toFixed(n);
const len = v => Math.hypot(...v), metres = (a, b) => 1e6 * len(a.pos.map((v, i) => v - b.pos[i])), angle = (a, b) => Math.acos(Math.min(1, a.forward.reduce((s, v, i) => s + v * b.forward[i], 0)));
try {
  const player = await chrome.player(url, 'controls');
  await player.pictures(2, 60);
  const now = () => player.ask('(()=>{const c=GAME.current();return {pos:c.pos,forward:c.forward,mode:c.mode,t:performance.now(),n:GAME.stats().displayed}})()');
  const step = async (name, act) => {
    const a = await now(), was = await busy();
    await act();
    const b = await now(), is = await busy(), seen = await player.ask(`(()=>{const at=GAME.samples(${a.t}).map(x=>x.at).filter(x=>x<=${b.t});let gap=0;[${a.t},...at,${b.t}].reduce((p,q)=>(gap=Math.max(gap,q-p),q));return {gap,keys:GAME.inputs(${a.t}).map(x=>x.latency).filter(Number.isFinite)}})()`);
    const keys = seen.keys.sort((x, y) => x - y);
    found[name] = {pictures_per_second: round((b.n - a.n) / (b.t - a.t) * 1000), gap_s: round(seen.gap / 1000), key_to_picture_ms: round(keys[keys.length >> 1], 0), metres: round(metres(a, b)), radians: round(angle(a, b)), mode: b.mode, gateway_cores: round(cores * (1 - (is.idle - was.idle) / (is.all - was.all)))};
    return found[name];
  };
  const must = (what, fits) => { if (!fits) wrong.push(what); };
  await player.visit(PLACE);
  await sleep(2000);
  must('stands still', (await step('rest', () => sleep(8000))).metres < .1);
  must('walks', (await step('walk', () => player.hold('KeyW', 5000))).metres > 1);
  await sleep(4000);
  must('stops', (await step('after the walk', () => sleep(3000))).metres < .2);
  const turned = await step('turn', async () => { await player.hold('ArrowRight', 1000); await sleep(1500); });
  must('turns as far as the key was held', Math.abs(turned.radians - TURN) < .35);
  must('climbs', (await step('climb', () => player.hold('Space', 4000))).metres > 1);
  await sleep(4000);
  must('stops in the air', (await step('after the climb', () => sleep(3000))).metres < .5);
  await player.ask(`(()=>{(window.perihelion ? window : frames[0]).document.querySelector('[data-cable="climber"]').click()})()`);
  for (const end = Date.now() + 90000; (await now()).mode !== 'cabin' && Date.now() < end;) await sleep(500);
  must('gets into the cable car', (await step('ride', () => sleep(8000))).mode === 'cabin');
  must('gets out again and flies to a place', (await step('leave', async () => { await player.visit(PLACE); for (const end = Date.now() + 120000; (await now()).mode !== 'habitat' && Date.now() < end;) await sleep(500); })).mode === 'habitat');
  await sleep(3000);
  must('stands at the place again', (await step('back', () => sleep(4000))).metres < .1);
  if (player.errors.length) wrong.push('page: ' + player.errors[0].slice(0, 200));
} catch (e) { wrong.push(e.message); } finally { chrome.close(); }
console.log(JSON.stringify({wrong, ...found}));
