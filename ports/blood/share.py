#!/usr/bin/env python3
"""share.py PERF_DATA   which share of the processor's time was Blood code, and what the rest was.

Take the data while pictures are drawn: perf record -e cycles -F 200 -p PID -o PERF_DATA -- sleep 20
Functions of the stream are pxf..., small ones of a package blood$... Everything else in the program is bridge or library."""
import collections, glob, re, subprocess, sys

PERF = (sorted(glob.glob('/usr/lib/linux-tools*/perf')) or ['perf'])[-1]


def main(data):
    count, rest = collections.Counter(), collections.Counter()
    out = subprocess.run([PERF, 'script', '-i', data, '-F', 'ip,sym,dso'], capture_output=True, text=True, errors='replace').stdout
    for line in out.splitlines():
        m = re.match(r'\s*[0-9a-f]+ (.*) \((.*)\)$', line)
        if not m:
            continue
        name, file = m[1], m[2]
        if not file.endswith('/player'):
            kind = 'kernel' if 'kernel' in file or file == '[unknown]' else file.rsplit('/', 1)[-1]
        else:
            kind = 'Blood' if re.match(r'pxf\d|blood\$', name) else 'bridge and C++'
        count[kind] += 1
        rest[f'{kind}: {name[:100]}'] += 1
    n = sum(count.values())
    if not n:
        sys.exit('no samples')
    print(f'{n} samples')
    for table in (count, rest):
        print('\n'.join(f'{100 * c / n:6.2f}%  {k}' for k, c in table.most_common(30)), end='\n\n')


main(*sys.argv[1:])
