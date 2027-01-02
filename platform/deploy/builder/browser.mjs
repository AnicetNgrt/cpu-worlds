// A real Chrome that plays the game, for the builder. Each player gets a window of its own.
import {spawn} from 'node:child_process';
import {mkdtempSync, writeFileSync, rmSync, readFileSync} from 'node:fs';
import {HOME, SSH} from './remote.mjs';
import {buffers, localChrome} from './chrome.mjs';

const sleep = ms => new Promise(r => setTimeout(r, ms));
const within = (ms, what, p) => { let t; return Promise.race([p, new Promise((_, no) => t = setTimeout(() => no(Error(`${what}: nothing after ${ms / 1000} s`)), ms))]).finally(() => clearTimeout(t)); };
// The renewal page and the inner game have different time origins.
const PAGE = '(window.perihelion ? window : frames[0])';
const GAME = '(window.perihelion ?? frames[0]?.perihelion)'; // the game runs inside a frame that renews it

export const TURN = 1.45; // radians per second while an arrow key is held, as in game/server/flight.mjs
// SECURE: pages without https that may use the video decoder all the same, such as a gateway on the private network. Such a Chrome runs on the VM `tester` of ~/cpuw/machines.json,
// near the gateway and with nothing else to do: this VM is 35 ms away and once stood still for 1.5 s, and that looked like a fault of the version
export async function browser(secure) {
  const {tester} = JSON.parse(readFileSync(HOME + '/machines.json', 'utf8')), there = secure && tester, port = there ? 20000 + Math.floor(Math.random() * 20000) : 0;
  const home = there ? '/tmp/cpuw-chrome-' + port : mkdtempSync('/tmp/cpuw-chrome-');
  const flags = ['--headless=new', '--no-sandbox', '--disable-dev-shm-usage', '--disable-gpu', '--no-first-run',
    '--disable-background-networking', '--disable-component-update', '--disable-renderer-backgrounding', '--disable-backgrounding-occluded-windows', '--disable-background-timer-throttling',
    '--ignore-certificate-errors', // the test link signs for itself
    ...(secure ? ['--unsafely-treat-insecure-origin-as-secure=' + new URL(secure).origin] : []),
    '--remote-debugging-port=' + port, '--user-data-dir=' + home, 'about:blank'];
  // With a terminal (-tt) the Chrome over there ends with this connection
  const chrome = there ? spawn('ssh', [...SSH, '-tt', '-L', `${port}:127.0.0.1:${port}`, 'user@' + tester, `${buffers}
google-chrome ${flags.join(' ')} & p=$!; trap 'kill -9 $p; sleep .3; rm -rf ${home}; exit' HUP TERM EXIT; wait`], {stdio: ['pipe', 'pipe', 'ignore']})
    : localChrome(flags, ['ignore', 'ignore', 'pipe']);
  const address = await within(20000, 'Chrome', new Promise(r => { let s = ''; (chrome.stderr ?? chrome.stdout).on('data', d => { const m = (s += d).match(/ws:\/\/\S+/); if (m && /[\r\n]/.test(s.slice(m.index))) r(m[0]); }); }));
  const ws = new WebSocket(address);
  await within(5000, 'Chrome', new Promise(r => ws.onopen = r));
  let last = 0;
  const open = new Map, errors = new Map;
  ws.onmessage = e => {
    const m = JSON.parse(e.data);
    if (m.id) { const [yes, no] = open.get(m.id); open.delete(m.id); m.error ? no(Error(m.error.message)) : yes(m.result); }
    else if (m.method === 'Runtime.exceptionThrown') errors.get(m.sessionId)?.push(m.params.exceptionDetails.exception?.description ?? m.params.exceptionDetails.text);
    else if (m.method === 'Log.entryAdded' && m.params.entry.level === 'error') errors.get(m.sessionId)?.push(m.params.entry.text); // such as a script that is not allowed
  };
  const call = (method, params = {}, sessionId, ms = 20000) => within(ms, method, new Promise((yes, no) => { open.set(++last, [yes, no]); ws.send(JSON.stringify({id: last, method, params, sessionId})); }));

  // NAME: what the browser calls itself, so that the router can tell players on one VM apart. `cpuw-` at the start says that it is a test, see remote.mjs
  async function player(url, name = 'cpuw-check') {
    const {targetId} = await call('Target.createTarget', {url: 'about:blank', newWindow: true, width: 1920, height: 1080});
    const {sessionId} = await call('Target.attachToTarget', {targetId, flatten: true}), wrong = [];
    errors.set(sessionId, wrong);
    const ask = async (expression, ms) => {
      const r = await call('Runtime.evaluate', {expression, returnByValue: true, awaitPromise: true}, sessionId, ms);
      if (r.exceptionDetails) throw Error(r.exceptionDetails.exception?.description ?? r.exceptionDetails.text);
      return r.result.value;
    };
    await call('Runtime.enable', {}, sessionId);
    await call('Log.enable', {}, sessionId);
    await call('Emulation.setDeviceMetricsOverride', {width: 1920, height: 1080, deviceScaleFactor: 1, mobile: false}, sessionId);
    await call('Emulation.setUserAgentOverride', {userAgent: name}, sessionId);
    await call('Page.navigate', {url}, sessionId);
    return {
      errors: wrong,
      close: () => call('Target.closeTarget', {targetId}),
      stats: () => ask(GAME + '.stats()'),
      // Until this many pictures have reached the screen
      async pictures(count, seconds) {
        for (const end = Date.now() + seconds * 1000; Date.now() < end; await sleep(50)) if (await ask(`${GAME}?.stats().displayed >= ${count}`).catch(() => false)) return;
        throw Error(`Fewer than ${count} pictures in the browser after ${seconds} s${wrong.length ? '. Page: ' + wrong[0].slice(0, 200) : ''}`);
      },
      // Travels like a player who picks the place from the list, and waits until the camera stands still there
      async visit(place, travel = 5000) {
        const where = () => ask(`(()=>{const c=${GAME}.current();return c&&[c.t,...c.pos,...c.forward]})()`);
        if (!await ask(`(()=>{const b=${PAGE}.document.querySelector('#newPlaces button[data-site="${place}"]');b?.click();return !!b})()`)) throw Error('Not in the list of places: ' + place);
        await sleep(travel);
        // Only two different pictures can say that the camera stands still
        for (let still = 0, a = await where(), end = Date.now() + 60000; still < 2;) {
          if (Date.now() > end) throw Error('Did not arrive: ' + place);
          await sleep(200);
          const b = await where();
          if (!a || !b || b[0] === a[0]) { a ??= b; continue; }
          still = Math.hypot(...b.slice(1).map((v, i) => v - a[i + 1])) < 1e-6 ? still + 1 : 0;
          a = b;
        }
      },
      ask: x => ask(x.replaceAll('GAME', GAME).replaceAll('PAGE', PAGE)),
      // Holds a key, such as KeyW, as a hand does
      async hold(code, ms) {
        const press = type => call('Input.dispatchKeyEvent', {type, code, key: code === 'Space' ? ' ' : code.replace('Key', '').toLowerCase(), windowsVirtualKeyCode: {Space: 32, ArrowLeft: 37, ArrowRight: 39}[code] ?? code.charCodeAt(3)}, sessionId);
        await press('keyDown'); await sleep(ms); await press('keyUp');
      },
      async screen(file) { writeFileSync(file, Buffer.from((await call('Page.captureScreenshot', {format: 'jpeg', quality: 90}, sessionId)).data, 'base64')); },
    };
  }
  return {player, close() { chrome.kill(there ? 'SIGTERM' : 'SIGKILL'); if (!there) setTimeout(() => rmSync(home, {recursive: true, force: true}), 300); }};
}
