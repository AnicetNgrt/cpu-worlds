#!/usr/bin/env python3
"""Builds everything the dashboard shows from the records on this VM. stdin: running VMs and last deployments, from relay.py. stdout: one JSON object."""
import calendar, datetime, json, os, sys, time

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

names = {p['id']: p['name'] for p in json.loads(read('../../content/places.json'))}
routes = json.loads(read('routes.json'))
def when(text): return calendar.timegm(time.strptime(text, '%Y-%m-%dT%H:%M:%SZ'))
def stamp(t): return time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime(t))

runs = {}
for r in lines('flights.jsonl', 40 << 20):
    if when(r['run']) < time.time() - DAYS * 86400: continue
    run = runs.setdefault(r['run'], {'at': r['run'], 'flights': {}})
    run['last'] = r['at']
    if (r.get('cpu_pictures') or 0) < 0: run['switched'] = r['at']
    run['flights'].setdefault(r['flight'], {})[r['part']] = r

def total(parts, key): return None if any(p.get(key) is None for p in parts) else sum(p[key] for p in parts)

def flight(parts):
    """One flight, or why it failed. A flight that lacks a part has failed."""
    error = next((p['error'] for p in parts.values() if 'error' in p), None)
    if error or len(parts) < 4: return {'failed': error or 'it did not finish'}
    parts = list(parts.values())
    if not any(p['fps'] for p in parts): return {'failed': 'no picture'}
    delays = sorted(p['input_to_picture_ms'] for p in parts if p['input_to_picture_ms'] is not None)
    made, shown, drawn = total(parts, 'pictures_made'), total(parts, 'pictures_shown'), sum(max(p.get('cpu_pictures') or 0, 0) for p in parts)
    return {'fps': sum(p['fps'] * p['seconds'] for p in parts) / sum(p['seconds'] for p in parts), 'gap': max(p['longest_gap_ms'] for p in parts) / 1000,
            'delay': delays[len(delays) // 2] if delays else None, 'lost': None if made is None or shown is None else made - shown,
            'cpu': sum((p['cpu_s'] or 0) * p['cpu_pictures'] for p in parts if p.get('cpu_pictures')) / drawn if drawn else None,
            'others': max((p.get('players') or 1) - 1 for p in parts)}

history = []
for run in sorted(runs.values(), key=lambda r: r['at']):
    while history and when(run['at']) - when(history[-1]['at']) > 80 * 60:  # an hour without a run counts as failed too
        at = stamp(when(history[-1]['at']) + 3600)
        history.append({'at': at, 'last': at, 'flights': {id: {'failed': 'no run in this hour'} for id in routes}})
    history.append({**run, 'flights': {id: flight(run['flights'].get(id, {})) for id in routes}})
if history and time.time() - when(history[-1]['last']) < 14 * 60 and len(runs[history[-1]['at']]['flights']) < len(routes):
    history.pop()  # still flying

def perfect(run): return all('failed' not in f and f['lost'] == 0 and f['gap'] <= .25 for f in run['flights'].values())
row = 0
for run in reversed(history):
    if not perfect(run): break
    row += 1

checks = lines('up.jsonl', 4 << 20)
since = None
for c in reversed(checks):
    if c['up'] != checks[-1]['up']: break
    since = c['at']

known = json.load(sys.stdin)
landings = []
for d in (known['deployments'] or {}).get('rows', []):
    if not d.get('page') or 'nothing was switched' in (d.get('reason') or ''): continue
    seconds = datetime.datetime.fromisoformat(d['live']) - datetime.datetime.fromisoformat(d['landed']) if d.get('live') and d.get('landed') else None
    landings.append({'at': d['start'], 'result': d['result'], 'minutes': seconds and seconds.total_seconds() / 60})

json.dump({
    'page': read('page.html'),
    'data': {'built': time.time(), 'up': checks and {**checks[-1], 'since': since} or None, 'runs': history, 'row': row, 'routes': [[id, names[id]] for id in routes],
             'vms': known['vms'], 'landings': known['deployments'] and {'at': known['deployments']['at'], 'rows': landings[-6:][::-1]}},
}, sys.stdout)
