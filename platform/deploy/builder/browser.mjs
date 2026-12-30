// A real Chrome that plays the game, for the builder. Each player gets a window of its own.
import {spawn} from 'node:child_process';
import {mkdtempSync, writeFileSync, rmSync} from 'node:fs';

const sleep = ms => new Promise(r => setTimeout(r, ms));
export const within = (ms, what, p) => { let t; return Promise.race([p, new Promise((_, no) => t = setTimeout(() => no(Error(`${what}: nothing after ${ms / 1000} s`)), ms))]).finally(() => clearTimeout(t)); };

export async function browser() {
  const home = mkdtempSync('/tmp/cpuw-chrome-');
  const chrome = spawn('google-chrome', ['--headless=new', '--no-sandbox', '--disable-dev-shm-usage', '--disable-gpu', '--no-first-run',
    '--disable-background-networking', '--disable-component-update', '--disable-renderer-backgrounding', '--disable-backgrounding-occluded-windows', '--disable-background-timer-throttling',
    '--remote-debugging-port=0', '--user-data-dir=' + home, 'about:blank'], {stdio: ['ignore', 'ignore', 'pipe']});
  const address = await within(20000, 'Chrome', new Promise(r => { let s = ''; chrome.stderr.on('data', d => { const m = (s += d).match(/ws:\/\/\S+/); if (m) r(m[0]); }); }));
  const ws = new WebSocket(address);
  await within(5000, 'Chrome', new Promise(r => ws.onopen = r));
  let last = 0;
  const open = new Map, errors = new Map;
  ws.onmessage = e => {
    const m = JSON.parse(e.data);
    if (m.id) { const [yes, no] = open.get(m.id); open.delete(m.id); m.error ? no(Error(m.error.message)) : yes(m.result); }
    else if (m.method === 'Runtime.exceptionThrown') errors.get(m.sessionId)?.push(m.params.exceptionDetails.exception?.description ?? m.params.exceptionDetails.text);
  };
  const call = (method, params = {}, sessionId, ms = 20000) => within(ms, method, new Promise((yes, no) => { open.set(++last, [yes, no]); ws.send(JSON.stringify({id: last, method, params, sessionId})); }));

  async function player(url) {
    const {targetId} = await call('Target.createTarget', {url: 'about:blank', newWindow: true, width: 1920, height: 1080});
    const {sessionId} = await call('Target.attachToTarget', {targetId, flatten: true}), wrong = [];
    errors.set(sessionId, wrong);
    const ask = async (expression, ms) => {
      const r = await call('Runtime.evaluate', {expression, returnByValue: true, awaitPromise: true}, sessionId, ms);
      if (r.exceptionDetails) throw Error(r.exceptionDetails.exception?.description ?? r.exceptionDetails.text);
      return r.result.value;
    };
    await call('Runtime.enable', {}, sessionId);
    await call('Emulation.setDeviceMetricsOverride', {width: 1920, height: 1080, deviceScaleFactor: 1, mobile: false}, sessionId);
    await call('Page.navigate', {url}, sessionId);
    const until = async (ms, what, expression) => {
      for (const end = Date.now() + ms; Date.now() < end; await sleep(50)) if (await ask(expression).catch(() => false)) return;
      throw Error(`${what}: not after ${ms / 1000} s${wrong.length ? '. Page: ' + wrong[0].slice(0, 200) : ''}`);
    };
    const key = type => call('Input.dispatchKeyEvent', {type, code: 'KeyW', key: 'w', windowsVirtualKeyCode: 87}, sessionId);
    return {
      ask,
      errors: wrong,
      close: () => call('Target.closeTarget', {targetId}),
      firstPicture: () => until(20000, 'First picture in the browser', 'window.cpuw?.stats().displayed > 0'),
      shows: release => until(15000, 'Pictures of the new release', `cpuw.stats().version === '${release}'`),
      fly: () => ask('cpuw.send("go 0 300")').then(() => key('keyDown')),
      rest: () => key('keyUp').then(() => ask('cpuw.send("go 0 2e7")')), // the cheapest view
      now: () => ask('performance.now()'),
      longestGap: from => ask(`(() => { let g = 0; [${from}, ...cpuw.samples(${from}).map(s => s.at)].reduce((a, b) => (g = Math.max(g, b - a), b)); return Math.round(g); })()`),
      // Pictures that reached the screen, not pictures sent
      speed: seconds => ask(`(async () => {
        const from = performance.now(); await new Promise(r => setTimeout(r, ${seconds * 1000}));
        const to = performance.now(), at = cpuw.samples(from).map(s => s.at).filter(t => t <= to);
        let gap = 0; [from, ...at, to].reduce((a, b) => (gap = Math.max(gap, b - a), b));
        return {fps: +(at.length / (to - from) * 1000).toFixed(1), pictures: at.length, longest_gap_ms: Math.round(gap)};
      })()`),
      // One full-size picture from a height above a planet, and how much its colours vary (0 to 255). An empty one has 0
      async picture(planet, height, file) {
        await ask(`cpuw.send('go ${planet} ${height}')`);
        const {jpeg, varies} = await ask(`(async () => {
          // The browser may be seconds behind. So: wait until the game says the player is there, then for a picture made
          // after that, then 0.7 s more so finer detail can arrive
          const until = async f => { for (const end = performance.now() + 30000; !f(); await new Promise(r => setTimeout(r, 30))) if (performance.now() > end) throw Error('Test picture: the player did not get to ${planet} ${height}'); };
          let made, there;
          await until(() => { const s = cpuw.stats().status; made = s.made; return s.planet === ${planet} && Math.abs(Math.log(s.height / ${height})) < .3; });
          await until(() => cpuw.samples(performance.now() - 2000).at(-1)?.number > made);
          there = performance.now();
          await until(() => performance.now() > there + 700 && cpuw.samples(there + 500).length);
          const game = [...document.querySelectorAll('canvas, video')].at(-1), c = Object.assign(document.createElement('canvas'), {width: 1920, height: 1080}), g = c.getContext('2d');
          g.drawImage(game, 0, 0, 1920, 1080);
          const small = new OffscreenCanvas(96, 54).getContext('2d'); small.drawImage(c, 0, 0, 96, 54);
          const p = small.getImageData(0, 0, 96, 54).data;
          const varies = [0, 1, 2].map(c => { const l = p.filter((_, i) => i % 4 === c), mean = l.reduce((a, b) => a + b) / l.length; return Math.sqrt(l.reduce((a, b) => a + (b - mean) ** 2, 0) / l.length); });
          return {jpeg: c.toDataURL('image/jpeg', .9), varies: Math.max(...varies)};
        })()`, 65000);
        writeFileSync(file, Buffer.from(jpeg.split(',')[1], 'base64'));
        return varies;
      },
    };
  }
  return {player, close() { chrome.kill('SIGKILL'); setTimeout(() => rmSync(home, {recursive: true, force: true}), 300); }};
}
