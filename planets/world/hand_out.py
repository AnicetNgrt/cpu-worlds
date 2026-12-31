"""Hands the pieces of one law to many VMs over ssh, and puts what comes back into the World on this one. A VM may die at any time: its piece goes to another.
hand_out.py <data> <planet> <level> <law> <pieces> <hosts> [--key file] [--again N] [--share N]
pieces: lines of   number face x y bits [numbers that must be done before, with commas]   A single line with number - : the whole window is one piece.
hosts: one address a line, or `here`: this machine; more may be added while it runs. --again N: every Nth piece runs on a second VM too, and both must give the same sums. --share N: N pieces at once on each VM, its cores divided among them.
What is done is written down in <data>/<planet>/<level>/done, with the sum of the program and of what it read: started again, the queue goes on where it was."""
import argparse, hashlib, json, pathlib, shlex, subprocess, sys, threading, time
from laws import PIECE_LAWS

BUILD = pathlib.Path(__file__).parents[1] / 'build'
TRIES, PATIENCE = 4, 3600  # times that a piece may fail; seconds for one piece

def sha(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        while block := f.read(1 << 22): h.update(block)
    return h.hexdigest()

class Queue:
    def __init__(self, a):
        self.a, self.law = a, PIECE_LAWS[a.law]; self.home = pathlib.Path(a.data) / a.planet / str(a.level); self.done = self.home / 'done'; self.done.mkdir(parents=True, exist_ok=True)
        self.steps = self.law.get('steps', [a.law]); self.binaries = [*dict.fromkeys(f'law_{s}' for s in self.steps)] + ['window'] + ['tiles'] * ('steps' in self.law); self.program = ''.join(sha(BUILD / b) for b in self.binaries if b != 'window'); self.files = [self.home.parent / f for f in self.law.get('files', [])]; self.program += ''.join(map(sha, self.files)); self.lock = threading.Condition(); self.paste = threading.Lock(); self.cuts = threading.Semaphore(6)  # a piece being cut fills a GB of memory
        self.tmp = pathlib.Path(a.data) / 'moving'; self.tmp.mkdir(exist_ok=True)
        self.ssh = ['ssh', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=8', '-o', 'ServerAliveInterval=10', '-o', 'ServerAliveCountMax=3', '-o', 'StrictHostKeyChecking=accept-new', '-o', 'LogLevel=ERROR'] + (['-i', a.key] if a.key else [])
        self.pieces, self.state, self.tries, self.sums = {}, {}, {}, {}
        for i, line in enumerate(l for l in open(a.pieces) if l.strip()):
            w = line.split(); self.pieces[w[0]] = dict(window=w[1:5], after=w[5].split(',') if len(w) > 5 else [], twice=bool(a.again) and i % a.again == 0)
        for n in self.pieces: self.state[n] = 'waits'; self.pieces[n]['next'] = [m for m, q in self.pieces.items() if n in q['after']]
        self.cut = self.law.get('cut', False)  # its pieces come from cut.cpp and know their neighbours
        self.fields = [f for f in self.law['reads'] + self.law['may_read'] if f in self.law['reads'] or self.has(f)]
        there = lambda f, l: (self.home.parent / str(l) / f'{f.split("=")[-1]}.f32').exists()
        self.wide = self.law['goes_on'] and next((l for l in range(a.level - (not self.law.get('squares')), -1, -1) if all(there(f, l) for f in self.sources(self.law['goes_on'], l))), None)
        self.on = [] if self.wide in (None, []) else self.sources(self.law['goes_on'], self.wide) + [f for f in self.law.get('beside', []) if there(f, self.wide)]
        if 'steps' in self.law: self.tiles = self.home / 'tiles-of-pieces'; self.tiles.mkdir(exist_ok=True)

    def has(self, field): return any((self.home.parent / str(l) / f'{field}.f32').exists() for l in range(self.a.level + 1))

    def sources(self, fields, level):
        """Where a field that the law also writes is read from, <field>=<file>: a law in squares takes what it was before it, the rivers what they made of it on the coarser level."""
        if self.a.law == 'rivers' and level < self.a.level: return [f'{f}={f}@rivers' for f in fields]
        return [f'{f}={f}@before' if self.law.get('squares') and (self.home.parent / str(level) / f'{f}@before.f32').exists() else f for f in fields]
    def own(self, n): return [] if n == '-' or self.law.get('alone') else ['middle'] if self.law.get('squares') else [n]  # how the programs know which cells belong to the piece
    def run(self, *command, **more): return subprocess.run([str(c) for c in command], check=True, capture_output=True, text=True, timeout=PATIENCE, **more).stdout

    def at(self, host, command):
        """Runs a command in the home folder of a machine; `here` is this one."""
        return self.run('bash', '-c', 'cd; ' + command) if host == 'here' else self.run(*self.ssh, f'user@{host}', command)
    def carry(self, host, *files): self.run('rsync', '-t', *([] if host == 'here' else ['--compress', '--compress-choice=zstd', '--compress-level=1', '-e', shlex.join(self.ssh)]), *files)
    def send(self, host, files, folder): self.carry(host, *files, f'{pathlib.Path.home()}/{folder}/' if host == 'here' else f'user@{self.name(host)}:{folder}/')
    def fetch(self, host, file, to): self.carry(host, f'{pathlib.Path.home()}/{file}' if host == 'here' else f'user@{self.name(host)}:{file}', to)
    def name(self, host): return f'[{host}]' if ':' in host else host
    def work(self, host, n):
        """One piece on one host, up to its result on this machine. Gives the sums and the numbers of the run."""
        a, p = self.a, self.pieces[n]; name = f'{a.planet}-{a.level}-{a.law}-{n}'; there = f'moving/{name}'; here = self.tmp / f'{name}.{host[-6:].replace(":", "_")}'
        try:
            files = [f'{here}.in']
            with self.cuts:
                self.run(BUILD / 'window', 'cut', a.data, a.planet, a.level, *p['window'], files[0], *([f'{n}:{",".join(p["after"])}:{",".join(p["next"])}'] if self.cut else []), *self.sources(self.fields, a.level))
                if self.wide not in (None, []): face, x, y, bits = map(int, p['window']); up = a.level - self.wide; files.append(f'{here}.wide'); self.run(BUILD / 'window', 'cut', a.data, a.planet, self.wide, face, x >> up, y >> up, bits - up, files[1], *self.on)
            key = hashlib.sha256(''.join([self.program] + [sha(f) for f in files]).encode()).hexdigest()
            mark = self.done / f'{a.law}-{n}.json'
            if mark.exists() and (old := json.loads(mark.read_text()))['key'] == key: return None, old
            self.at(host, f'rm -rf {there}; mkdir -p {there} world-build'); self.send(host, [BUILD / b for b in self.binaries], 'world-build'); begun = time.time(); self.send(host, files, there); [pathlib.Path(f).unlink() for f in files]  # up to 2 GB
            window = ' '.join(p['window']); number = ' '.join(['', *self.own(n)]); chain = 'steps' in self.law; mine = 'rim:' + n if chain else f'mine:{self.own(n)[0]}' if self.own(n) else ''; brought = ['out'] + ['tiles.tar'] * chain
            # In a chain only the rivers and the last law know their own land; the others work on the whole window, so that the next one finds what lies beside its land
            run = '; '.join(f'echo law {s}; $B/law_{s} data {a.planet} {a.level} {window}{number if not chain or s in ("rivers", self.steps[-1]) else ""}' for s in self.steps)
            if self.files: run = f'mkdir -p data/{a.planet}; cp -rs ~/world-files/{a.planet}/. data/{a.planet}/; {run}'
            if chain: run = f'{run}; $B/tiles piece data {a.planet} {a.level} {window} {n} tiles/{n}; zstd -q --rm tiles/{n}/*; tar cf tiles.tar -C tiles {n}'
            said = self.at(host, f'set -e; cd {there}; B=~/world-build; export OMP_NUM_THREADS=$(($(nproc) / {a.share})); for f in *.in *.wide; do if [ -e $f ]; then $B/window paste data $f; rm $f; fi; done; {run}; $B/window cut data {a.planet} {a.level} {window} out {mine} {" ".join(self.law["writes"])}; for f in {" ".join(brought)}; do echo file $(sha256sum < $f); done')
            for f in brought: self.fetch(host, f'{there}/{f}', f'{here}.{f}')
            self.at(host, f'rm -rf {there}'); words = [l.split() for l in said.splitlines() if l.strip()]; sums, times, law = {}, {}, a.law
            for w in words:
                if w[0] == 'law': law = w[1]
                if w[0] == 'sum': sums[f'{law}/{w[1]}'] = w[2]
                if len(w) > 5 and w[1] == 's,' and w[3] == 'CPU': times[law] = [times.get(law, [0])[0] + int(w[0]), float(w[5])]
            if [w[1] for w in words if w[0] == 'file'] != [sha(f'{here}.{f}') for f in brought]: raise RuntimeError('the result was damaged on the way')
            if chain: pathlib.Path(f'{here}.tiles.tar').replace(self.tiles / f'{n}.tar')
            said = ', '.join(f'{l} {t} s' for l, (t, _) in times.items()) + f'; at most {max(g for _, g in times.values())} GB'
            return here, dict(key=key, sums=sums, said=said, seconds=round(time.time() - begun))
        finally: [pathlib.Path(f'{here}.{end}').unlink(missing_ok=True) for end in ('in', 'wide')]

    def take(self):
        with self.lock:
            while True:
                if all(s == 'done' for s in self.state.values()) or 'lost' in self.state.values(): return None
                for n, p in self.pieces.items():
                    if self.state[n] == 'waits' and all(self.state[b] == 'done' for b in p['after']): self.state[n] = 'runs'; return n
                self.lock.wait(5)

    def worker(self, host):
        bad = 0
        if self.files:
            with self.greet[host]: self.at(host, f'mkdir -p {" ".join(sorted({f"world-files/{self.a.planet}/{f.parent.relative_to(self.home.parent)}" for f in self.files}))}'); [self.send(host, [f], f'world-files/{self.a.planet}/{f.parent.relative_to(self.home.parent)}') for f in self.files]  # only the first thread of a host really sends
        while (n := self.take()) is not None:
            try:
                here, result = self.work(host, n); again = self.pieces[n]['twice'] and here is not None
                with self.lock:
                    first = self.sums.setdefault(n, (host, result))
                    if again and first[0] == host: self.state[n] = 'waits' if len(self.hosts) > 1 else 'done'  # now on another VM
                    if again and first[0] != host and first[1]['sums'] != result['sums']: self.state[n] = 'lost'; print(f'piece {n}: two VMs give different bytes', flush=True); self.lock.notify_all(); return
                if here is not None:
                    if first[1] is result:
                        with self.paste: self.run(BUILD / 'window', 'paste', self.a.data, f'{here}.out', *([f'{n}:{",".join(self.pieces[n]["after"])}'] if self.cut else self.own(n)))
                    pathlib.Path(f'{here}.out').unlink(missing_ok=True)
                if not again or first[0] != host or len(self.hosts) == 1:
                    (self.done / f'{self.a.law}-{n}.json').write_text(json.dumps(result))
                    with self.lock: self.state[n] = 'done'; left = sum(s != 'done' for s in self.state.values()); self.lock.notify_all()
                    print(f'piece {n}: {"done before" if here is None else result["said"]}{", twice, same sums" if again and first[0] != host else ""}; {left} left', flush=True)
                else:
                    with self.lock: self.lock.notify_all()
                    while True:  # leave it to another VM
                        with self.lock:
                            if self.state[n] != 'waits': break
                            self.lock.wait(2)
                bad = 0
            except Exception as e:
                bad += 1; why = (getattr(e, 'stderr', '') or str(e)).strip().splitlines()[-1:]
                with self.lock:
                    self.tries[n] = self.tries.get(n, 0) + 1; self.state[n] = 'waits' if self.tries[n] < TRIES else 'lost'; self.lock.notify_all()
                print(f'piece {n}: failed on VM {self.hosts.index(host) + 1}, {" ".join(why)[:200]}', flush=True)
                if bad >= 2:
                    print(f'VM {self.hosts.index(host) + 1} is left out', flush=True); return
                time.sleep(3)

    def go(self):
        self.hosts, self.greet, threads, begun = [], {}, [], time.time()
        while not threads or any(t.is_alive() for t in threads):  # a host that is added to the file while the queue runs joins in
            for h in dict.fromkeys(l.strip() for l in open(self.a.hosts) if l.strip()):
                if h not in self.hosts: self.hosts.append(h); self.greet[h] = threading.Lock(); new = [threading.Thread(target=self.worker, args=(h,)) for _ in range(self.a.share)]; [t.start() for t in new]; threads += new
            time.sleep(1)
        done = sum(s == 'done' for s in self.state.values()); print(f'{done} of {len(self.state)} pieces done on {len(self.hosts)} VMs in {time.time() - begun:.0f} s'); return done == len(self.state)

if __name__ == '__main__':
    q = argparse.ArgumentParser(); [q.add_argument(x, type=int if x == 'level' else str) for x in ('data', 'planet', 'level', 'law', 'pieces', 'hosts')]; q.add_argument('--key'); q.add_argument('--again', type=int, default=0); q.add_argument('--share', type=int, default=1)
    sys.exit(0 if Queue(q.parse_args()).go() else 1)
