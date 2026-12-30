// The page part of a deployment. It reaches the players without the gateway or any flight noticing: the page server on the
// VM behind the link only reads another folder.
import {spawn} from 'node:child_process';
import {createHash} from 'node:crypto';
import {readFileSync, writeFileSync, mkdirSync, rmSync, readdirSync, cpSync, symlinkSync} from 'node:fs';
import {browser} from './browser.mjs';
import {HOME, SSH, run, on} from './remote.mjs';

const LINK = '10.88.0.4', FOLDER = 'cpuw/page', KEEP = 8;

/** The release of the page in this source: its name is a hash of what it holds, so the same page is the same release. */
export function make(game) {
  const out = HOME + '/out/page';
  rmSync(out, {recursive: true, force: true});
  cpSync(game + '/page', out + '/page', {recursive: true});
  mkdirSync(out + '/server');
  for (const f of ['page.mjs', 'shell.mjs']) cpSync(`${game}/server/${f}`, `${out}/server/${f}`);
  const read = f => JSON.parse(readFileSync(`${game}/${f}`, 'utf8'));
  writeFileSync(out + '/page.json', JSON.stringify({sites: read('config.json').cities.length > 0, grouped: read('settings/gateway.json').PERI_MENU_KIND === '1'}));
  const sum = createHash('sha256');
  for (const f of readdirSync(out, {recursive: true, withFileTypes: true}).filter(f => f.isFile()).map(f => `${f.parentPath}/${f.name}`).sort()) sum.update(f.slice(out.length) + '\0').update(readFileSync(f));
  return {out, release: sum.digest('hex').slice(0, 10)};
}
export const live = () => on(LINK, `basename $(readlink ${FOLDER}/current)`);

/** Plays it in Chrome, with the real game behind it. The players still have the page before. */
export async function check({out, release}, tools) {
  const folder = HOME + '/out/test-page', url = 'http://127.0.0.1:9001/';
  rmSync(folder, {recursive: true, force: true});
  mkdirSync(folder);
  symlinkSync(out, folder + '/current');
  tools.push(spawn('node', [import.meta.dirname + '/../page/page.mjs', folder, '9001', LINK, '8088'], {stdio: 'ignore'}));
  const chrome = await browser();
  tools.push(chrome);
  const player = await chrome.player(url);
  await player.pictures(4, 30);
  mkdirSync(HOME + '/pictures', {recursive: true});
  await player.screen(`${HOME}/pictures/page-${release}.jpg`);
  const s = await player.stats();
  await player.close();
  if (player.errors.length) throw Error('Error in the page: ' + player.errors[0].slice(0, 300));
  if (!s.connected || s.metadataErrors) throw Error('The page lost the game');
  const body = async () => createHash('sha256').update(Buffer.from(await (await fetch(url + 'index.html')).arrayBuffer())).digest('hex');
  return body();
}
export async function send({out, release}) {
  await run(60, 'rsync', '-a', '--delete', '-e', 'ssh ' + SSH.join(' '), '--rsync-path', `mkdir -p ${FOLDER} && rsync`, out + '/', `user@${LINK}:${FOLDER}/${release}/`);
}
/** Players get it with the next page they load. `sum`: what the link must then answer. */
export async function change(release, sum) {
  const before = await live();
  await on(LINK, `cd ${FOLDER} && touch ${release} && ln -sfn ${release} next && mv -T next current && ls -dt [0-9a-f]*/ | tail -n +${KEEP + 1} | xargs -r rm -rf`);
  try {
    if (await on(LINK, `sleep .3; for i in 1 2 3; do curl -sf -m 5 http://127.0.0.1:8080/index.html | sha256sum | cut -d' ' -f1; done | sort -u`) !== sum && sum) throw Error('The link does not answer with the new page');
  } catch (e) {
    await on(LINK, `cd ${FOLDER} && ln -sfn ${before} next && mv -T next current`);
    throw Error(`${e.message}. Went back to ${before}`);
  }
  return before;
}
