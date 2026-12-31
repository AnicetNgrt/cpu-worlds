// Runs for ever on the builder VM: compiles every new main on the VM that builds, so that a main that does not compile is known minutes after its landing and not when a version is cut.
// A line per main in ~/cpuw/main-builds.jsonl: does it build, and if not, the error and what came to the game since the last one that did.
// It takes only the time that the VM has left, and the build of a version ends it (see `build` in game.mjs): then it begins again afterwards.
import {appendFileSync, readFileSync} from 'node:fs';
import {HOME, SSH, on, run} from './remote.mjs';

const git = (...a) => run(60, 'git', '-C', HOME + '/main.git', ...a), sleep = ms => new Promise(r => setTimeout(r, ms));
const LOG = HOME + '/main-builds.jsonl', lines = () => { try { return readFileSync(LOG, 'utf8').trim().split('\n').map(l => JSON.parse(l)); } catch { return []; } };
for (let done; ; await sleep(5000)) try {
  const commit = await git('rev-parse', 'refs/heads/main'), code = await git('rev-parse', commit + ':game'), begun = Date.now();
  if (code === (done ??= lines().at(-1)?.code)) continue;
  const at = JSON.parse(readFileSync(HOME + '/machines.json', 'utf8')).build, there = 'cpuw/versions/main', out = 'cpuw/built/main';
  if (await on(at, 'pgrep -xa python3 | grep -c game/build.py; true') !== '0') continue;
  await run(120, 'bash', '-c', `set -o pipefail; git -C ${HOME}/main.git archive ${commit} | ssh ${SSH.join(' ')} user@${at} 'rm -rf ${there}; mkdir -p ${there} ${out} cpuw-build/objects; ln -sfn ~/cpuw-build/objects ${out}/objects; tar x -C ${there}'`);
  const said = await run(1800, 'ssh', ...SSH, 'user@' + at, `sudo systemd-run --quiet --wait --pipe --collect --unit cpuw-main -p User=user -p Nice=19 -p CPUWeight=1 -E HOME=/home/user -E CPUW_BUILD=/home/user/${out} bash -c 'cd; set -o pipefail; python3 ${there}/game/build.py 2>&1 | tail -c 3000 && echo ENDED 0 || echo ENDED 1' 2>/dev/null; true`);
  const end = said.match(/ENDED (\d+)$/);
  if (!end) continue; // the build of a version took the VM
  const builds = end[1] === '0', good = lines().findLast(l => l.builds)?.commit;
  appendFileSync(LOG, JSON.stringify({at: new Date().toISOString().slice(0, 19) + 'Z', commit: commit.slice(0, 8), builds, seconds: Math.round((Date.now() - begun) / 1000), code, ...(builds ? {} : {last_good: good,
    came: good && (await git('log', '--format=%h %s', `${good}..${commit}`, '--', 'game')).split('\n'), why: said.slice(0, end.index).trim().slice(-2000)})}) + '\n');
  done = code;
} catch (e) { console.error(e.message); }
