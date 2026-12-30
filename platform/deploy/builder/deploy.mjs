// One deployment, on the builder VM. `builder.mjs` runs it from the commit that is going live, under a time limit.
//   deploy COMMIT STARTED     build, rehearse on the spare front, switch the players' front, go back if worse
//   back STARTED              the release before this one
// Until the switch nothing that players use is touched, so failing or being stopped at any point is harmless.
import {spawn} from 'node:child_process';
import {createHash} from 'node:crypto';
import {readFileSync, writeFileSync, appendFileSync, mkdirSync, rmSync, readdirSync, existsSync, cpSync, renameSync} from 'node:fs';
import {browser, within} from './browser.mjs';
import {HOME, SSH, run, on, copy, cache} from './remote.mjs';
import {workers, equip} from '../pool/workers.mjs';

const SOURCE = HOME + '/source', AREAS = ['engine', 'planets', 'platform'];
const FALL = 0.8;                                  // a release slower than this part of the other goes back
const PLACES = [[0, 2e7], [0, 8000], [0, 300], [1, 4e7], [4, 2000]]; // planet, height in metres
const [what, ...args] = process.argv.slice(2), started = Number(args.pop());
const commit = args[0], fronts = readFileSync(HOME + '/fronts', 'utf8').split('\n').filter(Boolean); // the first carries the players, the last is the spare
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
  const alone = (name, folder, set, ...command) => // without network, and gone when this deployment is
    run(260, 'sudo', 'systemd-run', '--quiet', '--collect', '--wait', '--pipe', '-p', 'User=user', '-p', 'BindsTo=cpuw-deployment.service', '-p', 'After=cpuw-deployment.service', '-p', 'PrivateNetwork=yes', '-p', 'RuntimeMaxSec=240', '-p', 'MemoryMax=24G',
      '-p', `WorkingDirectory=${folder}`, '-E', 'HOME=/home/user', '-E', set, ...command).catch(e => { throw Error(`${name}: ${e.message}`); });
  await Promise.all(areas.map(area => {
    mkdirSync(`${out}/${area}`, {recursive: true});
    return alone(`${area}/build.sh`, `${SOURCE}/${area}`, 'CCACHE_DIR=/home/user/.cache/ccache', 'sh', 'build.sh', `${out}/${area}`);
  }));
  for (const f of ['platform/front', 'engine/engine']) if (!existsSync(`${out}/${f}`)) throw Error(`No ${f} was built`);
  step('build');
  mkdirSync(HOME + '/cache', {recursive: true});
  await run(5, 'find', HOME + '/cache', '-type', 'f', '-mtime', '+1', '-delete'); // what is still needed is made again
  writeFileSync(HOME + '/camera.json', JSON.stringify({planet: 0, time: 0, pos: [0, 0, 2e7], rot: [0, 0, 0, 1], fov_y: 1, world: 1}));
  await alone('engine draw', out + '/engine', `CPUW_CACHE=${HOME}/cache`, out + '/engine/engine', 'draw', HOME + '/camera.json', '/tmp/cpuw-draw.png');
  step('one picture without a front');
  return out;
}

// Everything that decides what players run: the built files, and the programs that start them
async function mark(out) {
  const sums = await run(60, 'bash', '-c', `cd ${out} && find . -type f ! -path ./mark -exec sha256sum {} + | sort -k2; cd ${import.meta.dirname}/.. && sha256sum builder/* front/* pool/* | sort -k2`);
  const m = createHash('sha256').update(sums).digest('hex');
  writeFileSync(out + '/mark', m);
  return m;
}
const markOf = release => { try { return readFileSync(`${HOME}/out/${release}/mark`, 'utf8'); } catch { return ''; } };

const send = (address, release, out) => out && Promise.all([copy(out + '/', address, `releases/${release}/`), cache(address)]);
const state = async address => JSON.parse(await front(address, 'state'));
const change = async (address, release, port) => { await front(address, 'start', release, port); await front(address, 'switch', release); };

async function tunnel(address, ...ports) {
  const t = spawn('ssh', [...SSH, '-N', '-o', 'ExitOnForwardFailure=yes', ...ports.flatMap(([mine, theirs]) => ['-L', `${mine}:127.0.0.1:${theirs}`]), 'user@' + address], {stdio: 'ignore'});
  tools.push(t);
  for (let i = 0; i < 100; i++) { try { await fetch(`http://127.0.0.1:${ports[0][0]}/version`, {signal: AbortSignal.timeout(1000)}); return; } catch { await new Promise(r => setTimeout(r, 100)); } }
  throw Error('No tunnel to ' + address);
}
// Measured over the same time. With only a few pictures, a difference of 3 is chance
const slow = (now, than) => !now.pictures || than && now.pictures < FALL * than.pictures && than.pictures - now.pictures > 3;
const play = async (chrome, door) => { const p = await chrome.player(`http://127.0.0.1:${door}/`); await p.firstPicture(); return p; };

// All that can go wrong goes wrong here, on the spare front, which has the same release and router as the players' one but
// no players. An open page goes through the same switch that players will see.
async function rehearse(chrome, spare, release, port, before) {
  await tunnel(spare, [9001, port], [9000, 8080]);
  const fresh = await chrome.player('http://127.0.0.1:9001/');
  let waiting = true;
  const refused = async () => {
    while (waiting) {
      const line = (await front(spare, 'said', release)).split('\n').find(l => / layout /.test(l));
      if (line) throw Error(line);
      await new Promise(r => setTimeout(r, 700));
    }
  };
  await Promise.race([fresh.firstPicture(), refused()]).finally(() => waiting = false);
  step('first picture');
  const empty = [];
  mkdirSync(`${HOME}/pictures/${release}`, {recursive: true});
  for (const [i, [planet, height]] of PLACES.entries())
    if (await fresh.picture(planet, height, `${HOME}/pictures/${release}/${i + 1}.jpg`) < 1) empty.push(i);
  if (empty.length === PLACES.length) throw Error('All test pictures are empty');
  step('five pictures');
  const page = before && await play(chrome, 9000);
  for (const i of page ? empty : []) // the place depends on the hour, so it can be inside a hill, and an engine may not know every planet yet
    if (await page.picture(...PLACES[i], `/tmp/cpuw-before-${i + 1}.jpg`) >= 1) throw Error(`Test picture ${i + 1} is empty, the running release shows something there`);
  await Promise.all([fresh.fly(), page?.fly()]);
  let now, old;
  for (let again = 0; again < 2; again++) { // both at the same moment, so whatever else slows the VM hits both
    [now, old] = await Promise.all([fresh.speed(5), page?.speed(5)]);
    if (!slow(now, old)) break;
  }
  Object.assign(record, {fps_new: now, fps_old: old});
  if (slow(now, old)) throw Error(`Slower: ${now.fps} pictures per second, the running one ${old?.fps}`);
  if (fresh.errors.length) throw Error('Error in the page: ' + fresh.errors[0].slice(0, 300));
  step('speed');
  if (page) {
    await Promise.all([fresh.rest(), page.rest()]);
    await new Promise(r => setTimeout(r, 2000));
    const [alone, calm] = await Promise.all([fresh.speed(4), page.speed(4)]);
    await fresh.close();
    const from = await page.now();
    await front(spare, 'switch', release);
    await page.shows(release).catch(() => { throw Error('A page that is already open cannot follow to this release. The front must still answer what the running page asks for'); });
    await page.speed(4);
    const then = await page.speed(4);
    record.rehearsal_gap_ms = await page.longestGap(from);
    if (slow(then, alone)) throw Error(`Slower for a page that came from the running release: ${then.fps} pictures per second, ${alone.fps} for a new page`);
    if (record.rehearsal_gap_ms > 1000 + calm.longest_gap_ms) throw Error(`An open page waited ${record.rehearsal_gap_ms} ms for a picture during the switch`);
    if (page.errors.length) throw Error('Error in the page: ' + page.errors[0].slice(0, 300));
    await page.close();
  } else await front(spare, 'switch', release);
  const {restarts} = await state(spare);
  if (restarts) throw Error(`Crashed ${restarts} times`);
  step('rehearsal');
}

async function goLive(release, out, look) {
  const states = await Promise.all(fronts.map(a => copy(import.meta.dirname + '/../front/', a, 'front/').then(() => state(a)).catch(e => ({error: e.message}))));
  const [players] = fronts, spare = fronts.at(-1), at = states.map(s => s.port); // at: the port of the release before, on each front
  if (states[0].error) throw Error('The players\' front does not answer: ' + states[0].error);
  const before = states[0].live, free = [8101, 8102, 8103, 8104].filter(p => !at.includes(p)), port = free.shift();
  if (before === release) return end('live', 'It was already live');
  if (out && before && await mark(out) === markOf(before)) {
    Object.assign(record, {live: new Date().toISOString(), visible_seconds: +((Date.now() - started) / 1000).toFixed(1), same_as: before});
    return end('live', 'The same files as the running release, so nothing was switched');
  }
  let ready = false;
  if (spare !== players) try {
    await send(spare, release, out);
    if (before && states.at(-1).live !== before) await change(spare, before, at[at.length - 1] = free.shift()); // it missed a release
    await front(spare, 'start', release, port);
    ready = true;
  } catch (e) {
    if (/The front does not answer/.test(e.message)) throw e; // the release's fault, not the VM's
    record.spare = e.message; // no spare front: do without
  }
  step('start');
  const chrome = await browser();
  tools.push(chrome);
  const goBack = address => before && change(address, before, at[fronts.indexOf(address)]).catch(e => { record.not_back = `${address}: ${e.message}`; });
  if (look && ready) try { await rehearse(chrome, spare, release, port, before); } catch (e) {
    record.said = await front(spare, 'said', release).catch(() => ''); // helps whoever has to repair it
    await goBack(spare);
    throw e;
  }

  await send(players, release, out);
  const [, ...equipped] = await Promise.all([front(players, 'start', release, port), // a worker that fails is left to the pool
    ...workers().map(w => equip(w, release, port, before).then(() => 1, e => { record.workers_failed = e.message; return 0; }))]);
  record.workers = equipped.filter(Boolean).length;
  // Whoever plays right now is the measure. A page of ours would be one more player and take a VM from them, so it only
  // comes when nobody plays, and stays in space
  const those = async () => (await state(players)).players.filter(Boolean);
  const had = await those();
  await tunnel(players, [9002, 8080]);
  let page = before && !had.length && await play(chrome, 9002).catch(e => { console.log('The running release shows nothing:', e.message); });
  const old = page && await page.speed(2), from = page && await page.now();
  record.players = had.length;
  step('start for players');
  switched = true;
  try {
    await front(players, 'switch', release);
    let here = [];
    for (const end = Date.now() + 10000; had.length && !here.length && Date.now() < end;) here = await those();
    if (!here.length) { // nobody plays, or they all left
      page ||= await play(chrome, 9002);
      await page.shows(release);
    }
    record.live = new Date().toISOString();
    record.visible_seconds = +((Date.now() - started) / 1000).toFixed(1);
    step('visible');
    if (page) record.fps_live = await page.speed(5);
    else {
      await new Promise(r => setTimeout(r, 5000));
      record.players_fps = await those(); // not compared: near the ground is many times slower than in space, and players move
      if (!record.players_fps.length) await play(chrome, 9002);
    }
    if (from) record.switch_gap_ms = await page.longestGap(from);
    if (page && !(record.fps_live.fps > old?.fps / 2 || !old && record.fps_live.fps)) throw Error(`Slower once live: ${record.fps_live.fps} pictures per second, before ${old?.fps}`);
    const {restarts} = await state(players);
    if (restarts) throw Error(`Crashed ${restarts} times`);
    if (!look && ready) await front(spare, 'switch', release);
    step('watch');
  } catch (e) {
    if (!before) throw e;
    await Promise.all([goBack(players), ready && goBack(spare)]);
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
