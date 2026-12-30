// Flies to places in a running game in Chrome, like a player, and saves the finished picture with its exact camera.
// Only for the link of a test game: a robot takes drawing time from the players on theirs. Run on a VM with Chrome:
//   node live.mjs OUT PLACE... < LINK      PLACE: an id of game/places. Makes OUT/PLACE.png and OUT/PLACE.json, a camera for game/draw and tools/pair
// The picture and its pose come from the game's own "Save view" (F8), the date in the sky from the picture's header.
import {spawn} from 'node:child_process';
import {mkdirSync, mkdtempSync, readFileSync, readdirSync, renameSync, rmSync, writeFileSync} from 'node:fs';
const [out, ...places] = process.argv.slice(2), url = readFileSync(0, 'utf8').trim(), sleep = ms => new Promise(r => setTimeout(r, ms));
mkdirSync(out, {recursive: true});
const profile = mkdtempSync('/tmp/capture-'), down = profile + '/down'; mkdirSync(down);
const chrome = spawn('google-chrome', ['--headless=new', '--no-sandbox', '--disable-gpu', '--no-first-run', '--window-size=1920,1080', '--remote-debugging-port=0', '--user-data-dir=' + profile, 'about:blank'], {stdio: ['ignore', 'ignore', 'pipe']});
const at = await new Promise(r => { let s = ''; chrome.stderr.on('data', d => { s += d; const m = s.match(/ws:\/\/\S+/); if (m) r(m[0]); }); });
const ws = new WebSocket(at); await new Promise(r => ws.onopen = r);
let id = 0, sid; const open = new Map, contexts = new Map;
ws.onmessage = e => { const m = JSON.parse(e.data), c = m.params?.context;
  if (m.method === 'Runtime.executionContextCreated' && c.auxData?.isDefault) contexts.set(c.auxData.frameId, c.id);
  if (m.method === 'Runtime.executionContextDestroyed') for (const [f, k] of contexts) if (k === m.params.executionContextId) contexts.delete(f);
  if (m.id) { open.get(m.id)?.(m.result); open.delete(m.id); } };
const cdp = (method, params = {}, browser) => new Promise(r => { open.set(++id, r); ws.send(JSON.stringify({id, method, params, ...(browser ? {} : {sessionId: sid})})); });
const end = code => { chrome.kill(); setTimeout(() => { rmSync(profile, {recursive: true, force: true}); process.exit(code); }, 800); };
setTimeout(() => { console.log('time limit'); end(3); }, 900e3);
const t = await cdp('Target.createTarget', {url: 'about:blank'}, 1); sid = (await cdp('Target.attachToTarget', {targetId: t.targetId, flatten: true}, 1)).sessionId;
await cdp('Browser.setDownloadBehavior', {behavior: 'allow', downloadPath: down}, 1);
await cdp('Page.enable'); await cdp('Runtime.enable');
await cdp('Emulation.setDeviceMetricsOverride', {width: 1920, height: 1080, deviceScaleFactor: 1, mobile: false});
cdp('Page.navigate', {url});
let frame; const ask = async x => (await cdp('Runtime.evaluate', {expression: x, returnByValue: true, awaitPromise: true, contextId: contexts.get(frame)}))?.result?.value;
for (let i = 0; i < 80; i++) { await sleep(500); const tree = (await cdp('Page.getFrameTree'))?.frameTree; let ok;
  for (const f of [tree?.frame, ...(tree?.childFrames ?? []).map(c => c.frame)]) if (contexts.has(f?.id)) { frame = f.id; if (await ask('window.perihelion?.stats()?.displayed > 0')) { ok = 1; break; } } if (ok) break; }
console.log('players', await ask('perihelion.stats().pilotCount'));
const now = () => ask('(()=>{const c=perihelion.current();return c&&{t:c.t,pos:c.pos,forward:c.forward,dayStamp:c.dayStamp??null,wall:Date.now(),vms:c.elastic?.active}})()');
const origin = +JSON.parse(readFileSync(new URL('../../game/settings/gateway.json', import.meta.url))).PERI_ORIGIN_MS;
const pose = png => { for (let i = 8; i < png.length; i += 12 + png.readUInt32BE(i)) if (png.toString('latin1', i + 4, i + 8) === 'tEXt') return JSON.parse(png.toString('latin1', i + 8, i + 8 + png.readUInt32BE(i)).split('\0')[1]); };
// The page knows the gateway's clock, the renderer wants world seconds. The picture that arrived quickest tells the difference best.
let shift = Infinity;
for (const p of places) {
  const began = Date.now(), go = await ask(`(()=>{const b=document.querySelector('#newPlaces button[data-site="${p}"]');b?.click();return !!b})()`);
  if (!go) { console.log(p, 'no button'); continue; }
  await sleep(9000);
  let still = 0, a = await now();
  while (still < 3 && Date.now() - began < 40e3) { await sleep(1000); const b = await now(); if (!b) continue; shift = Math.min(shift, (b.wall - origin) / 1000 - b.t); const d = Math.hypot(...b.pos.map((v, i) => v - a.pos[i])) * 1e6, r = Math.hypot(...b.forward.map((v, i) => v - a.forward[i])); if (b.t === a.t) continue; still = d < .5 && r < .002 ? still + 1 : 0; a = b; }
  await cdp('Input.dispatchKeyEvent', {type: 'keyDown', code: 'F8', key: 'F8', windowsVirtualKeyCode: 119}); await cdp('Input.dispatchKeyEvent', {type: 'keyUp', code: 'F8', key: 'F8', windowsVirtualKeyCode: 119});
  const state = await now(); let file; for (let i = 0; i < 40 && !file; i++) { await sleep(250); file = readdirSync(down).find(f => f.endsWith('.png')); }
  if (file) { renameSync(`${down}/${file}`, `${out}/${p}.png`); const c = pose(readFileSync(`${out}/${p}.png`)); writeFileSync(`${out}/${p}.json`, JSON.stringify({...c, t: c.t + shift, dayStamp: state.dayStamp})); }
  console.log(p, file ? 'saved' : 'NOT SAVED', ((Date.now() - began) / 1e3).toFixed(0) + ' s', still < 3 ? 'still moving' : '', state?.vms, 'VMs');
}
end(0);
