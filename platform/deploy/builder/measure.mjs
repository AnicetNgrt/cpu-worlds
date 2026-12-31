// What a version costs: one test player goes to each place and stands there. For every place the pictures per second, the longest gap, the processor seconds and cycles of all
// drawing VMs for one picture, the drawing and the waiting time of the slowest VM, the way, how old pictures are at the player and until the answer to them comes, how many may be
// under way, how much of the picture right after the arrival looks different 3 s later (a piece from another place shows there), and a picture. Two versions compare only on the same VMs, one after the other
import {mkdirSync} from 'node:fs';
import {execFileSync} from 'node:child_process';
import {browser} from './browser.mjs';
import {on, SSH, run} from './remote.mjs';

const sleep = ms => new Promise(r => setTimeout(r, ms)), middle = a => { const v = a.filter(x => x != null).sort((x, y) => x - y); return v.length ? v[v.length >> 1] : null; };
const round = (v, n) => v == null ? null : +v.toFixed(n);

// Per cent of the squares of 16 pixels whose colour is clearly another in the second picture
const small = file => execFileSync('ffmpeg', ['-v', 'error', '-i', file, '-vf', 'scale=120:68:flags=area', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-']);
function changed(one, two) {
  const a = small(one), b = small(two); let n = 0;
  for (let i = 0; i < a.length; i += 3) if (Math.max(...[0, 1, 2].map(c => Math.abs(a[i + c] - b[i + c]))) > 32) n++;
  return 300 * n / a.length;
}

// URL of the gateway, BANKS that draw for it, OUT a folder for the pictures. STOP() is asked after every place; a text ends it
export async function measure(url, banks, places, out, {seconds = 15, stop = () => null} = {}) {
  mkdirSync(out, {recursive: true});
  const health = () => fetch(url + 'health', {signal: AbortSignal.timeout(4000)}).then(r => r.json()).catch(() => null);
  const used = async () => (await Promise.all(banks.map(b => on(b, `cut -d' ' -f14,15 /proc/$(pgrep -xo worker)/stat; grep '^cpu ' /proc/stat | cut -d' ' -f3-10`).then(o => {
    const [own, all] = o.split('\n').map(l => l.split(' ').map(Number));
    return {own: (own[0] + own[1]) / 100, lost: all[7], all: all.reduce((a, b) => a + b, 0)};
  }))));
  const chrome = await browser(url), found = {};
  try {
    const player = await chrome.player(url, 'cpuw-measure');
    await player.pictures(1, 60);
    for (const place of places) {
      const why = await stop();
      if (why) throw Error('Stopped: ' + why);
      await player.visit(place);
      const first = `${out}/${place}-arrival.jpg`, second = `${out}/${place}-3s.jpg`;
      await player.screen(first); await sleep(3000); await player.screen(second);
      const before = await used(), from = await player.ask('(()=>{const s=GAME.stats(),c=GAME.current();return {t:PAGE.performance.now(),n:s.displayed,pos:c.pos}})()'), seen = [];
      // A busy neighbour on the host makes a picture cost more seconds, but hardly more cycles. The program of an older kernel counts as well
      const counted = Promise.all(banks.map(b => run(seconds + 20, 'ssh', ...SSH, 'user@' + b, `sudo $(ls /usr/lib/linux-tools-*/perf | tail -1) stat -x, -e cycles:u -p $(pgrep -xo worker) sleep ${seconds} 2>&1 | cut -d, -f1`).then(Number, () => 0)));
      // The page keeps only the last 600 presentations. Read the new
      // ones as we go so a full buffer cannot look like a long stall.
      // Use the display count to include each timestamp exactly once.
      let total = from.n, last = from.t, gap = 0;
      async function presentations() {
        const {t, n, at} = await player.ask(`(()=>{
          const n=GAME.stats().displayed,count=n-${total};
          return {t:PAGE.performance.now(),n,at:count?GAME.samples(${last}).slice(-count).map(x=>x.at):[]}
        })()`);
        if (at.length !== n - total) throw Error('Incomplete display history at ' + place);
        for (const stamp of at) { gap = Math.max(gap, stamp - last); last = stamp; }
        total = n;
        return t;
      }
      for (const end = Date.now() + seconds * 1000; Date.now() < end; await sleep(700)) {
        const [h] = await Promise.all([health(), presentations()]);
        if (h?.streams[0]) seen.push(h);
      }
      const after = await used(), sums = (await counted).filter(Boolean); // now and then one VM does not count: the average of the others stands for it
      const cycles = 2 * sums.length > banks.length ? sums.reduce((a, b) => a + b, 0) / sums.length * banks.length / seconds : null; // of all VMs in a second
      const end = await presentations(), n = total - from.n, s = (end - from.t) / 1000;
      gap = Math.max(gap, end - last);
      const elastic = seen.map(h => h.streams[0].elastic), ways = seen.at(-1)?.nodes.map(m => m.path?.ms) ?? [];
      found[place] = {pos: from.pos, pictures_per_second: round(n / s, 2), gap_s: round(gap / 1000, 1), cpu_s_per_picture: n ? round(after.reduce((x, a, i) => x + a.own - before[i].own, 0) / n, 2) : null, gigacycles_per_picture: n && cycles ? round(cycles * s / n / 1e9, 1) : null,
        drawing_ms: middle(elastic.map(e => e?.ms)), waiting_ms: middle(elastic.map(e => e?.queue)), way_ms: Math.max(...ways.filter(Boolean)),
        ack_ms: middle(seen.map(h => h.streams[0].ack)), age_ms: middle(seen.map(h => h.streams[0].client?.age95)), under_way: middle(seen.map(h => h.streams[0].capacity)), vms: seen.at(-1)?.nodes.length,
        lost_percent: round(middle(after.map((a, i) => 100 * (a.lost - before[i].lost) / (a.all - before[i].all))), 1), changed_percent: round(changed(first, second), 1)};
      await player.screen(`${out}/${place}.jpg`);
      console.log(JSON.stringify({place, ...found[place], pos: undefined}));
    }
    if (player.errors.length) throw Error('Error in the page: ' + player.errors[0].slice(0, 300));
  } finally { chrome.close(); }
  return found;
}
