// For ever, as the service cpuw-follow: watches the version that LINK leads to, whichever slot it is in, once a second. Sends everybody back when most of those who fly
// suffer: no whole picture for 30 s, or fewer than LEAST per second for a minute, and leaving out the slow drawing VMs did not help. One slow player among several moves nobody. Also when the gateway is silent or fewer than
// FEW drawing VMs are left, see dip.mjs. Back is the version before if it still draws, otherwise the old game. Tests are written down like everybody else, but move nobody. What it sees is in ~/cpuw/first-LINK.log, without names
//   follow.mjs LINK LEAST
import {execFileSync} from 'node:child_process'; import {appendFileSync, readFileSync} from 'node:fs';
import {look} from './alarm.mjs'; import {dip, rest} from './dip.mjs'; import {back as behind} from './game.mjs'; import {WARM, robot} from './remote.mjs';
const H = process.env.HOME + '/cpuw', LINK = process.argv[2] ?? 'link', LEAST = +(process.argv[3] ?? .6), LOG = H + `/first-${LINK}.log`;
const say = (...a) => { const l = new Date().toISOString().slice(11, 19) + ' ' + a.map(x => typeof x === 'string' ? x : JSON.stringify(x)).join(' '); console.log(l); appendFileSync(LOG, l + '\n'); };
const sleep = ms => new Promise(r => setTimeout(r, ms)), get = u => fetch(u, {signal: AbortSignal.timeout(4000)}).then(r => r.json()), health = s => get(`http://10.88.0.2:${8101 + s}/health`);
const route = () => LINK === 'test' ? readFileSync(H + '/test-route', 'utf8') : execFileSync('ssh', ['-i', process.env.HOME + '/.ssh/cpuw', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=4', 'user@10.88.0.4', 'cat cpuw/route'], {timeout: 8000}).toString();
const version = s => { try { return JSON.parse(readFileSync(`${H}/slot${s}.json`, 'utf8')).version; } catch { return null; } };
const lost = h => h.drawing?.lost ?? h.sharing?.poly?.guard?.deaths ?? 0; // a dealer of tiles counts them itself, versions before it in the guard
const draws = h => h.nodes.length, there = () => behind(LINK).then(s => s === tired?.slot ? 0 : health(s).then(draws)).catch(() => 0); // how many VMs could draw for them on the version before
let tired = null; // the slot that lost its players for want of VMs, until it has rested
let slot = null, low = dip(), deaths = 0, tried = 0, eased = 0, seen = new Map;
async function back(why, slow, ways = slow ? ['back'] : ['back', 'live']) { // who only gets slow pictures never goes to a version with fewer VMs, or to the old game
  say('ALL BACK', why);
  for (const to of ways) try { say(execFileSync('node', [import.meta.dirname + '/game.mjs', 'turn', to, LINK, why, slow ? 'slow' : 'true'], {timeout: 30000}).toString().trim()); break; } catch (e) { say(e.message.slice(-300)); }
  slot = null;
}
// Under one picture per second for a minute, or 5 s without a whole one, for anybody: first the VMs that hold them up go. True if some went, and the players get another minute
const lighten = () => { try { const n = +execFileSync('node', [import.meta.dirname + '/game.mjs', 'lighten', LINK], {timeout: 30000}).toString().trim().split('\n').at(-1); say('SLOW VMs LEFT OUT', n); return n > 0; } catch (e) { say(e.message.slice(-300)); return false; } };
for (let k = 0; ; k++) {
  const t = Date.now();
  if (k % 3 === 0 || slot === null) try {
    const m = route().match(/^tcp \S+ 810([123])$/m), now = m ? +m[1] - 1 : 'live';
    if (now !== slot) { say('the link leads to', now, version(now) ?? 'the old game', {vms: now === 'live' ? 0 : (await health(now)).nodes.length}); slot = now; low = dip(); deaths = now === 'live' ? 0 : lost(await health(now)); seen = new Map; }
  } catch (e) { say('router:', e.message.slice(0, 120)); }
  if (slot === 'live' || slot === null) { await sleep(3000); continue; }
  if (tired && (tired.version !== version(tired.slot) || tired.over(await health(tired.slot).then(draws, () => 0), t))) tired = null;
  let h; try { h = await health(slot); } catch (e) { say('gateway:', e.message); }
  const {alarm, to} = await low(h ? draws(h) : null, there, t);
  if (alarm) { say('ALARM', alarm); appendFileSync(H + '/alarms.jsonl', JSON.stringify({at: new Date(t).toISOString().slice(0, 19) + 'Z', version: version(slot), ...alarm}) + '\n'); }
  if (to) { tired = {slot, version: version(slot), over: rest()}; await back(h ? `only ${draws(h)} drawing VMs left` : 'the gateway does not answer', false, [to]); continue; }
  if (h) {
    h.streams = h.streams.filter(s => s.player !== WARM.player);
    let flying = 0, waiting = 0, slow = 0, poor = false, why = ''; const now = [];
    for (const s of h.streams) if (!seen.has(s.player)) { seen.set(s.player, {came: t, first: null, fps: [], gap: 0, test: robot(s)}); say(robot(s) ? 'NEW TEST' : 'NEW PLAYER', s.player, {streams: h.streams.length}); }
    for (const [id, p] of seen) {
      const s = h.streams.find(s => s.player === id);
      if (!s) { if (p.here) { p.here = 0; p.fps = []; say(id, 'pauses or left'); } continue; }
      if (!p.here) { p.here = t; say(id, 'flies'); }
      if (p.first === null && s.sinceShown !== null) { p.first = t - s.sinceShown - p.came; say(id, 'first whole picture after about', p.first, 'ms'); }
      if (s.sinceShown !== null) p.blank = null; else p.blank ??= t; // a page that was loaded again begins to wait again
      const waits = s.sinceShown ?? t - p.blank;
      if (s.client?.fps !== undefined) p.fps.push(s.client.fps); p.gap = Math.max(p.gap, waits);
      now.push({here: p.here, waits, fps: p.fps});
      if (!p.test) flying++;
      if (waits > 30000 && !p.test) { waiting++; why = `${id} got no whole picture for 30 s`; }
      const minute = p.fps.slice(-60), rate = minute.reduce((a, b) => a + b, 0) / minute.length;
      if (waits > 5000 || minute.length === 60 && rate < 1) poor = true;
      if (!p.test && minute.length === 60 && t - p.here > 80000 && rate < LEAST) { slow++; why = `${id} got ${rate.toFixed(2)} pictures per second for a minute`; }
      if (k % 20 === 0) say(id, 'pictures/s last minute', rate.toFixed(2), 'longest wait so far', (p.gap / 1000).toFixed(1), 's', 'VMs', s.elastic?.active, 'of', h.nodes.length, 'lost by hosts', h.nodes.map(n => n.vcpu?.lost));
    }
    if (now.length) look(slot, version(slot), h, now, say);
    if (poor && t - eased > 60000) { eased = t; if (lighten()) { for (const p of seen.values()) p.fps = []; continue; } }
    if (flying && 2 * Math.max(waiting, slow) > flying && t - tried > 60000) { tried = t; await back(`${Math.max(waiting, slow)} of ${flying}: ${why}`, 2 * waiting <= flying); continue; }
    if (lost(h) > deaths) { deaths = lost(h); say('A DRAWING VM WAS LOST', deaths, 'suspects', h.sharing?.poly?.guard?.suspects); }
    if (k % 300 === 0) say('open', version(slot), 'came', [...seen.values()].filter(p => !p.test).length, 'VMs', h.nodes.length, 'old game has', (await get('http://10.88.0.4:8088/health').catch(() => ({}))).pilots);
  }
  await sleep(Math.max(50, 1000 - (Date.now() - t)));
}
