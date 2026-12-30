// Holds the port behind a link and pipes every connection, unread, to where ~/cpuw/route says.
// One place per line, best first. If one does not answer, the next is tried:
//   tcp ADDRESS PORT
//   tls ADDRESS PORT FOLDER     mutual TLS, with ca.crt, worker.crt and worker.key in FOLDER
//   page tcp ADDRESS PORT       the page server. It gets every connection that does not start with a WebSocket, so a release
//                               of the page never touches a flight. If it does not answer, the places above do
//   some N tcp ADDRESS PORT     a version on trial: N players fly there and stay there, those who fly already first. Without this
//                               line they go back, and nobody else notices
// Port 8088 always leads to the game, never to the page server: that is where the page server itself and tests come in.
// A changed file counts within 0.1 s. Connections to any other place are cut: idle ones at once, or the page would ask
// the old place for the new program, and those that carry pictures after 6 s, so pages can move over by themselves.
// A file that makes no sense is ignored.
// systemd holds the port (cpuw-router.socket), so it stays open even while this program restarts.
import net from 'node:net';
import tls from 'node:tls';
import {readFileSync, writeFileSync} from 'node:fs';
import {createHash} from 'node:crypto';

const FILE = process.argv[2] ?? '/home/user/cpuw/route';
let text = '', route = [], page = null, trial = null, changed = 0; // trial: {most, place}
const chosen = new Set, players = new Map; // who flies on trial; who -> {connections, since}
const pipes = new Map; // browser's socket -> {line: where it was sent, busy: when something last came back, spare}

function parse(line) {
  const [kind, host, port, folder] = line.split(/\s+/);
  if (!net.isIP(host) || !(+port > 0 && +port < 65536)) throw Error('Not a place: ' + line);
  if (kind === 'tcp') return {line, ready: 'connect', open: () => net.connect(+port, host)};
  if (kind !== 'tls') throw Error('Not a place: ' + line);
  const read = name => readFileSync(`${folder}/${name}`);
  const options = {host, port: +port, servername: 'gateway', ca: read('ca.crt'), cert: read('worker.crt'), key: read('worker.key'), minVersion: 'TLSv1.3'};
  return {line, ready: 'secureConnect', open: () => tls.connect(options)};
}

function look() {
  let now;
  try { now = readFileSync(FILE, 'utf8'); } catch (e) { return console.error(e.message); }
  if (now === text) return;
  text = now;
  try {
    const lines = now.split('\n').map(l => l.trim()).filter(Boolean), pages = lines.filter(l => l.startsWith('page ')), some = lines.filter(l => l.startsWith('some '));
    const next = lines.filter(l => !pages.includes(l) && !some.includes(l)).map(parse);
    if (!next.length) throw Error('Empty route');
    page = pages.length ? parse(pages[0].slice(5)) : null;
    route = next;
    const [, most, ...where] = some[0]?.split(/\s+/) ?? [];
    trial = some.length ? {most: +most || 0, place: parse(where.join(' '))} : null;
    if (!trial) chosen.clear();
    for (const p of pipes.values()) onTrial(p.who);
  } catch (e) { return console.error('Ignored:', e.message); }
  console.log('Now to', route[0].line.split(/\s+/).slice(0, 3).join(' '));
  changed = Date.now();
  for (const p of pipes.values()) p.spare = false;
}

// A player is an address and a browser, of which only a short hash is kept, in memory
const who = head => createHash('sha256').update(['cf-connecting-ip', 'x-forwarded-for', 'user-agent'].map(n => head.match(new RegExp(`\\r\\n${n}: *([^\\r]*)`, 'i'))?.[1]).join()).digest('hex').slice(0, 6);
function onTrial(who) {
  if (trial && who && chosen.size < trial.most) chosen.add(who);
  return !!trial && chosen.has(who);
}

// The first request says whether this is a flight or the page
function ask(browser) {
  let head = Buffer.alloc(0);
  const wait = setTimeout(() => browser.destroy(), 60000);
  browser.once('close', () => clearTimeout(wait));
  const more = data => {
    head = Buffer.concat([head, data]);
    const end = head.indexOf('\r\n\r\n');
    if (end < 0 && head.length < 65536) return;
    clearTimeout(wait);
    browser.off('data', more);
    browser.pause();
    browser.unshift(head);
    const text = head.toString('latin1', 0, end + 2);
    if (!/\r\nupgrade: *websocket/i.test(text)) return serve(browser, page ? [page, ...route] : route);
    const player = who(text), known = players.get(player) ?? {connections: 0, since: Date.now()};
    if (/^GET \/(ws|return|resume)[ ?]/.test(text)) known.connections++; // the page opens more connections beside its flight
    players.set(player, known);
    serve(browser, onTrial(player) ? [trial.place, ...route] : route, player);
  };
  browser.on('data', more);
}

function serve(browser, places, who, best = places[0]) {
  const [place, ...rest] = places;
  if (!place || browser.destroyed) return browser.destroy();
  const there = place.open();
  let state = 'opening';
  const failed = () => {
    if (state === 'open') browser.destroy();
    if (state !== 'opening') return;
    state = 'failed';
    clearTimeout(limit);
    there.destroy();
    serve(browser, rest, who, best);
  };
  const limit = setTimeout(failed, 3000);
  there.on('error', failed);
  there.once(place.ready, () => {
    if (state !== 'opening') return;
    clearTimeout(limit);
    if (browser.destroyed) return there.destroy();
    state = 'open';
    const pipe = {who, line: place.line, busy: Date.now(), spare: place !== best}; // spare: the best place did not answer
    pipes.set(browser, pipe);
    there.on('data', () => { pipe.busy = Date.now(); });
    for (const s of [browser, there]) { s.setNoDelay(true); s.setKeepAlive(true, 8000); }
    browser.once('close', () => { pipes.delete(browser); there.destroy(); });
    there.once('close', () => { if (!browser.writableEnded) browser.end(); });
    browser.pipe(there).pipe(browser);
  });
}

function leave() {
  const quiet = Date.now() - changed > 6000 ? 0 : 300;
  for (const [browser, p] of pipes) {
    const right = p.who && onTrial(p.who) ? trial.place.line : route[0].line;
    if (p.line !== right && p.line !== page?.line && !p.spare && Date.now() - p.busy >= quiet) browser.destroy();
  }
}

look();
setInterval(() => { look(); leave(); }, 100);
for (let fd = 3; fd < 3 + Number(process.env.LISTEN_FDS); fd++)
  net.createServer({allowHalfOpen: false}, s => { s.on('error', () => s.destroy()); s.localPort !== 8088 ? ask(s) : serve(s, route); }).listen({fd});
// Who flies where, for the commands that watch a trial
setInterval(() => {
  const now = Date.now(), fly = new Map;
  for (const p of pipes.values()) if (p.who) fly.set(p.who, {player: p.who, trial: !!trial && p.line === trial.place.line, connections: players.get(p.who).connections, minutes: +((now - players.get(p.who).since) / 60000).toFixed(1), last_data_ms: Math.min(now - p.busy, fly.get(p.who)?.last_data_ms ?? Infinity)});
  for (const [w, k] of players) if (!fly.has(w) && now - k.since > 3600000) players.delete(w);
  try { writeFileSync(FILE + '-players.json', JSON.stringify([...fly.values()])); } catch {}
}, 1000);
