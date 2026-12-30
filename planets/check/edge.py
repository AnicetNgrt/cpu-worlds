"""Do feet and picture agree where new land fades into the old? Runs on a VM with the game's settings and PERI_LAND in the environment.
edge.py HEIGHTS LATITUDE LONGITUDE CELLS CELL_M [MOST]    HEIGHTS: the program planets/build/heights. The square: the widest one of the sheet, as for sheet_check. Ends with 1 if ray and foot are more than MOST (1) m apart
and the sheet is to blame: the old land has single points above that too, so such a square is asked again without the sheet

It finds the edge itself: along 24 lines from the middle it asks for the ground with and without the sheet, and the last place with a difference is the edge. 10 and 30 km further in, `heights rays` compares
20,000 pairs of points in a square of 16 km. Squares that touch the sea are left out."""
import math, os, re, subprocess, sys, tempfile
import numpy as np
R, STEP, LINES = 1e7, 500., 24


def settings(sheet): return {k: v for k, v in os.environ.items() if sheet or k != 'PERI_LAND'}


def rays(program, place, sheet):
    said = subprocess.run([program, 'rays', *place, '256', '64'], check=True, capture_output=True, text=True, env=settings(sheet)).stdout
    return [float(v) for v in re.search(r'(\d+) pairs.* middle ([\d.]+).* 99% ([\d.]+), most ([\d.]+) m', said).groups()]


def ground(program, at, sheet):
    with tempfile.TemporaryDirectory() as d:
        at.astype('f8').tofile(d + '/in'); subprocess.run([program, 'points', d + '/in', d + '/out'], check=True, env=settings(sheet), stdout=subprocess.DEVNULL)
        return np.fromfile(d + '/out', 'f8') - 7790


def main(program, lat, lon, cells, cell, most=1.):
    most = float(most)
    if not os.environ.get('PERI_LAND'): sys.exit('PERI_LAND is not set')
    a, o = math.radians(float(lat)), math.radians(float(lon)); far = np.arange(0, float(cells) * float(cell) * .5 * 1.45, STEP) / R; turn = np.arange(LINES)[:, None] * 2 * math.pi / LINES
    y = np.arcsin(np.sin(a) * np.cos(far) + np.cos(a) * np.sin(far) * np.cos(turn)); x = o + np.arctan2(np.sin(turn) * np.sin(far) * np.cos(a), np.cos(far) - np.sin(a) * np.sin(y))
    at = np.stack([np.cos(y) * np.cos(x), np.sin(y), np.cos(y) * np.sin(x)], -1); new, old = (ground(program, at.reshape(-1, 3), s).reshape(y.shape) for s in (True, False))
    worst, looked = 0., 0
    for k in range(LINES):
        other = np.flatnonzero(np.abs(new[k] - old[k]) > .01)
        for inside in (10e3, 30e3):
            i = (other[-1] if len(other) else 0) - int(inside / STEP); near = slice(max(0, i - 24), i + 25)
            if i < 0 or min(new[k][near].min(), old[k][near].min()) < 5: continue
            place = f'{math.degrees(y[k, i]):.4f}', f'{math.degrees(x[k, i]):.4f}'
            pairs, middle, share, gap = rays(program, place, True); was = rays(program, place, False)[3] if gap > most else 0.; new_gap = gap if gap > was + .1 else 0.
            looked += 1; worst = max(worst, new_gap); word = '' if gap <= most else '  BAD' if new_gap else f'  the old land alone: {was} m'
            print(f'{place[0]},{place[1]}  {inside / 1e3:.0f} km inside the edge, compass {k * 360 // LINES}: {pairs:.0f} pairs, middle {middle}, 99% {share}, most {gap} m{word}', flush=True)
    print(f'{looked} squares, ray and foot at most {worst:.3f} m apart where the sheet is to blame'); good = looked > 0 and worst <= most; print('good' if good else 'BAD'); return not good


if __name__ == '__main__':
    if len(sys.argv) not in (6, 7): sys.exit(__doc__)
    sys.exit(main(*sys.argv[1:]))
