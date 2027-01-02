"""Sample the game's own service on a drawing VM or gateway.

No daemon or listener on these VMs. The builder passes a slot and one of two
roles. Resolve the service here, check the program and restrict perf to its
user-space tasks. No process arguments, network addresses or stack bytes
are returned. Missing counters remain missing, never zero.
"""
import collections
import concurrent.futures
import json
import os
from pathlib import Path
import re
import subprocess as sp
import sys
import time

PROC = Path('/proc')
LENGTH = 2.4
EVENTS = 'cycles:u,instructions:u,cache-references:u,cache-misses:u,branches:u,branch-misses:u,task-clock,context-switches,cpu-migrations,page-faults'


def text(path):
    try:
        return path.read_text().strip()
    except OSError:
        return ''


def keyvals(path, keys=()):
    rows = (line.replace(':', ' ').split() for line in text(path).splitlines())
    return {r[0]: int(r[1]) for r in rows if len(r) >= 2 and r[1].isdigit() and (not keys or r[0] in keys)}


def process(pid, deep):
    folder = PROC / str(pid)
    raw = text(folder / 'stat').rsplit(')', 1)[-1].split()
    if not raw:
        return {'ended': True}
    s = keyvals(folder / 'status', ['Threads', 'VmHWM', 'VmRSS', 'RssAnon', 'RssFile', 'VmSwap',
                                   'voluntary_ctxt_switches', 'nonvoluntary_ctxt_switches'])
    s.update(userTicks=int(raw[11]), systemTicks=int(raw[12]), minorFaults=int(raw[7]),
             majorFaults=int(raw[9]), startTick=int(raw[19]), io=keyvals(folder / 'io'))
    if deep:
        # CPU time, run-queue wait, number of dispatches, by thread.
        s['threads'] = [[int(t.name), *map(int, text(t / 'schedstat').split())] for t in (folder / 'task').iterdir() if t.name.isdigit()][:128]
    return s


def machine(unit, tasks, deep):
    cpu = text(PROC / 'cpuinfo').split('\n\n')[0]
    info = dict((k.strip(), v.strip()) for k, v in (l.split(':', 1) for l in cpu.splitlines() if ':' in l))
    stat = text(PROC / 'stat').splitlines()
    cpu_ms = [list(map(int, row.split()[1:])) for row in stat if row.startswith('cpu')]
    mem = keyvals(PROC / 'meminfo', ['MemTotal', 'MemAvailable', 'Cached', 'Dirty', 'Writeback', 'SwapTotal', 'SwapFree', 'Active', 'Inactive'])
    cg = Path('/sys/fs/cgroup') / ('cpuw.slice' if 'worker' in unit else 'system.slice') / (unit + '.service')
    pressure = {n: text(PROC / 'pressure' / n) for n in ('cpu', 'io', 'memory')}
    net = [list(map(int, l.split(':', 1)[1].split())) for l in text(PROC / 'net/dev').splitlines() if ':' in l and not l.strip().startswith('lo:')]
    return dict(unixMs=time.time_ns() // 1000000, kernel=os.uname().release, tickHz=os.sysconf('SC_CLK_TCK'),
                cpu={k: info.get(k) for k in ('model name', 'cpu family', 'model', 'stepping', 'cpu MHz', 'cache size')},
                vcpus=len(cpu_ms)-1, ticks=cpu_ms if deep else cpu_ms[:1], pressure=pressure, memoryKiB=mem,
                net=[sum(col) for col in zip(*net)], load=os.getloadavg(), cpuStat=keyvals(cg / 'cpu.stat'),
                memoryBytes=text(cg / 'memory.current'), memoryEvents=keyvals(cg / 'memory.events'),
                vmStat=keyvals(PROC / 'vmstat', ['pgfault', 'pgmajfault', 'pgpgin', 'pgpgout', 'pswpin', 'pswpout', 'oom_kill', 'pgscan_direct']),
                tasks={name: process(pid, deep) for name, pid in tasks.items()})


def stacks(raw):
    # A sampled PC plus any callers that have frame pointers. Resolve the
    # symbols on this VM, while the executable and its loaded objects exist.
    groups, leaf, owners = collections.Counter(), collections.Counter(), collections.Counter()
    stack, tid = [], None
    for line in raw.splitlines() + ['']:
        if not line.strip():
            if stack:
                groups[tuple(stack)] += 1
                leaf[stack[0]] += 1
                owners[tid] += 1
            stack = []
            continue
        if not line[0].isspace():
            tid = line.split()[0]
            continue
        m = re.match(r'^\s*[a-f0-9]+\s+(.+?)\s+\((.*)\)$', line)
        if m and len(stack) < 12:
            name = m[1].split('+0x', 1)[0].strip()
            module = m[2].rsplit('/', 1)[-1].replace(' (deleted)', '')
            if module.startswith('perf-') or len(module) > 68:
                module = 'runtime'
            if name.startswith('0x') or name == '[unknown]':
                name = '[unresolved]'
            stack.append(module + '!' + name[:196])
    symbols, ids = [], {}

    def number(s):
        if s not in ids:
            ids[s] = len(symbols)
            symbols.append(s)
        return ids[s]
    return dict(samples=leaf.total(), top=[[number(s), n] for s, n in leaf.most_common(45)],
                stacks=[[n, *map(number, stack)] for stack, n in groups.most_common(45)],
                symbols=symbols, threads=owners)


def count(perf, pid):
    p = sp.run([*perf, 'stat', '--no-inherit', '--no-big-num', '-x,', '-p', str(pid),
                '-e', EVENTS, '--', 'sleep', str(LENGTH)], capture_output=True, timeout=9, text=True)
    data = {}
    for line in p.stderr.splitlines():
        fields = line.split(',')
        if len(fields) >= 5 and fields[2] in EVENTS.split(','):
            try:
                data[fields[2]] = [float(fields[0]), fields[1], float(fields[4])]
            except ValueError:
                data[fields[2]] = None
    return data


def sample(perf, pid):
    # The pipe holds samples in memory. Only the aggregate leaves this VM.
    a = [*perf, 'record', '-q', '--no-inherit', '--call-graph', 'fp', '-e', 'cpu-clock:u',
         '-F', '61', '-m', '64', '-p', str(pid), '-o', '-', '--', 'sleep', str(LENGTH)]
    b = [*perf, 'script', '-i', '-', '-F', 'tid,time,ip,sym,dso']
    since = time.time_ns() // 1000000
    with sp.Popen(a, stdout=sp.PIPE, stderr=sp.DEVNULL) as reader:
        try:
            p = sp.run(b, stdin=reader.stdout, capture_output=True, timeout=14)
        finally:
            reader.stdout.close()
            reader.wait(timeout=5)
        if reader.returncode or p.returncode:
            return dict(samples=0, unavailable=True)
        return dict(since=since, until=time.time_ns() // 1000000,
                    **stacks(p.stdout.decode('utf-8', 'replace')))


def run(slot, role, deep):
    assert slot in ('0', '1', '2') and role in ('worker', 'gateway')
    unit = 'cpuw-' + role + slot
    pid = int(sp.check_output(['systemctl', 'show', '-p', 'MainPID', '--value', unit], text=True))
    root = Path.home() / 'cpuw' / 'game' / ('slot' + slot)
    assert pid > 1 and (PROC / str(pid) / 'cwd').resolve() == root
    tasks = {role: pid}
    if role == 'worker':
        assert (PROC / str(pid) / 'exe').resolve() == root / 'worker'
    else:
        assert (PROC / str(pid) / 'exe').resolve().name == 'node'
        for child in text(PROC / str(pid) / 'task' / str(pid) / 'children').split():
            if (PROC / child / 'exe').resolve() == root / 'deal':
                tasks['dealer'] = int(child)
    row = machine(unit, tasks, deep)
    code = []
    if deep:
        tools = sorted(Path('/usr/lib/linux-tools').glob('*/perf'))
        if tools:
            perf = ['sudo', '-n', str(tools[-1])]
            with concurrent.futures.ThreadPoolExecutor(4) as pool:
                pairs = [(r, pool.submit(count, perf, p), pool.submit(sample, perf, p)) for r, p in tasks.items()]
                for r, counter, profile in pairs:
                    try:
                        code.append(dict(role=r, counters=counter.result(), **profile.result()))
                    except (OSError, sp.SubprocessError):
                        code.append(dict(role=r, samples=0, unavailable=True))
        row['after'] = machine(unit, tasks, False)
    return dict(machine=row, code=code)


if __name__ == '__main__':
    os.environ['LC_ALL'] = 'C'
    print(json.dumps(run(sys.argv[1], sys.argv[2], sys.argv[3] == '1'), separators=(',', ':')))
