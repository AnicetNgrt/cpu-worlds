"""What `seat` and `check` share: the programs of a town, its settings, its folder."""
import hashlib, os, re, subprocess, sys, threading
SEAT = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [f'{SEAT}/../..', f'{SEAT}/../../draw']
import build as b
import draw

BODY = ['pelagos', 'auster', 'cinder', 'vesper', 'glacia']
TOWNS = {p['name']: p for p in b.load('places/places.json')['places'] if 'unit' in p}
FLAGS = b.load('places/places.json')['flags']


def begin():
    b.ROOM = threading.BoundedSemaphore(b.JOBS)
    for d in ('objects', 'work'):
        os.makedirs(f'{b.OUT}/{d}', exist_ok=True)


def compiled(name, command, files, how):
    inputs = []
    for k in sorted(files):
        with open(f'{b.GAME}/{files[k]}', 'rb') as f:
            inputs.append(f'{k}\0'.encode() + hashlib.sha256(f.read()).digest())
    return b.make_object(name, command, files, how, inputs)[1]


def ground():
    """The live land as one function."""
    files = {**b.tree('scene'), 'ground.cpp': 'places/seat/ground.cpp'}
    command = [*b.GNU, '-std=c++20', '-I.', '-Irender', '-Ikit/civ/history/shared6', '-Ikit', '-march=x86-64-v4', '-DWITH_DUNES', '-DWITH_CRATERS', '-DPART_ALL', *b.EXACT, '-O1', '-w', '-c', 'ground.cpp', '-o', 'raw.o']

    def make(d):  # the scene has kits of its own under the same names as the town's: only the two functions may be seen
        b.run(command, d)
        b.keep_only(d, 'raw.o', 'out.o', ['_ZN7civcity10landHeightEiddd', '_ZN7civcity9landFloorEiddd'])
    return compiled('seat-ground', command + ['alone'], files, make)


def town(name):
    """The town's own unit with town.cpp around it."""
    p = TOWNS[name]
    files, unit = dict(b.load(f"places/{p['folder']}/files.json")), os.path.normpath(p['unit'])
    includes = p.get('includes', [])
    if 'paired' in p:  # two towns in one object, a setting says which
        half = 'market' if own_settings(folder(name)).get('PERI_CIV_MARKET') == '1' else 'plain'
        unit, includes = f"roles/{p['slot']}/{half}/source/tree/render/civ-city.cpp", p['paired']['halves'][half]
    files |= {f'{os.path.dirname(unit)}/{own}': f'places/seat/{ours}' for own, ours in (('seat-town.cpp', 'town.cpp'), ('seat.hpp', 'seat.hpp'), ('terraces.hpp', 'terraces.hpp'))}
    flags = [f for f in p.get('flags', FLAGS) if not re.match('-O', f)]
    command = [*b.CLANG, *flags, '-O1', f'-DUNIT="{os.path.basename(unit)}"', *(f'-I{i}' for i in includes), '-c', os.path.dirname(unit) + '/seat-town.cpp', '-o', 'out.o']

    def make(d):
        for i in includes:
            os.makedirs(f'{d}/{i}', exist_ok=True)
        b.run(command, d)
    return compiled(f'seat-{name}', command, files, make)


def maker():
    command = [*b.GNU, '-std=c++17', '-O2', '-c', 'make.cpp', '-o', 'out.o']
    return compiled('seat-make', command, {'make.cpp': 'places/seat/make.cpp'}, lambda d: b.run(command, d))


def linked(name, *objects):
    exe = f'{b.OUT}/{name}'
    b.run([*b.GNU, '-pthread', '-no-pie', *objects, '-Wl,--unresolved-symbols=ignore-all', '-lgomp', '-o', exe], b.OUT)
    return exe


def settings(kind):
    r = object.__new__(draw.Renderer)
    r.game, r.cache = b.GAME, os.path.expanduser('~/.cache/cpuw-draw')
    return r.settings(kind)


def folder(name):
    """Where the live data of a place lies, from the renderer's list of places."""
    return folder_of(settings('worker')['PERI_CIV_PLACES'], name)


def folder_of(index, name):
    with open(index, encoding='utf-8') as f:
        for kind, n, path, *_ in map(str.split, f):
            if kind == 'place' and n == name:
                return os.path.realpath(f'{os.path.dirname(index)}/{path}')
    raise KeyError(name)


def own_settings(place):
    with open(place + '/settings.txt', encoding='utf-8') as f:
        return dict(line.strip().split('=', 1) for line in f if '=' in line)


def environment(place):
    return {'PATH': os.environ['PATH'], 'HOME': os.environ['HOME'], 'LC_ALL': 'C', **settings('worker'), **{k: v.replace('@', place) for k, v in own_settings(place).items()}}
