// Flies the live game in Chrome on a VM and measures the pictures a player really sees.
// Usage: node tools/fly.mjs < input.json > lines.jsonl      input: {"url", "out": folder for screenshots, "flights": ids from content/places.json}
// Prints one JSON line per flight and movement, as in contracts/metrics.md. Every flight gets a line, also when it fails. Progress goes to stderr.
// Chrome draws without a GPU: it shows a local 1080p stream at 60 per second with 1.3 cores. With SwiftShader it only reached 36 to 52.
// The game is in an inner frame, and a new release of the page replaces that frame.
import {spawn} from 'node:child_process';
import {mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';

const {url, out, flights, limit = 780} = JSON.parse(readFileSync(0, 'utf8'));
const names = new Map(JSON.parse(readFileSync(new URL('../content/places.json', import.meta.url), 'utf8')).map(p => [p.id, p.name]));
const PARTS = [['arrive', 14], ['walk', 8], ['zoom', 8], ['rest', 7]];
const started = Date.now(), run = new Date(started).toISOString().slice(0, 19) + 'Z';
const sleep = ms => new Promise(r => setTimeout(r, ms));
const say = (...a) => console.error(((Date.now() - started) / 1000).toFixed(1), ...a);
mkdirSync(out, {recursive: true});
const profile = mkdtempSync(tmpdir() + '/fly-');
const chrome = spawn('google-chrome', ['--headless=new', '--no-sandbox', '--disable-dev-shm-usage', '--disable-gpu',
  '--no-first-run', '--disable-component-update', '--disable-background-networking', '--window-size=1920,1080', '--remote-debugging-port=0',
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

let ws, id = 0, crashed = false;
const open = new Map, contexts = new Map;
const cdp = (method, params = {}) => new Promise(r => { open.set(++id, r); ws.send(JSON.stringify({id, method, params})); });
async function connect() {
  let page;
  for (let i = 0; i < 60 && !page; i++) {
    await sleep(500);
    try { // a port of its own, so that no other browser on this VM can take the page over
      const port = readFileSync(profile + '/DevToolsActivePort', 'utf8').split('\n')[0];
      page = (await (await fetch(`http://127.0.0.1:${port}/json`)).json()).find(p => p.type === 'page');
    } catch {}
  }
  if (!page) throw Error('Chrome did not open');
  ws = new WebSocket(page.webSocketDebuggerUrl);
  ws.onmessage = e => {
    const m = JSON.parse(e.data), c = m.params?.context;
    if (m.method === 'Runtime.executionContextCreated' && c.auxData?.isDefault) contexts.set(c.auxData.frameId, c.id);
    if (m.method === 'Runtime.executionContextDestroyed') for (const [f, k] of contexts) if (k === m.params.executionContextId) contexts.delete(f);
    if (m.method === 'Inspector.targetCrashed') { crashed = true; for (const answer of open.values()) answer(); open.clear(); }
    if (m.id) { open.get(m.id)?.(m.result); open.delete(m.id); }
  };
  await new Promise(r => ws.onopen = r);
  await cdp('Page.enable'); await cdp('Runtime.enable'); await cdp('Inspector.enable');
}
let game; // the context of the frame that shows the game now
const ask = async expression => (await cdp('Runtime.evaluate', {expression, returnByValue: true, awaitPromise: true, contextId: game}))?.result?.value;
async function findGame() {
  for (game of [...contexts.values()].reverse()) if (await ask('window.perihelion?.stats()?.displayed > 0')) return true;
  return false;
}
async function zoom(seconds) { // in for half the time, about 86 times, then back out
  const steps = 40;
  for (let i = 0; i < steps; i++) {
    cdp('Input.dispatchMouseEvent', {type: 'mouseWheel', x: 960, y: 540, deltaX: 0, deltaY: i < steps / 2 ? -100 : 100});
    await sleep(seconds * 1000 / steps);
  }
}
const key = type => cdp('Input.dispatchKeyEvent', {type, code: 'KeyW', key: 'w', windowsVirtualKeyCode: 87});

// The gateway adds up its finished pictures and the CPU time that the workers reported for them. Its totals are read before and after.
async function measure(seconds) {
  const cpu = chromeCpu(), t = Date.now();
  const r = await ask(`(async () => {
    const totals = async () => (await (await fetch('/health', {cache: 'no-store'})).json()).sharing.poly.phase62;
    const P = perihelion, work = await totals(), t = performance.now(), before = P.stats();
    await new Promise(r => setTimeout(r, ${seconds * 1000}));
    const u = performance.now(), s = P.stats(), worked = await totals(), all = P.samples(t).filter(x => x.at <= u), shown = all.map(x => x.at), whole = v => v === undefined ? null : Math.round(v);
    const middle = f => { const a = all.map(f).filter(Number.isFinite).sort((p, q) => p - q); return a[a.length >> 1]; };
    let gap = 0; [t, ...shown, u].reduce((p, q) => (gap = Math.max(gap, q - p), q));
    let last = before.frame, made = 0; // numbers start at 1 again after a new connection
    for (const x of all) { made += x.frame > last ? x.frame - last : 1; last = x.frame; }
    const pictures = worked.cpuN - work.cpuN;
    return {commit: s.version ?? null, vms: P.current()?.workers?.length ?? null, players: s.pilotCount ?? null,
      fps: +(shown.length / (u - t) * 1000).toFixed(2), longest_gap_ms: Math.round(gap), input_to_picture_ms: whole(middle(x => x.inputAge)),
      cpu_s: pictures > 0 ? +((worked.cpu - work.cpu) / pictures / 1e6).toFixed(2) : null, cpu_pictures: pictures, pictures_made: made, pictures_shown: all.length}})()`);
  return r && {...r, browser_cores: +((chromeCpu() - cpu) / ((Date.now() - t) / 1000)).toFixed(1)};
}
const recorded = new Set;
function record(flight, part, seconds, r) {
  recorded.add(flight);
  say(flight, part, JSON.stringify(r));
  console.log(JSON.stringify({at: new Date().toISOString().slice(0, 19) + 'Z', run, flight, part, seconds, ...r}));
}

async function fly(flight) {
  const why = lost => crashed ? 'the page crashed' : contexts.size ? lost : 'the page is gone';
  if (!await findGame()) return record(flight, 'arrive', PARTS[0][1], {error: why('no picture')});
  if (!await ask(`(() => { const b = [...document.querySelectorAll('#newPlaces button')].find(b => b.textContent.includes(${JSON.stringify(names.get(flight))})); b?.click(); return !!b; })()`))
    return record(flight, 'arrive', PARTS[0][1], {error: 'place not found'});
  await sleep(1500);
  for (const [part, seconds] of PARTS) {
    if (!await findGame()) return record(flight, part, seconds, {error: why('no picture')});
    if (part === 'walk') await key('keyDown');
    const moving = part === 'zoom' && zoom(seconds), r = await measure(seconds);
    await moving;
    if (part === 'walk') { await key('keyUp'); await sleep(800); }
    if (!r) return record(flight, part, seconds, {error: why('the page was replaced or reloaded')});
    record(flight, part, seconds, r);
    if (part !== 'arrive') continue; // before it moves, so that every run has the same view
    const shot = await cdp('Page.captureScreenshot', {format: 'jpeg', quality: 88});
    if (shot?.data) writeFileSync(`${out}/${flight}.jpg`, Buffer.from(shot.data, 'base64'));
  }
}

function end(code, error) {
  for (const f of flights) if (!recorded.has(f)) record(f, 'arrive', PARTS[0][1], {error});
  chrome.kill();
  setTimeout(() => { rmSync(profile, {recursive: true, force: true}); process.exit(code); }, 800);
}
setTimeout(() => end(3, 'the run took too long'), limit * 1000);
try {
  await connect();
  cdp('Page.navigate', {url});
  for (let i = 0; i < 80 && !await findGame(); i++) await sleep(500);
  for (const f of flights) await fly(f);
  end(0);
} catch (e) { end(1, e.message); }
