// When a player suffers, this writes down what every drawing VM of the version was doing, for whoever looks for the cause. It moves nobody.
// Suffers: under 5 pictures per second for 10 s, or no whole picture for over 2 s. The first 5 s of a visit do not count. At most one alarm a minute for each of the two.
// ~/cpuw/alarms.jsonl gets one line for each: the place, never who it was, and for each VM of the last 20 to 30 s: the oldest piece of a picture it still owed (ms),
// the longest standstill (ms), and what it read from its disk, major faults, waits for memory in one piece, free memory and stolen time.
import {execFile} from 'node:child_process'; import {appendFileSync, readFileSync} from 'node:fs';
const H = process.env.HOME + '/cpuw', ROUND = 9, SLOW = 5, WAIT = 2000, FREE = 5000, REST = 60000;
const CLOCK = readFileSync(import.meta.dirname + '/../game/standstill.py', 'utf8');
const COUNTS = `awk '$1=="pgmajfault"||$1=="compact_stall"||$1=="pgpgin"{print $1,$2}' /proc/vmstat; awk '$1=="MemFree:"||$1=="MemAvailable:"{print $1,int($2/1024)}' /proc/meminfo; awk '$1=="cpu"{print "stolen",$9; print "all",$2+$3+$4+$5+$6+$7+$8+$9}' /proc/stat`;
const json = f => JSON.parse(readFileSync(H + '/' + f, 'utf8'));
const on = (a, command, input = '', seconds = 20) => new Promise((good, bad) => {
  const p = execFile('ssh', ['-i', process.env.HOME + '/.ssh/cpuw', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=4', 'user@' + a, command], {timeout: seconds * 1000}, (e, out) => e ? bad(e) : good(out));
  p.stdin.end(input);
});
let rounds = [], running = false;
const last = {waits: 0, slow: 0};
const owed = new Map; // machine: [when, ms]
async function round(slot) {
  running = true;
  const {workers} = json('machines.json'), seen = new Map;
  await Promise.all(json(`slot${slot}.json`).banks.map(async a => {
    const out = await on(a, `sudo chrt -f 1 python3 - ${ROUND}; ${COUNTS}`, CLOCK).catch(() => null);
    seen.set(workers.indexOf(a) + 2, out && {stood_ms: +out.split(' ')[0], ...Object.fromEntries(out.trim().split('\n').slice(1).map(l => l.split(' ')).map(([k, v]) => [k.replace(':', ''), +v]))});
  }));
  rounds = [...rounds, {slot, at: Date.now(), seen}].filter(r => r.slot === slot).slice(-4);
  running = false;
}
const PLACES = slot => `tail -c 4000 ~/cpuw/game/slot${slot}/visits.jsonl`;
async function write(slot, version, what, say) {
  const at = Date.now(), old = [...owed].map(([m, all]) => [m, Math.max(0, ...all.map(o => o[1]))]);
  const visits = await on(json('machines.json').front, PLACES(slot)).then(t => t.trim().split('\n').slice(1).map(l => JSON.parse(l)), () => []);
  const places = [...new Map(visits.filter(v => v.place && !v.ends && Date.parse(v.at) > at - 15000).map(v => [v.visit, v])).values()].map(v => ({place: v.place.id, away_m: v.place.metres, body: v.body, height_m: v.metres}));
  const began = rounds.at(-1)?.at ?? 0;
  while (rounds.at(-1)?.at === began && Date.now() - at < 25000) await new Promise(r => setTimeout(r, 200)); // the round in which it happened
  const [from, to] = [rounds.at(-3) ?? rounds[0], rounds.at(-1)], vms = [];
  for (const [machine, b] of to?.seen ?? []) {
    const a = from.seen.get(machine), d = k => b[k] - a[k];
    vms.push({machine, owed_ms: old.find(o => o[0] === machine)?.[1] ?? null, ...(a && b && a !== b ? {stood_ms: Math.max(...rounds.slice(-2).map(r => r.seen.get(machine)?.stood_ms ?? 0)), disk_mb: Math.round(d('pgpgin') / 1024),
      major: d('pgmajfault'), compact: d('compact_stall'), free_mb: b.MemFree, available_mb: b.MemAvailable, stolen: +(100 * d('stolen') / d('all')).toFixed(1)} : {silent: true})});
  }
  const worst = k => vms.filter(v => v[k] > 0).sort((a, b) => b[k] - a[k]).slice(0, 3).map(v => `${v.machine}:${v[k]}`).join(' ');
  appendFileSync(H + '/alarms.jsonl', JSON.stringify({at: new Date(at).toISOString().slice(0, 19) + 'Z', version, ...what, places, seconds: to && from ? Math.round((to.at - from.at) / 1000) : 0, vms}) + '\n');
  say('ALARM', what, places, Object.fromEntries(['owed_ms', 'stood_ms', 'disk_mb', 'major', 'compact', 'stolen'].map(k => [k, worst(k)])));
}
/** Once a second while somebody flies. h: the gateway's health. players: for each who flies {here: since when, waits: ms, fps: what the page said each second} */
export function look(slot, version, h, players, say) {
  const t = Date.now();
  for (const n of h.nodes) owed.set(n.id, [...(owed.get(n.id) ?? []).filter(o => t - o[0] < 15000), [t, n.oldest ?? n.delayMs]]);
  if (!running) round(slot).catch(e => { running = false; say('alarm:', e.message.slice(0, 200)); });
  for (const p of players) {
    const ten = p.fps.slice(-10), rate = ten.reduce((a, b) => a + b, 0) / ten.length, calm = t - p.here < FREE;
    const kind = calm ? null : p.waits > WAIT ? 'waits' : ten.length === 10 && t - p.here > FREE + 10000 && rate < SLOW ? 'slow' : null;
    if (!kind || t - last[kind] < REST) continue;
    last[kind] = t;
    write(slot, version, {waits_ms: Math.round(p.waits), pictures: +rate.toFixed(1), flying: players.length}, say).catch(e => say('alarm:', e.message.slice(0, 200)));
    return;
  }
}
