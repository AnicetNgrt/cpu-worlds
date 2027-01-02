#!/usr/bin/env python3
"""Checks every kind of op that the streams have: one small function each, in Blood and in plain LLVM code, on the same numbers.

  ports/blood/ops.py              results that differ, and the ops that need more instructions than LLVM's
  ports/blood/ops.py floor        only these
  ports/blood/ops.py --v3 fptosi          these for a processor without AVX-512
  ports/blood/ops.py --constant   with numbers that stand in the source
  ports/blood/ops.py --long       with everything as Blood compiles it, without the short forms of lanes.py

An op is a kind for each combination of types, and for `shuffle` each mask."""
import collections, concurrent.futures as cf, json, os, random, re, subprocess, sys
import build as blood
from emit import BITS, element, lanes, size
from lanes import REGISTER, ll, plain

WORK = f'{blood.OUT}/ops'
MARCH = 'x86-64-v3' if '--v3' in sys.argv else 'x86-64-v4'
CONSTANT = '--constant' in sys.argv
WHOLE = ('fptosi', 'fptoui', 'fptosi.x86')  # g++ says what is right, because LLVM does not define a number that does not fit
EITHER_ZERO = ('minnum', 'maxnum')  # LLVM allows 0 or -0 for the smaller of the two
C = {'f32': 'float', 'f64': 'double'}


def look(job):
    """The kinds in one piece of a stream."""
    unit, offset, count = job
    with open(f'{blood.STREAMS}/{unit}/functions.jsonl.zst', 'rb') as f:
        f.seek(offset)
        text = subprocess.run(['zstd', '-qdc'], input=f.read(count), stdout=subprocess.PIPE, check=True).stdout
    kinds = collections.Counter()
    for line in text.splitlines():
        f = json.loads(line)
        for b in f['blocks']:
            for o in b['ops']:
                ts = [f['types'][a[1]] if a[0] == 'r' else 'p' if a[0] == 'g' else a[1] for a in o['args']]
                d = f['types'][o['dst']] if o['dst'] >= 0 else 'v'
                if not o['op'].startswith(('call', 'mem', 'atomic', 'fence', 'frame', 'trap')):
                    kinds[o['op'], d, tuple(ts), o.get('align', 0), tuple(o.get('mask', ()))] += 1
    return kinds


def given(op, i, t, d):
    """What an argument may be so that the result is defined."""
    e = element(t)
    if op in ('shl', 'lshr', 'ashr') and i == 1:
        return 'count'
    if op in ('udiv', 'urem', 'sdiv', 'srem') and i == 1:
        return 'divisor'
    if op in ('extract', 'insert') and t == 'i64' and i == (1 if op == 'extract' else 2):
        return 'lane'
    if op == 'scalef' and i == 1:
        return 'power'
    return 'bool' if e == 'i1' else 'float' if e[0] == 'f' else 'any'


def fill(kind, t):
    e, n = element(t), lanes(t)
    r = random.random
    if kind == 'bool':
        return bytes(random.getrandbits(1) for _ in range(n))
    w = BITS[e] // 8
    import struct
    if e[0] == 'f':
        special = [0.0, -0.0, 1.0, -1.0, 0.5, 2.5, -2.5, 3.5, 1e9, -3e9, 1e19, 1e30, float('inf'), -float('inf'), float('nan'), 1e-40]
        x = [(r() - .5) * 320 if kind == 'power' else (special[random.randrange(16)] if r() < .3 else (r() - .5) * 10 ** random.randrange(-3, 21)) for _ in range(n)]
        return struct.pack(f'<{n}{"f" if w == 4 else "d"}', *x)
    if kind == 'count':
        return b''.join(random.randrange(8 * w).to_bytes(w, 'little') for _ in range(n))
    if kind == 'divisor':
        return b''.join(random.randrange(1, 100).to_bytes(w, 'little') for _ in range(n))
    if kind == 'lane':
        return random.randrange(2).to_bytes(8, 'little')
    return b''.join((random.getrandbits(8 * w) if r() < .7 else random.randrange(4)).to_bytes(w, 'little') for _ in range(n))


MEMORY = ('load', 'store', 'mload', 'mstore', 'gather', 'scatter', 'mload.expand', 'mstore.compress')


def constant(i, k, kind):
    """Argument k of test i, if it stands in the source: the same bits every time."""
    op, d, ts, *_ = kind
    random.seed(8 * i + k)
    data, w = fill(given(op, k, ts[k], d), ts[k]), max(1, BITS[element(ts[k])] // 8)
    return data, ['k', ts[k], (lambda v: v if lanes(ts[k]) > 1 else v[0])([str(int.from_bytes(data[j:j + w], 'little')) for j in range(0, len(data), w)])]


def stream(i, kind):
    """The kind as a function of a stream: loads its arguments from a0, a1, ..., and stores the result to the last."""
    op, d, ts, align, mask = kind
    n, types, ops, args = len(ts), ['p'] * (len(ts) + 1), [], []

    def add(o, t, a, **more):
        ops.append({'op': o, 'dst': len(types) if t else -1, 'args': a, **more})
        if t:
            types.append(t)
        return ['r', len(types) - 1]
    for k, t in enumerate(ts):
        if op in MEMORY and k == 0 and lanes(t) == 1:
            args.append(['r', 0])
        elif op in MEMORY and k == 0:  # an address for each lane, all in the first 256 lanes of what a0 points to
            e = f'v{lanes(t)}i64'
            w = f'v{lanes(t)}i32' if op == 'gather' else e  # short numbers, so that `lookups` in emit.py takes it
            x = add('load', w, [['r', 0]], align=64)
            x = add('and', w, [x, ['k', w, '31']])
            x = add('sext', e, [x]) if w != e else x
            x = add('mul', e, [x, ['k', e, str(BITS[element(d if d != 'v' else ts[2])] // 8)]])
            args.append(add('ptradd', t, [add('splat', t, [['r', 0]]), x]))
        elif op == 'extract' and k == 1 or op == 'insert' and k == 2:
            args.append(['k', 'i64', str(i % lanes(ts[0]))])
        elif CONSTANT:
            args.append(constant(i, k, kind)[1])
        else:
            args.append(add('load', t, [['r', k]], align=64))
    more = ({'align': align} if align else {}) | ({'mask': list(mask)} if mask else {})
    x = add(op, None if d == 'v' else d, args, **more)
    if d != 'v':
        add('store', None, [['r', n], x], align=64)
    f = {'name': f'pxf99{i:06d}', 'original': ' '.join(map(str, kind)), 'export': True, 'rets': [], 'nargs': n + 1, 'types': types, 'blocks': [{'id': 0, 'ops': ops, 'term': {'op': 'ret', 'args': []}}]}
    return f, {'name': f['name'], 'args': ['p'] * (n + 1), 'rets': [], 'export': True, 'ops': len(ops)}


def reference(i, kind, declared):
    op, d, ts, align, mask = kind
    out, v = [f'define void @ref{i}({", ".join(f"i64 %a{k}" for k in range(len(ts) + 1))}) {{'], []
    for k, t in enumerate(ts):
        if op in MEMORY and k == 0:
            if lanes(t) == 1:
                v.append('%a0')
                continue
            w = BITS[element(d if d != 'v' else ts[2])] // 8
            T, n = ll(t), lanes(t)
            same = lambda x: f'<{", ".join([f"i64 {x}"] * n)}>'
            W = f'<{n} x i32>' if op == 'gather' else T
            out += ['%g0 = inttoptr i64 %a0 to ptr', f'%g1 = load {W}, ptr %g0, align 64', f'%gs = and {W} %g1, {same(31).replace("i64", W[-4:-1])}', f'%g2 = {"zext" if W != T else "add"} {W} %gs{f" to {T}" if W != T else f", zeroinitializer"}', f'%g3 = mul {T} %g2, {same(w)}', f'%g4 = insertelement {T} poison, i64 %a0, i64 0',
                    f'%g5 = shufflevector {T} %g4, {T} poison, <{n} x i32> zeroinitializer', f'%v0 = add {T} %g5, %g3']
            v.append('%v0')
        elif op == 'extract' and k == 1 or op == 'insert' and k == 2:
            v.append(str(i % lanes(ts[0])))
        else:
            out += [f'%p{k} = inttoptr i64 %a{k} to ptr', f'%{"b" if element(t) == "i1" else "v"}{k} = load {ll(t, True)}, ptr %p{k}, align {64 if lanes(t) > 1 else 1}']
            if element(t) == 'i1':
                out.append(f'%v{k} = trunc {ll(t, True)} %b{k} to {ll(t)}')
            v.append(f'%v{k}')
    if op in ('max.x86', 'min.x86'):
        body = [f'%m = fcmp {"ogt" if op[1] == "a" else "olt"} {ll(d)} {v[0]}, {v[1]}', f'%x = select {ll("i1" if lanes(d) == 1 else f"v{lanes(d)}i1")} %m, {ll(d)} {v[0]}, {ll(d)} {v[1]}']
    else:
        body = plain(op, d, ts, align, mask, v, declared)
    if body is None:
        return None
    out += body
    if d != 'v':
        out.append(f'%po = inttoptr i64 %a{len(ts)} to ptr')
        out += [f'%bo = zext {ll(d)} %x to {ll(d, True)}', f'store {ll(d, True)} %bo, ptr %po, align {64 if lanes(d) > 1 else 1}'] if element(d) == 'i1' else [f'store {ll(d)} %x, ptr %po, align {64 if lanes(d) > 1 else 1}']
    return '\n  '.join(out) + '\n  ret void\n}\n'


def reference_whole(i, kind):
    op, d, ts, *_ = kind
    return f'extern "C" void ref{i}(const {C[element(ts[0])]} *a, {"u" * (op == "fptoui")}int{BITS[element(d)]}_t *x) {{ for (int i = 0; i < {lanes(d)}; ++i) x[i] = ({"u" * (op == "fptoui")}int{BITS[element(d)]}_t)a[i]; }}\n'


def compile_some(kinds, first, short):
    blood.SHORT = short
    fs, ss = zip(*(stream(first + i, x) for i, x in enumerate(kinds)))
    u = type('Ops', (), {})()
    u.signatures, u.imports, u.globals = {s['name']: s for s in ss}, {}, collections.defaultdict(dict)
    u.ways = {s['name']: (s['args'], s['rets'], True) for s in ss}
    u.functions = lambda where: list(fs)
    blood.opened = lambda name: u
    return blood.compile_one('ops', None, MARCH)[0]


def main():
    blood.ready()
    os.makedirs(WORK, exist_ok=True)
    random.seed(1)
    only, short = set(sys.argv[1:]) - {'--long', '--v3', '--constant'}, '--long' not in sys.argv
    names = sorted(os.listdir(blood.STREAMS))
    now = [os.path.realpath(f'{blood.STREAMS}/{n}') for n in names]
    found = f'{WORK}/kinds.json'
    if not os.path.exists(found) or json.load(open(found))[0] != now:
        jobs = [(n, *map(int, l.split('\t')[2:4])) for n in names for l in open(f'{blood.STREAMS}/{n}/parts.tsv').read().splitlines()[1:]]
        kinds = collections.Counter()
        with cf.ProcessPoolExecutor() as pool:
            for k in pool.map(look, jobs):
                kinds += k
        with open(found, 'w') as f:
            json.dump([now, kinds.most_common()], f)
    kinds = [((op, d, tuple(ts), align, tuple(mask)), n) for (op, d, ts, align, mask), n in json.load(open(found))[1]]
    kinds += [((op, t, (t, t), 0, ()), 1) for op in ('max.x86', 'min.x86') for t in REGISTER]  # what emit.py makes of a comparison and a choice
    declared, texts, plus, tested = set(), [], [], []
    for kind, count in kinds:
        if only and kind[0] not in only:
            continue
        text = reference_whole(len(tested), kind) if kind[0] in WHOLE else reference(len(tested), kind, declared)
        if text and kind[0] in WHOLE:
            tested.append((kind, count))
            plus.append(text)
        elif text:
            tested.append((kind, count))
            texts.append(text)
        else:
            print('no reference for', *kind[:3])
    with open(f'{WORK}/ref.ll', 'w') as f:
        f.write('\n'.join(sorted(declared)) + '\n' + '\n'.join(texts))
    blood.run([*blood.CC, f'-march={MARCH}', '-c', 'ref.ll', '-o', 'ref.o'], WORK)
    with open(f'{WORK}/whole.cpp', 'w') as f:
        f.write('#include <cstdint>\n' + ''.join(plus))
    blood.run(['g++', '-O1', f'-march={MARCH}', '-c', 'whole.cpp', '-o', 'whole.o'], WORK)
    step, objects = 150, []
    with cf.ProcessPoolExecutor(initializer=blood.ready) as pool:
        waiting = [pool.submit(compile_some, [k for k, _ in tested[i:i + step]], i, short) for i in range(0, len(tested), step)]
        objects = [w.result() for w in waiting]
    # A small program calls both with the same numbers, many times.
    T, rounds = [], 40
    with open(f'{WORK}/numbers', 'wb') as f:
        for i, ((op, d, ts, align, mask), _) in enumerate(tested):
            for _ in range(rounds):
                for k, t in enumerate(ts):
                    memory = op in MEMORY and k == 0
                    data = fill('any', 'v64i64') if memory and lanes(t) > 1 else fill(*(('bool' if element(d if d != 'v' else ts[1]) == 'i1' else 'any'), d if d != 'v' else 'v64i64') if memory else (given(op, k, t, d), t))
                    if CONSTANT and not memory:
                        data = constant(i, k, (op, d, ts))[0]
                    f.write(data.ljust(512, b'\1'))
    with open(f'{WORK}/check.c', 'w') as f:
        f.write('#include <stdio.h>\n#include <string.h>\n#include <stdlib.h>\n#include <math.h>\ntypedef unsigned long long u;\n')
        for i, ((op, d, ts, *_), _) in enumerate(tested):
            p = ', '.join(['u'] * (len(ts) + 1))
            f.write(f'void pxf99{i:06d}({p}); void ref{i}({p});\n')
        f.write('static struct { void *a, *b; int args, out, lane; u any; int wide, zero; } t[] = {\n')
        for i, ((op, d, ts, _, mask), _) in enumerate(tested):
            any_ = sum(1 << k for k, m in enumerate(mask) if m < 0)
            f.write(f'{{pxf99{i:06d}, ref{i}, {len(ts)}, {max(size(d), 1) if d != "v" else 0}, {BITS[element(d)] if d != "v" and element(d)[0] == "f" else 0}, {any_}ull, {BITS[element(d)] // 8 if d != "v" else 1}, {int(op in EITHER_ZERO)}}},\n')
        f.write('''};
static _Alignas(64) unsigned char in[8][512], A[8][512], B[8][512], oa[512], ob[512];
static int same(const unsigned char *a, const unsigned char *b, int n, int lane, unsigned long long any, int wide, int zero) {  // zero: with either sign
    unsigned char c[512];
    if (any) { memcpy(c, a, n); for (int i = 0; i < n; ++i) if (any >> i / wide & 1) c[i] = b[i]; a = c; }
    if (!memcmp(a, b, n)) return 1;
    for (int i = 0; i < n; i += lane ? lane / 8 : n) {
        if (lane == 32) { float x, y; memcpy(&x, a + i, 4), memcpy(&y, b + i, 4); if (memcmp(a + i, b + i, lane / 8) && !(isnan(x) && isnan(y)) && !(zero && x == 0 && y == 0)) return 0; }
        else if (lane == 64) { double x, y; memcpy(&x, a + i, 8), memcpy(&y, b + i, 8); if (memcmp(a + i, b + i, lane / 8) && !(isnan(x) && isnan(y)) && !(zero && x == 0 && y == 0)) return 0; }
        else return 0;
    }
    return 1;
}
static void go(void *f, int n, unsigned char (*v)[512], unsigned char *o) {
    u a[9]; for (int i = 0; i < n; ++i) a[i] = (u)v[i]; a[n] = (u)o;
    if (n == 1) ((void (*)(u, u))f)(a[0], a[1]); else if (n == 2) ((void (*)(u, u, u))f)(a[0], a[1], a[2]); else ((void (*)(u, u, u, u))f)(a[0], a[1], a[2], a[3]);
}
int main(int c, char **v) {
    FILE *f = fopen(v[1], "rb"); int rounds = atoi(v[2]);
    for (unsigned i = 0; i < sizeof t / sizeof *t; ++i) for (int r = 0, told = 0; r < rounds; ++r) {
        if (fread(in, 512, t[i].args, f) != (size_t)t[i].args) return 2;
        memcpy(A, in, sizeof in), memcpy(B, in, sizeof in), memset(oa, 7, 512), memset(ob, 7, 512);
        go(t[i].a, t[i].args, A, oa), go(t[i].b, t[i].args, B, ob);
        if (!told && (!same(oa, ob, t[i].out, t[i].lane, t[i].any, t[i].wide, t[i].zero) || memcmp(A, B, sizeof A))) {
            told = 1, printf("%u", i);
            for (int k = 0; k < 16; ++k) printf(" %02x%02x%02x%02x/%02x%02x%02x%02x", oa[4*k+3], oa[4*k+2], oa[4*k+1], oa[4*k], ob[4*k+3], ob[4*k+2], ob[4*k+1], ob[4*k]);
            puts("");
        }
    }
}
''')
    blood.run(['clang-18', '-O1', '-w', 'check.c', 'ref.o', 'whole.o', *objects, f'{blood.HERE}/runtime.c', '-lm', '-lpthread', '-o', 'check'], WORK)
    bad = [l.split(' ', 1) for l in blood.run(['./check', 'numbers', str(rounds)], WORK).splitlines()]
    print(f'{len(tested)} kinds, {len(bad)} differ')
    for i, what in bad[:40]:
        k = tested[int(i)][0]
        print('DIFFERS', k[0], k[1], *k[2], 'align', k[3], *k[4], '\n   Blood/LLVM', what[:18 * 8])
    count = {}
    for o in (*objects, 'ref.o', 'whole.o'):
        for part in blood.run(['objdump', '-d', '--no-show-raw-insn', o], WORK).split('\n\n'):
            if m := re.search(r'<(pxf99|ref)(\d+)>:\n', part):
                count[m[1], int(m[2])] = len(re.findall(r'^ +[0-9a-f]+:\t(?!nop|int3|ret|push|pop|xchg)', part[m.end():], re.M))
    cost = []
    for i, (kind, uses) in enumerate(tested):
        a, b = count.get(('pxf99', i), 0), count.get(('ref', i), 0)
        if a > b + 2:
            cost.append(((a - b) * uses, uses, a, b, kind))
    print(f'{len(cost)} need more instructions. How often in the streams, instructions in Blood and in LLVM:')
    for _, uses, a, b, k in sorted(cost, reverse=True)[:60]:
        print(f'{uses:7} {a:4} {b:4} ', k[0], k[1], *k[2], 'align', k[3], *k[4])


if __name__ == '__main__':
    main()
