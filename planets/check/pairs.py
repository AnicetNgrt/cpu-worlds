"""Blind test: 50 pairs, ours and real land, same distance, same shading, order shuffled. Needs numpy, pillow, `make build/draw` and the tiles of real.py.
pairs.py make <planet> <data> <level> <tiles or -> <real data> <real tiles> <out> <key file>     the key says which side is ours. Keep it away from the judges
pairs.py score <key file> <answers.json>      answers: {"1": "left", "2": "right", ...}, the side the judge takes for generated"""
import concurrent.futures as pool, json, math, pathlib, secrets, random, subprocess, sys, tempfile
from PIL import Image, ImageDraw
HERE = pathlib.Path(__file__).parent
sys.path[:0] = [str(HERE), str(HERE.parent / 'state')]
from sheet import NAMES
from tile import PLANETS
MOUNTAINS, HILLS, PLAINS = ['young mountains', 'dry mountains', 'folded mountains', 'fjords'], ['hills', 'soft hills', 'old folded mountains', 'old mountains'], ['plain', 'lowland river']
LIKE = {  # which kinds of real places (places.json) stand beside which of our spots (spots.py)
    'pelagos': {'mountains': MOUNTAINS, 'hills': HILLS, 'plain': PLAINS, 'coast': ['steep coast', 'rocky coast', 'sandy coast', 'fjords'], 'river': ['lowland river', 'canyon', 'old folded mountains'], 'dunes': ['dunes'], 'ice': ['glaciers'],
                'snow': ['glaciers', 'young mountains'], 'volcano': ['shield volcano'], 'dry': ['folded mountains', 'canyon', 'dry mountains'], 'wet': ['hills', 'lowland river']},
    'cinder': {'mountains': ['old cratered land', 'young large crater'], 'hills': ['old cratered land'], 'plain': ['lava plain']},
    'vesper': {'volcano': ['shield volcano'], 'mountains': ['shield volcano'], 'plain': ['shield volcano']},
    'glacia': {'ice': ['glaciers'], 'mountains': ['glaciers'], 'plain': ['glaciers']}}
METRES = [0.3, 0.67, 1.5, 3.3, 7.4, 16, 37, 82, 180, 405, 900, 2e3, 4.5e3, 1e4, 2.2e4, 5e4, 1.1e5, 2.45e5, 5.5e5, 1.2e6, 2.7e6, 6e6, 1.35e7, 3e7]


def draw(planet, data, level, tiles, spot, at, view, sun, heading):
    with tempfile.TemporaryDirectory() as t:
        subprocess.run([str(HERE.parent / 'build/draw'), planet, data, str(level), tiles, t, *map(str, spot), f'at={at}', f'view={view}', 'size=800x500', f'sun={sun}', f'heading={heading}'], check=True, stdout=subprocess.DEVNULL)
        return Image.open(next(pathlib.Path(t).glob('*.ppm'))).convert('RGB').copy()


def make(planet, data, level, tiles, real_data, real_tiles, out, key):
    from spots import spots
    ours = spots(data, planet, level, 10); places = {k: v for k, v in json.loads((HERE / 'places.json').read_text()).items() if any((pathlib.Path(real_tiles) / k).glob('*.tile'))}
    like = {k: [n for n, p in places.items() if p['kind'] in v and p['planet'] != 'mars'] for k, v in LIKE[planet].items()}; seed = secrets.randbits(64); lot = random.Random(seed)
    kinds = [k for k in like if k in ours and like[k]]; pairs = []
    for i in range(50):
        kind = kinds[i % len(kinds)]; name = lot.choice(like[kind]); p = places[name]
        finest = {int(f.name.split('-')[2]) for f in (pathlib.Path(real_tiles) / name).glob('*.tile')}; cell = PLANETS[p['planet']] * math.pi / 512 / 2 ** max(finest)
        gap = [(s['to'], {'earth': 28, 'moon': 118}[p['planet']]) for s in p.get('fine', []) if 'to' in s]  # pixels too wide for a narrow strip and too fine for the map around it
        far = [j for j, d in enumerate(METRES, 1) if d * 0.83 / 500 > cell * 0.7 and not any(a < d * 0.83 / 500 * 1.5 and d * 0.83 / 500 < b * 0.7 for a, b in gap) and d < 0.3 * min(PLANETS[planet], PLANETS[p['planet']])]  # from where the map is as fine as a pixel to where the curve of the planet would tell
        pairs.append(dict(kind=kind, spot=ours[kind][i // len(kinds) % 10], real=name, at=lot.choice(far), view=lot.choice(['down', 'slant']), sun=f'{lot.choice([300, 315, 330])},{lot.choice([15, 25, 35])}', heading=lot.randrange(0, 360, 45), ours=lot.choice(['left', 'right'])))

    def one(q):
        p = places[q['real']]; a = draw(planet, data, level, tiles, q['spot'], q['at'], q['view'], q['sun'], q['heading'])
        b = draw(p['planet'], real_data, 3 if p['planet'] == 'mars' else 4, f"{real_tiles}/{q['real']}", p['at'], q['at'], q['view'], q['sun'], q['heading'])
        return (a, b) if q['ours'] == 'left' else (b, a)
    out = pathlib.Path(out); out.mkdir(parents=True, exist_ok=True)
    if out.resolve() in pathlib.Path(key).resolve().parents:
        sys.exit('keep the key out of the folder with the pictures')
    with pool.ThreadPoolExecutor(3) as t:
        pics = list(t.map(one, pairs))
    for s in range(0, 50, 5):
        sheet = Image.new('RGB', (1610, 5 * 530)); d = ImageDraw.Draw(sheet)
        for r in range(5):
            i = s + r; sheet.paste(pics[i][0], (0, r * 530 + 26)); sheet.paste(pics[i][1], (810, r * 530 + 26))
            d.text((6, r * 530 + 4), f"pair {i + 1}   from {NAMES[pairs[i]['at'] - 1]}   left | right", fill=(255, 220, 0), font_size=16)
        sheet.save(out / f'sheet-{s // 5 + 1:02d}.jpg', quality=90)
    pathlib.Path(key).write_text(json.dumps({'planet': planet, 'seed': seed, 'pairs': pairs}, indent=1))
    print(f'50 pairs of {planet} in {out}')


def score(key, answers):
    pairs = json.loads(pathlib.Path(key).read_text())['pairs']; said = json.loads(pathlib.Path(answers).read_text()); right = {int(k) for k, v in said.items() if pairs[int(k) - 1]['ours'] == v}
    print(f'{len(right)} of {len(said)} found. By chance: {len(said) / 2:.0f}, give or take {math.sqrt(len(said)) / 2:.0f}')
    for by in ('kind', 'at', 'view'):
        groups = {}
        for k in said:
            q = pairs[int(k) - 1]; g = groups.setdefault(NAMES[q[by] - 1] if by == 'at' else q[by], [0, 0]); g[0] += int(k) in right; g[1] += 1
        print(', '.join(f'{k}: {a} of {b}' for k, (a, b) in groups.items()))


if __name__ == '__main__':
    what, *rest = sys.argv[1:] or ['']
    if what == 'make' and len(rest) == 8:
        make(*rest)
    elif what == 'score' and len(rest) == 2:
        score(*rest)
    else:
        sys.exit(__doc__)
