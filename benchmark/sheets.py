#!/usr/bin/env python3
"""What a version of the game draws otherwise than the one before, for people to look at.

sheets.py OLD NEW   the checks of two versions, by their commits. Runs on the queue's VM, beside the queue and slower than it

It reads the pictures that both checks kept, see look() in line.py, and writes into sheets/NEW: lists.json, which goes into the check's
answer, a sheet with an old and a new picture side by side for each flight of the lists, and index.html that shows them all.

changed   the flights that changed most as one sees it. A picture is made of squares of 16 pixels, each with its mean colour. The number is the
          difference in colour of the largest changed area, times the root of its share of the picture. The groups of groups() are always there
glaring   what no version should bring: squares of pure white, pure black or a colour at the end of the scale, and hard edges on the lines between
          squares of 16 pixels, that the old picture does not have there. The number is their share of the picture in thousandths
pixels    how far each flight's pictures are from the old ones, exactly. Two versions that should draw the same have no flight here
"""
import concurrent.futures, html, json, math, os, shutil, sqlite3, struct, subprocess, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import line

MOST = 20  # flights in each list
HIGH = 20_000  # metres above the lowest place that any flight has at this world, from where a flight is one from high up
SUN = -.39, .2, 1  # where the light comes from, see sunDir in game/scene/core.h
ASKED = 'harbour-ship', 'lookout-ark', 'watershed'  # parts of the names of flights that people want to see each time
SQUARE = 16  # pixels
SEEN = 6  # difference in colour that one sees at once in two areas side by side, in CIE Lab
EDGE = 16  # steps of brightness from one pixel to the next that are a hard edge if the pixels beside it are smooth


def decode(kept, w, h):
    """The pictures as [picture][green, blue, red][row][column]."""
    import numpy
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-threads', '2', '-i', f'{line.HOME}/right/{kept}', '-f', 'rawvideo', '-pix_fmt', 'gbrp', '-'], check=True, stdout=subprocess.PIPE, stdin=subprocess.DEVNULL).stdout
    return numpy.frombuffer(raw, numpy.uint8).reshape(-1, 3, h, w)


def squares(a, size=SQUARE):
    """The mean of each square."""
    h, w = a.shape[0] // size, a.shape[1] // size
    rows = a[:h * size, :w * size].reshape(h, size, w * size).sum(axis=1, dtype='uint16')  # along the rows as they lie in memory
    return rows.reshape(h, w, size).sum(axis=2, dtype='uint32').astype('float32') / size ** 2


def lab(rgb):
    import numpy
    c = rgb / 255
    c = numpy.where(c > 0.04045, ((c + 0.055) / 1.055) ** 2.4, c / 12.92)
    xyz = c @ numpy.array([[.4124, .2126, .0193], [.3576, .7152, .1192], [.1805, .0722, .9505]], 'float32') / numpy.array([.9505, 1, 1.089], 'float32')
    f = numpy.where(xyz > 0.008856, numpy.cbrt(xyz), 7.787 * xyz + 16 / 116)
    return numpy.stack([116 * f[..., 1] - 16, 500 * (f[..., 0] - f[..., 1]), 200 * (f[..., 1] - f[..., 2])], axis=-1)


def largest(mask):
    """The squares of the largest connected area."""
    left, best = set(zip(*(i.tolist() for i in mask.nonzero()))), []
    while left:
        area = [left.pop()]
        for y, x in area:
            for n in ((y - 1, x), (y + 1, x), (y, x - 1), (y, x + 1)):
                if n in left:
                    left.remove(n)
                    area.append(n)
        best = max(best, area, key=len)
    return best


def seen(old, new):
    """[number, share of the picture, difference in colour] of the largest area that changed."""
    import numpy
    a, b = (lab(numpy.stack([squares(p[i]) for i in (2, 0, 1)], axis=-1)) for p in (old, new))
    apart = numpy.sqrt(((a - b) ** 2).sum(axis=-1))
    area = largest(apart > SEEN)
    if not area:
        return [0, 0, 0]
    share, colour = len(area) / apart.size, float(numpy.mean([apart[p] for p in area]))
    return [round(colour * share ** 0.5, 2), round(share, 4), round(colour, 1)]


def edges(grey):
    """The pieces of 16 pixels along the lines between squares that are hard edges while both sides are smooth, less those along lines that lie
    in the middle of squares: what a picture shows has as many there."""
    import numpy
    count = 0
    for g in (grey, grey.T):
        for first, sign in ((SQUARE, 1), (SQUARE + SQUARE // 2, -1)):
            x = numpy.arange(first, g.shape[1] - 2, SQUARE)
            a, b, c, d = (g[:, x + i] for i in (-2, -1, 0, 1))
            step = abs(b - c)
            hard = (step >= EDGE) & (step > 4 * numpy.maximum(abs(a - b), abs(c - d)) + 4)
            rows = hard.shape[0] // SQUARE * SQUARE
            count += sign * int((hard[:rows].reshape(-1, SQUARE, len(x)).sum(axis=1) >= 0.75 * SQUARE).sum())
    return max(0, count)


def glare(old, new):
    """[number, white, black, loud, edges]: squares that are new in this picture, and pieces of edges."""
    import numpy
    (low, high), (low_, high_) = ((numpy.minimum(numpy.minimum(p[0], p[1]), p[2]), numpy.maximum(numpy.maximum(p[0], p[1]), p[2])) for p in (new, old))
    out = []
    for is_ in (lambda l, h: l >= 253, lambda l, h: h <= 1, lambda l, h: h - l >= 215):
        now = is_(low, high)
        out.append(int(((squares(now, 8) >= 0.9) & (squares(is_(low_, high_), 8) < 0.5)).sum()) if now.any() else 0)
    a, b = (((p[0].astype('int16') + p[1] + p[2]) // 3) for p in (old, new))
    out.append(max(0, edges(b) - edges(a)))
    whole = (low.shape[0] // 8) * (low.shape[1] // 8)
    return [round((sum(out[:3]) + 2 * out[3]) * 1000 / whole, 2), *out]


def compare(job):
    flight, old, new, (w, h) = job
    a, b = decode(old, w, h), decode(new, w, h)
    changed = max(([*seen(p, q), i] for i, (p, q) in enumerate(zip(a, b))), key=lambda r: (r[0], r[3]))  # the last one if none changed so that one sees it
    glaring = max(([*glare(p, q), i] for i, (p, q) in enumerate(zip(a, b))), key=lambda r: r[0])
    return flight, changed, glaring


def sheet(old, new, size, picture, path, words):
    w, h = size
    pair = [f'[{i}:v]select=eq(n\\,{picture}),drawtext=text={t}:x=24:y=24:fontsize=36:fontcolor=white:box=1:boxcolor=black@0.6:boxborderw=10[{t}]' for i, t in enumerate(('old', 'new'))]
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', f'{line.HOME}/right/{old}', '-i', f'{line.HOME}/right/{new}', '-filter_complex',
                    ';'.join(pair) + f";[old][new]hstack,pad=iw:ih+56:0:56:black,drawtext=text='{words}':x=24:y=10:fontsize=36:fontcolor=white", '-frames:v', '1', '-q:v', '2', path], check=True, stdin=subprocess.DEVNULL)


def groups(tracks):
    """{flight: the groups for which it is shown each time}. A flight is one from high up if it is there in its second half, before that it
    may still travel. At night the sun is under the horizon of the place where it ends."""
    at, low = {}, {}
    for flight, track in tracks.items():
        with open(f'{line.HOME}/tracks/{track}', 'rb') as f:
            data = f.read()
        n = len(data) // line.CAMERA
        places = [(struct.unpack_from('<i', data, i * line.CAMERA + line.BODY)[0], struct.unpack_from('<3d', data, i * line.CAMERA + line.BODY + 4)) for i in [*range(n // 2, n, 10), n - 1]]
        at[flight] = [(body, math.hypot(*place), sum(x * s for x, s in zip(place, SUN))) for body, place in places]
        for body, far, _ in at[flight]:
            low[body] = min(far, low.get(body, far))
    return {flight: [name for name, yes in (('asked for', any(a in flight for a in ASKED)),
                                            ('from high up', any(body < 0 or far - low[body] > HIGH for body, far, _ in places)),
                                            ('at night', places[-1][0] >= 0 and places[-1][2] < 0)) if yes] for flight, places in at.items()}


def make(old, new):
    db = sqlite3.connect(f'file:{line.HOME}/queue.db?mode=ro', uri=True)
    db.row_factory = sqlite3.Row
    begun, same, pixels, pair, jobs = set(), [], [], {}, []
    with concurrent.futures.ProcessPoolExecutor(8) as pool:
        while True:  # beside the flights: each is compared when it is there
            runs = db.execute("select flight, track, state from run join version on version.id=run.n where language='check' and name=? and flight not like '%~%'", (new,)).fetchall()
            for r in runs:
                if r['state'] != 'done' or r['flight'] in begun:
                    continue
                begun.add(r['flight'])
                a, b = (line.look(db, v, r['flight'], r['track']) for v in (old, new))
                if a and b and a['marks'] == b['marks']:
                    same.append(r['flight'])
                elif a and b:
                    numbers = json.loads(db.execute("select numbers from result join version on version.id=result.n where language='check' and name=? and flight=? and json_extract(numbers, '$.kept')=? limit 1", (new, r['flight'], b['kept'])).fetchone()['numbers'])
                    pair[r['flight']] = a['kept'], b['kept'], numbers['size']
                    jobs.append(pool.submit(compare, (r['flight'], *pair[r['flight']])))
                    if off := [o for o in numbers.get('off') or [] if o[0]]:
                        pixels.append({'flight': r['flight'], 'pictures': len(off), 'share': max(o[0] for o in off), 'colour': max(o[1] for o in off), 'group': max(o[2] for o in off)})
            if all(r['state'] in ('done', 'failed') for r in runs):
                break
            time.sleep(3)
        found = [j.result() for j in jobs]
    missing = len(runs) - len(same) - len(jobs)
    why = groups({r['flight']: r['track'] for r in runs})
    found.sort(key=lambda f: -f[1][0])
    for flight, *_ in found[:MOST]:
        why[flight].insert(0, 'changed most')
    changed = [f for f in found if why[f[0]]]
    glaring = sorted((f for f in found if f[2][0] > 0), key=lambda f: -f[2][0])[:MOST]
    lists = {'pictures': {'against': old, 'same': len(same), 'differ': len(jobs), 'without': missing},
             'changed': [{'flight': f, 'number': c[0], 'area': c[1], 'colour': c[2], 'picture': c[3] + 1, 'groups': why[f], 'sheet': f'changed-{f}.jpg'} for f, c, _ in changed],
             'glaring': [{'flight': f, 'number': g[0], 'white': g[1], 'black': g[2], 'loud': g[3], 'edges': g[4], 'picture': g[5] + 1, 'sheet': f'glaring-{f}.jpg'} for f, _, g in glaring],
             'pixels': sorted(pixels, key=lambda p: -p['share'])}
    folder = f'{line.HOME}/sheets/{new}'
    shutil.rmtree(folder + '.new', ignore_errors=True)
    os.makedirs(folder + '.new')
    with concurrent.futures.ThreadPoolExecutor(8) as pool:
        list(pool.map(lambda r: sheet(*pair[r['flight']], r['picture'] - 1, f"{folder}.new/{r['sheet']}", f"{r['flight']}   picture {r['picture']}   {r['number']}"), lists['changed'] + lists['glaring']))
    with open(f'{folder}.new/lists.json', 'w') as f:
        json.dump(lists, f)
    with open(f'{folder}.new/index.html', 'w') as f:
        f.write(f'<!doctype html><meta charset=utf-8><title>{new} beside {old}</title><style>body{{background:#111;color:#eee;font:16px system-ui;margin:24px}}img{{width:100%;display:block;margin:4px 0 28px}}</style>'
                f'<h1>{new} beside {old}</h1><p>Old on the left, new on the right. {len(same)} of {len(runs)} flights draw the same, {len(jobs)} do not, {missing} have no pictures to compare.')
        parts = [('White, black, loud colours or edges of squares that the old version does not have', lists['glaring'], [])]
        parts += [(name.capitalize(), [r for r in lists['changed'] if name in r['groups']], sorted(f for f in same if name in why[f])) for name in ('changed most', 'asked for', 'from high up', 'at night')]
        for i, (words, rows, alike) in enumerate(parts):
            f.write(f'<p><a style=color:#8cf href=#{i}>{words}: {len(rows)}</a>')
        for i, (words, rows, alike) in enumerate(parts):
            f.write(f'<h2 id={i}>{words}</h2>' + (f"<p>The same as before: {', '.join(alike)}" if alike else '') + ''.join(f"<p>{html.escape(r['flight'])}, picture {r['picture']}, number {r['number']}<img loading=lazy src='{r['sheet']}'>" for r in rows))
    shutil.rmtree(folder, ignore_errors=True)
    os.rename(folder + '.new', folder)
    for past in sorted((os.path.join(line.HOME, 'sheets', d) for d in os.listdir(f'{line.HOME}/sheets')), key=os.path.getmtime)[:-line.CHECKS]:
        shutil.rmtree(past)
    print(json.dumps({**lists, 'pixels': len(pixels)}))


if __name__ == '__main__':
    os.nice(10)
    make(*sys.argv[1:])
