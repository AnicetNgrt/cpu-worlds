#!/usr/bin/env python3
"""Draw views with the real renderer, without a gateway.

  game/draw/draw.py VIEWS OUT_DIR [--threads N] [--program ~/cpuw-build/draw] [--repeat N]

VIEWS has one view a line, see views.mjs:   dunes 0 dune-field 3000 20 0 25
Each picture becomes OUT_DIR/NAME.png, and one line of numbers is printed: time, CPU-seconds, slowest tile.
$CPUW_DATA (~/cpuw-data) holds maps/ and server/ from data.json, and world/ with a saved moment: air, sea, trains, people."""
import argparse, json, math, os, shutil, struct, subprocess, sys, tempfile, zlib

HERE = os.path.dirname(os.path.abspath(__file__))
DATA = os.path.expanduser(os.environ.get('CPUW_DATA', '~/cpuw-data'))


def seen(camera, chart, place, half):
    """Filter only a known bounding sphere in its own chart, at any distance."""
    if not chart or not math.isfinite(half) or half <= 0 or len(place) != 3:
        return True
    eye, forward = chart
    if not all(isinstance(x, (int, float)) and math.isfinite(x) for x in (*eye, *forward, *place)):
        return True
    w, h, _, tan = struct.unpack_from('<2I2f', camera)
    if not (w and h and 0 < tan < math.inf):
        return True
    length, radius, away = math.hypot(*eye), math.hypot(*place), math.dist(eye, place)
    if away <= half or abs(math.hypot(*forward) - 1) > 1e-4:
        return True

    def angle(a, b):
        norm = math.hypot(*a) * math.hypot(*b)
        return math.acos(max(-1, min(1, sum(x*y for x, y in zip(a, b)) / norm)))

    # Same conservative cone and planetary limb as shows() in places.cpp.
    # The angular margin includes the packed single precision camera.
    corner = math.atan(tan * math.hypot(1, w / h))
    way = [p - e for p, e in zip(place, eye)]
    if angle(forward, way) > corner*1.02 + 2*tan/h + math.asin(half/away) + 1e-5:
        return False
    ground = .99 * (radius - half)
    if ground <= 0 or length <= ground:
        return True
    limb = math.acos(ground/length) + math.acos(ground/(radius+half))
    return angle(eye, place) <= limb + math.asin(half/radius) + 1e-5


def visible(cameras, index, folder):
    """Keep all places whose bounds may touch a camera, and any with unknown bounds."""
    with open(cameras, 'rb') as f:
        eyes = [r[64:] for r in iter(lambda: f.read(64 + 736), b'')]
    with open(f'{folder}/charts.json', encoding='utf-8') as f:
        charts = json.load(f)
    if len(eyes) != len(charts):
        raise ValueError('Camera and chart counts differ')
    base, rows, lights = os.path.dirname(index), [], []
    with open(index, encoding='utf-8') as f:
        for kind, name, path, *more in map(str.split, f):
            path = os.path.realpath(f'{base}/{path}')
            row = ' '.join([kind, name, os.path.relpath(path, folder), *more])
            if kind != 'place':
                lights.append(row)
                continue
            try:
                with open(path + '/settings.txt', encoding='utf-8') as s:
                    settings = dict(line.strip().split('=', 1) for line in s if '=' in line)
                body = int(settings.get('PERI_CIV_BODY', 0))
                half = float(settings['PERI_PLACE_HALF'])
                with open(path + '/place.txt', encoding='utf-8') as s:
                    origin = next(line for line in s if line.startswith('origin ')).split()[1:4]
                place = list(map(float, origin))
            except (OSError, KeyError, ValueError, StopIteration):
                rows.append(row)
                continue
            if any(not 0 <= body < len(chart) or seen(e, chart[body], place, half)
                   for e, chart in zip(eyes, charts)):
                rows.append(row)
    with open(f'{folder}/places.txt', 'w', encoding='utf-8') as f:
        f.write('\n'.join(rows + lights) + '\n')
    return f'{folder}/places.txt'


def png(ppm, out):
    data = open(ppm, 'rb').read()
    head, pixels = data.split(b'\n', 1)
    w, h = map(int, head.split()[1:3])
    rows = b''.join(b'\0' + pixels[y * w * 3:(y + 1) * w * 3] for y in range(h))
    chunk = lambda kind, body: struct.pack('>I', len(body)) + kind + body + struct.pack('>I', zlib.crc32(kind + body))
    with open(out, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(rows, 3)) + chunk(b'IEND', b''))
    os.remove(ppm)


class Renderer:
    """The draw program with its places prepared. `game`: whose settings and gateway code it gets. Preparing goes on in the background."""

    def __init__(self, views, out, threads, program, game=HERE + '/..'):
        self.out, self.game = os.path.abspath(out), game
        os.makedirs(self.out, exist_ok=True)
        self.temporary = tempfile.TemporaryDirectory()
        self.work = work = self.temporary.name
        self.cache = os.path.expanduser('~/.cache/cpuw-draw')
        os.makedirs(self.cache + '/heads', exist_ok=True)
        base = {'PATH': os.environ['PATH'], 'HOME': os.environ['HOME'], 'LC_ALL': 'C'}
        with open(f'{DATA}/world/time', encoding='utf-8') as f:
            now = f.read().strip()
        with open(f'{game}/config.json', encoding='utf-8') as f:
            cities = json.load(f)['cities']
        for folder in ('flux', 'aircache'):
            os.symlink(f'{DATA}/world/{folder}', f'{work}/{folder}')
        # The gateway's compiled parts and tables are data, and it wants them beside its code. The ground is built with the program: an old one lacks what the code asks.
        shutil.copytree(f'{game}/server', f'{work}/server')
        built = os.path.expanduser(os.path.dirname(program) + '/land.node')
        if not os.path.exists(f'{work}/server/land.node') and os.path.exists(built):
            os.symlink(os.path.abspath(built), f'{work}/server/land.node')
        for n in set(os.listdir(f'{DATA}/server')) - set(os.listdir(f'{work}/server')):
            os.symlink(f'{DATA}/server/{n}', f'{work}/server/{n}')
        subprocess.run(['node', f'{HERE}/views.mjs', f'{work}/cameras', now, os.path.abspath(views), f'{work}/charts.json'], check=True, cwd=DATA, stdout=sys.stderr,
                       env={**base, **self.settings('gateway'), 'PERI_SITES': ','.join(cities), 'GAME_SERVER': f'{work}/server'})
        env = {**base, **self.settings('worker'), 'PERI_PLACE_FOLDER': work, 'PERI_SKY_CACHE': self.cache}
        env['PERI_CIV_PLACES'] = visible(f'{work}/cameras', env['PERI_CIV_PLACES'], work)
        self.errors = open(f'{self.out}/errors.txt', 'w')
        self.program = subprocess.Popen([os.path.expanduser(program), f'{work}/cameras', str(threads)], cwd=work, env=env, stderr=self.errors,
                                        stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1)

    def settings(self, kind):
        with open(f'{self.game}/settings/{kind}.json', encoding='utf-8') as f:
            return {k: v.replace('{game}', DATA).replace('{cache}', self.cache) for k, v in json.load(f).items()}

    def answer(self):
        for line in self.program.stdout:
            if line.startswith('{'):  # some places print a line about themselves while they are prepared
                return json.loads(line)
        sys.exit(f'The renderer stopped with {self.program.wait()}, see {self.out}/errors.txt')

    def ready(self):
        """Waits until all is prepared. Returns the seconds that took."""
        return self.answer()['ready_s']

    def draw(self, name, repeat=1):
        """Draws one view, writes OUT/NAME.png and returns the numbers of every run."""
        self.program.stdin.write(f'{name} {repeat} {self.work}/{name}.ppm\n')
        rows = [self.answer()]
        while len(rows) < repeat and 'error' not in rows[0]:
            rows.append(self.answer())
        if 'error' in rows[0]:
            sys.exit(rows[0]['error'])
        # The program writes the file after the last run, and the next answer comes after the file.
        self.program.stdin.write('- 1\n')
        self.answer()
        png(f'{self.work}/{name}.ppm', f'{self.out}/{name}.png')
        return rows

    def close(self):
        self.program.stdin.close()
        self.program.wait()
        self.errors.close()
        self.temporary.cleanup()


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('views')
    a.add_argument('out')
    a.add_argument('--threads', type=int, default=os.cpu_count())
    a.add_argument('--program', default='~/cpuw-build/draw')
    a.add_argument('--repeat', type=int, default=1)
    a = a.parse_args()
    r = Renderer(a.views, a.out, a.threads, a.program)
    print(f'{{"ready_s":{r.ready()}}}', flush=True)
    with open(a.views, encoding='utf-8') as f:
        names = [line.split()[0] for line in f if line.strip() and line[0] != '#']
    for n in names:
        for row in r.draw(n, a.repeat):
            print(json.dumps(row), flush=True)
    r.close()


if __name__ == '__main__':
    main()
