#!/usr/bin/env python3
"""Runs on the VM that holds the dashboard's link. Every minute it sends the running VMs, the last deployments and the renderer in use to the watch VM and gets the finished page back,
over ssh. /compiler-race/ is the benchmark's own page, passed on from its queue through Boat's private link.
Keeps everything in memory, itself included: this VM's disk is full. Listens on localhost, behind nginx."""
import collections, http.cookiejar, json, os, shutil, subprocess, threading, time, urllib.error, urllib.request
from concurrent.futures import ThreadPoolExecutor
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

WATCH, BUILDER = os.environ['WATCH_VM'], os.environ['BUILDER_VM']
BENCH, _, BENCH_KEY = os.environ['BENCH_URL'].partition('?')
bench = urllib.request.build_opener(urllib.request.HTTPCookieProcessor(http.cookiejar.CookieJar()))
latest = {}

def boat(*command, **more):
    return subprocess.run(['boat', '--no-update', *command], capture_output=True, text=True, timeout=50, check=True, **more).stdout

def owner(vm):
    label = vm['labels']
    if label.get('project') == 'cpu-worlds': return label.get('area', 'cpu-worlds').capitalize()
    return 'Game' if label.get('project') == 'perihelion' or vm['name'].startswith('perihelion') else 'No label'

def machines():
    count = collections.defaultdict(lambda: [0, 0.0])
    for vm in json.loads(boat('list', '--json'))['sandboxes']:
        row = count[owner(vm)]; row[0] += 1; row[1] += vm['billingMultiplier'] * 3600 / 100_000  # Boat's meter: 100,000 units are one dollar
    return {'at': time.time(), 'rows': [{'who': who, 'count': n, 'dollars': round(d, 3)} for who, (n, d) in count.items()]}

def deployments():
    rows = [json.loads(l) for l in boat('ssh', BUILDER, 'tail -n 100 cpuw/deployments.jsonl').splitlines() if l.startswith('{"commit"')]
    return {'at': time.time(), 'rows': [{k: r.get(k) for k in ('landed', 'start', 'live', 'result', 'reason', 'page')} for r in rows]}

def renderer():  # the watch VM knows which VM to ask, and what
    vm, _, program = boat('ssh', WATCH, "sed -n 's/^RENDERER_VM=//p' watch-private/env; cat cpu-worlds/platform/watch/renderer.py").partition('\n')
    return {**json.loads(boat('ssh', vm, 'nice -n 19 python3 -', input=program)), 'at': time.time()}

# CPU-seconds per picture: what the worker programs of the drawing group in use have used on all their VMs between two reads during the hourly
# flights, divided by the whole pictures the gateway finished for all players in the same time. A read is one short command per VM, 0.02 s of CPU.
READ = "for p in $(pgrep -x worker); do echo $p $(readlink /proc/$p/exe) $(awk '{print $22, $14 + $15}' /proc/$p/stat); done"
STATE = "cat /home/user/peri/.renderer*/current.json && echo && curl -s -m 5 localhost:8080/health"

def read(vm, tries=3):
    try: return boat('ssh', vm, READ)
    except subprocess.SubprocessError:
        if tries == 1: raise
    time.sleep(2)
    return read(vm, tries - 1)

def clocks():
    """Finished pictures, the time, and the CPU-seconds of every worker process in use. Any VM that does not answer makes it fail."""
    vms = [v['id'] for v in json.loads(boat('list', '--json'))['sandboxes'] if v['name'].startswith(('perihelion-sweep', 'perihelion-release-bank'))]
    gateway = boat('ssh', WATCH, "sed -n 's/^RENDERER_VM=//p' watch-private/env").strip()
    with ThreadPoolExecutor(24) as pool:
        answers = list(pool.map(read, vms))
        state, health = (json.loads(l) for l in boat('ssh', gateway, STATE).splitlines() if l.startswith('{'))
        at, rows = time.time(), [(vm, *l.split()) for vm, text in zip(vms, answers) for l in text.splitlines()]
    image = '/images/' + state['to']['image']
    mine = [r for r in rows if image in r[2]] or [r for r in rows if r[2] == '/home/user/peri/worker']  # the older version has no folder of its own
    return state['epoch'], health['sharing']['poly']['phase62']['complete'], at, {(vm, pid, born): int(ticks) / 100 for vm, pid, _, born, ticks in mine}

def cost():
    while True:
        try:
            time.sleep((330 - time.time()) % 3600)  # the flights begin 5 minutes past the hour and take 7
            before = clocks(); time.sleep(350); after = clocks()
            pictures, seconds = after[1] - before[1], after[2] - before[2]
            if before[0] != after[0] or before[3].keys() != after[3].keys() or pictures < 1: raise ValueError('The drawing group changed')
            used = sum(after[3].values()) - sum(before[3].values())
            row = {'at': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime(before[2])), 'seconds': round(seconds, 1), 'cpu_s': round(used, 1), 'pictures': pictures, 'vms': len(after[3])}
            boat('ssh', WATCH, 'cat >> watch-data/cpu.jsonl', input=json.dumps(row) + '\n')
        except Exception as e: print('CPU:', type(e).__name__, e, flush=True)

def refresh():
    known = {'vms': None, 'deployments': None}
    while True:
        started = time.time()
        known['renderer'] = None  # never an old answer
        for name, ask in (('vms', machines), ('deployments', deployments), ('renderer', renderer)):
            try: known[name] = ask()
            except Exception as e: print(name, type(e).__name__, flush=True)
        try: latest.update(json.loads(boat('ssh', WATCH, 'python3 cpu-worlds/platform/watch/page.py', input=json.dumps(known))))
        except Exception as e: print('Watch VM:', type(e).__name__, flush=True)
        time.sleep(max(5, 60 - (time.time() - started)))

class Handler(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def benchmark(self, path):
        ask = urllib.request.Request(f'{BENCH.rstrip("/")}/page/{path}?{BENCH_KEY}', headers={k: v for k in ('Range', 'If-None-Match') if (v := self.headers.get(k))})
        try: r = bench.open(ask, timeout=20)
        except urllib.error.HTTPError as e: r = e
        except OSError: r = None
        if not r or r.status >= 500:
            return self.answer(503, 'text/html', '<meta http-equiv="refresh" content="20"><title>Benchmark</title><p style="font:16px system-ui;margin:48px">The benchmark\'s machine does not answer. This page tries again every 20 seconds.')
        with r:
            self.send_response(r.status)
            for k in ('Content-Type', 'Content-Length', 'Content-Range', 'Accept-Ranges', 'ETag', 'Cache-Control'):
                if v := r.headers.get(k): self.send_header(k, v)
            self.send_header('Referrer-Policy', 'no-referrer')
            self.end_headers()
            shutil.copyfileobj(r, self.wfile)
    def do_GET(self):
        path = self.path.split('?')[0]
        if path == '/compiler-race':
            self.send_response(302); self.send_header('Location', '/compiler-race/'); self.send_header('Content-Length', '0'); self.end_headers(); return
        if path.startswith('/compiler-race/'): return self.benchmark(self.path.split('?')[0].removeprefix('/compiler-race/'))
        body = {'/': latest.get('page'), '/data.json': latest and json.dumps({**latest['data'], 'now': time.time()})}.get(path, 0)
        code = 404 if body == 0 else 200 if body else 503
        self.answer(code, 'application/json' if path == '/data.json' else 'text/html', body or ('Not found' if code == 404 else 'No numbers: the VM that measures does not answer.'))
    def answer(self, code, kind, body):
        self.send_response(code)
        self.send_header('Content-Type', kind + '; charset=utf-8')
        self.send_header('Cache-Control', 'private, no-store')
        self.send_header('Referrer-Policy', 'no-referrer')
        self.end_headers()
        self.wfile.write(body.encode())

threading.Thread(target=refresh, daemon=True).start()
threading.Thread(target=cost, daemon=True).start()
ThreadingHTTPServer(('127.0.0.1', int(os.environ.get('PORT', 8791))), Handler).serve_forever()
