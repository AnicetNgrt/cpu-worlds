#!/usr/bin/env python3
"""The benchmark's queue. Runs on one VM, listens on 127.0.0.1 only; VMs reach it through Boat's private HTTPS link.

line.py serve                  the service
line.py make SOURCE LANGUAGE   on a build VM: builds the program and says its name
line.py lacks                  the maps of the list on stdin that are not in ~/bench/data
line.py ahead                  the maps of a version that is being built, so that VMs fetch them meanwhile. JSON on stdin
line.py check                  queues a version of the game to be flown once, ahead of all else, a trial only ahead of the round. JSON on stdin
line.py checks                 what became of the last ones
line.py want                   queues what is missing of a round, or starts one. JSON on stdin
line.py tried                  the code of this queue, and what became of the next one. See TRY
line.py try [CODE]             the next line.py and worker.py lie in ~/bench/next: a few VMs work with them from now on. Without CODE no more
line.py state [WANTED]         one line of JSON: runs waiting, running and done, VMs, seconds of work left. WANTED: how many VMs there should be now
line.py library LANGUAGE NAME  the C library of the VM that built a program: that of the C++ program is the one that every VM must have
line.py alarm WHY              what the page says is wrong ("" when it is over)
line.py back VM...             their VMs stand on hosts of the live game and are deleted: their runs wait again
line.py rest LANGUAGE          its program is known to be wrong: what waits of it in the round flies no more. What it has flown stays
line.py leave VM...            there are too many VMs: these end when their run is done
line.py save ADDRESS           where a copy of queue.db goes every hour, over ssh
line.py report SECONDS         how well the last SECONDS went

A run is one flight in one language on one VM. Its key names the C++ program, the language's own program and the
flight. A run with an up-to-date key is never queued again, whatever else changes. All state is in one SQLite file.
"""
import base64, collections, contextlib, fcntl, hashlib, http.client, http.server, json, math, os, pathlib, random, re, resource, shutil, sqlite3, statistics, struct, subprocess, sys, tempfile, threading, time, urllib.parse, zlib

HOME = os.environ.get('CPUW_BENCH', os.path.expanduser('~/bench'))
PORT = int(os.environ.get('CPUW_PORT', 8970))
DOOR = PORT + 4  # the same queue once more: Boat makes one key for each port, and the one of PORT goes when nobody comes there any more
NEXT = 'CPUW_NEXT' in os.environ  # this is the next line.py, which a few VMs try, see TRY
GAME = ['benchmark/build.py', 'benchmark/player.cpp', 'game/build.py', 'game/settings/worker.json', 'game/data.json', *(f'game/{d}' for d in ('core', 'scene', 'places', 'cable', 'traffic', 'worker'))]
LANGUAGES = {  # what each program is made of; every one starts again when C++ changes
    'cpp': [*GAME, 'ports/cpp'],
    'ftlc': [*GAME, 'ports/ftlc'],
    'odin': [*GAME, 'ports/odin', 'ports/translate'],
    'rattle': [*GAME, 'ports/rattle', 'ports/translate'],
    'blood': [*GAME, 'ports/blood', 'ports/translate'],
}
PICTURES = 30  # timed in each run, spread over the flight's 720
VIEWS = 'views-'  # how the names of the tracks in ~/bench/views begin, from views.py --track: single views that must not end the program. Only checks fly them, for nothing but that
PIECE = 180  # pictures of a film that one run draws; the pieces are joined when all are there. Not under 153: until the game is repaired, the clouds of Vesper are wrong in the flight after one that ends before that
STOLEN = 0.25  # a timed run whose host took more of its cores than this is taken again, but the last one counts. Above it the clock
# correction in player.cpp no longer holds. Set before any language but C++ had a score, the same for all
BRAKE = 20  # when this many runs in a row fail, something is wrong with all of them. No more are handed out until they are asked for again
AGAIN = 2  # times that one run is taken again at most, whatever the reason
# What a right picture may have at most against the one that most C++ runs draw: the share of its pixels that differ, the difference in one colour of 255, the pixels
# that differ and touch each other, and the share in any square of 32 x 32. worker.py measures all four
RIGHT = (0.02, 2, 4, 0.05)
ODD = 0.1  # of the VMs that flew a flight in one language may draw wrong pictures, and one may in any case. Such runs never count for its speed and are flown again
UNSTEADY = 'C++ does not draw this flight the same each time'
PAIR = 2  # right runs that a flight needs in a language before it has a speed
PRICE = 0.2  # dollars for one VM and hour
CORES = 0.9, 0.8  # A VM that gets less than this share of its cores in the test of worker.py goes back. Measured in 4 hours: 29 of 100 runs are lost to the host below 0.8, 7 below 0.9, 2 above.
# A new one with an older processor, see QUICK, goes back as well: 1 in 10 is one, and each would do the work of 0.6 others for three hours.
# The second counts while fewer than one in GOOD of the new places have the first. While so few have the second either, Boat has nothing better and none goes
GOOD = 4
CROWD = 4  # A new VM goes back too when its host already has this many of ours: they would take the time from each other,
BUSY = 21600, 3, 0.2, 0.95  # and any VM on a host that took so many runs and such a share of them in the last hours, unless the test finds this much there now
STAND = 0.95  # of the wanted VMs are always at work: 20 of 400 are on their way at most. Those with the least of their cores go first
START = 60, 9  # seconds that a program needs to get ready, and for each town besides: measured 50 to 80 with none, 230 to 270 with 22. A VM does not change to what others will be done with sooner
FIRST = 20  # while more first runs than this wait, no VM takes a repeat that could do one of them sooner than those that are there already
AHEAD = 2  # Every flight gets its first run in all languages, then its second, and so on. A VM goes this many runs ahead before it changes towns
OTHERS = 2  # languages that a VM holds beside C++. More do not fit in its memory,
HEAVY = 15  # and only one when the flights need so many towns, see worker.py
RUNS = 10  # of each flight in each language
BESIDE = 1000  # runs from this number on are C++ that flew beside another language, so that the two can be compared on one VM
NOT_ITS_FAULT = (75, -9)  # how a player ends when its VM is at fault: 75 when the disk does not give a page (place-store.cpp), -9 when memory runs out or worker.py ends it
SIGNALS = (-4, -6, -7, -8, -11, -14)  # how it ends when the fault is its own: a crash, or -14 when a picture took too long
SLOW = 600  # seconds after which a VM that never gave a result is counted as slow, with what it waits for
LONG = 150  # seconds after which a flight of a check is also given to another VM. Whoever is first counts, and the others are stopped
EXTRA = 250  # times at most in one check, so that a version that hangs everywhere does not take all VMs
CHECKERS = 125  # VMs that fly a check. Its 250 flights take about 22,000 seconds, and getting towns ready takes up to 140: that is 6 minutes, with 50 it was 12
QUICK = ' family 26 '  # the processors that fly them. The older ones need 1.3 to 1.75 times the time: on 2 January they began 7 of 100 flights, and the last one to come back in 12 of 23 checks
TAKEN = 1800, 0.08, 0.01  # A VM is on a busy host if that took such a share of its cores in a run of the last seconds: 32 of 100 of them lost as much again in the check, of the others 4, and such a flight needs twice the time. Below the last share, 1 of 100
FINAL, LIGHT = 60, 8  # Such a VM leaves the last flights of a check to others, and all those with so many towns. If it leaves all flights, as the older processors do, a third of the VMs are missing: replays of a check took 713 s then, 647 with this rule and 671 without any
FAINT, CASES = 2, 20  # of a C++ run with so few wrong pictures everything is kept, and of so many such runs, see odd()
WARM = 25  # of these do nothing but checks and wait for the next one. The others do runs until a check is asked for
STAY = 5400  # seconds after the last check was asked for that those wait
SOON = 900  # So long after the last answer the VMs of a round that is done wait too, as many as fly a check: the next round or check comes
LIFE = 10800  # seconds until Boat ends a VM, see new() in run
LAST = 1200  # A VM with less time than this gets no new work and leaves: 99 of 100 jobs are done in it. A job that its VM's end breaks off is lost
YOUNG = 9000  # One that is older than this is no longer kept for checks
KEEP = 4  # versions that were checked last whose pictures stay, beside others: see tidy(). 12 GB each
NEW = 600  # seconds in which a picture file is not deleted: the run that brought it may not be written down yet
TRIAL = 80  # VMs at most that fly trials: checks of a commit that is not meant for players
CHECKS = 20  # checked versions that are remembered. Their runs have the language "check" and the version's number as n
TRY = 5  # VMs at once that work with a new line.py and worker.py first. The new line.py runs beside the old one, which hands on to it what these VMs say. All others go on with the old ones
TRIED = 1200  # seconds that these have to bring them. One of two new VMs has its first result by then in 99 of 100 cases, in 15 minutes in 90 to 95
GOOD_RUNS = 5, 4  # so many good runs, from so many VMs, one of which at least was new. Else the old ones stay
BEGIN = 2  # of them at most are new: they need 10 minutes for their first result, the others 6. With four new ones the trial of 2 January, 10:35, ran out of time
NEWS = 120  # Only VMs that have flown nothing yet are taken in the first seconds: a fault in how a VM begins shows only there
SILENT = 60  # seconds without a word until a run counts as lost,
GONE = 180  # and until its VM is deleted
HUNG = 25  # seconds after which a request is no longer answered: worker.py waits 30 and then asks again. On 2 January 400 VMs asked at once when a round changed. The queue then answered only
# requests that nobody waited for any more, 2,200 of them, and gave away 10,000 runs in 40 minutes of which 10 came back
KINDS = {'.html': 'text/html; charset=utf-8', '.css': 'text/css; charset=utf-8', '.mjs': 'text/javascript; charset=utf-8', '.svg': 'image/svg+xml', '.png': 'image/png'}
GIVE = 'restrict,command="cd {} && case \\"$SSH_ORIGINAL_COMMAND\\" in *[!0-9a-f-]*|-*|\\"\\") exit 1;; esac; cat \\"patches/$SSH_ORIGINAL_COMMAND\\" 2>/dev/null || cat \\"programs/$SSH_ORIGINAL_COMMAND\\"" '  # what the key of pass_key() opens. worker.py has the same for its folder
LIKE = 'getconf GNU_LIBC_VERSION; for f in fma avx2; do grep -m1 "^flags" /proc/cpuinfo | grep -qw $f || echo "the processor lacks $f"; done'  # The last bit of sin, exp and others depends on these. worker.py and platform/deploy/builder/game.mjs have the same line
BAD = 2  # a VM on which the program crashed in so many flights that went well elsewhere is broken, and so is one whose first so many jobs all failed
DOUBTED = 4  # a flight must crash on so many VMs before it counts that it did on those that never did a run well. On 2 January two VMs without all their files "crashed" six flights
OF_ROUND = "language='cpp' and n >= 0 and key in (select key from run where language='cpp')"  # the timed C++ runs of the round
CAMERA = 736  # bytes of one picture in a flight's file,
BODY = 708  # and where in them the body stands that the camera is at, with its place there behind it
LEAD = 8  # The first pictures of a flight only warm up, see player.cpp
FEW = 20  # flights that all languages must have flown in their form of now before the totals are taken from these


def database():
    db = sqlite3.connect(f'{HOME}/queue.db', timeout=30, isolation_level=None)
    db.row_factory = sqlite3.Row
    db.executescript('''
        pragma journal_mode=wal; pragma synchronous=normal;
        create table if not exists version(id integer primary key, name text unique, committed int, code text, program text, data text, asked real, began real, answered real, cost text, against text, trial int not null default 0);
        create table if not exists program(source text primary key, sha text);
        create table if not exists run(flight text, language text, n int, key text, program text, track text, towns text,
            state text default 'waiting', vm text, heard real, tries int default 0, why text, primary key(flight, language, n));
        create index if not exists run_state on run(state);
        create index if not exists run_of on run(language, n, state);
        create table if not exists result(at real, flight text, language text, n int, key text, vm text, took real, sent int, numbers text, job text);
        create index if not exists result_key on result(flight, language, key);
        create index if not exists result_vm on result(vm, at, n);
        create index if not exists result_job on result(job);  -- alone() asks for it at every result. Without, each took 0.15 s among 280,000
        create index if not exists result_took on result(language, flight, took);
        create index if not exists result_timed on result(flight, took) where n >= 0;
        create table if not exists vm(name text primary key, first real, heard real, left real, started real, cpu text, host text, cores real, tested real, back int default 0, ahead text, checker int, step text, result real);
        create table if not exists unused(at real, flight text, language text, n int, key text, vm text, how text, numbers text);
        create table if not exists handed(job text, at real, flight text, language text, n int, vm text, ended real, how text);
        create table if not exists tried(code text, vm text, at real, new int, primary key(code, vm));
        create index if not exists unused_key on unused(key);
        create index if not exists unused_vm on unused(vm, how, at);
        create index if not exists unused_of on unused(language, how, n);
        -- Check scheduling asks for the same tiny set of crashed
        -- flights on every pickup. Index the exact predicate so that
        -- failed run payloads stay off the serialized request path.
        create index if not exists unused_core_crashes on unused(language,how,flight)
            where language in ('cpp', 'check') and how in ('failed', 'died')
            and json_extract(numbers, '$.error') like 'the player ended with -11%';
        create index if not exists handed_job on handed(job);
        create index if not exists handed_vm on handed(vm, at, flight);
        create index if not exists handed_run on handed(flight, language, n, at);
        create index if not exists handed_open on handed(ended);
    ''')
    return db


def put(path, kind):
    with open(path, 'rb') as f:
        return put_data(f.read(), kind)


@contextlib.contextmanager
def own(path):
    """A name that no other thread or process writes to. Its file becomes `path` when all went well."""
    new = f'{path}.{os.getpid()}-{threading.get_ident()}'
    try:
        yield new
        os.rename(new, path)
    finally:
        if os.path.exists(new):
            os.remove(new)


@contextlib.contextmanager
def changing(path):
    """For who reads a JSON file, changes it and writes it: one after the other. Gives what is in it."""
    with open(path + '.lock', 'w') as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        have = json.load(open(path)) if os.path.exists(path) else {}
        yield have
        with own(path) as new, open(new, 'w') as f:
            json.dump(have, f)


def put_data(data, kind):
    """Keeps it in a file with its own sha256 as the name and returns that."""
    sha = hashlib.sha256(data).hexdigest()
    keep = f'{HOME}/{kind}/{sha}'
    if not os.path.exists(keep):
        os.makedirs(os.path.dirname(keep), exist_ok=True)
        with own(keep) as new:
            with open(new, 'wb') as f:
                f.write(data)
            with open(new, 'rb') as f:
                if hashlib.sha256(f.read()).hexdigest() != sha:
                    raise RuntimeError(f'{keep} was not written as it should be')
    else:
        os.utime(keep)  # it is as good as new, see tidy()
    return sha


def lacks(maps):
    return [path for path, size, sha in maps if not os.path.exists(f'{HOME}/data/{path}') or os.path.getsize(f'{HOME}/data/{path}') != size]


def list_of(maps):
    """Keeps a version's list of maps for the VMs. Returns its name."""
    if missing := lacks(maps):
        raise SystemExit(f'{len(missing)} data files are not here, the first is {missing[0]}')
    with changing(f'{HOME}/data.json') as known:  # all maps of all versions, by their sha256: what the service gives out
        known.update({sha: name for name, _, sha in maps})
    return put_data(json.dumps([[name, size, sha, older(name, size, sha, maps)] for name, size, sha in maps]).encode(), 'programs')


def pack(name, path, *how):
    """Packs a map into a file, once."""
    if not os.path.exists(path):
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with own(path) as new:
            subprocess.run(['nice', 'zstd', '-q', '-f', '-T0', '-3', *how, f'{HOME}/data/{name}', '-o', new], check=True)


def older(name, size, sha, maps):
    """How a VM gets a new map: [path, sha256] of its forerunner in the round that runs, with the patch that makes one from the other. ['', '0'] if
    the patch is just the new map packed, which big ones always are. None if neither pays: the VM fetches it as it is."""
    before = json.load(open(f"{HOME}/programs/{tools()['round']['data']}"))
    gone = {row[0]: row for row in before if row[0] not in {m[0] for m in maps}}
    if size < 1 << 20 or sha in {row[2] for row in before}:
        return None

    def patch(old, sha_, most, *how):
        path = f'{HOME}/patches/{sha}-{sha_}'
        pack(name, path, *how)
        return [old, sha_] if os.path.getsize(path) < most * size else None
    alike = [row for row in gone.values() if row[0].rsplit('.', 1)[-1] == name.rsplit('.', 1)[-1] and max(row[1], size) < 1 << 30]
    old = min(alike, key=lambda row: abs(row[1] - size), default=None)
    return old and patch(old[0], old[2], 0.7, '--long=30', f'--patch-from={HOME}/data/{old[0]}') or patch('', '0', 2 if size > 64 << 20 else 0.9)


def source_of(top, folders):
    h = hashlib.sha256()
    for folder in folders:
        if os.path.isfile(f'{top}/{folder}'):
            h.update(folder.encode() + b'\0' + open(f'{top}/{folder}', 'rb').read() + b'\0')
        for at, inside, files in os.walk(f'{top}/{folder}'):
            inside[:] = sorted(d for d in inside if d != '__pycache__')  # a build in Python leaves it there
            for f in sorted(files):
                if not f.endswith('.md'):
                    path = os.path.join(at, f)
                    h.update(os.path.relpath(path, top).encode() + b'\0' + open(path, 'rb').read() + b'\0')
    return h.hexdigest()


def make(top, language):
    """Builds a language's program. It may take 20 GB and 90 minutes, so this runs on a VM of its own and not beside the queue."""
    lock = open(f'{HOME}/{language}.lock', 'w')
    fcntl.flock(lock, fcntl.LOCK_EX)  # after a new start of the keeper the build that it had begun goes on, and this one waits for it
    library, *lacks = subprocess.run(['sh', '-c', LIKE], check=True, capture_output=True, text=True).stdout.splitlines()
    if lacks:
        raise SystemExit(f"This VM builds nothing: {', '.join(lacks)}")
    db, source, without = database(), language + source_of(top, LANGUAGES[language]), []
    if made := db.execute('select sha from program where source=?', (source,)).fetchone():
        sha = made['sha']
    else:
        out = f'{HOME}/build/{language}'
        subprocess.run(['rm', '-rf', out], check=True)
        built = subprocess.run([f'{top}/ports/{language}/build.sh', out], capture_output=True, text=True, timeout=5400, pass_fds=(lock.fileno(),))  # the build holds the lock too, if this program ends before it
        if built.returncode:
            raise SystemExit(f'{built.stdout[-3000:]}{built.stderr[-3000:]}\n{language} does not build')
        without = [l for l in built.stdout.splitlines() if 'flies without' in l]  # hand-written parts that no longer fit: right pictures, but slower
        subprocess.run(['tar', 'cf', f'{out}.tar.zst', '-I', 'zstd -T0 -12', '--sort=name', '--mtime=@0', '--owner=0', '--group=0', '-C', out, '.'], check=True)
        sha = put(f'{out}.tar.zst', 'programs')
        db.execute('insert or replace into program values(?,?)', (source, sha))
    return {'program': sha, 'library': library, 'without': without}


def library(language, its):
    """The C library of the VM that built the C++ program is the one that all others must have, build VMs and those that fly."""
    if language == 'cpp':
        tools(library=its)
    elif its != (wanted := tools().get('library', its)):
        raise SystemExit(f'{language} was built on a VM with {its} instead of {wanted}')


def towns_of(track, towns):
    """The towns that the flight's pictures may depend on: all towns of the worlds that its camera is at. Even one that is out of
    sight has a say there, by its plants, its animals and its lamps."""
    worlds = {struct.unpack_from('<i', track, at + BODY)[0] for at in range(0, len(track), CAMERA)}
    return [name for name, body, *_ in sorted(towns, key=lambda t: -t[-1]) if body in worlds]  # the slowest first: the player gets them ready in this order


def known_towns():
    """Name, body, middle, half width, and the seconds that it takes to get ready. What the player says after a start with all of them."""
    with open(f'{HOME}/towns') as f:
        return [(n, int(b), *map(float, more)) for n, b, *more in map(str.split, f)]


def tools(**new):
    """What the VMs work with now: worker.py, the list of the maps and the round."""
    path = f'{HOME}/tools.json'
    if not new:
        return json.load(open(path)) if os.path.exists(path) else {}
    with changing(path) as have:
        have.update(new)
    return have


def tracks():
    """{flight: its track's sha256, its towns}."""
    towns, out = known_towns(), {}
    for name in os.listdir(f'{HOME}/flights'):
        with open(f'{HOME}/flights/{name}', 'rb') as f:
            track = f.read()
        out[name] = put_data(track, 'tracks'), ','.join(towns_of(track, towns))
    return out


def key_of(cpp, program, track):
    return f'{PICTURES}-{cpp[:12]}{program[:12]}{track[:12]}'


def ahead(job):
    """VMs get the maps of this version now. Its program is still being built."""
    last = database().execute('select began - asked from version order by asked desc limit 1').fetchone()
    tools(ahead={'commit': job['commit'], 'data': list_of(job['maps']), 'program': None, 'at': time.time(), 'due': job['asked'] + min(last[0] if last else 300, 300)})


def check(job):
    """A version of the game: every flight is flown once with its C++ program. job['more'] {flight: times} flies some that often besides, as FLIGHT~1, FLIGHT~2 ..."""
    data, db, flights = list_of(job['maps']), database(), tracks()
    db.execute('begin immediate')
    if old := db.execute('select program from version where name=?', (job['commit'],)).fetchone():  # the keeper asks again when it has missed the answer
        db.execute('rollback')
        if old['program'] != job['program']:
            raise SystemExit(f"{job['commit']} is checked already, with the program {old['program'][:12]} and not {job['program'][:12]}")
        return
    db.execute('insert into version(name, committed, code, program, data, asked, began, against, trial) values(?,?,?,?,?,?,?,?,?)', (job['commit'], job['committed'], job['code'], job['program'], data, job['asked'], time.time(), job['against'], job['trial']))
    id = db.execute('select last_insert_rowid()').fetchone()[0]
    for flight, (track, towns) in flights.items():
        key = key_of(job['program'], job['program'], track)
        flown = db.execute("select 1 from result where flight=? and language='check' and key=? and json_extract(numbers, '$.kept') is not null limit 1", (flight, key)).fetchone()  # the very same program did it already
        db.execute('insert into run(flight, language, n, key, program, track, towns, state) values(?,?,?,?,?,?,?,?)', (flight, 'check', id, key, job['program'], track, towns, 'done' if flown else 'waiting'))
    for name in sorted(os.listdir(f'{HOME}/views')) if os.path.isdir(f'{HOME}/views') else ():
        with open(f'{HOME}/views/{name}', 'rb') as f:
            track = put_data(f.read(), 'tracks')
        key = key_of(job['program'], job['program'], track)
        before = db.execute("select 1 from result where flight=? and language='check' and key=? limit 1", (name, key)).fetchone()  # as above, but of these no pictures are kept
        db.execute('insert into run(flight, language, n, key, program, track, towns, state) values(?,?,?,?,?,?,?,?)', (name, 'check', id, key, job['program'], track, '', 'done' if before else 'waiting'))
    for flight, times in job.get('more', {}).items():
        track, towns = flights[flight]
        for k in range(1, times + 1):
            db.execute('insert into run(flight, language, n, key, program, track, towns) values(?,?,?,?,?,?,?)', (f'{flight}~{k}', 'check', id, key_of(job['program'], job['program'], track), job['program'], track, towns))
    forget(db, id - CHECKS)
    db.execute('commit')
    if not job['trial']:  # nobody waits for a trial, so its VMs fetch it when they get its first flight
        tools(ahead={'at': time.time(), **tools().get('ahead', {}), 'due': time.time(), 'commit': job['commit'], 'data': data, 'program': job['program']})


def look(db, name, flight, track):
    """What this version draws in a flight, see right(): its marks, and the name under which they are kept. None if there are no pictures of it."""
    key = drew(db, name, flight, track)
    return right(db, flight, key) if key else None


def drew(db, name, flight, track):
    """The key of the run that the check of this version keeps of a flight, also if an earlier one with the very same program flew it. None if there is none."""
    r = db.execute("""select run.key from run join version on version.id=run.n join result on result.flight=run.flight and result.language='check' and result.key=run.key
        where run.language='check' and name=? and run.flight=? and substr(run.key, -12)=? and json_extract(numbers, '$.kept') is not null limit 1""", (name, flight, track[:12])).fetchone()
    return r and r['key']


def crash(error):
    """Whether the program ended itself by a signal."""
    ended = re.match(r'the player ended with (-?\d+):', error or '')
    return bool(ended) and int(ended[1]) in SIGNALS


def name_places(program, at, vm):
    """Puts the names of the functions into the stacks of a crash, with the symbols of the program that crashed."""
    db = database()
    while not (row := db.execute('select rowid, numbers from unused where at=? and vm=?', (at, vm)).fetchone()):
        time.sleep(0.2)  # it is there when the answer to the VM is written down, and if that fails the VM sends it again
        if time.time() > at + 60:
            return
    numbers = json.loads(row['numbers'])
    places = sorted({*re.findall(r'\+(0x[0-9a-f]+)', numbers['error']), *re.findall(r'in player\[([0-9a-f]+),', numbers['error'])})
    if not places:
        return
    with tempfile.TemporaryDirectory() as d:
        subprocess.run(['tar', 'xf', f'{HOME}/programs/{program}', '-C', d], check=True)
        said = subprocess.run(['addr2line', '-Cfe', f'{d}/player', *places], check=True, capture_output=True, text=True).stdout.splitlines()[::2]
    names = {p: re.sub(r'\(.*', '', n)[:80] for p, n in zip(places, said)}
    numbers['error'] = re.sub(r'\+?(0x[0-9a-f]+)(?=[ \n])|(?<=in player\[)([0-9a-f]+)', lambda m: names.get(m[1] or m[2], m[0]), numbers['error'])
    print(f'crash on {vm}: ' + next((l for l in numbers['error'].splitlines() if 'died of signal' in l or 'segfault' in l), ''), flush=True)
    db.execute('update unused set numbers=? where rowid=?', (json.dumps(numbers), row['rowid']))


def deaths(db, id):
    """Every flight of a check on which the program ended itself, with the VMs where it did, and whether that makes the answer no: one
    flight on two VMs, or a signal of the program's own on two VMs, whatever the flights. A rare crash seldom comes back on the same flight.
    A VM that never did a run well says nothing about the version, see DOUBTED."""
    died, struck = {}, set()
    rows = db.execute("select flight, vm, json_extract(numbers, '$.error') as why, exists (select 1 from handed where vm=unused.vm and how='done') as sound from unused where language='check' and n=? and how='died' order by at", (id,)).fetchall()
    many = {f for f in {r['flight'] for r in rows} if len({r['vm'] for r in rows if r['flight'] == f}) >= DOUBTED}
    for r in (r for r in rows if r['sound'] or r['flight'] in many):
        died.setdefault(r['flight'].split('~')[0], []).append((r['vm'], r['why']))
        if crash(r['why']):
            struck.add(r['vm'])
    out = [{'flight': f, 'picture': int((re.findall(r'PLAYER picture (\d+)', v[-1][1]) or [0])[-1]), 'why': v[-1][1], 'vms': len({vm for vm, _ in v})} for f, v in died.items()]  # picture: the last one that was drawn
    return out, len(struck) > 1 or any(d['vms'] > 1 for d in out)


def overdue(db, id):
    """The flights of a check that the last VM has had for longer than LONG and that another one may take, the longest wait first. In 22 checks of 2 January
    the last flight was nearly always one whose first VM needed 1.4 to 5 times the usual time. None when others took so many already, see EXTRA."""
    given = "from handed as h where h.flight=run.flight and h.language='check' and h.n=run.n"
    flights = [dict(r) for r in db.execute(f"select *, (select max(at) {given}) as given, (select count(*) {given}) as times from run where language='check' and n=?", (id,))]
    if sum(max(0, r['times'] - 1) for r in flights) >= EXTRA:
        return []
    return sorted((r for r in flights if r['state'] == 'running' and r['given'] and r['given'] < time.time() - LONG), key=lambda r: r['given'])


def notes(db, id):
    """What the program noted in the flights of a check, see worker.py: how many lines, and the first of them."""
    all_ = [{'flight': flight.split('~')[0], 'picture': picture, 'vm': vm, 'note': words} for flight, vm, found in db.execute('''select flight, vm, notes from (select at, flight, vm, json_extract(numbers, '$.notes') as notes from result where language='check' and n=?
        union all select at, flight, vm, json_extract(numbers, '$.notes') from unused where language='check' and n=?) where notes is not null order by at''', (id, id)) for picture, words in json.loads(found)]
    return {'count': len(all_), 'first': all_[:20]}


def start(towns):
    """Seconds until a program is ready with these towns: 'a,b'."""
    return START[0] + START[1] * len(towns.split(',') if towns else ())


def spent(db, id, what):
    """{flight: what a picture cost} in a check and in those with the very same program, the middle one of the runs. Cycles stand under (flight, processor model). A VM without a counter says 0."""
    all_, same = {}, json.dumps([r[0] for r in db.execute('select id from version where program=(select program from version where id=?)', (id,))])
    for flight, cpu, n in db.execute("""select flight, json_extract(numbers, '$.cpu'), json_extract(numbers, '$.' || ?) from result where language='check' and n in (select value from json_each(?))
        union all select flight, json_extract(numbers, '$.cpu'), json_extract(numbers, '$.' || ?) from unused where language='check' and n in (select value from json_each(?)) and how='late'""", (what, same, what, same)):  # late: another VM was a moment faster, but this one tells the cost as well
        if n and cpu:
            flight = flight.split('~')[0]
            all_.setdefault((flight, cpu.split(' stepping')[0] if what == 'cycles' else ''), []).append(n)
    return {f: statistics.median(v) for f, v in all_.items()}


def cost(db, version):
    """What a version costs in a check against the one that players have, as a share of its instructions: they are the same on every VM, so one run also says which flights
    got dearer. A version from before they were counted is compared in cycles, and only runs on the same processor model: one needs up to 1.5 times the cycles of another for the
    same picture. Then no flight is named: brightarc-aurelia-rings was 1.64 in cycles here and 1.2 in turn on one VM."""
    live = db.execute('select id, name from version where name=?', (version['against'] if version['trial'] else tools().get('round', {}).get('commit'),)).fetchone()
    if not live or live['id'] == version['id']:
        return None
    for what in ('instructions', 'cycles'):
        new, old = spent(db, version['id'], what), spent(db, live['id'], what)
        both = sorted(new.keys() & old.keys(), key=lambda f: new[f] / old[f])
        flights = {f for f, _ in both}
        if len(flights) >= FEW:
            flown = {f for f, in db.execute("select distinct flight from result where language='check' and n=?", (version['id'],)) if '~' not in f and not f.startswith(VIEWS)}
            return {'against': live['name'], 'of': what, 'flights': len(flights), 'left_out': len({f for f, _ in new} - flights), 'uncounted': sorted(flown - {f for f, _ in new}), 'total': round(sum(new[f] for f in both) / sum(old[f] for f in both), 3),
                    **{name: round(new[f] / old[f], 3) for name, at in (('tenth', 0.1), ('middle', 0.5), ('nine_tenths', 0.9)) if (f := both[int(len(both) * at)])},
                    **({'dearest': {f[0]: round(new[f] / old[f], 3) for f in both[:-11:-1]}, 'dearer': sum(new[f] > 1.05 * old[f] for f in both)} if what == 'instructions' else {})}


def checks(db):
    """The last versions, the newest first, with what the check of each has found."""
    out = []
    for v in db.execute('select * from version order by asked desc').fetchall():
        states = [s for s, in db.execute("select state from run where language='check' and n=?", (v['id'],))]
        if not states:
            continue
        died, no = deaths(db, v['id'])
        flown = len(states) if v['answered'] and not no else sum(s in ('done', 'failed') for s in states)  # one that was answered may fly again, for its pictures
        answered = v['answered'] or (time.time() if no or flown == len(states) else None)
        price = json.loads(v['cost']) if v['cost'] else None
        if answered != v['answered']:
            price = cost(db, v)
            db.execute('update version set answered=?, cost=? where id=?', (answered, json.dumps(price), v['id']))
        if no:  # nobody flies the others any more, and no trial of a new queue waits for them
            db.execute("update run set state='rests' where language='check' and n=? and state='waiting'", (v['id'],))
        lists = f"{HOME}/sheets/{v['name']}/lists.json"  # from sheets.py
        out.append({'commit': v['name'], 'against': v['against'], 'pictures': json.load(open(lists)) if os.path.exists(lists) else None, 'passed': False if no else True if flown == len(states) else None, 'flown': flown, 'of': len(states), 'died': died if no else [], 'once': [] if no else died, 'notes': notes(db, v['id']), 'cost': price, 'asked': v['asked'], 'began': v['began'],
                    'answered': answered, 'program': v['program'], 'code': v['code'], 'committed': v['committed'], 'trial': bool(v['trial'])})
    return out


def want(job):
    """Queues what is missing of the round on job['commit'] in the languages of job['programs']. Another C++ program than that of the
    round that runs ends that one."""
    began, data, flights, db = time.time(), list_of(job['maps']), tracks(), database()
    programs, cpp = job['programs'], job['programs']['cpp']
    db.execute('begin immediate')
    db.execute("delete from run where language != 'check' and substr(key, 4, 12) != ?", (cpp[:12],))
    for name, (track, towns) in flights.items():
        for language, program in programs.items():
            key = key_of(cpp, program, track)
            db.execute('delete from run where flight=? and language=? and key != ?', (name, language, key))
            done = {n for n, in db.execute('select n from result where flight=? and language=? and key=? and n < ?', (name, language, key, BESIDE))}
            pictures = os.path.getsize(f'{HOME}/tracks/{track}') // CAMERA - LEAD
            for n in range(-(-(-pictures // PIECE)), RUNS):  # below 0: the pieces of its film, not timed
                db.execute('insert or ignore into run(flight, language, n, key, program, track, towns, state) values(?,?,?,?,?,?,?,?)', (name, language, n, key, program, track, towns, 'done' if n in done else 'waiting'))
    db.execute(f'delete from run where language != \'check\' and flight not in ({",".join("?" * len(flights))})', list(flights))  # a flight that is gone is gone from the benchmark
    db.execute('commit')
    if job['had']:  # else nobody knows what players have, and nothing is deleted
        tidy(db, job['had'], {track[:12] for track, _ in flights.values()})
    old = tools().get('round', {})
    tools(asked=began, round={**{k: job[k] for k in ('commit', 'committed', 'code')}, 'program': cpp, 'data': data, 'ports': {**(old['ports'] if old.get('program') == cpp else {}), **job['ports']},
                              'began': old['began'] if old.get('program') == cpp else began})


def forget(db, last):
    """Old checks up to this number go, except those of versions that stay whole."""
    db.execute('delete from version where id <= ? and name not in (select value from json_each(?))', (last, json.dumps(tools().get('whole', []))))
    db.execute("delete from run where language='check' and n <= ? and n not in (select id from version)", (last,))


def tidy(db, had, flying):
    """Deletes pictures. Those of the round stay, of the versions that players had last, so that they can go back at any time, and of the versions that were checked last,
    with those that they are compared with. Of a flight that is no longer flown they are of no use. A version that somebody ordered to keep, BENCH_WHOLE in the private env, stays whole."""
    whole = tools().get('whole', [])
    there = [f for f in os.scandir(f'{HOME}/right') if f.stat().st_mtime < time.time() - NEW] if os.path.isdir(f'{HOME}/right') else []
    versions = db.execute('select name, program, against, trial, asked from version order by asked desc').fetchall()
    late = [v for v in versions if not v['trial']][:KEEP] + [v for v in versions if v['trial'] and v['asked'] > time.time() - 86400]
    names = {*had, *whole, *(name for v in late for name in (v['name'], v['against']))}
    stay = [v['program'][:12] for v in versions if v['name'] in names]
    always = {v['program'][:12] for v in versions if v['name'] in whole}
    kept = {sha for sha, key in db.execute(f'''select json_extract(numbers, '$.kept'), key from (select language, key, numbers from result union all select language, key, numbers from unused)
            where language in ('cpp', 'check') and (key in (select key from run where language='cpp') or substr(key, 4, 12) in ({','.join('?' * len(stay))}))''', stay) if key[-12:] in flying or key[3:15] in always}
    for f in there:
        if f.name not in kept:
            os.remove(f.path)


def state(db):
    s = dict(db.execute('select state, count(*) from run where language != \'check\' group by state').fetchall())
    ahead = db.execute("select count(*) from run where language='check' and state in ('waiting', 'running')").fetchone()[0]
    # What a run is expected to take: as long as the newest of its language, 2 minutes before any.
    pace = {(l, film): t for l, film, t in db.execute('select language, n < 0, avg(took) from (select * from result order by at desc limit 500) group by 1, 2')}
    left = sum(c * pace.get((l, film), 120) for l, film, c in db.execute("select language, n < 0, count(*) from run where state in ('waiting','running') group by 1, 2"))
    now = time.time()
    vms = db.execute('select count(*) from vm where left is null and heard > ?', (now - SILENT,)).fetchone()[0]
    gone = [r[0] for r in db.execute('select name from vm where left > ?', (now - 7200,))]
    spoilt, good = (db.execute(f'select count(*) from {what} and at > ?', (now - 900,)).fetchone()[0] for what in ("unused where how='stolen'", 'result where n >= 0'))
    back = db.execute('select count(*) from vm where back=1 and left > ?', (now - 900,)).fetchone()[0]
    ended = collections.Counter()  # why VMs ended themselves in the last 10 minutes, see leave() in worker.py
    for why, in db.execute("select iif(left - heard > ?, 'silent', substr(step, 8)) from vm where left > ? and (left - heard > ? or step like 'ended: %')", (SILENT, now - 600, SILENT)):
        ended[why.strip().splitlines()[-1]] += 1
    known = [r[0] for r in db.execute('select name from vm where first > ?', (now - 11400,))]  # whose worker.py has asked for work, see Keeper in benchmark/run
    coming = [r[0] for r in db.execute("select name from vm where left is null and result is null and step not in ('towns', 'flight', 'plug')")]  # they still fetch their files
    first = db.execute("select count(*) from run where n=0 and state in ('waiting', 'running') and language != 'check'").fetchone()[0]
    programs = dict(db.execute("select distinct language, program from run where language != 'check'").fetchall())
    rests = [l for l, in db.execute("select distinct language from run where state='rests'")]
    broken = [l for l, bad, all_ in db.execute("select language, sum(state='failed'), count(*) from run where n=0 and state in ('done', 'failed') and language not in ('check', 'cpp') group by 1") if all_ >= FEW and bad > all_ / 2]  # does not start, or draws most flights wrong
    fly = db.execute("select count(*) from vm where step='flight' and left is null and heard > ?", (now - SILENT,)).fetchone()[0]
    plugs = [r[0] for r in db.execute("select name from vm where step='plug' and heard > ?", (now - SILENT,))]
    faults = {}  # the same on several VMs is not theirs
    for vm, error in db.execute("select vm, json_extract(numbers, '$.error') from unused where how='fault' and at > ?", (now - 180,)):
        if error.startswith('Traceback'):
            faults.setdefault(error.strip().splitlines()[-1][:300], set()).add(vm)
    fault = max(faults, key=lambda f: len(faults[f]), default=None)
    slow = dict(db.execute('select step, count(*) from vm where result is null and first < ? and left is null and heard > ? group by step order by 2 desc', (now - SLOW, now - SILENT)).fetchall())
    firsts = sorted(r - s for r, s in db.execute('select result, coalesce(started, first) from vm where result > ?', (now - 900,)))
    repeated = db.execute(f'''select (select count(*) from unused join run using(flight, language, n, key) where how='stolen')
        + (select count(*) from result where n >= {BESIDE} and key in (select key from run))''').fetchone()[0]
    about = tools().get('round', {})
    began = about.get('began', now)
    hours = db.execute('select coalesce(sum(coalesce(left, heard) - max(coalesce(started, first), ?)), 0) from vm where coalesce(left, heard) > ?', (began, began)).fetchone()[0] / 3600
    how = dict(db.execute('select how, count(*) from handed where ended is not null and at > ? group by how', (about.get('began', now),)).fetchall())
    rate = db.execute('select count(*) from result where n >= 0 and at > ?', (now - 180,)).fetchone()[0] / 3
    brought = db.execute('select count(*) from result where at > ?', (now - 180,)).fetchone()[0] / 3  # the films too
    wrong = db.execute(f"select count(*) from unused where how='wrong' and {OF_ROUND}").fetchone()[0]
    right_, odd = db.execute(f"select count(*), coalesce(sum(json_extract(numbers, '$.marks') != json_extract(numbers, '$.against')), 0) from result where {OF_ROUND}").fetchone()
    asked, last = (t or 0 for t in db.execute('select max(asked), max(coalesce(answered, asked)) from version').fetchone())
    return {'known': known, 'coming': coming, 'lost': [round(100 * spoilt / max(1, spoilt + good), 1), back], 'ended': ended, 'plugs': plugs, 'first': first, 'programs': programs, 'broken': broken, 'rests': rests, 'fault': f'The same fault on {len(faults[fault])} VMs in 3 minutes: {fault}' if fault and len(faults[fault]) > 2 else None, 'fly': fly, 'slow': slow, 'first_s': round(firsts[len(firsts) // 2]) if firsts else None, 'least': CHECKERS if ahead or last > now - SOON else WARM if asked > now - STAY else 0, 'brought': round(brought, 1), 'rate': round(rate, 1), 'brake': brake(db), 'odd': [wrong, wrong + odd, wrong + right_], 'ahead': ahead, 'gone': gone, 'repeated': repeated, 'waiting': s.get('waiting', 0), 'running': s.get('running', 0), 'done': s.get('done', 0), 'failed': s.get('failed', 0), 'vms': vms, 'work_s': round(left),
            'left_s': round(left / vms) if vms else None, 'handed': how, 'dollars': round(hours * PRICE, 2), 'round': about}


def again(db, who, why, most=AGAIN):
    """The run did not count. It is taken again, unless that was done `most` times already. A language whose first run of a flight fails for good does not fly it."""
    db.execute("update run set state=iif(tries < ?, 'waiting', 'failed'), vm=null, tries=tries + ?, why=? where flight=? and language=? and n=?", (most, most < math.inf or who[1] == 'check', why, *who))  # what is not the run's fault is no try of it
    db.execute("update run set state='failed', why=? where flight=? and language=? and state='waiting' and exists (select 1 from run as one where one.flight=run.flight and one.language=run.language and one.n=0 and one.state='failed')", (why, *who[:2]))
    if db.execute("select 1 from run where flight=? and language=? and n=? and n=0 and language='cpp' and state='failed'", who).fetchone():
        db.execute("update run set state='failed', why='there are no right pictures to compare with: ' || ? where flight=? and state='waiting' and language != 'check' and n >= 0", (why, who[0]))


def alone(db, job):
    """A run in another language is worth nothing without the C++ run beside it."""
    if how := db.execute("select how from handed where job=? and language='cpp' and how != 'done'", (job,)).fetchone():
        for r in db.execute("select flight, language, n from result where job=? and language != 'cpp'", (job,)).fetchall():
            db.execute('delete from result where job=? and language=?', (job, r['language']))
            again(db, tuple(r), 'the C++ run beside it did not count', AGAIN if how['how'] == 'failed' else math.inf)


def back(vms):
    """These VMs stand on a host of the live game and are deleted. Their runs wait again at once, and that is not counted as a try."""
    db, now = database(), time.time()
    db.execute('begin immediate')
    for vm in vms:
        db.execute('insert into vm(name, first, heard, left, back) values(?,?,?,?,2) on conflict(name) do update set left=?, back=2', (vm, now, now, now, now))
        db.execute("update run set state='waiting', vm=null where vm=? and state='running'", (vm,))
        jobs = db.execute('select distinct job from handed where vm=? and ended is null', (vm,)).fetchall()
        db.execute("update handed set ended=?, how='back' where vm=? and ended is null", (now, vm))
        for job, in jobs:
            alone(db, job)
    db.execute('commit')


def brake(db):
    """Why nothing is handed out, or None."""
    last = [r['how'] for r in db.execute('select how from handed where ended > ? order by ended desc limit ?', (tools().get('asked', 0), BRAKE))]
    if len(last) == BRAKE and set(last) <= {'failed', 'fault'}:
        return f'The last {BRAKE} runs all failed: ' + db.execute("select why from run where why is not null order by heard desc limit 1").fetchone()['why']


def spread(lists):
    """How far runs of the same thing lie apart, as a share, from all of them together. None while too few things have two runs."""
    lists = [v for v in lists if len(v) > 1]
    return math.sqrt(sum((x - sum(v) / len(v)) ** 2 for v in lists for x in v) / sum(len(v) - 1 for v in lists)) if len(lists) >= 20 else None


def fits(good, wrong):
    """Whether a flight in one language, with right pictures on so many VMs and wrong ones on so many, is steady enough for a speed. Not runs are counted:
    on 2 January one VM drew the same odd picture each time, and two of its runs took a flight from all languages."""
    return wrong <= max(1, (good + wrong) * ODD)


def wrongs(db):
    """{(flight, language, key): VMs that drew wrong pictures}"""
    return {tuple(r)[:3]: r[3] for r in db.execute("select flight, language, key, count(distinct vm) from unused where how='wrong' and n >= 0 group by 1, 2, 3")}


def of_cpp(key):
    """The key of the C++ runs beside which a run with this one flies."""
    return key[:15] + key[3:15] + key[27:]


def drawn(db, flight, key):
    """{marks: [the VMs on which C++ with this key drew them, also in the version's check, the name under which they are kept or None]}, the first drawn first.
    When a check is nearly over, two VMs or more fly the same. One brings the result, but all count here."""
    have = {}
    for marks, kept, vm in db.execute("""select json_extract(numbers, '$.marks') as marks, json_extract(numbers, '$.kept'), vm from (select at, flight, language, n, key, vm, numbers from result
            union all select at, flight, language, n, key, vm, numbers from unused where how='wrong' or how='late' and language='check')
            where flight=? and language in ('cpp', 'check') and n >= 0 and key=? and marks is not null order by at""", (flight, key)):
        one = have.setdefault(marks, [set(), None])
        one[0].add(vm)
        if kept and not (one[1] and os.path.isfile(f'{HOME}/right/{one[1]}')):
            one[1] = kept
    return have


def right(db, flight, key):
    """The flight's right pictures: those that most VMs drew, see drawn(), of equals the first. All models of processors draw the same, to the last bit.
    Their marks, and the name under which they are kept, None if that file is gone: the next C++ run brings it again. None before there are any."""
    marks, (_, kept) = max(((m, v) for m, v in drawn(db, flight, key).items() if v[1]), key=lambda h: len(h[1][0]), default=(None, (0, None)))
    return marks and {'marks': json.loads(marks), 'kept': kept if os.path.isfile(f'{HOME}/right/{kept}') else None}


def odd(db, run, numbers, cpp, video, vm, now):
    """Keeps what there is of a C++ run with FAINT wrong pictures or fewer, for the search for the cause: its pictures and the right ones, packed, the whole log of
    its player, which flights the same process flew before, and about its VM and host. Only the last CASES of them stay. Nothing waits for this."""
    more, best = numbers.pop('odd'), right(db, run['flight'], cpp)
    wrong = [i for i, (ours, its) in enumerate(zip(numbers['marks'], best['marks'])) if ours != its] if best else []
    if not 0 < len(wrong) <= FAINT or len(drawn(db, run['flight'], cpp)[json.dumps(best['marks'], separators=(',', ':'))][0]) < 2:  # one VM against one: nobody knows yet which is wrong
        return
    folder = f"{HOME}/odd/{time.strftime('%m-%d-%H%M%S', time.gmtime(now))}-{run['flight']}-{vm[-5:]}"
    os.makedirs(folder, exist_ok=True)
    if best['kept']:
        os.link(f"{HOME}/right/{best['kept']}", f'{folder}/right')
    about = {'run': run, 'wrong': wrong, 'flew': more['flew'], 'right': best, 'numbers': numbers, 'vm': dict(db.execute('select * from vm where name=?', (vm,)).fetchone())}
    for name, data in ('film', video), ('player.log', zlib.decompress(base64.b64decode(more['log']))), ('about.json', json.dumps(about).encode()):
        with open(f'{folder}/{name}', 'wb') as f:
            f.write(data)
    print(f"{run['flight']} on {vm} has {len(wrong)} wrong pictures of its own, all about it is in odd/{os.path.basename(folder)}", flush=True)
    for old in sorted(os.listdir(f'{HOME}/odd'))[:-CASES]:
        shutil.rmtree(f'{HOME}/odd/{old}')


def off(numbers, right):
    """Why a run's pictures are not right, or ''. The worker compared them with those of numbers['against']. None if these are not the right ones."""
    if numbers['marks'] == right['marks']:
        return ''
    if numbers.get('against') != right['marks']:
        return None
    bad = sum(any(a > b for a, b in zip(one, RIGHT)) for one in numbers['off'])
    share, colour, touch, square = (max(v) for v in zip(*numbers['off']))
    return f"{bad} of {len(numbers['off'])} pictures are wrong. The worst have {share:.2%} of the pixels different, a colour off by {colour} of 255, {touch} in one group, {square:.0%} of a square" if bad else ''


def judge(db, flight, key, right):
    """Most C++ runs draw other pictures than those that were the right ones until now, so all runs of the flight are judged again. Another
    language's run that was compared with the old ones is flown again, and is not a wrong one."""
    jobs, mine = set(), (flight, key[:15], key[27:])
    for r in db.execute("select rowid, * from result where flight=? and substr(key, 1, 15)=? and substr(key, 28)=? and n >= 0 and language != 'check'", mine).fetchall():
        numbers = json.loads(r['numbers'])
        why = off(numbers, right)
        if why == '':
            if numbers['marks'] == right['marks']:
                db.execute("update result set numbers=json_set(numbers, '$.against', json(?)) where rowid=?", (json.dumps(right['marks']), r['rowid']))
            continue
        how = 'wrong' if r['language'] == 'cpp' else 'old'
        db.execute('delete from result where rowid=?', (r['rowid'],))
        db.execute('insert into unused values(?,?,?,?,?,?,?,?)', (*(r[k] for k in ('at', 'flight', 'language', 'n', 'key', 'vm')), how, r['numbers']))
        db.execute("update run set state='waiting', vm=null where flight=? and language=? and n=? and key=? and state='done'", (flight, r['language'], r['n'], r['key']))
        db.execute('update handed set how=? where job=? and flight=? and language=? and n=?', (how, r['job'], flight, r['language'], r['n']))
        jobs.add(r['job'])
    for r in db.execute("select rowid, * from unused where flight=? and substr(key, 1, 15)=? and substr(key, 28)=? and how='wrong'", mine).fetchall():
        numbers = json.loads(r['numbers'])
        why = off(numbers, right)
        if r['language'] == 'cpp' and why == '':  # it was a right one all the time
            free = db.execute("update run set state='done', vm=?, why=null where flight=? and language='cpp' and n=? and key=? and state in ('waiting', 'failed')", (r['vm'], flight, r['n'], r['key'])).rowcount
            db.execute('insert into result values(?,?,?,?,?,?,?,?,?,?)', (r['at'], flight, 'cpp', r['n'] if free else BESIDE + db.execute('select count(*) from handed').fetchone()[0], r['key'], r['vm'], numbers.get('drawing_s', 0), 0,
                                                                          json.dumps({**numbers, 'against': right['marks']} if numbers['marks'] == right['marks'] else numbers), None))
            db.execute('delete from unused where rowid=?', (r['rowid'],))
        elif r['language'] != 'cpp' and why is None:
            db.execute("update unused set how='old' where rowid=?", (r['rowid'],))
    db.execute("update run set state='waiting', vm=null, tries=0 where flight=? and substr(key, 1, 15)=? and substr(key, 28)=? and state='failed' and n >= 0 and language != 'check'", mine)
    for job in jobs:
        alone(db, job)
    for language, key in db.execute("select distinct language, key from unused where flight=? and substr(key, 1, 15)=? and substr(key, 28)=? and how='wrong'", mine).fetchall():
        limit(db, flight, language, key)


def limit(db, flight, language, key):
    """Ends the flight in a language that draws it wrong too often. Without C++ no other language can be measured on it. It goes on when enough right runs of C++ came."""
    good, wrong = (db.execute(f'select count(distinct vm) from {of} where flight=? and language=? and key=? and n >= 0', (flight, language, key)).fetchone()[0] for of in ('result', "(select * from unused where how='wrong')"))
    if fits(good, wrong):
        if language == 'cpp':
            db.execute("update run set state='waiting', why=null where flight=? and substr(key, 1, 15)=? and substr(key, 28)=? and state='failed' and why like ? and n >= 0", (flight, key[:15], key[27:], f'{UNSTEADY}%'))
    else:
        words = UNSTEADY if language == 'cpp' else 'Its pictures are not right'
        last = off(json.loads(db.execute("select numbers from unused where flight=? and language=? and key=? and how='wrong' order by at desc limit 1", (flight, language, key)).fetchone()[0]), right(db, flight, of_cpp(key)))
        db.execute("update run set state='failed', why=? where flight=? and substr(key, 1, 15)=? and substr(key, 28)=? and (language=? or ?='cpp' and language != 'check') and state='waiting' and n >= 0",
                   (f'{words}: wrong on {wrong} of {good + wrong} VMs. {last or ""}', flight, key[:15], key[27:], language, language))


def unsteady(db):
    """The flights that C++ draws wrong too often."""
    good = dict(db.execute("select key, count(distinct vm) from result where language='cpp' and n >= 0 group by 1").fetchall())
    mine = {k for k, in db.execute("select distinct key from run where language='cpp'")}
    return {f for (f, l, key), n in wrongs(db).items() if l == 'cpp' and key in mine and not fits(good.get(key, 0), n)}


def speeds(db):
    """{flight: {key of its C++ runs: {language: [pictures per second, its standard error as a share or None, key]}}}, the newest first, of those with which C++
    draws the flight the same, see fits(). C++: the mean of its runs. Another language: that, times how fast it was beside C++ on the same VM. Hosts differ and
    are shared with strangers, and this way they hit both alike. Only runs with right pictures are in the table."""
    runs, jobs, out, logs = {}, {}, {}, {}
    for f, l, key, fps, job, vm in db.execute('''select flight, language, key, json_extract(numbers, '$.fps'), job, vm from result as r where n >= 0 and language != 'check'
            and exists (select 1 from result where n=0 and flight=r.flight and language='cpp' and substr(key, 1, 15)=substr(r.key, 1, 15) and substr(key, 28)=substr(r.key, 28)) order by at desc'''):
        runs.setdefault(f, {}).setdefault(of_cpp(key), {}).setdefault(l, {}).setdefault(key, []).append((fps, job, vm))
        if l == 'cpp' and job:
            jobs[job] = key, fps
    wrong = wrongs(db)
    for f, programs in runs.items():
        out[f] = {}
        for cpp, languages in programs.items():
            key, mine = next(iter(languages.get('cpp', {'': ()}).items()))
            steady = fits(len({vm for *_, vm in mine}), wrong.get((f, 'cpp', key), 0))
            if not steady and not out[f]:
                break  # the newest code does not draw this flight the same each time: no score, also not an old one
            if len(mine) < PAIR or not steady:
                continue
            mean = sum(fps for fps, *_ in mine) / len(mine)
            out[f][cpp], logs[f, cpp, 'cpp'] = {'cpp': [mean, None, key]}, [math.log(fps) for fps, *_ in mine]
            for l in languages.keys() - {'cpp'}:
                key, mine = next(iter(languages[l].items()))  # of its newest program
                if len(mine) < PAIR or not fits(len({vm for *_, vm in mine}), wrong.get((f, l, key), 0)):
                    continue
                if ratios := [math.log(fps / jobs[job][1]) for fps, job, _ in mine if job in jobs and jobs[job][0] == cpp]:
                    logs[f, cpp, l] = ratios
                    out[f][cpp][l] = [mean * math.exp(sum(ratios) / len(ratios)), None, key]
    for l in LANGUAGES:
        one = spread([v for (*_, m), v in logs.items() if m == l])
        for (f, cpp, m), v in logs.items():
            if m == l and one is not None:
                out[f][cpp][l][1] = one / math.sqrt(len(v))
    return out


def save():
    """Every hour a copy of queue.db goes to another VM. The last 24 stay there. This VM's key opens only that folder there."""
    while True:
        if to := tools().get('save'):
            copy = f'{HOME}/queue-{time.strftime("%H", time.gmtime())}.db'
            with sqlite3.connect(f'{HOME}/queue.db', timeout=30) as db, sqlite3.connect(copy) as out:
                db.backup(out)
            out.close()
            done = subprocess.run(['rsync', '-az', '--remove-source-files', '-e', 'ssh -i ~/.ssh/bench -o StrictHostKeyChecking=accept-new -o ConnectTimeout=5 -o BatchMode=yes', copy, f'user@[{to}]:./'], capture_output=True, text=True)
            print(f'queue.db is saved: {done.stderr.strip() or "yes"}', flush=True)
        time.sleep(3600 if to else 60)


def together(by, languages, form):
    """The languages that are compared, and their scores on the flights that all of them have, see speeds(): never two versions of the game in
    one flight, and never flights as they are now, whose tracks are in `form`, together with older ones. A language with too few such flights is
    left out, that with the fewest first."""
    while True:
        news, olds = ([one for programs in by.values() if (one := next((o for k, o in programs.items() if languages <= o.keys() and (k[27:] in form) == new), None))] for new in (True, False))
        shared = news if len(news) >= FEW or not olds else olds
        others = languages - {'cpp'}
        if len(shared) >= FEW or not others:
            return languages, shared
        languages = languages - {min(sorted(others), key=lambda l: sum(any({'cpp', l} <= o.keys() for o in programs.values()) for programs in by.values()))}


def page():
    """What the page shows."""
    db = database()
    flights = [r[0] for r in db.execute("select flight from run where language != 'check' group by flight order by min(rowid)")]
    by, now, old = speeds(db), {}, {}
    for f in flights:  # each language's newest score stays until there is a newer one
        for one in by.get(f, {}).values():
            for l, score in one.items():
                now.setdefault((f, l), score)
    for f, key, fps in db.execute("select flight, key, json_extract(numbers, '$.fps') from result where n >= 0 and language='cpp' order by at"):
        old.setdefault((f, key[-12:]), (key, []))  # the first C++ that flew this same track is the one to compare with
        if old[f, key[-12:]][0] == key:
            old[f, key[-12:]][1].append(fps)
    shown = {l for _, l in now}
    compared, shared = together(by, shown, {k[27:] for k, in db.execute("select distinct key from run where language='cpp'")})
    totals = {}
    for l in LANGUAGES:
        if shared and l in compared:
            v = [one[l] for one in shared]
            sure = all(e is not None for _, e, _ in v)
            totals[l] = [round(sum(x for x, *_ in v) / len(v), 3), round(200 * math.sqrt(sum((x * e) ** 2 for x, e, _ in v)) / sum(x for x, *_ in v), 2) if sure else None]
    runs = {(f, l): [d or 0, n] for f, l, d, n in db.execute("select flight, language, sum(state='done'), count(*) from run where n >= 0 group by 1, 2")}
    out, reasons, wrong, keys, twice = [], {}, {}, {k for k, in db.execute("select distinct key from run where language != 'check'")}, sorted(unsteady(db))
    for (f, l, key), n in wrongs(db).items():
        if key in keys and (l == 'cpp' or f not in twice):  # where C++ does not repeat nobody can be right
            wrong.setdefault(f, {})[l] = n
    for f, l, why in db.execute('select flight, language, why from run where n >= 0 and why is not null order by heard'):
        reasons.setdefault(f, {})[l] = why
    for f in flights:
        fps = {l: round(now[f, l][0], 3) for l in LANGUAGES if (f, l) in now}
        track = now[f, 'cpp'][2][-12:] if (f, 'cpp') in now else ''
        first = old.get((f, track), (0, []))[1]
        films = {l: f'{f}-{l}.mp4?{now[f, l][2]}' for l in fps}
        if first:
            films['first'] = f'{f}-first-{track}.mp4'
        films = {l: v for l, v in films.items() if os.path.exists(f"{HOME}/videos/{v.split('?')[0]}")}
        out.append({'id': f, 'fps': fps, 'code': {l: now[f, l][2][3:15] for l in fps}, 'why': {l: why for l, why in reasons.get(f, {}).items() if l not in fps}, 'runs': {l: runs[f, l] for l in LANGUAGES if (f, l) in runs}, 'wrong': wrong.get(f, {}), 'first': first and round(sum(first) / len(first), 3) or None, 'video': films,
                    'unsure': {l: round(200 * now[f, l][1], 2) for l in fps if now[f, l][1] is not None}})
    done, all_ = db.execute("select sum(state='done'), count(*) from run where n >= 0 and language != 'check'").fetchone()
    running = db.execute("select count(*) from run where state='running'").fetchone()[0]
    vms = db.execute('select count(*) from vm where left is null and heard > ?', (time.time() - SILENT,)).fetchone()[0]
    drawing = [f'{f} in {l}' for f, l in db.execute("select flight, language from run where state='running' order by n < 0 limit 3")]
    rate = db.execute('select count(*) from result where n >= 0 and at > ?', (time.time() - 600,)).fetchone()[0] / 10
    more, alarm = state(db), tools().get('alarm', '')
    zen5, older, last = db.execute('''select coalesce(sum(quick), 0), coalesce(sum(not quick), 0), max(iif(quick, null, at)) from (select at, cpu like ? as quick from result join vm on vm.name=result.vm
        where n >= 0 and language != 'check' and (flight, language, key) in (select distinct flight, language, key from run))''', (f'%{QUICK}%',)).fetchone()
    db.close()
    known = len(os.listdir(f'{HOME}/flights'))
    behind = sorted(shown - {l for _, l in runs})
    return {'alarm': alarm, 'behind': behind, 'languages': list(LANGUAGES), 'flights': out, 'totals': totals, 'shared': len(shared), 'done': done or 0, 'runs': all_, 'rate': rate, 'running': running, 'vms': vms, 'repeated': more['repeated'], 'left_s': more['left_s'], 'round': more['round'], 'unsteady': twice, 'drawing': drawing, 'known': known, 'timed': PICTURES,
            'processors': {'zen5': zen5, 'older': older, 'last_older': last}}  # on what the runs of the round were flown, and when the last one on an older processor came


def pass_key():
    """VMs pass programs and patches on to each other over ssh. The key opens nothing but these files, and only who may talk to the queue gets it."""
    path = f'{HOME}/pass'
    if not os.path.exists(path):
        subprocess.run(['ssh-keygen', '-q', '-t', 'ed25519', '-N', '', '-C', 'cpuw-pass', '-f', path], check=True)
    with open(path) as f, open(path + '.pub') as g:
        return {'key': f.read(), 'public': g.read().strip()}


def code_of(folder):
    """What the VMs work with: the queue and their worker.py. benchmark/run has the same for a commit."""
    all_ = hashlib.sha256()
    for name in ('line.py', 'worker.py'):
        with open(f'{folder}/{name}', 'rb') as f:
            all_.update(f.read())
    return all_.hexdigest()


def checking(db):
    return bool(db.execute("select 1 from run where language='check' and state in ('waiting', 'running') limit 1").fetchone())


def tried(db):
    """What became of the next line.py and worker.py. `passed` is None until it is known. The time counts only while there is work for them."""
    now, next_, checks_ = time.time(), tools().get('next'), checking(db)
    if next_ and next_['passed'] is None:
        good = db.execute('select tried.vm, max(new) as new, count(*) as runs from tried join result on result.vm=tried.vm and result.at > tried.at where code=? group by 1', (next_['code'],)).fetchall()
        failed = db.execute("select count(*) from tried join unused on unused.vm=tried.vm and unused.at > tried.at where code=? and how='failed'", (next_['code'],)).fetchone()[0]
        runs, new = sum(r['runs'] for r in good), sum(r['new'] for r in good)
        next_['why'] = f'{runs} good runs and {failed} failed ones of {len(good)} VMs, {new} of them new'
        if not db.execute("select 1 from run where state='waiting' and language != 'check' limit 1").fetchone():
            next_['at'] = now
        elif runs >= GOOD_RUNS[0] and len(good) >= GOOD_RUNS[1] and new and runs >= 3 * failed:
            next_['passed'] = True
        elif now > next_['at'] + TRIED:
            next_['passed'] = False
        tools(next=next_)
    return {'code': code_of(os.path.dirname(os.path.abspath(__file__))), 'next': next_, 'checks': checks_}


class Queue(http.server.BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    lock = threading.Lock()
    db = None
    passing, have, here = threading.Lock(), {}, ''  # have: {patch or program: {address of who has it: {VM that takes it from there now: since when}}}
    worker = ''  # the sha256 of the worker.py beside this file. VMs with another one get it
    beside = None  # the process of the next line.py while a few VMs try it
    packing = set()  # what packed() makes just now
    words = {}  # when each VM said something last
    took = 0, {}  # when it was asked, and the seconds that a run of each flight takes
    last = since = 0  # when a VM was last heard, and since when there was no pause of all of them: that is a fault of the queue or its link, and no VM is lost by it

    def log_message(self, *a):
        pass

    def log_request(self, *a):  # of every answer
        if self.server.server_port == PORT and not NEXT:
            pathlib.Path(f'{HOME}/old-door').touch()  # its time says when somebody last came to PORT

    def answer(self, body, code=200, kind='application/json'):
        if not isinstance(body, bytes):
            body = json.dumps(body).encode()
        self.send_response(code)
        self.send_header('Content-Type', kind)
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def film(self, data):
        """Safari plays a video only from a server that can send a part of it."""
        part = re.fullmatch(r'bytes=(\d*)-(\d*)', self.headers.get('Range', ''))
        a, b = 0, len(data)
        if part and any(part.groups()):
            a, b = (int(part[1]), min(b, int(part[2] or b - 1) + 1)) if part[1] else (max(0, b - int(part[2])), b)
            if a >= b:
                self.send_response(416)
                self.send_header('Content-Range', f'bytes */{len(data)}')
                self.send_header('Content-Length', '0')
                return self.end_headers()
        self.send_response(206 if part else 200)
        self.send_header('Content-Type', 'video/mp4')
        self.send_header('Accept-Ranges', 'bytes')
        if part:
            self.send_header('Content-Range', f'bytes {a}-{b - 1}/{len(data)}')
        self.send_header('Content-Length', str(b - a))
        self.end_headers()
        self.wfile.write(data[a:b])

    def do_GET(self):
        path = urllib.parse.urlparse(self.path).path
        folder, _, name = path.strip('/').partition('/')
        if path == '/worker':
            folder, name = 'programs', Queue.worker
        file = f'{HOME}/{folder}/{name}'
        if folder == 'data':  # a map, by its sha256
            with open(f'{HOME}/data.json') as f:
                file = f"{HOME}/data/{json.load(f).get(name, '')}"
        if folder in ('programs', 'tracks', 'right', 'data', 'patches') and name.replace('-', '').isalnum() and os.path.isfile(file):
            with open(file, 'rb') as f:
                self.send_response(200)
                self.send_header('Content-Length', str(os.fstat(f.fileno()).st_size))
                self.end_headers()
                return shutil.copyfileobj(f, self.wfile, 1 << 20)
        if path == '/page/data.json':
            return self.answer(page())
        if path == '/start':
            now = tools().get('ahead') or tools()['round']
            db = database()
            towns = db.execute('select towns from run group by towns order by count(distinct flight) desc limit 1').fetchone()['towns']  # 22 on 2 January. What all 41 need is 1.5 GB more for each new VM, and few flights see them
            db.close()
            return self.answer({'start': tools().get('start'), 'data': now['data'], 'program': now['program'], 'towns': towns.split(',')})
        if path == '/key':
            return self.answer(pass_key())
        folder, _, name = path.strip('/').partition('/')
        file = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'page', name or 'index.html')
        if folder == 'page' and os.path.dirname(name) == '' and not name.startswith('.') and os.path.isfile(file):
            return self.answer(open(file, 'rb').read(), kind=KINDS.get(os.path.splitext(file)[1], 'application/octet-stream'))
        name = os.path.basename(path)
        if path == f'/page/videos/{name}' and name.endswith('.mp4') and os.path.exists(f'{HOME}/videos/{name}'):
            return self.film(open(f'{HOME}/videos/{name}', 'rb').read())
        self.answer({'error': 'nothing here'}, 404)

    def do_POST(self):
        long = int(self.headers.get('Content-Length', 0))
        body = self.rfile.read(long)
        if len(body) != long:  # the link broke. The VM sends it again
            self.close_connection = True
            return
        head, _, video = body.partition(b'\n')
        say = json.loads(head)
        # A burst of completed films can queue requests behind a
        # transaction. Start a worker's lease when it is actually handed
        # work. A delayed handler must never move its heartbeat backwards.
        next_, asked = tools().get('next'), time.time()
        Queue.words[say.get('vm')] = asked
        try:
            if next_ and not NEXT and self.alone_with(lambda db: self.tries(db, next_, say, time.time()), asked):
                return self.hand_on(body)
            if self.path == '/pass':
                return self.answer(self.giver(say, time.time()))
            self.answer(self.alone_with(lambda db: self.hear(db, say, video, len(body), time.time()), asked))
        except TimeoutError:  # nobody waits for the answer. The VM sends it again
            self.close_connection = True

    def alone_with(self, do, asked):
        with Queue.lock:
            self.in_time(asked)
            db = Queue.db = Queue.db or sqlite3.connect(f'{HOME}/queue.db', timeout=30, isolation_level=None, check_same_thread=False)
            db.row_factory = sqlite3.Row
            try:
                db.execute('begin immediate')
            except sqlite3.OperationalError:  # another program held the database all the time
                Queue.since = time.time()
                raise TimeoutError from None
            try:
                self.in_time(asked)
                made = do(db)
                db.execute('commit')
                return made
            except BaseException:
                db.execute('rollback')
                raise

    def in_time(self, asked):
        """Ends a request that waited too long. While requests wait, no VM is silent: the queue does not hear it."""
        now = time.time()
        if now > asked + 10:
            Queue.since = now
        if now > asked + HUNG:
            raise TimeoutError

    def tries(self, db, next_, say, now):
        """Whether this VM works with the next line.py and worker.py. It gets no flight of a check: the answer may only come from code that is known to work."""
        if next_['passed'] is False:
            return False
        if db.execute('select 1 from tried where code=? and vm=?', (next_['code'], say['vm'])).fetchone():
            return True
        me = db.execute('select * from vm where name=?', (say['vm'],)).fetchone()
        new = not me or me['result'] is None and me['tested'] is None
        if self.path != '/next' or say.get('leaving') or me and (me['checker'] or me['back']) or next_['passed'] or not new and now < next_['at'] + NEWS:
            return False
        have, live, old = db.execute('select count(*), coalesce(sum(left is null and heard > ?1), 0), coalesce(sum(left is null and heard > ?1 and not new), 0) from tried left join vm on name=vm where code=?2', (now - SILENT, next_['code'])).fetchone()
        if live >= TRY or (live - old >= BEGIN if new else old >= TRY - 1) or have >= 3 * TRY:  # a place stays free for a new one, and code that breaks its VMs gets no more of them
            return False
        db.execute('insert into tried values(?,?,?,?)', (next_['code'], say['vm'], now, new))
        db.execute('insert into vm(name, first, heard) values(?,?,?) on conflict(name) do update set heard=excluded.heard', (say['vm'], now, now))
        return True

    def hand_on(self, body):
        there = http.client.HTTPConnection('127.0.0.1', PORT + 1, timeout=20)
        try:
            there.request('POST', self.path, body)
            said = there.getresponse()
            self.answer(said.read(), said.status)
        except TimeoutError:  # it may hold the database, and then nobody else gets on
            if Queue.beside:
                Queue.beside.kill()
            self.answer({'error': 'the next queue does not answer'}, 502)
        except (OSError, http.client.HTTPException) as why:
            self.answer({'error': f'the next queue: {why}'}, 502)
        finally:
            there.close()

    def packed(self, name):
        """Packs a map that a VM lacks and no list names a patch for. False if there is no such map."""
        sha, _, from_ = name.partition('-')
        with open(f'{HOME}/data.json') as f:
            map_ = json.load(f).get(sha)
        if from_ != '0' or not map_:
            return False

        def work():
            print(f'{map_} is packed: a VM lacks it, and no list of maps names a patch for it', flush=True)
            try:
                pack(map_, f'{HOME}/patches/{name}')
            finally:
                Queue.packing.discard(name)
        if name not in Queue.packing:
            Queue.packing.add(name)
            threading.Thread(target=work, daemon=True).start()
        return True

    def giver(self, say, now):
        """Who gives this patch or program to the VM that asks: another one that has it, or else the queue's VM, each to two at once. So those that have it double with every copy."""
        with Queue.passing:
            if not any(os.path.exists(f"{HOME}/{folder}/{say['name']}") for folder in ('patches', 'programs')):
                return {'wait': 2} if self.packed(say['name']) else {'none': True}
            have = Queue.have.setdefault(say['name'], {Queue.here: {}})
            for taking in have.values():
                for vm in [vm for vm, since in taking.items() if vm == say['vm'] or since < now - 300 or Queue.words.get(vm, now) < now - 30]:  # a VM that lives says something every 5 s
                    del taking[vm]
            if say.get('got'):
                have[say['address']] = {}
                return {}
            if say.get('bad') and say['bad'] != Queue.here:
                have.pop(say['bad'], None)
            free = [a for a, taking in have.items() if len(taking) < 2]
            if not free:
                return {'wait': 1}
            one = min(free, key=lambda a: (a == Queue.here, len(have[a])))  # its link is for the answers
            have[one][say['vm']] = now
            return {'from': one}

    def hear(self, db, say, video, size, now):
        vm = say['vm']
        if now - Queue.last > 10:
            Queue.since = now
        Queue.last = now
        if 'host' in say:
            say['host'] = ':'.join(say['host'].split(':')[:4])  # the same for all VMs of one machine, see benchmark/run
        db.execute('''insert into vm(name, first, heard, started, cpu, host) values(?,?,?,?,?,?) on conflict(name) do update set heard=excluded.heard, left=null,
                   started=coalesce(started, excluded.started), cpu=coalesce(cpu, excluded.cpu), host=coalesce(host, excluded.host)''', (vm, now, now, say.get('started'), say.get('cpu'), say.get('host')))
        if say.get('cores') is not None:
            db.execute('update vm set cores=?, tested=? where name=?', (say['cores'], now, vm))
        if self.path != '/result' and db.execute('select 1 from vm where name=? and back=2', (vm,)).fetchone():  # see back()
            db.execute('update vm set left=? where name=?', (now, vm))
            return {'go': False}
        if self.path == '/result':
            db.execute('update vm set result=coalesce(result, ?) where name=?', (now, vm))
        else:
            db.execute('update vm set step=? where name=?', (say.get('step', 'work'), vm))
        if self.path == '/place':
            if say['host'] not in tools().get('apart', ()):
                return {'go': True}
            db.execute("update vm set step='plug', left=? where name=?", (now, vm))
            return {'wait': 5}
        checker = self.checker(db, vm, now)
        said = self.ahead(db, vm, checker, now) if say.get('code') == Queue.worker else {}  # an older worker.py may not know how to fetch it
        if self.path == '/still':  # a run that was given up while its VM could not be heard goes on, unless another VM has it by now
            going = [bool(self.mine(db, run, vm)) if run['language'] == 'check' else run['n'] >= BESIDE and run['program'] == tools()['round']['program'] or
                     db.execute("select 1 from (select how from handed where vm=? and flight=? and language=? and n=? order by at desc limit 1) where how is null or how='lost'", (vm, run['flight'], run['language'], run['n'])).fetchone() and self.mine(db, run, vm)  # its result can come before this question
                     for run in say['runs']]
            for run in (r for r in going if r and r is not True):
                db.execute("update run set state='running', vm=?, heard=? where flight=? and language=? and n=?", (vm, now, run['flight'], run['language'], run['n']))
            return {'go': any(going), **said}
        if self.path == '/result':
            self.take(db, say['run'], say['job'], say['numbers'], say['took'], vm, video, size, now)
            return {}
        if say.get('leaving'):
            db.execute('update vm set left=?, step=? where name=?', (now, f"ended: {say['leaving']}", vm))
            return {'go': False}
        # Runs of VMs that went silent, and of this one: who asks for work has none, so its worker.py has begun anew.
        for r in db.execute('select job, flight, language, n, vm from handed join vm on name=vm where ended is null and (vm=? or vm.heard < ? and ? > ?)', (vm, now - SILENT, now - SILENT, Queue.since)).fetchall():
            db.execute("update handed set ended=?, how='lost' where job=? and flight=? and language=? and n=?", (now, *tuple(r)[:4]))
            if db.execute("select 1 from run where flight=? and language=? and n=? and vm=? and state='running'", tuple(r)[1:]).fetchone():
                again(db, tuple(r)[1:4], 'its VM went silent', math.inf)  # this says nothing about the run
            alone(db, r['job'])
        if Queue.since < now - GONE:  # who says nothing for so long while others do is switched off or broken: `run` deletes it
            db.execute('update vm set left=? where left is null and heard < ?', (now, now - GONE))
        if say.get('code') != (code := Queue.worker):  # it fetches the worker.py of now and starts again with it
            return {'renew': code}
        (its, *lacks), wanted = say['like'], tools().get('library')
        if why := ', '.join([f'{its} instead of {wanted}'] * (wanted not in (None, its)) + lacks):
            db.execute('update vm set left=? where name=?', (now, vm))
            return {'go': False, 'why': why}
        if db.execute('select 1 from vm where name=? and back=3', (vm,)).fetchone():
            db.execute('update vm set left=? where name=?', (now, vm))
            return {'go': False, 'why': 'there are too many VMs'}
        if db.execute('select 1 from vm where name=? and coalesce(started, first) < ?', (vm, now - LIFE + LAST)).fetchone():
            db.execute('update vm set left=? where name=?', (now, vm))
            return {'go': False}
        me = db.execute('select * from vm where name=?', (vm,)).fetchone()
        if me['tested'] is None or db.execute("select 1 from unused where vm=? and how='stolen' and at > ?", (vm, me['tested'])).fetchone():
            return {'test': True, **said}  # a new VM, and one whose host has just spoilt a run
        if not checker and self.poor(db, me, now):
            db.execute('update vm set left=?, back=1 where name=?', (now, vm))
            return {'go': False}
        last = db.execute('select how, ended from handed where vm=? and ended is not null order by ended desc limit 3', (vm,)).fetchall()
        if len(last) == 3 and all(r['how'] == 'fault' for r in last) and last[0]['ended'] > now - 30:
            return {'wait': 10, **said}  # what is wrong with it is not over within a second
        coming = said.get('ahead') or {}
        flies = db.execute("select 1 from run where language='check' and state='waiting' limit 1").fetchone()
        if not checker and not flies and coming and not coming['program'] and coming['due'] - 60 < now < coming['due'] + 120:  # its program is about to come
            return {'wait': 2, **said}
        runs = [] if brake(db) else self.pick(db, say.get('players', {}), vm, said, checker)
        if runs:
            job, best = f'{vm}-{now:.0f}', right(db, runs[0]['flight'], of_cpp(runs[0]['key'])) if runs[0]['language'] != 'check' else None
            version = db.execute('select data, against from version where id=?', (runs[0]['n'],)).fetchone() if runs[0]['language'] == 'check' else tools()['round']
            views = runs[0]['flight'].startswith(VIEWS)
            if runs[0]['language'] == 'check' and not views:
                best = look(db, version['against'], runs[0]['flight'].split('~')[0], runs[0]['track'])
            if len(runs) > 1 and not (best and best['kept']):
                runs.sort(key=lambda r: r['language'] != 'cpp')  # C++ makes the right pictures for the others
            for r in runs:
                db.execute('insert into handed values(?,?,?,?,?,?,null,null)', (job, now, r['flight'], r['language'], r['n'], vm))
                db.execute("update run set state='running', vm=?, heard=? where flight=? and language=? and n=?", (vm, now, r['flight'], r['language'], r['n']))
            return {**said, 'job': job, 'data': version['data'], 'right': best, 'pictures': 'each' if views else PICTURES if runs[0]['n'] >= 0 else self.piece(runs[0]), 'runs': [
                {**{k: r[k] for k in ('flight', 'language', 'n', 'key', 'program', 'track')}, 'towns': r['towns'].split(',')} for r in runs]}
        if checker:
            return {'wait': 2, 'stay': STAY, **said}
        # Nothing to do now. A few VMs stay in case a run is lost, the others go, unless runs wait for their flight's first one.
        running = db.execute("select count(*) from run where state='running'").fetchone()[0]
        if db.execute("select 1 from run where state='waiting' limit 1").fetchone():
            return {'wait': 2, **said}
        idle = db.execute("select count(*) from vm where left is null and heard > ? and checker is null and name not in (select vm from run where state='running')", (now - SILENT,)).fetchone()[0]
        last = db.execute('select max(coalesce(answered, asked)) from version').fetchone()[0] or 0
        if idle > ((running + 9) // 10 if last < now - SOON else CHECKERS):
            db.execute('update vm set left=? where name=?', (now, vm))
            return {'go': False}
        return {'wait': 2, **said}

    def checker(self, db, vm, now):
        """Whether this VM does nothing but checks. They are on the quietest model, one on each host, and there are WARM of them while the last check was asked for less than STAY ago."""
        if NEXT:
            return False
        me = db.execute('select * from vm where name=?', (vm,)).fetchone()
        lately = (db.execute('select max(asked) from version').fetchone()[0] or 0) > now - STAY
        if me['checker']:
            if not lately or (me['started'] or 0) < now - YOUNG or (me['cores'] or 0) < CORES[0]:
                db.execute('update vm set checker=null where name=?', (vm,))
                return False
            return True
        if not lately or not me['result'] or (me['started'] or 0) < now - YOUNG / 2 or (me['cores'] or 0) < CORES[0] or QUICK not in (me['cpu'] or ''):
            return False
        have = [host for host, in db.execute('select host from vm where checker=1 and left is null and heard > ?', (now - SILENT,))]
        if len(have) >= WARM or me['host'] in have or ' model 2 ' not in me['cpu'] and db.execute("select 1 from run where state='waiting' and language != 'check' limit 1").fetchone():
            return False
        db.execute('update vm set checker=1 where name=?', (vm,))
        return True

    def ahead(self, db, vm, checker, now):
        """What this VM should fetch now for the version that comes next. Those that will fly its check go first, the others when it has passed."""
        next_, round_ = tools().get('ahead'), tools()['round']
        if checker:
            return {'ahead': next_ or {k: round_[k] for k in ('commit', 'data', 'program')}}
        if not next_ or next_['data'] == round_['data'] and next_['program'] in (None, round_['program']):
            return {}
        me = db.execute('select * from vm where name=?', (vm,)).fetchone()
        if me['ahead'] != next_['commit']:
            states = [r['state'] for r in db.execute("select distinct state from run where language='check' and n=(select id from version where name=?)", (next_['commit'],))]
            tried = db.execute("select id, (select count(*) from handed where language='check' and n=id and ended is null) - (select count(*) from run where language='check' and n=id and state='running') as more from version where name=?", (next_['commit'],)).fetchone()
            if tried and deaths(db, tried['id'])[1]:
                return {}
            if states != ['done']:
                slow = (me['cores'] or 0) < CORES[0] or QUICK not in (me['cpu'] or '')  # these only when nobody better came for a minute since it can be flown
                if slow and now < next_['due'] + 60 or tried and self.spare(db, vm, tried['id']) or db.execute("select count(*) from vm where (ahead=? or checker=1) and left is null and heard > ? and not (? and name in (select vm from handed where ended is null and language != 'check'))", (next_['commit'], now - SILENT, next_['program'] is not None)).fetchone()[0] >= CHECKERS + (tried['more'] + len(overdue(db, tried['id'])) if tried else 0):  # once it can be flown, those that are still busy with a run do not count
                    return {}
            db.execute('update vm set ahead=? where name=?', (next_['commit'], vm))
        return {'ahead': next_}

    def poor(self, db, me, now):
        """Whether this VM has a bad place and may go. A new one costs next to nothing and goes at once. Of those that have flown STAND of the wanted stay, and those with the least of their cores go first."""
        here = 'left is null and heard > ?'
        new = [(r['cores'], QUICK in (r['cpu'] or '')) for r in db.execute('select cores, cpu from vm where first > ? and cores is not null', (now - 900,))]
        came = [cores for cores, _ in new]  # as good as they are now, and that is after the first test for most
        least = CORES[0] if len(came) < 10 else next((c for c in CORES if sum(x >= c for x in came) * GOOD >= len(came)), 0)
        crowd = me['result'] is None and db.execute(f"select count(*) from vm where host=? and name != ? and {here}", (me['host'], me['name'], now - SILENT)).fetchone()[0] >= CROWD
        old = me['result'] is None and me['cpu'] and QUICK not in me['cpu'] and sum(quick for _, quick in new) * GOOD >= len(new) > 0 and \
            db.execute(f'select count(*) from vm where {here}', (now - SILENT,)).fetchone()[0] > STAND * tools().get('wanted', 0)  # as long as others come, and enough are there
        if me['cores'] >= least and not crowd and not old and not (least and me['cores'] < BUSY[3] and self.busy(db, me['host'], now)):
            return False
        others = [c for c, in db.execute(f'select coalesce(cores, 1) from vm where {here} and result is not null', (now - SILENT,))]
        return me['result'] is None or sum(c < me['cores'] for c in others) < len(others) - STAND * tools().get('wanted', 0)

    def busy(self, db, host, now):
        """Whether others on this host take too much of it, see BUSY."""
        here = 'at > ? and vm in (select name from vm where host=?)'
        good, bad = (db.execute(f'select count(*) from {what} and {here}', (now - BUSY[0], host)).fetchone()[0] for what in ('result where n >= 0', "unused where how='stolen'"))
        return bool(host) and bad >= BUSY[1] and bad >= BUSY[2] * (good + bad)

    def mine(self, db, run, vm):
        """The run as the queue knows it, if this VM may still bring its result."""
        if run['language'] == 'check':  # two VMs may fly the same
            return db.execute("select * from run where flight=? and language='check' and n=? and state in ('running', 'waiting')", (run['flight'], run['n'])).fetchone()
        return db.execute("select * from run where flight=? and language=? and n=? and key=? and (state='running' and vm=? or state in ('waiting', 'failed') and n != 0)",
                          (run['flight'], run['language'], run['n'], run['key'], vm)).fetchone()

    def take(self, db, run, job, numbers, took, vm, video, size, now):
        who, how = (run['flight'], run['language'], run['n']), 'done'
        mine = run['n'] >= BESIDE or self.mine(db, run, vm)
        timed, cpp = run['n'] >= 0 and run['language'] != 'check' and 'error' not in numbers, of_cpp(run['key'])
        if 'odd' in numbers:
            odd(db, run, numbers, cpp, video, vm, now)
        judges = 'marks' in numbers and (run['language'] == 'check' or timed and run['language'] == 'cpp' and mine)  # what it drew counts in what is right
        before = (timed or judges) and right(db, run['flight'], cpp)
        if judges and run['language'] == 'check':
            marks, flight = json.dumps(numbers['marks'], separators=(',', ':')), run['flight'].split('~')[0]
            if video:
                numbers['kept'] = put_data(video, 'right') if mine or not drawn(db, run['flight'], run['key']).get(marks, (0, None))[1] else None
            elif of := db.execute('select against from version where id=?', (run['n'],)).fetchone():  # it drew what that version draws
                numbers['kept'] = drawn(db, flight, drew(db, of['against'], flight, run['track'])).get(marks, (0, None))[1]
        if mine and timed and run['language'] == 'cpp' and video:  # it draws other pictures than those that were the right ones when it began
            numbers['kept'] = put_data(video, 'right')
        why = off(numbers, before) if before else '' if run['language'] == 'cpp' else None
        if not mine:
            how = 'late'
        elif 'error' in numbers and run['language'] == 'check':
            ended = re.match(r'the player ended with (-?\d+):', numbers['error'])
            how = 'died' if ended and int(ended[1]) not in NOT_ITS_FAULT or numbers['error'].startswith('a view') else 'fault'  # a view without numbers that was drawn, see VIEWS
            print(f"check of {run['flight']} on {vm}: {numbers['error']}", flush=True)
            sound = "exists (select 1 from handed where vm=? and how='done')"
            others = db.execute(f"select 1 from unused where key=? and language='check' and how='died' and vm != ? and {sound.replace('?', 'unused.vm')} and {sound}", (run['key'], vm, vm)).fetchone()
            if how == 'fault' and mine['vm'] != vm:
                pass  # another VM flies it already
            else:
                db.execute("update run set state=?, vm=null, heard=?, tries=tries + 1, why=? where flight=? and language=? and n=?", ('failed' if how == 'died' and others else 'waiting', now, numbers['error'], *who))
        elif 'error' in numbers:
            ours = numbers['error'].startswith('Traceback')  # a fault of worker.py says nothing about the flight. brake() stops us if all have it
            how = 'fault' if ours else 'failed'
            print(f"{run['language']} {run['flight']} failed on {vm}: {numbers['error']}", flush=True)
            if run['n'] < BESIDE:
                again(db, who, numbers['error'], math.inf if ours else AGAIN)
        elif timed and why is None and run['language'] != 'cpp':  # meanwhile other pictures are the right ones, and only a VM can compare
            how = 'old'
            again(db, who, 'its pictures were not compared with the right ones', math.inf)
        elif timed and why != '':
            how, why = 'wrong', why or 'its pictures are others than those of most C++ runs'
            print(f"{run['language']} {run['flight']} on {vm}: {why}", flush=True)
            db.execute("update run set state='waiting', vm=null, why=? where flight=? and language=? and n=? and state='running'", (why, *who))
        elif 0 <= run['n'] < BESIDE and run['language'] != 'check' and numbers['noise'] > STOLEN and mine['tries'] < AGAIN:
            how = 'stolen'
            again(db, who, 'its host was too busy')
        else:
            db.execute("update run set state='done', vm=?, why=null where flight=? and language=? and n=?", (vm, *who))
            db.execute('insert into result values(?,?,?,?,?,?,?,?,?,?)', (now, *who, run['key'], vm, took, size, json.dumps(numbers), job))
            if run['n'] < 0:
                self.join(db, run, video)
        db.execute('update handed set ended=?, how=? where job=? and flight=? and language=? and n=?', (now, how, job, *who))
        if how != 'done':
            db.execute('insert into unused values(?,?,?,?,?,?,?,?)', (now, *who, run['key'], vm, how, json.dumps(numbers)))
            if crash(numbers.get('error')):
                threading.Thread(target=name_places, args=(run['program'], now, vm), daemon=True).start()
            if how in ('died', 'failed', 'fault'):
                self.never(db, vm, now)
        else:
            self.broken(db, run, vm, now)
        alone(db, job)
        if judges and before and (after := right(db, run['flight'], cpp))['marks'] != before['marks']:
            judge(db, run['flight'], cpp, after)
        elif how == 'wrong' or how == 'done' and timed and run['language'] == 'cpp':
            limit(db, run['flight'], run['language'], run['key'])

    def broken(self, db, run, vm, now):
        """This flight went well here. If the program crashed in it on another VM, and in other flights there too, that VM is broken: it gets no more
        work, and what it brought in the last hour is flown again. The crashes stay written down and count in a check."""
        for other, in db.execute("select distinct vm from unused where flight=? and key=? and vm != ? and json_extract(numbers, '$.error') is not null", (run['flight'], run['key'], vm)).fetchall():
            if db.execute('select 1 from vm where name=? and back=2', (other,)).fetchone():
                continue
            flights = {(f, k) for f, k, why in db.execute("select flight, key, json_extract(numbers, '$.error') from unused where vm=? and how in ('died', 'failed')", (other,)) if crash(why)}
            if sum(bool(db.execute('select 1 from result where flight=? and key=? and vm != ? limit 1', (f, k, other)).fetchone()) for f, k in flights) < BAD:
                continue
            print(f'{other} is broken: the program crashed there in {len(flights)} flights that went well elsewhere', flush=True)
            db.execute('update vm set left=?, back=2 where name=?', (now, other))
            for r in db.execute('select rowid, flight, language, n, key from result where vm=? and at > ?', (other, now - 3600)).fetchall():
                db.execute("update run set state='waiting', vm=null where flight=? and language=? and n=? and key=? and state='done'", tuple(r)[1:])
                db.execute('delete from result where rowid=?', (r['rowid'],))

    def never(self, db, vm, now):
        """A VM whose first BAD jobs all failed gets no more work: it is free again at once and would take the next run first. That is no try of its runs."""
        its = db.execute('select job, flight, language, n, how from handed where vm=? and ended is not null', (vm,)).fetchall()
        if len({r['job'] for r in its}) < BAD or any(r['how'] not in ('died', 'failed', 'fault') for r in its):
            return
        print(f'{vm} goes: its first {len(its)} runs failed', flush=True)
        db.execute('update vm set left=?, back=2 where name=?', (now, vm))
        for r in its:
            if r['how'] == 'failed':
                who = r['flight'], r['language'], r['n']
                db.execute("update run set state='waiting', vm=null, tries=max(0, tries - 1) where flight=? and language=? and n=? and state in ('waiting', 'failed')", who)
                db.execute("update run set state='waiting', why=null where flight=? and state='failed' and why like 'there are no right pictures to compare with:%' and ? = 'cpp 0'", (r['flight'], f"{r['language']} {r['n']}"))

    def piece(self, run):
        end = os.path.getsize(f"{HOME}/tracks/{run['track']}") // CAMERA - LEAD
        return f"{(-run['n'] - 1) * PIECE}-{min(-run['n'] * PIECE, end)}"

    def join(self, db, run, video):
        """Keeps a piece of a film. The last one to come makes the film."""
        os.makedirs(f'{HOME}/pieces', exist_ok=True)
        name, key = f"{run['flight']}-{run['language']}", run['key']
        with open(f"{HOME}/pieces/{name}-{-run['n']}.mp4", 'wb') as f:
            f.write(video)
        states = db.execute('select n, state from run where flight=? and language=? and n < 0 order by n desc', (run['flight'], run['language'])).fetchall()
        if any(r['state'] != 'done' for r in states):
            return
        with open(f'{HOME}/pieces/{name}.txt', 'w') as f:
            f.writelines(f"file '{name}-{-r['n']}.mp4'\n" for r in states)
        os.makedirs(f'{HOME}/videos', exist_ok=True)
        path, first = f'{HOME}/videos/{name}.mp4', f"{HOME}/videos/{run['flight']}-first-{key[-12:]}.mp4"
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'concat', '-i', f'{HOME}/pieces/{name}.txt', '-c', 'copy', '-movflags', '+faststart', path + '.new.mp4'], check=True, stdin=subprocess.DEVNULL)
        os.rename(path + '.new.mp4', path)
        if run['language'] == 'cpp' and not os.path.exists(first):
            os.link(path, first)

    def spare(self, db, vm, id):
        """Whether this VM leaves the flights of a check to others: its processor is slow, or does not count instructions, so that it cannot tell the cost, or its host is busy and few flights are left. It flies when for 20 seconds nobody else has taken one."""
        cpu = db.execute('select cpu from vm where name=?', (vm,)).fetchone()
        counts = db.execute("select json_extract(numbers, '$.instructions') from result where vm=? and n >= 0 and flight not like ? order by at desc limit 1", (vm, VIEWS + '%')).fetchone()
        return bool(cpu and cpu[0] and QUICK not in cpu[0] or counts and counts[0] == 0 or (self.taken(db, vm) or 0) >= TAKEN[1] and db.execute("select count(*) from run where language='check' and n=? and state='waiting'", (id,)).fetchone()[0] < FINAL) and time.time() < 20 + max(
            db.execute('select began from version where id=?', (id,)).fetchone()[0], db.execute("select max(at) from handed where language='check' and n=?", (id,)).fetchone()[0] or 0)

    def taken(self, db, vm):
        """The largest share of this VM's cores that its host took in a run lately, see TAKEN. None if it has flown none."""
        return db.execute("""select max(json_extract(numbers, '$.noise')) from (select numbers from result where vm=? and at > ? union all select numbers from unused where vm=? and how='stolen' and at > ?)""", (vm, time.time() - TAKEN[0]) * 2).fetchone()[0]

    def of_check(self, db, ready, vm, checked):
        """The flight of this check that this VM should fly now, or None. ready: {program: its towns}."""
        waiting = [dict(r) for r in db.execute("select * from run where language='check' and n=? and state='waiting' and not exists (select 1 from unused where key=run.key and language='check' and vm=? and how in ('died', 'fault'))", (checked['id'], vm))]
        if not ready and not db.execute('select 1 from vm where name=? and result is not null', (vm,)).fetchone() and \
                db.execute('select count(*) from vm where result is not null and left is null and heard > ?', (time.time() - SILENT,)).fetchone()[0] > len(waiting):
            return None  # it still fetches its files: on 2 January such VMs needed 350 s for a flight, the others 180, and the one with 33 towns held up an answer by 4 minutes
        if self.spare(db, vm, checked['id']):
            return None
        died = {f for f, in db.execute("select flight from unused where language in ('cpp', 'check') and how in ('failed', 'died') and json_extract(numbers, '$.error') like 'the player ended with -11%'")}
        took = dict(db.execute("select flight, avg(took) from result where language='check' group by flight").fetchall())
        groups = {}
        for r in waiting:
            groups.setdefault(r['towns'], []).append(r)
        mine = ready.get(checked['program'])
        busy = [dict(r) for r in db.execute("select *, (select max(at) from handed where flight=run.flight and language='check' and n=run.n) as given from run where language='check' and n=? and state='running' and vm != ? order by given", (checked['id'], vm))]
        there = {}  # VMs that will be done with these towns soon
        for r in busy:
            if r['given'] > time.time() - LONG:
                there[r['towns']] = there.get(r['towns'], 0) + 1
        for r in waiting:  # one that did not end well goes to a VM that has its towns ready, or after 20 seconds to any
            if r['tries'] and (r['towns'] == mine or r['heard'] < time.time() - 20):
                return r
        if mine not in groups:
            seconds = {t[0]: t[-1] for t in known_towns()}
            since = dict(db.execute("select towns, ? - min(at) from handed join run using(flight, language, n) where language='check' and n=? group by towns", (time.time(), checked['id'])).fetchall())
            # A flight with most towns takes longest. So it goes out first to a VM whose host takes nothing
            most, lost = [t for t in groups if t not in since and t.count(',') >= HEAVY], self.taken(db, vm)
            if most and lost is not None and lost < TAKEN[2]:
                mine = max(most, key=lambda t: t.count(','))
            else:
                if lost is not None and lost >= TAKEN[1]:
                    groups = {t: v for t, v in groups.items() if t.count(',') < LIGHT} or groups
                # The work that is left in each group, with the time that its towns still need to get ready, also where a VM has begun with them. Without that a flight with
                # 29 towns waited 170 s for the one VM that flew the other flight with them, and was the last one in 5 of 26 checks of 2 January
                share = {t: (sum(took.get(r['flight'].split('~')[0], 80) for r in v) + max(0, start(t) - (since[t] if t in there else 0))) / (there.get(t, 0) + 1) for t, v in groups.items()}
                # Else others are done with it before this VM is ready. But they have to get ready too: on 2 January 31 VMs had just begun, and 200 others were sent away
                share = {t: s for t, s in share.items() if t not in there or s > min(since[t], sum(seconds[town] for town in t.split(',') if town) / 6)}
                mine = max(share, key=share.get, default=None)
                mine = next((t for t in ready.values() if share.get(t, 0) > 0.6 * share[mine]), mine) if share else None
        if mine in groups:
            return max(groups[mine], key=lambda r: (r['flight'].split('~')[0] in died, took.get(r['flight'].split('~')[0], 80)))
        # No flight waits that this VM should take. It helps with one that takes long, best with one that it is ready for, but not if a VM on the same host is at it
        for r in sorted(overdue(db, checked['id']), key=lambda r: r['towns'] != ready.get(checked['program'])):
            if not db.execute("select 1 from handed join vm on vm.name=handed.vm where flight=? and language='check' and n=? and ended is null and (name=? or host=(select host from vm where name=?))", (r['flight'], r['n'], vm, vm)).fetchone():
                return r

    def pick(self, db, players, vm, said, checker):
        """A job for this VM: one flight in each language that it holds. players: {program: towns that are ready}.
        Getting towns ready takes minutes, and only runs with the same towns ready give the same pictures. So a VM stays with the flights of its towns until none waits.
        Then it goes where most work waits for each VM. Of those flights the first C++ runs come first and alone if the check has not flown them: they make the right pictures, and without those no other can be flown.
        Then the first runs of all languages, see FIRST, then the second, then the third. Films come last. Among equals flights that this VM has not flown, then it is random.
        A version that is checked goes ahead of all this. Its VMs share the towns by the work that they have, and keep the towns of the check before if they can."""
        ready = {p: ','.join(t) for p, t in players.items()}
        # Checks at the same time share the VMs evenly, and a VM stays with the one whose program it holds
        for checked in () if NEXT else db.execute(f'''select distinct v.id, v.program, v.name, v.trial from version as v join run on language='check' and n=v.id and state in ('waiting', 'running')
                order by v.trial, v.answered is null desc, v.program in ({','.join('?' * len(ready))}) desc, (select count(distinct vm) from handed where language='check' and n=v.id and ended is null), v.asked''', [*ready]).fetchall():
            if checked['trial'] and db.execute("select count(distinct vm) from handed join version as v on v.id=n where language='check' and ended is null and trial and vm != ?", (vm,)).fetchone()[0] >= TRIAL:
                continue
            if (said or (tools().get('ahead') or {}).get('commit') != checked['name']) and not deaths(db, checked['id'])[1]:
                if run := self.of_check(db, ready, vm, checked):
                    return [run]
        if checker:
            return []
        waiting = [dict(r) for r in db.execute("select flight, language, program, towns, n < 0 as film, min(n) as level, count(*) as c from run where state='waiting' and language != 'check' group by 1, 2, 3, 4, 5")]
        begun, towns, speaks, keys = {}, {}, {}, {}  # of each flight and language the state of its first run and its key; the towns of each flight; the language of each program
        for f, l, p, t, state_, key in db.execute("select flight, language, program, towns, state, key from run where n=0 and language != 'check'"):
            begun[f, l], towns[f], speaks[p], keys[f, l] = state_, t, l, key
        # Whether a wrong picture comes from the program or from one VM, only another VM can show: one that has not flown this flight in this language yet.
        # And a VM whose C++ run was wrong has nothing to measure the other languages against
        his = {(f, l): how for f, l, key, how in db.execute("select * from (select flight, language, key, 'done' as how from result where vm=? union all select flight, language, key, how from unused where vm=?) order by how='wrong'", (vm, vm)) if keys.get((f, l)) == key}
        shut = {(f, l) for f, l in his if db.execute("select 1 from unused where key=? and flight=? and language=? and how='wrong' and n >= 0", (keys[f, l], f, l)).fetchone()}
        shut |= {(f, l) for (f, one), how in his.items() if one == 'cpp' and how == 'wrong' for l in LANGUAGES}
        waiting = [r for r in waiting if (r['flight'], r['language']) not in shut]
        # The first run shows whether a language draws the flight right, the others wait for it
        waiting = [r for r in waiting if r['language'] == 'cpp' or begun.get((r['flight'], r['language'])) == 'done' or not r['film'] and begun.get((r['flight'], r['language'])) == 'waiting']
        right = {f for f, in db.execute("select flight from run where language='cpp' and n=0 and exists (select 1 from result where flight=run.flight and language in ('cpp', 'check') and n >= 0 and key=run.key)")}
        for r in waiting:
            r['first'] = r['language'] == 'cpp' and not r['film'] and not r['level'] and r['flight'] not in right
            r['now'] = r['film'] or r['first'] or r['flight'] in right
        all_ = waiting
        waiting = [r for r in waiting if r['now']]
        mine = next((','.join(t) for p, t in players.items() if p in speaks), None)
        if Queue.took[0] < time.time() - 60:  # over all results ever, and hardly another one a minute later
            Queue.took = time.time(), dict(db.execute('select flight, avg(took) from result where n >= 0 group by flight').fetchall())
        took, there = Queue.took[1], {}
        for f, in db.execute('select (select flight from handed where vm=name order by at desc limit 1) from vm where left is null and heard > ? and name != ?', (time.time() - SILENT, vm)):
            there[towns.get(f)] = there.get(towns.get(f), 0) + 1
        early = sum(not r['film'] and not r['level'] and r['language'] != 'cpp' for r in all_) > FIRST
        for film, first in ((0, 1), (0, 0), (1, 0)) if early else ((0, 0), (1, 0)):
            work, least, now = {}, min((r['level'] for r in waiting if r['film'] == film), default=0), set()
            for r in all_:  # also runs that wait for the first one of their flight: they come soon
                if r['film'] == film and not (first and r['level']):
                    work[r['towns']] = work.get(r['towns'], 0) + (1 if first else r['c']) * (PIECE if film else took.get(r['flight'], 60))
                    if r['now'] and (film or r['level'] <= least + (AHEAD if r['towns'] == mine else 0)):
                        now.add(r['towns'])  # the runs that are next are here
            work = {t: w / (there.get(t, 0) + 1) for t, w in work.items() if t == mine or t not in there or w / (there[t] + 1) > start(t)}
            work = {t: w for t, w in work.items() if t in now}
            group = mine if mine in work else max(work, key=work.get, default=None)
            if group is not None:  # '' is the group of the flights without a town
                break
        else:
            return []
        waiting = [r for r in waiting if r['towns'] == group and r['film'] == film]
        holds = {speaks[p] for p in players if p in speaks} if group == mine else set()
        low = {}  # the lowest run that waits here in each language
        for r in waiting:
            low[r['language']] = min(r['level'], low.get(r['language'], r['level']))
        held = min((low[l] for l in holds if l in low), default=math.inf)
        others = {l: sum(r['c'] for r in waiting if r['language'] == l) for l, n in low.items() if l not in {'cpp', *holds} and n < held}  # these are behind
        fit = 1 if group.count(',') + 1 >= HEAVY else OTHERS
        if early and not film and held:  # none of its languages has a first run here. It changes to one that has, if those who hold that one would need longer than it needs to get ready
            due = collections.Counter()
            for r in waiting:
                if not r['level'] and r['language'] != 'cpp':
                    due[r['language']] += took.get(r['flight'], 60)
            have = dict(db.execute("select language, count(distinct vm) from handed join vm on name=vm where ended is null and heard > ? and vm != ? and flight in (select flight from run where towns=?) group by 1", (time.time() - SILENT, vm, group)).fetchall())
            if due := {l: s for l, s in due.items() if s / (have.get(l, 0) + 1) > start(group)}:
                holds, others, held = set(), due, math.inf
        if others or held == math.inf:
            if len(holds - {'cpp'}) >= fit and (held == math.inf or min(low[l] for l in others) + AHEAD < held):
                holds = set()
            room = fit - len(holds - {'cpp'})
            holds |= {'cpp', *sorted(others, key=lambda l: random.random() ** (1 / others[l]))[len(others) - min(room, len(others)):]}
        flown = {f for f, in db.execute('select flight from handed where vm=? and n >= 0', (vm,))}  # also what its busy host spoilt: another VM may do better
        waiting = [r for r in waiting if r['language'] in holds]
        if not waiting:
            return []
        best = min((not r['first'], r['level'], r['flight'] in flown) for r in waiting)
        equal = [r for r in waiting if (not r['first'], r['level'], r['flight'] in flown) == best]
        one = random.choices(equal, [r['c'] for r in equal])[0]
        find = "select * from run where state='waiting' and flight=? and language=? and (n < 0)=? order by n limit 1"
        if film or one['first']:
            return [dict(db.execute(find, (one['flight'], one['language'], film)).fetchone())]
        runs = [dict(r) for l in sorted(holds) if (one['flight'], l) not in shut and (r := db.execute(find, (one['flight'], l, 0)).fetchone())]
        if 'cpp' not in [r['language'] for r in runs]:
            beside = dict(db.execute("select * from run where flight=? and language='cpp' order by n desc limit 1", (one['flight'],)).fetchone())
            runs.append({**beside, 'n': BESIDE + db.execute('select count(*) from handed').fetchone()[0]})
        random.shuffle(runs)
        return runs


def report(seconds):
    """What the VMs did in the last seconds."""
    db, now = database(), time.time()
    since = now - seconds
    done = db.execute('select n, took, json_extract(numbers, "$.drawing_s") as drew from result where at > ?', (since,)).fetchall()
    vms = db.execute('select max(first, ?) as came, coalesce(left, iif(heard > ?, ?, heard)) as went from vm where heard > ? and coalesce(left, ?) > ?', (since, now - SILENT, now, since, now, since)).fetchall()
    if not done:
        raise SystemExit('Nothing was done.')
    alive, drew = sum(v['went'] - v['came'] for v in vms), sum(r['drew'] for r in done)
    timed = [r for r in done if r['n'] >= 0]
    print(json.dumps({'runs': len(timed), 'pieces': len(done) - len(timed), 'vms': round(alive / seconds, 1), 'runs_per_minute': round(len(timed) * 60 / seconds, 1), 'pieces_per_minute': round((len(done) - len(timed)) * 60 / seconds, 1),
                      'drawing_share': round(drew / alive, 3), 'seconds_per_run': round(sum(r['drew'] for r in timed) / max(1, len(timed)), 1), 'seconds_per_piece': round(sum(r['drew'] for r in done if r['n'] < 0) / max(1, len(done) - len(timed)), 1),
                      'lost': db.execute('select count(*) from vm where left is null and heard between ? and ?', (since, now - SILENT)).fetchone()[0]}))


if __name__ == '__main__':
    do, *rest = sys.argv[1:] or ['']
    if do == 'serve':
        random.seed()
        resource.setrlimit(resource.RLIMIT_NOFILE, (resource.getrlimit(resource.RLIMIT_NOFILE)[1],) * 2)  # 400 VMs fetch 32 maps at once each
        db, here = database(), os.path.dirname(os.path.abspath(__file__))
        if not NEXT:
            db.execute('update vm set heard=? where name in (select vm from handed where ended is null)', (time.time(),))  # nobody could be heard while this was off
        db.close()
        code, Queue.worker = code_of(here), put(f'{here}/worker.py', 'programs')
        Queue.here = subprocess.run("ip -6 -o addr show scope global | awk '{split($4,a,\"/\"); print a[1]; exit}'", shell=True, capture_output=True, text=True).stdout.strip()
        with open(os.path.expanduser('~/.ssh/authorized_keys'), 'r+') as f:
            if (public := pass_key()['public']) not in f.read():
                f.write(GIVE.format(HOME) + public + '\n')
        http.server.ThreadingHTTPServer.request_queue_size = 1024
        http.server.ThreadingHTTPServer.daemon_threads = True
        for port in (PORT,) if NEXT else (PORT, DOOR):
            threading.Thread(target=http.server.ThreadingHTTPServer(('127.0.0.1', port), Queue).serve_forever, daemon=True).start()
        if not NEXT:
            threading.Thread(target=save, daemon=True).start()
        of = ''
        while code_of(here) == code:
            next_ = not NEXT and tools().get('next') or {}
            wants = next_.get('code', '') if next_.get('passed') is not False else ''
            if Queue.beside and (wants != of or Queue.beside.poll() is not None):
                Queue.beside.kill()
                Queue.beside.wait()
                Queue.beside = None
            if wants and not Queue.beside:
                Queue.beside, of = subprocess.Popen([sys.executable, '-u', f'{HOME}/next/benchmark/line.py', 'serve'], env={**os.environ, 'CPUW_PORT': str(PORT + 1), 'CPUW_NEXT': '1'}), wants
            time.sleep(1)
        # New code has come. The service starts again with it.
        if Queue.beside:
            Queue.beside.kill()
    elif do == 'want':
        want(json.load(sys.stdin))
        print(json.dumps(state(database())))
    elif do == 'ahead':
        ahead(json.load(sys.stdin))
        print('{}')
    elif do == 'check':
        check(json.load(sys.stdin))
        print('{}')
    elif do == 'checks':
        print(json.dumps(checks(database())))
    elif do == 'make':
        print(json.dumps(make(*rest)))
    elif do == 'lacks':
        print('\n'.join(lacks(json.load(sys.stdin))))
    elif do == 'tried':
        print(json.dumps(tried(database())))
    elif do == 'try':
        print(json.dumps(tools(next={'code': rest[0], 'at': time.time(), 'passed': None, 'why': ''} if rest else None)))
    elif do == 'state':
        if rest:
            tools(wanted=int(rest[0]))
        print(json.dumps(state(database())))
    elif do == 'library':
        library(*rest)
        print('{}')
    elif do == 'back':
        back(rest)
        print('{}')
    elif do == 'rest':
        with database() as db:
            db.execute("update run set state='rests' where language=? and state='waiting'", rest)
        print('{}')
    elif do == 'leave':
        with database() as db:
            db.executemany('update vm set back=3 where name=? and left is null', [(vm,) for vm in rest])  # it hears so when it asks for work
        print('{}')
    elif do == 'apart':
        tools(apart=rest)
        print('{}')
    elif do == 'alarm':
        print(json.dumps(tools(alarm=rest[0])))
    elif do == 'whole':
        tools(whole=rest)
    elif do == 'start':
        have = tools()
        for old in {have.get('start_before')} - {None, have.get('start'), *rest}:  # 3 GB each. New VMs may still fetch the last one
            if os.path.exists(f'{HOME}/programs/{old}'):
                os.remove(f'{HOME}/programs/{old}')
        print(json.dumps(tools(start=rest[0], start_before=have.get('start'))))
    elif do == 'save':
        print(json.dumps(tools(save=rest[0])))
    elif do == 'report':
        report(float(rest[0]))
    else:
        raise SystemExit(__doc__)
