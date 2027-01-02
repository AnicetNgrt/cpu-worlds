#!/usr/bin/env python3
"""Draws the views of flights/views.json, on which a drawing program once crashed or hung, with a version's finished player.
views.py PROGRAM DATA   says of each view how it ended. PROGRAM is the folder with `player` and its worker.json, DATA what a benchmark VM keeps in ~/bench-data.
                        Ends with 1 if one did not end as it must: drawn, or refused if it is `without` some of its numbers
views.py --track FILE   only writes the views as one track, for a player that runs already: `FILE each`, see player.cpp
A view that crashes or hangs ends the player. The next player goes on with the view after it, so each fault costs one more start."""
import json, math, os, re, resource, signal, struct, subprocess, sys, tempfile

WORLDS = (-17, -10, 36, 10), (24, 6, 69, 16), (-5, 3, 24, 1.42), (55, -22, -48, 14), (-68, 24, -24, 11)  # middle and radius in 1000 km, as in game/scene/core.h
TIME = 945601  # seconds of the world, for all views
FIELDS = {'tanHalf': (12, 1), 'pos': (16, 3), 'forward': (28, 3), 'right': (40, 3), 'up': (52, 3)}  # floats of struct Camera: where, how many
EYE = 712  # three doubles: the place beside the middle of the world


def cross(a, b):
    return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]


def unit(a):
    return [v / math.hypot(*a) for v in a]


def camera(view):
    *middle, radius = WORLDS[view['world']]
    lat, lon, down = map(math.radians, (*view['at'], view['down']))
    out = [math.cos(lat) * math.cos(lon), math.sin(lat), math.cos(lat) * math.sin(lon)]
    ahead = unit(cross([1, 0, 0] if abs(out[1]) > .95 else [0, 1, 0], out))
    forward = unit([a * math.cos(down) - o * math.sin(down) for a, o in zip(ahead, out)])
    right = unit(cross(ahead if abs(math.sin(down)) > .999 else out, forward))  # straight down, `out` has no side
    eye = [(radius + view['metres'] * 1e-6) * o for o in out]
    c = bytearray(736)
    struct.pack_into('<iif', c, 0, 1920, 1080, TIME)
    for name, value in {'tanHalf': [.55], 'pos': [m + e for m, e in zip(middle, eye)], 'forward': forward, 'right': right, 'up': cross(forward, right)}.items():
        at, n = FIELDS[name]
        struct.pack_into(f'<{n}f', c, at, *([math.nan] * n if name in view.get('without', ()) else value))
    struct.pack_into('<i', c, 708, view['world'])
    struct.pack_into('<3d', c, EYE, *([math.nan] * 3 if 'eye' in view.get('without', ()) else eye))
    return bytes(c)


def track(views, file):
    with open(file, 'wb') as f:
        f.write(b''.join(map(camera, views)))


def draw(views, program, data):
    """How each view ended, in their order."""
    ends = []
    with open(f'{program}/worker.json') as f:
        settings = {k: v.replace('{game}', f'{data}/data').replace('{cache}', f'{data}/cache') for k, v in json.load(f).items()}
    index = settings['PERI_CIV_PLACES']  # without towns the player is ready in a minute, and no town is seen from these heights
    settings |= {'PERI_CIV_PLACES': f'{os.path.dirname(index)}/no-towns.txt', 'PERI_CIV_PREPAREFIRST': '', 'LC_ALL': 'C', 'PERI_SKY_CACHE': f'{data}/cache', 'PERI_PLACE_FOLDER': f'{data}/world'}  # as in worker.py
    with open(index) as all, open(settings['PERI_CIV_PLACES'], 'w') as none:
        none.writelines(line for line in all if line.split()[0] != 'place')
    while len(ends) < len(views):
        with tempfile.TemporaryDirectory() as folder:
            track(views[len(ends):], f'{folder}/views')
            ran = subprocess.run([f'{program}/player', f'{data}/world'], input=f'{folder}/views each\n', capture_output=True, text=True, errors='replace',
                                 env={**os.environ, **settings},
                                 preexec_fn=lambda: resource.setrlimit(resource.RLIMIT_STACK, (64 << 20, resource.getrlimit(resource.RLIMIT_STACK)[1])))
        said = re.findall(r'^VIEW \d+ (drawn|refused)', ran.stderr, re.M)
        ends += said
        if len(ends) == len(views):
            break
        if 'PLAYER ready' not in ran.stderr or not ran.returncode:
            sys.exit(f'The player did not fly the views: {ran.stdout[-300:]}{ran.stderr[-300:]}')
        fault = re.search(r'"error":"(a view .*), picture', ran.stdout)
        ends.append(fault[1] if fault else 'not back in time' if ran.returncode == -signal.SIGALRM else f'crashed ({signal.Signals(-ran.returncode).name if ran.returncode < 0 else ran.returncode})')
        sys.stderr.writelines(line + '\n' for line in re.findall(r'^PLAYER (?:died|thread).*', ran.stderr, re.M))
    return ends


if __name__ == '__main__':
    with open(f'{os.path.dirname(os.path.abspath(__file__))}/flights/views.json') as f:
        views = json.load(f)
    if sys.argv[1] == '--track':
        track(views, sys.argv[2])
        sys.exit()
    wrong = 0
    for view, end in zip(views, draw(views, os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]))):
        must = 'refused' if 'without' in view else 'drawn'
        wrong += end != must
        print(f"{'ok   ' if end == must else 'FAULT'} {end}: {view['why']}")
    sys.exit(wrong > 0)
