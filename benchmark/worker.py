#!/usr/bin/env python3
"""One benchmark VM: takes a run, does it, sends the numbers and gets the next one in the same answer. Its VM switches off when this ends.

worker.py fetch   only brings this VM's files up to date and starts the program once. What it then has in world/, cache/ and python/ is what new VMs start with, see benchmark/run.
CPUW_QUEUE is the queue's link, CPUW_COOKIE what opens it, CPUW_STARTED the time its VM was asked for.
"""
import base64, concurrent.futures, errno, hashlib, http.client, importlib, json, os, re, resource, socket, ssl, subprocess, sys, threading, time, traceback, urllib.parse, zlib

LINK = urllib.parse.urlparse(os.environ['CPUW_QUEUE'])
COOKIE = os.environ['CPUW_COOKIE']
KEEP = os.path.expanduser('~/kept')
DATA = os.path.expanduser('~/bench-data')  # data/ is the game's maps. world/, the recorded world, cache/, what the game derives from both, and python/, which is numpy, come packed in one file, see start()
sys.path.insert(0, f'{DATA}/python')
MOST = 3  # players that fit in the memory at once,
HEAVY = 15  # but only two with so many towns: 25 of them take 7 to 11 GB, and 17 while they get ready. Up to 10 towns take 6 to 8. The VM has 31, and wants 4 for the land file
STACK = 64 << 20  # bytes for the first thread, which draws like the others. Those get as much from the game itself, see game/worker/server/main.cpp
PATIENCE = 600  # seconds without a sensible answer of the queue until this VM gives up
IDLE = 900  # seconds without work until this VM ends, whoever else is there. A VM that waits for checks hears another number, `stay`
VM = socket.gethostname()
LIKE = 'getconf GNU_LIBC_VERSION; for f in fma avx2; do grep -m1 "^flags" /proc/cpuinfo | grep -qw $f || echo "the processor lacks $f"; done'  # The last bit of sin, exp and others depends on these. line.py and platform/deploy/builder/game.mjs have the same line
NOTES = 20  # lines of one flight that are kept
CODE = hashlib.sha256(open(__file__, 'rb').read()).hexdigest()
near = threading.local()  # one open connection per thread
step, coming = 'work', set()  # what this VM waits for or does, and the maps that come just now: the queue says it of VMs that give no result
gone = ''  # what the queue did not answer for PATIENCE seconds


def ask(path, body=None, sense=lambda data: data):
    """GET or POST, tried again for PATIENCE seconds, also when `sense` fails on the answer or gives None. None if the queue is gone."""
    global gone
    until, pause = time.time() + PATIENCE, 0.2
    while not gone:
        try:
            if not getattr(near, 'line', None):
                near.line = http.client.HTTPSConnection(LINK.hostname, timeout=30, context=ssl.create_default_context())
            near.line.request('POST' if body is not None else 'GET', path, body, {'Cookie': COOKIE, 'User-Agent': 'cpuw'})
            answer = near.line.getresponse()
            data = answer.read()
            if answer.status == 404 and path.startswith('/right/') and b'nothing here' in data:
                return None  # the queue is there, but these pictures are not
            if answer.status == 200 and (made := sense(data)) is not None:
                return made
            raise OSError(f'{path}: {answer.status} {data[:80]}')
        except (OSError, ValueError, http.client.HTTPException) as why:
            near.line = None
            if time.time() > until:
                gone = f'no answer to {path} for {PATIENCE} s: {why!r}'
            time.sleep(pause)
            pause = min(pause * 2, 10)


SAYS = {'go', 'wait', 'runs', 'renew', 'test'}  # each answer of the queue has one of these


def say(path, video=b'', **what):
    def sense(data):  # something between here and the queue may answer in its place
        said = json.loads(data)
        return said if isinstance(said, dict) and (path in ('/result', '/pass') or said.keys() & SAYS) else None
    return ask(path, json.dumps({'vm': VM, **what}).encode() + b'\n' + video, sense) or {'go': False}


def leave(why):
    """This VM's last word, before it switches off: then the queue does not take it for one that fell silent. It is tried once more when the queue seemed gone."""
    global gone, PATIENCE
    gone, PATIENCE = '', 0
    say('/next', leaving=why[-500:])


def whole(sha):
    """Takes only the file of this name. A link that breaks can end a file early without an error."""
    return lambda data: data if hashlib.sha256(data).hexdigest() == sha else None


one_at_a_time = threading.RLock()  # two threads never fetch the same file


def keep(kind, sha, unpack=False):
    """A file or folder of the queue, fetched once."""
    path = f'{KEEP}/{kind}-{sha}'
    if os.path.exists(path):
        return path
    with one_at_a_time:
        if os.path.exists(path):
            return path
        if unpack:
            def use(file):
                if same(file, sha):
                    os.makedirs(path + '.out', exist_ok=True)
                    return not subprocess.run(['tar', 'xf', file, '-C', path + '.out']).returncode
            if not passed(sha, use):
                return None
            os.rename(path + '.out', path)
            return path
        data = ask(f'/{kind}/{sha}', sense=whole(sha))
        if data is None:
            return None
        with open(path + '.new', 'wb') as f:
            f.write(data)
        os.rename(path + '.new', path)
    return path


def same(path, sha):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        while part := f.read(1 << 22):
            h.update(part)
    return h.hexdigest() == sha


sure = set()  # maps that were compared already
WHOLE = 50 << 20  # bytes. A bigger map never comes as it is over the queue's link: 180 VMs that each fetched one of 3.8 GB got 1 MB/s
holds = {}  # {path: a lock}: two lists are checked at once, and a map that both lack comes once
few = threading.Semaphore(2)  # maps fetched at once: 380 VMs with 32 each brought the queue's link from 190 to 8 MB/s
checks = {}  # {list: the check of its maps, which goes on beside the first start}
beginning = threading.Lock()  # for `checks`


def files(list):
    with open(keep('programs', list)) as f:
        return [(f'{DATA}/data/{path}', size, sha, older) for path, size, sha, older in json.load(f)]


def learn():
    """The key with which VMs pass patches on to each other. It opens nothing but this folder of patches."""
    pair = ask('/key', sense=json.loads)
    os.makedirs(f'{KEEP}/patches', exist_ok=True)
    with open(f'{KEEP}/pass', 'w', opener=lambda path, flags: os.open(path, flags, 0o600)) as f:
        f.write(pair['key'])
    with open(os.path.expanduser('~/.ssh/authorized_keys'), 'a+') as f:
        f.seek(0)
        if pair['public'] not in f.read():
            f.write(f'\nrestrict,command="cd {KEEP}/patches && case \\"$SSH_ORIGINAL_COMMAND\\" in *[!0-9a-f-]*|-*|\\"\\") exit 1;; esac; exec cat \\"$SSH_ORIGINAL_COMMAND\\"" ' + pair['public'] + '\n')


def passed(name, use):
    """Brings a patch or a program, by its name in the queue's folder, and gives it on to other VMs. The queue says which VM has it. use(file) checks it
    and makes of it what this VM needs. Whether it was right."""
    file, bad, until = f'{KEEP}/patches/{name}', None, time.time() + PATIENCE
    while time.time() < until and not gone:
        said = say('/pass', name=name, address=address, bad=bad)
        if 'none' in said:  # the queue has no such patch
            return False
        if 'from' not in said:
            time.sleep(said.get('wait', 1))
            continue
        with open(file + '.new', 'wb') as f:
            took = subprocess.run(['timeout', '280', 'ssh', '-i', f'{KEEP}/pass', '-c', 'aes128-ctr', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=5', '-o', 'StrictHostKeyChecking=no',
                                   '-o', 'UserKnownHostsFile=/dev/null', '-o', 'IdentitiesOnly=yes', f"user@{said['from']}", name], stdout=f, stderr=subprocess.DEVNULL)  # its sha256 says whether it was the right one
        if not took.returncode and use(file + '.new'):
            os.rename(file + '.new', file)
            say('/pass', name=name, address=address, got=True)
            return True
        bad = said['from']
    return False


def patched(sha, path, old_path, old):
    """Makes the new map from an older one that this VM has, or from nothing, with a patch. True if it is right. A map can be bigger
    than the memory that the players leave, so nothing here holds a whole one."""
    old_path = old_path and f'{DATA}/data/{old_path}'
    if old_path and not (os.path.exists(old_path) and same(old_path, old)):
        return False

    def use(patch):
        h = hashlib.sha256()
        with subprocess.Popen(['zstd', '-dcq', '--long=30', *([f'--patch-from={old_path}'] if old_path else []), patch], stdout=subprocess.PIPE) as made, open(path + '.new', 'wb') as f:
            while part := made.stdout.read(1 << 22):
                h.update(part)
                f.write(part)
        if h.hexdigest() == sha:
            os.rename(path + '.new', path)
            return True
    return passed(f'{sha}-{old}', use)


def start():
    """A new VM has nothing of ours. This brings all that is no map and no program, packed, from another VM. Whether it is there."""
    if os.path.exists(f'{DATA}/world'):
        return True
    sha, new = ask('/start', sense=lambda said: json.loads(said)['start']), f'{DATA}/start'

    def use(file):
        os.makedirs(new, exist_ok=True)
        return same(file, sha) and not subprocess.run(['tar', 'xf', file, '-C', new]).returncode
    if not sha or not passed(sha, use):
        return False
    for folder in sorted(os.listdir(new)):  # world/ last: it says that all is there
        os.rename(f'{new}/{folder}', f'{DATA}/{folder}')
    importlib.invalidate_caches()  # python/ was not there when the first modules were looked for
    return True


def maps(list):
    """Makes this VM's maps those of the list, compared byte for byte. True if one was not right."""
    def one(path, size, sha, older):
        with holds.setdefault(path, threading.Lock()):
            if (path, sha) in sure or os.path.exists(path) and same(path, sha):
                sure.add((path, sha))
                return False
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with few:
                coming.add(os.path.basename(path))
                try:
                    fetch(path, size, sha, older)
                finally:
                    coming.discard(os.path.basename(path))
            sure.add((path, sha))
            return True

    def fetch(path, size, sha, older):
        if older and patched(sha, path, *older) or size > WHOLE and patched(sha, path, '', '0'):
            return
        if size > WHOLE:
            raise RuntimeError(f'{path}: {size >> 20} MB, and no VM gives it packed')
        data = ask(f'/data/{sha}', sense=whole(sha))
        if data is None:
            raise RuntimeError(f'{path} is not the map that the game uses')
        with open(path + '.new', 'wb') as f:
            f.write(data)
        os.rename(path + '.new', path)
    with concurrent.futures.ThreadPoolExecutor(32) as pool:
        return any([*pool.map(lambda row: one(*row), files(list))])


def check(list):
    """Begins the check of the maps, once for each list. It goes on while the players get ready, if all maps are there."""
    with beginning:
        if list not in checks:
            checks[list] = concurrent.futures.ThreadPoolExecutor(1).submit(maps, list)
        return checks[list]


def prepare(said):
    """Fetches what the next version of the game needs while this VM still flies the one of now."""
    if ahead := said.get('ahead'):
        check(ahead['data'])
        if ahead['program'] and ahead['program'] not in begun:
            begun.add(ahead['program'])
            threading.Thread(target=keep, args=('programs', ahead['program'], True), daemon=True).start()
    return said


begun = set()  # programs that were fetched ahead


class Player:
    """The program of one language. Getting ready takes it minutes, so it stays and flies every flight that comes for it."""
    all = {}  # by the program's sha256
    ended = None  # why worker.py ended it

    def __init__(self, sha, towns, folder):
        settings = {k: v.replace('{game}', f'{DATA}/data').replace('{cache}', f'{DATA}/cache') for k, v in json.load(open(f'{folder}/worker.json')).items()}
        self.sha, self.towns, self.errors, self.flew = sha, towns, f'{KEEP}/errors-{sha[:8]}', []  # the flights of this process
        # Exactly the towns of the flight's worlds. All of them take minutes and most of the memory, and one more or less can change a few pixels.
        index = settings['PERI_CIV_PLACES']
        settings['PERI_CIV_PREPAREFIRST'] = ','.join(towns)
        settings['PERI_CIV_PLACES'] = f'{os.path.dirname(index)}/some-{sha[:8]}.txt'
        open(settings['PERI_CIV_PLACES'], 'w').writelines(l for l in open(index) if l.split()[0] != 'place' or l.split()[1] in towns)
        self.it = subprocess.Popen([f'{folder}/player', f'{DATA}/world'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=open(self.errors, 'w'), text=True,
                                   preexec_fn=lambda: (resource.setrlimit(resource.RLIMIT_STACK, (STACK, resource.getrlimit(resource.RLIMIT_STACK)[1])), resource.setrlimit(resource.RLIMIT_CORE, (0, 0))),
                                   env={**os.environ, **settings, 'LC_ALL': 'C', 'PERI_SKY_CACHE': f'{DATA}/cache', 'PERI_PLACE_FOLDER': f'{DATA}/world'})
        Player.all[sha] = self

    @staticmethod
    def hand_over():
        """Writes down the players, so that the worker.py that takes this one's place in the same process goes on with them."""
        rows = []
        for player in Player.all.values():
            for pipe in (player.it.stdin, player.it.stdout):
                os.set_inheritable(pipe.fileno(), True)
            rows.append([player.sha, player.towns, player.errors, player.it.pid, player.it.stdin.fileno(), player.it.stdout.fileno(), player.flew])
        with open(f'{KEEP}/players.json', 'w') as f:
            json.dump([os.getpid(), rows], f)

    @staticmethod
    def take_over():
        try:
            with open(f'{KEEP}/players.json') as f:
                mine, rows = json.load(f)
            os.remove(f.name)
        except FileNotFoundError:
            return
        for sha, towns, errors, pid, to, back, *flew in rows if mine == os.getpid() else ():
            player, it = Player.__new__(Player), subprocess.Popen.__new__(subprocess.Popen)
            it.args, it.pid, it.returncode, it._child_created, it._waitpid_lock, it.stderr = [], pid, None, True, threading.Lock(), None
            it.stdin, it.stdout = os.fdopen(to, 'w'), os.fdopen(back)
            player.sha, player.towns, player.errors, player.it, player.flew = sha, towns, errors, it, flew[0] if flew else []
            Player.all[sha] = player

    def wait(self):
        """Until it is ready, so that it does not disturb another one that draws."""
        while self.it.poll() is None and 'PLAYER ready' not in open(self.errors, errors='replace').read():
            time.sleep(1)

    def notes(self, since):
        """[picture, words] of the first lines that the program wrote as "NOTE words" from this place in its errors on. The number of a picture is written when it is done."""
        out, new = [], []
        with open(self.errors, errors='replace') as f:
            f.seek(since)
            for l in f:
                if l.startswith('NOTE ') and len(out) + len(new) < NOTES:
                    new.append(l[5:305].strip())
                elif new and (done := re.match(r'PLAYER picture (\d+)', l)):
                    out, new = out + [[int(done[1]), words] for words in new], []
        return out + [[None, words] for words in new]

    def memory(self, reset=False):
        """[the most memory in MB since the last reset, with the pages of the maps that it reads, and what it holds now without them], or None if it has ended."""
        try:
            if reset:
                with open(f'/proc/{self.it.pid}/clear_refs', 'w') as f:
                    f.write('5')
            with open(f'/proc/{self.it.pid}/status') as f:
                have = dict(l.split(':', 1) for l in f)
            return [int(have[k].split()[0]) >> 10 for k in ('VmHWM', 'RssAnon')]
        except (OSError, KeyError):
            return None

    def reap(self, seconds):
        """Waits until it has ended. The most memory that it ever had, in MB: only the one who takes its end is told. None if it still runs."""
        until = time.time() + seconds
        while self.it.returncode is None and time.time() < until:
            try:
                pid, status, used = os.wait4(self.it.pid, os.WNOHANG)
            except ChildProcessError:  # another thread was faster
                self.it.poll()
                break
            if pid:
                self.it.returncode = os.waitstatus_to_exitcode(status)
                return used.ru_maxrss >> 10
            time.sleep(0.05)

    def cause(self, peak):
        """Who ended it, if it did not end by itself: worker.py, or the system for lack of memory. And its memory."""
        said = subprocess.run(['sudo', 'journalctl', '-k', '--since', '-60s', '--no-pager', '-o', 'cat', '-g', f'Killed process {self.it.pid} '], capture_output=True, text=True).stdout.strip() if self.it.returncode == -9 else ''
        who = self.ended or said[-400:] or ('nobody knows who ended it' if self.it.returncode == -9 else '')
        return '. '.join(filter(None, (who, peak and f'It had up to {peak} MB'))) + '. '

    def fly(self, line):
        since = os.path.getsize(self.errors)
        self.memory(reset=True)
        numbers = self.flown(line)
        if has := self.memory():
            numbers['peak_mb'], numbers['own_mb'] = has
        if notes := self.notes(since):
            numbers['notes'] = notes
        return numbers

    def flown(self, line):
        try:
            self.it.stdin.write(line + '\n')
            self.it.stdin.flush()
            for said in self.it.stdout:  # the game prints a few lines of its own
                if said.startswith(('{"pictures"', '{"error"')):
                    return json.loads(said)
            raise OSError
        except ValueError:
            self.stop()
            return {'error': f'the answer of the player cannot be read: {said[:600]}'}
        except OSError:
            peak = self.reap(10)  # it is ending by itself, and how it does is what we want to know
            if self.it.returncode is None:
                self.ended = 'worker.py ended it, because it said nothing more and still ran after 10 s'
                self.it.kill()
                peak = self.reap(60)
            self.stop()
            said = open(self.errors, errors='replace').read()
            crash = said.find('PLAYER died of signal')  # see player.cpp. Without that the system may still know where it was
            if crash < 0 and self.it.returncode in (-7, -11):
                said += subprocess.run("sudo journalctl -k --since -60s --no-pager -o cat | grep segfault | tail -n 1", shell=True, capture_output=True, text=True).stdout
            return {'error': f'the player ended with {self.it.returncode}: {self.cause(peak)}' + (said[max(0, crash - 200):crash + 6000] if crash >= 0 else said[-400:])}

    def stop(self):
        self.it.kill()
        self.it.wait()
        Player.all.pop(self.sha, None)


def group(far):
    """Pixels in the largest connected group. Neighbours at the corners count."""
    import numpy
    step = numpy.diff(numpy.pad(far, ((0, 0), (1, 1))).astype(numpy.int8), axis=1)
    rows, starts = numpy.nonzero(step == 1)
    ends = numpy.nonzero(step == -1)[1]
    of, size = list(range(len(rows))), (ends - starts).tolist()  # one for each run of pixels in a row

    def top(i):
        while of[i] != i:
            of[i] = i = of[of[i]]
        return i
    rows, starts, ends, above = rows.tolist(), starts.tolist(), ends.tolist(), 0
    for i, y in enumerate(rows):
        while rows[above] < y - 1 or rows[above] == y - 1 and ends[above] < starts[i]:
            above += 1
        j = above
        while rows[j] == y - 1 and starts[j] <= ends[i]:
            a, b = top(i), top(j)
            if a != b:
                of[b] = a
                size[a] += size[b]
            j += 1
    return max(size, default=0)


def differ(ours, right, size):
    """For each picture how far it is from the right one: the share of its pixels that differ, the largest difference in one
    colour, the pixels of the largest connected group of them, or just all of them if they are more than one in fifty, and the highest share
    in any square of 32 x 32."""
    import numpy
    w, h = size
    out = []
    with open(ours, 'rb') as f, open(right, 'rb') as g:
        while a := f.read(w * h * 3):
            a, b = (numpy.frombuffer(d, numpy.uint8).reshape(h, w, 3).astype(numpy.int16) for d in (a, g.read(w * h * 3)))
            apart = abs(a - b).max(axis=2)
            far = apart > 0
            sums = numpy.pad(far.cumsum(0).cumsum(1), ((1, 0), (1, 0)))
            squares = sums[32:, 32:] - sums[:-32, 32:] - sums[32:, :-32] + sums[:-32, :-32]
            out.append([round(float(far.mean()), 6), int(apart.max()), group(far) if far.mean() < 0.02 else int(far.sum()), round(float(squares.max()) / 1024, 4)])
    return out


def compare(numbers, shown, job, run):
    """Sets numbers['off'], see differ(), and with which pictures that was. A run of C++ that draws others than the right ones, or the first
    ones, returns its own, packed without loss: they are the right ones once most runs draw them. A flight of a check is compared with the same
    one of the version that players have, and returns its pictures if they are others."""
    raw, right, there, own = ['-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', '{}x{}'.format(*numbers['size'])], job['right'], shown + '.right', b''
    same = right and numbers['marks'] == right['marks']
    if run['language'] in ('cpp', 'check') and not (same and right['kept']):
        subprocess.run(['ffmpeg', '-v', 'error', '-y', *raw, '-i', shown, '-c:v', 'libx264rgb', '-qp', '0', '-preset', 'fast', shown + '.mkv'], check=True, stdin=subprocess.DEVNULL)
        with open(shown + '.mkv', 'rb') as f:
            own = f.read()
        if same or not right:
            os.rename(shown, there)  # for the other languages of this job
        if not right:
            job['right'] = {'marks': numbers['marks'], 'kept': None}
            return own
    if not right:
        return own
    if not same and right['kept'] and (packed := keep('right', right['kept'])):
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', packed, *raw[:4], there], check=True, stdin=subprocess.DEVNULL)
        os.remove(packed)
    if same or os.path.exists(there):  # if not, the queue gives the run out again
        numbers['against'] = right['marks']
        numbers['off'] = [[0, 0, 0, 0]] * len(numbers['marks']) if same else differ(shown, there, numbers['size'])
    return own


def do(job):
    """Flies the job's flight in each of its languages, one after the other in the queue's order. False if the queue is gone."""
    global step, gone
    runs, film, shown, over, off = job['runs'], f'{KEEP}/film.mp4', f'{KEEP}/shown', threading.Event(), threading.Event()  # off: the queue does not want it any more
    left = list(runs)

    def still():  # tells the queue that this VM lives, until the job is over, and stops the players when the job's code is out of date
        no = 0
        while not over.wait(5):
            no = 0 if prepare(say('/still', runs=left, code=CODE, step=' '.join([step, *sorted(coming)[:1]] if step == 'maps' else [step]))).get('go') else no + 1
            if no == 2 and left and not over.is_set():  # one no may only mean that the result was faster than the question
                off.set()
                for player in list(Player.all.values()):
                    player.ended = 'worker.py ended it, because the queue no longer wants its job'
                    player.it.kill()
    threading.Thread(target=still, daemon=True).start()
    try:
        step = 'maps'
        right = check(job['data'])
        if not all(os.path.exists(path) and os.path.getsize(path) == size for path, size, *_ in files(job['data'])):
            right.result()  # players start beside the check only if every map is there with its right size
        if not started.result():
            return False
        beside = not right.done()
        step = 'program'
        track = keep('tracks', runs[0]['track'])
        wanted = {run['program']: run for run in runs}
        for sha, player in list(Player.all.items()):
            most = 2 if any(len(towns) >= HEAVY for towns in [run['towns'] for run in runs] + [p.towns for p in Player.all.values()]) else MOST
            if player.it.poll() is not None or sha in wanted and wanted[sha]['towns'] != player.towns or sha not in wanted and len({*Player.all, *wanted}) > most:
                player.stop()
        while True:
            for sha, run in wanted.items():
                if sha not in Player.all:
                    folder = keep('programs', sha, True)
                    if not (track and folder):
                        return False
                    Player(sha, run['towns'], folder)
            step = 'towns'
            for player in list(Player.all.values()):
                player.wait()
            step = 'maps'
            if not (right.result() and beside):
                break
            beside = False  # a map was not right, and a player may have read it
            for player in list(Player.all.values()):
                player.stop()
        if os.path.exists(shown + '.right'):  # of the job before
            os.remove(shown + '.right')
        for single in (False, True):
            done, short = [], ''
            for run in runs:
                timed, sent, sha = run['n'] >= 0, b'', run['program']
                step = 'towns'
                for other in [p for p in Player.all.values() if single and p.sha != sha]:
                    other.stop()
                if sha not in Player.all and not off.is_set():
                    Player(sha, run['towns'], keep('programs', sha, True)).wait()
                step, start_, player = 'flight', time.time(), Player.all.get(sha)
                numbers = player.fly(f"{track} {job['pictures']} {shown if timed else film}") if player else {'error': 'its player ended before'}
                if not single and not off.is_set() and Player.all and numbers.get('error', '').startswith('the player ended with -9:'):
                    short = numbers['error'][:800]  # memory ran out beside another player, which says nothing about this one.
                    break  # The whole job flies once more, each run alone: what is compared for its speed has to fly in the same way
                if single:
                    numbers['beside'] = memory
                numbers['noise'] = round(numbers.get('stolen_s', 0) / max(0.1, numbers.get('drawing_s', 0)) / os.cpu_count(), 4)
                numbers['towns'] = len(player.towns) if player else 0
                numbers['cpu'] = cpu
                if 'error' not in numbers:
                    if run['language'] == 'cpp' and timed and job['right'] and 'marks' in numbers and numbers['marks'] != job['right']['marks']:  # for the search for the cause, see odd() in line.py
                        with open(player.errors, 'rb') as f:
                            numbers['odd'] = {'flew': list(player.flew), 'log': base64.b64encode(zlib.compress(f.read())).decode()}
                    player.flew.append(run['flight'] if timed else 'a film')
                    sent = open(film, 'rb').read() if not timed else compare(numbers, shown, job, run) if 'marks' in numbers else b''
                done.append([run, sent, numbers, time.time() - start_])
            memory = short
            if not short:
                break
        for run, sent, numbers, took in done:
            say('/result', sent, job=job['job'], run=run, numbers=numbers, took=took)
            left.remove(run)
    except Exception as fault:  # whatever it is, the queue hears it. The VM goes on, unless it cannot read its disk
        why = traceback.format_exc()[-1500:]
        for run in list(left):
            say('/result', job=job['job'], run=run, numbers={'error': why}, took=0)
        if isinstance(fault, OSError) and fault.errno == errno.EIO:
            gone = 'its disk gives errors'
    finally:
        over.set()
        step = 'work'
    return not gone


def cores():
    """The share of this VM's cores that its host really gives it, from a few seconds of full work."""
    def now():
        v = [int(x) for x in open('/proc/stat').readline().split()[1:9]]
        return sum(v) - v[3] - v[4], v[7]
    busy, stolen = now()
    for one in [subprocess.Popen(['timeout', '6', 'sh', '-c', 'while :; do :; done']) for _ in range(os.cpu_count())]:
        one.wait()
    after = now()
    return round(1 - (after[1] - stolen) / max(1, after[0] - busy), 3)


def lives():
    """This VM's address. VMs on one machine have the same one but for its end."""
    said = subprocess.run(['ip', '-6', '-o', 'addr', 'show', 'scope', 'global'], capture_output=True, text=True).stdout.split()
    return said[3].split('/')[0] if len(said) > 3 else ''


if sys.argv[1:2] != ['fetch']:
    sys.excepthook = lambda *why: (traceback.print_exception(*why), leave(''.join(traceback.format_exception(*why))))
os.makedirs(KEEP, exist_ok=True)
os.makedirs(DATA, exist_ok=True)
address = lives()
while sys.argv[1:2] != ['fetch'] and 'CPUW_WORKED' not in os.environ and (said := say('/place', host=address.rsplit(':', 1)[0])).get('wait'):
    time.sleep(said['wait'])  # it stands on a host of the game: it does nothing, and only keeps the next new VM from coming here, see Keeper in benchmark/run
learn()
if sys.argv[1:2] == ['fetch']:
    now = ask('/start', sense=json.loads)
    maps(now['data'])
    keeps = {path for path, *_ in files(now['data'])}
    for folder, _, names in os.walk(f'{DATA}/data'):  # what the game no longer reads
        for name in names:
            if f'{folder}/{name}' not in keeps:
                os.remove(f'{folder}/{name}')
    folder = keep('programs', now['program'], True)  # one start with the towns of most flights leaves in the cache what each VM would else make again for minutes
    player = Player(now['program'], now['towns'], folder)
    player.wait()
    assert player.it.poll() is None, open(player.errors, errors='replace').read()[-500:]
    player.stop()
    sys.exit(0)
subprocess.run(['sudo', 'sysctl', '-q', 'kernel.perf_event_paranoid=1'])  # lets the player count the engine's cycles
cpu = dict(map(str.strip, l.split(':', 1)) for l in open('/proc/cpuinfo') if ':' in l)
cpu = f"{cpu.get('model name')} family {cpu.get('cpu family')} model {cpu.get('model')} stepping {cpu.get('stepping')} x{os.cpu_count()}"
started = concurrent.futures.ThreadPoolExecutor(1).submit(start)
Player.take_over()
born = {'like': subprocess.run(['sh', '-c', LIKE], capture_output=True, text=True).stdout.splitlines(), 'host': address.rsplit(':', 1)[0]}
tested = None  # what cores() has just said, for the next question
worked = float(os.environ.get('CPUW_WORKED') or time.time())  # when this VM last had work
while True:
    job = say('/next', code=CODE, players={sha: p.towns for sha, p in Player.all.items()}, started=float(os.environ.get('CPUW_STARTED') or 0) or None, cpu=cpu, cores=tested, **born)
    tested = None
    prepare(job)
    if job.get('test'):
        tested = cores()
    elif job.get('wait'):
        if time.time() - worked > job.get('stay', IDLE):
            why = 'no work'
            break
        time.sleep(job['wait'])
    elif job.get('renew'):  # the queue has another worker.py by now: this VM goes on with that one
        code = ask(f"/programs/{job['renew']}", sense=whole(job['renew']))
        if code is None:
            why = gone
            break
        with open(f'{KEEP}/worker.py', 'wb') as f:
            f.write(code)
        Player.hand_over()
        os.environ['CPUW_WORKED'] = str(worked)
        os.execv(sys.executable, [sys.executable, f.name])
    elif not job.get('runs'):
        why = gone or job.get('why', 'the queue sent it away')
        break
    elif not do(job):
        why = gone or 'a program or a flight did not come'
        break
    else:
        worked = time.time()
leave(why)
