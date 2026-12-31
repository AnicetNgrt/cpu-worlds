// For ever, as the service cpuw-warm: keeps the drawing VMs warm. After 100 minutes without anybody they had read the towns from their disks again, and the next player got
// 0.2 to 1.7 pictures per second and waited up to 10.7 s. So while nobody flies, a test player visits every place in the list of the page, on the version that LINK leads to and on
// the version that `turn back` would lead to, one round after the other. It turns round once at each, because a VM mostly gets the same part of the picture. It leaves within half a second after a real player came, on both, and comes back a minute after the last one left.
// It goes past the router straight to the gateway, so its name is always WARM: follow, guard, alarm and game.mjs do not count it. ~/cpuw/warm.jsonl tells what each round was like
// Which VM drew at which place is in ~/cpuw/drawn.jsonl, and in a round's line how many places each VM has not drawn since its program began. One that joined the players' version at
// 04:52 had seen few towns: in a visit at 05:06 it owed the most strips, and a picture took 6 s
//   warm.mjs once SLOT  before a version opens: three players share the places of the page, then one goes again to each that some VM has not drawn. Says which are still missing
//   warm.mjs LINK       ~/cpuw/warm-off, a file with `live`, `back` or both, sends it away from there until the file is gone
import {appendFileSync, readFileSync} from 'node:fs';
import {TURN, browser} from './browser.mjs';
import {HOME, WARM} from './remote.mjs';
import {SLOTS, back, flying, health, read, serving, url} from './game.mjs';

const LINK = process.argv[2] ?? 'link', REST = 60000, PAUSE = 120000, ASK = 250, ROUND = 2 * Math.PI / TURN * 1000; // ms
const sleep = ms => new Promise(r => setTimeout(r, ms)), say = what => appendFileSync(HOME + '/warm.jsonl', JSON.stringify({at: new Date().toISOString().slice(0, 19) + 'Z', ...what}) + '\n');
// Where each drawing VM of a slot has drawn. A gateway that deals out small pieces says how busy each VM was in the last second (`load`): the first looks still tell of the place before.
// At one that hands out strips a VM works at the moment of a look, or its last answer took another time than at the look before
async function noting(slot, version, place, act) {
  const drew = new Set, last = new Map, begun = Date.now(); let on = true;
  const works = n => n.load === undefined ? n.queue || last.has(n.id) && last.get(n.id) !== n.delayMs : n.load > .1 && Date.now() - begun > 1500;
  const eyes = (async () => { for (; on; await sleep(200)) for (const n of (await health(slot).catch(() => ({nodes: []}))).nodes) { if (works(n)) drew.add(n.id); last.set(n.id, n.delayMs); } })();
  try { await act(); } finally { on = false; await eyes; appendFileSync(HOME + '/drawn.jsonl', JSON.stringify({at: Math.floor(Date.now() / 1000), slot, version, place, machines: [...drew].sort((a, b) => a - b)}) + '\n'); }
}
appendFileSync(HOME + '/drawn.jsonl', '');
// machine: the places of the list that it has not drawn since its program began. What it drew before a new start is lost
export function missing(slot, places) {
  const {version} = read(slot), {at, machines} = JSON.parse(readFileSync(HOME + '/machines-now.json', 'utf8')), now = Date.parse(at) / 1000, lacks = {};
  const lines = readFileSync(HOME + '/drawn.jsonl', 'utf8').trim().split('\n').slice(-3000).map(l => JSON.parse(l)).filter(l => l.slot === slot && l.version === version);
  for (const m of machines.filter(m => m.slot === slot && m.role === 'drawing')) {
    const has = new Set(lines.filter(l => l.at > now - (m.worker_s ?? 0) && l.machines.includes(m.machine)).map(l => l.place));
    lacks[m.machine] = places.filter(p => !has.has(p));
  }
  return lacks;
}
const LIST = "[...(window.perihelion ? window : frames[0]).document.querySelectorAll('#newPlaces button[data-site]')].map(b => b.dataset.site)";
async function comes(chrome, slot, is = () => {}) {
  const player = await chrome.player(url(slot), WARM.name);
  is(player); // whoever sends it away can close its page from here on
  await player.pictures(1, 60);
  // A player gets 12 VMs. This one asks for all, in the menu of the page, so that none stays cold
  await player.ask("(()=>{const e=(window.perihelion ? window : frames[0]).document.getElementById('vmMin');e.value=e.max;e.dispatchEvent(new Event('input'))})()");
  return player;
}
async function stands(player, slot, version, place) {
  const shown = () => player.ask('GAME.stats().displayed');
  await noting(slot, version, place, async () => { await player.visit(place, 1000); await player.pictures(await shown() + 3, 30); await player.hold('ArrowRight', ROUND); await player.pictures(await shown() + 1, 30); });
}
async function once(slot, players = 3) {
  const {version} = read(slot), begun = Date.now(), chrome = await browser(url(slot)), missed = [];
  try {
    const all = await Promise.all(Array.from({length: players}, () => comes(chrome, slot))), list = await all[0].ask(LIST), left = [...list];
    const go = async player => { for (let place; (place = left.shift()); ) await stands(player, slot, version, place).catch(() => missed.push(place)); };
    await Promise.all(all.map(go));
    await Promise.all(all.slice(1).map(p => p.close()));
    left.push(...list.filter(p => Object.values(missing(slot, [p])).some(l => l.length)));
    const again = left.length;
    await go(all[0]);
    console.log(JSON.stringify({slot, version, places: list.length, again, seconds: Math.round((Date.now() - begun) / 1000), missed, not_drawn: Object.fromEntries(Object.entries(missing(slot, list)).filter(([, l]) => l.length))}));
    await all[0].close();
  } finally { chrome.close(); }
}

let live = null, busy = Date.now(); // the slot of the players, and when the last of them was seen
const off = which => { try { return readFileSync(HOME + '/warm-off', 'utf8').includes(which); } catch { return false; } };
const quiet = which => typeof live === 'number' && Date.now() - busy > REST && !off(which);
const here = new Map; // live or back: how to send the test player away from there at once

async function watch() {
  let seen = false;
  for (let k = 0; ; k++, await sleep(ASK)) try {
    if (k % 12 === 0) live = await serving(LINK);
    // Twice in a row: for an instant the gateway counts a test player that leaves, but no longer names it. Taken for a real one, it once ended the round on the way back too
    const was = seen; seen = typeof live !== 'number' || flying(await health(live)) > 0;
    if (seen && was) busy = Date.now();
    for (const [which, leave] of here) if (!quiet(which)) leave();
  } catch (e) { busy = Date.now(); for (const leave of here.values()) leave(); console.error(e.message); }
}

async function round(slot, which) {
  const {version} = read(slot), begun = Date.now(), chrome = await browser(url(slot));
  let gone = false, player = null, list = [], places = 0, slowest = [0, null], why = null;
  const missed = [], leave = () => { if (gone) return; gone = true; player?.close().catch(() => {}); setTimeout(() => chrome.close(), 300); }; // a page that is closed gives its spot back, a broken line keeps it
  here.set(which, leave);
  try {
    if (!quiet(which)) return;
    await comes(chrome, slot, p => { player = p; });
    list = await player.ask(LIST);
    for (const place of list) {
      if (read(slot)?.version !== version || which === 'live' && live !== slot) break; // the players went to another version meanwhile
      const at = Date.now();
      try { await stands(player, slot, version, place); places++; }
      catch (e) { if (gone) return; missed.push(place); if (missed.length > 3) throw e; }
      if (Date.now() - at > slowest[0]) slowest = [Date.now() - at, place];
    }
  } catch (e) { if (!gone) why = e.message.slice(0, 200); }
  finally { const sent = gone, not_drawn = list.length && read(slot)?.version === version ? Object.fromEntries(Object.entries(missing(slot, list)).map(([m, l]) => [m, l.length]).filter(([, n]) => n)) : {}; leave(); here.delete(which); say({which, slot, version, places, seconds: Math.round((Date.now() - begun) / 1000), slowest_ms: slowest[0], slowest: slowest[1], ...(missed.length ? {missed} : {}), ...(Object.keys(not_drawn).length ? {not_drawn} : {}), ...(sent ? {left: 'somebody came, or warm-off'} : {}), ...(why ? {why} : {})}); }
}

async function keep(which) {
  for (;; await sleep(1000)) {
    if (!quiet(which)) continue;
    const slot = which === 'live' ? live : await back(LINK).catch(() => null);
    if (!SLOTS.includes(slot) || which === 'back' && read(slot)?.through) { await sleep(10000); continue; }
    await round(slot, which).catch(e => say({which, why: e.message.slice(0, 200)}));
    for (const end = Date.now() + PAUSE; Date.now() < end && quiet(which); ) await sleep(1000);
  }
}
if (process.argv[2] === 'once') { await once(+process.argv[3]); process.exit(0); }
if (process.argv[1] === import.meta.filename) { watch(); keep('live'); keep('back'); }
