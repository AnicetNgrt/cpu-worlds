// The page server, on the VM behind the link: page.mjs FOLDER PORT ADDRESS PORT [ADDRESS PORT for flights]
// FOLDER/current points to the release of the page to serve, made by the builder. A changed pointer counts within 0.1 s,
// and no connection is cut. All it does not know, such as /health or the list of places, it asks the game at ADDRESS PORT.
import http from 'node:http';
import net from 'node:net';
import {readFileSync, realpathSync} from 'node:fs';

const [folder, port, host, game, router = host, entrance = game] = process.argv.slice(2);
const agent = new http.Agent({keepAlive: true, maxSockets: 32, timeout: 30000});
let at = '', page;

async function look() {
  try {
    const now = realpathSync(folder + '/current');
    if (now === at) return;
    at = now; // tried once: a release that does not load leaves the one before in place
    const {pages} = await import(now + '/server/page.mjs');
    page = pages({folder: now + '/page', ...JSON.parse(readFileSync(now + '/page.json', 'utf8'))});
    console.log('Now', now.split('/').at(-1));
  } catch (e) { console.error(e.message); }
}

const ask = (req, answer, failed) => http.request({agent, host, port: game, method: req.method, path: req.url, headers: req.headers}, answer).on('error', failed);

function pass(req, res) {
  const there = ask(req, r => {
    res.writeHead(r.statusCode, r.rawHeaders);
    r.pipe(res);
    r.on('error', () => res.destroy());
  }, () => res.headersSent ? res.destroy() : res.writeHead(502).end());
  res.on('close', () => there.destroy());
  req.pipe(there);
}

const server = http.createServer((req, res) => {
  if (!page) return pass(req, res);
  const url = new URL(req.url, 'http://page');
  if (url.pathname !== '/wake-stage.html') return page(req, res) || pass(req, res);
  // An open page wants to follow to a new version of the game. Only the game knows whether that version runs
  ask(req, r => {
    r.on('error', () => {}).destroy();
    r.statusCode === 200 && page(req, res, url.searchParams.get('v')) || pass(req, res);
  }, () => res.writeHead(502).end()).end();
});
// Normally the router keeps flights away from here. A link that sends one down a used connection brings it here: back to the router,
// which knows where each player flies
server.on('upgrade', (req, browser, head) => {
  const there = net.connect(entrance, router, () => {
    there.write(`${req.method} ${req.url} HTTP/1.1\r\n${req.rawHeaders.map((x, i) => i % 2 ? x + '\r\n' : x + ': ').join('')}\r\n`);
    there.write(head);
    browser.setNoDelay(true); there.setNoDelay(true);
    browser.pipe(there).pipe(browser);
  });
  for (const [a, b] of [[browser, there], [there, browser]]) { a.on('error', () => a.destroy()); a.on('close', () => b.destroy()); }
});
server.keepAliveTimeout = 5000;
await look();
setInterval(look, 100);
server.listen(+port, '127.0.0.1', () => console.log('Page server ready'));
