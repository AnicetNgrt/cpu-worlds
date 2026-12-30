// Runs for ever on the builder VM. Every second it looks at main in ~/cpuw/main.git, where `tools/land` puts it, and at ~/cpuw/ask,
// and starts one deployment at a time as its own systemd unit, which ends after 10 minutes whatever happens.
// It may only replace one that is still building, and only once in a row, so frequent landings cannot keep each other
// from going live. Otherwise the newest waits for the running one, less than a minute.
// ~/cpuw/ask holds `deploy COMMIT` or `back`, written by the commands on the laptop.
import {execFile} from 'node:child_process';
import {readFileSync, writeFileSync, renameSync, appendFileSync} from 'node:fs';

const HOME = '/home/user/cpuw', UNIT = 'cpuw-deployment', LIMIT = 600;
const sleep = ms => new Promise(r => setTimeout(r, ms));
const run = (seconds, ...a) => new Promise(done => execFile(a[0], a.slice(1), {timeout: seconds * 1000, killSignal: 'SIGKILL'}, (e, out) => done(e ? null : out.trim())));
const read = f => { try { return readFileSync(HOME + '/' + f, 'utf8').trim(); } catch { return ''; } };
let doing; // {commit, started, replaced: it took the place of another}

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
  const replaced = !!doing;
  await run(80, 'sudo', 'systemctl', 'stop', UNIT);
  await finished();
  doing = {commit, started: Date.now(), replaced};
  writeFileSync(HOME + '/building', commit); // the deployment removes it once everything is built
  const program = what === 'back' ? `exec node ${HOME}/good/builder/deploy.mjs back ${doing.started}`
    : `cd ${HOME}/source && { git cat-file -e ${commit} 2>/dev/null || timeout 60 git fetch -q origin main; } && git checkout -qf ${commit} && git clean -ffdxq && exec node platform/deploy/builder/deploy.mjs deploy ${commit} ${doing.started}`;
  await run(20, 'sudo', 'systemd-run', '--quiet', '--collect', '--unit', UNIT, '-p', 'User=user', '-p', `RuntimeMaxSec=${LIMIT}`, '-p', 'KillMode=mixed', '-p', 'TimeoutStopSec=60',
    '-E', 'HOME=/home/user', 'bash', '-c', program);
}

// A release that crashes again and again, long after its deployment, goes back too
let looked = 0;
async function crashing() {
  if (doing || Date.now() - looked < 15000) return false;
  looked = Date.now();
  const front = read('fronts').split('\n')[0];
  const state = await run(10, 'ssh', '-i', '/home/user/.ssh/cpuw', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=3', 'user@' + front, 'node', 'cpuw/front/front.mjs', 'state');
  return JSON.parse(state ?? '{}').restarts > 2;
}

for (;; await sleep(1000)) try {
  await finished();
  if (await crashing()) { await start('back'); continue; }
  if (read('ask')) {
    renameSync(HOME + '/ask', HOME + '/asked');
    const [what, commit] = read('asked').split(' ');
    if (what === 'back' || /^[0-9a-f]{40}$/.test(commit)) await start(what, commit);
    continue;
  }
  if (doing && (doing.replaced || !read('building'))) continue;
  const main = (await run(10, 'git', '-C', HOME + '/main.git', 'rev-parse', 'refs/heads/main'));
  if (/^[0-9a-f]{40}$/.test(main ?? '') && main !== read('seen')) {
    writeFileSync(HOME + '/seen', main);
    await start('deploy', main);
  }
} catch (e) { console.error(e.message); }
