// The encrypted private network between our VMs: WireGuard interface cpuw0, addresses 10.88.0.0/16.
// One VM is the hub (10.88.0.1). It gives out addresses and keys, and tells everyone about everyone.
// Pictures never pass through the hub. If it is gone, existing members keep talking to each other.
//   hub            service on the hub
//   member         service on every other VM. Waits for ~/cpuw/net.json, which `add` prints
//   add NAME       on the hub: a place for one more VM. The same name keeps its address
//   remove NAME    on the hub
//   list           who is here and how far from each other, in ms
//   near N [NAME]  the N members closest together (around NAME), one address per line
//   speed A B      gigabits per second from A to B, by address or name
import {execFileSync, execFile} from 'node:child_process';
import {readFileSync, writeFileSync, renameSync, existsSync, mkdirSync} from 'node:fs';
import http from 'node:http';

const IF = 'cpuw0', PORT = 51888, HUB = '10.88.0.1', HOME = '/home/user/cpuw', FILE = HOME + '/net.json', BOOK = HOME + '/net-hub.json';
const run = (cmd, args, input) => execFileSync(cmd, args, {input, encoding: 'utf8', timeout: 20000}).trim();
const sleep = ms => new Promise(r => setTimeout(r, ms));
const save = (file, x) => { writeFileSync(file + '.new', JSON.stringify(x), {mode: 0o600}); renameSync(file + '.new', file); };
const book = () => JSON.parse(readFileSync(BOOK, 'utf8'));
const get = async (path, body) => {
  const r = await fetch(`http://${HUB}:7000${path}`, {method: body ? 'POST' : 'GET', body, signal: AbortSignal.timeout(5000)});
  if (!r.ok) throw Error(await r.text());
  return r.json();
};

function up(key, address) {
  try { run('ip', ['link', 'del', IF]); } catch {}
  run('ip', ['link', 'add', IF, 'type', 'wireguard']);
  writeFileSync('/run/cpuw-net.key', key, {mode: 0o600});
  run('wg', ['set', IF, 'listen-port', String(PORT), 'private-key', '/run/cpuw-net.key']);
  run('ip', ['address', 'add', address + '/16', 'dev', IF]);
  run('ip', ['link', 'set', IF, 'mtu', '1420', 'up']);
  // WireGuard answers nobody without a known key, so this shows no open port to the outside.
  run('ufw', ['allow', PORT + '/udp']);
  run('ufw', ['allow', 'in', 'on', IF]);
}
const peer = (key, address, endpoint) =>
  run('wg', ['set', IF, 'peer', key, 'allowed-ips', address + '/32', ...(endpoint ? ['endpoint', endpoint] : [])]);

// key -> {endpoint, seen}, from the kernel
const seen = () => new Map(run('wg', ['show', IF, 'dump']).split('\n').slice(1).map(l => l.split('\t'))
  .map(([key, , endpoint, , at]) => [key, {endpoint, seen: +at}]));

async function hub() {
  mkdirSync(HOME, {recursive: true});
  const me = run('bash', ['-c', "ip -6 -o addr show scope global | awk '{print $4}' | grep -v '^f[cd]' | head -1 | cut -d/ -f1"]);
  if (!existsSync(BOOK)) {
    const key = run('wg', ['genkey']);
    save(BOOK, {key, public: run('wg', ['pubkey'], key), endpoint: `[${me}]:${PORT}`, members: {}});
  }
  const b = book();
  up(b.key, HUB);
  for (const m of Object.values(b.members)) peer(m.key, m.address);
  const rtt = {};
  const live = () => {
    const now = Date.now() / 1000, k = seen(), {members} = book();
    return Object.entries(members).map(([name, m]) => ({name, address: m.address, key: m.key, ...k.get(m.key)}))
      .filter(m => now - m.seen < 200); // WireGuard greets again every 2 minutes
  };
  let now = live();
  setInterval(() => { try { now = live(); } catch (e) { console.error(e.message); } }, 1000);
  setInterval(async () => { rtt[HUB] = await ping(now.map(m => m.address)); }, 30000);
  http.createServer((q, a) => {
    let body = '';
    q.on('data', d => body += d).on('end', () => {
      try { if (q.url === '/here') rtt[q.socket.remoteAddress] = JSON.parse(body); } catch {}
      a.end(JSON.stringify(q.url === '/here' ? now : [{name: 'hub', address: HUB, rtt: rtt[HUB]}, ...now.map(m => ({name: m.name, address: m.address, rtt: rtt[m.address]}))]));
    });
  }).listen(7000, HUB);
}

const ping = list => new Promise(done => {
  if (!list.length) return done({});
  execFile('fping', ['-q', '-c', '5', '-p', '200', ...list], {timeout: 20000}, (e, out, err) =>
    done(Object.fromEntries([...err.matchAll(/^(\S+)\s+:.*min\/avg\/max = [\d.]+\/([\d.]+)\//gm)].map(m => [m[1], +m[2]]))));
});

async function member() {
  while (!existsSync(FILE)) await sleep(200);
  const me = JSON.parse(readFileSync(FILE, 'utf8'));
  up(me.key, me.address);
  peer(me.hub.key, HUB, me.hub.endpoint);
  run('wg', ['set', IF, 'peer', me.hub.key, 'persistent-keepalive', '20']);
  let rtt = {}, have = new Map, others = [];
  (async () => { for (;;) { rtt = await ping([HUB, ...others]); await sleep(others.length ? 25000 : 2000); } })();
  for (;; await sleep(2000)) try {
    const list = (await get('/here', JSON.stringify(rtt))).filter(m => m.address !== me.address && m.endpoint !== '(none)');
    const next = new Map(list.map(m => [m.key, m.endpoint]));
    for (const m of list) if (have.get(m.key) !== m.endpoint) peer(m.key, m.address, m.endpoint);
    for (const k of have.keys()) if (!next.has(k)) run('wg', ['set', IF, 'peer', k, 'remove']);
    have = next; others = list.map(m => m.address);
  } catch (e) { console.error('hub:', e.message); }
}

function add(name) {
  if (!/^[\w.-]+$/.test(name ?? '')) throw Error('A name is letters, digits, . _ -');
  const b = book(), used = new Set(Object.values(b.members).map(m => m.address));
  let n = 2;
  const at = n => `10.88.${n >> 8}.${n & 255}`;
  while (used.has(at(n)) || (n & 255) === 0 || (n & 255) === 255) n++;
  const old = b.members[name], address = old?.address ?? at(n), key = run('wg', ['genkey']), pub = run('wg', ['pubkey'], key);
  if (old) run('wg', ['set', IF, 'peer', old.key, 'remove']);
  b.members[name] = {address, key: pub};
  save(BOOK, b);
  peer(pub, address);
  try { run('runuser', ['-u', 'user', '--', 'ssh-keygen', '-R', address]); } catch {} // it may be another machine now
  console.log(JSON.stringify({name, address, key, hub: {key: b.public, endpoint: b.endpoint}, ssh: run('cat', ['/home/user/.ssh/cpuw.pub'])}));
}
function remove(name) {
  const b = book(), m = b.members[name];
  if (!m) throw Error('Not a member: ' + name);
  run('wg', ['set', IF, 'peer', m.key, 'remove']);
  delete b.members[name];
  save(BOOK, b);
}

const table = async () => {
  const all = await get('/all'), far = (a, b) => a === b ? 0 : Math.min(a.rtt?.[b.address] ?? Infinity, b.rtt?.[a.address] ?? Infinity);
  return {all, far};
};
async function list() {
  const {all, far} = await table();
  console.log(['', ...all.map((_, i) => i + 1)].map((x, i) => String(x).padStart(i ? 6 : 40)).join(''));
  all.forEach((m, i) => console.log(`${i + 1} ${m.name}`.padEnd(28) + m.address.padEnd(12) + all.map(o => (far(m, o) === Infinity ? '?' : far(m, o).toFixed(1)).padStart(6)).join('')));
}
async function near(n, around) {
  const {all, far} = await table();
  let best = {width: Infinity};
  for (const seed of all.filter(m => !around || m.name === around)) {
    const group = [seed, ...all.filter(m => m !== seed).sort((a, b) => far(seed, a) - far(seed, b))].slice(0, n);
    const width = Math.max(...group.flatMap(a => group.map(b => far(a, b))));
    if (group.length == n && width < best.width) best = {group, width};
  }
  if (!best.group) throw Error(`No group of ${n} with known distances`);
  console.error(`${best.group.map(m => m.name).join(', ')}: at most ${best.width} ms apart`);
  console.log(best.group.map(m => m.address).join('\n'));
}
async function speed(a, b) {
  const {all} = await table(), find = x => all.find(m => m.name === x || m.address === x)?.address ?? (() => { throw Error('Not a member: ' + x); })();
  const from = find(a), to = find(b);
  const ssh = (host, cmd) => run('ssh', ['-i', '/home/user/.ssh/cpuw', '-o', 'StrictHostKeyChecking=accept-new', '-o', 'ConnectTimeout=5', 'user@' + host, cmd]);
  for (const streams of [1, 4]) {
    ssh(to, `iperf3 -s -1 -D -B ${to} -p 7001`);
    const r = JSON.parse(ssh(from, `sleep 0.3; iperf3 -J --connect-timeout 2000 -c ${to} -p 7001 -t 5 -P ${streams}`)).end.sum_received.bits_per_second / 1e9;
    console.log(`${streams} connection${streams > 1 ? 's' : ''}: ${r.toFixed(2)} Gbit/s`);
  }
}

const [what, ...args] = process.argv.slice(2);
if (['add', 'remove'].includes(what) && !process.env.CPUW_LOCKED) { // one change of the book at a time
  try { execFileSync('flock', ['-w', '15', '/run/cpuw-net.lock', process.argv[0], ...process.argv.slice(1)], {stdio: 'inherit', env: {...process.env, CPUW_LOCKED: '1'}}); process.exit(0); }
  catch { process.exit(1); }
}
const todo = {hub, member, add, remove, list, near, speed}[what];
if (!todo) { console.error('One of: hub member add remove list near speed'); process.exit(1); }
try { await todo(...args); } catch (e) { console.error(e.message); process.exit(1); }
