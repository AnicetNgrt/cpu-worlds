// For ever, as the service cpuw-refill: brings the players' version and the one behind it back to FULL drawing VMs, so the game lasts through hours without anybody of us.
// The VMs come from "spares" in ~/cpuw/machines.json: on our network, with the data, tested under load and for slow memory (see platform/deploy/banks), and drawing for nobody.
// One at a time, the players' version first. Each is tested again, loads, and sees every town at the spare gateway, with a test player of its own, before it joins (see refill in game.mjs).
// It waits while somebody tests a version at the spare gateway, and joins only while no person flies. What it did is in ~/cpuw/exchanges.jsonl
//   refill.mjs        for ever
//   refill.mjs SLOT   once
import {statSync, readFileSync} from 'node:fs';
import {TURN, browser} from './browser.mjs';
import {HOME} from './remote.mjs';
import {ENOUGH, SLOTS, back, judged, read, refill, say, serving} from './game.mjs';

const FULL = 14, BAD = 2 * 36e5, TEST = 36e5, LINK = 'link'; // ms: how long a spare that failed is left alone, and how long a test may keep the spare gateway
const sleep = ms => new Promise(r => setTimeout(r, ms)), book = () => JSON.parse(readFileSync(HOME + '/machines.json', 'utf8'));
const machine = a => book().workers.indexOf(a) + 2, failed = new Map;

async function tour(url) {
  const chrome = await browser(url);
  try {
    const player = await chrome.player(url, 'cpuw-refill'), shown = () => player.ask('GAME.stats().displayed');
    await player.pictures(1, 120); // one VM alone draws all of it
    const list = await player.ask("[...(window.perihelion ? window : frames[0]).document.querySelectorAll('#newPlaces button[data-site]')].map(b => b.dataset.site)");
    const visit = async place => { await player.visit(place, 1000); await player.pictures(await shown() + 3, 60); await player.hold('ArrowRight', 2 * Math.PI / TURN * 1000); await player.pictures(await shown() + 1, 60); };
    let left = list;
    for (let n = 0; n < 2 && left.length; n++) { const missed = []; for (const place of left) await visit(place).catch(() => missed.push(place)); left = missed; }
    if (left.length) throw Error('Not seen: ' + left.join(', '));
    return list;
  } finally { chrome.close(); }
}
const tested = () => SLOTS.some(s => read(s)?.through && Date.now() - statSync(`${HOME}/slot${s}.json`).mtimeMs < TEST);
async function fill(slot, set) {
  const {version, banks} = read(slot), begun = Date.now(), used = new Set(SLOTS.flatMap(s => read(s)?.banks ?? []));
  const free = (book().spares ?? []).filter(a => !used.has(a) && !(Date.now() - failed.get(a) < BAD));
  const {good, bad} = free.length ? await judged(free) : {good: [], bad: []};
  for (const a of bad) failed.set(a, Date.now());
  if (!good.length) { say({[banks.length < ENOUGH ? 'ALARM' : 'NOTE']: 'no spare', set, version, has: banks.length, wants: FULL, tried: free.map(machine)}); return false; }
  const a = good[0];
  try { await refill(slot, a, tour); say({joined: machine(a), set, version, has: read(slot).banks.length, seconds: Math.round((Date.now() - begun) / 1000)}); }
  catch (e) { failed.set(a, Date.now()); say({not_joined: machine(a), set, version, why: e.message.slice(0, 300)}); }
  return true;
}
if (process.argv[2]) { await fill(+process.argv[2], 'by hand'); process.exit(0); }
for (let quiet = 0; ; await sleep(60000)) try {
  const live = await serving(LINK);
  if (!SLOTS.includes(live) || tested()) continue;
  const behind = await back(LINK).catch(() => null), short = [[live, 'live'], [behind, 'behind']].find(([s]) => s !== null && !read(s).through && read(s).banks.length < FULL);
  if (short && Date.now() > quiet && !await fill(...short)) quiet = Date.now() + 30 * 60000; // said again in half an hour
} catch (e) { console.error(e.message); }
