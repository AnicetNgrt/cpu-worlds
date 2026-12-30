// Plays in a real browser and measures what reached the screen. Needs Playwright, found through NODE_PATH.
// node measure.mjs '{"url": "...", "browser": "chrome", "seconds": 40, "code": true, "shot": "/tmp/a.png", "go": "go 0 300"}'
// without: hide something from the page, "VideoDecoder" tests the fallback for older browsers.
// code: read the stand-in's bar code from every drawn picture, to prove that each number was really on the canvas.
import {createRequire} from 'node:module';
const {chromium, webkit, firefox} = createRequire(process.env.NODE_PATH + '/')('playwright');
const {url, browser = 'chrome', seconds = 40, code = false, shot, go = 'go 0 300', without, size = [1920, 1080]} = JSON.parse(process.argv[2]);
const b = browser === 'chrome' ? await chromium.launch({channel: 'chrome', args: ['--enable-unsafe-swiftshader']}) : await {webkit, firefox}[browser].launch();
const page = await b.newPage({viewport: {width: size[0], height: size[1]}});
page.on('pageerror', e => console.error('page error:', e.message));
if (without) await page.addInitScript(name => { delete window[name]; }, without); // as in a browser that lacks it
if (code) await page.addInitScript(() => {
  window.codes = [];
  const strip = Object.assign(document.createElement('canvas'), {width: 480, height: 12}).getContext('2d', {willReadFrequently: true});
  const draw = CanvasRenderingContext2D.prototype.drawImage;
  CanvasRenderingContext2D.prototype.drawImage = function (image, ...at) {
    draw.call(this, image, ...at);
    draw.call(strip, this.canvas, 0, 0, 480, 12, 0, 0, 480, 12);
    const p = strip.getImageData(0, 0, 480, 12).data;
    let n = 0;
    for (let i = 0; i < 32; i++) n = n * 2 + (p[(6 * 480 + i * 12 + 6) * 4] > 127);
    codes.push(n);
  };
});
const t0 = Date.now();
await page.goto(url);
await page.waitForFunction(() => window.cpuw?.stats().displayed > 0, null, {timeout: 30000});
const first = Date.now() - t0;
await page.evaluate(go => cpuw.send(go), go);
await page.waitForTimeout(1500);
const from = await page.evaluate(() => ({at: performance.now(), stats: cpuw.stats()}));
const part = seconds * 1000 / 4;
await page.waitForTimeout(part); // rest
for (let i = 0; i < part / 250; i++) { // single key presses
  await page.keyboard.down('KeyD');
  await page.waitForTimeout(90 + i * 7 % 40);
  await page.keyboard.up('KeyD');
  await page.waitForTimeout(110);
}
await page.keyboard.down('KeyW'); // fly in and look around
await page.mouse.move(900, 500);
await page.mouse.down();
for (let i = 0; i < part / 50; i++) { await page.mouse.move(900 + 200 * Math.sin(i / 20), 500 + 60 * Math.cos(i / 15)); await page.waitForTimeout(50); }
await page.mouse.up();
await page.keyboard.up('KeyW');
if (shot) await page.screenshot({path: shot});
await page.keyboard.down('Equal');
await page.waitForTimeout(part / 2);
await page.keyboard.up('Equal');
await page.keyboard.down('Minus');
await page.waitForTimeout(part / 2);
await page.keyboard.up('Minus');
const r = await page.evaluate(({at, stats: a}) => {
  const b = cpuw.stats(), s = cpuw.samples(at), until = performance.now();
  const sorted = f => s.map(f).filter(x => x !== undefined && isFinite(x)).sort((x, y) => x - y);
  const spread = f => { const v = sorted(f), q = p => +v[Math.min(v.length - 1, Math.floor(p * v.length))]?.toFixed(1); return {median: q(.5), p95: q(.95), most: q(1)}; };
  let gap = 0, wrong = 0;
  [at, ...s.map(x => x.at), until].reduce((p, q) => (gap = Math.max(gap, q - p), q));
  s.reduce((p, q) => (wrong += q.number !== p.number + 1, q));
  const span = (until - at) / 1000;
  let codes;
  if (window.codes) { const c = window.codes; codes = {read: c.length, notInARow: c.slice(1).filter((n, i) => n !== c[i] + 1).length, first: c[0], last: c.at(-1)}; }
  return {decoder: b.decoder, version: b.version, seconds: +span.toFixed(1), fps: +((b.displayed - a.displayed) / span).toFixed(2), longestGapMs: Math.round(gap),
    received: b.received - a.received, decoded: b.decoded - a.decoded, displayed: b.displayed - a.displayed, dropped: b.dropped, gaps: b.gaps, missed: b.missed, numbersNotInARow: wrong, codes,
    inputToPictureMs: spread(x => x.inputToPicture), receivedToShownMs: spread(x => x.at - x.received), decodeMs: spread(x => x.decoded - x.received), waiting: spread(x => x.waiting), drawMs: spread(x => x.draw), waitMs: spread(x => x.wait), encodeMs: spread(x => x.encode),
    kilobytes: spread(x => x.bytes / 1000), mbitPerSecond: +(s.reduce((n, x) => n + x.bytes, 0) * 8e-6 / span).toFixed(1), players: b.players};
}, from);
console.log(JSON.stringify({browser, firstPictureMs: first, ...r}, null, 1));
await b.close();
