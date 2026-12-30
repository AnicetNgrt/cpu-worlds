#!/usr/bin/env python3
"""share.py PLAYER PERF_DATA   which share of the processor's time was Rattle code, and what the rest was.

Take the data while pictures are drawn: perf record -e cycles -F 200 -p PID -o PERF_DATA -- sleep 20"""
import collections, re, subprocess, sys

PERF = sorted(subprocess.run('ls /usr/lib/linux-tools*/perf', shell=True, capture_output=True, text=True).stdout.split())[-1]


def main(player, data):
    parts = [w.split() for w in subprocess.run(['readelf', '-lW', player], capture_output=True, text=True).stdout.splitlines() if ' LOAD ' in w and ' E ' in w]
    first = max(int(p[2], 16) for p in parts)  # Rattle's linker puts its code behind the C++ program's
    last = first + max(int(p[5], 16) for p in parts if int(p[2], 16) == first)
    count, detail = collections.Counter(), collections.Counter()
    out = subprocess.Popen([PERF, 'script', '-i', data, '-F', 'ip,sym,symoff,dso', '--show-mmap-events'], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, errors='replace')
    base = None
    for line in out.stdout:
        if 'PERF_RECORD_MMAP' in line:
            m = re.search(r'\[(0x[0-9a-f]+)\((0x[0-9a-f]+)\) @ (0x[0-9a-f]+|0) .*?\]: r-xp (\S+)', line)
            if m and m[4].endswith('/player') and int(m[3], 16) in [int(p[1], 16) & ~4095 for p in parts]:
                p = next(p for p in parts if int(p[1], 16) & ~4095 == int(m[3], 16))
                base = int(m[1], 16) - (int(p[2], 16) & ~4095)
            continue
        m = re.match(r'\s*([0-9a-f]+) (.*?)(?:\+0x[0-9a-f]+)? \((.*)\)$', line)
        if not m:
            continue
        at, name, file = int(m[1], 16), m[2], m[3]
        if file.endswith('/player') and base is not None:
            kind = 'Rattle' if first <= at - base < last else 'C++ in the program'
        else:
            kind = 'kernel' if 'kernel' in file or at >> 63 else file.rsplit('/', 1)[-1]
        count[kind] += 1
        crate = name.split('::')[0]
        detail[f'{kind}: {re.sub("_[0-9d]+$", "", crate) if kind == "Rattle" else name[:90]}'] += 1
    n = sum(count.values())
    if not n:
        sys.exit('no samples')
    print(f'{n} samples')
    for table in (count, detail):
        print('\n'.join(f'{100 * c / n:6.2f}%  {k}' for k, c in table.most_common(25)), end='\n\n')


main(*sys.argv[1:])
