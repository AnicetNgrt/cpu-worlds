"""Runs the laws and says which are broken. Needs numpy and `make build/laws`. Under a minute.
laws.py ranges <data> <real tiles>                            measures the places of places.json, writes ranges.json
laws.py check <planet> <data or -> <level> <tiles or -> [latitude longitude]    without a place: those of spots.py. Ends with 1 if a law is broken"""
import concurrent.futures as pool, json, pathlib, subprocess, sys
HERE = pathlib.Path(__file__).parent
sys.path.insert(0, str(HERE))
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
    places = json.loads((HERE / 'places.json').read_text()); seen = {}

    def one(item):
        name, p = item; folder = pathlib.Path(tiles) / name; have = {int(f.name.split('-')[2]) for f in folder.glob('*.tile')}
        rows = run('patch', p['planet'], data, 3 if p['planet'] == 'mars' else 4, folder, *p['at'], *SIZES)
        radius = {'earth': 6371000, 'moon': 1737400, 'mars': 3389500}[p['planet']]
        return name, p, [r for r in rows if 'sea' not in r and round_level(radius, r['cell']) <= max(have)]
    with pool.ThreadPoolExecutor(4) as t:
        for name, p, rows in t.map(one, places.items()):
            for r in rows:
                for k in {**ANYWHERE, **RIVERS, **CRATERS}:
                    if (v := r.get(k, -999)) != -999 and (k not in RIVERS or p.get('rivers')) and (k not in CRATERS or p['planet'] != 'earth'):
                        seen.setdefault('earth' if p['planet'] == 'earth' else 'moon', {}).setdefault(str(size_of(r['cell'])), {}).setdefault(k, []).append((abs(v) if k in SAME_SIGN else v, name))
    out = {w: {s: {k: edges(v) for k, v in ks.items()} for s, ks in d.items()} for w, d in seen.items()}
    text = json.dumps(out, indent=1); import re
    (HERE / 'ranges.json').write_text(re.sub(r'\[\s+([^\]]*?)\s+\]', lambda m: '[' + ' '.join(m[1].split()) + ']', text) + '\n')
    print(f'{len(places)} places')


def edges(v):
    """Lowest and highest with their places. With 8 places or more the outermost one is left out: maps have faults too."""
    v = sorted(v); v = v[1:-1] if len(v) >= 8 else v
    return [round(v[0][0], 4), round(v[-1][0], 4), v[0][1], v[-1][1]]


def round_level(radius, cell):
    import math
    return round(math.log2(radius * math.pi / 2 / 256 / cell))


def judge(world, row, rivers):
    """Every law with its number, the real range and whether it holds. A quarter of the range is allowed on both sides."""
    known = json.loads((HERE / 'ranges.json').read_text())[world].get(str(size_of(row['cell'])), {}); out = []
    for k, (lo, hi, *_) in known.items():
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
    names = {**ANYWHERE, **RIVERS, **CRATERS, 'loose_too_steep': 'loose ground steeper than it can lie'}
    with pool.ThreadPoolExecutor(4) as t:
        jobs = {n: t.submit(run, 'patch', planet, data, level, tiles, *p, *SIZES) for n, p in places.items()}
        for n, j in jobs.items():
            for row in j.result():
                if 'sea' in row: continue
                for k, v, lo, hi, ok in judge(LIKE.get(planet, planet), row, n in ('place', 'mountains', 'hills', 'river')): law(f"{n} {row['cell']:.3g} m", k, v, f'{lo:g} to {hi:g}: {names[k]}', ok)
    first = next(iter(places.values()))
    for r in run('chain', planet, data, level, tiles, *first):
        law(f"level {r['level']}", 'height_off', r['height_off'], 'under 0.002 m: children must average to their parent', r['height_off'] < 0.002 or r['level'] < int(level))
        law(f"level {r['level']}", 'seam', r['seam'], '0: neighbours must meet', r['seam'] < 1e-6)
        law(f"level {r['level']}", 'colour_off', r['colour_off'], 'under 0.02: colour must not jump while zooming', r['colour_off'] < 0.02)
        law(f"level {r['level']}", 'rivers_lost', r.get('rivers_lost', 0), 'under 0.05: a river must go on in the next level', r.get('rivers_lost', 0) < 0.05)
        for k, v in r.items():
            if k.endswith('_kept'): law(f"level {r['level']}", k, v, '0.99 to 1.01: amounts must survive', 0.99 < v < 1.01)
    for b in broken: print(f'BROKEN  {b[0]:22} {b[1]:22} {b[2]:10.4g}   real {b[3]}')
    print(f'{planet}: {len(broken)} broken laws in {len(places)} places'); return bool(broken)


if __name__ == '__main__':
    what, *rest = sys.argv[1:] or ['']
    if what == 'ranges' and len(rest) == 2:
        ranges(*rest)
    elif what == 'check' and len(rest) in (4, 6):
        sys.exit(check(*rest))
    else:
        sys.exit(__doc__)
