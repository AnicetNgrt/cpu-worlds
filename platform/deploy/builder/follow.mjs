// For ever, as the service cpuw-follow: watches the version that LINK leads to, whichever slot it is in, once a second. Sends everybody back when most of those who fly
// suffer: no whole picture for 30 s, or fewer than LEAST per second for a minute. One slow player among several moves nobody. Also when the gateway is silent or fewer than
// 5 drawing VMs are left. Back is the version before if it still draws, otherwise the old game. What it sees is in ~/cpuw/first-LINK.log, without names
//   follow.mjs LINK LEAST
import {execFileSync} from 'node:child_process'; import {appendFileSync, readFileSync} from 'node:fs';
const H = process.env.HOME + '/cpuw', LINK = process.argv[2] ?? 'link', LEAST = +(process.argv[3] ?? .6), LOG = H + `/first-${LINK}.log`;
const say = (...a) => { const l = new Date().toISOString().slice(11, 19) + ' ' + a.map(x => typeof x === 'string' ? x : JSON.stringify(x)).join(' '); console.log(l); appendFileSync(LOG, l + '\n'); };
const sleep = ms => new Promise(r => setTimeout(r, ms)), get = u => fetch(u, {signal: AbortSignal.timeout(4000)}).then(r => r.json()), health = s => get(`http://10.88.0.2:${8101 + s}/health`);
const route = () => LINK === 'test' ? readFileSync(H + '/test-route', 'utf8') : execFileSync('ssh', ['-i', process.env.HOME + '/.ssh/cpuw', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=4', 'user@10.88.0.4', 'cat cpuw/route'], {timeout: 8000}).toString();
const version = s => { try { return JSON.parse(readFileSync(`${H}/slot${s}.json`, 'utf8')).version; } catch { return null; } };
const last = () => { try { return JSON.parse(readFileSync(`${H}/turns-${LINK}.jsonl`, 'utf8').trim().split('\n').at(-1)); } catch { return {}; } };
let slot = null, down = 0, few = 0, deaths = 0, seen = new Map;
async function back(why) {
  const before = last().before; let to = 'live';
  for (const s of [0, 1, 2]) if (s !== slot && before && version(s) === before) { const h = await health(s).catch(() => null); if (h && h.connected.filter(c => !c.syncing).length >= 5) to = String(s); }
  say('ALL BACK to', to, why);
  say(execFileSync('node', [import.meta.dirname + '/game.mjs', 'turn', to, LINK, why, 'true'], {timeout: 30000}).toString().trim());
  slot = null;
}
for (let k = 0; ; k++) {
  const t = Date.now();
  if (k % 3 === 0 || slot === null) try {
    const m = route().match(/^tcp \S+ 810([123])$/m), now = m ? +m[1] - 1 : 'live';
    if (now !== slot) { say('the link leads to', now, version(now) ?? 'the old game', {vms: now === 'live' ? 0 : (await health(now)).nodes.length}); slot = now; down = few = 0; deaths = now === 'live' ? 0 : (await health(now)).sharing?.poly?.guard?.deaths ?? 0; seen = new Map; }
  } catch (e) { say('router:', e.message.slice(0, 120)); }
  if (slot === 'live' || slot === null) { await sleep(3000); continue; }
  let h; try { h = await health(slot); down = 0; } catch (e) { say('gateway:', e.message); if (++down >= 4) await back('the gateway does not answer'); }
  if (h) {
    let flying = 0, waiting = 0, slow = 0, why = '';
    if (h.nodes.length < 5) { if (++few > 5) { await back('only ' + h.nodes.length + ' drawing VMs left'); continue; } } else few = 0;
    for (const s of h.streams) if (!seen.has(s.player)) { seen.set(s.player, {came: t, first: null, fps: [], gap: 0}); say('NEW PLAYER', s.player, {streams: h.streams.length}); }
    for (const [id, p] of seen) {
      const s = h.streams.find(s => s.player === id);
      if (!s) { if (p.here) { p.here = 0; p.fps = []; say(id, 'pauses or left'); } continue; }
      if (!p.here) { p.here = t; say(id, 'flies'); }
      if (p.first === null && s.sinceShown !== null) { p.first = t - s.sinceShown - p.came; say(id, 'first whole picture after about', p.first, 'ms'); }
      if (s.sinceShown !== null) p.blank = null; else p.blank ??= t; // a page that was loaded again begins to wait again
      const waits = s.sinceShown ?? t - p.blank;
      if (s.client?.fps !== undefined) p.fps.push(s.client.fps); p.gap = Math.max(p.gap, waits);
      flying++;
      if (waits > 30000) { waiting++; why = `${id} got no whole picture for 30 s`; }
      const minute = p.fps.slice(-60), rate = minute.reduce((a, b) => a + b, 0) / minute.length;
      if (minute.length === 60 && t - p.here > 80000 && rate < LEAST) { slow++; why = `${id} got ${rate.toFixed(2)} pictures per second for a minute`; }
      if (k % 20 === 0) say(id, 'pictures/s last minute', rate.toFixed(2), 'longest wait so far', (p.gap / 1000).toFixed(1), 's', 'VMs', s.elastic?.active, 'of', h.nodes.length, 'lost by hosts', h.nodes.map(n => n.vcpu?.lost));
    }
    if (flying && 2 * Math.max(waiting, slow) > flying) { await back(`${Math.max(waiting, slow)} of ${flying}: ${why}`); continue; }
    if (h.sharing?.poly?.guard?.deaths > deaths) { deaths = h.sharing.poly.guard.deaths; say('A DRAWING VM WAS LOST', deaths, 'suspects', h.sharing.poly.guard.suspects); }
    if (k % 300 === 0) say('open', version(slot), 'came', seen.size, 'VMs', h.nodes.length, 'old game has', (await get('http://10.88.0.4:8088/health').catch(() => ({}))).pilots);
  }
  await sleep(Math.max(50, 1000 - (Date.now() - t)));
}
