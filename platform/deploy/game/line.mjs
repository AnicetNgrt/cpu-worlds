// line.mjs ADDRESS HOST FIRST LAST   passes every connection to the ports FIRST to LAST of ADDRESS on to the same port of HOST, unread
import net from 'node:net';
const [address, host, first, last] = process.argv.slice(2);
for (let port = +first; port <= +last; port++) net.createServer(a => {
  const b = net.connect(port, host);
  for (const [x, y] of [[a, b], [b, a]]) { x.setNoDelay(true); x.setKeepAlive(true, 8000); x.on('error', () => x.destroy()); x.on('close', () => y.destroy()); x.pipe(y); }
}).listen(port, address);
