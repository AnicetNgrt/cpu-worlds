// Flies the live game in Chrome on a VM and measures the pictures a player really sees.
// Usage: node tools/fly.mjs < input.json > lines.jsonl      input: {"url", "flights": [{"id", "name"}], "out": folder for screenshots}
// Prints one JSON line per flight and movement, as in contracts/metrics.md. Progress goes to stderr.
// Chrome draws without a GPU: it shows a local 1080p stream at 60 per second with 1.3 cores. With SwiftShader it only reached 36 to 52.
// Two things are needed, or it fails: every question goes to the inner frame; navigation is not awaited before the frame exists.
import {spawn} from 'node:child_process';
import {mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';

const {url, flights, out, limit = 780} = JSON.parse(readFileSync(0, 'utf8'));
const PARTS = [['arrive', 14], ['walk', 8], ['zoom', 8], ['rest', 7]];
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
async function ask(expression) {
  const frame = (await cdp('Page.getFrameTree'))?.frameTree?.childFrames?.map(c => c.frame).find(f => contexts.has(f.id));
  if (!frame) return;
  return (await cdp('Runtime.evaluate', {expression, returnByValue: true, awaitPromise: true, contextId: contexts.get(frame.id)}))?.result?.value;
}
async function zoom(seconds) { // in for half the time, about 86 times, then back out
  const steps = 40;
  for (let i = 0; i < steps; i++) {
    cdp('Input.dispatchMouseEvent', {type: 'mouseWheel', x: 960, y: 540, deltaX: 0, deltaY: i < steps / 2 ? -100 : 100});
    await sleep(seconds * 1000 / steps);
  }
}
const key = type => cdp('Input.dispatchKeyEvent', {type, code: 'KeyW', key: 'w', windowsVirtualKeyCode: 87});

async function measure(seconds) {
  const cpu = chromeCpu(), t = Date.now();
  const r = await ask(`(async () => {
    const P = perihelion, t = performance.now(), a = P.stats().displayed;
    await new Promise(r => setTimeout(r, ${seconds * 1000}));
    const u = performance.now(), b = P.stats(), pictures = P.samples(t).filter(x => x.at <= u), shown = pictures.map(x => x.at);
    const ages = pictures.map(x => x.inputAge).filter(Number.isFinite).sort((p, q) => p - q);
    let gap = 0; [t, ...shown, u].reduce((p, q) => (gap = Math.max(gap, q - p), q));
    return {fps: +((b.displayed - a) / ((u - t) / 1000)).toFixed(2), longest_gap_ms: Math.round(gap), players: b.pilotCount ?? null,
      input_to_picture_ms: ages.length ? Math.round(ages[ages.length >> 1]) : null,
      vms: b.allocation?.active ?? null, commit: b.version ?? null}})()`);
  return r && {...r, browser_cores: +((chromeCpu() - cpu) / ((Date.now() - t) / 1000)).toFixed(1)};
}
const record = (flight, part, seconds, r) => console.log(JSON.stringify({at: new Date().toISOString().slice(0, 19) + 'Z', run, commit: r.commit ?? null, link: 'live',
  vms: r.vms ?? null, players: r.players ?? null, flight, part, seconds, fps: r.fps ?? null, longest_gap_ms: r.longest_gap_ms ?? null, input_to_picture_ms: r.input_to_picture_ms ?? null,
  cpu_s_typical: null, cpu_s_worst: null, stages: null, pictures_made: null, browser_cores: r.browser_cores ?? null, ...(r.error && {error: r.error})}));
const failed = (flight, error) => { say(flight, error); for (const [part, seconds] of PARTS) record(flight, part, seconds, {error}); };

function end(code) { chrome.kill(); setTimeout(() => { rmSync(profile, {recursive: true, force: true}); process.exit(code); }, 800); }
setTimeout(() => { say('time limit'); end(3); }, limit * 1000);
try {
  await connect();
  cdp('Page.navigate', {url});
  let ready;
  for (let i = 0; i < 80 && !ready; i++) { await sleep(500); ready = await ask('window.perihelion?.stats()?.displayed > 0'); }
  say(ready ? 'first picture' : 'no picture');
  for (const f of flights) {
    if (!ready) { failed(f.id, 'no picture'); continue; }
    const found = await ask(`(() => { const b = [...document.querySelectorAll('#newPlaces button')].find(b => b.textContent.includes(${JSON.stringify(f.name)})); b?.click(); return !!b; })()`);
    if (!found) { failed(f.id, 'place not found'); continue; }
    await sleep(1500);
    for (const [part, seconds] of PARTS) {
      if (part === 'walk') await key('keyDown');
      const moving = part === 'zoom' && zoom(seconds), r = await measure(seconds);
      await moving;
      if (part === 'walk') { await key('keyUp'); await sleep(800); }
      say(f.id, part, JSON.stringify(r));
      record(f.id, part, seconds, r ?? {error: 'page stopped answering'});
    }
    const shot = await cdp('Page.captureScreenshot', {format: 'jpeg', quality: 88});
    if (shot?.data) writeFileSync(`${out}/${f.id}.jpg`, Buffer.from(shot.data, 'base64'));
  }
  end(0);
} catch (e) { say(e.message); end(1); }
