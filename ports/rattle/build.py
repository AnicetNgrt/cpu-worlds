#!/usr/bin/env python3
"""build.py OUT [UNIT...]   the benchmark's player in Rattle: ports/translate/ makes the streams, write.py the source.

OUT gets the program and the settings that players have. With units, only these are Rattle and all others the game's
own C++, to find out which one draws something wrong. What did not change is not compiled again."""
import collections, concurrent.futures as cf, hashlib, json, os, shutil, subprocess, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.dirname(os.path.dirname(HERE))
sys.path[:0] = [f'{TOP}/game']
import build as game

RATTLE = next(p for p in (game.RATTLE, '/opt/cpuw/rattle') if os.path.exists(p))
OUT = os.path.expanduser(os.environ.get('CPUW_RATTLE', '~/cpuw-rattle'))
UNITS = os.path.expanduser(os.environ.get('CPUW_TRANSLATE', '~/cpuw-translate')) + '/units'
TOOL = f'{RATTLE}/stage2/rattle'
LIBS = ['core', 'os', 'access', 'global', 'alloc', 'heap', 'std']
CORES = os.cpu_count() or 1
Crate = collections.namedtuple('Crate', 'name source below')


def run(command, cwd=None):
    r = subprocess.run(list(map(str, command)), cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
    if r.returncode:
        raise RuntimeError(f"{' '.join(map(str, command))[:300]}\n{r.stdout[-4000:]}")
    return r.stdout


def digest(*parts):
    h = hashlib.sha256()
    for p in parts:
        h.update(hashlib.sha256(p if isinstance(p, bytes) else str(p).encode()).digest())
    return h.hexdigest()[:24]


def file_digest(path):
    with open(path, 'rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


class Compiler:
    """Makes each crate's files once: rti and rtc are what other crates are checked against, rtg what they may copy, rto the code."""

    def __init__(self):
        self.kept = f'{OUT}/kept'
        os.makedirs(self.kept, exist_ok=True)
        self.version = digest(file_digest(TOOL), file_digest(f'{RATTLE}/stage3/std.bodies'))

    def keep(self, key, names, make):
        """Runs make(folder) unless its files are there. Gives their paths."""
        paths = [f'{self.kept}/{key}.{n}' for n in names]
        if not all(map(os.path.exists, paths)):
            with tempfile.TemporaryDirectory(dir=OUT) as d:
                make(d)
                for n, p in zip(names, paths):
                    os.replace(f'{d}/x.{n}', p)
        return paths

    def step(self, what, name, *more):
        run([TOOL, what, '--crate-name', name, '--library-crates', ','.join(LIBS), *more])

    def library(self, name):
        source = f'{RATTLE}/stage3/{name}.bodies'

        def make(d):
            self.step('export', name, '--output', f'{d}/x.rtg', source)
            others = [f'{RATTLE}/stage3/{n}.bodies' for n in LIBS if n != name]
            self.step('object', name, '--threads', 4, '-O3', '--output', f'{d}/x.rto', source, *others)
        return self.keep(digest(self.version, name), ['rtg', 'rto'], make)

    def crate(self, c, made, shared=False, threads=1):
        """made: the files of the crates below it. shared: other crates are checked against this one."""
        with open(c.source, 'rb') as f:
            key = digest(self.version, c.name, f.read(), *(made[b]['key'] for b in c.below), shared)
        see = [w for n in ('core', 'std') for w in ('--interface', f'{RATTLE}/stage3/{n}.interface', '--codegen-interface', f'{RATTLE}/stage3/{n}.codegen-interface')]
        see += [w for b in c.below for w in ('--interface', made[b]['rti'], '--codegen-interface', made[b]['rtc'])]

        def make(d):
            if shared:
                self.step('interface', c.name, '--threads', 1, '--output', f'{d}/x.rti', '--codegen-output', f'{d}/x.rtc', *see, c.source)
            self.step('bodies', c.name, '--threads', 1, '--untracked', '--output', f'{d}/x.rtb', '--export-output', f'{d}/x.rtg', *see, c.source)
            self.step('object', c.name, '--threads', threads, '-O3', '--output', f'{d}/x.rto', f'{d}/x.rtb', *(made[b]['rtg'] for b in (*c.below, *LIBS)))
        names = ['rto', 'rti', 'rtc', 'rtg'] if shared else ['rto']
        return dict(zip(names, self.keep(key, names, make)), key=key)


def main():
    out, chosen = os.path.abspath(sys.argv[1]), sys.argv[2:]
    began = time.time()
    said = lambda text: print(f'{time.time() - began:5.0f} s  {text}', flush=True)
    run([sys.executable, f'{TOP}/ports/translate/translate.py', *chosen])
    order = [p['name'] for p in game.load('places/places.json')['places']] + ['places-' + c['source'][:-4] for c in game.load('places/places.json')['controls']]
    units = [n for n in ('player', 'scene', *order, 'cable', 'traffic') if not chosen or n in chosen]
    said('translated')
    print(run([sys.executable, f'{HERE}/write.py', f'{OUT}/source', *units]), end='')
    said('written')
    about = {}
    for n in units:
        with open(f'{OUT}/source/{n}/unit.json') as f:
            about[n] = json.load(f)
    compiler, made = Compiler(), {}
    with cf.ThreadPoolExecutor(CORES) as pool:
        for n, (rtg, rto) in zip(LIBS, pool.map(compiler.library, LIBS)):
            made[n] = {'rtg': rtg, 'rto': rto}
        made['px'] = compiler.crate(Crate('px', f'{HERE}/px.rt', []), made, True)
        crates = {n: [Crate(c, f'{OUT}/source/{n}/{c}.rt', ['px'] if k == 0 else ['px', about[n]['crates'][0]]) for k, c in enumerate(about[n]['crates'])] for n in units}
        first = [c[0] for c in crates.values()]
        for c, files in zip(first, pool.map(lambda c: compiler.crate(c, made, True), first)):
            made[c.name] = files
        core = pool.submit(compiler.crate, Crate('worker', f'{TOP}/game/core/src/main.rt', []), made, threads=CORES)
        rest = sorted((c for v in crates.values() for c in v[1:]), key=lambda c: -os.path.getsize(c.source))
        jobs = {pool.submit(compiler.crate, c, made): c for c in rest}
        failed = 0
        for k, job in enumerate(cf.as_completed(jobs), 1):
            try:
                made[jobs[job].name] = job.result()
            except Exception as e:
                failed += 1
                print(f'FAILED  {jobs[job].name}: {e}', file=sys.stderr, flush=True)
            if k % 100 == 0:
                said(f'{k} of {len(jobs)} parts')
        if failed:
            sys.exit(f'{failed} of {len(jobs)} parts failed')
        made['worker'] = core.result()
    said(f'{len(rest)} parts compiled')
    link(out, [made[n]['rto'] for n in made], units, [b for n in units for b in about[n]['bases']], order)
    said(f'linked: {out}/player')


def link(out, rto, units, bases, order):
    """All bridges, start.cpp and the core's imports as one C++ program, and then all Rattle code into it."""
    os.makedirs(out, exist_ok=True)
    objects = {n: f'{UNITS}/{n}/bridge.o' for n in units}
    missing = [n for n in ('player', 'scene', *order, 'cable', 'traffic') if n not in objects]
    if missing:
        steps = game.steps()
        player = [*game.HOST[:1], *game.WORLD, *game.HOST[1:], '-w', '-c', 'server/player.cpp', '-o', 'out.o']
        steps['player'] = {**game.tree('worker'), 'server/player.cpp': '../benchmark/player.cpp'}, player, lambda d: game.run(player, d)
        for sub in ('objects', 'work'):
            os.makedirs(f'{game.OUT}/{sub}', exist_ok=True)
        with cf.ThreadPoolExecutor(max(1, CORES // 2)) as pool:
            objects.update((n, path) for n, path, _ in pool.map(lambda n: game.build(n, steps[n]), missing))
    with tempfile.TemporaryDirectory(dir=OUT) as d:
        with open(f'{d}/bases.inc', 'w') as f:
            f.write(''.join(f'X({b})\n' for b in bases))
        shutil.copy(f'{HERE}/start.cpp', d)
        run([TOOL, 'imports', '--crate-name', 'worker', '--library-crates', ','.join(LIBS), '--threads', 1, '--output', f'{d}/imports.o', *rto])
        run([*game.HOST, '-pie', '-Wl,--no-relax', '-Wl,-z,noexecstack', '-Wl,--build-id=none', 'start.cpp',
             *(objects[n] for n in ('player', 'scene', *order, 'cable', 'traffic')), 'imports.o', '-pthread', '-lssl', '-lcrypto', '-lyuv', '-ljpeg', '-lx264', '-o', 'image'], d)
        run([TOOL, 'link', '--crate-name', 'worker', '--library-crates', ','.join(LIBS), '--threads', CORES, '--output', f'{d}/player', '--unproved', '--image', f'{d}/image',
             *rto, '--stack-size', 33554432])
        os.chmod(f'{d}/player', 0o755)
        os.replace(f'{d}/player', f'{out}/player')
    shutil.copy(f'{TOP}/game/settings/worker.json', out)


if __name__ == '__main__':
    main()
