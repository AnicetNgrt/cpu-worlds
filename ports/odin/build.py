#!/usr/bin/env python3
"""Turn the streams of ../translate into Odin, compile them and link the player.

  ports/odin/build.py OUT              everything: OUT/player and the settings that players have
  ports/odin/build.py --units cable    only compile these units, to try a change

Objects are named after their source, compiler and flags, and lie in ~/cpuw-odin. Only what changed is compiled again."""
import argparse, collections, concurrent.futures as cf, hashlib, json, os, re, shutil, subprocess, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.dirname(os.path.dirname(HERE))
sys.path[:0] = [f'{TOP}/game', HERE]
sys.path.append(f'{TOP}/ports/translate')  # last: it has a core.py too
import build as game
import by_hand
import emit

ODIN = '/opt/cpuw/odin/odin'
UNITS = os.path.expanduser(os.environ.get('CPUW_TRANSLATE', '~/cpuw-translate')) + '/units'
KEEP = os.path.expanduser(os.environ.get('CPUW_ODIN', '~/cpuw-odin'))
FLAGS = ['-file', '-build-mode:obj', '-no-entry-point', '-bedrock', '-thread-count:1', '-o:speed', '-use-single-module', '-reloc-mode:pic', '-integer-division-by-zero:zero', '-no-bounds-check', '-ignore-warnings', '-microarch:x86-64-v4', '-target-features:-prefer-256-bit']
SIZE = 30_000  # ops in one source file


def rows(path):
    with open(path, encoding='utf-8') as f:
        return [json.loads(l) for l in f]


def generate(unit, index, skip):
    """One piece of a unit's stream as source files, without knowing yet which functions the others call. skip: those written by hand."""
    d = f'{UNITS}/{unit}'
    with open(f'{d}/parts.tsv') as f:
        _, count, offset, size, _, base, _ = f.read().splitlines()[1 + index].split('\t')
    with open(f'{d}/functions.jsonl.zst', 'rb') as f:
        f.seek(int(offset))
        text = subprocess.run(['zstd', '-qdc'], input=f.read(int(size)), capture_output=True, check=True).stdout
    globals_ = [g['symbol'] for g in rows(f'{d}/globals.jsonl') if g['base'] == base]
    signatures = {s['name']: s for s in rows(f'{d}/signatures.jsonl')}
    symbols = {i['name']: i['symbol'] for i in rows(f'{d}/imports.jsonl') if 'symbol' in i}
    out, group, ops = [], [], 0
    stats = collections.Counter()
    def close():
        nonlocal group, ops
        if group:
            own = {f.name for f in group}
            everything = own  # marks are set by finish()
            package = f'{re.sub("[^a-z0-9]", "_", unit)}_{index}_{len(out)}'
            source = emit.module(package, group, everything, signatures, base, len(globals_))
            path = f'{KEEP}/work/{unit}/{package}.odin'
            with open(path, 'w', encoding='utf-8') as f:
                f.write(source)
            out.append({'path': path, 'own': sorted(own), 'inner': sorted(f.name for f in group if not f.fn['export']), 'calls': sorted(set().union(*(f.calls for f in group)) - own)})
        group, ops = [], 0
    for line in text.splitlines():
        if line[9:line.index(b'"', 9)].decode() in skip:
            continue
        f = emit.Function(json.loads(line), signatures, symbols, base, globals_)
        group.append(f)
        ops += f.ops
        if ops > SIZE:
            close()
    close()
    return out


def finish(file, outside):
    """Functions that only their own file calls are private to it, so that the compiler can put them where they are called."""
    inner = set(file['inner']) - outside
    with open(file['path'], encoding='utf-8') as f:
        text = f.read()
    text = re.sub(r'@\(export\)\n(pxf\d+) ::', lambda m: f'@(private)\n{m[1]} ::' if m[1] in inner else m[0], text)
    key = hashlib.sha256(json.dumps([FLAGS, COMPILER]).encode() + text.encode()).hexdigest()[:24]
    target = f'{KEEP}/objects/{key}.o'
    if not os.path.exists(target):
        with open(file['path'], 'w', encoding='utf-8') as f:
            f.write(text)
        new = file['path'][:-5] + '.o'
        r = subprocess.run([ODIN, 'build', file['path'], *FLAGS, f'-out:{new}'], capture_output=True, text=True, cwd=os.path.dirname(file['path']))
        if r.returncode or not os.path.exists(new):
            raise RuntimeError(f"{file['path']}: {(r.stdout + r.stderr)[:1500] or r.returncode}")
        os.rename(new, target)
    if not os.environ.get('CPUW_KEEP_SOURCE'):
        os.remove(file['path'])
    return target


def hand(parts):
    """The parts written by hand as one object, and what the linker must know: the translated names of the parts, and those of the
    data and functions that they use. A line `// uses ALIAS UNIT C++-NAME` in the source gives ALIAS as a foreign name. For data it
    is where the address of the data lies."""
    folder, names = f'{HERE}/by-hand', []
    for unit, own in parts.items():
        names += [f'-Wl,--defsym={n}={part}' for n, part in own.items()]
    sources = sorted(f for f in os.listdir(folder) if f.endswith('.odin'))
    texts, units = [open(f'{folder}/{f}', encoding='utf-8').read() for f in sources], {}
    for alias, unit, cpp in re.findall(r'^// uses (\w+) (\S+) (\S+)$', '\n'.join(texts), re.M):
        u = units.get(unit) or units.setdefault(unit, by_hand.Unit(unit))
        data = [f'pxt{b}+{8 * i}' for (b, i), g in u.globals.items() if g['name'] == cpp]
        names += [f'-Wl,--defsym={alias}={x}' for x in (u.find(cpp) or data)[:1]]  # one that is gone is only missed if a valid part needs it
    key = hashlib.sha256(json.dumps([FLAGS, COMPILER, sources, texts]).encode()).hexdigest()[:24]
    target = f'{KEEP}/objects/{key}.o'
    if not os.path.exists(target):
        r = subprocess.run([ODIN, 'build', folder, *(f for f in FLAGS if f != '-file'), f'-out:{target}.new.o'], capture_output=True, text=True)
        if r.returncode or not os.path.exists(f'{target}.new.o'):
            raise RuntimeError(f'{folder}: {(r.stdout + r.stderr)[:3000] or r.returncode}')
        os.rename(f'{target}.new.o', target)
    with open(f'{KEEP}/by-hand.rsp', 'w') as f:
        f.write('\n'.join([target, *names]))


COMPILER = None


def compile_units(units, jobs):
    global COMPILER
    COMPILER = subprocess.run([ODIN, 'version'], capture_output=True, text=True, check=True).stdout
    began, objects = time.time(), collections.defaultdict(list)
    os.makedirs(f'{KEEP}/objects', exist_ok=True)
    pieces, parts = [], by_hand.parts('odin', units)
    hand(parts)
    for u in units:
        shutil.rmtree(f'{KEEP}/work/{u}', ignore_errors=True)
        os.makedirs(f'{KEEP}/work/{u}')
        with open(f'{UNITS}/{u}/parts.tsv') as f:
            pieces += [(u, i, set(parts.get(u, ()))) for i in range(len(f.read().splitlines()) - 1)]
    with cf.ProcessPoolExecutor(jobs) as pool:
        files = collections.defaultdict(list)
        for (u, *_), made in zip(pieces, pool.map(generate, *zip(*pieces))):
            files[u] += made
    print(f'source: {sum(map(len, files.values()))} files, {time.time() - began:.0f} s', flush=True)
    failed, left = 0, collections.Counter({u: len(f) for u, f in files.items()})
    with cf.ThreadPoolExecutor(jobs) as pool:
        waiting = {}
        for u, made in files.items():
            outside = set().union(*(f['calls'] for f in made))
            for f in made:
                waiting[pool.submit(finish, f, outside)] = u, f
        for job in cf.as_completed(waiting):
            u, f = waiting[job]
            left[u] -= 1
            try:
                objects[u].append(job.result())
            except Exception as e:
                failed += 1
                print(f'FAILED  {e}', file=sys.stderr, flush=True)
            if not left[u] and len(objects[u]) == len(files[u]):
                with open(f'{KEEP}/{u}.rsp', 'w') as f:  # what the linker needs of this unit
                    f.write('\n'.join([f'{UNITS}/{u}/bridge.o', *sorted(objects[u])]))
                print(f'{u}  {time.time() - began:.0f} s', flush=True)
    if failed:
        sys.exit(f'{failed} files failed')


def link(out):
    t = game.load('places/places.json')
    order = ['player', 'scene', *(p['name'] for p in t['places']), *('places-' + c['source'][:-4] for c in t['controls']), 'cable', 'traffic', 'core']
    game.run([*game.HOST, '-pie', '-Wl,-z,noexecstack', '-Wl,--build-id=none', *(f'@{KEEP}/{u}.rsp' for u in [*order, 'by-hand']), f'{HERE}/stack.c', '-pthread', '-lssl', '-lcrypto', '-lyuv', '-ljpeg', '-ldl', '-o', f'{out}/player.new'], KEEP)
    os.replace(f'{out}/player.new', f'{out}/player')
    shutil.copy(f'{TOP}/game/settings/worker.json', out)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('out', nargs='?')
    a.add_argument('--units')
    a.add_argument('--jobs', type=int, default=os.cpu_count())
    a = a.parse_args()
    if a.units:
        return compile_units(a.units.split(','), a.jobs)
    if not a.out:
        sys.exit(__doc__)
    subprocess.run([sys.executable, f'{TOP}/ports/translate/translate.py'], check=True)
    os.makedirs(a.out, exist_ok=True)
    compile_units(sorted(os.listdir(UNITS)), a.jobs)
    link(os.path.abspath(a.out))
    by_hand.lost('odin')


if __name__ == '__main__':
    main()
