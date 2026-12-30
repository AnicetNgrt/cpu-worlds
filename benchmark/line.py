#!/usr/bin/env python3
"""The benchmark's queue. Runs on one VM, listens on 127.0.0.1 only; VMs reach it through Boat's private HTTPS link.

line.py serve                       the service
line.py want SOURCE LANGUAGES FLIGHTS RUNS   build what changed in SOURCE and queue what is missing ("all" for every one)
line.py make SOURCE LANGUAGE        on the build VM: builds the program and says its name and that of its source
line.py made LANGUAGE NAME PROGRAM  the build VM has put this program into programs/
line.py lacks SOURCE                the game's data files that the renderer needs and that are not in ~/bench/data
line.py state                       one line of JSON: runs waiting, running and done, VMs, seconds of work left
line.py alarm WHY                   what the page says is wrong ("" when it is over)
line.py port LANGUAGE COMMIT        the program of this commit was handed in
line.py back VM...                  their VMs stand on hosts of the live game and are deleted: their runs wait again
line.py report SECONDS              how well the last SECONDS went

A run is one flight in one language on one VM. Its key names the C++ program, the language's own program and the
flight. A run with an up-to-date key is never queued again, whatever else changes. All state is in one SQLite file.
"""
import hashlib, http.server, json, math, os, random, re, shutil, sqlite3, struct, subprocess, sys, threading, time, urllib.parse

HOME = os.environ.get('CPUW_BENCH', os.path.expanduser('~/bench'))
PORT = 8970
GAME = ['benchmark/build.py', 'benchmark/player.cpp', 'game/build.py', 'game/settings/worker.json', 'game/data.json', *(f'game/{d}' for d in ('core', 'scene', 'places', 'cable', 'traffic', 'worker'))]
LANGUAGES = {  # what each program is made of; every one starts again when C++ changes
    'cpp': [*GAME, 'ports/cpp'],
    'ftlc': [*GAME, 'ports/ftlc'],
    'odin': [*GAME, 'ports/odin'],
    'rattle': [*GAME, 'ports/rattle'],
    'blood': [*GAME, 'ports/blood'],
}
PICTURES = 30  # timed in each run, spread over the flight's 720
PIECE = 120  # pictures of a film that one run draws; the pieces are joined when all are there
STOLEN = 0.25  # a timed run whose host took more of its cores than this is taken again, but the last one counts. Above it the clock
# correction in player.cpp no longer holds. Set before any language but C++ had a score, the same for all
BRAKE = 20  # when this many runs in a row fail, something is wrong with all of them. No more are handed out until they are asked for again
AGAIN = 2  # times that one run is taken again at most, whatever the reason
# What a right picture may have at most against the first C++ run: the share of its pixels that differ, the difference in one colour of 255, the pixels
# that differ and touch each other, and the share in any square of 32 x 32. worker.py measures all four
RIGHT = (0.02, 2, 4, 0.05)
PRICE = 0.2  # dollars for one VM and hour
CORES = 0.7  # a new VM that gets less of its cores goes back before it does any work,
CROWD = 4  # and so does one on a host that already has this many of ours: they would take the time from each other.
CHANGE = 2  # At most this many times as many go back as stay. The rest stay, whatever they get
ALONE = 0.5  # The same for those that find only one to three of ours: one VM on each host is best, but many at work are better
START = 240  # seconds that getting other towns ready takes. A VM does not change to towns for which others will be done sooner
OTHERS = 2  # languages that a VM holds beside C++. More do not fit in its memory
BESIDE = 1000  # runs from this number on are C++ that flew beside another language, so that the two can be compared on one VM
SILENT = 60  # seconds without a word until a run counts as lost
KINDS = {'.html': 'text/html; charset=utf-8', '.css': 'text/css; charset=utf-8', '.mjs': 'text/javascript; charset=utf-8', '.svg': 'image/svg+xml', '.png': 'image/png'}
CAMERA = 736  # bytes of one picture in a flight's file


def database():
    db = sqlite3.connect(f'{HOME}/queue.db', timeout=30, isolation_level=None)
    db.row_factory = sqlite3.Row
    db.executescript('''
        pragma journal_mode=wal; pragma synchronous=normal;
        create table if not exists program(source text primary key, sha text);
        create table if not exists run(flight text, language text, n int, key text, program text, track text, towns text,
            state text default 'waiting', vm text, heard real, tries int default 0, why text, primary key(flight, language, n));
        create index if not exists run_state on run(state);
        create table if not exists result(at real, flight text, language text, n int, key text, vm text, took real, sent int, numbers text, job text);
        create index if not exists result_key on result(flight, language, key);
        create table if not exists vm(name text primary key, first real, heard real, left real, started real, cpu text, host text, cores real, back int default 0);
        create table if not exists unused(at real, flight text, language text, n int, key text, vm text, how text, numbers text);
        create table if not exists handed(job text, at real, flight text, language text, n int, vm text, ended real, how text);
        create index if not exists handed_job on handed(job);
    ''')
    return db


def put(path, kind):
    """Keeps a file under its own sha256 and returns that."""
    data = open(path, 'rb').read()
    sha = hashlib.sha256(data).hexdigest()
    keep = f'{HOME}/{kind}/{sha}'
    if not os.path.exists(keep):
        os.makedirs(os.path.dirname(keep), exist_ok=True)
        open(keep + '.new', 'wb').write(data)
        os.rename(keep + '.new', keep)
    return sha


def data_of(top):
    """Path, size and sha256 of the maps that the renderer reads."""
    return [(path, size, sha) for path, size, sha, who in json.load(open(f'{top}/game/data.json')) if 'worker' in who]


def lacks(top):
    return [path for path, size, sha in data_of(top) if not os.path.exists(f'{HOME}/data/{path}') or os.path.getsize(f'{HOME}/data/{path}') != size]


def source_of(top, folders):
    h = hashlib.sha256()
    for folder in folders:
        if os.path.isfile(f'{top}/{folder}'):
            h.update(folder.encode() + b'\0' + open(f'{top}/{folder}', 'rb').read() + b'\0')
        for at, inside, files in os.walk(f'{top}/{folder}'):
            inside.sort()
            for f in sorted(files):
                if not f.endswith('.md'):
                    path = os.path.join(at, f)
                    h.update(os.path.relpath(path, top).encode() + b'\0' + open(path, 'rb').read() + b'\0')
    return h.hexdigest()


def made(db, top, language):
    """The program that this source makes, or None if it was not built yet."""
    row = db.execute('select sha from program where source=?', (language + source_of(top, LANGUAGES[language]),)).fetchone()
    return row and row['sha']


def make(top, language):
    """Builds a language's program. It may take 20 GB and 90 minutes, so this runs on a VM of its own and not beside the queue."""
    db = database()
    sha = made(db, top, language)
    if not sha:
        out = f'{HOME}/build/{language}'
        subprocess.run(['rm', '-rf', out], check=True)
        built = subprocess.run([f'{top}/ports/{language}/build.sh', out], capture_output=True, text=True, timeout=5400)
        if built.returncode:
            raise SystemExit(f'{built.stdout[-3000:]}{built.stderr[-3000:]}\n{language} does not build')
        subprocess.run(['tar', 'cf', f'{out}.tar.zst', '-I', 'zstd -T0 -3', '--sort=name', '--mtime=@0', '--owner=0', '--group=0', '-C', out, '.'], check=True)
        sha = put(f'{out}.tar.zst', 'programs')
        db.execute('insert or replace into program values(?,?)', (language + source_of(top, LANGUAGES[language]), sha))
    return {'source': source_of(top, LANGUAGES[language]), 'program': sha}


def towns_of(track, towns):
    """The towns that the flight's pictures may depend on: all towns of the worlds that its camera is at. Even one that is out of
    sight has a say there, by its plants, its animals and its lamps."""
    data = open(track, 'rb').read()
    worlds = {struct.unpack_from('<i', data, at + 708)[0] for at in range(0, len(data), CAMERA)}
    return [name for name, body, *_ in sorted(towns, key=lambda t: -t[-1]) if body in worlds]  # the slowest first: the player gets them ready in this order


def known_towns():
    """Name, body, middle, half width, and the seconds that it takes to get ready. What the player says after a start with all of them."""
    with open(f'{HOME}/towns') as f:
        return [(n, int(b), *map(float, more)) for n, b, *more in map(str.split, f)]


def tools(**new):
    """What the VMs work with now: worker.py, the list of the maps and the round."""
    path = f'{HOME}/tools.json'
    have = json.load(open(path)) if os.path.exists(path) else {}
    if new:
        have.update(new)
        with open(path + '.new', 'w') as f:
            json.dump(have, f)
        os.rename(path + '.new', path)
    return have


def want(top, languages, flights, runs, commit, committed, now=''):
    began = time.time()
    have = [l for l in LANGUAGES if os.path.exists(f'{top}/ports/{l}/build.sh')]
    chosen = have if languages == 'all' else languages.split(',')
    if missing := [l for l in chosen if l not in have]:
        raise SystemExit(f'No program yet for {", ".join(missing)}')
    known = sorted(os.listdir(f'{HOME}/flights'), key=lambda n: hashlib.sha256(n.encode()).digest())  # sampleN: always the same mixed N
    names = known if flights == 'all' else known[:int(flights[6:])] if flights.startswith('sample') else flights.split(',')
    if missing := set(names) - set(known):
        raise SystemExit(f'No flight {", ".join(missing)}')
    if missing := lacks(top):
        raise SystemExit(f'{len(missing)} data files are not here, the first is {missing[0]}')
    with open(f'{HOME}/data.json', 'w') as f:
        json.dump(data_of(top), f)
    towns = known_towns()
    need = {n: ','.join(towns_of(f'{HOME}/flights/{n}', towns)) for n in names}
    db = database()
    programs = {l: made(db, top, l) for l in dict.fromkeys(['cpp', *chosen])}
    if missing := [l for l, sha in programs.items() if not sha]:
        raise SystemExit(f'Not built yet: {", ".join(missing)}')
    if not now and db.execute("select 1 from run where state in ('waiting', 'running') and substr(key, 4, 12) != ? limit 1", (programs['cpp'][:12],)).fetchone():
        raise SystemExit('A round with other code is not done yet. "now" ends it and starts this one.')
    tracks = {n: put(f'{HOME}/flights/{n}', 'tracks') for n in names}
    db.execute('begin immediate')
    added = 0
    for name, track in tracks.items():
        for language in chosen:
            key = f'{PICTURES}-' + ''.join(s[:12] for s in (programs['cpp'], programs[language], track))
            pictures = os.path.getsize(f'{HOME}/flights/{name}') // CAMERA - 8
            db.execute('delete from run where flight=? and language=? and key!=?', (name, language, key))
            for n in range(-(-(-pictures // PIECE)), runs):  # below 0: the pieces of its film, not timed
                old = db.execute('select key from run where flight=? and language=? and n=?', (name, language, n)).fetchone()
                if old and old['key'] == key:
                    db.execute("update run set state='waiting', tries=0, why=null where flight=? and language=? and n=? and state='failed'", (name, language, n))
                    db.execute("update run set towns=? where flight=? and language=? and n=? and state='waiting'", (need[name], name, language, n))
                else:
                    db.execute('insert or replace into run(flight, language, n, key, program, track, towns) values(?,?,?,?,?,?,?)',
                               (name, language, n, key, programs[language], track, need[name]))
                    added += 1
    db.execute(f'delete from run where flight not in ({",".join("?" * len(known))})', known)  # a flight that is gone is gone from the benchmark
    db.execute('commit')
    kept = {sha for sha, in db.execute("select json_extract(numbers, '$.kept') from result where language='cpp' and key in (select key from run)")}
    for old in set(os.listdir(f'{HOME}/right')) - kept if os.path.isdir(f'{HOME}/right') else ():
        os.remove(f'{HOME}/right/{old}')
    about = {'commit': commit, 'committed': committed, 'program': programs['cpp'], 'began': began}
    old = tools().get('round', {})
    tools(worker=put(f'{top}/benchmark/worker.py', 'programs'), data=put(f'{HOME}/data.json', 'programs'), asked=began, round=old if old.get('program') == about['program'] else about)
    print(json.dumps({'added': added, **state(db)}))


def state(db):
    s = dict(db.execute('select state, count(*) from run group by state').fetchall())
    # What a run is expected to take: as long as the newest of its language, 2 minutes before any.
    pace = {(l, film): t for l, film, t in db.execute('select language, n < 0, avg(took) from (select * from result order by at desc limit 500) group by 1, 2')}
    left = sum(c * pace.get((l, film), 120) for l, film, c in db.execute("select language, n < 0, count(*) from run where state in ('waiting','running') group by 1, 2"))
    now = time.time()
    vms = db.execute('select count(*) from vm where left is null and heard > ?', (now - SILENT,)).fetchone()[0]
    gone = [r[0] for r in db.execute('select name from vm where left > ?', (now - 7200,))]
    repeated = db.execute(f'''select (select count(*) from unused join run using(flight, language, n, key) where how='stolen')
        + (select count(*) from result where n >= {BESIDE} and key in (select key from run))''').fetchone()[0]
    about = tools().get('round', {})
    began = about.get('began', now)
    hours = db.execute('select coalesce(sum(coalesce(left, heard) - max(coalesce(started, first), ?)), 0) from vm where coalesce(left, heard) > ?', (began, began)).fetchone()[0] / 3600
    how = dict(db.execute('select how, count(*) from handed where ended is not null and at > ? group by how', (about.get('began', now),)).fetchall())
    needs = [tools()['data'], *sorted(p for p, in db.execute("select distinct program from run where state='waiting'"))]
    rate = db.execute('select count(*) from result where n >= 0 and at > ?', (now - 180,)).fetchone()[0] / 3
    return {'commit': [about.get('commit'), about.get('committed')], 'ports': tools().get('ports', {}), 'rate': round(rate, 1), 'brake': brake(db), 'needs': needs, 'image': json.load(open(f'{HOME}/image.json')) if os.path.exists(f'{HOME}/image.json') else [], 'gone': gone, 'repeated': repeated, 'waiting': s.get('waiting', 0), 'running': s.get('running', 0), 'done': s.get('done', 0), 'failed': s.get('failed', 0), 'vms': vms, 'work_s': round(left),
            'left_s': round(left / vms) if vms else None, 'handed': how, 'dollars': round(hours * PRICE, 2), 'round': about}


def again(db, who, why, most=AGAIN):
    """The run did not count. It is taken again, unless that was done `most` times already. A language whose first run of a flight fails for good does not fly it."""
    db.execute("update run set state=iif(tries < ?, 'waiting', 'failed'), vm=null, tries=tries + 1, why=? where flight=? and language=? and n=?", (most, why, *who))
    db.execute("update run set state='failed', why=? where flight=? and language=? and state='waiting' and exists (select 1 from run as one where one.flight=run.flight and one.language=run.language and one.n=0 and one.state='failed')", (why, *who[:2]))
    if db.execute("select 1 from run where flight=? and language=? and n=? and n=0 and language='cpp' and state='failed'", who).fetchone():
        db.execute("update run set state='failed', why='there are no right pictures to compare with: ' || ? where flight=? and state='waiting' and n >= 0", (why, who[0]))


def alone(db, job):
    """A run in another language is worth nothing without the C++ run beside it."""
    if db.execute("select 1 from handed where job=? and language='cpp' and how != 'done'", (job,)).fetchone():
        for r in db.execute("select flight, language, n from result where job=? and language != 'cpp'", (job,)).fetchall():
            db.execute('delete from result where job=? and language=?', (job, r['language']))
            again(db, tuple(r), 'the C++ run beside it did not count')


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
    if len(last) == BRAKE and set(last) == {'failed'}:
        return f'The last {BRAKE} runs all failed: ' + db.execute("select why from run where why is not null order by heard desc limit 1").fetchone()['why']


def spread(lists):
    """How far runs of the same thing lie apart, as a share, from all of them together. None while too few things have two runs."""
    lists = [v for v in lists if len(v) > 1]
    return math.sqrt(sum((x - sum(v) / len(v)) ** 2 for v in lists for x in v) / sum(len(v) - 1 for v in lists)) if len(lists) >= 20 else None


def unsteady(db):
    """The flights that C++ does not draw twice the same."""
    return {f for f, in db.execute("select flight from unused join run using(flight, language, n, key) where how='wrong' and language='cpp'")}


def speeds(db, flights):
    """Of flights that C++ draws the same twice: {(flight, language): [pictures per second, its standard error as a share or None, key]} of the newest code that has them.
    C++: the mean of its runs. Another language: that, times how fast it was beside C++ on the same VM. Hosts differ and
    are shared with strangers, and this way they hit both alike. Only runs with right pictures are in the table."""
    all_, jobs, new = {}, {}, {}
    for f, l, key, fps, job in db.execute('''select flight, language, key, json_extract(numbers, '$.fps'), job from result as r where n >= 0
            and exists (select 1 from result where n=0 and flight=r.flight and language='cpp' and substr(key, 4, 12)=substr(r.key, 4, 12)) order by at desc'''):
        all_.setdefault((f, l), {}).setdefault(key, []).append((fps, job))
        if l == 'cpp' and job:
            jobs[job] = key, fps
    wrong = {tuple(r) for r in db.execute("select distinct flight, key from unused where how='wrong' and language='cpp'")}
    for f in flights:  # until new code has two runs of a flight, the older one counts
        key = next((k for k, runs in all_.get((f, 'cpp'), {}).items() if len(runs) > 1 or (f, k) in wrong), None)
        if key and (f, key) not in wrong:
            for l in LANGUAGES:
                if mine := next((k for k in all_.get((f, l), ()) if k[3:15] == key[3:15]), None):
                    new[f, l] = mine, all_[f, l][mine]
    out, logs = {}, {}
    for (f, l), (key, runs) in new.items():
        if l == 'cpp':
            logs[f, l] = [math.log(fps) for fps, _ in runs]
            out[f, l] = [sum(fps for fps, _ in runs) / len(runs), None, key]
    for (f, l), (key, runs) in new.items():
        ratios = [math.log(fps / jobs[job][1]) for fps, job in runs if job in jobs and jobs[job][0][3:15] == key[3:15]]
        if l != 'cpp' and ratios and (f, 'cpp') in out:
            logs[f, l] = ratios
            out[f, l] = [out[f, 'cpp'][0] * math.exp(sum(ratios) / len(ratios)), None, key]
    for l in LANGUAGES:
        one = spread([v for (_, m), v in logs.items() if m == l])
        for (f, m), v in logs.items():
            if m == l and one is not None:
                out[f, l][1] = one / math.sqrt(len(v))
    return out


def page():
    """What the page shows."""
    db = database()
    flights = [r[0] for r in db.execute('select flight from run group by flight order by min(rowid)')]
    now, old = speeds(db, flights), {}
    for f, key, fps in db.execute("select flight, key, json_extract(numbers, '$.fps') from result where n >= 0 and language='cpp' order by at"):
        old.setdefault((f, key[-12:]), (key, []))  # the first C++ that flew this same track is the one to compare with
        if old[f, key[-12:]][0] == key:
            old[f, key[-12:]][1].append(fps)
    flown = [{f for f, m in now if m == l} for l in LANGUAGES]
    shared = set.intersection(*filter(None, flown)) if now else set()
    totals = {}
    for l in LANGUAGES:
        v = [now[f, l] for f in shared if (f, l) in now]
        if v:
            sure = all(e is not None for _, e, _ in v)
            totals[l] = [round(sum(x for x, *_ in v) / len(v), 3), round(200 * math.sqrt(sum((x * e) ** 2 for x, e, _ in v)) / sum(x for x, *_ in v), 2) if sure else None]
    runs = {(f, l): [d or 0, n] for f, l, d, n in db.execute("select flight, language, sum(state='done'), count(*) from run where n >= 0 group by 1, 2")}
    out, reasons = [], {}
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
        out.append({'id': f, 'fps': fps, 'why': {l: why for l, why in reasons.get(f, {}).items() if l not in fps}, 'runs': {l: runs[f, l] for l in LANGUAGES if (f, l) in runs}, 'first': first and round(sum(first) / len(first), 3) or None, 'video': films,
                    'unsure': {l: round(200 * now[f, l][1], 2) for l in fps if now[f, l][1] is not None}})
    done, all_ = db.execute("select sum(state='done'), count(*) from run where n >= 0").fetchone()
    running = db.execute("select count(*) from run where state='running'").fetchone()[0]
    vms = db.execute('select count(*) from vm where left is null and heard > ?', (time.time() - SILENT,)).fetchone()[0]
    drawing = [f'{f} in {l}' for f, l in db.execute("select flight, language from run where state='running' order by n < 0 limit 3")]
    rate = db.execute('select count(*) from result where n >= 0 and at > ?', (time.time() - 600,)).fetchone()[0] / 10
    more, alarm = state(db), tools().get('alarm', '')
    twice = sorted(unsteady(db))
    db.close()
    known = len(os.listdir(f'{HOME}/flights'))
    return {'alarm': alarm, 'languages': list(LANGUAGES), 'flights': out, 'totals': totals, 'shared': len(shared), 'done': done or 0, 'runs': all_, 'rate': rate, 'running': running, 'vms': vms, 'repeated': more['repeated'], 'left_s': more['left_s'], 'round': more['round'], 'unsteady': twice, 'drawing': drawing, 'known': known, 'timed': PICTURES}


class Queue(http.server.BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    lock = threading.Lock()
    db = None
    last = since = 0  # when a VM was last heard, and since when there was no pause of all of them: that is a fault of the queue or its link, and no VM is lost by it

    def log_message(self, *a):
        pass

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
            folder, name = 'programs', tools()['worker']
        file = f'{HOME}/{folder}/{name}'
        if folder == 'data':  # a map, by its sha256
            with open(f'{HOME}/data.json') as f:
                file = next((f'{HOME}/data/{path}' for path, _, sha in json.load(f) if sha == name), '')
        if folder in ('programs', 'tracks', 'right', 'data') and name.isalnum() and os.path.exists(file):
            with open(file, 'rb') as f:
                self.send_response(200)
                self.send_header('Content-Length', str(os.fstat(f.fileno()).st_size))
                self.end_headers()
                return shutil.copyfileobj(f, self.wfile, 1 << 20)
        if path == '/page/data.json':
            return self.answer(page())
        folder, _, name = path.strip('/').partition('/')
        file = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'page', name or 'index.html')
        if folder == 'page' and os.path.dirname(name) == '' and not name.startswith('.') and os.path.isfile(file):
            return self.answer(open(file, 'rb').read(), kind=KINDS.get(os.path.splitext(file)[1], 'application/octet-stream'))
        name = os.path.basename(path)
        if path == f'/page/videos/{name}' and name.endswith('.mp4') and os.path.exists(f'{HOME}/videos/{name}'):
            return self.film(open(f'{HOME}/videos/{name}', 'rb').read())
        self.answer({'error': 'nothing here'}, 404)

    def do_POST(self):
        body = self.rfile.read(int(self.headers.get('Content-Length', 0)))
        head, _, video = body.partition(b'\n')
        say = json.loads(head)
        now = time.time()
        with Queue.lock:
            db = Queue.db = Queue.db or sqlite3.connect(f'{HOME}/queue.db', timeout=30, isolation_level=None, check_same_thread=False)
            db.row_factory = sqlite3.Row
            db.execute('begin immediate')
            try:
                reply = self.hear(db, say, video, len(body), now)
                db.execute('commit')
            except BaseException:
                db.execute('rollback')
                raise
        self.answer(reply)

    def hear(self, db, say, video, size, now):
        vm = say['vm']
        if now - Queue.last > 10:
            Queue.since = now
        Queue.last = now
        if 'host' in say:
            say['host'] = ':'.join(say['host'].split(':')[:4])  # the same for all VMs of one machine, see benchmark/run
        new = not db.execute('select 1 from vm where name=?', (vm,)).fetchone()
        db.execute('insert into vm(name, first, heard, started, cpu, host, cores) values(?,?,?,?,?,?,?) on conflict(name) do update set heard=?, left=null',
                   (vm, now, now, say.get('started'), say.get('cpu'), say.get('host'), say.get('cores'), now))
        if self.path != '/result' and db.execute('select 1 from vm where name=? and back=2', (vm,)).fetchone():  # see back()
            db.execute('update vm set left=? where name=?', (now, vm))
            return {'go': False}
        if self.path == '/still':  # a run that was given up while its VM could not be heard goes on, unless another VM has it by now
            going = [self.mine(db, run, vm) for run in say['runs']]
            for run in filter(None, going):
                db.execute("update run set state='running', vm=?, heard=? where flight=? and language=? and n=?", (vm, now, run['flight'], run['language'], run['n']))
            return {'go': any(going)}
        if self.path == '/result':
            self.take(db, say['run'], say['job'], say['numbers'], say['took'], vm, video, size, now)
            return {}
        if say.get('leaving'):
            db.execute('update vm set left=? where name=?', (now, vm))
            return {'go': False}
        for r in db.execute('select job, flight, language, n, vm from handed join vm on name=vm where ended is null and vm.heard < ? and ? > ?', (now - SILENT, now - SILENT, Queue.since)).fetchall():
            db.execute("update handed set ended=?, how='lost' where job=? and flight=? and language=? and n=?", (now, *tuple(r)[:4]))
            if db.execute("select 1 from run where flight=? and language=? and n=? and vm=? and state='running'", tuple(r)[1:]).fetchone():
                again(db, tuple(r)[1:4], 'its VM went silent', 2 * AGAIN)  # mostly the VM's fault, but a run may also end its VM
            alone(db, r['job'])
        if Queue.since < now - 180:  # who says nothing for so long while others do is switched off or broken: `run` deletes it
            db.execute('update vm set left=? where left is null and heard < ?', (now, now - 180))
        if say.get('code') != (code := tools()['worker']):  # it fetches the worker.py of now and starts again with it
            return {'renew': code}
        if new and self.poor(db, say, now):
            db.execute('update vm set left=?, back=1 where name=?', (now, vm))
            return {'go': False}
        if self.robbed(db, vm, now):
            db.execute('update vm set left=?, back=1 where name=?', (now, vm))
            return {'go': False}
        runs = [] if brake(db) else self.pick(db, say.get('players', {}), vm)
        if runs:
            job, right = f'{vm}-{now:.0f}', self.right(db, runs[0], say.get('cpu'))
            if not right or right['other']:
                runs.sort(key=lambda r: r['language'] != 'cpp')  # C++ makes the right pictures for the others
            for r in runs:
                db.execute('insert into handed values(?,?,?,?,?,?,null,null)', (job, now, r['flight'], r['language'], r['n'], vm))
                db.execute("update run set state='running', vm=?, heard=? where flight=? and language=? and n=?", (vm, now, r['flight'], r['language'], r['n']))
            return {'job': job, 'data': tools()['data'], 'right': right, 'pictures': PICTURES if runs[0]['n'] >= 0 else self.piece(runs[0]), 'runs': [
                {**{k: r[k] for k in ('flight', 'language', 'n', 'key', 'program', 'track')}, 'towns': r['towns'].split(',')} for r in runs]}
        # Nothing to do now. A few VMs stay in case a run is lost, the others go, unless runs wait for their flight's first one.
        running = db.execute("select count(*) from run where state='running'").fetchone()[0]
        if db.execute("select 1 from run where state='waiting' limit 1").fetchone():
            return {'wait': 2}
        idle = db.execute("select count(*) from vm where left is null and heard > ? and name not in (select vm from run where state='running')", (now - SILENT,)).fetchone()[0]
        if idle > (running + 9) // 10:
            db.execute('update vm set left=? where name=?', (now, vm))
            return {'go': False}
        return {'wait': 2}

    def poor(self, db, say, now):
        """Whether this new VM has a bad place. In the round of 97 VMs 24 stood on two hosts, and none of those was ready after 20 minutes."""
        here = 'left is null and heard > ? and name != ?'
        crowd = db.execute(f"select count(*) from vm where host=? and host != '' and {here}", (say['host'], now - SILENT, say['vm'])).fetchone()[0]
        came = dict(db.execute('select back, count(*) from vm where first > ? group by 1', (tools().get('asked', 0),)).fetchall())
        most = CHANGE if say['cores'] < CORES or crowd >= CROWD else ALONE if crowd else 0
        return came.get(1, 0) < most * max(25, came.get(0, 0))

    def robbed(self, db, vm, now):
        """Whether the host took too much from this VM's last two runs. Those do not count, so another VM does better. At most one in twenty leaves within 5 minutes."""
        last = [how for how, in db.execute("select how from (select at, 0 as how from result where vm=? and n >= 0 union all select at, 1 from unused where vm=? and how='stolen') order by at desc limit 2", (vm, vm))]
        gone = db.execute('select count(*) from vm where back=1 and left > ? and left > first + 60', (now - 300,)).fetchone()[0]
        return last == [1, 1] and gone * 20 < db.execute('select count(*) from vm where left is null and heard > ?', (now - SILENT,)).fetchone()[0]

    def mine(self, db, run, vm):
        """The run as the queue knows it, if this VM may still bring its result."""
        return db.execute("select * from run where flight=? and language=? and n=? and key=? and (state='running' and vm=? or state in ('waiting', 'failed') and n != 0)",
                          (run['flight'], run['language'], run['n'], run['key'], vm)).fetchone()

    def right(self, db, run, cpu):
        """The flight's right pictures: those of the first good run of C++ on the same model of processor, or on another one while this model has
        none (`other`: a run of C++ then shows whether this model draws the same). Their marks, and the name under which they are kept."""
        mine = re.search(r' family \d+ model \d+ ', cpu or '')
        have = [json.loads(n) for n, in db.execute("select numbers from result where flight=? and language='cpp' and n >= 0 and substr(key, 4, 12)=? and json_extract(numbers, '$.kept') is not null order by at", (run['flight'], run['key'][3:15]))]
        own = [n for n in have if mine and mine[0] in n.get('cpu', '')]
        return {**{k: (own or have)[0][k] for k in ('marks', 'kept')}, 'other': not own} if have else None

    def take(self, db, run, job, numbers, took, vm, video, size, now):
        who, how = (run['flight'], run['language'], run['n']), 'done'
        mine = run['n'] >= BESIDE or self.mine(db, run, vm)
        first = run['language'] == 'cpp' and run['n'] >= 0 and video  # it had nothing to compare with
        right = first and self.right(db, run, numbers.get('cpu'))
        right = right and not right['other'] and right
        if not mine:
            how = 'late'
        elif 'error' in numbers:
            how = 'failed'
            print(f"{run['language']} {run['flight']} failed on {vm}: {numbers['error']}", flush=True)
            if run['n'] < BESIDE:
                again(db, who, numbers['error'])
        elif first and right and right['marks'] != numbers['marks']:  # another VM made the right pictures meanwhile, and only a VM can compare
            how = 'twin'
            if run['n'] < BESIDE:
                db.execute("update run set state='waiting', vm=null where flight=? and language=? and n=?", who)
        elif run['n'] >= 0 and not first and (off := self.off(numbers)):
            how = 'wrong'
            print(f"{run['language']} {run['flight']} on {vm}: {off}", flush=True)
            if run['n'] < BESIDE:
                again(db, who, off, AGAIN if run['language'] == 'cpp' else 0)  # the same program draws the same again
            if run['language'] == 'cpp':
                db.execute("update run set state='failed', why='C++ does not draw this flight twice the same: ' || ? where flight=? and n >= 0 and (state='waiting' or state='failed')", (off, run['flight']))
        elif 0 <= run['n'] < BESIDE and numbers['noise'] > STOLEN and mine['tries'] < AGAIN:
            how = 'stolen'
            again(db, who, 'its host was too busy')
        else:
            db.execute("update run set state='done', vm=?, why=null where flight=? and language=? and n=?", (vm, *who))
            if first and not right:
                numbers['kept'] = hashlib.sha256(video).hexdigest()
                os.makedirs(f'{HOME}/right', exist_ok=True)
                with open(f"{HOME}/right/{numbers['kept']}", 'wb') as f:
                    f.write(video)
            db.execute('insert into result values(?,?,?,?,?,?,?,?,?,?)', (now, *who, run['key'], vm, took, size, json.dumps(numbers), job))
            if run['n'] < 0:
                self.join(db, run, video)
        db.execute('update handed set ended=?, how=? where job=? and flight=? and language=? and n=?', (now, how, job, *who))
        if how != 'done':
            db.execute('insert into unused values(?,?,?,?,?,?,?,?)', (now, *who, run['key'], vm, how, json.dumps(numbers)))
        alone(db, job)

    def off(self, numbers):
        """Why the pictures are not right, or ''. The worker compared them with the right ones, see right()."""
        if 'off' not in numbers:
            return 'its pictures were not compared'
        bad = sum(any(a > b for a, b in zip(one, RIGHT)) for one in numbers['off'])
        share, colour, touch, square = (max(v) for v in zip(*numbers['off']))
        return f"{bad} of {len(numbers['off'])} pictures are wrong. The worst have {share:.2%} of the pixels different, a colour off by {colour} of 255, {touch} in one group, {square:.0%} of a square" if bad else ''

    def piece(self, run):
        end = os.path.getsize(f"{HOME}/tracks/{run['track']}") // CAMERA - 8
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

    def pick(self, db, players, vm):
        """A job for this VM: one flight in each language that it holds. players: {program: towns that are ready}.
        Getting towns ready takes minutes, and only runs with the same towns ready give the same pictures. So a VM stays with the flights of its towns until none waits.
        Then it goes where most work waits for each VM. Of those flights the first C++ runs come first and alone: they make the right pictures, and without those no other can be flown.
        Then the second runs, which show whether a flight repeats. Then flights that this VM has not flown. Films come last. Among equals it is random."""
        speaks = dict(db.execute('select program, language from run group by program').fetchall())
        waiting = [dict(r) for r in db.execute("select flight, language, program, towns, n < 0 as film, n = 0 and language = 'cpp' as first, min(n) > 1 as later, count(*) as c from run where state='waiting' group by 1, 2, 3, 4, 5, 6")]
        tried = {tuple(r) for r in db.execute("select flight, language from run where n=0 and state='done'")}  # the first run shows whether a language draws the flight right, the others wait for it
        waiting = [r for r in waiting if r['language'] == 'cpp' or (r['flight'], r['language']) in tried or not r['film'] and db.execute("select 1 from run where flight=? and language=? and n=0 and state='waiting'", (r['flight'], r['language'])).fetchone()]
        right = {f for f, in db.execute("select flight from result join run using(flight, language, n, key) where language='cpp' and n=0")}
        waiting = [r for r in waiting if r['film'] or r['first'] or r['flight'] in right]
        towns = dict(db.execute('select flight, towns from run group by flight').fetchall())
        mine = next((','.join(t) for p, t in players.items() if p in speaks), None)
        took = dict(db.execute('select flight, avg(took) from result where n >= 0 group by flight').fetchall())
        there = {}
        for f, in db.execute('select flight from (select vm, flight, max(at) from handed join vm on name=vm where left is null and heard > ? and vm != ? group by vm)', (time.time() - SILENT, vm)):
            there[towns.get(f)] = there.get(towns.get(f), 0) + 1
        for film in (0, 1):
            work = {}
            for r in waiting:
                if r['film'] == film:
                    work[r['towns']] = work.get(r['towns'], 0) + r['c'] * (PIECE if film else took.get(r['flight'], 60))
            work = {t: w / (there.get(t, 0) + 1) for t, w in work.items() if t == mine or t not in there or w / (there[t] + 1) > START}
            group = mine if mine in work else max(work, key=work.get, default=None)
            if group:
                break
        waiting = [r for r in waiting if r['towns'] == group and r['film'] == film]
        holds = {speaks[p] for p in players if p in speaks} if group == mine else set()
        if not any(r['language'] in holds for r in waiting):
            others = {}
            for r in waiting:
                if r['language'] != 'cpp':
                    others[r['language']] = others.get(r['language'], 0) + r['c']
            holds = {'cpp', *sorted(others, key=lambda l: random.random() ** (1 / others[l]))[-OTHERS:]}
        flown = {f for f, in db.execute('select flight from handed where vm=? and n >= 0', (vm,))}  # also what its busy host spoilt: another VM may do better
        waiting = [r for r in waiting if r['language'] in holds]
        if not waiting:
            return []
        best = min((not r['first'], r['later'], r['flight'] in flown) for r in waiting)
        equal = [r for r in waiting if (not r['first'], r['later'], r['flight'] in flown) == best]
        one = random.choices(equal, [r['c'] for r in equal])[0]
        find = "select * from run where state='waiting' and flight=? and language=? and (n < 0)=? order by n limit 1"
        if film or one['first']:
            return [dict(db.execute(find, (one['flight'], one['language'], film)).fetchone())]
        runs = [dict(r) for l in sorted(holds) if (r := db.execute(find, (one['flight'], l, 0)).fetchone())]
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
        db = database()
        db.execute('update vm set heard=? where name in (select vm from handed where ended is null)', (time.time(),))  # nobody could be heard while this was off
        db.close()
        http.server.ThreadingHTTPServer.request_queue_size = 1024
        http.server.ThreadingHTTPServer.daemon_threads = True
        threading.Thread(target=http.server.ThreadingHTTPServer(('127.0.0.1', PORT), Queue).serve_forever, daemon=True).start()
        born = os.stat(__file__).st_mtime
        while os.stat(__file__).st_mtime == born:
            time.sleep(1)
        # A new version of this file has come. The service starts again with it.
    elif do == 'want':
        want(rest[0], rest[1], rest[2], int(rest[3]), *rest[4:])
    elif do == 'make':
        print(json.dumps(make(*rest)))
    elif do == 'made':
        database().execute('insert or replace into program values(?,?)', (rest[0] + rest[1], rest[2]))
        print('{}')
    elif do == 'lacks':
        print('\n'.join(lacks(rest[0])))
    elif do == 'state':
        print(json.dumps(state(database())))
    elif do == 'back':
        back(rest)
        print('{}')
    elif do == 'alarm':
        print(json.dumps(tools(alarm=rest[0])))
    elif do == 'port':
        print(json.dumps(tools(ports={**tools().get('ports', {}), rest[0]: rest[1]})))
    elif do == 'report':
        report(float(rest[0]))
    else:
        raise SystemExit(__doc__)
