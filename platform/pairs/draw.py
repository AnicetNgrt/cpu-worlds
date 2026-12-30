"""Runs on the builder VM, started by tools/pair: draws one view with the programs of two commits.
usage: draw.py OUT_DIR BEFORE AFTER < one line for game/draw/views.mjs
Prints one JSON line with the CPU-seconds of both. The pictures are OUT_DIR/before.png and after.png.
Both get the same camera and the same drawing script, the caller's own from draw/ beside this file. Settings and gateway code are the commit's."""
import fcntl, json, os, shutil, subprocess, sys, tempfile, time

THREADS = 8  # the builder also builds releases
HERE = os.path.dirname(os.path.abspath(__file__))


def ready(commit):
    r = subprocess.run([sys.executable, f'{HERE}/keep.py', commit], stdout=subprocess.PIPE, text=True)
    if r.returncode:
        sys.exit(1)
    return r.stdout.split()


def main():
    out, commits, line = sys.argv[1], sys.argv[2:4], sys.stdin.read().strip()
    began = time.time()
    both = [ready(c) for c in commits]
    built, runs = time.time() - began, []
    os.makedirs(out, exist_ok=True)
    with open('/tmp/cpuw-pairs.lock', 'w') as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)  # two pairs at once would disturb each other's numbers
        waited = time.time() - began - built
        with tempfile.TemporaryDirectory() as work:
            for name, (folder, program) in zip(('before', 'after'), both):
                with open(work + '/views', 'w') as f:
                    f.write(f'{name} {line.split(None, 1)[1]}\n')
                game = f'{work}/{name}/game'
                shutil.copytree(HERE + '/draw', game + '/draw')
                for n in ('server', 'settings', 'config.json'):
                    os.symlink(f'{folder}/game/{n}', f'{game}/{n}')
                r = subprocess.run(['nice', 'python3', game + '/draw/draw.py', work + '/views', out, '--program', program, '--threads', str(THREADS), '--repeat', '2'],
                                   capture_output=True, text=True)
                rows = [json.loads(l) for l in r.stdout.splitlines() if l.startswith('{"name"')]
                if r.returncode or not rows or not os.path.exists(f'{out}/{name}.png'):
                    why = open(out + '/errors.txt').read()[-600:] if os.path.exists(out + '/errors.txt') else ''
                    sys.exit(f'The {name} program did not draw. {r.stderr[-600:]}\n{why}')
                runs.append(min(x['cpu_s'] for x in rows))
    print(json.dumps({'cpu_s': runs, 'built_s': round(built), 'waited_s': round(waited), 'drawn_s': round(time.time() - began - built - waited)}))


main()
