// Runs for ever on the builder VM. Every 3 seconds it looks at main on GitHub and at ~/cpuw/ask, and starts one
// deployment at a time as its own systemd unit, which ends after 10 minutes whatever happens. A newer one replaces it.
// ~/cpuw/ask holds `deploy COMMIT` or `back`, written by the commands on the laptop.
import {execFile} from 'node:child_process';
import {readFileSync, writeFileSync, renameSync, appendFileSync} from 'node:fs';

const HOME = '/home/user/cpuw', URL = 'https://github.com/AnicetNgrt/cpu-worlds', UNIT = 'cpuw-deployment', LIMIT = 600;
const sleep = ms => new Promise(r => setTimeout(r, ms));
const run = (seconds, ...a) => new Promise(done => execFile(a[0], a.slice(1), {timeout: seconds * 1000, killSignal: 'SIGKILL'}, (e, out) => done(e ? null : out.trim())));
const read = f => { try { return readFileSync(HOME + '/' + f, 'utf8').trim(); } catch { return ''; } };
let doing; // {commit, started}

async function finished() {
  if (!doing || /^(active|activating|deactivating)/.test(await run(10, 'systemctl', 'show', '-p', 'ActiveState', '--value', UNIT) ?? 'active')) return;
  // A deployment writes its own line, unless it could not even start or was killed
  if (!read('deployments.jsonl').split('\n').slice(-3).some(l => l.includes(new Date(doing.started).toISOString())))
    appendFileSync(HOME + '/deployments.jsonl', JSON.stringify({commit: doing.commit, start: new Date(doing.started).toISOString(), seconds: (Date.now() - doing.started) / 1000, result: 'failed',
      reason: 'Ended without a word: ' + (await run(10, 'sudo', 'journalctl', '-u', UNIT, '-n', '3', '-o', 'cat') ?? '').slice(-300)}) + '\n');
  doing = null;
}

async function start(what, commit = '') {
  console.log(what, commit);
  await run(80, 'sudo', 'systemctl', 'stop', UNIT);
  await finished();
  doing = {commit, started: Date.now()};
  const program = what === 'back' ? `exec node ${HOME}/good/builder/deploy.mjs back ${doing.started}`
    : `cd ${HOME}/source && { git cat-file -e ${commit} 2>/dev/null || timeout 60 git fetch -q origin ${commit}; } && git checkout -qf ${commit} && git clean -ffdxq && exec node platform/deploy/builder/deploy.mjs deploy ${commit} ${doing.started}`;
  await run(20, 'sudo', 'systemd-run', '--quiet', '--collect', '--unit', UNIT, '-p', 'User=user', '-p', `RuntimeMaxSec=${LIMIT}`, '-p', 'KillMode=mixed', '-p', 'TimeoutStopSec=60',
    '-E', 'HOME=/home/user', 'bash', '-c', program);
}

for (;; await sleep(3000)) try {
  await finished();
  if (read('ask')) {
    renameSync(HOME + '/ask', HOME + '/asked');
    const [what, commit] = read('asked').split(' ');
    if (what === 'back' || /^[0-9a-f]{40}$/.test(commit)) await start(what, commit);
    continue;
  }
  const main = (await run(10, 'git', 'ls-remote', URL, 'refs/heads/main'))?.slice(0, 40);
  if (/^[0-9a-f]{40}$/.test(main ?? '') && main !== read('seen')) {
    writeFileSync(HOME + '/seen', main);
    await start('deploy', main);
  }
} catch (e) { console.error(e.message); }
