"""Runs on the builder VM, started by tools/pair: draws one view with the programs of two commits.
usage: draw.py OUT_DIR BEFORE AFTER < one line for game/draw/views.mjs
Prints one JSON line with the CPU-seconds of both. The pictures are OUT_DIR/before/view.png and OUT_DIR/after/view.png.
Both get the same camera and the same drawing script, the caller's own from draw/ beside this file. Settings and gateway code are the commit's."""
import fcntl, json, os, subprocess, sys, tempfile, time
from concurrent.futures import ThreadPoolExecutor

THREADS = 8  # one side draws at a time, the builder also builds releases
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE + '/draw')
from draw import Renderer


def ready(commit):
    r = subprocess.run([sys.executable, f'{HERE}/keep.py', commit], stdout=subprocess.PIPE, text=True)
    if r.returncode:
        sys.exit(1)
    return r.stdout.split()


def main():
    out, commits, line = sys.argv[1], sys.argv[2:4], sys.stdin.read().strip()
    began = time.time()
    both = [ready(c) for c in commits]
    built = time.time() - began
    os.nice(19)
    os.makedirs(out, exist_ok=True)
    with open('/tmp/cpuw-pairs.lock', 'w') as lock, tempfile.TemporaryDirectory() as work:
        fcntl.flock(lock, fcntl.LOCK_EX)  # two pairs at once would disturb each other's numbers
        waited = time.time() - began - built
        with open(work + '/views', 'w') as f:
            f.write(f'view {line.split(None, 1)[1]}\n')
        # Both prepare at the same time, then they draw one after the other.
        def side(name, folder, program):
            return Renderer(work + '/views', f'{out}/{name}', THREADS, program, folder + '/game')
        with ThreadPoolExecutor() as pool:
            sides = list(pool.map(side, ('before', 'after'), *zip(*both)))
        prepared = max(s.ready() for s in sides)
        runs = [min(row['cpu_s'] for row in s.draw('view', repeat=2)) for s in sides]
        for s in sides:
            s.close()
    print(json.dumps({'cpu_s': runs, 'built_s': round(built), 'waited_s': round(waited), 'prepared_s': round(prepared),
                      'drawn_s': round(time.time() - began - built - waited)}))


main()
