// Running things on this VM and on the others, always with a time limit.
import {execFile} from 'node:child_process';
export const HOME = '/home/user/cpuw';
export const SSH = ['-i', '/home/user/.ssh/cpuw', '-o', 'StrictHostKeyChecking=accept-new', '-o', 'ConnectTimeout=5', '-o', 'BatchMode=yes', '-o', 'LogLevel=ERROR'];
export const run = (seconds, ...a) => new Promise((yes, no) => execFile(a[0], a.slice(1), {timeout: seconds * 1000, killSignal: 'SIGKILL', maxBuffer: 1 << 26}, (e, out, err) =>
  e ? no(Error(`${e.killed ? `Longer than ${seconds} s: ` : ''}${a[0]}: ${(err || out || e.message).trim().split('\n').slice(-4).join(' | ')}`)) : yes(out.trim())));
export const on = (address, ...a) => run(20, 'ssh', ...SSH, 'user@' + address, ...a);
// What the engine prepares once per machine, like simpler models for far away. The builder does it, everyone else gets the files
export const cache = address => run(60, 'rsync', '-a', '-e', 'ssh ' + SSH.join(' '), HOME + '/cache', `user@${address}:cpuw/`);
export const copy = (from, address, to) =>
  run(60, 'rsync', '-a', '--delete', '-e', 'ssh ' + SSH.join(' '), '--rsync-path', 'mkdir -p cpuw/releases && rsync', from, `user@${address}:cpuw/${to}`);
