#!/usr/bin/env python3
"""Runs on the VM that holds the dashboard's link. Every minute it sends the list of running VMs to the watch VM and gets the finished page back,
over ssh. Keeps it in memory only: this VM's disk is full. Listens on localhost, behind nginx."""
import collections, json, os, subprocess, threading, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

WATCH = os.environ['WATCH_VM']
latest = {}

def boat(*command, **more):
    return subprocess.run(['boat', '--no-update', *command], capture_output=True, text=True, timeout=50, check=True, **more).stdout

def owner(vm):
    label = vm['labels']
    if label.get('project') == 'cpu-worlds': return label.get('area', 'cpu-worlds').capitalize()
    return 'Old game' if label.get('project') == 'perihelion' or vm['name'].startswith('perihelion') else 'No label'

def machines():
    count = collections.defaultdict(lambda: [0, 0.0])
    for vm in json.loads(boat('list', '--json'))['sandboxes']:
        row = count[owner(vm)]; row[0] += 1; row[1] += vm['billingMultiplier'] * 3600 / 100_000  # Boat's meter: 100,000 units are one dollar
    return {'at': time.time(), 'rows': [{'who': who, 'count': n, 'dollars': round(d, 3)} for who, (n, d) in count.items()]}

def refresh():
    vms = None
    while True:
        started = time.time()
        try: vms = machines()
        except Exception as e: print('VM list:', type(e).__name__, flush=True)
        try: latest.update(json.loads(boat('ssh', WATCH, 'python3 cpu-worlds/platform/watch/page.py', input=json.dumps(vms))))
        except Exception as e: print('Watch VM:', type(e).__name__, flush=True)
        time.sleep(max(5, 60 - (time.time() - started)))

class Handler(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def do_GET(self):
        path = self.path.split('?')[0]
        body = {'/': latest.get('page'), '/compiler-race': latest.get('race'), '/data.json': latest and json.dumps({**latest['data'], 'now': time.time()})}.get(path, 0)
        code = 404 if body == 0 else 200 if body else 503
        self.send_response(code)
        self.send_header('Content-Type', ('application/json' if path == '/data.json' else 'text/html') + '; charset=utf-8')
        self.send_header('Cache-Control', 'private, no-store')
        self.send_header('Referrer-Policy', 'no-referrer')
        self.end_headers()
        self.wfile.write((body or ('Not found' if code == 404 else 'No numbers: the VM that measures does not answer.')).encode())

threading.Thread(target=refresh, daemon=True).start()
ThreadingHTTPServer(('127.0.0.1', int(os.environ.get('PORT', 8791))), Handler).serve_forever()
