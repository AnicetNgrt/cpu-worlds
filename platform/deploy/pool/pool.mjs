// Keeps the right number of engine worker VMs. Service on the builder. `want N` and `limits MIN MAX` change the number.
// A new worker starts from the saved image, joins the private network, and only stays if it is close to the front,
// because Boat chooses the data centre. ~/cpuw/pool.jsonl gets one line for each start, with its times.
// Workers live 6 hours and are renewed every hour from here, so they end by themselves if the builder is gone.
import {readFileSync, writeFileSync, appendFileSync, renameSync, unlinkSync} from 'node:fs';
import {HOME, run, on} from '../builder/remote.mjs';
import {equip} from './workers.mjs';

const IMAGE = 'cpuw-worker', TYPE = 'xlarge', NEAR = 3, LIFE = 21600, AT_ONCE = 4; // ms to the front, seconds, VMs
const BOAT = '/home/user/.ascii/bin/boat', net = (...a) => run(20, 'sudo', 'node', HOME + '/net.mjs', ...a);
const sleep = ms => new Promise(r => setTimeout(r, ms));
const read = (f, or) => { try { return JSON.parse(readFileSync(`${HOME}/${f}`, 'utf8')); } catch { return or; } };
const write = (f, x) => { writeFileSync(`${HOME}/${f}.new`, x); renameSync(`${HOME}/${f}.new`, `${HOME}/${f}`); };
const fronts = () => readFileSync(HOME + '/fronts', 'utf8').split('\n').filter(Boolean);
const numbers = () => ({min: 0, max: 0, want: 0, ...read('pool.json', {})});
let all = read('workers.json', []); // {id, name, address, ready, made}. Only VMs that this program made

const remember = () => write('workers.json', JSON.stringify(all));
const tellFronts = () => Promise.all(fronts().map(f => on(f, `printf '%s' '${all.filter(w => w.ready).map(w => w.address + '\n').join('')}' > cpuw/workers.new && mv cpuw/workers.new cpuw/workers`)));

async function live() { // the release players use, and its port
  const [front] = fronts(), {live: release} = JSON.parse(await on(front, 'node cpuw/front/front.mjs state'));
  return {release, port: release && +(await on(front, `sed -n s/CPUW_PORT=//p cpuw/releases/${release}/env`))};
}

async function remove(w) {
  all = all.filter(x => x !== w);
  remember();
  if (w.ready) await tellFronts().catch(e => console.error(e.message));
  if (w.id) await run(60, BOAT, 'delete', w.id, '--yes').catch(e => console.error('Not deleted, ends by itself:', w.name, e.message));
  await net('remove', w.name).catch(() => {});
}

async function add() {
  const begun = Date.now(), t = {}, time = what => t[what] = +((Date.now() - begun) / 1000).toFixed(1);
  const w = {name: 'worker-' + begun.toString(36) + Math.floor(Math.random() * 1296).toString(36).padStart(2, '0'), made: begun};
  all.push(w);
  const line = result => appendFileSync(HOME + '/pool.jsonl', JSON.stringify({at: new Date(begun).toISOString(), worker: w.name, result, seconds: t}) + '\n');
  const config = `/tmp/${w.name}.json`;
  try {
    const place = await net('add', w.name);
    w.address = JSON.parse(place).address;
    writeFileSync(config, place, {mode: 0o600});
    const said = await run(90, BOAT, 'new', '--from', IMAGE, '--type', TYPE, '--ttl', String(LIFE), '--label', 'project=cpu-worlds', '--label', 'area=engine', '--label', 'role=worker',
      '--name', 'cpuw-' + w.name, '--file', `/home/user/cpuw/net.json=${config}`, '--json').finally(() => unlinkSync(config));
    w.id = said.match(/bx_[a-z0-9]+/)[0];
    remember();
    time('vm');
    let far;
    for (const end = Date.now() + 40000; far === undefined; await sleep(200)) {
      if (Date.now() > end) throw Error('Did not join the network');
      far = await on(w.address, `ping -qc4 -i.2 -W1 ${fronts()[0]}`).then(s => +s.match(/= [\d.]+\/([\d.]+)/)[1], () => undefined);
    }
    time('joined');
    t.ms_to_front = far;
    if (far > NEAR) { line('too far'); return await remove(w); }
    const {release, port} = await live();
    if (release && read('live.json', [])[0] === release) await equip(w, release, port).then(() => w.release = release, e => { if (!/No such file/.test(e.message)) throw e; });
    time('ready');
    w.ready = true;
    remember();
    await tellFronts();
    line('ready');
  } catch (e) { line(e.message); await remove(w); }
}

async function service() {
  for (const w of all.filter(w => !w.ready)) await remove(w); // half made when this program last stopped
  let renewed = Date.now(), making = 0;
  for (;; await sleep(2000)) try {
    const {min, max, want} = numbers(), target = Math.min(max, Math.max(min, want));
    for (let n = target - all.length; n > 0 && making < AT_ONCE; n--) { making++; add().finally(() => making--); }
    const spare = all.filter(w => w.ready);
    for (const w of spare.slice(target)) await remove(w);
    // One that went silent makes room for another
    const here = await (await fetch('http://10.88.0.1:7000/all', {signal: AbortSignal.timeout(3000)})).json();
    for (const w of all) if (w.ready) {
      if (here.some(m => m.name === w.name)) w.seen = Date.now();
      else if (Date.now() - (w.seen ??= Date.now()) > 30000) await remove(w);
    }
    if (Date.now() - renewed > 3600000) { renewed = Date.now(); await Promise.all(all.map(w => run(60, BOAT, 'extend', w.id, '--ttl', String(LIFE)).catch(e => console.error(e.message)))); }
  } catch (e) { console.error(e.message); }
}

const [what, ...a] = process.argv.slice(2), n = a.map(Number);
if (n.some(x => !Number.isInteger(x) || x < 0 || x > 24)) throw Error('0 to 24');
if (what === 'service') await service();
else if (what === 'want') write('pool.json', JSON.stringify({...numbers(), want: n[0]}));
else if (what === 'limits') write('pool.json', JSON.stringify({...numbers(), min: n[0], max: n[1]}));
if (what !== 'service') console.log(JSON.stringify({...numbers(), workers: all.map(w => ({name: w.name, address: w.address, ready: !!w.ready}))}));
