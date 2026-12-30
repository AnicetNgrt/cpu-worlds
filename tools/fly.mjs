// Flies the live game in Chrome on a VM and measures the pictures a player really sees.
// Usage: node tools/fly.mjs < input.json > lines.jsonl      input: {"url", "out": folder for screenshots, "link": "live"}
// Prints one JSON line per flight and movement, as in contracts/metrics.md. Progress goes to stderr.
// The link shows the game or, until it is replaced, the previous one. The game flies the routes in platform/play/flights and then
// walks a little. The previous one goes to the places in platform/watch/places-before.json.
// Chrome draws without a GPU: it shows a local 1080p stream at 60 per second with 1.3 cores. With SwiftShader it only reached 36 to 52.
import {spawn} from 'node:child_process';
import {mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';

const {url, out, link = 'live', limit = 780} = JSON.parse(readFileSync(0, 'utf8'));
const load = file => JSON.parse(readFileSync(new URL('../' + file, import.meta.url), 'utf8'));
const BEFORE = [['arrive', 14], ['walk', 8], ['zoom', 8], ['rest', 7]];
const PORT = 9777, started = Date.now(), run = new Date(started).toISOString().slice(0, 19) + 'Z';
const sleep = ms => new Promise(r => setTimeout(r, ms));
const say = (...a) => console.error(((Date.now() - started) / 1000).toFixed(1), ...a);
mkdirSync(out, {recursive: true});
const profile = mkdtempSync(tmpdir() + '/fly-');
const chrome = spawn('google-chrome', ['--headless=new', '--no-sandbox', '--disable-dev-shm-usage', '--disable-gpu',
  '--no-first-run', '--disable-component-update', '--disable-background-networking', '--window-size=1920,1080', '--remote-debugging-port=' + PORT,
  '--user-data-dir=' + profile, 'about:blank'], {stdio: 'ignore'});

function chromeCpu() { // CPU-seconds used so far by Chrome and all its children
  const parent = new Map, used = new Map;
  for (const pid of readdirSync('/proc').filter(x => /^\d+$/.test(x))) try {
    const f = readFileSync(`/proc/${pid}/stat`, 'utf8').replace(/^.*\) /s, '').split(' ');
    parent.set(+pid, +f[1]); used.set(+pid, (+f[11] + +f[12]) / 100);
  } catch {}
  const ours = p => { for (; p > 1; p = parent.get(p)) if (p === chrome.pid) return true; return false; };
  return [...used].reduce((sum, [pid, s]) => sum + (ours(pid) ? s : 0), 0);
}

let ws, id = 0;
const open = new Map, contexts = new Map;
const cdp = (method, params = {}) => new Promise(r => { open.set(++id, r); ws.send(JSON.stringify({id, method, params})); });
async function connect() {
  let page;
  for (let i = 0; i < 60 && !page; i++) {
    await sleep(500);
    try { page = (await (await fetch(`http://127.0.0.1:${PORT}/json`)).json()).find(p => p.type === 'page'); } catch {}
  }
  if (!page) throw Error('Chrome did not open');
  ws = new WebSocket(page.webSocketDebuggerUrl);
  ws.onmessage = e => {
    const m = JSON.parse(e.data), c = m.params?.context;
    if (m.method === 'Runtime.executionContextCreated' && c.auxData?.isDefault) contexts.set(c.auxData.frameId, c.id);
    if (m.method === 'Runtime.executionContextDestroyed') for (const [f, k] of contexts) if (k === m.params.executionContextId) contexts.delete(f);
    if (m.id) { open.get(m.id)?.(m.result); open.delete(m.id); }
  };
  await new Promise(r => ws.onopen = r);
  await cdp('Page.enable'); await cdp('Runtime.enable');
}
let frame; // the previous game's page is an inner frame
async function ask(expression) {
  const r = await cdp('Runtime.evaluate', {expression, returnByValue: true, awaitPromise: true, contextId: contexts.get(frame)});
  return r?.result?.value;
}
async function findGame() { // 'cpuw', 'perihelion' or nothing, once a picture is shown
  const tree = (await cdp('Page.getFrameTree'))?.frameTree;
  for (const f of [tree?.frame, ...(tree?.childFrames ?? []).map(c => c.frame)]) if (contexts.has(f?.id)) {
    frame = f.id;
    const game = await ask(`['cpuw', 'perihelion'].find(g => window[g]?.stats()?.displayed > 0)`);
    if (game) return game;
  }
}
async function zoom(seconds) { // in for half the time, about 86 times, then back out
  const steps = 40;
  for (let i = 0; i < steps; i++) {
    cdp('Input.dispatchMouseEvent', {type: 'mouseWheel', x: 960, y: 540, deltaX: 0, deltaY: i < steps / 2 ? -100 : 100});
    await sleep(seconds * 1000 / steps);
  }
}
const key = type => cdp('Input.dispatchKeyEvent', {type, code: 'KeyW', key: 'w', windowsVirtualKeyCode: 87});
async function look(seconds) { // slowly left and right with the mouse button held
  const mouse = (type, x) => cdp('Input.dispatchMouseEvent', {type, x, y: 540, button: 'left', buttons: 1, clickCount: 1});
  await mouse('mousePressed', 960);
  for (let i = 1; i <= seconds * 20; i++) { mouse('mouseMoved', 960 + Math.round(200 * Math.sin(i / 20))); await sleep(50); }
  await mouse('mouseReleased', 960);
}

async function measure(game, seconds) {
  const cpu = chromeCpu(), t = Date.now();
  const r = await ask(`(async () => {
    const G = ${game}, t = performance.now();
    await new Promise(r => setTimeout(r, ${seconds * 1000}));
    const u = performance.now(), s = G.stats(), all = G.samples(t).filter(x => x.at <= u), shown = all.map(x => x.at), now = ${game === 'cpuw'};
    const sorted = f => all.map(f).filter(Number.isFinite).sort((p, q) => p - q), middle = a => a.length ? a[a.length >> 1] : null, whole = v => v === null ? null : Math.round(v);
    let gap = 0; [t, ...shown, u].reduce((p, q) => (gap = Math.max(gap, q - p), q));
    const cost = now ? sorted(x => x.cpu || NaN) : [];
    return {commit: s.version ?? null, vms: now ? middle(sorted(x => x.vms)) : s.allocation?.active ?? null, players: (now ? s.players : s.pilotCount) ?? null,
      fps: +(shown.length / (u - t) * 1000).toFixed(2), longest_gap_ms: Math.round(gap), input_to_picture_ms: whole(middle(sorted(x => now ? x.inputToPicture : x.inputAge))),
      cpu_s_typical: middle(cost), cpu_s_worst: cost.at(-1) ?? null, stages: null,
      pictures_made: now ? all.reduce((n, x, i) => n + (i && x.number > all[i - 1].number ? x.number - all[i - 1].number : 1), 0) : null, // a new release counts from 1 again
      pictures_shown: all.length}})()`);
  return r && {...r, browser_cores: +((chromeCpu() - cpu) / ((Date.now() - t) / 1000)).toFixed(1)};
}
const NOTHING = {commit: null, vms: null, players: null, fps: null, longest_gap_ms: null, input_to_picture_ms: null, cpu_s_typical: null, cpu_s_worst: null, stages: null,
  pictures_made: null, pictures_shown: null, browser_cores: null};
function record(flight, part, seconds, r) {
  say(flight, part, JSON.stringify(r));
  console.log(JSON.stringify({at: new Date().toISOString().slice(0, 19) + 'Z', run, link, flight, part, seconds, ...NOTHING, ...r ?? {error: 'page stopped answering'}}));
}
async function picture(name) {
  const shot = await cdp('Page.captureScreenshot', {format: 'jpeg', quality: 88});
  if (shot?.data) writeFileSync(`${out}/${name}.jpg`, Buffer.from(shot.data, 'base64'));
}

async function flyRoute(f) {
  const place = 'cpuw.stats().status.place', seconds = f.keys.at(-1).t;
  let before, now;
  for (let i = 0; i < 20 && (before = now, now = await ask(place), before !== now); i++) await sleep(500); // stand still first
  await ask(`cpuw.send('flight ${f.id}')`);
  let moves;
  for (let i = 0; i < 150 && !moves; i++) { await sleep(100); moves = await ask(place) !== now; }
  if (!moves) return record(f.id, 'route', seconds, {error: 'flight did not start'});
  record(f.id, 'route', seconds, await measure('cpuw', seconds - 1));
  await picture(f.id);
  await key('keyDown');
  const looking = look(4), r = await measure('cpuw', 4);
  await looking;
  await key('keyUp');
  record(f.id, 'walk', 4, r);
}

async function visitBefore(f) {
  const found = await ask(`(() => { const b = [...document.querySelectorAll('#newPlaces button')].find(b => b.textContent.includes(${JSON.stringify(f.name)})); b?.click(); return !!b; })()`);
  if (!found) return record(f.id, 'arrive', BEFORE[0][1], {error: 'place not found'});
  await sleep(1500);
  for (const [part, seconds] of BEFORE) {
    if (part === 'walk') await key('keyDown');
    const moving = part === 'zoom' && zoom(seconds), r = await measure('perihelion', seconds);
    await moving;
    if (part === 'walk') { await key('keyUp'); await sleep(800); }
    record(f.id, part, seconds, r);
  }
  await picture(f.id);
}

function end(code) { chrome.kill(); setTimeout(() => { rmSync(profile, {recursive: true, force: true}); process.exit(code); }, 800); }
setTimeout(() => { say('time limit'); end(3); }, limit * 1000);
try {
  await connect();
  cdp('Page.navigate', {url});
  let game;
  for (let i = 0; i < 80 && !game; i++) { await sleep(500); game = await findGame(); }
  say(game ? 'first picture' : 'no picture');
  const routes = readdirSync(new URL('../platform/play/flights/', import.meta.url)).sort().map(f => load('platform/play/flights/' + f));
  if (!game) for (const f of routes) record(f.id, 'route', f.keys.at(-1).t, {error: 'no picture'});
  if (game === 'cpuw') for (const f of routes) await flyRoute(f);
  if (game === 'perihelion') {
    const names = new Map(load('content/places.json').map(p => [p.id, p.name]));
    for (const id of load('platform/watch/places-before.json')) await visitBefore({id, name: names.get(id)});
  }
  end(0);
} catch (e) { say(e.message); end(1); }
