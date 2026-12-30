#!/usr/bin/env python3
"""The benchmark's queue. Runs on one VM, listens on 127.0.0.1 only; VMs reach it through Boat's private HTTPS link.

line.py serve                       the service
line.py want SOURCE LANGUAGES FLIGHTS RUNS   build what changed in SOURCE and queue what is missing ("all" for every one)
line.py state                       one line of JSON: runs waiting, running and done, VMs, seconds of work left
line.py report SECONDS              how well the last SECONDS went

A run is one flight in one language on one VM. Its key names the C++ program, the language's own program and the
flight. A run with an up-to-date key is never queued again, whatever else changes. All state is in one SQLite file.
"""
import hashlib, http.server, json, os, random, sqlite3, subprocess, sys, threading, time, urllib.parse
from concurrent.futures import ThreadPoolExecutor

HOME = os.environ.get('CPUW_BENCH', os.path.expanduser('~/bench'))
PORT = 8970
LANGUAGES = {  # what each program is made of; every one starts again when C++ changes
    'cpp': ['contracts', 'engine', 'ports/cpp'],
    'ftlc': ['contracts', 'engine', 'ports/cpp', 'ports/ftlc'],
    'odin': ['contracts', 'ports/odin'],
    'rattle': ['contracts', 'ports/rattle'],
    'blood': ['contracts', 'ports/blood'],
}
SILENT = 20  # seconds without a word until a run counts as lost
TRIES = 3    # a run that fails this often stays failed until its code changes


def database():
    db = sqlite3.connect(f'{HOME}/queue.db', timeout=30, isolation_level=None)
    db.row_factory = sqlite3.Row
    db.executescript('''
        pragma journal_mode=wal; pragma synchronous=normal;
        create table if not exists program(source text primary key, sha text);
        create table if not exists run(flight text, language text, n int, key text, program text, track text, pictures int,
            state text default 'waiting', vm text, heard real, tries int default 0, primary key(flight, language, n));
        create index if not exists run_state on run(state);
        create table if not exists result(at real, flight text, language text, n int, key text, vm text, took real, sent int, numbers text);
        create index if not exists result_key on result(flight, language, key);
        create table if not exists vm(name text primary key, first real, heard real, left real, started real, cpu text);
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


def source_of(top, folders):
    h = hashlib.sha256()
    for folder in folders:
        for at, inside, files in os.walk(f'{top}/{folder}'):
            inside.sort()
            for f in sorted(files):
                if not f.endswith('.md'):
                    path = os.path.join(at, f)
                    h.update(os.path.relpath(path, top).encode() + b'\0' + open(path, 'rb').read() + b'\0')
    return h.hexdigest()


def build(top, language):
    """The sha256 of the language's program. Unchanged source is not built again."""
    db, source = database(), source_of(top, LANGUAGES[language])
    known = db.execute('select sha from program where source=?', (language + source,)).fetchone()
    if known:
        return known['sha']
    out = f'{HOME}/build/{language}'
    subprocess.run(['rm', '-rf', out], check=True)
    made = subprocess.run([f'{top}/ports/{language}/build.sh', out], capture_output=True, text=True, timeout=600)
    if made.returncode:
        raise SystemExit(f'{language} does not build:\n{made.stdout[-3000:]}{made.stderr[-3000:]}')
    pack = f'{out}.tar.gz'
    subprocess.run(['tar', 'cf', pack, '-I', 'gzip -n', '--sort=name', '--mtime=@0', '--owner=0', '--group=0', '-C', out, '.'], check=True)
    sha = put(pack, 'programs')
    db.execute('insert or replace into program values(?,?)', (language + source, sha))
    return sha


def want(top, languages, flights, runs):
    sys.path.insert(0, f'{top}/benchmark')
    import flights as maker
    have = [l for l in LANGUAGES if os.path.exists(f'{top}/ports/{l}/build.sh')]
    chosen = have if languages == 'all' else languages.split(',')
    if missing := [l for l in chosen if l not in have]:
        raise SystemExit(f'No program yet for {", ".join(missing)}')
    subprocess.run(['/opt/cpuw/llvm/bin/clang++', '-std=c++20', '-O3', '-march=x86-64-v3', '-static-libstdc++', f'-I{top}/contracts',
                    f'{top}/benchmark/player.cpp', '-o', f'{HOME}/player'], check=True)
    player = put(f'{HOME}/player', 'programs')
    subprocess.run(['make', '-s', '-j', '-C', f'{top}/platform/play', 'build/flight'], check=True)
    worker = put(f'{top}/benchmark/worker.py', 'programs')
    with ThreadPoolExecutor() as pool:
        programs = dict(zip(have, pool.map(lambda l: build(top, l), have)))
    tracks = {}
    os.makedirs(f'{HOME}/tracks', exist_ok=True)
    hidden = [f'{HOME}/hidden/{f}' for f in sorted(os.listdir(f'{HOME}/hidden'))]
    for name, data in maker.tracks(f'{top}/platform/play/build/flight', None if flights == 'all' else flights.split(','), hidden):
        open(f'{HOME}/track', 'wb').write(data)
        tracks[name] = put(f'{HOME}/track', 'tracks'), len(data) // maker.RECORD
    db = database()
    db.execute('begin immediate')
    added = 0
    for name, (track, pictures) in tracks.items():
        for language in chosen:
            key = ''.join(s[:12] for s in (programs['cpp'], programs[language], player, track))
            for n in range(runs):
                old = db.execute('select key from run where flight=? and language=? and n=?', (name, language, n)).fetchone()
                if not old or old['key'] != key:
                    db.execute('insert or replace into run(flight, language, n, key, program, track, pictures) values(?,?,?,?,?,?,?)',
                               (name, language, n, key, programs[language], track, pictures))
                    added += 1
    if flights == 'all':  # a flight that is gone from the list is gone from the benchmark
        db.execute(f'delete from run where flight not in ({",".join("?" * len(tracks))})', list(tracks))
    db.execute('commit')
    json.dump({'player': player, 'worker': worker}, open(f'{HOME}/tools.new', 'w'))
    os.rename(f'{HOME}/tools.new', f'{HOME}/tools.json')
    print(json.dumps({'added': added, **state(db)}))


def state(db):
    s = dict(db.execute("select state, count(*) from run group by state").fetchall())
    # What a run is expected to take: the newest results of its language, by picture. 2 CPU-seconds on 16 cores before any.
    pace = {l: t for l, t in db.execute('select language, avg(took / json_extract(numbers, "$.pictures")) from (select * from result order by at desc limit 500) group by language')}
    left = sum(p * pace.get(l, 0.125) for l, p in db.execute("select language, sum(pictures) from run where state in ('waiting','running') group by language"))
    vms = db.execute('select count(*) from vm where left is null and heard > ?', (time.time() - SILENT,)).fetchone()[0]
    return {'waiting': s.get('waiting', 0), 'running': s.get('running', 0), 'done': s.get('done', 0), 'failed': s.get('failed', 0), 'vms': vms, 'work_s': round(left)}


def page():
    """What page.html shows. A language's speed on a flight is the mean of all runs of its newest code there."""
    db = database()
    flights = [r[0] for r in db.execute('select flight from run group by flight order by min(rowid)')]
    now, old, series, before = {}, {}, {l: [] for l in LANGUAGES}, None

    def point(at):  # the mean over all flights, once nearly every flight has been flown
        for l in LANGUAGES:
            means = [sum(v) / len(v) for (f, m), (_, v) in now.items() if m == l]
            if means and len(means) >= 0.9 * len(flights):
                series[l].append([round(at), round(sum(means) / len(means), 2)])
    for at, f, l, key, fps in db.execute('select at, flight, language, key, json_extract(numbers, "$.fps") from result order by at'):
        if before and at - before > 600:
            point(before)
        before = at
        if f in flights:
            if now.get((f, l), ('',))[0] != key:
                now[f, l] = key, []
            now[f, l][1].append(fps)
            if l == 'cpp':  # the first C++ that flew this same track is the one to compare with
                old.setdefault((f, key[-12:]), (key, []))
                if old[f, key[-12:]][0] == key:
                    old[f, key[-12:]][1].append(fps)
    if before:
        point(before)
    out = []
    for f in flights:
        fps = {l: round(sum(v) / len(v), 2) for l in LANGUAGES for _, v in [now.get((f, l), (0, []))] if v}
        track = now[f, 'cpp'][0][-12:] if (f, 'cpp') in now else ''
        first = old.get((f, track), (0, []))[1]
        films = {l: f'{f}-{l}.mp4?{now[f, l][0]}' for l in fps}
        if first:
            films['first'] = f'{f}-first-{track}.mp4'
        out.append({'id': f, 'fps': fps, 'first': first and round(sum(first) / len(first), 2) or None, 'video': None if f.startswith('hidden') else films})
    left = db.execute("select count(*) from run where state in ('waiting','running')").fetchone()[0]
    db.close()
    return {'languages': list(LANGUAGES), 'flights': out, 'series': series, 'left': left}


class Queue(http.server.BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    lock = threading.Lock()
    db = None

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

    def do_GET(self):
        path = urllib.parse.urlparse(self.path).path
        folder, _, name = path.strip('/').partition('/')
        if path == '/worker':
            folder, name = 'programs', json.load(open(f'{HOME}/tools.json'))['worker']
        if folder in ('programs', 'tracks') and name.isalnum() and os.path.exists(f'{HOME}/{folder}/{name}'):
            return self.answer(open(f'{HOME}/{folder}/{name}', 'rb').read(), kind='application/octet-stream')
        if path == '/page/':
            return self.answer(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'page.html'), 'rb').read(), kind='text/html; charset=utf-8')
        if path == '/page/data.json':
            return self.answer(page())
        name = os.path.basename(path)
        if path == f'/page/videos/{name}' and name.endswith('.mp4') and os.path.exists(f'{HOME}/videos/{name}'):
            return self.answer(open(f'{HOME}/videos/{name}', 'rb').read(), kind='video/mp4')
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
        db.execute('insert into vm(name, first, heard, started, cpu) values(?,?,?,?,?) on conflict(name) do update set heard=?, left=null',
                   (vm, now, now, say.get('started'), say.get('cpu'), now))
        run = say.get('run')
        if run:
            who = (run['flight'], run['language'], run['n'], run['key'], vm)
            # A run that was given up while its VM could not be heard is still welcome, unless another VM has it by now.
            mine = db.execute("select * from run where flight=? and language=? and n=? and key=? and (state='running' and vm=? or state='waiting')", who).fetchone()
            if self.path == '/still':
                if mine:
                    db.execute("update run set state='running', vm=?, heard=? where flight=? and language=? and n=?", (vm, now, *who[:3]))
                return {'go': bool(mine)}
            if mine and 'error' in say['numbers']:
                tries = mine['tries'] + 1
                db.execute("update run set state=?, vm=null, tries=? where flight=? and language=? and n=?", ('failed' if tries >= TRIES else 'waiting', tries, *who[:3]))
                print(f"{run['language']} {run['flight']} failed on {vm}: {say['numbers']['error']}", flush=True)
            elif mine:
                db.execute("update run set state='done' where flight=? and language=? and n=?", who[:3])
                db.execute('insert into result values(?,?,?,?,?,?,?,?,?)', (now, *who[:4], vm, say['took'], size, json.dumps(say['numbers'])))
                if video:
                    os.makedirs(f'{HOME}/videos', exist_ok=True)
                    path = f"{HOME}/videos/{run['flight']}-{run['language']}.mp4"
                    open(path + '.new', 'wb').write(video)
                    os.rename(path + '.new', path)
                    first = f"{HOME}/videos/{run['flight']}-first-{run['key'][-12:]}.mp4"
                    if run['language'] == 'cpp' and not os.path.exists(first):
                        os.link(path, first)
        if say.get('leaving'):
            db.execute('update vm set left=? where name=?', (now, vm))
            return {}
        db.execute("update run set state='waiting', vm=null where state='running' and heard < ?", (now - SILENT,))
        # The few long flights go first, so none is left alone at the end. Otherwise any run, so languages mix on every VM.
        row = db.execute("select * from run where state='waiting' order by pictures > 2000 desc, random() limit 1").fetchone()
        if row:
            who = (row['flight'], row['language'], row['n'])
            db.execute("update run set state='running', vm=?, heard=? where flight=? and language=? and n=?", (vm, now, *who))
            return {'run': {k: row[k] for k in ('flight', 'language', 'n', 'key', 'program', 'track')}, 'video': row['n'] == 0 and not row['flight'].startswith('hidden'), 'player': json.load(open(f'{HOME}/tools.json'))['player']}
        # Nothing waits. A few VMs stay in case a run is lost, the others go.
        running = db.execute("select count(*) from run where state='running'").fetchone()[0]
        idle = db.execute("select count(*) from vm where left is null and heard > ? and name not in (select vm from run where state='running')", (now - SILENT,)).fetchone()[0]
        if idle > (running + 9) // 10:
            db.execute('update vm set left=? where name=?', (now, vm))
            return {'go': False}
        return {'wait': 2}


def report(seconds):
    db, since = database(), time.time() - seconds
    done = db.execute('select * from result where at > ? order by at', (since,)).fetchall()
    vms = db.execute('select * from vm where first > ?', (since,)).fetchall()
    if not done:
        raise SystemExit('Nothing was done.')
    work = sum(json.loads(r['numbers'])['seconds'] for r in done)
    alive = sum((v['left'] or v['heard']) - v['first'] for v in vms)
    whole = sum((v['left'] or v['heard']) - (v['started'] or v['first']) for v in vms)
    ends = [r['at'] for r in done]
    minutes = (max(ends) - min(v['first'] for v in vms)) / 60
    print(json.dumps({
        'runs': len(done), 'vms': len(vms), 'minutes': round(minutes, 2), 'runs_per_minute': round(len(done) / minutes, 1),
        'drawing_share_from_first_word': round(work / alive, 3), 'drawing_share_from_start_of_vm': round(work / whole, 3),
        'seconds_per_run': round(sum(r['took'] for r in done) / len(done), 2), 'of_these_drawing': round(work / len(done), 2),
        'bytes_sent_per_run': round(sum(r['sent'] for r in done) / len(done)), 'bytes_without_video': min(r['sent'] for r in done),
        'cpus': dict(db.execute('select cpu, count(*) from vm where first > ? group by cpu', (since,)).fetchall())}))


if __name__ == '__main__':
    os.makedirs(f'{HOME}/hidden', exist_ok=True)
    do, *rest = sys.argv[1:] or ['']
    if do == 'serve':
        random.seed()
        db = database()
        db.execute("update run set heard=? where state='running'", (time.time(),))  # nobody could be heard while this was off
        db.close()
        http.server.ThreadingHTTPServer.request_queue_size = 1024
        http.server.ThreadingHTTPServer.daemon_threads = True
        threading.Thread(target=http.server.ThreadingHTTPServer(('127.0.0.1', PORT), Queue).serve_forever, daemon=True).start()
        born = os.stat(__file__).st_mtime
        while os.stat(__file__).st_mtime == born:
            time.sleep(1)
        # A new version of this file has come. The service starts again with it.
    elif do == 'want':
        want(rest[0], rest[1], rest[2], int(rest[3]))
    elif do == 'state':
        print(json.dumps(state(database())))
    elif do == 'report':
        report(float(rest[0]))
    else:
        raise SystemExit(__doc__)
