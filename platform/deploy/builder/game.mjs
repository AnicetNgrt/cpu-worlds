// Runs a version of the game on VMs of our own, beside the live one: its gateway on a front, its renderer on workers, the running
// world from the live game's feeds. Keys are made here and are only ours; the only thing the live game knows is one feed member.
//   game.mjs keys              keys for all machines in ~/cpuw/machines.json, and what the live game's list needs
//   game.mjs feeds             the receivers of the running world on all machines
//   game.mjs data              every machine gets the files of game/data.json that it lacks
//   game.mjs start SLOT        the version this file belongs to, beside what runs, SLOT 0 or 1
//   game.mjs stop SLOT
// ~/cpuw/machines.json: {"front": ADDRESS, "workers": [ADDRESS...], "feed": ADDRESS of the VM that can reach the live feeds, "live": the live game}
import {readFileSync, writeFileSync, mkdirSync, existsSync, rmSync, readdirSync} from 'node:fs';
import {execFile, execFileSync} from 'node:child_process';
import {HOME, SSH, run, on} from './remote.mjs';

const GAME = import.meta.dirname.replace(/platform.deploy.builder$/, 'game'), KEYS = HOME + '/keys', THERE = 'cpuw/game', FULL = '/home/user/' + THERE, NODE = '/usr/local/bin/node';
const {front, workers, feed, live} = JSON.parse(readFileSync(HOME + '/machines.json', 'utf8'));
const machines = [front, ...workers]; // machine N is node-N of the game, the front is node-1, as in the live game
const json = f => JSON.parse(readFileSync(f, 'utf8'));
const sync = (from, address, to, ...more) => run(300, 'rsync', '-a', ...more, '-e', 'ssh ' + SSH.join(' '), '--rsync-path', `mkdir -p ${to} && rsync`, from, `user@${address}:${to}/`);
const tell = (address, script, input, seconds = 600) => new Promise((yes, no) => {
  const p = execFile('ssh', [...SSH, 'user@' + address, script], {timeout: seconds * 1000, maxBuffer: 1 << 26}, (e, out, err) => e ? no(Error(`${address}: ${(err || e.message).trim()}`)) : yes(out.trim()));
  p.stdin.on('error', () => {}); // the answer says what went wrong
  p.stdin.end(input);
});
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
  for (const a of ['nodes', 'feeds', 'guest']) authority(a);
  const members = {};
  for (const [i, address] of machines.entries()) {
    const n = i + 1, node = identity('m' + n, 'nodes', 'node-' + n, 'worker'), reader = identity(`m${n}/feed`, 'feeds', 'node-' + (100 + n), 'worker');
    members[100 + n] = print(reader);
    writeFileSync(`${KEYS}/m${n}/ca.crt`, cat(KEYS + '/nodes.crt'));
    writeFileSync(`${KEYS}/m${n}/feed/ca.crt`, cat(KEYS + '/nodes.crt'));
  }
  identity('m1', 'nodes', 'gateway');
  // What the live game must let in: one member of an authority that has no other
  const guest = identity('m1/live', 'guest', 'node-' + live.member, 'worker');
  writeFileSync(KEYS + '/m1/live/ca.crt', cat(KEYS + '/live-ca.crt'));
  writeFileSync(KEYS + '/m1/feeds.crt', cat(KEYS + '/feeds.crt'));
  writeFileSync(KEYS + '/m1/helpers.json', JSON.stringify({base: 29, from: 30, to: 500, authorities: ['keys/feeds.crt'], members}));
  await Promise.all(machines.map((a, i) => sync(`${KEYS}/m${i + 1}/`, a, THERE + '/keys', '--delete', '--chmod=D700,F600')));
  console.log(JSON.stringify({member: live.member, fingerprint: print(guest)}));
}

// ---- services on the machines
const unit = async (address, name, text) => {
  await put(address, `/tmp/${name}.service`, `[Unit]\nDescription=CPU Worlds: ${name}\nAfter=cpuw-net.service\nStartLimitIntervalSec=0\n[Service]\nUser=user\nRestart=always\nRestartSec=1\nLimitNOFILE=16384\n${text}\n[Install]\nWantedBy=multi-user.target\n`);
  await on(address, `sudo mv /tmp/${name}.service /etc/systemd/system/ && sudo systemctl daemon-reload && sudo systemctl enable -q ${name} && sudo systemctl restart ${name}`);
};
const quiet = 'CPUWeight=20\nMemoryMax=3G'; // the old game's feeds on the same VM come first

async function feeds() {
  // Only this VM may reach the live feeds. It passes the bytes on unread; the key for them is on the front
  await sync(import.meta.dirname + '/../game/line.mjs', feed, THERE);
  await unit(feed, 'cpuw-line', `ExecStart=${NODE} ${FULL}/line.mjs ${feed} ${live.feeds} 9460 9469\n${quiet}`);
  await Promise.all(machines.map(async (a, i) => {
    const from = i ? front : feed, dir = i ? 'keys/feed' : 'keys/live', tee = i ? '' : 'Environment=PERI_TEE=1 PERI_HELPERS=1 PERI_TEE_KEYS=keys/gateway\n';
    await sync(GAME + '/feed', a, THERE + '/code', '--delete');
    await sync(GAME + '/server/helpers.mjs', a, THERE + '/code/server');
    await sync(GAME + '/server/meshwire.mjs', a, THERE + '/code/server');
    await put(a, THERE + '/subscriptions.json', JSON.stringify({master: front, ports: [9450, 9550], sources: [2, 3, 4, 5, 6, 7, 8, 9].map(c => ({channel: c, host: from, port: 9460 + c, dir, name: 'gateway'}))}));
    const shared = `WorkingDirectory=${FULL}\nExecStartPre=/bin/sh -c 'for f in aircache flux; do mkdir -p -m 700 /dev/shm/cpuw-game/$f; ln -sfn /dev/shm/cpuw-game/$f $f; done'\n${quiet}\n${tee}`;
    await unit(a, 'cpuw-air', `${shared}Environment=PERI_FLOW_TO=9445,9545 'PERI_FLOW_FROM={"port":9460,"dir":"${dir}","name":"gateway"}'\nExecStart=${NODE} code/feed/flow.mjs ${front} ${from} ${from}\nNice=10`);
    await unit(a, 'cpuw-world', `${shared}Environment=PERI_MODEL_HOLD=1\nExecStart=${NODE} code/feed/receive-world.mjs\nNice=8`);
  }));
  await sync(import.meta.dirname + '/../game/orbits.mjs', front, THERE);
  await unit(front, 'cpuw-orbits', `WorkingDirectory=${FULL}\nExecStart=${NODE} orbits.mjs ${live.http}\n${quiet}`);
}

// ---- data: files are only ever added, so a version that runs keeps its own
const DATA = HOME + '/../game-data', DATA_THERE = 'cpuw/data';
async function data() {
  const files = json(GAME + '/data.json'), begun = Date.now();
  const sent = await Promise.all(machines.map(async (address, i) => {
    const mine = files.filter(f => f[3].includes(i ? 'worker' : 'gateway'));
    const lacks = (await tell(address, `mkdir -p ${DATA_THERE}/maps ${THERE}; ln -sfnT ../data/maps ${THERE}/maps; cd ${DATA_THERE}; while read -r size path; do [ "$(stat -Lc %s "$path" 2>/dev/null)" = "$size" ] || echo "$path"; done`, mine.map(f => `${f[1]} ${f[0]}\n`).join(''))).split('\n').filter(Boolean);
    if (!lacks.length) return 0;
    const list = `/tmp/cpuw-data-${address}`, wanted = new Set(lacks);
    writeFileSync(list, lacks.join('\n') + '\n');
    await run(1500, 'rsync', '-aL', '--files-from=' + list, '-e', 'ssh ' + SSH.join(' '), DATA + '/', `user@${address}:${DATA_THERE}/`);
    const sums = mine.filter(f => wanted.has(f[0])).map(f => `${f[2]}  ${f[0]}\n`).join('');
    await tell(address, `cd ${DATA_THERE}; bad=$(sha256sum -c --quiet - 2>/dev/null | sed -n 's/: FAILED.*//p'); [ -z "$bad" ] || { echo "$bad" | xargs -d '\\n' rm -f; echo "Not the same after the copy: $bad" >&2; exit 1; }`, sums);
    return lacks.length;
  }));
  console.log(JSON.stringify({data: Object.fromEntries(machines.map((a, i) => [a, sent[i]])), seconds: (Date.now() - begun) / 1000}));
}

// ---- one version
const settings = (kind, extra) => Object.entries({...json(`${GAME}/settings/${kind}.json`), ...extra})
  .map(([k, v]) => `${k}="${String(v).replaceAll('{game}', FULL).replaceAll('{cache}', FULL + '/cache').replace(/["\\$`]/g, '\\$&')}"\n`).join('');

async function start(slot) {
  const s = 100 * slot, at = `${THERE}/slot${slot}`, linked = `cd ${FULL}/slot${slot}; for f in keys aircache flux; do ln -sfn ../$f $f; done`;
  const config = {...json(GAME + '/config.json')};
  config.solvers = {...config.solvers, nodes: machines.length}; // how many must hold a state of the world before it counts
  await Promise.all([stop(slot), data()]);
  await Promise.all(workers.map(async a => {
    await sync(HOME + '/../cpuw-build/worker', a, at);
    await put(a, at + '/env', settings('worker', {}));
    await on(a, `mkdir -p ${FULL}/cache/heads; ${linked}`);
    await unit(a, `cpuw-worker${slot}`, `WorkingDirectory=${FULL}/slot${slot}\nEnvironmentFile=${FULL}/slot${slot}/env\nExecStart=${FULL}/slot${slot}/worker ${front} ${9443 + s} 16\nLimitSTACK=32M\nLimitCORE=0\nCPUWeight=50\nMemoryMax=24G\nMemorySwapMax=0`);
  }));
  for (const f of ['server', 'page']) await sync(`${GAME}/${f}/`, front, `${at}/${f}`, '--delete', '--exclude=*.node', '--exclude=strands.bin');
  await sync(GAME + '/package.json', front, at);
  await sync(HOME + '/../cpuw-build/join', front, at);
  await put(front, at + '/config.json', JSON.stringify(config));
  await put(front, at + '/env', settings('gateway', {PERI_BANK_DIRECTORY: '', PERI_PORTS: s, PORT: 8101 + slot, PERI_LISTEN: front, PERI_HANDOFF_WORKERS: workers.length}));
  await on(front, `${linked}; ln -sfn ../node_modules node_modules; ln -f ${HOME}/data/server/* server/; rm -f server/land*.node; for d in gravity ice; do mkdir -p $d; for f in ca.crt worker.crt worker.key; do ln -sfn ../../keys/$f $d/$f; done; echo 127.0.0.1 > $d/host; done`);
  await sync(HOME + '/../cpuw-build/land.node', front, at + '/server');
  await unit(front, `cpuw-gateway${slot}`, `WorkingDirectory=${FULL}/slot${slot}\nEnvironmentFile=${FULL}/slot${slot}/env\nExecStart=${NODE} server/main.mjs\nMemoryMax=16G`);
}
const stop = slot => Promise.all([[front, 'gateway'], ...workers.map(w => [w, 'worker'])].map(([a, what]) => on(a, `sudo systemctl disable -q --now cpuw-${what}${slot} 2>/dev/null; true`)));

if (process.argv[1] === import.meta.filename) {
  const [what, slot] = process.argv.slice(2);
  await ({keys, feeds, data, start: () => start(+slot), stop: () => stop(+slot)})[what]();
}
