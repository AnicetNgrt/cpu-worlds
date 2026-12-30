// Runs on a front VM, called by the builder over the private network.
//   start RELEASE PORT    start it beside the one that players use. Ends once it answers
//   switch RELEASE        send players to it. The other one tells its pages to move over, then ends
//   said RELEASE          the last lines its programs wrote
//   state                 the release players use, its port, how often its programs were restarted, and the pictures per
//                         second of each player in the last 3 seconds, as JSON
import {execFileSync} from 'node:child_process';
import {readFileSync, writeFileSync, renameSync, readdirSync, rmSync, statSync, existsSync, mkdirSync, utimesSync} from 'node:fs';

const HOME = '/home/user/cpuw', RELEASES = HOME + '/releases', KEEP = 6;
const me = JSON.parse(readFileSync(HOME + '/net.json', 'utf8')).address;
const run = (...a) => execFileSync(a[0], a.slice(1), {encoding: 'utf8', timeout: 30000}).trim();
const sleep = ms => new Promise(r => setTimeout(r, ms));
const port = r => { try { return +readFileSync(`${RELEASES}/${r}/env`, 'utf8').match(/CPUW_PORT=(\d+)/)[1]; } catch { return 0; } };
const running = () => [...run('systemctl', 'list-units', '--plain', '--no-legend', 'cpuw-front@*').matchAll(/^cpuw-front@(\S+)\.service\s+\S+\s+(\S+)/gm)]
  .filter(m => m[2] !== 'inactive').map(m => m[1]);
const live = () => {
  const to = +(readFileSync(HOME + '/route', 'utf8').match(/^tcp 127\.0\.0\.1 (\d+)/)?.[1] ?? 0);
  return running().find(r => port(r) === to);
};

async function start(r, p) {
  const here = import.meta.dirname, now = live();
  if (r === now) return;
  run('sudo', 'cp', `${here}/cpuw-front@.service`, `${here}/cpuw-engine@.service`, `${here}/cpuw-work@.service`, '/etc/systemd/system/');
  run('sudo', 'systemctl', 'daemon-reload');
  for (const other of running()) if (other !== now) try { run('sudo', 'systemctl', 'kill', '-s', 'KILL', `cpuw-front@${other}`); } catch {} finally { run('sudo', 'systemctl', 'stop', `cpuw-front@${other}`); }
  const shm = `/dev/shm/cpuw-${r}`;
  rmSync(shm, {recursive: true, force: true});
  mkdirSync(shm);
  writeFileSync(`${RELEASES}/${r}/env`, `CPUW_PORT=${p}\nCPUW_SHM=${shm}\nCPUW_VERSION=${r}\nCPUW_LISTEN=${me}\nCPUW_CACHE=${HOME}/cache\n`);
  if (!existsSync(HOME + '/workers') || !readFileSync(HOME + '/workers', 'utf8').trim()) writeFileSync(HOME + '/workers', me + '\n'); // without workers a front draws by itself
  run('sudo', 'systemctl', 'start', `cpuw-front@${r}`);
  for (let i = 0; i < 100; i++, await sleep(100)) try {
    if (await (await fetch(`http://127.0.0.1:${p}/version`, {signal: AbortSignal.timeout(1000)})).text() === r) return;
  } catch {}
  throw Error('The front does not answer: ' + run('sudo', 'journalctl', '-u', `cpuw-front@${r}`, '-n', '3', '-o', 'cat'));
}

function change(r) {
  const before = live();
  if (r === before) return;
  if (!running().includes(r)) throw Error('Not running: ' + r);
  writeFileSync(HOME + '/route.new', `tcp 127.0.0.1 ${port(r)}\n`);
  renameSync(HOME + '/route.new', HOME + '/route');
  utimesSync(`${RELEASES}/${r}`, new Date, new Date);
  run('sudo', 'systemctl', 'enable', '-q', `cpuw-front@${r}`); // it comes back by itself after a reboot
  if (before) {
    run('sudo', 'systemctl', 'disable', '-q', `cpuw-front@${before}`);
    run('sudo', 'systemctl', 'stop', '--no-block', `cpuw-front@${before}`);
  }
  const all = readdirSync(RELEASES).filter(x => x !== r && x !== before).sort((a, b) => statSync(`${RELEASES}/${b}`).mtimeMs - statSync(`${RELEASES}/${a}`).mtimeMs);
  for (const old of all.slice(KEEP - 2)) rmSync(`${RELEASES}/${old}`, {recursive: true, force: true});
  mkdirSync(HOME + '/cache', {recursive: true});
  run('find', HOME + '/cache', '-type', 'f', '-mtime', '+2', '-delete');
  const kept = new Set(readdirSync(RELEASES).map(x => 'cpuw-' + x));
  for (const f of readdirSync('/dev/shm')) if (/^cpuw-[0-9a-f]{10}$/.test(f) && !kept.has(f)) rmSync('/dev/shm/' + f, {recursive: true, force: true});
}

function state() {
  const r = live(), n = u => r ? +run('systemctl', 'show', '-p', 'NRestarts', '--value', `${u}@${r}`) : 0;
  // The engine starts its own process again after a crash, and says so
  const since = r && run('systemctl', 'show', '-p', 'ActiveEnterTimestamp', '--value', '--timestamp=unix', `cpuw-front@${r}`);
  const again = since ? run('sudo', 'journalctl', '-q', '-o', 'cat', '--since', since, ...['engine', 'work'].map(u => `_SYSTEMD_UNIT=cpuw-${u}@${r}.service`)).split('starting again').length - 1 : 0;
  const players = {};
  if (r) for (const line of run('sudo', 'journalctl', '-q', '-o', 'cat', '--since', '-3s', `_SYSTEMD_UNIT=cpuw-engine@${r}.service`).split('\n')) try {
    const {player, fps} = JSON.parse(line);
    if (existsSync(`/dev/shm/cpuw-${r}/${player}`)) players[player] = fps;
  } catch {}
  console.log(JSON.stringify({live: r, port: port(r), players: Object.values(players), restarts: n('cpuw-front') + n('cpuw-engine') + n('cpuw-work') + again}));
}

// The engine also reports its speed every second, as JSON: those lines are left out
const said = r => console.log(run('sudo', 'journalctl', '-q', '-o', 'cat', '-n', '200', ...['front', 'engine', 'work'].map(u => `_SYSTEMD_UNIT=cpuw-${u}@${r}.service`))
  .split('\n').filter(l => !l.startsWith('{')).slice(-12).join('\n'));

const [what, r, p] = process.argv.slice(2);
if (r && !/^[0-9a-f]{10}$/.test(r)) throw Error('Not a release: ' + r);
if (what === 'start' && !(+p > 8100 && +p < 8200)) throw Error('Not a port: ' + p);
try { await {start, switch: change, said, state}[what](r, p); } catch (e) { console.error(e.message); process.exit(1); }
