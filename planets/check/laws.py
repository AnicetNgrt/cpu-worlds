"""Runs the laws and says which are broken. Needs numpy and `make build/laws`. Under a minute.
laws.py ranges <data> <real tiles>                            measures the places of places.json, writes ranges.json
laws.py check <planet> <data or -> <level> <tiles or -> [latitude longitude]    without a place: those of spots.py. Ends with 1 if a law is broken"""
import concurrent.futures as pool, json, math, pathlib, re, subprocess, sys
HERE = pathlib.Path(__file__).parent
sys.path[:0] = [str(HERE), str(HERE.parent / 'state')]
from tile import PLANETS
LAWS = HERE.parent / 'build/laws'
SIZES = [2400, 300, 38, 9.5, 2.4]                     # metres; real data has these
LIKE = {'pelagos': 'earth', 'glacia': 'earth', 'vesper': 'earth', 'cinder': 'moon'}
SAME_SIGN = ['grid4', 'grid8']                        # judged by their size alone
ANYWHERE = {'grid4': 'land follows the grid (4 ways)', 'grid8': 'land follows the grid (8 ways)', 'repeat': 'the same shapes come back', 'spectrum_bump': 'one size stands out',
            'pits_per_1000': 'holes without a way out', 'detail': 'roughness of the finest shapes', 'slope_steepest_1pc': 'steepest slopes', 'spectrum': 'share of large and small shapes',
            'valley_ridge_skew': 'valleys against ridges'}
RIVERS = {'hack': 'length of rivers against area', 'branching': 'side streams for each stream', 'concavity': 'rivers flatten downstream', 'streams_along_axes': 'streams run along the grid', 'fill': 'share of land at each height'}
CRATERS = {'hollow_sizes': 'small hollows against large', 'hollow_depth': 'depth of hollows'}


def run(*args):
    r = subprocess.run([str(LAWS), *map(str, args)], capture_output=True, text=True)
    if r.returncode:
        sys.exit(r.stderr or f'laws ended with {r.returncode}')
    return [json.loads(l) for l in r.stdout.splitlines()]


def size_of(cell):
    return min(SIZES, key=lambda s: abs(s / cell - 1) if s > cell else abs(cell / s - 1))


def ranges(data, tiles):
    places = {k: v for k, v in json.loads((HERE / 'places.json').read_text()).items() if any((pathlib.Path(tiles) / k).glob('*.tile'))}; rows = []

    def one(item):
        name, p = item; folder = pathlib.Path(tiles) / name; have = {int(f.name.split('-')[2]) for f in folder.glob('*.tile')}
        found = run('patch', p['planet'], data, 3 if p['planet'] == 'mars' else 4, folder, *p['at'], *SIZES)
        return [(name, p, r) for r in found if 'sea' not in r and level_of(PLANETS[p['planet']], r['cell']) <= max(have)]
    with pool.ThreadPoolExecutor(4) as t:
        for r in t.map(one, places.items()): rows += r

    def gather(rows):
        seen = {}
        for name, p, r in rows:
            for k in {**ANYWHERE, **RIVERS, **CRATERS}:
                if (v := r.get(k, -999)) != -999 and (k not in RIVERS or p.get('rivers')) and (k not in CRATERS or p['planet'] == 'moon'):
                    seen.setdefault(p['planet'], {}).setdefault(str(size_of(r['cell'])), {}).setdefault(k, []).append((abs(v) if k in SAME_SIGN else v, name))
        return {w: {s: {k: edges(v) for k, v in ks.items() if len(v) >= 5} for s, ks in d.items()} for w, d in seen.items()}
    known = gather(rows); text = re.sub(r'\[\s+([^\]]*?)\s+\]', lambda m: '[' + ' '.join(m[1].split()) + ']', json.dumps(known, indent=1))
    (HERE / 'ranges.json').write_text(text + '\n')
    false, asked = {}, {}  # how often the laws are wrong: every real place against the ranges of all others
    for name in places:
        others = gather([r for r in rows if r[0] != name])
        for _, p, r in (r for r in rows if r[0] == name and r[1]['planet'] != 'mars'):
            for k, *_, ok in judge(others[p['planet']], r, p.get('rivers')): asked[k] = asked.get(k, 0) + 1; false[k] = false.get(k, 0) + (not ok)
    print(f'{len(places)} places. Real land called broken: {sum(false.values())} of {sum(asked.values())} times'); print(', '.join(f'{k} {false[k]}/{asked[k]}' for k in asked))


def edges(v):
    """Lowest and highest with their places. From 8 places on the outermost one is left out: maps have faults too. Fewer than 5 places make no range."""
    v = sorted(v); v = v[1:-1] if len(v) >= 8 else v
    return [round(v[0][0], 4), round(v[-1][0], 4), v[0][1], v[-1][1]]


def level_of(radius, cell):
    return round(math.log2(radius * math.pi / 2 / 256 / cell))


def judge(known, row, rivers):
    """Every law with its number, the real range and whether it holds. A quarter of the range is allowed on both sides."""
    out = []
    for k, (lo, hi, *_) in known.get(str(size_of(row['cell'])), {}).items():
        v = row.get(k, -999)
        if v == -999 or (k in RIVERS and not rivers):
            continue
        v = abs(v) if k in SAME_SIGN else v; room = 0.25 * (hi - lo); one_sided = k in SAME_SIGN + ['repeat', 'spectrum_bump', 'pits_per_1000', 'streams_along_axes']
        out.append((k, v, lo, hi, v <= hi + room and (one_sided or v >= lo - room)))
    if row.get('loose_too_steep', 0) > 0.01:
        out.append(('loose_too_steep', row['loose_too_steep'], 0, 0.01, False))
    return out


def check(planet, data, level, tiles, *at):
    broken = []
    def law(place, k, v, text, ok):
        if not ok: broken.append((place, k, v, text))
    if data != '-':
        w = run('world', planet, data, level)[0]; print(json.dumps(w))
        law('planet', 'not_a_number', w['not_a_number'], '0', w['not_a_number'] == 0)
        for k, most, text in (('river_loops', 0, 'rivers run in circles'), ('receivers_out_of_range', 0, 'rivers leave the planet'), ('land_draining_to_dry_ends', 0.35, 'Earth: about 0.2 of the land has no way to the sea, its water ends in lakes and salt pans'), ('land_flowing_uphill', 0.001, 'water runs uphill')):
            if k in w: law('planet', k, w[k], f'at most {most}: {text}', w[k] <= most)
        if 'rain_to_rivers' in w: law('planet', 'water_balance', w['rivers_to_ends'] / max(w['rain_to_rivers'], 1e-9), '0.99 to 1.01', abs(w['rivers_to_ends'] / max(w['rain_to_rivers'], 1e-9) - 1) < 0.01)
    if at:
        places = {'place': [float(v) for v in at]}
    else:
        from spots import spots
        places = spots(data, planet, level)
    known = json.loads((HERE / 'ranges.json').read_text())[LIKE.get(planet, planet)]; names = {**ANYWHERE, **RIVERS, **CRATERS, 'loose_too_steep': 'loose ground steeper than it can lie'}
    with pool.ThreadPoolExecutor(4) as t:
        jobs = {n: t.submit(run, 'patch', planet, data, level, tiles, *p, *SIZES) for n, p in places.items()}
        for n, j in jobs.items():
            for row in j.result():
                if 'sea' in row: continue
                for k, v, lo, hi, ok in judge(known, row, n in ('place', 'mountains', 'hills', 'river')): law(f"{n} {row['cell']:.3g} m", k, v, f'{lo:g} to {hi:g}: {names[k]}', ok)
    first = next(iter(places.values()))
    for r in [] if planet in LIKE.values() else run('chain', planet, data, level, tiles, *first):
        law(f"level {r['level']}", 'height_off', r['height_off'], 'under 0.002 m: children must average to their parent', r['height_off'] < 0.002 or r['level'] < int(level))
        law(f"level {r['level']}", 'seam', r['seam'], 'under 0.001 m: neighbours must meet', r['seam'] < 0.001)
        law(f"level {r['level']}", 'colour_off', r['colour_off'], 'under 0.02: colour must not jump while zooming', r['colour_off'] < 0.02)
        law(f"level {r['level']}", 'rivers_lost', r.get('rivers_lost', 0), 'under 0.05: a river must go on in the next level', r.get('rivers_lost', 0) < 0.05)
        for k, v in r.items():
            if k.endswith('_kept'): law(f"level {r['level']}", k, v, '0.99 to 1.01: amounts must survive', 0.99 < v < 1.01)
    groups = {}
    for b in broken: groups.setdefault((b[1], b[0].split(' ', 1)[-1] if b[0].split(' ')[-1] == 'm' else ''), []).append(b)
    for (law_, size), g in sorted(groups.items(), key=lambda q: -len(q[1])):
        print(f"BROKEN  {law_:24}{size:12} {', '.join(f'{b[2]:.3g}' for b in g[:4]):36} real {g[0][3]}   ({', '.join(b[0].split(' ')[0] if size else b[0] for b in g)})")
    print(f'{planet}: {len(broken)} broken laws in {len(places)} places'); return bool(broken)


if __name__ == '__main__':
    what, *rest = sys.argv[1:] or ['']
    if what == 'ranges' and len(rest) == 2:
        ranges(*rest)
    elif what == 'check' and len(rest) in (4, 6):
        sys.exit(check(*rest))
    else:
        sys.exit(__doc__)
