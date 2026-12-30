#!/usr/bin/env python3
"""One benchmark VM: takes a run, does it, sends the numbers and gets the next one in the same answer. Its VM switches off when this ends.

worker.py fetch LIST PROGRAM...   only brings this VM's files up to date, for the VM image.
CPUW_QUEUE is the queue's link, CPUW_COOKIE what opens it, CPUW_STARTED the time its VM was asked for.
"""
import hashlib, http.client, json, os, socket, ssl, subprocess, sys, threading, time, urllib.parse

LINK = urllib.parse.urlparse(os.environ['CPUW_QUEUE'])
COOKIE = os.environ['CPUW_COOKIE']
KEEP = os.path.expanduser('~/kept')
DATA = os.path.expanduser('~/bench-data')  # from the VM image: data/ is the game's maps, world/ the recorded world, cache/ what the game derives from them
MOST = 3  # players that fit in the memory at once
PATIENCE = 300  # seconds without the queue until this VM gives up
VM = socket.gethostname()
near = threading.local()  # one open connection per thread
gone = False  # the queue did not answer for PATIENCE seconds


def ask(path, body=None):
    """GET or POST, tried again for PATIENCE seconds. None if the queue is gone."""
    global gone
    until, pause = time.time() + PATIENCE, 0.2
    while not gone:
        try:
            if not getattr(near, 'line', None):
                near.line = http.client.HTTPSConnection(LINK.hostname, timeout=30, context=ssl.create_default_context())
            near.line.request('POST' if body is not None else 'GET', path, body, {'Cookie': COOKIE, 'User-Agent': 'cpuw'})
            answer = near.line.getresponse()
            data = answer.read()
            if answer.status == 200:
                return data
            raise OSError(answer.status)
        except (OSError, http.client.HTTPException):
            near.line = None
            gone = time.time() > until
            time.sleep(pause)
            pause = min(pause * 2, 10)


def say(path, video=b'', **what):
    data = ask(path, json.dumps({'vm': VM, **what}).encode() + b'\n' + video)
    return json.loads(data) if data else {'go': False}


def keep(kind, sha, unpack=False):
    """A file or folder of the queue, fetched once."""
    path = f'{KEEP}/{kind}-{sha}'
    if not os.path.exists(path):
        data = ask(f'/{kind}/{sha}')
        if data is None:
            return None
        open(path + '.new', 'wb').write(data)
        if unpack:
            os.makedirs(path + '.out', exist_ok=True)
            subprocess.run(['tar', 'xf', path + '.new', '-C', path + '.out'], check=True)
            os.remove(path + '.new')
            os.rename(path + '.out', path)
        else:
            os.chmod(path + '.new', 0o755)
            os.rename(path + '.new', path)
    return path


def maps(list):
    """Fetches the maps that are missing here: the game starts without some of them and draws a world without its lakes."""
    with open(keep('programs', list)) as f:
        for path, size, sha in json.load(f):
            path = f'{DATA}/data/{path}'
            if os.path.exists(path) and os.path.getsize(path) == size:
                continue
            os.makedirs(os.path.dirname(path), exist_ok=True)
            data = ask(f'/data/{sha}')
            if data is None or hashlib.sha256(data).hexdigest() != sha:
                raise SystemExit(f'{path} did not arrive')
            with open(path, 'wb') as f:
                f.write(data)


class Player:
    """The program of one language. Getting ready takes it minutes, so it stays and flies every flight that comes for it."""
    all = {}  # by the program's sha256

    def __init__(self, sha, towns, folder):
        settings = {k: v.replace('{game}', f'{DATA}/data').replace('{cache}', f'{DATA}/cache') for k, v in json.load(open(f'{folder}/worker.json')).items()}
        self.sha, self.towns, self.errors = sha, set(towns), f'{KEEP}/errors-{sha[:8]}'
        # Only the towns that its flights need: all of them take minutes and most of the memory.
        index = settings['PERI_CIV_PLACES']
        settings['PERI_CIV_PREPAREFIRST'] = ','.join(towns)
        settings['PERI_CIV_PLACES'] = f'{os.path.dirname(index)}/some-{sha[:8]}.txt'
        open(settings['PERI_CIV_PLACES'], 'w').writelines(l for l in open(index) if l.split()[0] != 'place' or l.split()[1] in towns)
        self.it = subprocess.Popen([f'{folder}/player', f'{DATA}/world'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=open(self.errors, 'w'), text=True,
                                   env={**os.environ, **settings, 'LC_ALL': 'C', 'PERI_SKY_CACHE': f'{DATA}/cache', 'PERI_PLACE_FOLDER': f'{DATA}/world'})
        Player.all[sha] = self

    def wait(self):
        """Until it is ready, so that it does not disturb another one that draws."""
        while self.it.poll() is None and 'PLAYER ready' not in open(self.errors, errors='replace').read():
            time.sleep(1)

    def fly(self, line):
        try:
            self.it.stdin.write(line + '\n')
            self.it.stdin.flush()
            for said in self.it.stdout:  # the game prints a few lines of its own
                if said.startswith(('{"pictures"', '{"error"')):
                    return json.loads(said)
            raise OSError
        except (OSError, ValueError):
            self.stop()
            return {'error': f'the player ended with {self.it.returncode}: ' + open(self.errors, errors='replace').read()[-300:]}

    def stop(self):
        self.it.kill()
        self.it.wait()
        Player.all.pop(self.sha, None)


def differ(ours, right, size):
    """For each picture the share of its pixels that differ from the right one by more than 2 of 255 in any colour, and the
    highest such share in any square of 16 x 16 pixels."""
    import numpy
    w, h = size
    out = []
    with open(ours, 'rb') as f, open(right, 'rb') as g:
        while a := f.read(w * h * 3):
            a, b = (numpy.frombuffer(d, numpy.uint8).reshape(h, w, 3).astype(numpy.int16) for d in (a, g.read(w * h * 3)))
            far = (abs(a - b) > 2).any(axis=2)
            sums = numpy.pad(far.cumsum(0).cumsum(1), ((1, 0), (1, 0)))
            squares = sums[16:, 16:] - sums[:-16, 16:] - sums[16:, :-16] + sums[:-16, :-16]
            out.append([round(float(far.mean()), 5), round(float(squares.max()) / 256, 3)])
    return out


def compare(numbers, shown, job, run):
    """Sets numbers['off'], see differ(). The first run of C++ makes the right pictures: returns them, packed without loss."""
    raw = ['-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', '{}x{}'.format(*numbers['size'])]
    if run['n'] == 0 and run['language'] == 'cpp':
        subprocess.run(['ffmpeg', '-v', 'error', '-y', *raw, '-i', shown, '-c:v', 'libx264rgb', '-qp', '0', '-preset', 'fast', shown + '.mkv'], check=True, stdin=subprocess.DEVNULL)
        with open(shown + '.mkv', 'rb') as f:
            return f.read()
    if numbers['marks'] == job['right']['marks']:
        numbers['off'] = [[0, 0]] * len(numbers['marks'])
    elif packed := keep('right', job['right']['kept']):
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', packed, *raw[:4], shown + '.right'], check=True, stdin=subprocess.DEVNULL)
        numbers['off'] = differ(shown, shown + '.right', numbers['size'])
        os.remove(packed)
    return b''


def do(job):
    """Flies the job's flight in each of its languages, one after the other in the queue's order. False if the queue is gone."""
    runs, film, shown, over = job['runs'], f'{KEEP}/film.mp4', f'{KEEP}/shown', threading.Event()
    left = list(runs)

    def still():  # tells the queue that this job lives, and stops it when its code is out of date
        while not over.wait(5):
            if not say('/still', runs=left).get('go') and left and not over.is_set():
                for player in list(Player.all.values()):
                    player.it.kill()
                return
    threading.Thread(target=still, daemon=True).start()
    try:
        maps(job['data'])
        track = keep('tracks', runs[0]['track'])
        wanted = {run['program']: run for run in runs}
        for sha, player in list(Player.all.items()):
            if sha in wanted and not set(wanted[sha]['towns']) <= player.towns or sha not in wanted and len({*Player.all, *wanted}) > MOST:
                player.stop()
        for sha, run in wanted.items():
            if sha not in Player.all:
                folder = keep('programs', sha, True)
                if not (track and folder):
                    return False
                Player(sha, run['load'], folder)
        for player in list(Player.all.values()):
            player.wait()
        for run in runs:
            start, timed, sent = time.time(), run['n'] >= 0, b''
            player = Player.all.get(run['program'])
            numbers = player.fly(f"{track} {job['pictures']} {shown if timed else film}") if player else {'error': 'its player ended before'}
            numbers['noise'] = round(numbers.get('stolen_s', 0) / max(0.1, numbers.get('drawing_s', 0)) / os.cpu_count(), 4)
            numbers['towns'] = len(player.towns) if player else 0
            if 'error' not in numbers:
                sent = compare(numbers, shown, job, run) if timed else open(film, 'rb').read()
            say('/result', sent, job=job['job'], run=run, numbers=numbers, took=time.time() - start)
            left.remove(run)
    finally:
        over.set()
    return not gone


os.makedirs(KEEP, exist_ok=True)
os.makedirs(f'{DATA}/cache/heads', exist_ok=True)
if sys.argv[1:2] == ['fetch']:
    maps(sys.argv[2])
    for sha in sys.argv[3:]:
        assert os.path.exists(keep('programs', sha, True) + '/player')
    sys.exit(0)
subprocess.run(['sudo', 'sysctl', '-q', 'kernel.perf_event_paranoid=1'])  # lets the player count the engine's cycles
cpu = next((l.split(':')[1].strip() for l in open('/proc/cpuinfo') if l.startswith('model name')), '')
while True:
    job = say('/next', players={sha: sorted(p.towns) for sha, p in Player.all.items()}, started=float(os.environ.get('CPUW_STARTED') or 0) or None, cpu=f'{cpu} x{os.cpu_count()}')
    if job.get('wait'):
        time.sleep(job['wait'])
    elif not job.get('runs') or not do(job):
        break
say('/next', leaving=True)
