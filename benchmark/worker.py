#!/usr/bin/env python3
"""One benchmark VM: takes a run, does it, sends the numbers and gets the next one in the same answer. Its VM switches off when this ends.

CPUW_QUEUE is the queue's link, CPUW_COOKIE what opens it, CPUW_STARTED the time its VM was asked for.
"""
import http.client, json, os, socket, ssl, subprocess, threading, time, urllib.parse

LINK = urllib.parse.urlparse(os.environ['CPUW_QUEUE'])
COOKIE = os.environ['CPUW_COOKIE']
KEEP = os.path.expanduser('~/kept')
DATA = os.path.expanduser('~/bench-data')  # from the VM image: data/ is the game's maps, world/ the recorded world, cache/ what the game derives from them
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


class Player:
    """The program of one language. Getting ready takes it minutes, so it stays and flies every flight that comes for it."""
    now = None

    def __init__(self, sha, folder):
        settings = {k: v.replace('{game}', f'{DATA}/data').replace('{cache}', f'{DATA}/cache') for k, v in json.load(open(f'{folder}/worker.json')).items()}
        self.sha = sha
        self.it = subprocess.Popen([f'{folder}/player', f'{DATA}/world'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=open(f'{KEEP}/errors', 'w'), text=True,
                                   env={**os.environ, **settings, 'LC_ALL': 'C', 'PERI_SKY_CACHE': f'{DATA}/cache', 'PERI_PLACE_FOLDER': f'{DATA}/world'})

    def fly(self, line):
        try:
            self.it.stdin.write(line + '\n')
            self.it.stdin.flush()
            return json.loads(self.it.stdout.readline())
        except (OSError, ValueError):
            self.stop()
            return {'error': f'the player ended with {self.it.returncode}: ' + open(f'{KEEP}/errors', errors='replace').read()[-300:]}

    def stop(self):
        self.it.kill()
        self.it.wait()
        Player.now = None


def fly(job):
    run, video, film = job['run'], f'{KEEP}/video.mp4', job['run']['n'] < 0
    track = keep('tracks', run['track'])
    if track and not (Player.now and Player.now.sha == run['program']):
        if Player.now:
            Player.now.stop()  # two of them do not fit in the memory
        folder = keep('programs', run['program'], True)
        Player.now = Player(run['program'], folder) if folder else None
    it = Player.now
    if not (track and it):
        return None, b''
    over = threading.Event()

    def still():  # tells the queue that this run lives, and stops it when its code is out of date
        while not over.wait(5):
            if not say('/still', run=run).get('go') and not over.is_set():
                it.it.kill()
                return
    threading.Thread(target=still, daemon=True).start()
    numbers = it.fly(f"{track} {job['pictures']}" + (f' {video}' if film else ''))
    over.set()
    return numbers, open(video, 'rb').read() if film and 'error' not in numbers else b''


os.makedirs(KEEP, exist_ok=True)
os.makedirs(f'{DATA}/cache/heads', exist_ok=True)
subprocess.run(['sudo', 'sysctl', '-q', 'kernel.perf_event_paranoid=1'])  # lets the player count the engine's cycles
cpu = next((l.split(':')[1].strip() for l in open('/proc/cpuinfo') if l.startswith('model name')), '')
job = say('/next', started=float(os.environ.get('CPUW_STARTED') or 0) or None, cpu=f'{cpu} x{os.cpu_count()}')
while job.get('run') or job.get('wait'):
    if job.get('wait'):
        time.sleep(job['wait'])
        job = say('/next', program=Player.now and Player.now.sha)
        continue
    start = time.time()
    numbers, video = fly(job)
    if numbers is None:
        break
    job = say('/next', video, program=Player.now and Player.now.sha, run=job['run'], numbers=numbers, took=time.time() - start)
say('/next', leaving=True)
