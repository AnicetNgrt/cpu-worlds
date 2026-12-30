#!/usr/bin/env python3
"""One benchmark VM: takes a run, does it, sends the numbers and gets the next one in the same answer. Its VM switches off when this ends.

CPUW_QUEUE is the queue's link, CPUW_COOKIE what opens it, CPUW_STARTED the time its VM was asked for.
"""
import http.client, json, os, socket, ssl, subprocess, tarfile, threading, time, urllib.parse

LINK = urllib.parse.urlparse(os.environ['CPUW_QUEUE'])
COOKIE = os.environ['CPUW_COOKIE']
KEEP = os.path.expanduser('~/kept')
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
            tarfile.open(path + '.new').extractall(path + '.out', filter='data')
            os.rename(path + '.out', path)
        else:
            os.chmod(path + '.new', 0o755)
            os.rename(path + '.new', path)
    return path


def fly(job):
    run, video = job['run'], f'{KEEP}/video.mp4'
    player, program, track = keep('programs', job['player']), keep('programs', run['program'], True), keep('tracks', run['track'])
    if not (player and program and track):
        return None, b''
    command = [player, f'{program}/engine', track] + ([video] if job['video'] else [])
    it = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
    over = threading.Event()

    def still():  # tells the queue that this run lives, and stops it when its code is out of date
        while not over.wait(5):
            if not say('/still', run=run).get('go'):
                it.terminate()
                return
    threading.Thread(target=still, daemon=True).start()
    out = it.communicate()[0]
    over.set()
    subprocess.run(['pkill', '-9', '-x', 'engine'])
    try:
        numbers = json.loads(out)
    except ValueError:
        numbers = {'error': f'the player ended with {it.returncode}'}
    return numbers, open(video, 'rb').read() if job['video'] and 'error' not in numbers else b''


os.makedirs(KEEP, exist_ok=True)
subprocess.run(['sudo', 'sysctl', '-q', 'kernel.perf_event_paranoid=1'])  # lets the player count the engine's cycles
cpu = next((l.split(':')[1].strip() for l in open('/proc/cpuinfo') if l.startswith('model name')), '')
job = say('/next', started=float(os.environ.get('CPUW_STARTED') or 0) or None, cpu=f'{cpu} x{os.cpu_count()}')
while job.get('run') or job.get('wait'):
    if job.get('wait'):
        time.sleep(job['wait'])
        job = say('/next')
        continue
    start = time.time()
    numbers, video = fly(job)
    if numbers is None:
        break
    job = say('/next', video, run=job['run'], numbers=numbers, took=time.time() - start)
say('/next', leaving=True)
