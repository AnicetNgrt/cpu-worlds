#!/usr/bin/env python3
"""Draw views with the real renderer, without a gateway.

  game/draw/draw.py VIEWS OUT_DIR [--threads N] [--program ~/cpuw-build/draw] [--repeat N]

VIEWS has one view a line, see views.mjs:   dunes 0 dune-field 3000 20 0 25
Each picture becomes OUT_DIR/NAME.png, and one line of numbers is printed: time, CPU-seconds, slowest tile.
$CPUW_DATA (~/cpuw-data) holds maps/ and server/ from data.json, and world/ with a saved moment: air, sea, trains, people."""
import argparse, json, math, os, shutil, struct, subprocess, sys, tempfile, zlib

HERE = os.path.dirname(os.path.abspath(__file__))
DATA = os.path.expanduser(os.environ.get('CPUW_DATA', '~/cpuw-data'))


# Centre and radius of the planets in metres. Places are measured from their planet, cameras from the middle of the world.
PLANETS = [([v * 1e6 for v in c], r * 1e6) for c, r in (((-17, -10, 36), 10), ((24, 6, 69), 16), ((-5, 3, 24), 1.42), ((55, -22, -48), 14), ((-68, 24, -24), 11))]
SIZE, TALL, FAR = 50e3, 5e3, 1000e3  # no place is wider or taller; from far away it is a few pixels, which its light from afar draws


def seen(camera, place, planet):
    """Can this camera see the place? Not from far away, not behind the horizon, not outside the picture."""
    w, h, _, tan, *v = struct.unpack_from('<2I2f6f', camera)
    eye, forward, (centre, radius) = [x * 1e6 for x in v[:3]], v[3:], planet
    away = math.dist(eye, place)
    if away < SIZE:
        return True
    horizon = sum(math.sqrt(2 * radius * max(0, math.dist(p, centre) - radius + up)) for p, up in ((eye, 0), (place, TALL)))
    side = math.acos(max(-1, min(1, sum(f * (p - e) for f, p, e in zip(forward, place, eye)) / away)))
    return away < min(FAR, horizon + SIZE) and side < math.atan(tan * math.hypot(1, w / h)) + math.asin(SIZE / away)


def visible(cameras, index, folder):
    """Writes a list with only the places that one of the cameras can see, and returns its path: preparing all of them takes minutes."""
    with open(cameras, 'rb') as f:
        eyes = [r[64:] for r in iter(lambda: f.read(64 + 736), b'')]
    base, rows, lights = os.path.dirname(index), [], []
    with open(index, encoding='utf-8') as f:
        for kind, name, path, *more in map(str.split, f):
            path = os.path.realpath(f'{base}/{path}')
            row = ' '.join([kind, name, os.path.relpath(path, folder), *more])
            if kind != 'place':
                lights.append(row)
                continue
            with open(path + '/settings.txt', encoding='utf-8') as s:
                planet = PLANETS[int(dict(line.strip().split('=', 1) for line in s if '=' in line).get('PERI_CIV_BODY', 0))]
            with open(path + '/place.txt', encoding='utf-8') as s:
                origin = next(line for line in s if line.startswith('origin ')).split()[1:4]
            place = [c + float(v) for c, v in zip(planet[0], origin)]
            if any(seen(e, place, planet) for e in eyes):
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
        subprocess.run(['node', f'{HERE}/views.mjs', f'{work}/cameras', now, os.path.abspath(views)], check=True, cwd=DATA, stdout=sys.stderr,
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
