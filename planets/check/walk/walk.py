#!/usr/bin/env python3
"""Goes through all places on foot and by picture, and says for each: better, same or worse than the version before. On a VM, see README.md.
walk.py build GAME BUILD              the ground for the feet and the program that draws and measures, from the folder game/ of a version into the folder BUILD
walk.py run GAME BUILD OUT [PLACE...] [--large]     the walk: OUT/table.json and a small picture for every second stretch. --large: six pictures of 1920 x 1080 for each place too
walk.py compare BEFORE AFTER          two OUT folders. Ends with 1 if a place is worse
walk.py show OUT [PLACE...]           what is wrong in one version, worst place first"""
import concurrent.futures as cf, json, math, os, pathlib, shutil, subprocess, sys, tempfile, threading, time
HERE = pathlib.Path(__file__).resolve().parent; TOP = HERE.parents[2]
DATA = pathlib.Path(os.environ.get('CPUW_DATA', '~/cpuw-data')).expanduser()
CORE = pathlib.Path('~/real/image/in').expanduser()
RADIUS = [10e6, 16e6, 1.42e6, 14e6, 11e6]
WALKERS, DRAWERS = 4, 3  # processes: a gateway takes 4 GB, a renderer 5 to 8


def say(*a): print(time.strftime('%H:%M:%S', time.gmtime()), *a, flush=True)


def build(game, out):
    game, out = pathlib.Path(game).resolve(), pathlib.Path(out).resolve(); os.environ['CPUW_BUILD'] = str(out); sys.path.insert(0, str(game))
    import build as b
    b.ROOM = threading.BoundedSemaphore(b.JOBS)
    for d in ('objects', 'work'): os.makedirs(out / d, exist_ok=True)
    command = [*b.HOST[:1], *b.WORLD, *b.HOST[1:], '-w', '-c', 'server/look.cpp', '-o', 'out.o']; near = 'scene/render/between-target.hpp'
    files = {**b.worker(), 'server/look.cpp': os.path.relpath(HERE / 'look.cpp', game), near: near}; steps = {n: s for n, s in b.steps().items() if n not in ('entry', 'draw', 'join', 'deal', 'core')}; steps['look'] = files, command, lambda d: b.run(command, d)
    if os.path.exists(b.RATTLE): steps['core'] = b.steps()['core']
    with cf.ThreadPoolExecutor(b.JOBS) as pool: made = {name: path for name, path, _ in (j.result() for j in [pool.submit(b.build, n, steps[n]) for n in sorted(steps, key=lambda n: (n not in ('scene', 'core'), -len(steps[n][0])))])}
    shutil.copy(made['land'], out / 'land.node'); t = b.load('places/places.json'); order = [p['name'] for p in t['places']] + ['places-' + c['source'][:-4] for c in t['controls']]
    if 'core' in made: b.link(made, order, 'look', 'look')
    else:  # no Rattle compiler here: the core as it is in the kit
        with tempfile.TemporaryDirectory() as d:
            b.run([*b.HOST, '-pie', '-Wl,--no-relax', '-Wl,-z,noexecstack', '-Wl,--build-id=none', made['look'], made['scene'], *(made[n] for n in order), made['cable'], made['traffic'], CORE / 'worker.imports.o', '-pthread', '-lssl', '-lcrypto', '-lyuv', '-ljpeg', '-o', 'host.image'], d)
            b.run([CORE / 'rattle', 'link', '--crate-name', 'worker', '--threads', '1', '--output', 'worker', '--unproved', '--image', 'host.image', CORE / 'worker.rto', '--stack-size', '33554432'], d); shutil.move(f'{d}/worker', out / 'look')
    say('built', out / 'look')


def feet_folder(game, build, folder):  # the gateway's code with its compiled parts beside it
    for n in ('server', 'settings'): shutil.copytree(game / n, folder / n, symlinks=False)
    shutil.copy(game / 'config.json', folder); shutil.copy(build / 'land.node', folder / 'server')
    for f in (DATA / 'server').iterdir():
        if not (folder / 'server' / f.name).exists(): os.symlink(f.resolve(), folder / 'server' / f.name)
    settings = {k: str(v).replace('{game}', str(DATA)) for k, v in json.loads((folder / 'settings/gateway.json').read_text()).items()}; cities = json.loads((folder / 'config.json').read_text())['cities']
    return {'PATH': os.environ['PATH'], 'HOME': os.environ['HOME'], **settings, 'PERI_SITES': ','.join(cities), 'PERI_CURVE_INLINE': '1', 'GAME': str(folder)}, cities + settings['PERI_MENU_MORE'].split(',')


def walkers(mode, places, env, out):
    """Hands the places to a few gateways, one after the other. Returns those that failed."""
    todo, lost, lock = list(places), [], threading.Lock()
    def work(k):
        log = open(out / f'{mode}-{k}.log', 'w'); p = None
        while True:
            with lock: name = todo.pop(0) if todo else None
            if name is None: break
            if p is None or p.poll() is not None: p = subprocess.Popen(['node', HERE / 'walk.mjs', mode, out], cwd=DATA, env=env, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=log, text=True, bufsize=1)
            limit = threading.Timer(150, p.kill); limit.start(); p.stdin.write(name + '\n')
            if not any(line == f'DONE {name}\n' for line in iter(p.stdout.readline, '')): lost.append(name)
            limit.cancel()
        if p and p.poll() is None: p.stdin.close(); p.wait()
    with cf.ThreadPoolExecutor(WALKERS) as pool: list(pool.map(work, range(min(WALKERS, len(todo)))))
    return lost


def points(np, camera, far, count):
    """Floors that the picture shows within 40 m, on the walker's own level: where they are, in metres from the planet's middle."""
    c = json.loads(camera.read_text()); w, h = c['w'], c['h']; away = np.fromfile(far, 'f4').reshape(h, w).astype(float); k = c['tanHalf'] * 2 / h
    f, r, u = (np.array(c[n]) for n in ('forward', 'right', 'up')); x, y = np.meshgrid(np.arange(w) + .5 - w / 2, h / 2 - np.arange(h) - .5); d = f + r * (x * k)[..., None] + u * (y * k)[..., None]
    d /= np.linalg.norm(d, axis=2, keepdims=True); at = d * np.minimum(away, 1e4)[..., None]; eye = (np.array(c['pos']) - np.array(CENTRE[c['near']])) * 1e6; up = eye / np.linalg.norm(eye); under = at @ up
    good = (under < -1.2) & (under > -4.5) & (away < 40); good[:4] = good[-4:] = False; good[:, :4] = good[:, -4:] = False
    for s in (1, 4):  # level, and a piece of floor rather than the top of a crate: the pixels round it lie in the same plane
        left, right, above, below = (np.roll(at, m, a) for m, a in ((s, 1), (-s, 1), (s, 0), (-s, 0))); n = np.cross(right - left, below - above); n /= np.linalg.norm(n, axis=2, keepdims=True) + 1e-12
        good &= abs(n @ up) > .9
        for q in (left, right, above, below): good &= abs(((q - at) * n).sum(2)) < .06 + .01 * away
    pick = np.random.default_rng(5).permutation(np.flatnonzero(good))[:count]
    return eye + at.reshape(-1, 3)[pick]


SMALL = 'step', 'foot', 'shor', 'trun', 'view'  # these pictures come with distances
CENTRE = [(-17, -10, 36), (24, 6, 69), (-5, 3, 24), (55, -22, -48), (-68, 24, -24)]


def shore(np, folder, lines):
    """Lines from the sea inland: on how many plants stand where waves reach (under 1 m over the sea, or within 3 m of the water and under 4 m), how many metres of bare beach lie before the first plants, how many metres rise less than 1 m over the sea, and how much of the last 10 m of water is foam."""
    from PIL import Image
    green, bare, low, foam = 0, [], [], []
    for k, l in enumerate(lines):
        f = folder / f'shore-{k:02d}.json'
        if not f.with_suffix('.f32').exists(): continue
        c = json.loads(f.read_text()); w, h = c['w'], c['h']; q = c['tanHalf'] * 2 / h; away = np.fromfile(f.with_suffix('.f32'), 'f4').reshape(h, w, 1).astype(float); x, y = np.meshgrid(np.arange(w) + .5 - w / 2, h / 2 - np.arange(h) - .5)
        d = np.array(c['forward']) + np.array(c['right']) * (x * q)[..., None] + np.array(c['up']) * (y * q)[..., None]; at = (np.array(c['pos']) - np.array(CENTRE[0])) * 1e6 + d / np.linalg.norm(d, axis=2, keepdims=True) * away
        high, far = np.linalg.norm(at, axis=2) - 1e7 - 7790, (at - np.array(l['line'])) @ np.array(l['inland']); r, g, b = np.moveaxis(np.asarray(Image.open(f.with_suffix('.png')).convert('RGB'), float), 2, 0)
        plant = (2 * g - r - b > .05 * (r + g + b)) & (g > 1.15 * b); reach = (far > 0) & (far < 15) & (high < 1) | (far > 0) & (far < 3) & (high < 4); green += bool(reach.any() and plant[reach].mean() > .1)
        steps = [(far >= m / 2) & (far < m / 2 + .5) for m in range(56)]; bare.append(next((m / 2 for m, s in enumerate(steps) if s.any() and plant[s].mean() > .3), 28)); low.append(next((m / 2 for m, s in enumerate(steps) if s.any() and np.median(high[s]) > 1), 28))
        foam.append(100 * float((np.minimum(np.minimum(r, g), b)[far < 0] > 140).mean()))
    return {'lines': len(bare), 'green': green} | {k: round(float(np.median(v)), 1) if v else 0 for k, v in (('beach', bare), ('low', low), ('foam', foam))}


def trunks(np, folder, t):
    """Of the trunks that stop a body: how many the picture does not show, and which of those it shows stand in a street, a wall or a doorway."""
    lost, strays = [], []
    for k, q in enumerate(t['seen']):
        f = folder / f'trunk-{k:02d}.f32'
        if not f.exists(): continue
        away = np.fromfile(f, 'f4').reshape(64, 64)[8:40]
        if ((away > 4.2) & (away < 5.4)).any(1).mean() > .5: strays += [q] if q['stray'] else []
        elif np.median(away) > 4.2: lost.append(q)
    return {'all': t['all'], 'looked': len(t['seen']), 'invisible': len(lost), 'strays': len(strays), 'worst': (strays + lost)[:5]}


def views(np, folder, list_):
    """Of all spots where players arrive: those under the ground, and those with something within 3 m on a tenth of the view."""
    shut = [q | {'near': round(near)} for k, q in enumerate(list_) if (f := folder / f'view-{k:03d}.f32').exists() and ((near := 100 * float((np.fromfile(f, 'f4') < 3).mean())) > 10 or (q['over'] or 9) < 1)]
    return {'all': len(list_), 'shut': len(shut), 'worst': sorted(shut, key=lambda q: -q['near'])[:8]}


def pictures(places, game, build, out, large):
    """Draws the cameras of these places with one renderer."""
    sys.path.insert(0, str(TOP / 'game/draw')); import draw
    names = [(p, c) for p in places for c in json.loads((out / f'{p}.json').read_text())['cameras'] if large or c[:4] in SMALL]; work = pathlib.Path(tempfile.mkdtemp()); short = {f'c{i}': n for i, n in enumerate(names)}
    sys.stderr = open(out / f'draw-{places[0]}.log', 'w')
    (work / 'views').write_text(''.join(f'{s} camera {out / p / c}.json\n' for s, (p, c) in short.items())); r = draw.Renderer(work / 'views', work / 'errors', max(4, os.cpu_count() // DRAWERS), str(build / 'look'), str(game)); r.ready(); bad = []
    for s, (p, c) in short.items():
        r.program.stdin.write(f'{s} {work}/a.ppm {out / p / c}.f32\n'); a = r.answer()
        if a.get('ok') and c[:4] in ('foot', 'trun'): pass
        elif a.get('ok'): draw.png(f'{work}/a.ppm', f'{out / p / c}.png')
        else: bad.append(f'{p}/{c}')
        if c[:4] not in SMALL: (out / p / f'{c}.f32').unlink(missing_ok=True)
    r.close(); shutil.rmtree(work); return bad


def run(game, build_, out, places, large):
    import numpy as np
    game, build_, out = (pathlib.Path(p).resolve() for p in (game, build_, out)); out.mkdir(parents=True, exist_ok=True); began = time.time()
    with tempfile.TemporaryDirectory() as t:
        env, all_ = feet_folder(game, build_, pathlib.Path(t)); places = places or all_; lost = walkers('plan', places, env, out); places = [p for p in places if p not in lost]; say(f'walked through {len(places)} places, {time.time() - began:.0f} s. Without an answer: {" ".join(lost) or "none"}')
        with cf.ProcessPoolExecutor(DRAWERS) as pool: bad = sum((j.result() for j in [pool.submit(pictures, places[k::DRAWERS], game, build_, out, large) for k in range(min(DRAWERS, len(places)))]), [])
        say(f'drawn, {time.time() - began:.0f} s. Not drawn: {" ".join(bad) or "none"}'); seen = {}
        for p in places:
            found = [(c, points(np, c, c.with_suffix('.f32'), 20)) for c in sorted((out / p).glob('step-*.json')) if c.with_suffix('.f32').exists()]; at = np.concatenate([a for _, a in found] or [np.zeros((0, 3))])
            if len(at): at.astype('f8').tofile(out / f'{p}.points'); seen[p] = [c.stem for c, a in found for _ in a]
        lost += walkers('feet', list(seen), env, out)
    table = {}
    for p in places:
        d = json.loads((out / f'{p}.json').read_text()); f = out / f'{p}.floors'
        if p in seen and f.exists():
            gap = np.fromfile(f, 'f8'); known = ~np.isnan(gap); g = gap[known]; off = abs(g) > .3; where = np.array(seen[p])[known]; top = max(set(where[off]), key=list(where[off]).count) if off.any() else None
            d['feet'] = {'points': int(known.sum()), 'off': int(off.sum()), 'over': int((g > .3).sum()), 'under': int((g < -.3).sum()), 'middle': round(float(np.median(abs(g))), 3) if len(g) else None, 'picture': top}
        d['soles'] = [] # straight down from the eye: metres to what the picture shows, less metres to what carries him. On foot and not over water only
        for k, x in enumerate(d['steps']):
            f = out / p / f'foot-{k:02d}.f32'
            if f.exists() and x['carried'] < 4 and not x['wet']: d['soles'].append([k, round(float(np.median(np.fromfile(f, 'f4'))) - x['carried'], 2)])
        if d.get('shore'): d['shore'] = shore(np, out / p, d['shore'])
        if d.get('views'): d['views'] = views(np, out / p, d['views'])
        if d.get('trunks'): d['trunks'] = trunks(np, out / p, d['trunks'])
        table[p] = {k: v for k, v in d.items() if k != 'cameras'} | {'faults': faults(d)}
    (out / 'table.json').write_text(json.dumps({'places': table, 'lost': lost, 'seconds': round(time.time() - began)}, indent=1)); say(f'{len(table)} places in {time.time() - began:.0f} s')


# What can be wrong, in the order in which a player meets it: how bad one unit is, what a change must exceed to count, and the words for it
KINDS = {
    'inside': (30, 0, '{:.0f} menu spots lie inside something or have no way out'), 'height': (20, 0, '{:.0f} menu spots have no room for a body or hang in the air'), 'stuck': (12, 1, 'stuck on {:.0f} of 20 stretches'),
    'air': (12, 1, 'stands on nothing that the picture shows after {:.0f} of 20 stretches'), 'deep': (8, 1, 'stands more than 0.3 m inside what the picture shows after {:.0f} of 20 stretches'), 'fell': (15, 0, 'under the ground on {:.0f} of 20 stretches'), 'feet': (.6, 8, 'feet and picture more than 0.3 m apart at {:.0f}% of the points'), 'floating': (1.5, 1, '{:.1f}% of the houses stand in the air'),
    'buried': (1.5, 1, '{:.1f}% of the houses have ground over the door on all sides'), 'gap': (1.5, 1, 'under {:.1f}% of the built ground there is a gap too low to stand in'), 'flooded': (3, .5, 'water inside {:.1f}% of the built ground'),
    'sunk': (1, 1, '{:.1f}% of the paving under water'), 'covered': (.5, 2, '{:.1f}% of the paving under the ground'), 'steep': (.4, 2, '{:.1f}% of the paving steeper than 20 degrees'), 'nothing': (.8, 1, '{:.1f}% of the paving is a bridge over level dry ground'),
    'doorlow': (1.5, 1, '{:.1f}% of the doors have ground over the threshold'), 'doorhigh': (1.5, 1, '{:.1f}% of the doors open over a drop'), 'doorshut': (1, 1, '{:.1f}% of the doors have no room for a body before them'),
    'stairair': (1.5, 1, '{:.1f}% of the flights of stairs end in the air'), 'stairlow': (1.5, 1, '{:.1f}% of the flights of stairs end in the ground'), 'stairsteep': (.4, 1, '{:.1f}% of the flights of stairs steeper than 35 degrees'),
    'pad': (4, 0, '{:.0f} landing pads off the ground, on a slope or under a roof'), 'berth': (4, 0, '{:.0f} berths on dry land or out of reach of a quay'),
    'shut': (15, 0, '{:.0f} arrival spots under the ground or with something right before the eye'),
    'strays': (12, 1, 'wild trees in streets, walls or doorways: {:.0f}'), 'invisible': (4, 1, 'trunks that stop a body and are not in the picture: {:.0f} of up to 16'),
    'waves': (.3, 15, 'plants where waves reach on {:.0f}% of the lines across the shore'),
    'dry': (15, 0, 'a town at the water without water at its quays')}
NEW = {'shut': 'views', 'waves': 'shore', 'strays': 'trunks', 'invisible': 'trunks'}  # an older walk may not have looked
HARBOURS = {'harbour-tropic', 'coast-town', 'ocean-capital'}


def faults(d):
    part = lambda a, b: round(100 * a / b, 1) if b else 0; spots, steps, s, c, h = d['spots'], d['steps'], d.get('streets') or {}, d.get('columns') or {}, d.get('houses') or {}; land = not d['floats']; door, stair, pad, berth = (d.get(k) or {} for k in ('doors', 'stairs', 'pads', 'berths')); h = h if h.get('all', 0) >= 20 else {}
    f = {'air': sum(v > .3 for _, v in d['soles']), 'deep': sum(v < -.3 for _, v in d['soles']), 'inside': sum(bool(x['fault']) for x in spots), 'height': sum(x['room'] < .65 or land and not .9 < x['height'] < 400 for x in spots), 'stuck': sum(x['way'] < .3 and x['free'] < .3 for x in steps), 'fell': sum(x['lowest'] < .3 for x in steps),
         'feet': part(d['feet']['off'], d['feet']['points']) if d.get('feet', {}).get('points', 0) > 20 else 0, 'floating': part(h.get('floating', 0), h.get('all')), 'buried': part(h.get('buried', 0), h.get('all')), 'gap': part(c.get('low', 0), c.get('built')) if c.get('built', 0) > 50 else 0,
         'flooded': part(c.get('flooded', 0), c.get('built')) if c.get('built', 0) > 50 else 0, 'sunk': part(s.get('sunk', 0), s.get('metres')), 'covered': part(s.get('buried', 0), s.get('metres')), 'steep': part(s.get('steep', 0), s.get('metres')), 'nothing': part(s.get('nothing', 0), s.get('metres')),
         'doorlow': part(door.get('under', 0), door.get('all')), 'doorhigh': part(door.get('over', 0), door.get('all')), 'doorshut': part(door.get('shut', 0), door.get('all')),
         'stairair': part(stair.get('air', 0), stair.get('all')), 'stairlow': part(stair.get('ground', 0), stair.get('all')), 'stairsteep': part(stair.get('steep', 0), stair.get('all')), 'pad': len(pad.get('worst', [])) and pad['off'] + pad['tilted'] + pad['roof'], 'berth': berth.get('dry', 0) + berth.get('far', 0),
         'shut': (d.get('views') or {}).get('shut', 0), 'strays': (d.get('trunks') or {}).get('strays', 0), 'invisible': (d.get('trunks') or {}).get('invisible', 0),
         'waves': part(d['shore']['green'], d['shore']['lines']) if (d.get('shore') or {}).get('lines', 0) > 3 else 0,
         'dry': int(d['id'] in HARBOURS and s.get('metres', 0) > 0 and s.get('water', 0) < 20)}
    return {k: v for k, v in f.items() if v}


def weight(f): return sum(KINDS[k][0] * v for k, v in f.items())


def missing(x, y):
    """What was there and is not any more: a town whose files are not found gives no fault, there is nothing left to be wrong."""
    amount = lambda d: {'square metres of paving': (d.get('streets') or {}).get('metres', 0), 'built columns of ground': (d.get('columns') or {}).get('built', 0)} | {k: (d.get(k) or {}).get('all', 0) for k in ('houses', 'stairs', 'pads', 'berths')} | {'parts of its form': (d.get('town') or {}).get('parts', 0), 'metres of bare beach': (d.get('shore') or {}).get('beach', 0), 'metres of shore lower than 1 m': (d.get('shore') or {}).get('low', 0), 'percent of foam at the water line': (d.get('shore') or {}).get('foam', 0)}
    a, b = amount(x), amount(y); return ['the town is gone'] if x.get('town') and not y.get('town') else [f'only {b[k]:,} of {a[k]:,} {k} left' for k in a if b[k] < a[k] / 2 and a[k] > 3]


def changed(before, after, p):
    """How much the small pictures of the walk differ, 0 to 255."""
    import numpy as np
    from PIL import Image
    both = [(f, after / p / f.name) for f in sorted((before / p).glob('step-*.png')) if (after / p / f.name).exists()]; return float(np.mean([np.abs(np.asarray(Image.open(a).convert('RGB'), 'i2') - np.asarray(Image.open(b).convert('RGB'), 'i2')).mean() for a, b in both])) if both else 0


def load(p): return json.loads((pathlib.Path(p) / 'table.json').read_text())


def show(out, places):
    t = load(out)['places']
    for p in sorted(places or t, key=lambda p: -weight(t[p]['faults'])): print(f'{p}: ' + ('; '.join(KINDS[k][2].format(v) for k, v in sorted(t[p]['faults'].items(), key=lambda q: -KINDS[q[0]][0] * q[1])) or 'nothing found'))


def compare(before, after):
    a, b = load(before), load(after); worse = 0; count = {'better': 0, 'same': 0, 'worse': 0}; lines = []
    for p in {**a['places'], **b['places']}:
        if p not in b['places'] and p not in b['lost']: continue  # not asked for
        if p not in b['places']: lines.append((-1, f'worse   {p}: the walk ends without an answer')); worse += 1; count['worse'] += 1; continue
        if p not in a['places']: lines.append((2, f'new     {p}')); continue
        x, y = a['places'][p]['faults'], b['places'][p]['faults']; up, down = missing(a['places'][p], b['places'][p]), []
        for k, (_, least, text) in KINDS.items():
            if k in NEW and not all(t['places'][p].get(NEW[k]) for t in (a, b)): continue  # measured in one of the two only
            was, now = x.get(k, 0), y.get(k, 0)
            if abs(now - was) > least: (up if now > was else down).append(f'{text.format(now)} (before {was:g})')
        word = 'worse' if up else 'better' if down else 'same'; count[word] += 1; worse += bool(up); lines.append((0 if up else 1 if down else 3, f'{word:7s} {p}' + (': ' + '; '.join(up + (['but better: ' + '; '.join(down)] if up and down else down)) if up or down else '')))
    for _, line in sorted(lines): print(line)
    look = sorted(((changed(pathlib.Path(before), pathlib.Path(after), p), p) for p in b['places'] if p in a['places']), reverse=True)[:12]; print('Look at these first, their pictures changed most (of 255): ' + ', '.join(f'{p} {v:.0f}' for v, p in look if v >= 1))
    print(f'{count["better"]} better, {count["same"]} same, {count["worse"]} worse. {b["seconds"]} s'); return worse > 0


if __name__ == '__main__':
    a = [x for x in sys.argv[1:] if not x.startswith('--')]
    if a[:1] == ['build'] and len(a) == 3: build(*a[1:])
    elif a[:1] == ['run'] and len(a) > 3: run(*a[1:4], a[4:], '--large' in sys.argv)
    elif a[:1] == ['compare'] and len(a) == 3: sys.exit(compare(*a[1:]))
    elif a[:1] == ['show'] and len(a) > 1: show(a[1], a[2:])
    else: sys.exit(__doc__)
