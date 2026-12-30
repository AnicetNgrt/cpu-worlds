// The builder's side of the pool of engine workers. VMs may not make VMs, so `pool` on the laptop makes and deletes
// them, and this does the rest. ~/cpuw/pool.jsonl gets one line for each start, with its times.
//   place                      a name and keys for one more worker, as JSON
//   welcome NAME VM IP SECONDS made SECONDS ago: measure, wait until it joined, give it the live release, use it
//   leave N                    stop using the farthest workers until N are left. Prints their VMs, which can then be deleted
//   list
//   service                    stops using workers that went silent
import {readFileSync, writeFileSync, appendFileSync, renameSync} from 'node:fs';
import {execFileSync} from 'node:child_process';
import {HOME, run, on} from '../builder/remote.mjs';
import {equip} from './workers.mjs';

const NEAR = 3; // ms to the front and back. The engine leaves out VMs beyond 2 ms while it has nearer ones. Boat chooses the data centre: 4% of VMs were within 2 ms
const net = (...a) => run(20, 'sudo', 'node', HOME + '/net.mjs', ...a);
const sleep = ms => new Promise(r => setTimeout(r, ms));
const read = (f, or) => { try { return JSON.parse(readFileSync(`${HOME}/${f}`, 'utf8')); } catch { return or; } };
const fronts = () => readFileSync(HOME + '/fronts', 'utf8').split('\n').filter(Boolean);
const list = () => read('workers.json', []); // {id, name, address, ready}

// Several of these programs run at once, so each change of the list is made under a lock, on its newest version
async function change(f) {
  const file = HOME + '/workers.json', lock = file + '.lock';
  for (let i = 0; ; i++) try { execFileSync('mkdir', [lock], {stdio: 'ignore'}); break; } catch { if (i > 100) execFileSync('rm', ['-rf', lock]); await sleep(50); }
  let all;
  try {
    all = f(list());
    writeFileSync(file + '.new', JSON.stringify(all));
    renameSync(file + '.new', file);
  } finally { execFileSync('rm', ['-rf', lock]); }
  // Only the players' front. It draws by itself while there is no worker, and the spare always does, so a rehearsal
  // takes nothing from the players
  const [front] = fronts(), addresses = all.filter(w => w.ready).map(w => w.address);
  await on(front, `printf '%s\\n' ${(addresses.length ? addresses : [front]).join(' ')} > cpuw/workers.new && mv cpuw/workers.new cpuw/workers`).catch(e => console.error(e.message));
}
const drop = w => change(all => all.filter(x => x.name !== w.name)).then(() => net('remove', w.name)).catch(e => console.error(e.message));

async function place() {
  const name = `worker-${Date.now().toString(36)}${Math.floor(Math.random() * 46656).toString(36).padStart(3, '0')}`;
  const config = await net('add', name);
  await change(all => [...all, {name, address: JSON.parse(config).address}]);
  console.log(config);
}

async function welcome(name, id, ip, seconds) {
  const begun = Date.now() - seconds * 1000, t = {vm: +seconds}, time = what => t[what] = +((Date.now() - begun) / 1000).toFixed(1);
  const w = list().find(w => w.name === name), front = fronts()[0];
  let result = 'ready';
  try {
    const far = await on(front, `ping -6 -qc3 -i.2 -W1 ${ip}`).then(s => +s.match(/= ([\d.]+)\//)[1]);
    time('measured');
    t.ms_to_front = far;
    if (far > NEAR) throw Error('too far');
    for (const end = Date.now() + 40000; !await on(front, `ping -qc1 -W1 ${w.address}`).then(() => true, () => false); await sleep(200)) if (Date.now() > end) throw Error('did not join the network');
    time('joined');
    const {live} = JSON.parse(await on(front, 'node cpuw/front/front.mjs state'));
    const port = live && +(await on(front, `sed -n s/CPUW_PORT=//p cpuw/releases/${live}/env`));
    if (port && await run(5, 'test', '-x', `${HOME}/out/${live}/engine/engine`).then(() => true, () => false)) { await equip(w, live, port); w.release = live; }
    await change(all => all.map(x => x.name === name ? {...w, id, far, ready: true} : x));
    time('ready');
  } catch (e) { result = e.message; await drop(w); }
  appendFileSync(HOME + '/pool.jsonl', JSON.stringify({at: new Date(begun).toISOString(), worker: name, result, seconds: t}) + '\n');
  console.log(result, JSON.stringify(t));
  process.exitCode = result === 'ready' ? 0 : 1;
}

async function leave(n) {
  const extra = list().filter(w => w.ready).sort((a, b) => a.far - b.far).slice(n);
  for (const w of extra) { await drop(w); console.log(w.id); }
}

async function service() {
  const seen = new Map;
  for (;; await sleep(3000)) try {
    const here = await (await fetch('http://10.88.0.1:7000/all', {signal: AbortSignal.timeout(3000)})).json(), now = Date.now();
    for (const w of list().filter(w => w.ready)) {
      if (here.some(m => m.name === w.name) || !seen.has(w.name)) seen.set(w.name, now);
      else if (now - seen.get(w.name) > 30000) { console.log('Silent:', w.name, w.id); await drop(w); }
    }
  } catch (e) { console.error(e.message); }
}

const [what, ...a] = process.argv.slice(2);
await {place, welcome, service, leave: n => leave(Number(n)), list: () => console.log(list().map(w => [w.name, w.id ?? '-', w.address, w.far ? w.far + 'ms' : '-', w.ready ? 'ready' : 'starting'].join(' ')).join('\n') || 'none')}[what](...a);
