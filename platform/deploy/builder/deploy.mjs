// One deployment, on the builder VM. `builder.mjs` runs it from the commit that is going live, under a time limit.
//   deploy COMMIT STARTED     build, start beside the running release, look at it in a browser, switch, watch, go back if worse
//   back STARTED              the release before this one
// Until the switch nothing that players use is touched, so failing or being stopped at any point is harmless.
import {spawn} from 'node:child_process';
import {readFileSync, writeFileSync, appendFileSync, mkdirSync, rmSync, readdirSync, existsSync, cpSync, renameSync} from 'node:fs';
import {browser, within} from './browser.mjs';
import {HOME, SSH, run, on, copy} from './remote.mjs';
import {workers, equip} from '../pool/workers.mjs';

const SOURCE = HOME + '/source', AREAS = ['engine', 'planets', 'platform'];
const FALL = 0.8;                                  // a release slower than this part of the other goes back
const PLACES = [[0, 2e7], [0, 8000], [0, 300], [1, 4e7], [4, 2000]]; // planet, height in metres
const [what, ...args] = process.argv.slice(2), started = Number(args.pop());
const commit = args[0], fronts = readFileSync(HOME + '/fronts', 'utf8').split('\n').filter(Boolean); // the first carries the players
const history = () => { try { return JSON.parse(readFileSync(HOME + '/live.json', 'utf8')); } catch { return []; } }; // newest first
const steps = {}, record = {commit, start: new Date(started).toISOString()};
let switched = false, tools = [], begun = Date.now();

const step = name => { const now = Date.now(); steps[name] = +((now - begun) / 1000).toFixed(1); begun = now; console.log(((now - started) / 1000).toFixed(1).padStart(6), name); };
const front = (address, ...a) => on(address, 'node', 'cpuw/front/front.mjs', ...a);

function end(result, reason) {
  if (record.result) return;
  Object.assign(record, {seconds: +((Date.now() - started) / 1000).toFixed(1), result, reason, steps});
  appendFileSync(HOME + '/deployments.jsonl', JSON.stringify(record) + '\n');
  console.log(result, reason ?? '');
  for (const t of tools) try { t.kill?.('SIGKILL'); t.close?.(); } catch {}
  setTimeout(() => process.exit(result === 'live' || result === 'back' ? 0 : 1), 400);
}
// A newer landing stops this one. After the switch it finishes its watch first, which takes seconds.
process.on('SIGTERM', () => { if (!switched) end('stopped', 'A newer landing, or the time limit'); });

async function build(release) {
  const out = `${HOME}/out/${release}`;
  rmSync(out, {recursive: true, force: true});
  for (const old of existsSync(HOME + '/out') ? readdirSync(HOME + '/out') : []) if (!history().slice(0, 6).includes(old)) rmSync(`${HOME}/out/${old}`, {recursive: true, force: true});
  const areas = AREAS.filter(a => existsSync(`${SOURCE}/${a}/build.sh`));
  record.areas = areas;
  await Promise.all(areas.map(area => {
    mkdirSync(`${out}/${area}`, {recursive: true});
    return run(260, 'sudo', 'systemd-run', '--quiet', '--collect', '--wait', '--pipe', '-p', 'User=user', '-p', 'BindsTo=cpuw-deployment.service', '-p', 'After=cpuw-deployment.service', '-p', 'PrivateNetwork=yes', '-p', 'RuntimeMaxSec=240', '-p', 'MemoryMax=24G',
      '-p', `WorkingDirectory=${SOURCE}/${area}`, '-E', 'CCACHE_DIR=/home/user/.cache/ccache', '-E', 'HOME=/home/user', 'sh', 'build.sh', `${out}/${area}`)
      .catch(e => { throw Error(`${area}/build.sh: ${e.message}`); });
  }));
  if (!existsSync(out + '/platform/front')) throw Error('platform/build.sh made no front');
  return out;
}

// Sends the release to a front VM and starts it there
async function place(address, release, out) {
  await copy(import.meta.dirname + '/../front/', address, 'front/');
  if (out) await copy(out + '/', address, `releases/${release}/`);
  return front(address, 'start', release);
}

// The other fronts only take over if the first one dies, so they never hold a deployment up
const others = f => Promise.all(fronts.slice(1).map(a => f(a).catch(e => { record.other_fronts = e.message; })));

const tunnel = async ports => {
  const t = spawn('ssh', [...SSH, '-N', '-o', 'ExitOnForwardFailure=yes', ...ports.flatMap(([mine, theirs]) => ['-L', `${mine}:127.0.0.1:${theirs}`]), 'user@' + fronts[0]], {stdio: 'ignore'});
  tools.push(t);
  for (let i = 0; i < 100; i++) { try { await fetch(`http://127.0.0.1:${ports[0][0]}/version`, {signal: AbortSignal.timeout(1000)}); return; } catch { await new Promise(r => setTimeout(r, 100)); } }
  throw Error('No tunnel to the front');
};

async function goLive(release, out, look) {
  const before = JSON.parse(await front(fronts[0], 'state').catch(() => '{}')).live;
  if (before === release) return end('live', 'It was already live');
  const [port] = await Promise.all([place(fronts[0], release, out), others(a => place(a, release, out))]);
  if (existsSync(`${HOME}/out/${release}/engine/engine`)) { // a worker that fails is left to the pool
    const all = await Promise.all(workers().map(w => equip(w, release, port, before).then(() => 1, e => { record.workers_failed = e.message; return 0; })));
    record.workers = all.filter(Boolean).length;
  }
  step('start');

  await tunnel([[9001, port], [9000, 8080]]);
  const chrome = await browser();
  tools.push(chrome);
  let player = before && await chrome.player('http://127.0.0.1:9000/'); // stays on the players' own door through the switch
  if (player) await player.firstPicture().then(() => player.fly()).catch(e => { console.log('The running release shows nothing:', e.message); player = null; });
  let old;
  if (look) {
    const fresh = await chrome.player('http://127.0.0.1:9001/');
    await fresh.firstPicture();
    step('first picture');
    mkdirSync(`${HOME}/pictures/${release}`, {recursive: true});
    for (const [i, [planet, height]] of PLACES.entries()) {
      const varies = await fresh.picture(planet, height, `${HOME}/pictures/${release}/${i + 1}.jpg`);
      if (varies < 1) throw Error(`Test picture ${i + 1} is empty`);
    }
    step('five pictures');
    await fresh.fly();
    let now;
    for (let again = 0; again < 2; again++) { // both at the same moment, so whatever else slows the VM hits both
      [now, old] = await Promise.all([fresh.speed(5), player?.speed(5)]);
      if (now.fps > 0 && !(now.fps < FALL * old?.fps)) break;
    }
    Object.assign(record, {fps_new: now, fps_old: old});
    if (!now.fps || now.fps < FALL * old?.fps) throw Error(`Slower: ${now.fps} pictures per second, the running one ${old?.fps}`);
    if (fresh.errors.length) throw Error('Error in the page: ' + fresh.errors[0].slice(0, 300));
    await fresh.close();
    step('speed');
  }

  const from = await player?.now();
  switched = true;
  await Promise.all([front(fronts[0], 'switch', release), others(a => front(a, 'switch', release))]);
  try {
    const visible = () => { record.live = new Date().toISOString(); record.visible_seconds = +((Date.now() - started) / 1000).toFixed(1); step('visible'); };
    const fresh = async () => { player = await chrome.player('http://127.0.0.1:9000/'); await player.firstPicture(); await player.fly(); await player.shows(release); };
    let now;
    if (player) try {
      await player.shows(release);
      visible();
      now = await player.speed(look ? 15 : 3);
      record.switch_gap_ms = await player.longestGap(from);
      if (!now.fps || now.fps < FALL * old?.fps) throw Error(`${now.fps} pictures per second`);
    } catch (e) { // a page from before may not get along with the new release. Then a new page decides
      record.old_page = e.message;
      await player.close();
      player = null;
    }
    if (!player) {
      await fresh();
      if (!record.live) visible();
      now = await player.speed(5);
    }
    const {restarts} = JSON.parse(await front(fronts[0], 'state'));
    record.fps_live = now;
    if (!now.fps || now.fps < FALL * old?.fps) throw Error(`Slower once live: ${now.fps} pictures per second, before ${old?.fps}`);
    if (restarts) throw Error(`Crashed ${restarts} times`);
    if (player.errors.length) throw Error('Error in the page: ' + player.errors[0].slice(0, 300));
    step('watch');
  } catch (e) {
    if (!before) throw e;
    await Promise.all([front(fronts[0], 'start', before).then(() => front(fronts[0], 'switch', before)), others(a => front(a, 'start', before).then(() => front(a, 'switch', before)))]);
    throw Error(`${e.message}. Went back to ${before}`);
  }
}

// This program worked, so `back` and the pool use it from now on
async function keepProgram() {
  const good = HOME + '/good', pool = () => ['pool/pool.mjs', 'pool/workers.mjs', 'builder/remote.mjs'].map(f => { try { return readFileSync(`${good}/${f}`, 'utf8'); } catch { return ''; } }).join();
  const before = pool();
  rmSync(good + '.new', {recursive: true, force: true});
  cpSync(import.meta.dirname + '/..', good + '.new', {recursive: true});
  rmSync(good, {recursive: true, force: true});
  renameSync(good + '.new', good);
  if (pool() !== before) await run(20, 'sudo', 'systemctl', 'restart', 'cpuw-pool').catch(e => console.log(e.message));
}

try {
  if (what === 'deploy') {
    const release = commit.slice(0, 10);
    record.landed = await run(5, 'git', '-C', SOURCE, 'show', '-s', '--format=%cI', commit);
    const out = await build(release);
    rmSync(HOME + '/building', {force: true});
    step('build');
    await goLive(release, out, true);
    if (record.result) process.exitCode = 0;
    else {
      writeFileSync(HOME + '/live.json', JSON.stringify([release, ...history().filter(r => r !== release)].slice(0, 20)));
      if (import.meta.dirname !== HOME + '/good/builder') await keepProgram();
      end('live');
    }
  } else if (what === 'back') {
    const [now, ...older] = history();
    if (!older.length) throw Error('There is no release before this one');
    record.commit = older[0];
    await within(60000, 'Going back', goLive(older[0], null, false));
    writeFileSync(HOME + '/live.json', JSON.stringify(older));
    if (!record.result) end('back', `By hand, from ${now}`);
  } else throw Error('deploy or back');
} catch (e) { end('failed', e.message); }
