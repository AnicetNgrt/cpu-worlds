#!/usr/bin/env python3
"""The number that counts: which share of points chosen by chance looks natural. Runs on a VM with the draw program, see game/README.md. Needs pillow.

  points.py draw WORLD N OUT [--seed S] [--kind KIND]   N points of a world (points.mjs chooses them), drawn, with a sheet. For a check before landing: 12 points of a kind, before and after, with the same seed
  points.py blind OUT KEY JUDGES PER_JUDGE SHARED PHOTOS DRAWN...   numbered pictures for judges who know nothing: folders OUT/1, OUT/2 ... with drawn pictures and photographs in random order.
                                                         SHARED pictures go to two judges, to see how far eyes agree. PHOTOS: a folder with WORLD-DISTANCE-*.jpg. KEY tells what each picture is
  points.py score KEY ANSWERS... > result.json           ANSWERS: one JSON a judge, {"001": {"natural": true, "sure": 3, "kind": "...", "fault": "five words", "parts": ["clouds"]}, ...} (judge.md). Prints by world, distance and kind the share that looks natural, how near the rest is, and which part alone spoils how many pictures
  points.py compare BEFORE AFTER                         two results of the same points (same seed): which were no and are yes now, and the reverse
  points.py pairs OUT KEY BEFORE AFTER [JUDGES]          the sharpest test of a change: two folders with drawn pictures of the same points. Those where more than 2% of the pixels changed become blind pairs, old and new one above the other,
                                                         shuffled; each pair goes to 4 judges, OUT/1, OUT/2 ... (4, or 8 when many changed: up to 50 pairs a judge). The rest did not change, whatever judges say of it
  points.py prefer KEY ANSWERS...                        which version the judges of pairs took: one JSON a judge, {"01": {"better": "upper", "sure": 3, "why": "...", "upper_fault": "...", "lower_fault": "..."}, ...}
  points.py worst RESULT OUT.jpg [N]                     the worst pictures as one sheet, with what gives them away"""
import argparse, collections, concurrent.futures, json, math, os, pathlib, random, subprocess, sys

HERE = pathlib.Path(__file__).resolve().parent


def draw(world, n, out, seed, kind, program, threads):
    sys.path.insert(0, str(HERE / '../../game/draw'))
    import draw as game
    out = pathlib.Path(out).absolute()
    out.mkdir(parents=True, exist_ok=True)
    maker = game.Renderer.__new__(game.Renderer)      # only its settings
    maker.game, maker.cache = str(HERE / '../../game'), os.path.expanduser('~/.cache/cpuw-draw')
    cities = json.loads((HERE / '../../game/config.json').read_text())['cities']
    server = out / '.server'
    subprocess.run(['rm', '-rf', server], check=True)
    subprocess.run(['cp', '-r', HERE / '../../game/server', server], check=True)
    built = pathlib.Path(os.path.expanduser(program)).parent / 'land.node'
    for f in [built, *pathlib.Path(game.DATA, 'server').iterdir()]:
        if f.exists() and not (server / f.name).exists():
            (server / f.name).symlink_to(f)
    now = pathlib.Path(game.DATA, 'world/time').read_text().strip()      # also for the sea ice, which else follows the real clock and moves points at its edge
    env = {'PATH': os.environ['PATH'], 'HOME': os.environ['HOME'], 'LC_ALL': 'C', **maker.settings('gateway'), 'PERI_SITES': ','.join(cities), 'GAME_SERVER': str(server),
           'NOW': now, 'TEST_ICE_CLOCK': now, 'CAMERAS': str(out / 'cameras')}
    views = subprocess.run(['node', HERE / 'points.mjs', world, str(n), str(seed if seed is not None else random.SystemRandom().randrange(10**9)), *([kind] if kind else [])], cwd=game.DATA, env=env, check=True, stdout=subprocess.PIPE, text=True).stdout
    (out / 'views.txt').write_text(views)
    subprocess.run(['rm', '-rf', server], check=True)
    print(views.splitlines()[0])
    with open(out / 'numbers.txt', 'w') as f:
        r = game.Renderer(out / 'views.txt', out, threads, program)
        r.ready()
        names = [x.split()[0] for x in views.splitlines() if x[0] != '#']
        for name in names:
            f.write(json.dumps(r.draw(name)[0]) + '\n')
            f.flush()
        r.close()
    sheet([out / f'{x}.png' for i in range(8) for x in names[i::8]], out / 'sheet.jpg', across=max(4, -(-n // 8)))      # one row for each distance


def sheet(files, out, labels=None, across=4):
    from PIL import Image, ImageDraw
    w, h, line = 480, 270, 18
    page = Image.new('RGB', (across * (w + 4), -(-len(files) // across) * (h + line + 4)), 'white')
    pen = ImageDraw.Draw(page)
    for i, f in enumerate(files):
        x, y = i % across * (w + 4), i // across * (h + line + 4)
        page.paste(Image.open(f).convert('RGB').resize((w, h), Image.LANCZOS), (x, y))
        pen.text((x + 3, y + h + 3), labels[i] if labels else pathlib.Path(f).stem, 'black')
    page.save(out, quality=90)


def blind(out, key, judges, each, shared, photos, drawn):
    from PIL import Image, ImageOps
    chance, out = random.SystemRandom(), pathlib.Path(out)
    ours = [p for d in drawn for p in sorted(pathlib.Path(d).glob('*.png'))]
    real = sorted(pathlib.Path(photos).glob('*.jpg'))
    place = dict(x[2:].split(': ', 1) for d in drawn for x in (pathlib.Path(d) / 'views.txt').read_text().splitlines() if x[0] == '#' and ': ' in x)      # what the place is, from its climate
    chance.shuffle(ours)
    chance.shuffle(real)
    room = judges * each - shared      # places for different pictures
    real = real[:room - min(len(ours), room)]
    both = [(p, 'game') for p in ours[:room]] + [(p, 'photo') for p in real]
    chance.shuffle(both)
    twice = chance.sample(range(len(both)), min(shared, len(both)))
    piles = [[] for _ in range(judges)]
    for i in range(len(both)):
        piles[i % judges].append(i)
    for i in twice:
        pile = min((p for p in piles if i not in p), key=len)
        pile.append(i)
    found = {}
    for j, pile in enumerate(piles, 1):
        chance.shuffle(pile)
        (out / str(j)).mkdir(parents=True, exist_ok=True)
        for n, i in enumerate(pile, 1):
            f, what = both[i]
            ImageOps.fit(Image.open(f).convert('RGB'), (1280, 720), Image.LANCZOS).save(out / str(j) / f'{n:03d}.jpg', quality=90)
            found[f'{j}/{n:03d}'] = {'what': what, 'file': str(f), 'place': place.get(f.stem, '') if what == 'game' else ''}
    pathlib.Path(key).write_text(json.dumps(found, indent=1))
    print(f'{len(both)} pictures, {len(ours[:room])} of the game, {len(real)} photographs, {len(twice)} seen by two; piles of {[len(p) for p in piles]}')


def score(key, answers):
    key, rows = json.loads(pathlib.Path(key).read_text()), []
    for j, a in enumerate(answers, 1):
        for n, r in json.loads(pathlib.Path(a).read_text()).items():
            k = key[f'{j}/{int(n):03d}']
            world, _, rest = pathlib.Path(k['file']).stem.partition('-')
            rows.append({**k, 'judge': j, 'world': world, 'distance': rest.rpartition('-')[0], **r})
    seen = collections.defaultdict(list)
    for r in rows:
        seen[r['file']].append(r)
    real, game = ([v for v in seen.values() if v[0]['what'] == w] for w in ('photo', 'game'))
    def share(some):      # pictures, not answers. Near: 0 surely computed, 50 nobody knows, 100 surely real
        mean = lambda of: sum(sum(map(of, v)) / len(v) for v in some)
        return f'{mean(lambda r: r["natural"]):.3g} of {len(some)}, near {mean(lambda r: 50 + (10 if r["natural"] else -10) * r["sure"]) / len(some):.0f}' if some else '-'
    def by(some, what):
        return ' | '.join(f'{k} {share([v for v in some if v[0][what] == k])}' for k in dict.fromkeys(v[0][what] for v in some))
    pairs = [v for v in seen.values() if len(v) > 1]
    say = lambda *a: print(*a, file=sys.stderr)
    say('photographs called natural:', share(real), '| two judges agree on', sum(v[0]['natural'] == v[1]['natural'] for v in pairs), 'of', len(pairs))
    for world in dict.fromkeys(v[0]['world'] for v in game):
        mine = [v for v in game if v[0]['world'] == world]
        say(f'{world}: {share(mine)}\n   by distance: {by(mine, "distance")}\n   by kind: {by(mine, "kind")}')
        parts = [set().union(*(r.get('parts', []) for r in v)) for v in mine if not all(r['natural'] for r in v)]      # what any judge named
        alone, spoils = (collections.Counter(p for s in parts if len(s) <= most for p in s) for most in (1, 99))
        say('   repairs, pictures it spoils alone / among others:', ' | '.join(f'{p} {alone[p]} / {n - alone[p]}' for p, n in sorted(spoils.items(), key=lambda x: (-alone[x[0]], -x[1]))))
        left, order = [s for s in parts if s], []      # the repair that frees most pictures, then the next one
        while left:
            best = max(sorted(set().union(*left)), key=lambda p: (sum(s == {p} for s in left), sum(p in s for s in left)), default=None)
            if best is None: break
            left = [s - {best} for s in left]
            order.append(f'{best} +{sum(not s for s in left)}')
            left = [s for s in left if s]
        say('   in this order they free:', ', '.join(order))
    print(json.dumps(rows, indent=1))


def compare(before, after):
    def read(path):
        seen = collections.defaultdict(list)
        for r in json.loads(pathlib.Path(path).read_text()):
            if r['what'] == 'game':
                seen[pathlib.Path(r['file']).stem].append(r)
        return {k: (sum(r['natural'] for r in v) / len(v), sum(50 + (10 if r['natural'] else -10) * r['sure'] for r in v) / len(v), v) for k, v in seen.items()}
    a, b = read(before), read(after)
    both = [k for k in b if k in a]
    for world in dict.fromkeys(k.split('-')[0] for k in both):
        mine = [k for k in both if k.split('-')[0] == world]
        steps = [b[k][1] - a[k][1] for k in mine]
        mean = sum(steps) / len(steps)
        chance = 2 * (sum((x - mean) ** 2 for x in steps) / max(1, len(steps) - 1) / len(steps)) ** .5
        print(f'{world}: {sum(a[k][0] for k in mine):.3g} -> {sum(b[k][0] for k in mine):.3g} of {len(mine)} natural, near {sum(a[k][1] for k in mine) / len(mine):.0f} -> {sum(b[k][1] for k in mine) / len(mine):.0f}, change {mean:+.1f}, by chance up to {chance:.1f}')
        for word, some in ('now yes', [k for k in mine if a[k][0] < .5 <= b[k][0]]), ('now no', [k for k in mine if b[k][0] < .5 <= a[k][0]]):
            for k in some:
                print(f'   {word}: {k}   before "{a[k][2][0]["fault"]}", after "{b[k][2][0]["fault"]}"')


def pairs(out, key, before, after, judges):
    from PIL import Image, ImageChops
    old, new = ({p.stem: p for p in pathlib.Path(d).rglob('*.png')} for d in (before, after))
    small, chance, found = lambda p: Image.open(p).convert('RGB').resize((960, 540), Image.LANCZOS), random.SystemRandom(), {}
    def differs(name):
        r, g, b = ImageChops.difference(small(old[name]), small(new[name])).split()
        return sum(ImageChops.lighter(ImageChops.lighter(r, g), b).histogram()[13:]) > .02 * 960 * 540      # the channel that changed most
    both = sorted(old.keys() & new.keys())
    def camera(p):
        c = json.loads((p.parent / 'cameras' / f'{p.stem}.json').read_text())
        return [x / math.hypot(*c['eye']) for x in c['eye']] + [x for k in ('forward', 'right', 'up') for x in c[k]] + [c['t'], c['body']]
    # New land or weather gave the point another place or hour: no pair. The eye keeps its height over the ground, so it may rise and sink with it. 1e-7 is 1 m on the ground
    moved = [name for name in both if max(abs(a - b) for a, b in zip(camera(old[name]), camera(new[name]))) > 1e-7]
    if moved:
        print('left out, their place or hour moved:', *moved)
    both = [name for name in both if name not in moved]
    with concurrent.futures.ThreadPoolExecutor() as pool:
        changed = [name for name, yes in zip(both, pool.map(differs, both)) if yes]
    for world, n in collections.Counter(x.split('-')[0] for x in both).items():
        print(f'{world}: {sum(x.split("-")[0] == world for x in changed)} of {n} changed')
    piles = []
    for turn in range(4):
        chance.shuffle(changed)
        piles += [changed[i::judges // 4] for i in range(judges // 4)]
    for judge, pile in enumerate(piles, 1):
        folder = pathlib.Path(out, str(judge))
        folder.mkdir(parents=True, exist_ok=True)
        for i, name in enumerate(pile, 1):
            upper = chance.choice(['old', 'new'])
            page = Image.new('RGB', (960, 1090), 'white')
            page.paste(small((old if upper == 'old' else new)[name]), (0, 0))
            page.paste(small((new if upper == 'old' else old)[name]), (0, 550))
            page.save(folder / f'{i:02d}.jpg', quality=92)
            found[f'{judge}/{i:02d}'] = {'point': name, 'new': 'upper' if upper == 'new' else 'lower'}
    pathlib.Path(key).write_text(json.dumps(found, indent=1))


def prefer(key, answers):
    key, seen = json.loads(pathlib.Path(key).read_text()), collections.defaultdict(list)
    for j, a in enumerate(answers, 1):
        for n, r in json.loads(pathlib.Path(a).read_text()).items():
            k = key[f'{j}/{int(n):02d}']
            seen[k['point']].append((r['sure'] if r['better'] == k['new'] else -r['sure'], r['why'], r[k['new'] + '_fault']))
    for world in dict.fromkeys(x.split('-')[0] for x in sorted(seen)):
        mine = {k: v for k, v in seen.items() if k.split('-')[0] == world}
        won, lost = (sum(sum(s * x[0] > 0 for x in v) >= .75 * len(v) for v in mine.values()) for s in (1, -1))      # three of four judges
        print(f'{world}: of {len(mine)} changed pictures the new one is better in {won}, worse in {lost}, open in {len(mine) - won - lost}')
        for far in dict.fromkeys(k.split('-', 1)[1].rpartition('-')[0] for k in mine):
            some = [v for k, v in mine.items() if k.split('-', 1)[1].rpartition('-')[0] == far]
            up, down = (sum(sum(s * x[0] > 0 for x in v) >= .75 * len(v) for v in some) for s in (1, -1))
            print(f'  {far}: better {up}, worse {down}, open {len(some) - up - down}')
        for name, v in sorted(mine.items(), key=lambda x: sum(y[0] for y in x[1])):
            print(f'   {name} {" ".join(f"{x[0]:+d}" for x in v)}   {v[0][1]}; the new one still: {" / ".join(x[2] for x in v)}')


def worst(result, out, n):      # in turn from each world, and from each of its distances, those of which the judge was most sure
    piles = collections.defaultdict(lambda: collections.defaultdict(list))
    rows = {r['file']: r for r in json.loads(pathlib.Path(result).read_text()) if r['what'] == 'game' and not r['natural']}
    for r in sorted(rows.values(), key=lambda r: -r['sure']):
        piles[r['world']][r['distance']].append(r)
    turns = [sorted(((i, -r['sure'], r['file']) for d in w.values() for i, r in enumerate(d))) for w in piles.values()]
    chosen = [rows[w[i][2]] for i in range(max(map(len, turns))) for w in turns if i < len(w)][:n]
    sheet([r['file'] for r in chosen], out, [f"{pathlib.Path(r['file']).stem}: {r['fault']}"[:80] for r in chosen], across=len(turns))


if __name__ == '__main__':
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    to = a.add_subparsers(dest='what', required=True)
    p = to.add_parser('draw')
    p.add_argument('world'); p.add_argument('n', type=int); p.add_argument('out'); p.add_argument('--seed', type=int); p.add_argument('--kind')
    p.add_argument('--program', default='~/cpuw-build/draw'); p.add_argument('--threads', type=int, default=os.cpu_count())
    p = to.add_parser('blind')
    p.add_argument('out'); p.add_argument('key'); p.add_argument('judges', type=int); p.add_argument('each', type=int); p.add_argument('shared', type=int); p.add_argument('photos'); p.add_argument('drawn', nargs='+')
    p = to.add_parser('score')
    p.add_argument('key'); p.add_argument('answers', nargs='+')
    p = to.add_parser('compare')
    p.add_argument('before'); p.add_argument('after')
    p = to.add_parser('pairs')
    p.add_argument('out'); p.add_argument('key'); p.add_argument('before'); p.add_argument('after'); p.add_argument('judges', type=int, nargs='?', default=4)
    p = to.add_parser('prefer')
    p.add_argument('key'); p.add_argument('answers', nargs='+')
    p = to.add_parser('worst')
    p.add_argument('result'); p.add_argument('out'); p.add_argument('n', type=int, nargs='?', default=20)
    a = a.parse_args()
    if a.what == 'draw': draw(a.world, a.n, a.out, a.seed, a.kind, a.program, a.threads)
    elif a.what == 'blind': blind(a.out, a.key, a.judges, a.each, a.shared, a.photos, a.drawn)
    elif a.what == 'score': score(a.key, a.answers)
    elif a.what == 'compare': compare(a.before, a.after)
    elif a.what == 'pairs': pairs(a.out, a.key, a.before, a.after, a.judges)
    elif a.what == 'prefer': prefer(a.key, a.answers)
    else: worst(a.result, a.out, a.n)
