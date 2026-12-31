// Running things on this VM and on the others, always with a time limit.
import {execFile} from 'node:child_process';
import {createHash} from 'node:crypto';
export const HOME = '/home/user/cpuw';
export const SSH = ['-i', '/home/user/.ssh/cpuw', '-o', 'StrictHostKeyChecking=accept-new', '-o', 'ConnectTimeout=5', '-o', 'BatchMode=yes', '-o', 'LogLevel=ERROR'];
// A VM that gets many connections at the same moment refuses some, or a connection breaks (ssh then ends with 255). Everything sent here may run twice, so it is asked again
export async function knock(ask) {
  for (let n = 1; ; n++) try { return await ask(); } catch (e) { if (n === 5 || !(e.code === 255 || e.message.includes('kex_exchange_identification'))) throw e; await new Promise(r => setTimeout(r, 400 * n)); }
}
export const run = (seconds, ...a) => knock(() => new Promise((yes, no) => execFile(a[0], a.slice(1), {timeout: seconds * 1000, killSignal: 'SIGKILL', maxBuffer: 1 << 26}, (e, out, err) =>
  e ? no(Object.assign(Error(`${e.killed ? `Longer than ${seconds} s: ` : ''}${a[0]}: ${(err || out || e.message).trim().split('\n').slice(-4).join(' | ')}`), {code: e.code})) : yes(out.trim()))));
export const on = (address, ...a) => run(20, 'ssh', ...SSH, 'user@' + address, ...a);
// The test player of warm.mjs. The gateway names a player after the address that the router tells it and the browser: past the router there is no address, so this one is always the same
export const WARM = {name: 'cpuw-warm', player: createHash('sha256').update(',,cpuw-warm').digest('hex').slice(0, 6)};
