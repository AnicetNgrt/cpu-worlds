// One deployment, on the builder VM. `builder.mjs` runs it from the commit that is going live, under a time limit.
//   deploy COMMIT STARTED     build what changed, play it in Chrome, then give it to the players. Goes back by itself if the link is wrong
//   back STARTED              the page before this one
// Until the switch nothing that players use is touched, so failing or being stopped at any point is harmless.
import {readFileSync, writeFileSync, appendFileSync, rmSync, existsSync} from 'node:fs';
import {HOME, run} from './remote.mjs';
import * as page from './page.mjs';

const SOURCE = HOME + '/source';
const [what, ...args] = process.argv.slice(2), started = Number(args.pop()), commit = args[0];
const history = () => { try { return JSON.parse(readFileSync(HOME + '/live.json', 'utf8')); } catch { return []; } }; // newest first: {commit, page, sum}
const steps = {}, record = {commit, start: new Date(started).toISOString()}, tools = [];
let switching = false, begun = Date.now();

const step = name => { const now = Date.now(); steps[name] = +((now - begun) / 1000).toFixed(1); begun = now; console.log(((now - started) / 1000).toFixed(1).padStart(6), name); };
function end(result, reason) {
  if (record.result) return;
  Object.assign(record, {seconds: +((Date.now() - started) / 1000).toFixed(1), result, reason, steps});
  appendFileSync(HOME + '/deployments.jsonl', JSON.stringify(record) + '\n');
  console.log(result, reason ?? '');
  for (const t of tools) try { t.kill?.('SIGKILL'); t.close?.(); } catch {}
  setTimeout(() => process.exit(result === 'live' || result === 'back' ? 0 : 1), 400);
}
const visible = () => Object.assign(record, {live: new Date().toISOString(), visible_seconds: +((Date.now() - started) / 1000).toFixed(1)});
// A newer landing stops this one, but never in the middle of a switch
process.on('SIGTERM', () => { if (!switching) end('stopped', 'A newer landing, or the time limit'); });

try {
  if (what === 'deploy') {
    if (!existsSync(SOURCE + '/game')) throw Error('No game/ in this commit');
    record.landed = await run(5, 'git', '-C', SOURCE, 'show', '-s', '--format=%cI', commit);
    const now = page.make(SOURCE + '/game');
    rmSync(HOME + '/building', {force: true});
    record.page = now.release;
    step('build');
    if (await page.live() === now.release) { visible(); end('live', 'The same page as before, so nothing was switched'); }
    else {
      const sum = await page.check(now, tools);
      step('played in Chrome');
      await page.send(now);
      switching = true;
      record.before = await page.change(now.release, sum);
      visible();
      step('visible');
      writeFileSync(HOME + '/live.json', JSON.stringify([{commit, page: now.release, sum}, ...history().filter(r => r.page !== now.release)].slice(0, 8)));
      end('live');
    }
  } else if (what === 'back') {
    const [now, before, ...older] = history();
    if (!before) throw Error('There is no page before this one');
    switching = true;
    Object.assign(record, {commit: before.commit, page: before.page, before: now.page});
    await page.change(before.page, before.sum);
    visible();
    writeFileSync(HOME + '/live.json', JSON.stringify([before, ...older]));
    end('back', `By hand, from ${now.page}`);
  } else throw Error('deploy or back');
} catch (e) { end('failed', e.message); }
