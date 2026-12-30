#!/usr/bin/env python3
"""Draw views with the real renderer, without a gateway.

  game/draw/draw.py VIEWS OUT_DIR [--threads N] [--program ~/cpuw-build/draw] [--repeat N]

VIEWS has one view a line, see views.mjs:   dunes 0 dune-field 3000 20 0 25
Each picture becomes OUT_DIR/NAME.png, and one line of numbers is printed: time, CPU-seconds, slowest tile.
$CPUW_DATA (~/cpuw-data) holds maps/ and server/ from data.json, and world/ with a saved moment: air, sea, trains, people."""
import argparse, json, os, shutil, struct, subprocess, sys, tempfile, zlib

HERE = os.path.dirname(os.path.abspath(__file__))
DATA = os.path.expanduser(os.environ.get('CPUW_DATA', '~/cpuw-data'))


def settings(kind, cache):
    with open(f'{HERE}/../settings/{kind}.json', encoding='utf-8') as f:
        return {k: v.replace('{game}', DATA).replace('{cache}', cache) for k, v in json.load(f).items()}


def png(ppm, out):
    data = open(ppm, 'rb').read()
    head, pixels = data.split(b'\n', 1)
    w, h = map(int, head.split()[1:3])
    rows = b''.join(b'\0' + pixels[y * w * 3:(y + 1) * w * 3] for y in range(h))
    chunk = lambda kind, body: struct.pack('>I', len(body)) + kind + body + struct.pack('>I', zlib.crc32(kind + body))
    with open(out, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(rows, 3)) + chunk(b'IEND', b''))
    os.remove(ppm)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('views')
    a.add_argument('out')
    a.add_argument('--threads', type=int, default=os.cpu_count())
    a.add_argument('--program', default='~/cpuw-build/draw')
    a.add_argument('--repeat', type=int, default=1)
    a = a.parse_args()
    out, program = os.path.abspath(a.out), os.path.expanduser(a.program)
    os.makedirs(out, exist_ok=True)
    cache = os.path.expanduser('~/.cache/cpuw-draw')
    os.makedirs(cache + '/heads', exist_ok=True)
    base = {'PATH': os.environ['PATH'], 'HOME': os.environ['HOME'], 'LC_ALL': 'C'}
    with open(f'{DATA}/world/time', encoding='utf-8') as f:
        now = f.read().strip()
    with open(f'{HERE}/../config.json', encoding='utf-8') as f:
        cities = json.load(f)['cities']
    names = [line.split()[0] for line in open(a.views, encoding='utf-8') if line.strip() and line[0] != '#']
    with tempfile.TemporaryDirectory() as work:
        for folder in ('flux', 'aircache'):
            os.symlink(f'{DATA}/world/{folder}', f'{work}/{folder}')
        # The gateway's compiled parts and tables are data, and it wants them beside its code.
        shutil.copytree(f'{HERE}/../server', f'{work}/server')
        for n in os.listdir(f'{DATA}/server'):
            os.symlink(f'{DATA}/server/{n}', f'{work}/server/{n}')
        subprocess.run(['node', f'{HERE}/views.mjs', f'{work}/cameras', now, os.path.abspath(a.views)], check=True, cwd=DATA, stdout=sys.stderr,
                       env={**base, **settings('gateway', cache), 'PERI_SITES': ','.join(cities), 'GAME_SERVER': f'{work}/server'})
        env = {**base, **settings('worker', cache), 'PERI_PLACE_FOLDER': work, 'PERI_SKY_CACHE': cache}
        with open(f'{out}/errors.txt', 'w') as errors:
            r = subprocess.run([program, f'{work}/cameras', str(a.threads)], cwd=work, env=env, stderr=errors,
                               input=''.join(f'{n} {a.repeat} {work}/{n}.ppm\n' for n in names), text=True, stdout=subprocess.PIPE)
        print(r.stdout, end='')
        for n in names:
            if os.path.exists(f'{work}/{n}.ppm'):
                png(f'{work}/{n}.ppm', f'{out}/{n}.png')
    if r.returncode:
        sys.exit(f'The renderer stopped with {r.returncode}, see {out}/errors.txt')


if __name__ == '__main__':
    main()
