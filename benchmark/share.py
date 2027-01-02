#!/usr/bin/env python3
"""share.py   compiles for a build.py that links on another VM, until that is over.

The objects that are missing stand in a list at BENCH_MEET, user@[ADDRESS]:FOLDER on a VM that all build VMs reach. Each VM, the one
that links included, takes one next, compiles it and puts it there: the fastest VM the longest, slower ones the shortest. Without BENCH_MEET the folder is on this VM.

share.py for USER@ADDRESS   the same for a VM that reaches nobody, from the VM that links: it gives it the source, one object after the other, and takes what it made.
BENCH_HELPERS names them. Such a VM needs a user with Rattle's toolchain and the public half of a key, no more.
share.py serve              what runs there meanwhile"""
import contextlib, hashlib, io, json, os, re, shutil, signal, socket, subprocess, sys, tarfile, tempfile, threading, time

TOP = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, f'{TOP}/game')
import build as game

HOST, _, FOLDER = (os.environ.get('BENCH_MEET') or f':{game.OUT}/meet').rpartition(':')
ROOM = 10 * game.JOBS  # what one VM compiles at once. game/build.py has measured the memory: a part of the scene needs 3.2 GB, all others 2
GROWS = 10e9  # bytes of memory that stay free for a language that is being built on the same VM
COSTS = {True: 16, False: 10}  # of this, for a part of the scene or not
TOOK = f'{game.OUT}/took.json'  # how long each object took last time, as a multiple of measure()
PACKED = 'said', 'out.o', 'out.rto'  # what comes of one object
MANY = 5  # VMs among which the fastest is probably found
GONE = 9  # what a command in a folder that is no more ends with


def ssh(host):
    return ['ssh', '-i', os.path.expanduser('~/.ssh/bench'), '-o', 'StrictHostKeyChecking=accept-new', '-o', 'ConnectTimeout=5', '-o', 'ServerAliveInterval=5', '-o', 'BatchMode=yes', host.replace('[', '').replace(']', '')]


def there(folder, script, data=b'', tries=20):
    """Runs this in a folder where the VMs meet. Gives what it says, or None when that is no more."""
    script = f'cd {folder} 2>/dev/null || exit {GONE}; {script}'
    for left in reversed(range(tries)):
        r = subprocess.run([*ssh(HOST), script] if HOST else ['sh', '-c', script], input=data, capture_output=True)
        if r.returncode in (0, GONE):
            return None if r.returncode else r.stdout
        if not left:
            raise RuntimeError(f'The VMs do not meet any more: {r.stderr.decode()[-500:]}')
        time.sleep(2)


def same():
    """The name of this source with these compilers. Only VMs that have both alike help each other, so an object has the same bytes wherever it is made."""
    h = hashlib.sha256(subprocess.run(['dpkg-query', '-W', 'g++*', 'gcc*', 'cpp*', 'clang*', 'llvm*', 'binutils*', 'lib*-dev'], capture_output=True).stdout)
    for path in [f'{TOP}/benchmark/player.cpp', f'{game.RATTLE}/stage2/rattle', *(f'{game.GAME}/{f}' for f in sorted(game.tree('.').values()) if '__pycache__' not in f)]:
        with open(path, 'rb') as f:
            h.update(hashlib.sha256(f.read()).digest())
    return h.hexdigest()[:24]


def steps():
    """All objects that the program is linked from."""
    return {**{n: v for n, v in game.steps().items() if n in ('scene', 'core', 'cable', 'traffic', *order())}, 'player': game.player()}


def order():
    t = game.load('places/places.json')
    return [p['name'] for p in t['places']] + ['places-' + c['source'][:-4] for c in t['controls']]


def source():
    return subprocess.run(['tar', 'c', '--exclude=__pycache__', '-C', TOP, 'game', 'benchmark'], check=True, capture_output=True).stdout


class Shared:
    """While this is open, game/build.py gets each object that it lacks from the VM that made it."""
    def __enter__(self):
        self.at, self.lock, self.new, self.waits, self.wrong, self.over = f'{FOLDER}/{same()}', threading.Lock(), [], {}, None, False
        self.work = tempfile.mkdtemp(dir=f'{game.OUT}/work')
        self.took = json.load(open(TOOK)) if os.path.exists(TOOK) else {}
        self.one, game.make_object = game.make_object, self.make_object
        game.ROOM, game.SCENE_JOBS = threading.BoundedSemaphore(1000), 1000  # here they only wait
        there('~' if HOST else '/', f'rm -rf {FOLDER} && mkdir -p {self.at}.new/todo {self.at}.new/taken {self.at}.new/made {self.at}.new/done {self.at}.new/vms && mv {self.at}.new {self.at}')
        threading.Thread(target=self.give).start()
        self.thread = threading.Thread(target=self.meet)
        self.thread.start()
        self.own, *self.away = [subprocess.Popen([sys.executable, os.path.abspath(__file__), *args], stdout=sys.stderr) for args in (['own'], *(['for', h] for h in os.environ.get('BENCH_HELPERS', '').split()))]
        return self

    def give(self):
        """The source for the VMs that help."""
        there(FOLDER, 'cat > source.new && mv source.new source.tar', source())

    def __exit__(self, *_):
        self.over = True
        self.thread.join()
        there('~' if HOST else '/', f'rm -rf {FOLDER}')  # the others see that and end
        for p in self.away:  # one may still be getting the source
            with contextlib.suppress(ProcessLookupError):
                os.killpg(p.pid, signal.SIGKILL)
        for p in (self.own, *self.away):
            p.wait()
        shutil.rmtree(self.work)
        with open(f'{TOOK}.new', 'w') as f:
            json.dump(self.took, f)
        os.replace(f'{TOOK}.new', TOOK)

    def make_object(self, name, command, files, make, inputs=()):
        if name == 'scene':  # joins its parts, which are all here
            return self.one(name, command, files, make, inputs)
        return self.one(name, command, {}, lambda d: self.wait(name, command[0] if name.startswith('scene-') else None, d), inputs)

    def wait(self, name, part, d):
        come = threading.Event()
        with self.lock:
            if self.wrong:
                raise RuntimeError(self.wrong)
            self.waits[name] = come
            self.new.append(f"{99999 - int(self.took.get(name, 9999)):05d}-{name} {json.dumps([name, part])}\n")  # the longest stands first
        come.wait()
        if self.wrong:
            raise RuntimeError(self.wrong)
        for f in os.listdir(f'{self.work}/{name}'):
            shutil.move(f'{self.work}/{name}/{f}', f'{d}/{f}')

    def meet(self):
        """Puts what is missing on the list, and brings what is ready."""
        try:
            while not self.over and not self.wrong:
                with self.lock:
                    new, self.new = self.new, []
                ready = there(self.at, 'while read -r n l; do printf "%s\\n" "$l" > made/$n && mv made/$n todo/$n; done; ls done', ''.join(new).encode())
                if ready is None:
                    raise RuntimeError('Another build took the place where the VMs meet')
                for name in [n for n in ready.decode().split() if n in self.waits]:
                    with tarfile.open(fileobj=io.BytesIO(there(self.at, f'cat done/{name}'))) as t:
                        t.extractall(f'{self.work}/{name}', [m for m in t if m.isfile() and m.name in PACKED])
                    with open(f'{self.work}/{name}/said') as f:
                        said = json.load(f)
                    os.remove(f'{self.work}/{name}/said')
                    if said['wrong']:
                        raise RuntimeError(said['wrong'])
                    self.took[name] = said['took'] / said['pace']
                    print(f"{name}  {said['took']:.0f} s on {said['vm']}", file=sys.stderr, flush=True)
                    self.waits.pop(name).set()
                time.sleep(1)
        except Exception as e:
            self.wrong = str(e)
        with self.lock:
            for come in self.waits.values():
                come.set()


def compiled(name, part, work, pace):
    """One object, as game/build.py makes it, packed with what there is to say about it."""
    began, wrong = time.time(), None
    with tempfile.TemporaryDirectory(dir=work) as d:
        try:
            files, _, make = (game.tree('scene'), None, lambda d: game.run(part, d)) if part else steps()[name]
            for k, v in files.items():
                os.makedirs(os.path.dirname(f'{d}/{k}'), exist_ok=True)
                shutil.copyfile(f'{game.GAME}/{v}', f'{d}/{k}')
            make(d)
        except Exception as e:
            wrong = str(e) or repr(e)
        with open(f'{d}/said', 'w') as f:
            json.dump({'took': time.time() - began, 'pace': pace, 'vm': socket.gethostname(), 'wrong': wrong}, f)
        return subprocess.run(['tar', 'c', '-C', d, 'said', *([] if wrong else [n for n in PACKED[1:] if os.path.exists(f'{d}/{n}')])], check=True, capture_output=True).stdout


def measure():
    """The seconds that this VM needs for a fixed bit of work on all of its processors. On 2 January one build VM was twice as fast as the others, whose hosts are busy."""
    began = time.time()
    all_ = [subprocess.Popen([sys.executable, '-c', 'x = 0\nfor i in range(6000000): x += i * i % 7']) for _ in range(os.cpu_count())]
    for p in all_:
        p.wait()
    return time.time() - began


def room():
    """All of the VM, or what memory allows beside a language that is being built here. None while a lack of memory already holds its programs up."""
    if os.environ.get('BENCH_BESIDE') != '1':
        return ROOM
    with open('/proc/meminfo') as f:
        free = 1024 * int(re.search(r'MemAvailable: +(\d+)', f.read())[1])
    with open('/proc/pressure/memory') as f:
        held = float(re.search(r'some avg10=([0-9.]+)', f.read())[1])
    return 0 if held > 5 else max(0, min(ROOM, int(10 * (free - GROWS) / 2e9)))


class Here:
    """This VM as one that compiles."""
    def __init__(self):
        for d in ('work', 'maps'):
            os.makedirs(f'{game.OUT}/{d}', exist_ok=True)
        self.work, self.same, self.pace, self.room, self.name = tempfile.mkdtemp(dir=f'{game.OUT}/work'), same(), measure(), room(), socket.gethostname()

    def make(self, name, part):
        return compiled(name, part, self.work, self.pace)

    def end(self):
        shutil.rmtree(self.work, ignore_errors=True)


class There:
    """A VM that reaches nobody: serve() runs on it at the end of this link, and ends with it."""
    def __init__(self, host):
        subprocess.run([*ssh(host), 'rm -rf at && mkdir at && tar x -C at'], input=source(), check=True)
        self.link, self.lock, self.waits = subprocess.Popen([*ssh(host), 'exec python3 at/benchmark/share.py serve'], stdin=subprocess.PIPE, stdout=subprocess.PIPE), threading.Lock(), {}
        self.same, self.pace, self.room, self.name = json.loads(self.link.stdout.readline())
        threading.Thread(target=self.read, daemon=True).start()

    def read(self):
        while said := self.link.stdout.readline():
            name, size = json.loads(said)
            self.waits[name][1] = self.link.stdout.read(size)
            self.waits[name][0].set()
        os.killpg(0, signal.SIGKILL)  # the VM is gone. The others make what it was at

    def make(self, name, part):
        self.waits[name] = [threading.Event(), None]
        with self.lock:
            self.link.stdin.write(json.dumps([name, part]).encode() + b'\n')
            self.link.stdin.flush()
        self.waits[name][0].wait()
        return self.waits.pop(name)[1]

    def end(self):
        self.link.stdin.close()


def serve():
    link, lock = os.fdopen(os.dup(1), 'wb'), threading.Lock()
    os.dup2(2, 1)  # what a compiler prints is no answer
    vm = Here()

    def say(what, pack=b''):
        with lock:
            link.write(json.dumps(what).encode() + b'\n' + pack)
            link.flush()

    def one(name, part):
        pack = vm.make(name, part)
        say([name, len(pack)], pack)
    signal.signal(signal.SIGALRM, lambda *_: os.killpg(0, signal.SIGKILL))
    signal.alarm(3600)  # a link that was cut may never say so
    say([vm.same, vm.pace, vm.room, vm.name])
    for l in sys.stdin:
        threading.Thread(target=one, args=json.loads(l), daemon=True).start()
    vm.end()


def help(vm, own=0):
    at, busy, at_work, had, met, pace, began = f'{FOLDER}/{same()}', time.time(), {}, set(), False, vm.pace, time.time()
    if not at.endswith(vm.same):
        raise SystemExit(f'{vm.name} has other compilers and does not help')

    def one(name, part):
        pack, mine = vm.make(name, part), f'made/{name}-{vm.name}-{os.getpid()}'
        there(at, f'cat > {mine} && mv {mine} done/{name}', pack)
    while True:
        at_work = {name: t for name, t in at_work.items() if t.is_alive()}
        # Who helps waits up to 20 seconds for MANY, so that the longest goes to the fastest. The VM that links begins at once, with the shortest.
        # With nothing left to take, the fast ones also make what others are at, the longest first. So does the VM that links: one of the others may be gone
        n, early = vm.room - sum(COSTS[name.startswith('scene-')] for name in at_work), int(time.time() - began < 20)
        take = f'touch vms/{pace:.3f}-{vm.name}; best=$(ls vms | head -1); n={n}; few=$(( {early} && $(ls vms | wc -l) < {MANY} )); [ $few = 1 -a {own} = 0 ] && exit 0; ' \
            f'slow=$(awk "BEGIN{{print ({pace:.3f} > 1.3 * ${{best%%-*}} || $few)}}"); cost() {{ case $1 in *-scene-*) c={COSTS[True]};; *) c={COSTS[False]};; esac; [ $n -ge $c ]; }}; ' \
            'for f in $(if [ $slow = 1 ]; then ls -r todo; else ls todo; fi); do cost $f && mv todo/$f taken/$f 2>/dev/null && cat taken/$f && n=$((n-c)); done; ' \
            f'[ -z "$(ls todo)" ] && [ $slow = 0 -o {own} = 1 ] && for f in $(ls taken); do [ -e done/${{f#*-}} ] || {{ cost $f && cat taken/$f; }}; done; true'
        said = there(at, take)
        if at_work:
            busy = time.time()
        met = met or said is not None
        if said is None and (met or time.time() - busy > 30) or not own and time.time() - busy > 120:  # the build is over, or it was killed
            break
        for l in (said or b'').decode().splitlines():
            name, part = json.loads(l)
            if name not in had and n >= COSTS[name.startswith('scene-')]:
                had.add(name)
                n -= COSTS[name.startswith('scene-')]
                at_work[name] = threading.Thread(target=one, args=(name, part), daemon=True)
                at_work[name].start()
        time.sleep(1)
    vm.end()


if __name__ == '__main__':
    if os.getpgrp() != os.getpid():
        os.setpgid(0, 0)
    try:
        if sys.argv[1:2] == ['serve']:
            serve()
        elif sys.argv[1:2] == ['for']:
            help(There(sys.argv[2]))
        else:
            help(Here(), int(sys.argv[1:] == ['own']))
    except SystemExit as why:
        sys.exit(why)
    except Exception as why:
        print(f'share.py {" ".join(sys.argv[1:2])}: {why}', file=sys.stderr, flush=True)
    os.killpg(0, signal.SIGKILL)  # with the compilers whose objects nobody waits for any more
