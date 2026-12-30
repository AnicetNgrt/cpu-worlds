"""Runs for ever on the builder VM, as cpuw-pairs. Keeps the draw program of the last 20 commits on main, so that tools/pair has them at once.
Commits with the same renderer share one program. Its name is a hash of the folders it is built from.
usage: keep.py            watch main
       keep.py COMMIT     print the folder of this commit, build it first if it is not there
Builds go one at a time. One that somebody waits for goes before those of main."""
import fcntl, hashlib, os, shutil, subprocess, sys, time

HOME = os.path.expanduser('~/cpuw/pairs')
GIT = os.path.expanduser('~/cpuw/main.git')
KEEP, JOBS = 20, 8
BUILT_FROM = ('build.py', 'data.json', 'settings/worker.json', 'scene', 'core', 'worker', 'places', 'traffic', 'cable')


def git(*a, **k):
    return subprocess.run(['git', '-C', GIT, *a], capture_output=True, check=True, **k).stdout


def commit_of(name):
    return git('rev-parse', '--verify', name + '^{commit}').decode().strip()


def key(commit):
    """None if this commit has no draw program yet."""
    r = subprocess.run(['git', '-C', GIT, 'rev-parse', f'{commit}:game/worker/server/draw.cpp', *(f'{commit}:game/{p}' for p in BUILT_FROM)], capture_output=True)
    return hashlib.sha256(r.stdout).hexdigest()[:16] if r.returncode == 0 else None


def unpack(commit, to, *paths):
    tmp = f'{to}.{os.getpid()}'
    shutil.rmtree(tmp, ignore_errors=True)
    os.makedirs(tmp)
    subprocess.run(['tar', '-xf', '-', '-C', tmp], input=git('archive', commit, *paths), check=True)
    shutil.rmtree(to, ignore_errors=True)
    os.rename(tmp, to)


def ready(commit, waited_for=True):
    """The commit's own settings and camera code, and its program. Builds what is missing."""
    k = key(commit)
    if not k:
        sys.exit(f'{commit[:8]} has no game/worker/server/draw.cpp, so it cannot draw')
    program, folder = f'{HOME}/programs/{k}', f'{HOME}/commits/{commit}'
    if not os.path.exists(folder):
        unpack(commit, folder, 'game/server', 'game/settings', 'game/config.json')
    land = folder + '/game/server/land.node'  # the ground as the gateway's own code asks for it
    if not os.path.exists(program) or not os.path.exists(land):
        with open(HOME + '/waiting', 'w') as waiting, open(HOME + '/building', 'w') as lock:
            if waited_for:
                fcntl.flock(waiting, fcntl.LOCK_SH)
            fcntl.flock(lock, fcntl.LOCK_EX)
            if not os.path.exists(program):
                build(commit, k, 'draw', program)
            if not os.path.exists(land):
                build(commit, k, 'land.node', land, 'land')
    os.utime(folder)
    os.utime(program)
    return folder, program


def build(commit, k, made, to, *names):
    began, out = time.time(), HOME + '/build'
    os.makedirs(out, exist_ok=True)
    shared = os.path.expanduser('~/cpuw-build/objects')  # the same objects as every other build on this VM
    os.makedirs(shared, exist_ok=True)
    if not os.path.islink(out + '/objects'):
        os.symlink(shared, out + '/objects')
    unpack(commit, HOME + '/source', 'game')
    log = f'{HOME}/log-{k}-{made}.txt'
    with open(log, 'w') as f:
        r = subprocess.run(['nice', 'python3', HOME + '/source/game/build.py', '--jobs', str(JOBS), *names], stdout=f, stderr=f, env={**os.environ, 'CPUW_BUILD': out})
    if r.returncode:
        tail = open(log).read()[-1500:]
        sys.exit(f'{commit[:8]} does not build:\n{tail}')
    shutil.move(f'{out}/{made}', to)
    print(f'{made} of {commit[:8]} built in {time.time() - began:.0f} s', file=sys.stderr, flush=True)


def prune(commits):
    wanted = {key(c) for c in commits}
    for folder, keep in (('commits', set(commits)), ('programs', wanted)):
        for n in os.listdir(f'{HOME}/{folder}'):
            p = f'{HOME}/{folder}/{n}'
            if n not in keep and time.time() - os.path.getmtime(p) > 86400:  # a commit that is not on main stays a day
                shutil.rmtree(p) if os.path.isdir(p) else os.remove(p)


def somebody_waits():
    with open(HOME + '/waiting', 'w') as f:
        try:
            fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            return True
    return False


def watch():
    done, broken = None, set()
    while True:
        try:
            main = commit_of('refs/heads/main')
            if main != done and not somebody_waits():
                commits = git('rev-list', '--first-parent', '-n', str(KEEP), main).decode().split()
                for c in commits:  # the newest first: it is what everyone compares with
                    k = key(c)
                    if k and k not in broken and not os.path.exists(f'{HOME}/programs/{k}'):
                        if subprocess.run([sys.executable, __file__, c, 'later'], stdout=subprocess.DEVNULL).returncode:
                            broken.add(k)
                        break
                else:
                    prune(commits)
                    done = main
                    continue
                continue  # look at main again before the next one
        except Exception as e:
            print(repr(e), file=sys.stderr, flush=True)
        time.sleep(2)


for d in ('programs', 'commits'):
    os.makedirs(f'{HOME}/{d}', exist_ok=True)
if len(sys.argv) > 1:
    print(*ready(commit_of(sys.argv[1]), sys.argv[2:] != ['later']))
else:
    watch()
