#!/usr/bin/env python3
"""Checks that a copy of lanes is a copy: two loops in each other that start with the same values every round and swap two registers.

Blood's `let a = b` gives lanes a second name. If emit.py wrote that, the second round would start with what the first one left."""
import collections, os, struct, subprocess
import build as blood
from emit import BITS, element, lanes

WORK = f'{blood.OUT}/copies'
TYPES = ['f32', 'i32', 'f64', 'v2f32', 'v4f32', 'v8f32', 'v16f32', 'v2f64', 'v4f64', 'v8f64', 'v4i32', 'v8i32', 'v16i32', 'v2i64', 'v4i64', 'v8i64', 'v16i8', 'v16i16']
C = {'f32': 'f', 'f64': 'd', 'i8': 'B', 'i16': 'H', 'i32': 'I', 'i64': 'Q'}
ROUNDS, STEPS = 3, 4  # three swaps in a round: an even number would hide a shared register


def function(i, t):
    """void f(const T *a, const T *b, T *out): sum = 0; for 3 rounds { x = a; y = b; for 4 steps { sum = sum + sum + x; swap(x, y); } } *out = sum"""
    add, r = 'fadd' if element(t)[0] == 'f' else 'add', lambda n: ['r', n]
    types = ['p', 'p', 'p', t, t, 'i32', t, 'i32', t, t, t, t, t, 'i32', 'i1', 'i32', 'i1']
    a, b, round_, total, step, x, y, s, twice, more, next_, inner, up, outer = range(3, 17)
    go = lambda to, *copies: {'to': to, 'copies': [[d, v] for d, v in copies]}
    zero = ['k', t, '0' if lanes(t) == 1 else ['0'] * lanes(t)]
    count = lambda new, old, last, test: [{'op': 'add', 'dst': new, 'args': [r(old), ['k', 'i32', '1']]}, {'op': 'icmp.eq', 'dst': test, 'args': [r(new), ['k', 'i32', str(last)]]}]
    blocks = [
        ([{'op': 'load', 'dst': a, 'args': [r(0)], 'align': 64}, {'op': 'load', 'dst': b, 'args': [r(1)], 'align': 64}], {'op': 'br', 'edge': go(1, (round_, ['k', 'i32', '0']), (total, zero))}),
        ([], {'op': 'br', 'edge': go(2, (step, ['k', 'i32', '0']), (x, r(a)), (y, r(b)), (s, r(total)))}),
        ([{'op': add, 'dst': twice, 'args': [r(s), r(s)]}, {'op': add, 'dst': more, 'args': [r(twice), r(x)]}, *count(next_, step, STEPS, inner)],
         {'op': 'cbr', 'cond': r(inner), 'yes': go(3), 'no': go(2, (step, r(next_)), (x, r(y)), (y, r(x)), (s, r(more)))}),
        (count(up, round_, ROUNDS, outer), {'op': 'cbr', 'cond': r(outer), 'yes': go(4), 'no': go(1, (round_, r(up)), (total, r(more)))}),
        ([{'op': 'store', 'dst': -1, 'args': [r(2), r(more)], 'align': 64}], {'op': 'ret', 'args': []})]
    f = {'name': f'pxf98{i:06d}', 'original': t, 'export': True, 'rets': [], 'nargs': 3, 'types': types, 'blocks': [{'id': k, 'ops': o, 'term': e} for k, (o, e) in enumerate(blocks)]}
    return f, {'name': f['name'], 'args': ['p'] * 3, 'rets': [], 'export': True, 'ops': 9}


def right(x, y):
    s = 0
    for _ in range(ROUNDS):
        for k in range(STEPS):
            s = s + s + (y if k % 2 else x)
    return s


def main():
    blood.ready()
    os.makedirs(WORK, exist_ok=True)
    fs, ss = zip(*(function(i, t) for i, t in enumerate(TYPES)))
    u = type('Copies', (), {})()
    u.signatures, u.imports, u.globals, u.functions = {s['name']: s for s in ss}, {}, collections.defaultdict(dict), lambda where: list(fs)
    u.ways = {s['name']: (s['args'], s['rets'], True) for s in ss}
    blood.opened = lambda name: u
    made = blood.compile_one('copies', None, 'x86-64-v4')[0]
    with open(f'{WORK}/check.c', 'w') as f:
        f.write('#include <stdio.h>\ntypedef unsigned long long u;\nstatic _Alignas(64) unsigned char a[64], b[64], out[64];\n' + ''.join(f'void {s["name"]}(u, u, u);\n' for s in ss)
                + 'int main(void) {\n' + ''.join(f'  fread(a, 64, 1, stdin), fread(b, 64, 1, stdin), {s["name"]}((u)a, (u)b, (u)out), fwrite(out, 64, 1, stdout);\n' for s in ss) + '}\n')
    blood.run(['clang-18', '-O1', '-w', 'check.c', made, f'{blood.HERE}/runtime.c', '-lm', '-lpthread', '-o', 'check'], WORK)
    ask, want = b'', []
    for t in TYPES:
        n, k = lanes(t), C[element(t)]
        x, y, wrap = range(1, n + 1), range(20, 20 + n), (1 << BITS[element(t)]) if element(t)[0] == 'i' else 1 << 60
        ask += b''.join(struct.pack(f'<{n}{k}', *v).ljust(64, b'\0') for v in (x, y))
        want.append(struct.pack(f'<{n}{k}', *(right(p, q) % wrap for p, q in zip(x, y))))
    got = subprocess.run(['./check'], cwd=WORK, input=ask, stdout=subprocess.PIPE, check=True).stdout
    bad = [t for i, t in enumerate(TYPES) if got[64 * i:][:len(want[i])] != want[i]]
    print(f'{len(TYPES)} types, {len(bad)} wrong: {" ".join(bad)}')
    raise SystemExit(bool(bad))


if __name__ == '__main__':
    main()
