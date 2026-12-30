#!/usr/bin/env python3
"""Builds everything the dashboard shows from the records on this VM. stdin: running VMs and last deployments, from relay.py. stdout: one JSON object."""
import json, os, sys, time

HERE, DATA = os.path.dirname(os.path.abspath(__file__)), os.path.expanduser('~/watch-data/')
DAYS = 14

def lines(name, size):
    try:
        with open(DATA + name, 'rb') as f:
            f.seek(0, 2); start = max(0, f.tell() - size); f.seek(start)
            rows = f.read().split(b'\n')[1 if start else 0:]
    except FileNotFoundError:
        return []
    out = []
    for row in rows:
        try: out.append(json.loads(row))
        except ValueError: pass  # a line being written right now
    return out

def read(name):
    with open(os.path.join(HERE, name), encoding='utf-8') as f: return f.read()

runs, oldest = {}, time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime(time.time() - DAYS * 86400))
for r in lines('flights.jsonl', 40 << 20):
    if r['run'] < oldest or r['link'] != 'live': continue
    run = runs.setdefault(r['run'], {'at': r['run'], 'flights': {}})
    run['last'] = r['at']
    run['flights'].setdefault(r['flight'], {})[r['part']] = {k: r.get(k) for k in ('seconds', 'fps', 'longest_gap_ms', 'cpu_s_typical', 'players', 'pictures_made', 'pictures_shown')}

checks = lines('up.jsonl', 4 << 20)
since = None
for c in reversed(checks):
    if c['up'] != checks[-1]['up']: break
    since = c['at']

names = {p['id']: p['name'] for p in json.loads(read('../../content/places.json'))}
for f in sorted(os.listdir(os.path.join(HERE, '../play/flights'))):
    f = json.loads(read('../play/flights/' + f)); names[f['id']] = f['name']
json.dump({
    'page': read('page.html'), 'race': read('compiler-race.html'),
    'data': {'built': time.time(), 'up': checks and {**checks[-1], 'since': since} or None, 'runs': list(runs.values()),
             'names': {f: names.get(f, f) for r in runs.values() for f in r['flights']}, **json.load(sys.stdin)},
}, sys.stdout)
