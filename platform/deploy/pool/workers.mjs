// The engine's worker VMs, as the builder sees them. `pool.mjs` makes and removes them, `deploy.mjs` gives them releases.
import {readFileSync} from 'node:fs';
import {HOME, on, copy, cache} from '../builder/remote.mjs';

export const workers = () => { try { return JSON.parse(readFileSync(HOME + '/workers.json', 'utf8')).filter(w => w.ready); } catch { return []; } };

// Puts a release on a worker and starts it, beside release `keep`. Ends once the worker answers
export async function equip({address}, release, port, keep = '') {
  if (![release, keep].every(r => /^([0-9a-f]{10})?$/.test(r))) throw Error('Not a release');
  await Promise.all([copy(`${HOME}/out/${release}/engine`, address, `releases/${release}/`), cache(address)]);
  await copy(import.meta.dirname + '/../front/cpuw-work@.service', address, 'cpuw-work@.service');
  await on(address, `set -e; cd cpuw
    printf 'CPUW_PORT=%s\\nCPUW_LISTEN=%s\\nCPUW_CACHE=${HOME}/cache\\n' ${port} ${address} > releases/${release}/env
    cmp -s cpuw-work@.service /etc/systemd/system/cpuw-work@.service || { sudo cp cpuw-work@.service /etc/systemd/system/; sudo systemctl daemon-reload; }
    for u in $(systemctl list-units --plain --no-legend 'cpuw-work@*' | cut -d' ' -f1); do case $u in *@${keep || 'none'}.*|*@${release}.*) ;; *) sudo systemctl stop $u ;; esac; done
    find cache -type f -mtime +2 -delete
    ls -t releases | tail -n +7 | while read r; do rm -rf releases/$r; done
    sudo systemctl start cpuw-work@${release}
    for i in $(seq 100); do bash -c 'exec 3<>/dev/tcp/${address}/${port}' 2>/dev/null && exit 0; sleep .1; done; exit 1`);
}
