#!/usr/bin/env python3
"""What a version of the game draws otherwise than the one before, for people to look at.

sheets.py OLD NEW   the checks of two versions, by their commits. Runs on the queue's VM, beside the queue and slower than it

It reads the pictures that both checks kept, see look() in line.py, each flight as soon as it is there, while the others still fly. In sheets/NEW
it keeps index.html, which grows meanwhile, with a sheet for each flight on it: an old and a new picture side by side. When half of them
have flown it writes lists.json, which goes into the check's answer, and again when all have.

changed   the flights that changed most as one sees it. A picture is made of squares of 16 pixels, each with its mean colour. The number is the
          difference in colour of the largest changed area, times the root of its share of the picture. The groups of groups() are always there, but of the flights at night only
          those that changed most have a sheet
glaring   what no version should bring: squares of pure white, pure black where one saw something, or a colour at the end of the scale, and hard edges
          on the lines between squares of 16 pixels, that the old picture does not have there. The number is their share of the picture in thousandths
pixels    how far each flight's pictures are from the old ones, exactly. Two versions that should draw the same have no flight here

All flights begin in the same street. The pictures there count for none but those that also end near it.
"""
import concurrent.futures, html, json, math, os, shutil, sqlite3, struct, subprocess, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import line

MOST = 20  # flights in each list,
NIGHT = 30  # and of those at night that have a sheet
KM = 0.001  # in the units of a track, which are 1000 km
HIGH = 20 * KM  # above the lowest place that any flight has at this world, from where a flight is one from high up
SUN = -.39, .2, 1  # where the light comes from, see sunDir in game/scene/core.h
ASKED = 'harbour-ship', 'lookout-ark', 'watershed'  # parts of the names of flights that people want to see each time
SQUARE = 16  # pixels
SEEN = 6  # difference in colour that one sees at once in two areas side by side, in CIE Lab
DARK = 24  # of 255: one hardly sees what is darker, so it may become black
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
        out.append(int(((squares(now, 8) >= 0.9) & (squares(is_(low_, high_), 8) < 0.5) & ((squares(high_, 8) >= DARK) | (len(out) != 1))).sum()) if now.any() else 0)
    a, b = (((p[0].astype('int16') + p[1] + p[2]) // 3) for p in (old, new))
    out.append(max(0, edges(b) - edges(a)))
    whole = (low.shape[0] // 8) * (low.shape[1] // 8)
    return [round((sum(out[:3]) + 2 * out[3]) * 1000 / whole, 2), *out]


def compare(flight, old, new, size, folder):
    """What changed in a flight, what glares, and a sheet for each."""
    with concurrent.futures.ThreadPoolExecutor(2) as pool:
        a, b = pool.map(lambda kept: decode(kept, *size), (old, new))
    changed = max(([*seen(a[i], b[i]), i] for i in range(len(a))), key=lambda r: (r[0], r[3]))  # the last one if none changed so that one sees it
    glaring = max(([*glare(a[i], b[i]), i] for i in range(len(a))), key=lambda r: r[0])
    for name, (number, *_, i) in (('changed', changed), ('glaring', glaring)):
        if name == 'changed' or number:
            sheet(a[i], b[i], f'{folder}/{name}-{flight}.jpg', f'{flight}   picture {i + 1}   {number}')
    return flight, changed, glaring


def sheet(old, new, path, words):
    import numpy
    h, w = old.shape[1:]
    text = "drawtext=text='{}':x={}:y={}:fontsize=36:fontcolor=white"
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'gbrp', '-s', f'{2 * w}x{h}', '-i', '-', '-vf',
                    ','.join([text.format(t, x, 24) + ':box=1:boxcolor=black@0.6:boxborderw=10' for t, x in (('old', 24), ('new', w + 24))] + ['pad=iw:ih+56:0:56:black', text.format(words, 24, 10)]),
                    '-frames:v', '1', '-q:v', '2', path], check=True, input=numpy.concatenate((old, new), axis=2).tobytes())


def place(data, i):
    """The body that the camera is at in this picture of a track, and its place there, from the middle of the body."""
    return struct.unpack_from('<i', data, i * line.CAMERA + line.BODY)[0], struct.unpack_from('<3d', data, i * line.CAMERA + line.BODY + 4)


def groups(tracks):
    """{flight: the groups for which it is shown each time}. A flight is one from high up if it is there at some time, or between
    worlds. At night the sun is under the horizon of the place where it ends."""
    at, low = {}, {}
    for flight, track in tracks.items():
        with open(f'{line.HOME}/tracks/{track}', 'rb') as f:
            data = f.read()
        n = len(data) // line.CAMERA
        places = [place(data, i) for i in [*range(0, n, 10), n - 1]]
        at[flight] = [(body, math.hypot(*at_), sum(x * s for x, s in zip(at_, SUN))) for body, at_ in places]
        for body, far, _ in at[flight]:
            low[body] = min(far, low.get(body, far))
    return {flight: [name for name, yes in (('asked for', any(a in flight for a in ASKED)),
                                            ('from high up', any(body < 0 or far - low[body] > HIGH for body, far, _ in places)),
                                            ('at night', places[-1][0] >= 0 and places[-1][2] < 0)) if yes] for flight, places in at.items()}


def lists_of(found, why):
    """The lists, from the flights that were compared so far."""
    found = sorted(found, key=lambda f: -f[1][0])
    why = {f: ['changed most'] * (i < MOST) + why[f] for i, (f, *_) in enumerate(found)}
    drawn = {f for f, w in why.items() if w and w != ['at night']} | set([f for f, w in why.items() if 'at night' in w][:NIGHT])
    return {'glaring': [{'flight': f, 'number': g[0], 'white': g[1], 'black': g[2], 'loud': g[3], 'edges': g[4], 'picture': g[5] + 1, 'sheet': f'glaring-{f}.jpg'}
                        for f, _, g in sorted((f for f in found if f[2][0] > 0), key=lambda f: -f[2][0])[:MOST]],
            'changed': [{'flight': f, 'number': c[0], 'area': c[1], 'colour': c[2], 'picture': c[3] + 1, 'groups': why[f], 'sheet': f'changed-{f}.jpg' if f in drawn else None} for f, c, _ in found if why[f]]}


def show(folder, old, new, lists, why, same, of, over, half):
    """index.html, and the sheets it shows. Those of the first half stay."""
    rows = [*lists['glaring'], *lists['changed']]
    sheets = {r['sheet'] for r in rows if r['sheet']}
    for past in set(f for f in os.listdir(folder) if f.endswith('.jpg')) - sheets - half:
        os.remove(f'{folder}/{past}')
    for name in sheets:
        if not os.path.exists(f'{folder}/{name}'):
            os.link(f'{folder}.all/{name}', f'{folder}/{name}')
    parts = [('White, black, loud colours or edges of squares that the old version does not have', lists['glaring'], [])]
    parts += [(name.capitalize(), [r for r in lists['changed'] if name in r['groups']], sorted(f for f in same if name in why[f])) for name in ('changed most', 'asked for', 'from high up', 'at night')]
    page = [f'<!doctype html><meta charset=utf-8><title>{new} beside {old}</title><style>body{{background:#111;color:#eee;font:16px system-ui;margin:24px}}a{{color:#8cf}}img{{width:100%;display:block;margin:4px 0 28px}}</style>',
            '' if over else '<meta http-equiv=refresh content=30>',
            f"<h1>{new} beside {old}</h1><p>Old on the left, new on the right. {len(same)} of {of} flights draw the same. {over or 'The others are still coming: this page grows.'}",
            *(f'<p><a href=#{i}>{words}: {len(rows)}</a>' for i, (words, rows, _) in enumerate(parts))]
    for i, (words, rows, alike) in enumerate(parts):
        page.append(f'<h2 id={i}>{words}</h2>' + (f"<p>The same as before: {', '.join(alike)}" if alike else ''))
        page += [f"<p>{html.escape(r['flight'])}, picture {r['picture']}, number {r['number']}<img loading=lazy src='{r['sheet']}'>" for r in rows if r['sheet']]
        if small := [f"{r['flight']} {r['number']}" for r in rows if not r['sheet']]:
            page.append(f"<p>Changed less, as numbers: {', '.join(small)}")
    with open(f'{folder}/index.new', 'w') as f:
        f.write(''.join(page))
    os.rename(f'{folder}/index.new', f'{folder}/index.html')


def make(old, new):
    db = sqlite3.connect(f'file:{line.HOME}/queue.db?mode=ro', uri=True)
    db.row_factory = sqlite3.Row
    folder, same, pixels, jobs, drew, why, before, half = f'{line.HOME}/sheets/{new}', [], [], {}, {}, None, None, None
    for d in (folder, folder + '.all'):
        shutil.rmtree(d, ignore_errors=True)
        os.makedirs(d)
    with concurrent.futures.ProcessPoolExecutor(8) as pool:
        while True:
            runs = db.execute("select flight, track, state from run join version on version.id=run.n where language='check' and name=? and flight not like '%~%' and flight not like ?", (new, line.VIEWS + '%')).fetchall()
            why = why or groups({r['flight']: r['track'] for r in runs})
            for r in runs:
                if r['state'] != 'done' or r['flight'] in jobs or r['flight'] in same:
                    continue
                a, b = drew[r['flight']] = [line.look(db, v, r['flight'], r['track']) for v in (old, new)]
                if a and b and a['marks'] == b['marks']:
                    same.append(r['flight'])
                elif a and b and a['kept'] and b['kept']:
                    numbers = json.loads(db.execute("""select numbers from (select flight, key, numbers from result union all select flight, key, numbers from unused) where flight=? and key=?
                        and json_extract(numbers, '$.size') is not null order by json_extract(numbers, '$.marks')=? desc, json_extract(numbers, '$.against')=? desc limit 1""",
                        (r['flight'], line.drew(db, new, r['flight'], r['track']), *(json.dumps(v['marks'], separators=(',', ':')) for v in (b, a)))).fetchone()['numbers'])
                    jobs[r['flight']] = pool.submit(compare, r['flight'], a['kept'], b['kept'], numbers['size'], folder + '.all')
                    if numbers['marks'] == b['marks'] and numbers.get('against') == a['marks'] and (off := [o for o in numbers.get('off') or [] if o[0]]):
                        pixels.append({'flight': r['flight'], 'pictures': len(off), 'share': max(o[0] for o in off), 'colour': max(o[1] for o in off), 'group': max(o[2] for o in off)})
            over = all(r['state'] in ('done', 'failed') for r in runs) and all(j.done() for j in jobs.values())
            if over and (others := {r['flight'] for r in runs if r['flight'] in drew and drew[r['flight']] != [line.look(db, v, r['flight'], r['track']) for v in (old, new)]}):
                same, pixels, over = [f for f in same if f not in others], [p for p in pixels if p['flight'] not in others], False  # most VMs drew others meanwhile
                for flight in others & set(jobs):
                    del jobs[flight]
                continue
            found, missing = [j.result() for j in jobs.values() if j.done()], len(runs) - len(same) - len(jobs)
            if over or (len(found), len(same)) != before:
                before, lists = (len(found), len(same)), lists_of(found, why)
                show(folder, old, new, lists, why, same, len(runs), over and f'{len(jobs)} do not, {missing} have no pictures to compare.', half or set())
                if over or half is None and 2 * sum(before) >= len(runs):
                    half = half or {r['sheet'] for r in [*lists['glaring'], *lists['changed']] if r['sheet']}
                    lists.update(pictures={'against': old, 'same': len(same), 'differ': len(found), 'without': missing if over else 0, 'of': len(runs), 'over': over}, pixels=sorted(pixels, key=lambda p: -p['share']))
                    with open(f'{folder}/lists.new', 'w') as f:
                        json.dump(lists, f)
                    os.rename(f'{folder}/lists.new', f'{folder}/lists.json')
            if over:
                break
            time.sleep(3)
    shutil.rmtree(folder + '.all')
    for past in sorted((os.path.join(line.HOME, 'sheets', d) for d in os.listdir(f'{line.HOME}/sheets') if d not in line.tools().get('whole', [])), key=os.path.getmtime)[:-line.CHECKS]:
        shutil.rmtree(past)
    print(json.dumps({**lists, 'pixels': len(pixels)}))


if __name__ == '__main__':
    os.nice(10)
    make(*sys.argv[1:])
