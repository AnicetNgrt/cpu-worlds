#!/usr/bin/env python3
"""Build the game's native programs: the worker (every place, the scene, the core), the dealer, the ground for the gateway,
and the simulations of the running world.

  game/build.py                 everything, into ~/cpuw-build/worker, draw, deal and land.node
  game/build.py scene gorge     only these objects, to try a change
  game/build.py --list          the names of all objects

Only what changed is compiled again. An object's name is a hash of its commands and of every file it can read."""
import argparse, concurrent.futures as cf, hashlib, json, os, re, runpy, shutil, subprocess, sys, tempfile, threading, time

GAME = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.expanduser(os.environ.get('CPUW_BUILD', '~/cpuw-build'))
# Every place brings its own copy of these, so that its memory can be counted per place.
STORE = {'_Znwm': 'new', '_Znam': 'newv', '_ZnwmSt11align_val_t': 'newa', '_ZnamSt11align_val_t': 'newav',
         'mmap': 'mmap', 'mmap64': 'mmap64', 'munmap': 'munmap', 'fread': 'fread', '_ZNSi4readEPcl': 'stream',
         'getenv': 'getenv', 'exit': 'exit'}
# The two compilers of all C++ here. -fwrapv: an int that grows too large goes round. Without it C++ allows any result, and g++ -O3
# made one and the same number of the seeds salt*0x3d4d51cb.
# KNOWN: of these functions a compiler works out calls with fixed arguments itself, and g++, which rounds better than glibc, gets
# another last bit in every second cbrt. Now all are calls. clang asks glibc for double, only its float forms differ. To hold back
# double too changes no picture of a town, but costs up to 4% more instructions there, because pow(x, 2) is then a call as well.
# The -D stay: std::tanh(float) calls __builtin_tanhf, which g++ works out in spite of -fno-builtin-tanhf. So it gets glibc's name.
# -frounding-math does the same for g++, but costs 2% of all cycles, because it also divides out every constant again.
KNOWN = 'sin cos tan asin acos atan atan2 sinh cosh tanh asinh acosh atanh exp exp2 expm1 log log2 log10 log1p pow cbrt hypot erf erfc'.split()
GNU = ['g++', '-fwrapv', *(f'-fno-builtin-{f}{e}' for f in KNOWN for e in ('', 'f')), *(f'-D__builtin_{f}f={f}f' for f in KNOWN)]
CLANG = ['clang++-18', '-fwrapv', *(f'-fno-builtin-{f}f' for f in KNOWN)]
EXACT = ['-ffp-contract=off', '-fno-fast-math', '-fno-math-errno']
HOST = [*GNU, '-std=c++17', '-O3', *EXACT, '-mavx2', '-mfma', '-fopenmp']
WORLD = ['-DPERI_SOLAR_WING', '-DPERI_GAS_ROWS', '-DPERI_COLUMNS',
         *runpy.run_path(f'{GAME}/scene/source_keys.py')['flags'](), '-DPERI_CIVIC', '-DPERI_WEATHER', '-DPERI_NATIVE']
SCENE = [*HOST[:1], '-include', 'fstream', *WORLD, '-I.', *HOST[1:], '-Irender', '-Iparts', '-Ikit/civ/history/shared6', '-Ikit', '-Ikit/extra',
         '-march=x86-64-v4', '-w']
SIM = ('climate', 'circulation', 'hydrometeors', 'spindle', 'city', 'metro', 'kestrel', 'braid')
MEMORY = os.sysconf('SC_PHYS_PAGES') * os.sysconf('SC_PAGE_SIZE')
JOBS = min(os.cpu_count() or 1, int(MEMORY / 2e9) or 1)
# The translation units for the frame, terrain and atmosphere parse each
# other's headers. Their combined peak, plus the preprocessed source keys,
# can exhaust a worker while compiling a cold scene. Limit just this pool.
SCENE_JOBS = min(JOBS, int(MEMORY / 3.2e9) or 1)
ROOM = threading.BoundedSemaphore(JOBS)  # compilers at work, whoever asks
RATTLE = os.path.expanduser(os.environ.get('RATTLE', '~/rattle-toolchain'))


def run(cmd, cwd):
    r = subprocess.run([str(c) for c in cmd], cwd=cwd, capture_output=True, text=True, env=dict(os.environ, LC_ALL='C', TMPDIR=cwd))
    if r.returncode:
        raise RuntimeError(f"{' '.join(map(str, cmd))[:400]}\n{r.stderr[-3000:]}")
    return r.stdout


def load(path):
    with open(f'{GAME}/{path}', encoding='utf-8') as f:
        return json.load(f)


def tree(folder, into=''):
    """All files of a folder, as {name in the build folder: name in game/}."""
    out = {}
    for d, _, names in os.walk(f'{GAME}/{folder}'):
        for n in names:
            p = os.path.relpath(os.path.join(d, n), GAME)
            out[os.path.normpath(os.path.join(into, os.path.relpath(p, folder)))] = p
    return out


def maps_inc():
    """The maps that this version needs, for worker/server/maps.hpp. Returns the file's name as seen from game/."""
    needs = [(path, size) for path, size, _, who in load('data.json') if 'worker' in who]
    names = [n for n, v in load('settings/worker.json').items() if '{game}/maps/' in v]
    text = ('static const struct { const char* name; long long size; } mapFiles[] = {\n' + ''.join(f'{{"{p}", {n}}},\n' for p, n in needs) + '};\n'
            'static const char* const mapSettings[] = {\n' + ''.join(f'"{n}",\n' for n in names) + '};\n')
    path = f'{OUT}/maps/{hashlib.sha256(text.encode()).hexdigest()[:24]}.inc'
    if not os.path.exists(path):
        os.makedirs(f'{OUT}/maps', exist_ok=True)
        with open(f'{path}.{os.getpid()}', 'w') as f:
            f.write(text)
        os.replace(f'{path}.{os.getpid()}', path)
    return os.path.relpath(os.path.realpath(path), os.path.realpath(GAME))


def worker():
    depth = 'scene/render/between-target.hpp'
    return {**tree('worker'), 'server/maps.inc': maps_inc(), depth: depth}


def player():
    """The benchmark's way into the renderer, a step like those of steps()."""
    command = [*HOST[:1], *WORLD, *HOST[1:], '-w', '-c', 'server/player.cpp', '-o', 'out.o']
    return {**worker(), 'server/player.cpp': '../benchmark/player.cpp'}, command, lambda d: run(command, d)


def globals_of(obj, cwd):
    return [p[-1] for p in map(str.split, run(['nm', '--defined-only', '-g', obj], cwd).splitlines()) if len(p) == 3 and p[1] == 'T']


def keep_only(cwd, source, target, keep, rename=()):
    """Join, rename and then hide all symbols except the kept ones."""
    open(f'{cwd}/keep', 'w').write(''.join(k + '\n' for k in keep))
    open(f'{cwd}/names', 'w').write(''.join(f'{a} {b}\n' for a, b in rename))
    run(['ld', '-r', '--force-group-allocation', '-o', 'grouped.o', source], cwd)
    if rename:
        run(['objcopy', '--redefine-syms=names', 'grouped.o'], cwd)
    run(['objcopy', '--keep-global-symbols=keep', 'grouped.o', target], cwd)


def place(p, flags):
    """One place. Its functions are found by name and version, and get the number of its slot."""
    def make(cwd):
        for i in p.get('includes', []):
            os.makedirs(f'{cwd}/{i}', exist_ok=True)
        cc, prefix = CLANG, f"civ{p['slot']}_"
        if 'paired' in p:
            q, role = p['paired'], f"roles/{p['slot']}"
            for side, half in (('old', 'plain'), ('new', 'market')):
                for i in q['halves'][half]:
                    os.makedirs(f'{cwd}/{i}', exist_ok=True)
                os.makedirs(f'{cwd}/{side}')
                work = f'{cwd}/{role}/{half}/source/tree/render'
                run([*cc, *flags, *(f'-I{cwd}/{i}' for i in q['halves'][half]), '-c', 'civ-city.cpp', '-o', f'{cwd}/{side}/abi.o'], work)
                names = [(n, f'two_{side}_{n}') for n in sorted(q['public'])]
                keep_only(f'{cwd}/{side}', 'abi.o', 'side.o', [b for _, b in names], names)
            run([*cc, '-std=c++17', '-march=x86-64-v3', '-O2', '-w', '-fno-exceptions', '-c', f'{role}/two.cpp', '-o', 'two.o'], cwd)
            run(['ld', '-r', '-o', 'all.o', 'two.o', 'old/side.o', 'new/side.o'], cwd)
            open(f'{cwd}/public', 'w').write(''.join(n + '\n' for n in sorted(q['public'])))
            run(['objcopy', '--keep-global-symbols=public', 'all.o', 'city.o'], cwd)
            return keep_only(cwd, 'city.o', 'out.o', q['keep'], q['rename'])
        inc = [f'-I{i}' for i in p.get('includes', [])]
        if 'units' in p:
            for u in p['units']:
                run([*cc, *u['flags'], '-c', u['unit'], '-o', u['object']], cwd)
            run(['ld', '-r', '-z', 'noexecstack', *(u['object'] for u in p['units']), '-o', 'city.o'], cwd)
        else:
            if 'generator' in p:
                g = p['generator']
                run([*cc, *flags, *inc, 'generate.cpp', '-pthread', '-o', 'generate'], cwd)
                run(['./generate'], cwd)
                table = open(f"{cwd}/{g['out']}", 'rb').read()
                with open(f"{cwd}/{g['include']}", 'w') as f:
                    for i in range(0, len(table), 64):
                        f.write('"' + ''.join(f'\\x{b:02x}' for b in table[i:i + 64]) + '"\n')
            root = p.get('build_root', '.')
            run([*cc, *flags, *(f'-I{cwd}/{i}' if root != '.' else f'-I{i}' for i in p.get('includes', [])),
                 '-c', f"{cwd}/{p['unit']}" if root != '.' else p['unit'], '-o', f'{cwd}/city.o'], f'{cwd}/{root}')
        public = {}
        for name in globals_of('city.o', cwd):
            m = re.match(r'_ZN7civcity(?:2v9|3v9g|3v10|3v11)(\d+)([A-Za-z]+)', name)
            method = m and m[2][:int(m[1])]
            if method in p['exports'] and (method != 'blocked' or 'ERKNS0_4View' in name):
                public[name] = prefix + method
        missing = set(p['exports']) - {v[len(prefix):] for v in public.values()}
        if missing:
            raise RuntimeError(f"{p['name']} lacks {sorted(missing)}")
        keep_only(cwd, 'city.o', 'out.o', public.values(), [*public.items(), *((k, prefix + v) for k, v in STORE.items())])
    return make


def scene(step):
    """The scene as one object. It is compiled in parts side by side, see scene/render/parts.hpp, and only those that a change reaches."""
    sources = {'scene-main': 'render/scene.cpp', **{f'scene-{n[:-4]}': f'parts/{n}' for n in sorted(os.listdir(f'{GAME}/scene/parts')) if n.endswith('.cpp')}}
    def part(name):
        cmd = [*SCENE, '-c', sources[name], '-o', 'out.o']
        return make_object(name, [cmd, read[name]], step[0], lambda d: run(cmd, d))
    with cf.ThreadPoolExecutor(min(SCENE_JOBS, len(sources))) as pool:
        # What the compiler reads after the preprocessor. Who reads most takes longest and goes first, so that nobody waits for it at the end.
        read = dict(zip(sources, pool.map(lambda name: run([*SCENE, '-E', '-P', sources[name]], f'{GAME}/scene'), sources)))
        made = {name: path for name, path, _ in pool.map(part, sorted(sources, key=lambda name: -len(read[name])))}
    paths = [made[name] for name in sources]
    def join(d):
        run(['ld', '-r', '-z', 'noexecstack', '-o', 'raw.o', *paths], d)
        run(['objcopy', '--redefine-syms=scene.names', 'raw.o', 'out.o'], d)
    names = {'scene.names': 'scene/scene.names'}
    return make_object('scene', [list(map(os.path.basename, paths)), open(f"{GAME}/scene/scene.names").read()], names, join)


def steps():
    """{name: (files, commands as text, function)}"""
    s = {}
    # As one unit, for whoever translates it. build() makes the same from its parts.
    whole = [*SCENE, '-DPART_ALL', '-c', 'render/scene.cpp', '-o', 'raw.o']
    s['scene'] = tree('scene'), whole, lambda d: (run(whole, d), run(['objcopy', '--redefine-syms=scene.names', 'raw.o', 'out.o'], d))
    entry = [*HOST[:1], *WORLD, *HOST[1:], '-w', '-c', 'server/main.cpp', '-o', 'out.o']
    s['entry'] = worker(), entry, lambda d: run(entry, d)
    draw = [*HOST[:1], *WORLD, *HOST[1:], '-w', '-c', 'server/draw.cpp', '-o', 'out.o']
    s['draw'] = worker(), draw, lambda d: run(draw, d)
    deal = [*GNU, '-std=c++20', '-O2', '-march=x86-64-v4', '-Wall', '-Wextra', 'stream/deal.cpp', '-o', 'out.o', '-lx264', '-l:libjpeg.a', '-pthread']
    s['deal'] = {**tree('stream', 'stream'), **tree('worker/server', 'worker/server'), 'worker/core.h': 'worker/core.h'}, deal, lambda d: run(deal, d)
    # The scene's own ground, so that players stand on what the picture shows. -I/usr/include/node: the headers of the system's Node.
    land = [*GNU, '-std=c++20', '-I/usr/include/node', '-I.', '-Irender', '-Ikit/civ/history/shared6', '-Ikit', '-march=x86-64-v4', '-DWITH_DUNES', '-DWITH_CRATERS', '-DPART_ALL',
            *EXACT, '-O1', '-fPIC', '-fvisibility=hidden', '-fvisibility-inlines-hidden', '-fno-gnu-unique', '-Wl,-Bsymbolic-functions', '-w',
            '-shared', 'land/land-node.cpp', '-o', 'out.o']
    s['land'] = {**tree('scene'), **tree('land', 'land')}, land, lambda d: run(land, d)
    # The running world. Exact and without the newest instructions, so that two VMs of any kind work out the same states.
    for n in SIM: # contract=off: built this way, a town is after ten days, to the byte, where the town of the old game is
        sim = ['g++', '-std=c++20', '-O3', '-march=x86-64-v3', '-ffp-contract=off', '-fopenmp', '-w', f'sim/{n}.cpp', '-o', 'out.o']
        s['sim-' + n] = tree('sim/src'), sim, lambda d, sim=sim: run(sim, d)
    traffic = [*HOST, '-w', '-Ilines-1', '-Istructure', '-c', 'render/traffic-draw.cpp', '-o', 'out.o']
    s['traffic'] = {**tree('traffic'), 'core.h': 'scene/core.h', 'render/civ-lampvalue.hpp': 'scene/render/civ-lampvalue.hpp',
                    'render/footprint.hpp': 'scene/render/footprint.hpp',
                    'lines-1/cylinder-projection.hpp': 'scene/render/cylinder-projection.hpp',
                    'render/screen-size.hpp': 'scene/render/screen-size.hpp', 'render/traffic.hpp': 'scene/render/traffic.hpp'}, traffic, lambda d: run(traffic, d)
    cable = [*CLANG, '-std=c++17', *EXACT, '-march=x86-64-v3', '-w', '-O2', '-pthread', '-Isrc', '-Ikit/civ/structure', '-Ikit/civ/history/shared6',
             '-Ikit/civ/worlds/engine', '-Ikit/civ/fleet/engine', '-Ikit', '-c', 'src/civ-cable.cpp', '-o', 'raw.o']

    def make_cable(d):
        run(cable, d)
        keep_only(d, 'raw.o', 'out.o', [n for n in globals_of('raw.o', d) if n.startswith('_ZN5cable2v1')])
    s['cable'] = tree('cable'), cable, make_cable
    t = load('places/places.json')
    for c in t['controls']:
        cmd = [*CLANG, *c['flags'], '-c', c['source'], '-o', 'out.o']
        s['places-' + c['source'][:-4]] = load('places/controls/files.json'), cmd, lambda d, cmd=cmd: run(cmd, d)
    for p in t['places']:
        files = load(f"places/{p['folder']}/files.json")
        if 'paired' in p:
            files = {k: v for k, v in files.items() if not k.startswith('roles/') or k.startswith(f"roles/{p['slot']}/")}
        flags = p.get('flags', t['flags'])
        s[p['name']] = files, [CLANG, p, flags], place(p, flags)
    s['core'] = tree('core'), ['rattle'], make_core
    return s


def make_core(d):
    """The part written in Rattle. out.o holds what the C++ side needs, out.rto goes into the last link."""
    r = f'{RATTLE}/stage2/rattle'
    for n in ('core', 'std'):
        shutil.copy(f'{RATTLE}/stage3/{n}.interface', f'{d}/{n}.rti')
        shutil.copy(f'{RATTLE}/stage3/{n}.codegen-interface', f'{d}/{n}.rtc')
    libs = ('core', 'os', 'access', 'global', 'alloc', 'heap', 'std')
    for n in libs:
        shutil.copy(f'{RATTLE}/stage3/{n}.bodies', f'{d}/{n}.rtb')
    run([r, 'bodies', '--crate-name', 'worker', '--threads', '1', '--output', 'worker.rtb', '--interface', 'core.rti', '--interface', 'std.rti',
         '--codegen-interface', 'core.rtc', '--codegen-interface', 'std.rtc', '--export-output', 'worker.rtg', 'src/main.rt'], d)
    # Any number of threads gives the same bytes: 10 minutes on one, 70 s on 16.
    run([r, 'object', '--crate-name', 'worker', '--threads', os.cpu_count() or 1, '--output', 'out.rto', 'worker.rtb', *(f'{n}.rtb' for n in libs), '-O3', '--whole-program'], d)
    run([r, 'imports', '--crate-name', 'worker', '--threads', '1', '--output', 'out.o', 'out.rto'], d)


def build(name, step):
    if name == 'scene':
        began = time.time()
        _, target, took = scene(step)
        return name, target, took and time.time() - began
    files, command, make = step
    inputs = []
    for k in sorted(files):
        with open(f'{GAME}/{files[k]}', 'rb') as f:
            inputs.append(f'{k}\0'.encode() + hashlib.sha256(f.read()).digest())
    return make_object(name, command, files, make, inputs)


def make_object(name, command, files, make, inputs=()):
    """The object, from an earlier build if command and inputs are the same."""
    h = hashlib.sha256(json.dumps(command, sort_keys=True).encode())
    for x in inputs:
        h.update(x)
    target = f'{OUT}/objects/{name}-{h.hexdigest()[:24]}.o'
    if os.path.exists(target):
        os.utime(target)
        return name, target, 0
    with ROOM, tempfile.TemporaryDirectory(dir=f'{OUT}/work') as d:
        began = time.time()
        for k, v in files.items():
            os.makedirs(os.path.dirname(f'{d}/{k}'), exist_ok=True)
            shutil.copyfile(f'{GAME}/{v}', f'{d}/{k}')
        make(d)
        if os.path.exists(f'{d}/out.rto'):
            shutil.move(f'{d}/out.rto', target[:-2] + '.rto')
        shutil.move(f'{d}/out.o', target)
    return name, target, time.time() - began


def link(objects, order, entry, target):
    first = [objects[entry], objects['scene'], *(objects[n] for n in order), objects['cable'], objects['traffic'], objects['core']]
    os.makedirs(f'{OUT}/link', exist_ok=True)
    run([*HOST, '-pie', '-Wl,--no-relax', '-Wl,-z,noexecstack', '-Wl,--build-id=none', *first, '-pthread',
         '-lssl', '-lcrypto', '-lyuv', '-ljpeg', '-o', 'host.image'], f'{OUT}/link')
    run([f'{RATTLE}/stage2/rattle', 'link', '--crate-name', 'worker', '--threads', '1', '--output', 'worker', '--unproved', '--image', 'host.image',
         objects['core'][:-2] + '.rto', '--stack-size', '33554432'], f'{OUT}/link')
    os.chmod(f'{OUT}/link/worker', 0o755)
    os.replace(f'{OUT}/link/worker', f'{OUT}/{target}')


def main():
    global ROOM
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('names', nargs='*')
    a.add_argument('--list', action='store_true')
    a.add_argument('--jobs', type=int, default=JOBS)
    a = a.parse_args()
    ROOM = threading.BoundedSemaphore(a.jobs)
    s = steps()
    if a.list:
        return print('\n'.join(s))
    if os.path.exists(os.path.expanduser('~/cpuw/machines.json')):
        sys.exit('This VM watches over the players. Two builds at once took all its memory. Build on another one, see platform/deploy/README.md')
    unknown = set(a.names) - set(s)
    if unknown:
        sys.exit(f"Unknown: {', '.join(sorted(unknown))}. See game/build.py --list")
    for d in ('objects', 'work'):
        os.makedirs(f'{OUT}/{d}', exist_ok=True)
    began, objects, failed = time.time(), {}, 0
    # The slowest first, so that no processor waits for one long job at the end.
    wanted = sorted(a.names or s, key=lambda n: (n not in ('scene', 'core'), -len(s[n][0])))
    with cf.ThreadPoolExecutor(a.jobs) as pool:
        for job in cf.as_completed([pool.submit(build, n, s[n]) for n in wanted]):
            try:
                name, path, took = job.result()
                objects[name] = path
                if took:
                    print(f'{name}  {took:.0f} s', flush=True)
            except Exception as e:
                failed += 1
                print(f'FAILED  {e}', file=sys.stderr, flush=True)
    if failed:
        sys.exit(f'{failed} objects failed')
    for name, target in (('deal', 'deal'), ('land', 'land.node'), *((f'sim-{n}', n) for n in SIM)):
        if name in objects: # a new file each time: the old one may be in use
            shutil.copy(objects[name], f'{OUT}/{target}.new')
            os.replace(f'{OUT}/{target}.new', f'{OUT}/{target}')
    if not a.names:
        t = load('places/places.json')
        order = [p['name'] for p in t['places']] + ['places-' + c['source'][:-4] for c in t['controls']]
        for entry, target in (('entry', 'worker'), ('draw', 'draw')):
            link(objects, order, entry, target)
            print(f'{OUT}/{target}')
    print(f'{len(objects)} objects, {time.time() - began:.0f} s')


if __name__ == '__main__':
    main()
