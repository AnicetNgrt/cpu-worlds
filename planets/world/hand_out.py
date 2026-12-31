"""Hands the pieces of one law to many VMs over ssh, and puts what comes back into the World on this one. A VM may die at any time: its piece goes to another.
hand_out.py <data> <planet> <level> <law> <pieces> <hosts> [--key file] [--again N]
pieces: lines of   number face x y bits [numbers that must be done before, with commas]   A single line with number - : the whole window is one piece.
hosts: one address a line. --again N: every Nth piece runs on a second VM too, and both must give the same sums.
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
        self.binary = f'law_{a.law}'; self.program = sha(BUILD / self.binary); self.lock = threading.Condition(); self.paste = threading.Lock(); self.tmp = pathlib.Path(a.data) / 'moving'; self.tmp.mkdir(exist_ok=True)
        self.ssh = ['ssh', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=8', '-o', 'ServerAliveInterval=10', '-o', 'ServerAliveCountMax=3', '-o', 'StrictHostKeyChecking=accept-new', '-o', 'LogLevel=ERROR'] + (['-i', a.key] if a.key else [])
        self.pieces, self.state, self.tries, self.sums = {}, {}, {}, {}
        for i, line in enumerate(l for l in open(a.pieces) if l.strip()):
            w = line.split(); self.pieces[w[0]] = dict(window=w[1:5], after=w[5].split(',') if len(w) > 5 else [], twice=bool(a.again) and i % a.again == 0)
        for n, p in self.pieces.items(): self.state[n] = 'waits'
        self.fields = [f for f in self.law['reads'] + self.law['may_read'] if f in self.law['reads'] or self.has(f)] + ([] if '-' in self.pieces or self.law.get('squares') else ['piece'])
        self.wide = self.law['goes_on'] and next((l for l in range(a.level - 1, -1, -1) if all((self.home.parent / str(l) / f'{f}.f32').exists() for f in self.law['goes_on'])), None)

    def has(self, field): return any((self.home.parent / str(l) / f'{field}.f32').exists() for l in range(self.a.level + 1))

    def own(self, n): return [] if n == '-' else ['middle'] if self.law.get('squares') else [n]  # how the programs know which cells belong to the piece
    def run(self, *command, **more): return subprocess.run([str(c) for c in command], check=True, capture_output=True, text=True, timeout=PATIENCE, **more).stdout

    def work(self, host, n):
        """One piece on one host, up to its result on this machine. Gives the sums and the numbers of the run."""
        a, p = self.a, self.pieces[n]; name = f'{a.planet}-{a.level}-{a.law}-{n}'; there = f'moving/{name}'; here = self.tmp / f'{name}.{host[-6:].replace(":", "_")}'
        try:
            files = [f'{here}.in']; self.run(BUILD / 'window', 'cut', a.data, a.planet, a.level, *p['window'], files[0], *([f'{n}:{",".join(p["after"])}'] if p['after'] else []), *self.fields)
            if self.wide not in (None, []): face, x, y, bits = map(int, p['window']); up = a.level - self.wide; files.append(f'{here}.wide'); self.run(BUILD / 'window', 'cut', a.data, a.planet, self.wide, face, x >> up, y >> up, bits - up, files[1], *self.law['goes_on'])
            key = hashlib.sha256(''.join([self.program] + [sha(f) for f in files]).encode()).hexdigest()
            mark = self.done / f'{a.law}-{n}.json'
            if mark.exists() and (old := json.loads(mark.read_text()))['key'] == key: return None, old
            to = f'user@[{host}]' if ':' in host else f'user@{host}'; rsh = shlex.join(self.ssh)
            self.run(*self.ssh, to.replace('[', '').replace(']', ''), f'rm -rf {there}; mkdir -p {there} world-build')
            self.run('rsync', '-t', '-e', rsh, BUILD / self.binary, BUILD / 'window', f'{to}:world-build/'); begun = time.time()
            self.run('rsync', '--compress', '--compress-choice=zstd', '--compress-level=1', '-e', rsh, *files, f'{to}:{there}/')
            window = ' '.join(p['window']); number = ' '.join(['', *self.own(n)])
            said = self.run(*self.ssh, to.replace('[', '').replace(']', ''), f'set -e; cd {there}; B=~/world-build; for f in *.in *.wide; do if [ -e $f ]; then $B/window paste data $f; rm $f; fi; done; $B/{self.binary} data {a.planet} {a.level} {window}{number}; $B/window cut data {a.planet} {a.level} {window} out {" ".join(self.law["writes"])}; echo file $(sha256sum < out)')
            self.run('rsync', '--compress', '--compress-choice=zstd', '--compress-level=1', '-e', rsh, f'{to}:{there}/out', f'{here}.out'); self.run(*self.ssh, to.replace('[', '').replace(']', ''), f'rm -rf {there}')
            words = [l.split() for l in said.splitlines()]; sums = {w[1]: w[2] for w in words if w[0] == 'sum'}
            if [w[1] for w in words if w[0] == 'file'] != [sha(f'{here}.out')]: raise RuntimeError('the result was damaged on the way')
            return here, dict(key=key, sums=sums, said=said.splitlines()[-2], seconds=round(time.time() - begun))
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
        while (n := self.take()) is not None:
            try:
                here, result = self.work(host, n); again = self.pieces[n]['twice'] and here is not None
                with self.lock:
                    first = self.sums.setdefault(n, (host, result))
                    if again and first[0] == host: self.state[n] = 'waits' if len(self.hosts) > 1 else 'done'  # now on another VM
                    if again and first[0] != host and first[1]['sums'] != result['sums']: self.state[n] = 'lost'; print(f'piece {n}: two VMs give different bytes', flush=True); self.lock.notify_all(); return
                if here is not None:
                    if first[1] is result:
                        with self.paste: self.run(BUILD / 'window', 'paste', self.a.data, f'{here}.out', *self.own(n))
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
        self.hosts = [h.strip() for h in open(self.a.hosts) if h.strip()]; begun = time.time(); threads = [threading.Thread(target=self.worker, args=(h,)) for h in self.hosts]
        for t in threads: t.start()
        for t in threads: t.join()
        done = sum(s == 'done' for s in self.state.values()); print(f'{done} of {len(self.state)} pieces done on {len(self.hosts)} VMs in {time.time() - begun:.0f} s'); return done == len(self.state)

if __name__ == '__main__':
    q = argparse.ArgumentParser(); [q.add_argument(x, type=int if x == 'level' else str) for x in ('data', 'planet', 'level', 'law', 'pieces', 'hosts')]; q.add_argument('--key'); q.add_argument('--again', type=int, default=0)
    sys.exit(0 if Queue(q.parse_args()).go() else 1)
