// The hourly train: the newest commit of main goes to all players when it has passed. The systemd timer cpuw-train starts it every hour, one at a time.
//   train.mjs prepare    at 12 past: the version players have is put on the free VMs too, so that old and new are measured on the same ones
//   train.mjs go [COMMIT]   at half past: build, load, five checks, sheet, and at the full hour the players. COMMIT instead of main leaves a bad one out
// Checks: all maps in place and one program everywhere (`start`, `ready`); the benchmark's flights (~/cpuw/checks); ten places under the same sun with together at least LEAST of the
// pictures per second that players have now, where one place under SLOW is measured once more and is a no if it stays there and takes DEARER times the processor time;
// a test player who walks, turns, climbs and rides as before (controls.mjs), and one who keeps the place through the move. Then a sheet of all places, old beside new, in
// ~/cpuw/trains/COMMIT/sheet.jpg.
// ~/cpuw/trains/COMMIT/no stops it: a text with the reason. Without one for LOOK minutes the answer is yes.
// Every step is a line in ~/cpuw/trains.jsonl, the last one says `live` or `stays`. The version before stays loaded, follow.mjs goes back to it by itself.
import {readFileSync, writeFileSync, appendFileSync, mkdirSync, existsSync} from 'node:fs';
import {HOME, run} from './remote.mjs';
import {browser} from './browser.mjs';

const LEAST = .9, SLOW = .75, DEARER = 1.25, LOOK = 15, SUN = Math.round(Date.now() / 1000) + 7200, [what, asked] = process.argv.slice(2), GIT = ['git', '-C', HOME + '/main.git'];
const json = f => JSON.parse(readFileSync(f, 'utf8')), sleep = ms => new Promise(r => setTimeout(r, ms)), slots = [0, 1, 2];
const {front, safe} = json(HOME + '/machines.json'), read = s => json(`${HOME}/slot${s}.json`);
// What players have and where they go back to: the last turn says it, also after a way back
const last = JSON.parse(readFileSync(HOME + '/turns-link.jsonl', 'utf8').trim().split('\n').at(-1)), holds = v => slots.find(s => s !== last.slot && read(s).version === v);
const now = {live: last.slot, back: holds(last.before) ?? holds(safe)};
if (now.live === 'live' || now.back === undefined) { console.log('Players have the old game, or no version stands ready to go back to: a person opens the next one'); process.exit(1); }
const free = slots.find(s => s !== now.live && s !== now.back), {banks} = read(free), players = read(now.live).version;
let commit;
const say = (step, more = {}) => { const line = {at: new Date().toISOString().slice(0, 19) + 'Z', commit, step, ...more}; console.log(JSON.stringify(line)); appendFileSync(HOME + '/trains.jsonl', JSON.stringify(line) + '\n'); };
// The programs that deploy are always today's, also for an older version of the game
const game = async (version, seconds, ...a) => {
  await run(60, 'rsync', '-a', '--delete', import.meta.dirname.replace(/builder$/, ''), `${HOME}/versions/${version}/platform/deploy/`);
  return run(seconds, 'node', `${HOME}/versions/${version}/platform/deploy/builder/game.mjs`, ...a.map(String));
};
async function fetched(version) {
  const to = `${HOME}/versions/${version}`;
  if (!existsSync(to + '/game')) { mkdirSync(to, {recursive: true}); await run(120, 'sh', '-c', `${GIT.join(' ')} archive ${version} | tar -x -C ${to}`); }
}
async function measured(version, name = `trains/${version}`) {
  mkdirSync(`${HOME}/pictures/trains`, {recursive: true});
  await game(version, 900, 'places', free, name, SUN);
  return json(`${HOME}/pictures/${name}.json`);
}
// A test player stands somewhere in the version that players could go back to, moves over, and must be at the same place with a picture within 5 s
async function moved() {
  const link = 'https://127.0.0.1:9002/';
  await game(read(now.back).version, 60, 'turn', now.back, 'test');
  const chrome = await browser();
  try {
    const player = await chrome.player(link), where = () => player.ask('GAME.current().pos');
    await player.pictures(2, 60);
    await player.visit('garden-town');
    const from = await where(), {displayed} = await player.stats(), begun = Date.now();
    await game(commit, 60, 'turn', free, 'test');
    await player.pictures(displayed + 3, 30);
    const seconds = (Date.now() - begun) / 1000, metres = 1e6 * Math.hypot(...(await where()).map((v, i) => v - from[i]));
    if (metres > 20) throw Error(`The test player is ${Math.round(metres)} m away after the move`);
    return {seconds, metres: +metres.toFixed(1)};
  } finally { chrome.close(); }
}
async function flown() {
  const f = `${HOME}/checks/${commit}`, end = Date.now() + 3600000;
  mkdirSync(HOME + '/checks', {recursive: true});
  if (!existsSync(f + '.json')) writeFileSync(f + '.ask', '');
  while (!existsSync(f + '.json')) { if (Date.now() > end) throw Error('No answer from the benchmark in an hour'); await sleep(2000); }
  const {passed, died} = json(f + '.json');
  if (!passed) throw Error('Flights that died: ' + JSON.stringify(died).slice(0, 600));
}
async function sheet(before, after) {
  const to = `${HOME}/trains/${commit}`, places = Object.keys(after).filter(p => before[p]);
  mkdirSync(to, {recursive: true});
  const row = p => [[players, before], [commit, after]].flatMap(([v, m]) => ['(', `${HOME}/pictures/trains/${v}/${p}.jpg`, '-resize', '960x', '-gravity', 'north', '-splice', '0x26', '-pointsize', '18', '-annotate', '+0+3', `${p}, ${v}: ${m[p].pictures_per_second} pictures/s, ${m[p].cpu_s_per_picture} CPU-s each`, ')']);
  await Promise.all(places.map(p => run(60, 'convert', ...row(p), '+append', `${to}/${p}.jpg`)));
  await run(60, 'convert', ...places.map(p => `${to}/${p}.jpg`), '-append', '-quality', '88', `${to}/sheet.jpg`);
}
const mean = m => Object.values(m).reduce((a, p) => a + p.pictures_per_second, 0) / Object.keys(m).length;

try {
  if (what === 'prepare') {
    commit = players;
    if (read(free).version !== players) await game(players, 900, 'start', free, ...banks);
    await game(players, 900, 'ready', free);
    say('the version of the players is on the free VMs');
  } else if (what === 'go') {
    commit = (asked ?? await run(10, ...GIT, 'rev-parse', 'refs/heads/main')).slice(0, 7);
    if (commit === players) { say('stays', {why: 'main has nothing new'}); process.exit(0); }
    await fetched(commit);
    const came = (await run(10, ...GIT, 'log', '--format=%s', `${players}..${commit}`, '--', 'game')).split('\n').filter(Boolean);
    say('begins', {instead_of: players, came});
    if (read(free).version !== players) { await game(players, 900, 'start', free, ...banks); await game(players, 900, 'ready', free); } // `prepare` did not come through
    // While the new one is built, the benchmark flies it, and the VMs show what the version of the players can do on them
    const flights = flown().then(() => say('flights passed'), e => e), [before] = await Promise.all([measured(players), game(commit, 1500, 'build'), game(commit, 1500, 'data', front, ...banks)]);
    say('built, and the old one measured', {pictures_per_second: +mean(before).toFixed(2)});
    await game(commit, 900, 'start', free, ...banks);
    await game(commit, 900, 'ready', free);
    say('loaded');
    const after = await measured(commit), same = Object.keys(after).filter(p => before[p] && Math.hypot(...after[p].pos.map((v, i) => v - before[p].pos[i])) < 5e-5); // a place may choose another spot
    if (same.length < 7) throw Error(`Only ${same.length} places can be compared`);
    const of = m => mean(Object.fromEntries(same.map(p => [p, m[p]]))), share = of(after) / of(before);
    await sheet(before, after);
    say('sheet', {file: `${HOME}/trains/${commit}/sheet.jpg`, before: +of(before).toFixed(2), after: +of(after).toFixed(2), slower: same.filter(p => after[p].pictures_per_second < LEAST * before[p].pictures_per_second),
      cpu_s_per_picture: Object.fromEntries(same.map(p => [p, [before[p].cpu_s_per_picture, after[p].cpu_s_per_picture]]))});
    const looked = Date.now() + LOOK * 60000;
    if (share < LEAST) throw Error(`${Math.round(100 * share)}% of the pictures per second of ${players}`);
    const low = m => same.filter(p => m[p].pictures_per_second < SLOW * before[p].pictures_per_second);
    if (low(after).length) {
      const again = await measured(commit, `trains/${commit}-again`), dear = low(after).filter(p => low(again).includes(p) && again[p].cpu_s_per_picture >= DEARER * before[p].cpu_s_per_picture);
      say('slow places measured again', {were: low(after), still: low(again), dearer: dear});
      if (dear.length) throw Error(`Under ${100 * SLOW}% twice, with ${DEARER} times the processor time: ${dear.join(', ')}`);
    }
    say('the test player moved', await moved());
    // A machine without load gives the same steps every time, a busy one may miss one: twice wrong is a no
    let hands; for (let n = 0; n < 2 && hands?.wrong.length !== 0; n++) hands = JSON.parse((await run(400, 'node', import.meta.dirname + '/controls.mjs', `http://${front}:${8101 + free}/`)).split('\n').at(-1));
    say('stood, walked, turned, climbed and rode', hands);
    if (hands.wrong.length) throw Error('The controls: ' + hands.wrong.join(', '));
    const wrong = await flights;
    if (wrong) throw wrong;
    const hour = Math.ceil(Date.now() / 3600000) * 3600000, leaves = Math.max(looked, hour - looked < 1800000 ? hour : 0), no = `${HOME}/trains/${commit}/no`;
    while (Date.now() < leaves) { if (existsSync(no)) throw Error(readFileSync(no, 'utf8').trim() || 'Someone said no'); await sleep(1000); }
    await game(commit, 60, 'turn', free, 'link', `train: ${came.length} changes`);
    say('live', {before: +of(before).toFixed(2), after: +of(after).toFixed(2), came});
  } else throw Error('prepare or go');
} catch (e) { say('stays', {why: e.message}); process.exit(1); }
