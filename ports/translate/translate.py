#!/usr/bin/env python3
"""Turn the game's C++ into streams that other languages compile, and into the bridges that go with them. See README.md.

  ports/translate/translate.py                every unit, into ~/cpuw-translate/units/NAME
  ports/translate/translate.py cable scene    only these
  ports/translate/translate.py --list         the names of all units

The units, their files and their flags are those of game/build.py and benchmark/build.py. Only what changed is translated again."""
import argparse, concurrent.futures as cf, contextlib, hashlib, json, os, re, shutil, subprocess, sys, threading, time

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, f'{TOP}/game')
import build as game
import dice

OUT = os.path.expanduser(os.environ.get('CPUW_TRANSLATE', '~/cpuw-translate'))
TOOLS = f'{OUT}/tools'
FIRST = {'traffic': 1, 'cable': 2, 'scene': 3, 'player': 4, 'core': 5}  # and 10 more than its slot for a place
EXPORTS = [f'peri_rt_{n}' for n in ('assets', 'create', 'drop', 'draw', 'weather', 'packets', 'film', 'j420')]  # game/core/entry.h
VISIBLE = ('px[a-gtv]*',)  # the stream's names, see README.md
JOINED = ('signatures.jsonl', 'imports.jsonl', 'functions.jsonl.zst')
now = threading.local()
run = game.run


def tool(name, command, *sources):
    """A program or object of this folder, built once for each version of its source."""
    h = hashlib.sha256(json.dumps(command).encode() + b''.join(open(f'{HERE}/{s}', 'rb').read() for s in sources)).hexdigest()[:16]
    path = f'{TOOLS}/{name}-{h}'
    if not os.path.exists(path):
        run([*command, '-o', f'{path}.new'], HERE)
        os.rename(f'{path}.new', path)
    return path


def tools():
    os.makedirs(TOOLS, exist_ok=True)
    os.makedirs(f'{TOOLS}/include', exist_ok=True)
    llvm = [w for f in ('--cxxflags', '--ldflags', '--libs', '--system-libs') for w in run(['llvm-config-18', f], HERE).split()]
    header = run(['g++', '-print-file-name=include/omp.h'], HERE).strip()  # clang alone has none, and GNU's OpenMP is what runs
    with open(f'{TOOLS}/include/omp.h', 'w') as f:  # without the one word that clang does not know
        f.write(re.sub(r'__malloc__ \(omp_free\)', '__malloc__', open(header).read()))
    return {'stream': tool('stream', ['clang++-18', 'stream.cpp', '-O2', *llvm, '-lzstd'], 'stream.cpp'),
            'jump': tool('jump', ['clang++-18', 'jump.cpp', '-O1', *llvm], 'jump.cpp'),
            'omp': tool('omp.o', ['g++', '-std=c++17', '-O2', '-fPIC', '-fopenmp', '-c', 'omp.cpp'], 'omp.cpp')}


def compile_one(command, cwd):
    """In place of a C++ compiler: the same call, but the object is only the bridge, and the stream lies beside it."""
    unit = now.unit
    base = str(unit['first'] * 10 + len(unit['parts']))
    out = os.path.join(cwd, command[command.index('-o') + 1])
    d = f"{unit['work']}/part{base}"
    os.makedirs(d)
    unit['parts'].append(d)
    march = next((w[7:] for w in reversed(command) if w.startswith('-march=')), 'x86-64-v3')
    flags = [w for w in command[1:command.index('-o')] if w != '-c'] + command[command.index('-o') + 2:]
    # The other language's compiler chooses its own lanes: what is a vector here is one in the source.
    run(['clang++-18', '-isystem', f'{TOOLS}/include', '-fno-vectorize', '-fno-slp-vectorize', '-fno-unroll-loops', *unit['more'], *flags, '-w', '-ferror-limit=20',
         '-fno-asynchronous-unwind-tables', '-emit-llvm', '-c', '-o', f'{d}/input.bc'], cwd)
    unit['open'].append((d, base, march, out))


def bridges():
    """Before anything is linked. Where a file has a function weakly and one beside it strongly, the linker takes the strong one for both."""
    files, now.unit['open'] = now.unit['open'], []
    names = [{w[-1]: w[-2] for w in map(str.split, run(['llvm-nm-18', '--defined-only', '-g', 'input.bc'], d).splitlines())} for d, *_ in files]
    for one, (d, base, march, out) in zip(names, files):
        with open(f'{d}/elsewhere', 'w') as f:
            f.write(''.join(n + '\n' for n, kind in one.items() if kind == 'W' and any(o.get(n) == 'T' for o in names)))
        bridge(d, base, march, out)


def bridge(d, base, march, out):
    objects = []
    open(f'{d}/elsewhere', 'a').close()
    if subprocess.run([now.tools['jump'], '--audit', 'input.bc'], cwd=d, capture_output=True).returncode:  # setjmp needs its own frame to stay
        run([now.tools['jump'], 'input.bc', base, 'program.bc', 'guard.bc'], d)
        os.replace(f'{d}/program.bc', f'{d}/input.bc')
        run(['llc-18', '-filetype=obj', '-relocation-model=pic', '-O2', 'guard.bc', '-o', 'guard.o'], d)
        objects.append('guard.o')
    run([now.tools['stream'], 'input.bc', '.', base, 'elsewhere'], d)
    run(['llc-18', '-filetype=asm', '-relocation-model=pic', '-O2', f'-mcpu={march}', '-o', 'abi.s', 'bridge.bc'], d)
    with open(f'{d}/all.s', 'w') as f:
        for part in ('module.s', 'abi.s'):
            if os.path.exists(f'{d}/{part}'):
                f.write(open(f'{d}/{part}').read() + '\n.text\n.att_syntax prefix\n')
    run(['as', '--64', '-o', 'abi.o', 'all.s'], d)
    objects.append('abi.o')
    if '__kmpc_' in run(['nm', '-u', 'abi.o'], d):
        run(['ld', '-r', 'abi.o', now.tools['omp'], '-o', 'with.o'], d)
        run(['objcopy', '-w', '--localize-symbol=__kmpc_*', 'with.o', 'abi.o'], d)
    run(['ld', '-r', *objects, '-o', out], d)
    json.dump({'base': base, 'cpu': march}, open(f'{d}/part.json', 'w'))
    for f in ('abi.s', 'all.s', 'abi.o', 'with.o', 'guard.o', 'guard.bc', 'bridge.bc', 'module.s', 'elsewhere'):
        with contextlib.suppress(FileNotFoundError):
            os.remove(f'{d}/{f}')


def instead(command, cwd):
    """What game/build.py runs, with the translator in place of the compilers and the stream's names kept visible."""
    command = list(map(str, command))
    if getattr(now, 'unit', None):
        if '-c' in command and command[0] in ('g++', 'clang++-18'):
            return compile_one(command, cwd)
        bridges()
        if command[0] == 'objcopy':
            for i, w in enumerate(command):
                if w.startswith('--keep-global-symbols='):
                    with open(os.path.join(cwd, w.split('=', 1)[1]), 'a') as f:
                        f.write(''.join(v + '\n' for v in VISIBLE))
                    command.insert(1, '-w')
                    break
    return run(command, cwd)


game.run = instead


def slots():
    t = game.load('places/places.json')
    return {p['name']: p['slot'] for p in t['places']} | {'places-' + c['source'][:-4]: c['slot'] for c in t['controls']}


def steps():
    s = {n: v for n, v in game.steps().items() if n in {*FIRST, *slots()}}  # the rest are other programs
    s['player'] = game.player()
    s['core'] = game.tree('core'), ['core', *(open(f'{HERE}/{n}').read() for n in ('core.py', 'memory.c'))], core
    return s


def core(d):
    import core as rust
    work = f"{now.unit['work']}/part50"
    os.makedirs(work)
    now.unit['parts'].append(work)
    rust.build(d, work, run)
    bridge(work, '50', 'x86-64-v4', f'{d}/raw.o')
    run(['gcc', '-O2', '-fPIC', '-c', f'{HERE}/memory.c', '-o', 'memory.o'], d)
    run(['ld', '-r', '--gc-sections', *(w for n in EXPORTS for w in ('-u', n)), 'raw.o', 'memory.o', '--start-group', *rust.library(d, run), '--end-group', '-o', 'all.o'], d)
    called = {json.loads(l).get('symbol') for l in open(f'{work}/imports.jsonl')} - {None}  # the stream calls these by their own names
    with open(f'{d}/keep', 'w') as f:
        f.write('\n'.join([*EXPORTS, *VISIBLE, *(re.sub(r'([$*?\[\]\\])', r'\\\1', n) for n in sorted(called))]))
    run(['objcopy', '-w', '--keep-global-symbols=keep', 'all.o', 'out.o'], d)


# clang takes the lanes' instruction sets for the whole file, where GNU C++ reads them from a pragma. The scene has part of the
# sky twice, as assembly and as C++. Assembly is no other language's work, so this takes the C++.
MORE = {'player': ['-mavx512f', '-mavx512bw', '-mavx512vl', '-mavx512dq', '-mavx512vbmi', '-mavx512vbmi2', '-mavx512vnni', '-mpopcnt'], 'scene': ['-DPERI_SKY_ASM_OFF']}


def join(unit, to):
    """All parts of a unit as one: the compressed pieces simply follow each other."""
    os.makedirs(to)
    for f in JOINED:
        with open(f'{to}/{f}', 'wb') as o:
            for p in unit['parts']:
                shutil.copyfileobj(open(f'{p}/{f}', 'rb'), o)
    tables = {'parts.tsv': [], 'coverage.tsv': [], 'services.tsv': [], 'globals.jsonl': []}
    count = size = 0
    for p in unit['parts']:
        part = json.load(open(f'{p}/part.json'))
        for f in ('coverage.tsv', 'services.tsv'):
            tables[f] += open(f'{p}/{f}').read().splitlines()[bool(tables[f]):]
        rows = open(f'{p}/parts.tsv').read().splitlines()
        if not tables['parts.tsv']:
            tables['parts.tsv'] = [rows[0] + '\tbase\tcpu']
        for r in rows[1:]:
            a = list(map(int, r.split('\t')))
            tables['parts.tsv'].append('\t'.join(map(str, [a[0] + count, a[1], a[2] + size, *a[3:], part['base'], part['cpu']])))
        count, size = count + sum(int(r.split('\t')[1]) for r in rows[1:]), size + os.path.getsize(f'{p}/functions.jsonl.zst')
        tables['globals.jsonl'] += [f'{{"base":"{part["base"]}",' + l[1:] for l in open(f'{p}/globals.jsonl').read().splitlines()]
        shutil.move(f'{p}/input.bc', f"{to}/input{part['base']}.bc")
    for f, rows in tables.items():
        open(f'{to}/{f}', 'w').write(''.join(r + '\n' for r in rows))


def reachable(d):
    """Some C functions of a bridge are renamed, hidden or (weak) perhaps nowhere. Those can only be called through the bridge."""
    plain = {l.split()[-1] for l in run(['nm', 'bridge.o'], d).splitlines() if l.split()[-2] in 'UTDBRWV'}
    calls = [json.loads(l) for l in open(f'{d}/imports.jsonl')]
    with open(f'{d}/imports.jsonl', 'w') as f:
        for c in calls:
            if c.get('symbol') not in plain:
                c.pop('symbol', None)
            f.write(json.dumps(c, separators=(',', ':')) + '\n')


def translate(name, step, made):
    files, command, make = step
    h = hashlib.sha256(json.dumps([command, sorted(made.values())], sort_keys=True).encode() + open(__file__, 'rb').read())
    for k in sorted(files):
        h.update(f'{k}\0'.encode() + hashlib.sha256(open(f'{game.GAME}/{files[k]}', 'rb').read()).digest())
    done = f'{OUT}/kept/{name}-{h.hexdigest()[:24]}'
    began = time.time()
    if not os.path.exists(done):
        work = f'{OUT}/work/{name}'
        shutil.rmtree(work, ignore_errors=True)
        os.makedirs(f'{work}/source')
        now.unit, now.tools = {'first': FIRST.get(name) or 10 + slots()[name], 'parts': [], 'open': [], 'work': work, 'more': MORE.get(name, [])}, made
        try:
            for k, v in files.items():
                os.makedirs(os.path.dirname(f'{work}/source/{k}'), exist_ok=True)
                shutil.copyfile(f'{game.GAME}/{v}', f'{work}/source/{k}')
            make(f'{work}/source')
            bridges()
            join(now.unit, f'{work}/done')
            shutil.move(f'{work}/source/out.o', f'{work}/done/bridge.o')
            reachable(f'{work}/done')
        finally:
            now.unit = None
        os.makedirs(f'{OUT}/kept', exist_ok=True)
        os.rename(f'{work}/done', done)
        shutil.rmtree(work)
    os.makedirs(f'{OUT}/units', exist_ok=True)
    link = f'{OUT}/units/{name}'
    with contextlib.suppress(FileNotFoundError):
        os.remove(link + '.new')
    os.symlink(f'../kept/{os.path.basename(done)}', link + '.new')
    if os.path.isdir(link) and not os.path.islink(link):  # `cp -L`, `scp -r` and `rsync -L` make folders of links
        raise RuntimeError(f'a real folder stands in the way: {link}. Only links belong there, remove it')
    os.replace(link + '.new', link)
    return name, time.time() - began


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('names', nargs='*')
    a.add_argument('--list', action='store_true')
    a.add_argument('--jobs', type=int, default=min(os.cpu_count() or 1, int(os.sysconf('SC_PHYS_PAGES') * os.sysconf('SC_PAGE_SIZE') / 2.5e9) or 1))
    a = a.parse_args()
    s = steps()
    if a.list:
        return print('\n'.join(s))
    if unknown := set(a.names) - set(s):
        sys.exit(f"Unknown: {', '.join(sorted(unknown))}. See --list")
    # clang builds the towns in C++ too, so only the units of g++ can differ. See dice.py.
    for line in dice.find({f'{game.GAME}/{v}' for n in a.names or s if s[n][1][0] == 'g++' for v in s[n][0].values() if v.endswith(('.hpp', '.cpp', '.h', '.inc'))}):
        print(f'WARNING two arguments of one call throw the same dice, g++ and clang differ: {line}', file=sys.stderr, flush=True)
    made, began, failed = tools(), time.time(), 0
    wanted = sorted(a.names or s, key=lambda n: (n not in ('scene', 'player', 'core'), -len(s[n][0])))
    with cf.ThreadPoolExecutor(a.jobs) as pool:
        for job in cf.as_completed([pool.submit(translate, n, s[n], made) for n in wanted]):
            try:
                name, took = job.result()
                if took > 1:
                    print(f'{name}  {took:.0f} s', flush=True)
            except Exception as e:
                failed += 1
                print(f'FAILED  {e}', file=sys.stderr, flush=True)
    if failed:
        sys.exit(f'{failed} units failed')
    print(f'{len(wanted)} units, {time.time() - began:.0f} s')


if __name__ == '__main__':
    main()
