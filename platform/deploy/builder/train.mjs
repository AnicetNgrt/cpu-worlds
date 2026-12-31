// The hourly train: the newest commit of main goes to all players when it has passed. The systemd timer cpuw-train starts it every hour, one at a time.
//   train.mjs prepare       the version players have is loaded on the free VMs too and flown to eleven places there, once. It lies there as the reserve until a new version needs the VMs
// Everything but the move runs through the spare gateway: a test on the front costs the players pictures.
//   train.mjs go [COMMIT]   the newest main, or COMMIT, to leave a bad one out. At its end it prepares the next one
// All that needs no answer of the benchmark runs beside its flights: build, load, a tour of all places so that no VM is cold, eleven places, controls, the move. So players have a version a few minutes after its last flight.
// Checks: all maps in place and one program everywhere (`start`, `ready`); the benchmark's flights (~/cpuw/checks) and the cycles they cost against the version players have; eleven places
// under the same sun and on the same VMs as that version, together at least LEAST of its pictures per second, and none DEARER in cycles per picture, both measured again before it is a no;
// a test player who walks, turns, climbs and rides as before (controls.mjs), and one who keeps the place through the move. A sheet shows all places, old beside new, in
// ~/cpuw/trains/COMMIT/sheet.jpg. Glaring colours or hard edges in a flight are a no (`glaring` of the benchmark), and so is a place that twice looks different 3 s after the arrival.
// ~/cpuw/trains/COMMIT/no stops it: a text with the reason. Without one for LOOK minutes after the sheet the answer is yes.
// Every step is a line in ~/cpuw/trains.jsonl, the last one says `live` or `stays`. The version before stays loaded, follow.mjs goes back to it by itself.
import {readFileSync, writeFileSync, appendFileSync, mkdirSync, existsSync} from 'node:fs';
import {HOME, run} from './remote.mjs';
import {browser} from './browser.mjs';

const LEAST = .9, DEARER = 1.25, LOOK = 10, GLARING = 10 /* a ship drawn blue with white blocks had 21 to 51, all else under 4 */, CHANGED = 10 /* per cent; right pictures had up to 3.3 */, [what, asked] = process.argv.slice(2), GIT = ['git', '-C', HOME + '/main.git'];
const json = f => JSON.parse(readFileSync(f, 'utf8')), sleep = ms => new Promise(r => setTimeout(r, ms)), slots = [0, 1, 2];
const {front, safe} = json(HOME + '/machines.json'), read = s => json(`${HOME}/slot${s}.json`);
// What players have and where they go back to: the last turn says it, also after a way back
let now, free, banks, players, commit;
function stand() {
  const last = JSON.parse(readFileSync(HOME + '/turns-link.jsonl', 'utf8').trim().split('\n').at(-1)), holds = v => slots.find(s => s !== last.slot && read(s).version === v);
  const no = v => existsSync(`${HOME}/trains/${v}/no`);
  now = {live: last.slot, back: (no(last.before) ? undefined : holds(last.before)) ?? holds(safe)};
  if (now.live === 'live' || now.back === undefined) { console.log('Players have the old game, or no version stands ready to go back to: a person opens the next one'); process.exit(1); }
  free = slots.find(s => s !== now.live && s !== now.back); ({banks} = read(free)); players = read(now.live).version;
}
stand();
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
async function measured(version, sun, name = `trains/${version}`) {
  mkdirSync(`${HOME}/pictures/trains`, {recursive: true});
  await game(version, 900, 'places', free, name, sun);
  return json(`${HOME}/pictures/${name}.json`);
}
// Every VM draws every place of the page once before anybody measures or plays there: a VM that joined cold owed the most strips in a visit, and a picture took 6 s
const warm = async () => { const {version, places, seconds, missed, not_drawn} = JSON.parse((await run(1500, 'node', import.meta.dirname + '/warm.mjs', 'once', String(free))).split('\n').at(-1)); say('warm', {version, places, seconds, missed, not_drawn}); };
// The places of the version players have count as long as the same VMs are free and its sun is still ahead
const kept = () => { try { const b = json(`${HOME}/trains/${players}/before.json`); return String(b.banks) === String(banks) && b.sun > Date.now() / 1000 + 1500 && Object.keys(b.places).length > 6 ? b : null; } catch { return null; } };
async function prepared() {
  if (read(free).version !== players) { await game(players, 1500, 'data', ...banks); await game(players, 900, 'start', free, ...banks); }
  await game(players, 900, 'ready', free);
  if (kept()) return;
  await game(players, 200, 'through', free, 'spare');
  await warm();
  const sun = Math.round(Date.now() / 1000) + 10800, places = await measured(players, sun);
  await game(players, 200, 'through', free, 'front');
  mkdirSync(`${HOME}/trains/${players}`, {recursive: true});
  writeFileSync(`${HOME}/trains/${players}/before.json`, JSON.stringify({banks, sun, places}));
  say('the version of the players is the reserve, and measured', {version: players, pictures_per_second: +mean(places).toFixed(2)});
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
  const {passed, died, cost, glaring = []} = json(f + '.json'), loud = glaring.filter(g => g.number > GLARING).map(g => g.flight);
  if (!passed) throw Error('Flights that died: ' + JSON.stringify(died).slice(0, 600));
  if (loud.length) throw Error('Glaring colours or hard edges: ' + loud.join(', '));
  return cost;
}
async function sheet(before, after) {
  const to = `${HOME}/trains/${commit}`, places = Object.keys(after).filter(p => before[p]);
  mkdirSync(to, {recursive: true});
  const row = p => [[players, before], [commit, after]].flatMap(([v, m]) => ['(', `${HOME}/pictures/trains/${v}/${p}.jpg`, '-resize', '960x', '-gravity', 'north', '-splice', '0x26', '-pointsize', '18', '-annotate', '+0+3', `${p}, ${v}: ${m[p].pictures_per_second} pictures/s, ${m[p].gigacycles_per_picture} billion cycles each`, ')']);
  await Promise.all(places.map(p => run(60, 'convert', ...row(p), '+append', `${to}/${p}.jpg`)));
  await run(60, 'convert', ...places.map(p => `${to}/${p}.jpg`), '-append', '-quality', '88', `${to}/sheet.jpg`);
}
const mean = m => Object.values(m).reduce((a, p) => a + p.pictures_per_second, 0) / Object.keys(m).length;

// Load, look and fly, all on the free VMs
async function tried(before) {
  await Promise.all([game(commit, 1500, 'build'), game(commit, 1500, 'data', front, ...banks)]);
  await game(commit, 900, 'start', free, ...banks);
  await game(commit, 900, 'ready', free);
  say('loaded');
  await game(commit, 200, 'through', free, 'spare');
  await warm();
  const after = await measured(commit, before.sun), same = Object.keys(after).filter(p => before.places[p] && Math.hypot(...after[p].pos.map((v, i) => v - before.places[p].pos[i])) < 5e-5); // a place may choose another spot
  if (same.length < 7) throw Error(`Only ${same.length} places can be compared`);
  const of = (m, key = 'pictures_per_second') => +same.reduce((a, p) => a + m[p][key], 0).toFixed(1), both = key => [of(before.places, key), of(after, key)];
  await sheet(before.places, after);
  const looked = Date.now() + LOOK * 60000, slow = m => of(m) < LEAST * of(before.places), dear = m => same.filter(p => m[p].gigacycles_per_picture > DEARER * before.places[p].gigacycles_per_picture), strange = m => Object.keys(m).filter(p => m[p].changed_percent > CHANGED);
  say('sheet', {file: `${HOME}/trains/${commit}/sheet.jpg`, pictures_per_second: both('pictures_per_second'), gigacycles_per_picture: both('gigacycles_per_picture'), ack_ms: both('ack_ms'), age_ms: both('age_ms'), dear: dear(after), strange: strange(after)});
  if (slow(after) || dear(after).length || strange(after).length) {
    const again = await measured(commit, before.sun, `trains/${commit}-again`), twice = dear(again).filter(p => dear(after).includes(p)), odd = strange(again).filter(p => strange(after).includes(p));
    say('measured again', {pictures_per_second: of(again), dear: twice, strange: odd});
    if (slow(after) && slow(again)) throw Error(`Twice under ${100 * LEAST}% of the pictures per second of ${players}`);
    if (twice.length) throw Error(`Twice more than ${DEARER} times the cycles: ${twice.join(', ')}`);
    if (odd.length) throw Error('Twice another picture 3 s after the arrival: ' + odd.join(', '));
  }
  // A machine without load gives the same steps every time, a busy one may miss one: twice wrong is a no
  let hands; for (let n = 0; n < 2 && hands?.wrong.length !== 0; n++) hands = JSON.parse((await run(400, 'node', import.meta.dirname + '/controls.mjs', `http://${read(free).through}:${8101 + free}/`)).split('\n').at(-1));
  say('stood, walked, turned, climbed and rode', hands);
  if (hands.wrong.length) throw Error('The controls: ' + hands.wrong.join(', '));
  say('the test player moved', await moved()); // the drawing VMs are at the front again from here on
  return {looked, before: of(before.places), after: of(after)};
}
async function go() {
  commit = (asked ?? await run(10, ...GIT, 'rev-parse', 'refs/heads/main')).slice(0, 7);
  if (commit === players) return say('stays', {why: 'main has nothing new'});
  await fetched(commit);
  const came = (await run(10, ...GIT, 'log', '--format=%s', `${players}..${commit}`, '--', 'game')).split('\n').filter(Boolean);
  if (!came.length) return say('stays', {why: 'the game has nothing new'});
  say('begins', {instead_of: players, came});
  // Both come to their end also when one says no: nothing of them still runs when the VMs are used again
  const all = await Promise.allSettled([flown().then(cost => (say('flights passed', {cost: cost?.total}), cost)), (kept() ? Promise.resolve() : prepared()).then(() => tried(kept()))]);
  const no = all.find(r => r.status === 'rejected');
  if (no) throw no.reason;
  const [cost, {looked, ...speed}] = all.map(r => r.value), said = `${HOME}/trains/${commit}/no`;
  // Small losses pass every time and still add up: the cycles against the first version of ours that players had
  const file = HOME + '/costs.json', costs = json(file), sum = cost?.against === players && costs[players] ? +(costs[players] * cost.total).toFixed(3) : undefined;
  if (sum) writeFileSync(file, JSON.stringify({...costs, [commit]: sum}));
  if (cost?.against === players && cost.total > 1 / LEAST) throw Error(`A picture costs ${cost.total} times the cycles over ${cost.flights} flights`);
  while (Date.now() < looked) { if (existsSync(said)) throw Error(readFileSync(said, 'utf8').trim() || 'Someone said no'); await sleep(1000); }
  await game(commit, 60, 'turn', free, 'link', `train: ${came.length} changes`);
  say('live', {...speed, cost: cost?.total, cost_since_the_first: sum, came});
}
if (!['prepare', 'go'].includes(what)) throw Error('prepare or go');
let good = true;
if (what === 'go') { try { await go(); } catch (e) { good = false; say('stays', {why: e.message}); } stand(); }
await prepared();
process.exit(good ? 0 : 1);
