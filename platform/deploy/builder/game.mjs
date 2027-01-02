// Runs a version of the game on VMs of our own: its gateway on a front, its renderer on workers, the running world on VMs that work it out.
// Keys are made here and are only ours.
//   game.mjs keys              keys for all machines in ~/cpuw/machines.json
//   game.mjs feeds [switch|ADDRESS...]  the receivers of the running world: `switch` for the front, whose world all versions show, else for these machines, or all others
//   game.mjs bank ADDRESS...    takes new VMs of the private network in: keys, feeds, data, and the baked heads that every version shares
//   game.mjs worlds [ADDRESS...]   the VMs that work out the running world, two are enough. One after the other, and only those whose program changed: the other one goes on meanwhile
//   game.mjs drop ADDRESS...    forgets VMs, also in their slot, before they are deleted. The next new one takes the free number
//   game.mjs spare ADDRESS     a quiet VM that is not drawing gets all that the front has, and stays ready to take its place
//   game.mjs swap              the spare takes the place of the front, with its address, so no worker has to load again. Players come back after about 25 s
//   game.mjs data              every machine gets the files of game/data.json that it lacks
//   game.mjs build             the programs of the version this file belongs to
//   game.mjs start SLOT BANK...   the version this file belongs to, beside what runs. SLOT 0, 1 or 2, BANK an address that draws for it
//   game.mjs add SLOT BANK...  more banks for the version that runs there. It must be the version this file belongs to
//   game.mjs ready SLOT        waits until all its banks draw
//   game.mjs through SLOT spare|front   the drawing VMs of a slot draw for the gateway on the spare VM, for tests that cost the players nothing, or for the front again. `turn` brings them back itself
//   game.mjs gate SLOT spare|front      only the gateway of the version this file belongs to. The drawing VMs of the slot go on with what they have loaded, so their program must be the same in both versions
//   game.mjs places SLOT [NAME [SUN [PLACE...]]]  flies to eleven places on it in Chrome, or to these: a picture of each and what it costs, in ~/cpuw/pictures
//   game.mjs turn SLOT LINK [WHY]   moves the players over, LINK link or test. SLOT `back`: to the version before, wherever it is loaded. `live`: the old game
//   game.mjs guard             for ever: memory and stolen time of all machines every minute. A worker that runs out of memory starts again,
//                              and a VM that loses too much time to its host is exchanged while nobody flies
//   game.mjs fit SLOT          its VMs under full load once more, and the bad ones leave it: before a tour that decides something, and right before it opens
//   game.mjs lighten LINK      the slowest drawing VMs of the version that LINK leads to stop drawing for it, as long as enough others do
//   game.mjs status LINK       which version draws for the players, since when and why, as in contracts/metrics.md
//   game.mjs trial SLOT N LINK   moves only N players over, those who fly already first. N 0 sends them, and only them, back
//   game.mjs players SLOT LINK   how it goes for each player on trial, without names
//   game.mjs stop SLOT
// ~/cpuw/machines.json: {"front": ADDRESS, "workers": [ADDRESS...], "shared": those that also work for the live game,
//  "relays": the near VMs that hand the running world on, "worlds": those that work it out, "clocks": the moments its states belong to, see game/sim/publish.mjs (a change makes the sky jump), "ends": {ADDRESS: time} at which a VM stops unless it is renewed, "build": ADDRESS of the VM that compiles, "safe": the version of the emergency}
import {readFileSync, writeFileSync, appendFileSync, mkdirSync, existsSync, renameSync, rmSync} from 'node:fs';
import {execFile, execFileSync, spawn} from 'node:child_process';
import {basename} from 'node:path';
import {measure} from './measure.mjs';
import {HOME, SSH, WARM, run, on, knock, robot} from './remote.mjs';

const GAME = import.meta.dirname.replace(/platform.deploy.builder$/, 'game'), KEYS = HOME + '/keys', THERE = 'cpuw/game', FULL = '/home/user/' + THERE, NODE = '/usr/local/bin/node';
const VERSION = basename(import.meta.dirname.replace(/\/platform.deploy.builder$/, '')); // each version has a folder with the name of its commit
const json = f => JSON.parse(readFileSync(f, 'utf8')), book = json(HOME + '/machines.json');
const {front, workers, shared} = book; // book.spare: the VM that can take the place of the front
const relays = book.relays ?? []; // take the running world from the front once and hand it to all others: 2 MB/s each, with 49 VMs that filled the line of the front, and pictures came late
const worlds = book.worlds ??= []; // all work out the same states at the same seconds. The front takes them from the first one, and from the next when that one is late or silent
export const SLOTS = [0, 1, 2]; // versions that can run at the same time
const machines = [front, ...workers], alive = () => machines.filter(Boolean); // machine N is node-N of the game, the front is node-1, as in the live game
const sync = (from, address, to, ...more) => run(300, 'rsync', '-a', ...more, '-e', 'ssh ' + SSH.join(' '), '--rsync-path', `mkdir -p ${to} && rsync`, from, `user@${address}:${to}/`);
const tell = (address, script, input, seconds = 600) => knock(() => new Promise((yes, no) => {
  const p = execFile('ssh', [...SSH, 'user@' + address, script], {timeout: seconds * 1000, maxBuffer: 1 << 26}, (e, out, err) => e ? no(Object.assign(Error(`${address}: ${(err || e.message).trim()}`), {code: e.code})) : yes(out.trim()));
  p.stdin.on('error', () => {}); // the answer says what went wrong
  p.stdin.end(input);
}));
const put = (address, path, text, mode = '644') => tell(address, `mkdir -p $(dirname ${path}) && cat > ${path}.new && chmod ${mode} ${path}.new && mv ${path}.new ${path}`, text, 20);

// ---- keys
const ssl = (...a) => execFileSync('openssl', a, {stdio: ['ignore', 'pipe', 'pipe'], encoding: 'utf8'});
function authority(name) {
  if (existsSync(`${KEYS}/${name}.crt`)) return;
  ssl('req', '-x509', '-newkey', 'ec', '-pkeyopt', 'ec_paramgen_curve:prime256v1', '-nodes', '-days', '365', '-subj', `/CN=cpuw ${name}`, '-keyout', `${KEYS}/${name}.key`, '-out', `${KEYS}/${name}.crt`);
}
function identity(folder, by, cn, name = cn) {
  mkdirSync(`${KEYS}/${folder}`, {recursive: true, mode: 0o700});
  const f = `${KEYS}/${folder}/${name}`;
  if (existsSync(f + '.crt')) return f;
  ssl('req', '-new', '-newkey', 'ec', '-pkeyopt', 'ec_paramgen_curve:prime256v1', '-nodes', '-subj', `/CN=${cn}`, '-keyout', f + '.key', '-out', f + '.csr');
  writeFileSync(f + '.ext', `subjectAltName=DNS:${cn}\nextendedKeyUsage=serverAuth,clientAuth\nbasicConstraints=critical,CA:FALSE\n`);
  ssl('x509', '-req', '-in', f + '.csr', '-CA', `${KEYS}/${by}.crt`, '-CAkey', `${KEYS}/${by}.key`, '-days', '364', '-extfile', f + '.ext', '-out', f + '.crt');
  rmSync(f + '.csr'); rmSync(f + '.ext');
  return f;
}
const print = f => ssl('x509', '-in', f + '.crt', '-noout', '-fingerprint', '-sha256').trim().split('=')[1];
const cat = f => readFileSync(f, 'utf8');

async function keys() {
  mkdirSync(KEYS, {recursive: true, mode: 0o700});
  for (const a of ['nodes', 'feeds']) authority(a);
  const members = {};
  for (const [i, address] of machines.entries()) {
    if (!address) continue;
    const n = i + 1, node = identity('m' + n, 'nodes', 'node-' + n, 'worker'), reader = identity(`m${n}/feed`, 'feeds', 'node-' + (100 + n), 'worker');
    members[100 + n] = print(reader);
    writeFileSync(`${KEYS}/m${n}/ca.crt`, cat(KEYS + '/nodes.crt'));
    writeFileSync(`${KEYS}/m${n}/feed/ca.crt`, cat(KEYS + '/nodes.crt'));
  }
  for (const i of worlds.keys()) { // each may also ask the others for their newest state
    const reader = identity(`w${i + 1}/feed`, 'feeds', 'node-' + (400 + i), 'worker');
    members[400 + i] = print(reader);
    writeFileSync(`${KEYS}/w${i + 1}/feed/ca.crt`, cat(KEYS + '/nodes.crt'));
  }
  for (const m of [...[front, ...relays].map(a => 'm' + (machines.indexOf(a) + 1)), ...worlds.map((a, i) => 'w' + (i + 1))]) { // those who hand the running world on, and to whom
    identity(m, 'nodes', 'gateway');
    writeFileSync(`${KEYS}/${m}/feeds.crt`, cat(KEYS + '/feeds.crt'));
    writeFileSync(`${KEYS}/${m}/helpers.json`, JSON.stringify({base: 99, from: 100, to: 500, authorities: ['keys/feeds.crt'], members}));
  }
  // The spare gateway knows the same members as the front. Without that it refuses every VM that came later
  // A world VM that is away must not keep a new drawing VM out. It gets its list with the next call
  await Promise.all([...machines.map((a, i) => [a, 'm' + (i + 1)]), [book.spare, 'm1'], ...worlds.map((a, i) => [a, 'w' + (i + 1)])].map(([a, k]) => a && sync(`${KEYS}/${k}/`, a, THERE + '/keys', '--delete', '--chmod=D700,F600').catch(e => { if (!worlds.includes(a)) throw e; console.log('No keys for a world VM: ' + e.message.slice(0, 200)); })));
}

// ---- services on the machines
const unit = async (address, name, text, run = true) => {
  await put(address, `/tmp/${name}.service`, `[Unit]\nDescription=CPU Worlds: ${name}\nAfter=cpuw-net.service\nStartLimitIntervalSec=0\n[Service]\nUser=user\nRestart=always\nRestartSec=1\nLimitNOFILE=16384\n${text}\n[Install]\nWantedBy=multi-user.target\n`);
  await on(address, `sudo mv /tmp/${name}.service /etc/systemd/system/ && sudo systemctl daemon-reload` + (run ? ` && sudo systemctl enable -q ${name} && sudo systemctl restart ${name}` : ''));
};
const quiet = 'CPUWeight=20\nMemoryMax=3G'; // the old game's feeds on the same VM come first

const DOORS = `ss -Hltn | grep -cE ':94(6[0-9]|7[01]) '; true`; // of a world VM: 12 when it hands out everything
async function feeds(...only) {
  if (only.includes(front)) throw Error('All versions show the world of the front: say `feeds switch` for it');
  const which = only.length ? only.map(a => a === 'switch' ? front : a) : alive().filter(a => a !== front), gates = which.filter(a => [front, book.spare].includes(a));
  if (gates.length && !worlds.length) throw Error('No VM works out the running world: game.mjs worlds ADDRESS...');
  // While none answers, the receivers hold the last state, and the players see that. Started again they would have nothing
  // A drawing VM drops out for a few seconds when its feeds start again. All 16 of a version at once sent its players away, so three at a time, one at a time while somebody flies, and those that draw for nobody together
  const drawn = SLOTS.map(s => which.filter(a => read(s)?.banks.includes(a))), others = which.filter(a => !drawn.flat().includes(a));
  if (worlds.length && gates.length + drawn.flat().length && !(await Promise.all(worlds.map(a => on(a, DOORS).catch(() => '')))).includes('12')) throw Error('No world VM hands out the running world now. The receivers keep running, with the last state');
  const start = async a => {
    const i = gates.includes(a) ? 0 : machines.indexOf(a), run = a !== book.spare /* the spare gateway starts them when a slot goes through it */, from = !i ? worlds : relays.includes(a) ? [front] : [...relays.slice(i % relays.length), ...relays.slice(0, i % relays.length), front] /* each VM starts with another one, and goes to the next by itself */, tee = i && !relays.includes(a) ? '' : 'Environment=PERI_TEE=1 PERI_HELPERS=1 PERI_TEE_KEYS=keys/gateway\n';
    await sync(GAME + '/feed', a, THERE + '/code', '--delete');
    await sync(GAME + '/server/helpers.mjs', a, THERE + '/code/server');
    await sync(GAME + '/server/meshwire.mjs', a, THERE + '/code/server');
    await put(a, THERE + '/subscriptions.json', JSON.stringify({master: front, ports: SLOTS.map(s => 9450 + 100 * s), from, sources: [2, 3, 4, 5, 6, 7, 8, 9].map(c => ({channel: c, port: 9460 + c, dir: 'keys/feed', name: 'gateway'}))}));
    const shared = `WorkingDirectory=${FULL}\nExecStartPre=/bin/sh -c 'for f in aircache flux; do mkdir -p -m 700 /dev/shm/cpuw-game/$f; ln -sfn /dev/shm/cpuw-game/$f $f; done'\n${quiet}\n${tee}`;
    await unit(a, 'cpuw-air', `${shared}Environment=PERI_FLOW_TO=${SLOTS.map(s => 9445 + 100 * s)} 'PERI_FLOW_FROM={"port":9460,"dir":"keys/feed","name":"gateway"}'\nExecStart=${NODE} code/feed/flow.mjs ${front} ${from.join(' ')}\nNice=10`, run);
    await unit(a, 'cpuw-world', `${shared}Environment=PERI_MODEL_HOLD=1\nExecStart=${NODE} code/feed/receive-world.mjs\nNice=8`, run);
    if (i) return;
    await unit(a, 'cpuw-orbits', `WorkingDirectory=${FULL}\nExecStart=${NODE} code/feed/orbits.mjs ${worlds.join(' ')}\n${quiet}`, run);
    if (!run) await on(a, 'sudo systemctl try-restart cpuw-air cpuw-world cpuw-orbits');
  };
  await Promise.all([Promise.all(others.map(start)), ...drawn.map(async (l, s) => {
    for (let i = 0, n; i < l.length; i += n) {
      n = await health(s).then(flying, () => 0) ? 1 : 3;
      await Promise.all(l.slice(i, i + n).map(start));
      if (i + n < l.length) await sleep(4000);
    }
  })]);
}

async function world(...addresses) {
  if (addresses.length) worlds.splice(0, Infinity, ...addresses);
  if (!worlds.length) throw Error('Name the VMs that work out the running world');
  await build();
  // Channel: when its state number 0 was due, and its first number. The weather starts a minute from now with step 10
  const soon = Date.now() + 60000;
  // Towns and tether start with number 1, wind and storms 2000 states (3.5 h) ago, so that they are grown up
  book.clocks = {...Object.fromEntries([0, 1].map(c => [c, [soon - 8000, 10]])), ...Object.fromEntries([2, 6, 7, 8, 9].map(c => [c, [soon - 500, 1]])), 5: [soon - 1000, 1], 3: [soon - 12800000, 1], 4: [soon - 12800000, 1], 10: [soon - 2e9, 3998000], 11: [soon - 2e9, 7999900], ...book.clocks};
  book.weather ??= 'air';
  writeFileSync(HOME + '/machines.json', JSON.stringify(book, null, 1));
  writeFileSync(HOME + '/clocks.json', JSON.stringify(book.clocks));
  await keys();
  const done = {}, programs = ['climate', 'circulation', 'hydrometeors', 'spindle', 'city', 'metro', 'kestrel', 'braid'], parts = [...programs.map(p => [BUILT + '/' + p, '']), [GAME + '/feed', '/code'], [GAME + '/server/helpers.mjs', '/code/server'], [GAME + '/sim/publish.mjs', '/code/sim'], [GAME + '/server/meshwire.mjs', '/code/server'], [GAME + '/settings/world.json', '/code/settings'], [GAME + '/settings/gateway.json', '/code/settings'], [HOME + '/clocks.json', '/code/settings']];
  const program = (await run(60, 'sh', '-c', `cd / && for p in ${parts.map(p => p[0]).join(' ')}; do find $p -type f | sort | xargs cat; done | sha256sum`)).slice(0, 16);
  // GROUP of game/sim/publish.mjs: the ports it opens when all its states come on time. Until then the other VMs go on, so one VM after the other
  const groups = {[book.weather]: [9460, 9461], models: [9462, 9463, 9464, 9465, 9466, 9467, 9468, 9469, 9470, 9471]};
  for (const a of worlds) for (const [group, ports] of Object.entries(groups)) {
    const name = 'cpuw-sim-' + (group === 'models' ? group : 'air'), env = `PERI_HELPERS=1 WORLD_AT=${a} WORLD_PEERS=${worlds.filter(b => b !== a)} WORLD_GROUP=${group} WORLD_PROGRAM=${program}`;
    if (await on(a, `systemctl show -p Environment --value ${name}; systemctl is-active ${name}; true`) === env + '\nactive') { done[a + ' ' + group] = 'as before'; continue; }
    for (const [from, to] of parts) await sync(from, a, THERE + to);
    await unit(a, name, `WorkingDirectory=${FULL}\nEnvironment=${env}\nExecStart=${NODE} code/sim/publish.mjs ${group}`);
    const begun = Date.now();
    while (!await on(a, `ss -Hltn src ${a}`).then(l => ports.every(p => l.includes(`:${p} `)))) {
      if (Date.now() - begun > 600000) throw Error(`${group} on ${a} does not come on time. The others go on as before`);
      await sleep(2000);
    }
    done[a + ' ' + group] = (Date.now() - begun) / 1000 + ' s';
  }
  console.log(JSON.stringify({worlds: done, clocks: book.clocks}));
}

// ---- data: files are only ever added, so a version that runs keeps its own
const DATA = HOME + '/../game-data', DATA_THERE = 'cpuw/data';
const NETWORK = 50000; // KB/s for one file. With 120 MB/s from this VM the gateway and the commands from here got no answer for 30 s
// Two copies at a time leave this VM: with one, a single VM with a bad way held up all others. A drawing VM that has just got its copy offers it to the next ones, on its address in the private network, until all have it.
// All by plain HTTP: over ssh to a VM 35 ms away a copy came with 10 MB/s, this way with 60. FROM_HERE and THERE_TOO are the folders on this VM and on the others,
// TAKE(address of an offer, to, how) copies, GOOD(to, waiting) checks a copy and says whether it is all that the others wait for
const HUB = '10.88.0.1';
// A pair of workers can have a broken route even when both can reach
// the builder. Bound the connection wait as well as a stalled transfer.
const BRISK = '--connect-timeout 5 --speed-limit 8000000 --speed-time 10';
async function relay(waiting, fromHere, thereToo, take, good) {
  if (!waiting.length) return;
  // The program and its maps often leave at the same time from one
  // process. Ask the kernel for separate ports and wait for the listener
  // itself. Reading stdin also closes an offer if this process goes away.
  const again = [], offers = [];
  const here = spawn('python3', ['-uc', `
import http.server, os, sys, threading
class Quiet(http.server.SimpleHTTPRequestHandler):
    def log_message(self, fmt, *args):
        pass
os.chdir(sys.argv[2])
with http.server.ThreadingHTTPServer((sys.argv[1], 0), Quiet) as server:
    threading.Thread(target=server.serve_forever, daemon=True).start()
    print(server.server_port)
    sys.stdin.buffer.read(1)
`, HUB, fromHere], {stdio: ['pipe', 'pipe', 'inherit']});
  const port = await new Promise((resolve, reject) => {
    let line = '';
    here.once('error', reject);
    here.once('exit', () => reject(Error('The builder could not offer ' + fromHere)));
    here.stdout.on('data', chunk => {
      line += chunk;
      if (line.endsWith('\n')) resolve(Number(line));
    });
  });
  const pass = async from => {
    const further = [];
    for (let to; (to = waiting.shift());) {
      try { await take(`http://${from}:${port}`, to, BRISK); }
      catch { again.push(to); continue; }
      if (!await good(to, waiting) || !waiting.length) continue;
      offers.push(to);
      await on(to, `(setsid timeout 3600 python3 -m http.server ${port} --bind ${to} -d ${thereToo} >/dev/null 2>&1 &); sleep 1`);
      further.push(pass(to));
    }
    await Promise.all(further);
  };
  // Once both builder connections are free, use them to finish the
  // missed copies directly. Keep the final attempt open on a slow route.
  const retry = async () => {
    for (let to; (to = again.shift());) {
      const url = `http://${HUB}:${port}`;
      try { await take(url, to, BRISK); }
      catch { await take(url, to, '--connect-timeout 8'); }
      await good(to, again);
    }
  };
  try {
    await Promise.all([pass(HUB), pass(HUB)]);
    await Promise.all([retry(), retry()]);
  } finally { here.stdin.end(); await Promise.all(offers.map(a => on(a, `pkill -f '[h]ttp.server ${port}'; true`))); }
}
const data = (...only) => copies(only.length ? only : [...alive(), book.spare].filter(Boolean)).all;
// all: every machine has its files. has(ADDRESS): that one has them. Eleven VMs once waited ten minutes for the slow line of the twelfth
function copies(to) {
  const has = new Map(to.map(a => [a, Promise.withResolvers()])), all = copy(to, a => has.get(a).resolve());
  all.catch(e => { for (const p of has.values()) { p.promise.catch(() => {}); p.reject(e); } });
  return {all, has: a => has.get(a).promise};
}
async function copy(where, complete) {
  const files = json(GAME + '/data.json'), begun = Date.now(), sent = {}, lacks = new Map;
  await Promise.all(where.map(async address => {
    const mine = files.filter(f => f[3].includes([front, book.spare].includes(address) ? 'gateway' : 'worker'));
    const names = new Set((await tell(address, `mkdir -p ${DATA_THERE}/maps ${THERE}; ln -sfnT ../data/maps ${THERE}/maps; cd ${DATA_THERE}; while read -r size path; do [ "$(stat -Lc %s "$path" 2>/dev/null)" = "$size" ] || echo "$path"; done`, mine.map(f => `${f[1]} ${f[0]}\n`).join(''))).split('\n').filter(Boolean));
    sent[address] = names.size;
    if (names.size) lacks.set(address, mine.filter(f => names.has(f[0])));
    else complete(address);
  }));
  const list = to => lacks.get(to).map(f => f[0] + '\n').join('');
  await relay([...lacks.keys()], DATA, DATA_THERE, (from, to, how) => tell(to, `cd ${DATA_THERE} && xargs -d '\\n' -I {} curl -sf ${how} --limit-rate ${NETWORK}k --create-dirs -o {} ${from}/{}`, list(to), 1800), async (to, waiting) => {
    await tell(to, `cd ${DATA_THERE}; bad=$(sha256sum -c --quiet - 2>/dev/null | sed -n 's/: FAILED.*//p'); [ -z "$bad" ] || { echo "$bad" | xargs -d '\\n' rm -f; echo "Not the same after the copy: $bad" >&2; exit 1; }`, lacks.get(to).map(f => `${f[2]}  ${f[0]}\n`).join(''));
    complete(to);
    return waiting.every(a => lacks.get(a).every(f => lacks.get(to).includes(f)));
  });
  console.log(JSON.stringify({data: sent, seconds: (Date.now() - begun) / 1000}));
}

async function bank(...added) {
  for (const a of added) if (!workers.includes(a)) workers[workers.includes(null) ? workers.indexOf(null) : workers.length] = a;
  machines.splice(1, Infinity, ...workers);
  writeFileSync(HOME + '/machines.json', JSON.stringify(book, null, 1));
  await keys();
  await Promise.all(added.map(async a => {
    // The saved image of the benchmark's workers brings most files along
    await on(a, `mkdir -p ${DATA_THERE} ${THERE}/cache/heads; cd ~/bench-data 2>/dev/null || exit 0; [ -e ../${DATA_THERE}/maps ] || mv data/maps ../${DATA_THERE}/; [ ! -d cache/heads ] || find cache/heads -type f -name '*.head' -exec mv -n -t ../${THERE}/cache/heads {} +`);
    await run(900, 'rsync', '-a', '--ignore-existing', '--bwlimit=' + Math.ceil(NETWORK / added.length), '-e', 'ssh ' + SSH.join(' '), DATA + '/heads/', `user@${a}:${THERE}/cache/heads/`);
  }));
  await Promise.all([data(...added), feeds(...added)]);
  await run(20, 'sudo', 'systemctl', 'restart', 'cpuw-guard'); // it knows only the machines of its own start
}

function drop(...gone) {
  for (const [i, a] of workers.entries()) if (gone.includes(a)) workers[i] = null;
  for (const s of SLOTS) if (read(s)) writeFileSync(`${HOME}/slot${s}.json`, JSON.stringify({...read(s), banks: read(s).banks.filter(a => !gone.includes(a))}));
  writeFileSync(HOME + '/machines.json', JSON.stringify(book, null, 1));
}

const off = units => `for u in ${units}; do sudo systemctl disable -q --now $u 2>/dev/null; done; true`; // one by one: a single name that is not there would keep all the others running
async function spare(address) {
  drop(address);
  book.spare = address;
  writeFileSync(HOME + '/machines.json', JSON.stringify(book, null, 1));
  const kept = HOME + '/front', from = async (path, ...more) => run(300, 'rsync', '-a', ...more, '-e', 'ssh ' + SSH.join(' '), `user@${front}:${path}/`, `${kept}/${path.split('/').at(-1)}/`);
  mkdirSync(kept, {recursive: true, mode: 0o700});
  await on(address, `${off('cpuw-air cpuw-world ' + SLOTS.map(s => 'cpuw-worker' + s).join(' '))}; mkdir -p ${DATA_THERE}/server ${THERE}; ln -sfnT ../data/maps ${THERE}/maps`);
  await Promise.all([data(address), from(THERE, '--delete', '--exclude=/worker'), from(DATA_THERE + '/server'), from('/etc/systemd/system', '--include=cpuw-air.service', '--include=cpuw-world.service', '--include=cpuw-orbits.service', '--include=cpuw-gateway?.service', '--exclude=*')]);
  await Promise.all([sync(kept + '/game/', address, THERE), sync(kept + '/server/', address, DATA_THERE + '/server'), sync(kept + '/system/', address, 'cpuw/units')]);
  await on(address, 'sudo cp cpuw/units/*.service /etc/systemd/system/ && sudo systemctl daemon-reload');
  console.log(JSON.stringify({spare: address}));
}
// Both VMs change their name in the private network by themselves, since their connection to here goes away
async function swap() {
  const there = book.spare, begun = Date.now(), all = ['cpuw-air', 'cpuw-world', 'cpuw-orbits', ...SLOTS.map(s => 'cpuw-gateway' + s)].join(' ');
  if (!there) throw Error('No spare stands ready');
  for (const name of Object.keys(LINKS)) if (/^some /m.test(await LINKS[name].read())) throw Error('Players on trial would fall to the old game and lose their places. End the trial first');
  const [is, was, active] = await Promise.all([on(front, 'cat cpuw/net.json'), on(there, 'cat cpuw/net.json'), on(front, `for u in ${all}; do systemctl is-active -q $u && echo $u; done; true`)]), running = active.split('\n');
  await run(120, 'ssh', ...SSH, 'user@' + there, `cat $(find -L ${THERE}/slot* ${DATA_THERE} -type f) > /dev/null; true`); // from memory a gateway starts in 20 s, from the disk in 40
  // The old game does not know where our players are. So for this time no link names it as the second choice, and the pages try again until our gateway is back
  const links = [];
  for (const name of Object.keys(LINKS)) if (await serving(name) !== 'live') links.push([name, await LINKS[name].read()]);
  const lines = text => text.split('\n').map(l => l.trim()).filter(Boolean);
  for (const [name, text] of links) await LINKS[name].write(lines(text).filter(l => l.startsWith('page ') || ours.includes(l)).join('\n') + '\n');
  try { await swapped(there, all, is, was, running); } finally { for (const [name, text] of links) await LINKS[name].write(text); }
  console.log(JSON.stringify({swapped: (Date.now() - begun) / 1000, running}));
}
async function swapped(there, all, is, was, running) {
  await Promise.all([put(there, 'cpuw/net.next', is, '600'), put(front, 'cpuw/net.next', was, '600')]);
  const become = (a, then) => on(a, `(sudo setsid nohup sh -c 'sleep 1; mv /home/user/cpuw/net.next /home/user/cpuw/net.json; systemctl restart cpuw-net; ${then}' >/dev/null 2>&1 &)`);
  await on(front, off(all));
  // The places of all players come along
  for (const s of SLOTS) for (const f of ['.kept-flights-v1.bin', '.daylight-v1.json']) await run(20, 'sh', '-c', `ssh ${SSH.join(' ')} user@${front} 'cat ${THERE}/slot${s}/${f} 2>/dev/null || exit 9' > ${HOME}/front/moved && ssh ${SSH.join(' ')} user@${there} 'umask 077; cat > ${THERE}/slot${s}/${f}' < ${HOME}/front/moved || true`);
  await Promise.all([become(front, ':'), become(there, `sleep 1; systemctl enable -q ${running.join(' ')}; systemctl restart ${running.join(' ')}`)]);
  for (const a of [front, there]) await run(5, 'ssh-keygen', '-R', a).catch(() => {}); // the same addresses, the other machines
  delete book.spare; // the VM that was the front is not good enough to be the spare
  writeFileSync(HOME + '/machines.json', JSON.stringify(book, null, 1));
  // Until every slot that ran has half of its drawing VMs back, at most 40 s
  for (const end = Date.now() + 40000; Date.now() < end; await sleep(500)) if ((await Promise.all(SLOTS.filter(s => running.includes('cpuw-gateway' + s)).map(async s => drawing(await health(s).catch(() => ({connected: []}))) >= read(s).banks.length / 2))).every(Boolean)) return;
  throw Error('The gateway did not come back');
}

// ---- one version
// The last bit of sin, exp and others depends on the C library, and on FMA and AVX2. One strip from a VM with another one would not fit the strips beside it.
const LIKE = `getconf GNU_LIBC_VERSION; for f in fma avx2; do grep -m1 '^flags' /proc/cpuinfo | grep -qw $f || echo "the processor lacks $f"; done`;
const BUILT = `${HOME}/built/${VERSION}`; // gateway, workers and dealer of one commit belong together. Objects that did not change are taken from earlier builds
// Never here: this VM watches over the players, and two builds at once took all its memory. book.build is a VM that does nothing else
async function build() {
  const begun = Date.now(), at = book.build, there = `cpuw/built/${VERSION}`, tools = HOME + '/../rattle-toolchain/';
  if (existsSync(BUILT + '/worker') && existsSync(BUILT + '/deal')) return; // the same commit always gives the same files
  // The benchmark compiles the same commit for its flights, for 10 minutes and more: it hears of it now, not after this build
  mkdirSync(HOME + '/checks', {recursive: true});
  if (!['ask', 'json'].some(e => existsSync(`${HOME}/checks/${VERSION}.${e}`))) writeFileSync(`${HOME}/checks/${VERSION}.ask`, '');
  if (!at || at === '10.88.0.1') throw Error('No VM to build on: name one as "build" in machines.json');
  await on(at, `mkdir -p cpuw/versions ${there} cpuw-build/objects; ln -sfn ~/cpuw-build/objects ${there}/objects`);
  await Promise.all([sync(import.meta.dirname.replace(/platform.deploy.builder$/, ''), at, 'cpuw/versions/' + VERSION, '--delete'), sync(tools, at, 'rattle-toolchain'),
    tell(at, 'dpkg -s libyuv-dev libx264-dev >/dev/null 2>&1 || { sudo apt-get update -q; sudo DEBIAN_FRONTEND=noninteractive apt-get install -yq libyuv-dev libx264-dev; } >/dev/null', '', 180)]);
  const [library, ...lacks] = (await on(at, LIKE)).split('\n');
  if (lacks.length) throw Error(`The VM that builds: ${lacks.join(', ')}`);
  // It takes the VM from compiles.mjs
  await tell(at, `sudo systemctl stop -q cpuw-main 2>/dev/null; CPUW_BUILD=~/${there} python3 cpuw/versions/${VERSION}/game/build.py`, '', 1500);
  mkdirSync(BUILT, {recursive: true});
  writeFileSync(BUILT + '/library', library);
  await run(300, 'rsync', '-aL', '--exclude=objects', '--exclude=work', '--exclude=link', '--bwlimit=' + NETWORK, '-e', 'ssh ' + SSH.join(' '), `user@${at}:${there}/`, BUILT + '/');
  console.log(JSON.stringify({built: (Date.now() - begun) / 1000}));
}

const settings = (kind, extra) => Object.entries({...json(`${GAME}/settings/${kind}.json`), ...extra})
  .map(([k, v]) => `${k}="${String(v).replaceAll('{game}', FULL).replaceAll('{cache}', FULL + '/cache').replace(/["\\$`]/g, '\\$&')}"\n`).join('');

// A worker with 25 GB may need more than 20 s to end
const stop = (slot, at = alive()) => Promise.all(at.map(a => run(60, 'ssh', ...SSH, 'user@' + a, `sudo systemctl disable -q --now cpuw-${a === front ? 'gateway' : 'worker'}${slot} 2>/dev/null; true`)));

// The gateway asks each 200 times in ten seconds. Every picture waits for its slowest VM: one that lost 9% of its packets held up all pictures of a player
export const STOLEN = 5, ENOUGH = 12;
const LOST = 1, FAR = 5, STOOD = 100; // percent, ms for the mean, and ms for the longest standstill of a VM and for the latest of its answers
async function lines(banks, from = front) {
  const told = await tell(from, `for a in ${banks.join(' ')}; do (echo $a $(ping -c 200 -i .05 -s 1200 -q $a | sed -nE 's/.* ([0-9.]+)% packet loss.*/\\1/p; s/^rtt [^=]*= [0-9.]*\\/([0-9.]*)\\/([0-9.]*).*/\\1 \\2/p')) & done; wait`, '', 40);
  return new Map(told.split('\n').map(l => l.split(' ')).map(([a, lost, ms, latest]) => [a, {packets_lost: +lost, way_ms: +(ms ?? 999), latest_ms: +(latest ?? 999)}]));
}
// Some hosts give a VM nothing for up to 0.3 s now and then. The mean of the stolen time hides it, so a clock on the VM looks (see game/standstill.py): the longest time in ms, how many over 15, and the most MB read from the disk in a second
const CLOCK = readFileSync(import.meta.dirname + '/../game/standstill.py', 'utf8');
const stood = async (banks, seconds) => new Map((await Promise.all(banks.map(a => tell(a, `sudo chrt -f 1 python3 - ${seconds}`, CLOCK, seconds + 20).then(t => [a, {stood_ms: +t.split(' ')[0], stood_often: +t.split(' ')[1], disk_mb_s: +t.split(' ')[2]}], () => null)))).filter(Boolean));
// At rest a VM shows nothing of a busy host: four that lost 8 to 25 % as soon as a player came had passed
const LOADED = readFileSync(import.meta.dirname + '/../game/loaded.py', 'utf8'), robbed = async banks => new Map(await Promise.all(banks.map(async a => [a, +await tell(a, 'python3 -', LOADED, 30).catch(() => 100)])));
export async function judged(banks) {
  const [ways, still] = await Promise.all([lines(banks), stood(banks, 20)]), lost = await robbed(banks); // after the others: the load would spoil them
  for (const [a, w] of ways) Object.assign(w, still.get(a), {stolen: lost.get(a)});
  const good = banks.filter(a => { const w = ways.get(a); return w?.packets_lost <= LOST && w.way_ms <= FAR && w.latest_ms <= STOOD && w.stood_ms <= STOOD && w.stolen <= STOLEN; }), bad = banks.filter(a => !good.includes(a));
  if (bad.length) console.log(JSON.stringify({bad_line: Object.fromEntries(bad.map(a => [machines.indexOf(a) + 1, ways.get(a) ?? 'silent']))}));
  return {good, bad};
}
// Before a tour that decides something, and right before a version opens: its VMs under full load once more, and the bad ones leave it
async function fit(slot) {
  if (used(await health(slot))) throw Error('Somebody flies there, and the load would cost pictures');
  const {banks} = read(slot), first = (await judged(banks)).bad, failed = [first]; // ten seconds say little: one with 3 of 200 packets lost and one that stood still for 105 ms had to load for five minutes again
  for (let n = 0; n < 2 && first.length; n++) failed.push((await judged(first)).bad);
  const bad = first.filter(a => failed.filter(f => f.includes(a)).length > 1), good = banks.filter(a => !bad.includes(a));
  if (good.length < ENOUGH) throw Error(`Only ${good.length} of its VMs are good, it needs ${ENOUGH}`);
  if (bad.length) await end(slot, ...bad);
  console.log(JSON.stringify({good: good.length, ended: bad.map(a => machines.indexOf(a) + 1)}));
}
async function chosen(asked) {
  const library = cat(BUILT + '/library'), unlike = Object.fromEntries((await Promise.all(asked.map(async a => {
    const [its, ...lacks] = (await on(a, LIKE)).split('\n');
    return [a, [...(its === library ? [] : [`${its} instead of ${library}`]), ...lacks].join(', ')];
  }))).filter(([, why]) => why)), banks = asked.filter(a => !unlike[a]);
  if (banks.length < asked.length) console.log(JSON.stringify({refused: unlike}));
  const {good} = await judged(banks);
  if (!good.length) throw Error('None of these VMs is good enough');
  return good;
}
// The last step before VMs leave a version: no player is on it, and the version that `turn back` leads to keeps enough of them for a player
async function leaves(slot, banks) {
  const mine = read(slot)?.banks ?? [], left = mine.filter(b => !banks.includes(b)).length;
  if (left === mine.length) return;
  const live = await serving('link') === slot;
  if (!live && left < ENOUGH && await back('link').catch(() => null) === slot) throw Error(`The way back would keep ${left} VMs, it needs ${ENOUGH}`);
  const h = await health(slot).catch(() => null);
  if (h && (live ? flying : used)(h)) throw Error('Somebody flies on the version that some of these VMs draw for');
}
async function start(slot, ...asked) {
  await build();
  const banks = await chosen(asked);
  const s = 100 * slot, at = `${THERE}/slot${slot}`;
  const gates = [front, book.spare].filter(Boolean), files = copies([...gates, ...banks]);
  await Promise.all(gates.map(files.has));
  if (read(slot)) await through(slot, 'front', false).catch(() => {}); // the version before may have been tested there
  await leaves(slot, read(slot)?.banks ?? []);
  await stop(slot);
  await Promise.all([gateway(slot, s, at), draw(slot, s, at, banks, files, front), files.all]);
  writeFileSync(`${HOME}/slot${slot}.json`, JSON.stringify({version: VERSION, banks}));
}

async function add(slot, ...asked) {
  if (read(slot)?.version !== VERSION) throw Error(`Slot ${slot} runs ${read(slot)?.version}, not ${VERSION}`);
  await build();
  const banks = await chosen(asked);
  await draw(slot, 100 * slot, `${THERE}/slot${slot}`, banks, copies(banks), gate(slot));
  writeFileSync(`${HOME}/slot${slot}.json`, JSON.stringify({...read(slot), banks: [...new Set([...read(slot).banks, ...banks])]})); // the watch may have changed it meanwhile
}

export const read = slot => existsSync(`${HOME}/slot${slot}.json`) ? json(`${HOME}/slot${slot}.json`) : null;
const linked = slot => `cd ${FULL}/slot${slot}; for f in keys aircache flux; do ln -sfn ../$f $f; done`;
// After quiet hours VMs read hundreds of MB from their disks, and a player waited 10 s. With these a VM keeps 1 GB free, never stops a thread to make large pages, and reads 2 MB at once.
// 20 minutes with three players: nothing was put on the disk, and nothing was killed. They hold after a restart of the VM
const MEMORY = `printf 'vm.min_free_kbytes=1048576\\nvm.compaction_proactiveness=0\\n' | sudo tee /etc/sysctl.d/98-cpuw.conf >/dev/null; printf 'w /sys/kernel/mm/transparent_hugepage/defrag - - - - never\\nw /sys/block/vd*/queue/read_ahead_kb - - - - 2048\\n' | sudo tee /etc/tmpfiles.d/cpuw.conf >/dev/null; sudo sysctl -q -p /etc/sysctl.d/98-cpuw.conf; sudo systemd-tmpfiles --create /etc/tmpfiles.d/cpuw.conf`;
async function draw(slot, s, at, banks, files, destination) {
  if (destination !== front && (!book.spare || destination !== book.spare)) throw Error('Unknown destination for workers');
  const way = road(slot), direct = destination === front ? way.back : way.there;
  for (const other of SLOTS.filter(o => o !== slot)) { // a bank has the memory for one version
    const there = read(other);
    if (!there?.banks.some(b => banks.includes(b))) continue;
    await leaves(other, banks);
    await stop(other, banks);
    writeFileSync(`${HOME}/slot${other}.json`, JSON.stringify({...there, banks: there.banks.filter(b => !banks.includes(b))}));
  }
  const sum = (await run(60, 'sha256sum', BUILT + '/worker')).slice(0, 64), same = async a => await on(a, `sha256sum ${at}/worker 2>/dev/null | cut -c1-64`) === sum;
  const start = async a => {
    await files.has(a);
    if (!shared.includes(a)) await on(a, MEMORY);
    // A bank of our own has room for all places in memory. Otherwise they go to its disk, and its worker waits for that
    await put(a, at + '/env', settings('worker', shared.includes(a) ? {} : {PERI_PLACE_LIMIT: 24500}));
    // The live game's own services on a shared bank come first
    await on(a, `mkdir -p ${FULL}/cache/heads; ${linked(slot)}; printf '[Slice]\\nCPUWeight=10\\nIOWeight=10\\n' | sudo tee /etc/systemd/system/cpuw.slice >/dev/null`);
    // A worker dropped during a test can still point at the spare gateway.
    // Restore this slot's route on the assigned machine before its first connection.
    await direct(a);
    await unit(a, `cpuw-worker${slot}`, `WorkingDirectory=${FULL}/slot${slot}\nEnvironmentFile=${FULL}/slot${slot}/env\nExecStart=${FULL}/slot${slot}/worker ${front} ${9443 + s} 16\nLimitSTACK=32M\nLimitCORE=0\nSlice=cpuw.slice\nMemoryMax=${shared.includes(a) ? 24 : 30}G\nMemorySwapMax=0`);
  };
  // Each begins as soon as it has its files and the program: six good ones once waited four minutes for the slow line of one
  const lacks = [], begun = [], begin = a => begun.push(start(a).then(() => null, e => e)); // an error waits until the others have begun too
  await Promise.all(banks.map(async a => await same(a) ? begin(a) : lacks.push(a)));
  await relay(lacks, BUILT, at, (from, a, how) => tell(a, `mkdir -p ${at} && curl -sf ${how} -o ${at}/worker.new ${from}/worker && chmod 755 ${at}/worker.new && mv ${at}/worker.new ${at}/worker`, '', 300),
    async a => { if (!await same(a)) throw Error(`${a}: the program is not the same after the copy`); begin(a); return true; });
  const wrong = (await Promise.all(begun)).find(Boolean);
  if (wrong) throw wrong;
}
const gateway = (slot, s, at) => Promise.all([front, book.spare].filter(Boolean).map(a => gatewayOn(a, slot, s, at)));
async function gatewayOn(a, slot, s, at) {
  for (const f of ['server', 'page']) await sync(`${GAME}/${f}/`, a, `${at}/${f}`, '--delete', '--exclude=*.node', '--exclude=strands.bin');
  for (const f of ['package.json', 'data.json']) await sync(`${GAME}/${f}`, a, at);
  await sync(GAME + '/settings', a, at, '--delete');
  await sync(BUILT + '/deal', a, at);
  await sync(GAME + '/config.json', a, at);
  await put(a, at + '/env', settings('gateway', {PERI_RELEASE: VERSION, PERI_FLIGHTS: FULL + '/flight-data', PERI_PORTS: s, PORT: 8101 + slot, PERI_LISTEN: front, PERI_BESIDE: [...SLOTS.filter(o => o !== slot).map(o => `${FULL}/slot${o}`), FULL + '/live'].join(':') /* live: a copy of the old game's places while players move */}));
  await on(a, `${linked(slot)}; ln -sfn ../node_modules node_modules; ln -f ${HOME}/data/server/* server/; rm -f server/land*.node; for d in gravity ice; do mkdir -p $d; for f in ca.crt worker.crt worker.key; do ln -sfn ../../keys/$f $d/$f; done; echo 127.0.0.1 > $d/host; done`);
  await sync(BUILT + '/land.node', a, at + '/server');
  await unit(a, `cpuw-gateway${slot}`, `WorkingDirectory=${FULL}/slot${slot}\nEnvironmentFile=${FULL}/slot${slot}/env\nExecStart=${NODE} server/main.mjs\nMemoryMax=16G`, a === front);
}

const gate = slot => read(slot)?.through ?? front, sleep = ms => new Promise(r => setTimeout(r, ms));
export const url = slot => `http://${gate(slot)}:${8101 + slot}/`;
export const health = async slot => (await fetch(url(slot) + 'health', {signal: AbortSignal.timeout(4000)})).json();
const drawing = h => h.connected.filter(c => !c.syncing).length;
export const flying = h => h.pilots - h.streams.filter(robot).length; // people
export const used = h => h.pilots - h.streams.filter(s => s.player === WARM.player).length; // people and tests, not the one that keeps the VMs warm

async function ready(slot, limit = 900) {
  const {banks, version, draws = version} = read(slot), wanted = banks.length, begun = Date.now();
  for (let good = 0; good < 3; await sleep(1000)) {
    const h = await health(slot).catch(() => null), n = h ? drawing(h) : 0;
    good = n >= wanted && h.world.every(w => w.online && w.age != null) ? good + 1 : 0;
    if (Date.now() - begun > limit * 1000) throw Error(`Only ${n} of ${wanted} banks draw after ${limit} s`);
  }
  // Strips of one picture come from many banks, and two builds of the same code do not draw the same grass
  // Reading the entire cold executable can take longer than a short
  // status query. Check the actual processes against the built file.
  const [expected, ...programs] = await Promise.all([
    run(90, 'sha256sum', `${HOME}/built/${draws}/worker`),
    ...banks.map(b => run(90, 'ssh', ...SSH, 'user@' + b,
      `sudo sha256sum /proc/$(systemctl show cpuw-worker${slot} -p MainPID --value)/exe`)),
  ]);
  const hash = expected.slice(0, 64);
  if (!wanted || !/^[0-9a-f]{64}$/.test(hash) || programs.some(p => p.slice(0, 64) !== hash))
    throw Error('A drawing VM is not running the worker built for ' + draws);
  console.log(JSON.stringify({ready: slot, seconds: (Date.now() - begun) / 1000}));
}

// ---- tests through the spare gateway
// A test player and a real one on the same gateway VM disturb each other: once all lines to the drawing VMs went from 3 to 170 ms, and the player waited 3 s for a picture.
// So for the tests the drawing VMs of a slot find the spare VM under the address of the front. They connect again and keep everything they have loaded. A restart of a VM ends it
function road(slot) {
  const ports = [9443, 9445, 9446, 9450].map(p => p + 100 * slot), run = `/run/systemd/system/cpuw-gateway${slot}.service.d`, to = book.spare;
  const rule = `OUTPUT -d ${front} -p tcp -m multiport --dports ${ports} -m comment --comment cpuw-through${slot} -j DNAT --to-destination ${to}`;
  const straight = `for n in $(sudo iptables -t nat -L OUTPUT --line-numbers -n | grep cpuw-through${slot} | cut -d' ' -f1 | sort -rn); do sudo iptables -t nat -D OUTPUT $n; done`; // by its name: the rule of an earlier version may have other ports
  const anew = `sudo ss -K 'dst ${front} and ( ${ports.map(p => 'dport = :' + p).join(' or ')} )' >/dev/null`;
  return {
    async open() {
      await put(to, `${THERE}/slot${slot}/.daylight-v1.json`, await on(front, `cat ${THERE}/slot${slot}/.daylight-v1.json`), '600'); // the same hour as for the players
      await on(to, `sudo mkdir -p ${run}; echo 'PERI_LISTEN="${to}"' > ${FULL}/slot${slot}/through; printf '[Service]\\nEnvironmentFile=${FULL}/slot${slot}/through\\n' | sudo tee ${run}/through.conf >/dev/null; sudo systemctl daemon-reload; ${straight}; sudo iptables -t nat -I ${rule}; sudo systemctl start cpuw-air cpuw-world cpuw-orbits; sudo systemctl restart cpuw-gateway${slot}`);
      // From the disk it took 95 s until it listens
      for (const end = Date.now() + 180000; ; await sleep(500)) { if (await fetch(`http://${to}:${8101 + slot}/health`, {signal: AbortSignal.timeout(2000)}).then(r => r.ok, () => false)) break; if (Date.now() > end) throw Error('The spare gateway does not start'); }
    },
    close: () => on(to, `sudo systemctl stop cpuw-gateway${slot}; ${straight}; sudo rm -rf ${run}; sudo systemctl daemon-reload; [ -n "$(ls -d /run/systemd/system/cpuw-gateway?.service.d 2>/dev/null)" ] || sudo systemctl stop cpuw-air cpuw-world cpuw-orbits; true`).catch(e => console.log('The spare gateway: ' + e.message)),
    there: a => on(a, `${straight}; sudo iptables -t nat -I ${rule}; ${anew}; true`),
    back: a => on(a, `${straight}; ${anew}; true`),
  };
}
async function through(slot, where, wait = true) {
  const {banks, ...there} = read(slot), to = where === 'spare' ? book.spare : front, way = road(slot);
  if (!to || !['spare', 'front'].includes(where)) throw Error('through SLOT spare|front, and a spare gateway');
  if (to !== front && await serving('link') === slot) throw Error('The players stay on the front');
  if (gate(slot) === to) return;
  if (to !== front) {
    await way.open();
    await Promise.all(banks.map(way.there));
  } else {
    await Promise.all(banks.map(way.back));
    await way.close();
  }
  delete there.through;
  writeFileSync(`${HOME}/slot${slot}.json`, JSON.stringify({...there, banks, ...(to === front ? {} : {through: to})}));
  if (wait) await ready(slot, 120);
}

// ---- a set that lost VMs gets others, see refill.mjs
// A spare gets what the others of the set have, and draws for the spare gateway alone. `tour` flies there. Only when it has seen everything, the spare goes over to the players' gateway.
// Loaded and cold it would hold up the pictures: one that joined at 04:52 and had seen few towns made a picture take 6 s
export async function refill(slot, a, tour) {
  const {version, draws = version, banks, through: other} = read(slot), at = `${THERE}/slot${slot}`, name = `cpuw-worker${slot}`, way = road(slot), machine = machines.indexOf(a) + 1;
  if (other) throw Error(`Slot ${slot} is in a test at the spare gateway`);
  if (!workers.includes(a) || SLOTS.some(s => read(s)?.banks.includes(a))) throw Error(`Machine ${machine} is no spare`);
  const file = `${HOME}/built/${draws}`, sum = (await run(60, 'sha256sum', file + '/worker')).slice(0, 64), same = async b => await on(b, `sha256sum ${at}/worker 2>/dev/null | cut -c1-64`) === sum, peer = banks[0];
  if (!await same(peer)) throw Error('The set runs another program than the one of its version here');
  try {
    await run(900, 'node', `${HOME}/versions/${draws}/platform/deploy/builder/game.mjs`, 'data', a);
    await stop(slot, [a]);
    if (!await same(a)) await relay([a], file, at, (from, b, how) => tell(b, `mkdir -p ${at} && curl -sf ${how} -o ${at}/worker.new ${from}/worker && chmod 755 ${at}/worker.new && mv ${at}/worker.new ${at}/worker`, '', 300), same);
    if (!await same(a)) throw Error('The program is not the same after the copy');
    await put(a, at + '/env', await on(peer, `cat ${at}/env`));
    await put(a, `/tmp/${name}.service`, await on(peer, `cat /etc/systemd/system/${name}.service`) + '\n');
    await on(a, MEMORY);
    await way.open();
    await way.there(a); // before its program begins, so the players' gateway never hears of it
    await on(a, `mkdir -p ${FULL}/cache/heads; ${linked(slot)}; printf '[Slice]\\nCPUWeight=10\\nIOWeight=10\\n' | sudo tee /etc/systemd/system/cpuw.slice >/dev/null; sudo mv /tmp/${name}.service /etc/systemd/system/ && sudo systemctl daemon-reload && sudo systemctl enable -q ${name} && sudo systemctl restart ${name}`);
    const url = `http://${book.spare}:${8101 + slot}/`, draw = async () => (await (await fetch(url + 'health', {signal: AbortSignal.timeout(4000)})).json()).connected.some(c => c.id === machine && !c.syncing);
    for (const end = Date.now() + LOADING * 1000; !await draw().catch(() => false); await sleep(1000)) if (Date.now() > end) throw Error(`It does not draw after ${LOADING} s`);
    const places = await tour(url, version);
    if (!(await judged([a])).good.length) throw Error('It is not good enough');
    if (read(slot)?.version !== version) throw Error('The slot has another version now');
    while (flying(await health(slot))) await sleep(1000); // hands off while a person flies
    appendFileSync(HOME + '/drawn.jsonl', places.map(place => JSON.stringify({at: Math.floor(Date.now() / 1000), slot, version, place, machines: [machine]}) + '\n').join(''));
    const now = read(slot);
    writeFileSync(`${HOME}/slot${slot}.json`, JSON.stringify({...now, banks: [...now.banks, a]}));
    await way.back(a);
  } catch (e) {
    await stop(slot, [a]).catch(() => {});
    await way.back(a).catch(() => {});
    throw e;
  } finally { if (!read(slot)?.through) await way.close(); }
}

// A version that changes nothing in the drawing program needs no other drawing VMs and no flights of the benchmark: its gateway takes the place of the one in the slot, in about a minute.
// On the spare gateway for a test, while the slot goes through it. On the front only while nobody flies there: whoever does waits until it listens again. Back: the same from the folder of the version before
async function gate_only(slot, where) {
  const there = read(slot), draws = there.draws ?? there.version, sum = async v => (await run(60, 'sha256sum', `${HOME}/built/${v}/worker`)).slice(0, 64), to = where === 'spare' ? book.spare : front;
  if (!['spare', 'front'].includes(where) || (there.through ?? front) !== to) throw Error(`Slot ${slot} goes through ${there.through ? 'the spare gateway' : 'the front'}: see through`);
  await build();
  if (await sum(VERSION) !== await sum(draws)) throw Error(`${VERSION} does not draw with the same program as ${draws}: it needs a start`);
  if (to === front && await serving('link') === slot && flying(await health(slot))) throw Error('Somebody flies there now');
  // The next tour moves the workers to the spare and back. A staged
  // gateway fix must follow them there, including its native land module.
  if (to === front && await serving('link') !== slot)
    await gateway(slot, 100 * slot, `${THERE}/slot${slot}`);
  else await gatewayOn(to, slot, 100 * slot, `${THERE}/slot${slot}`);
  if (to !== front) await on(to, `sudo systemctl restart cpuw-gateway${slot}`);
  else writeFileSync(`${HOME}/slot${slot}.json`, JSON.stringify({...read(slot), version: VERSION, draws})); // a test does not change what the slot is
  await ready(slot, 120);
}

// ---- eleven places, as a player sees them
const PLACES = ['sledge-town', 'garden-town', 'moon-capital', 'ocean-capital', 'monolith-street', 'canyon-rim', 'gorge', 'pass-town', 'cloud-ring', 'rock-island', 'harbour-ship']; // the ship stands before the edge of the air, seen from outside: once only it was drawn wrong, and no other place showed it
// SUN, in seconds since 1970, says when the sun stands as it does in these pictures. A later moment than now. Light changes the cost, so two versions get the same SUN.
async function places(slot, name = `places-${slot}`, sun, ...only) { // ONLY: these places instead of all
  const {banks} = read(slot), out = `${HOME}/pictures/${name}`;
  if (sun) await sunlit(slot, +sun);
  const begun = Date.now() + 60000; // a line of the watch tells about the minute before it
  writeFileSync(out + '.json', JSON.stringify(await measure(url(slot), banks, only.length ? only : PLACES, out, {stop: () => spared(slot)})));
  const of = [...machines, book.spare].indexOf(gate(slot)) + 1, when = readFileSync(HOME + '/machines.jsonl', 'utf8').split('\n').slice(-3000).filter(Boolean).map(l => JSON.parse(l)).filter(r => r.machine === of && Date.parse(r.at) >= begun && upset(r)).map(r => r.at);
  if (when.length) throw Error(`Not valid, measure again: the gateway stood still or got late answers from most VMs at ${when.join(', ')}`);
}
async function sunlit(slot, sun) {
  if (await serving('link') === slot) throw Error('The sun of the players stays as it is');
  const file = `${THERE}/slot${slot}/.daylight-v1.json`, offset = Math.round(sun - Date.now() / 1000), unit = 'cpuw-gateway' + slot;
  if (!(offset >= 0)) throw Error('The sun only goes forward');
  await on(gate(slot), `sudo systemctl stop ${unit}`);
  const day = JSON.parse(await on(gate(slot), 'cat ' + file));
  await put(gate(slot), file, JSON.stringify({...day, revision: day.revision + 1, offset}), '600');
  await on(gate(slot), `sudo systemctl start ${unit}`);
  for (const end = Date.now() + 120000; Date.now() < end; await sleep(1000)) if (await health(slot).then(h => drawing(h) >= read(slot).banks.length, () => false)) return;
  throw Error('The drawing VMs did not come back to the gateway');
}
// Tests on the front may not cost the players anything: more than half busy, or 10% fewer pictures for those who fly on the version of the link than a minute before
let usual;
async function spared(slot) {
  const at = await serving('link');
  if (at === 'live' || at === slot || gate(slot) !== front) return null;
  const rate = async () => { const v = []; for (let i = 0; i < 15; i++, await sleep(1000)) for (const s of (await health(at).catch(() => ({streams: []}))).streams) if (s.client?.fps != null) v.push(s.client.fps); return v.length ? v.reduce((a, b) => a + b) / v.length : null; };
  const idle = +(await on(front, 'top -bn2 -d2 | grep "Cpu(s)" | tail -1')).match(/([\d.]+) id/)[1], now = await rate();
  if (idle < 50) return `the gateway's VM is ${100 - idle}% busy`;
  if (usual && now !== null && now < .9 * usual) return `players get ${now.toFixed(2)} pictures per second, ${usual.toFixed(2)} before`;
  usual ??= now;
  return null;
}

// ---- the players
// The route changes first, so whoever knocks from now on knocks at the new version. Then the old one writes down where
// everyone is and lets go of them: their pages knock again within 0.2 s and go on from the same place.
const LINKS = {link: {read: more => on('10.88.0.4', 'cat cpuw/route' + (more ?? '')), write: text => put('10.88.0.4', 'cpuw/route', text)},
  test: {read: more => readFileSync(HOME + '/test-route' + (more ?? ''), 'utf8'), write: text => writeFileSync(HOME + '/test-route', text)}};
async function trial(slot, count, link = 'link') {
  const lines = (await LINKS[link].read()).split('\n').map(l => l.trim()).filter(l => l && !l.startsWith('some '));
  await LINKS[link].write([...lines, ...(+count ? [`some ${+count} tcp ${front} ${8101 + slot}`] : [])].join('\n') + '\n');
  console.log(JSON.stringify({trial: slot, players: +count, link}));
}
async function players(slot, link = 'link') {
  const [there, h] = await Promise.all([(async () => JSON.parse(await LINKS[link].read('-players.json')))(), health(slot)]);
  console.table(there.map(p => {
    const s = h.streams.find(s => s.player === p.player);
    return {player: p.player, 'on trial': p.trial, 'pictures/s': s?.fps ?? '', 'longest gap ms': s?.client?.gapMax ?? '', 'last picture ms ago': s?.sinceShown ?? '', reconnections: p.connections - 1, 'here for min': p.minutes};
  }));
}
const turns = link => { try { return readFileSync(`${HOME}/turns-${link}.jsonl`, 'utf8').trim().split('\n').map(JSON.parse); } catch { return []; } };
async function status(link = 'link') {
  const slot = await serving(link), last = turns(link).at(-1);
  if (slot === 'live' || last?.slot !== slot) throw Error('The link does not lead to a version of ours');
  const {version, since, before, why, by_itself} = last;
  console.log(JSON.stringify({version, since, machines: drawing(await health(slot)), before, why, by_itself}));
}
const ours = SLOTS.map(s => `tcp ${front} ${8101 + s}`);
// Where players fly now: a slot, or 'live' for the old game, which every route names last
export const serving = async link => (await LINKS[link].read()).split('\n').map(l => l.trim()).reduce((at, l) => at ?? (ours.includes(l) ? ours.indexOf(l) : l && !/^(page|some) /.test(l) ? 'live' : null), null);
const refused = v => { try { return readFileSync(`${HOME}/trains/${v}/no`, 'utf8').trim() || 'no'; } catch { return null; } };
// Where `turn back` leads: to the last version players had before this one that nobody said no to, wherever it is loaded, if it draws with ENOUGH VMs. If none has them: to the one with the most.
// FASTER: only to one that draws with as many VMs as now, because slow pictures do not get faster with fewer
export async function back(link, faster = false) {
  const at = await serving(link), had = [...new Set(turns(link).map(t => t.version).reverse())].filter(v => v && v !== read(at)?.version && !refused(v));
  const draws = async s => Math.min(ENOUGH, drawing(await health(s).catch(() => ({connected: []})))); // a player gets no more
  let most = faster ? await draws(at) - 1 : 4, slot = null;
  for (const v of had) { const s = SLOTS.find(s => s !== at && read(s)?.version === v), n = s === undefined ? 0 : await draws(s); if (n > most) { slot = s; most = n; } }
  if (slot === null) throw Error(`None of the versions before stands ready${faster ? ' with as many VMs' : ''}. The old game: turn live ${link}`);
  return slot;
}
// Whoever flies on a version of ours that the link named until now is let go, also from a trial. Who flies in the old game stays there until they leave.
// On the players' link a version needs the benchmark's yes in ~/cpuw/checks unless players had it before or it is the emergency version (book.safe). One with a ~/cpuw/trains/VERSION/no never gets there, also not as the way back.
async function turn(slot, link = 'link', why = 'a new version was put in', by_itself = false) {
  if (slot === 'back') slot = await back(link, by_itself === 'slow');
  if (slot !== 'live') await through(slot, 'front');
  const version = slot === 'live' ? null : read(slot).version, lines = (await LINKS[link].read()).split('\n').map(l => l.trim()).filter(Boolean);
  const draws = slot === 'live' ? null : read(slot).draws ?? version, known = version === book.safe || turns(link).some(t => t.version === version), answer = f => { try { return json(f); } catch { return {}; } };
  if (link === 'link' && version && !known && answer(`${HOME}/checks/${draws}.json`).passed !== true) throw Error(`${version} has not passed the benchmark's flights`);
  if (link === 'link' && version && refused(version)) throw Error(`${version} stays away from the players: ${refused(version)}`);
  const real = link === 'link' ? null : await serving('link'), old = SLOTS.filter(s => s !== slot && s !== real /* a test lets no real player go */ && lines.some(l => l.endsWith(ours[s]))), others = lines.filter(l => !ours.includes(l) && !l.startsWith('some '));
  await LINKS[link].write([...others.filter(l => l.startsWith('page ')), ...(slot === 'live' ? [] : [ours[slot]]), ...others.filter(l => !l.startsWith('page '))].join('\n') + '\n');
  appendFileSync(`${HOME}/turns-${link}.jsonl`, JSON.stringify({slot, version, since: new Date().toISOString().slice(0, 19) + 'Z', before: turns(link).at(-1)?.version ?? null, why, by_itself}) + '\n');
  await sleep(150);
  for (const s of old) await on(front, `curl -s -m 2 -o /dev/null http://${front}:${8101 + s}/health && sudo systemctl kill -s USR2 --kill-whom=main cpuw-gateway${s}; true`);
  console.log(JSON.stringify({turned: slot, from: old, link, why}));
}

// Every minute: what each machine's host takes away from it, its free memory and its worker's size. Lines are added to
// ~/cpuw/machines.jsonl, the newest state is in machines-now.json, without addresses, for the dashboard.
// A worker with less than LOW MB left starts again before the system kills it. One at a time: the others draw meanwhile. What the system calls available leaves out the 1 GB that
// MEMORY keeps free, and half as much again: with 3000 a healthy VM of the players was started again in the middle of a visit. While somebody flies the limit is LEFT
// The hosts under all these VMs, as the first four groups of their IPv6 address, are in ~/cpuw/hosts-away.json: heavy jobs of the project stay off them.
const LOW = 1500, LEFT = 700, LATE = 40, LOADING = 600, WHOLE = 29 * 1024; // LOADING: seconds that a worker may take from its start until it draws, usually 300
// Every picture waits for its slowest VM. In every version that is loaded, also the one behind and the next one, a VM that for two minutes loses more than STOLEN % to its host, or answers more than LATE ms later
// than the middle one, or has a bad line (see `lines`), or stands still (see `stood`), or does not draw at all because the running world reaches it too late, is ended, as long as ENOUGH
// go on drawing. While somebody flies only a silent one goes here, and `lighten` looks after slow pictures. No VM comes in: a new one has not drawn the towns yet, and then holds up
// the pictures of whoever flies there. It comes with the next version, which is warmed as a whole (warm.mjs once). A player gets at most ENOUGH, so a version starts with more than that.
// What was found and done is in ~/cpuw/exchanges.jsonl
// Standstills and late answers are short, so they are no hurry: for them alone a VM goes only 10 minutes after the last one, and late answers do not count
// when most VMs give them in the same round, because then it is the gateway or its road
// Half of the good VMs stand still for 100 to 360 ms while they draw for somebody who flies over new ground, and for 1 to 30 ms at rest, so one that draws has another limit
const SHORT = ['stood still', 'late answers'], DRAWS = 500; // ms
const lately = new Map;
let went = 0;
export const say = what => { console.log(JSON.stringify(what)); appendFileSync(HOME + '/exchanges.jsonl', JSON.stringify({at: new Date().toISOString().slice(0, 19) + 'Z', ...what}) + '\n'); };
// A gateway that stood still, or got late answers from most drawing VMs, twice in five rounds: an ALARM with the numbers. Nobody is sent to the other gateway by that
const troubled = new Map, upset = r => r.stood_ms > STOOD || r.late_vms > r.asked_vms / 2;
// A world VM that is not open for readers for two rounds: the other one goes on, but nobody stands behind it any more. Said again every half hour.
// And a VM whose time limit ends within a day, every hour: "ends" in machines.json is {ADDRESS: the time}, written by platform/deploy/limits, which also renews them. This VM cannot: it has no key for that
const shut = new Map, told = new Map;
const shortest = () => { const ends = Object.values(json(HOME + '/machines.json').ends ?? {}); return ends.length ? Math.floor((Math.min(...ends.map(e => Date.parse(e))) - Date.now()) / 36e5) : null; };
function alarm(rows) {
  for (const r of rows) if (r.role === 'world') {
    const n = r.silent ? (shut.get(r.address) ?? 0) + 1 : 0;
    shut.set(r.address, n);
    if (n % 30 === 2) say({ALARM: 'world', machine: r.machine, minutes: n, others_open: rows.filter(o => o.role === 'world' && !o.silent).length});
  }
  for (const [a, end] of Object.entries(json(HOME + '/machines.json').ends ?? {})) if (Date.parse(end) - Date.now() < 864e5 && Date.now() - (told.get(a) ?? 0) > 36e5) {
    told.set(a, Date.now());
    const r = rows.find(r => r.address === a);
    say({ALARM: 'time limit', role: r?.role ?? (a === HUB ? 'builder' : 'other'), machine: r?.machine, ends: end});
  }
  for (const r of rows) if (r.role !== 'drawing' && r.role !== 'spare' && !r.silent) {
    const all = [...troubled.get(r.address) ?? [], r].slice(-5), bad = all.filter(upset);
    troubled.set(r.address, bad.length > 1 ? [] : all); // said again only after two more
    if (bad.length > 1) say({ALARM: r.role, machine: r.machine, rounds: bad.map(({at, stood_ms, stood_often, late_vms, asked_vms, stolen}) => ({at, stood_ms, stood_often, late_vms, asked_vms, stolen}))});
  }
}
async function end(slot, ...gone) {
  await stop(slot, gone).catch(() => {}); // a silent one does not hear it
  const now = read(slot);
  writeFileSync(`${HOME}/slot${slot}.json`, JSON.stringify({...now, banks: now.banks.filter(a => !gone.includes(a))}));
}
// `follow` calls this before it sends anybody to another version because of slow pictures: the VMs that hold up the pictures now go, the three worst, as long as ENOUGH go on drawing.
// Prints how many went. The gateway gives their work to the others
const READS = 50; // MB from the disk in five seconds
// The same strip needs 1.11 times the cycles on processor family 26 model 68 as on model 2 (994 flights), so of two equal faults the VM without the better one goes
const FAST = '26/2', DEARER = 1.11, MODEL = `awk '/^cpu family/{f=$4}/^model\\t/{print f "/" $3; exit}' /proc/cpuinfo`;
async function lighten(link = 'link') {
  const slot = await serving(link);
  if (!SLOTS.includes(slot)) throw Error('The link does not lead to one of our versions');
  const h = await health(slot), draws = new Set(h.connected.filter(c => !c.syncing).map(c => machines[c.id - 1])), delays = h.nodes.map(n => n.delayMs).sort((a, b) => a - b), look = `awk '/^cpu /{print $9, $2+$3+$4+$5+$6+$7+$8+$9}' /proc/stat; awk '$1=="pgpgin"{print $2/1024}' /proc/vmstat`;
  const worst = (await Promise.all(read(slot).banks.filter(a => draws.has(a)).map(async a => {
    const [t, model] = await on(a, `${look}; sleep 5; ${look}; ${MODEL}`).then(t => t.trim().split(/\s+/)).then(t => [t.slice(0, 6).map(Number), t[6]], () => []), n = h.nodes.find(n => machines[n.id - 1] === a), late = Math.max(n?.delayMs ?? 0, n?.oldest ?? 0 /* what it still owes */) - delays[delays.length >> 1];
    const mb = t ? t[5] - t[2] : 0, stolen = t ? 100 * (t[3] - t[0]) / (t[4] - t[1]) : 100; // no answer is the worst
    return {address: a, machine: machines.indexOf(a) + 1, model, read_mb: Math.round(mb), stolen: +stolen.toFixed(1), late, bad: Math.max(mb / READS, stolen / STOLEN, late / LATE)};
  }))).filter(r => r.bad > 1).sort((a, b) => b.bad * (b.model === FAST ? 1 : DEARER) - a.bad * (a.model === FAST ? 1 : DEARER)).slice(0, Math.max(0, Math.min(3, draws.size - ENOUGH)));
  if (worst.length) await end(slot, ...worst.map(r => r.address));
  say({slot, left_out: worst.map(({address, bad, ...r}) => r), others: draws.size - worst.length});
  console.log(worst.length);
}
async function exchange(rows) {
  const live = await serving('link');
  for (const slot of SLOTS) if (read(slot) && !read(slot).through) await look_at(slot, rows, slot === live);
}
async function look_at(slot, rows, live) {
  const mine = rows.filter(r => r.role === 'drawing' && r.slot === slot).sort((a, b) => (a.model === FAST) - (b.model === FAST)), all_late = rows.some(r => r.role === 'gateway' && r.late_vms > r.asked_vms / 2), faults = r => r.silent ? ['silent'] : [r.away && r.worker_s > LOADING && 'away', r.packets_lost > LOST && 'packets', r.way_ms > FAR && 'far', r.stolen > STOLEN && 'stolen', r.stood_ms > DRAWS && 'stood still', r.latest_ms > DRAWS && !all_late && 'late answers', r.late > LATE && 'late'].filter(Boolean);
  for (const a of lately.keys()) if (!rows.some(r => r.address === a && r.role === 'drawing')) lately.delete(a);
  for (const r of mine) lately.set(r.address, [...(lately.get(r.address) ?? []), faults(r)].slice(-3));
  const calm = Date.now() - went > 600000, bad = mine.find(r => { const v = lately.get(r.address); return v.length === 3 && v[0].some(f => (calm || !SHORT.includes(f)) && v.every(x => x.includes(f))); });
  if (bad) {
    const others = mine.filter(r => r !== bad && !r.silent && !r.away).length, {address, at, role, busy, free_mb, worker_mb, worker_s, ...what} = bad;
    // Asked again now, not once a minute. Hands off while somebody flies: then only one that says nothing at all goes, and `lighten` looks after slow pictures
    const flies = (live ? flying : used)(await health(slot).catch(() => ({pilots: 1, streams: []}))) > 0, goes = others >= ENOUGH && (!flies || faults(bad).some(f => ['silent', 'away'].includes(f)));
    lately.delete(address); // said again after three more minutes
    say({...what, set: live ? 'live' : 'behind', why: faults(bad), others, ended: goes});
    if (goes) {
      went = Date.now();
      await end(slot, address);
    }
  }
}
const HOST = `awk '$4=="00"{print substr($1,1,16); exit}' /proc/net/if_inet6`, dotted = h => h.match(/.{4}/g).join(':');
// A worker's service may have 30 GB with the files it holds in memory. More than WHOLE MB is an ALARM, and so is every program that the system ended for memory
async function guard() {
  const before = new Map, kept = new Map, hosts = new Map, large = new Set;
  for (const [a, asked] of [[HUB, run(9, 'sh', '-c', HOST)], ['10.88.0.4', on('10.88.0.4', HOST)]]) await asked.then(h => h.trim() && hosts.set(a, h.trim())).catch(e => console.error(e.message));
  // The clocks run for the whole round, so each round tells about the minute before it
  const clocks = async () => stood([...new Set([front, book.spare, ...SLOTS.flatMap(s => read(s)?.banks ?? [])])].filter(Boolean), 58);
  for (let restarted = null, next, still = new Map; ; still = (await next)[0]) try {
    next = Promise.all([clocks().catch(() => new Map), sleep(60000)]);
    const slotOf = a => SLOTS.find(s => read(s)?.banks.includes(a)), at = new Date().toISOString().slice(0, 19) + 'Z';
    const rows = (await Promise.all([...machines, book.spare, ...worlds].map(async (a, i) => {
      if (!a) return;
      const role = worlds.includes(a) ? 'world' : a === front ? 'gateway' : a === book.spare ? 'spare gateway' : slotOf(a) !== undefined ? 'drawing' : 'spare';
      try {
        const [cpu, free, rss, age, memory, whole, model, doors, host] = (await on(a, `grep '^cpu ' /proc/stat; awk '/MemAvailable/{print int($2/1024)}' /proc/meminfo; p=$(pgrep -xo worker); awk '/VmHWM/{h=int($2/1024)}/VmRSS/{r=int($2/1024)}/RssAnon/{a=int($2/1024)}END{print r+0,h+0,a+0}' /proc/$p/status 2>/dev/null || echo 0 0 0; ps -o etimes= -p $p 2>/dev/null || echo 0; awk '/^pgpgin /{r=$2}/^pgmajfault /{f=$2}/^compact_stall /{c=$2}/^oom_kill /{o=$2}END{print r+0,f+0,c+0,o+0}' /proc/vmstat; awk '{print int($1/1048576)}' /sys/fs/cgroup$(cut -d: -f3 /proc/$p/cgroup)/memory.current 2>/dev/null || echo 0; ${MODEL}; ${DOORS}; ${HOST}`)).split('\n');
        const now = cpu.split(/\s+/).slice(1, 9).map(Number), was = before.get(a) ?? now.map(() => 0), all = now.reduce((x, v, k) => x + v - was[k], 0);
        before.set(a, now);
        const had = kept.get(a), has = memory.split(' ').map(Number), more = had ? {read_mb: Math.round((has[0] - had[0]) / 1024), major_faults: has[1] - had[1], compact_stalls: has[2] - had[2], ended_for_memory: has[3] - had[3] || undefined} : {}; // since the round before
        kept.set(a, has);
        if (host) hosts.set(a, host.trim());
        return {at, machine: i + 1, role, slot: slotOf(a), model, stolen: +(100 * (now[7] - was[7]) / all).toFixed(1), busy: +(100 * (all - (now[3] - was[3]) - (now[4] - was[4])) / all).toFixed(1), free_mb: +free, worker_mb: +rss.split(' ')[0], worker_peak_mb: +rss.split(' ')[1], worker_own_mb: +rss.split(' ')[2], service_mb: +whole, worker_s: +age, ...more, silent: role === 'world' && doors !== '12' || undefined, address: a};
      } catch { return {at, machine: i + 1, role, slot: slotOf(a), silent: true, address: a}; }
    }))).filter(Boolean);
    const drawn = rows.filter(r => r.role === 'drawing' && !r.silent), gates = rows.filter(r => r.role.endsWith('gateway') && !r.silent);
    for (const r of [...drawn, ...gates]) Object.assign(r, still.get(r.address));
    await Promise.all(gates.map(async g => {
      const ways = await lines(drawn.map(r => r.address), g.address).catch(() => new Map);
      Object.assign(g, {asked_vms: ways.size, late_vms: [...ways.values()].filter(w => w.latest_ms > STOOD).length});
      if (g.address === front) for (const r of drawn) Object.assign(r, ways.get(r.address));
    }));
    alarm(rows);
    for (const {role, slot, machine, service_mb, worker_own_mb, free_mb, worker_s, ended_for_memory} of rows.filter(r => r.role !== 'spare')) {
      if (ended_for_memory) say({ALARM: 'ended for memory', role, slot, machine, ended_for_memory, worker_s, free_mb});
      if (service_mb > WHOLE && !large.has(machine)) say({ALARM: 'service too large', role, slot, machine, service_mb, worker_own_mb, free_mb});
      large[service_mb > WHOLE ? 'add' : 'delete'](machine);
    }
    // How much later than the middle one of its version each answers. Only pictures tell, so only while somebody flies, be it the test player that keeps them warm
    const busy = new Set;
    for (const s of SLOTS) {
      const h = await health(s).catch(() => null), delays = h?.pilots ? /* also the test player that keeps them warm */ h.nodes.map(n => n.delayMs).sort((a, b) => a - b) : [];
      if (h && flying(h)) busy.add(s);
      for (const r of rows) if (h && r.role === 'drawing' && r.slot === s) {
        r.away = h.connected.some(c => c.id === r.machine && !c.syncing) ? 0 : 1;
        if (delays.length) r.late = (h.nodes.find(n => n.id === r.machine)?.delayMs ?? 0) - delays[delays.length >> 1];
      }
    }
    appendFileSync(HOME + '/machines.jsonl', rows.map(({address, ...r}) => JSON.stringify(r) + '\n').join(''));
    writeFileSync(HOME + '/machines-now.json', JSON.stringify({at, shortest_hours: shortest(), alarm: rows.filter(r => r.role !== 'spare' && (r.silent || r.stolen > STOLEN)).map(r => ({machine: r.machine, role: r.role, stolen: r.stolen ?? null})), machines: rows.map(({address, at, ...r}) => r)}));
    writeFileSync(HOME + '/hosts-away.new', JSON.stringify({at: Math.floor(Date.now() / 1000), hosts: [...new Set([...hosts.values()].map(dotted))].sort()}));
    renameSync(HOME + '/hosts-away.new', HOME + '/hosts-away.json');
    await exchange(rows);
    if (restarted && drawing(await health(restarted.slot).catch(() => ({connected: []}))) < read(restarted.slot).banks.length) continue;
    restarted = rows.filter(r => r.role === 'drawing' && r.free_mb < (busy.has(r.slot) ? LEFT : LOW)).sort((a, b) => a.free_mb - b.free_mb)[0] ?? null;
    if (restarted) { console.log(`Machine ${restarted.machine} has ${restarted.free_mb} MB left: its worker starts again`); await on(restarted.address, `sudo systemctl restart cpuw-worker${restarted.slot}`); }
  } catch (e) { console.error(e.message); }
}

if (process.argv[1] === import.meta.filename) {
  const [what, ...args] = process.argv.slice(2);
  await (what in {keys, feeds, worlds: world, bank, drop, spare, swap, data, build, status, guard, lighten} ? {keys, feeds, worlds: world, bank, drop, spare, swap, data, build, status, guard, lighten}[what](...args) : {start, add, ready, through, gate: gate_only, places, turn, trial, players, fit, stop: s => stop(s)}[what](['live', 'back'].includes(args[0]) ? args[0] : +args[0], ...args.slice(1)));
}
