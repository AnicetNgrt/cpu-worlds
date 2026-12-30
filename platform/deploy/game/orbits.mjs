// orbits.mjs URL   on the front: orbits and ring ice of the live game for our own gateway. The live game shows its present state
// at /ephemeris and /ringfield. This asks for it and hands every new one to the gateway, the way the simulators do (ports 9447, 9448).
import tls from 'node:tls';
import {readFileSync} from 'node:fs';
const key = readFileSync('keys/gateway.key'), cert = readFileSync('keys/gateway.crt'), ca = readFileSync('keys/ca.crt');
for (const [port, path, every] of [[9447, '/ephemeris', 100], [9448, '/ringfield', 200]]) {
  const open = new Set, last = [];
  tls.createServer({key, cert, ca, requestCert: true, rejectUnauthorized: true, minVersion: 'TLSv1.3'}, s => {
    s.on('error', () => s.destroy()); s.on('close', () => open.delete(s));
    for (const raw of last) s.write(raw);
    open.add(s);
  }).listen(port, '127.0.0.1');
  (async () => {
    for (;; await new Promise(r => setTimeout(r, every))) try {
      const r = await fetch(process.argv[2] + path, {signal: AbortSignal.timeout(3000)});
      if (!r.ok) continue;
      const raw = Buffer.from(await r.arrayBuffer());
      if (last.length && raw.readUInt32LE(8) <= last.at(-1).readUInt32LE(8)) continue;
      last.push(raw);
      if (last.length > 5) last.shift();
      for (const s of open) s.writableLength < 4e6 ? s.write(raw) : s.destroy();
    } catch {}
  })();
}
