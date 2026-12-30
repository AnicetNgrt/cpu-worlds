#!/usr/bin/env python3
"""Draw views with the real renderer, without a gateway.

  game/draw/draw.py VIEWS OUT_DIR [--threads N] [--program ~/cpuw-build/draw] [--repeat N]

VIEWS has one view a line, see views.mjs:   dunes 0 dune-field 3000 20 0 25
Each picture becomes OUT_DIR/NAME.png, and one line of numbers is printed: time, CPU-seconds, slowest tile.
$CPUW_DATA (~/cpuw-data) holds maps/ and server/ from data.json, and world/ with a saved moment: air, sea, trains, people."""
import argparse, json, math, os, shutil, struct, subprocess, sys, tempfile, zlib

HERE = os.path.dirname(os.path.abspath(__file__))
DATA = os.path.expanduser(os.environ.get('CPUW_DATA', '~/cpuw-data'))


# Centres of the planets in metres. Places are measured from their planet, cameras in space from the middle of the world.
CENTRES = [[v * 1e6 for v in c] for c in ((-17, -10, 36), (24, 6, 69), (-5, 3, 24), (55, -22, -48), (-68, 24, -24))]


def nearby(cameras, index, folder):
    """A list of places with only those that one of the cameras can see: preparing all of them takes minutes. Returns its path.
    A town 5 km wide is 5 pixels wide from 1000 km. The lights of all towns from afar stay."""
    eyes = []
    with open(cameras, 'rb') as f:
        while record := f.read(64 + 736):
            eyes.append([v * 1e6 for v in struct.unpack_from('<3f', record, 64 + 16)])
    base, rows, lights = os.path.dirname(index), [], []
    with open(index, encoding='utf-8') as f:
        for kind, name, path, *more in map(str.split, f):
            path = os.path.realpath(f'{base}/{path}')
            row = ' '.join([kind, name, os.path.relpath(path, folder), *more])
            if kind != 'place':
                lights.append(row)
                continue
            body = 0
            for line in open(path + '/settings.txt', encoding='utf-8'):
                if line.startswith('PERI_CIV_BODY='):
                    body = int(line.split('=')[1])
            for line in open(path + '/place.txt', encoding='utf-8'):
                if line.startswith('origin '):
                    origin = [c + float(v) for c, v in zip(CENTRES[body], line.split()[1:4])]
                    break
            rows.append((min(math.dist(e, origin) for e in eyes), row))
    rows.sort()
    with open(f'{folder}/places.txt', 'w', encoding='utf-8') as f:
        f.write('\n'.join([r for i, (d, r) in enumerate(rows) if d < 1e6 or i == 0] + lights) + '\n')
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
        # The gateway's compiled parts and tables are data, and it wants them beside its code.
        shutil.copytree(f'{game}/server', f'{work}/server')
        for n in os.listdir(f'{DATA}/server'):
            os.symlink(f'{DATA}/server/{n}', f'{work}/server/{n}')
        subprocess.run(['node', f'{HERE}/views.mjs', f'{work}/cameras', now, os.path.abspath(views)], check=True, cwd=DATA, stdout=sys.stderr,
                       env={**base, **self.settings('gateway'), 'PERI_SITES': ','.join(cities), 'GAME_SERVER': f'{work}/server'})
        env = {**base, **self.settings('worker'), 'PERI_PLACE_FOLDER': work, 'PERI_SKY_CACHE': self.cache}
        env['PERI_CIV_PLACES'] = nearby(f'{work}/cameras', env['PERI_CIV_PLACES'], work)
        self.errors = open(f'{self.out}/errors.txt', 'w')
        self.program = subprocess.Popen([os.path.expanduser(program), f'{work}/cameras', str(threads)], cwd=work, env=env, stderr=self.errors,
                                        stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1)

    def settings(self, kind):
        with open(f'{self.game}/settings/{kind}.json', encoding='utf-8') as f:
            return {k: v.replace('{game}', DATA).replace('{cache}', self.cache) for k, v in json.load(f).items()}

    def answer(self):
        line = self.program.stdout.readline()
        if not line:
            sys.exit(f'The renderer stopped with {self.program.wait()}, see {self.out}/errors.txt')
        return json.loads(line)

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
