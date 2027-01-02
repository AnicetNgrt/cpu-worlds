#!/usr/bin/env python3
"""write.py OUT [UNIT...]   turns the streams of ports/translate into Rattle source.

Each function becomes one Rattle function with real loops and blocks, and vectors stay vectors. Functions that are the same
in several units are written once. A unit becomes crates UNIT_NAME that compile independently, each with a crate UNIT_NAME_d that
declares what others call. Nothing in them comes from a running number, so a change reaches few of them. See README.md."""
import collections, concurrent.futures, functools, hashlib, itertools, json, math, multiprocessing, os, pickle, re, struct, subprocess, sys, threading

sys.path.append(f'{os.path.dirname(os.path.dirname(os.path.abspath(__file__)))}/translate')
import by_hand
import registers, shorter

UNITS = os.path.expanduser(os.environ.get('CPUW_TRANSLATE', '~/cpuw-translate')) + '/units'
WHOLE = 'floor', 'ceil', 'ftrunc', 'rint', 'round', 'sitofp', 'uitofp'
KEEPS_WHOLE = 'copy', 'extract', 'fadd', 'fsub', 'fmul', 'fneg', 'fabs', 'select', 'splat'
CASTS = {'trunc', 'zext', 'sext', 'fptrunc', 'fpext', 'uitofp', 'sitofp', 'fptoui', 'fptosi', 'ptrtoint', 'inttoptr', 'bitcast', 'fptosi.x86', 'fptosi.sat', 'fptoui.sat', 'mask'}
INT = {'i8': 'u8', 'i16': 'u16', 'i32': 'u32', 'i64': 'u64', 'p': 'u64'}
BITS = {'i1': 1, 'i8': 8, 'i16': 16, 'i32': 32, 'i64': 64, 'p': 64, 'f32': 32, 'f64': 64}
# What works on each lane alone. Vectors of 16 lanes are two of 8 here, so these are done for each half.
EACH = CASTS - {'bitcast', 'mask'} | {
    'add', 'sub', 'mul', 'and', 'or', 'xor', 'shl', 'lshr', 'ashr', 'udiv', 'urem', 'sdiv', 'srem', 'fadd', 'fsub', 'fmul', 'fdiv', 'frem', 'fneg', 'fabs', 'sqrt', 'fma', 'floor', 'ceil', 'ftrunc',
    'rint', 'round', 'copysign', 'minnum', 'maxnum', 'smin', 'smax', 'umin', 'umax', 'uadd.sat', 'usub.sat', 'sadd.sat', 'ssub.sat', 'ctlz', 'cttz', 'ctpop', 'bswap', 'bitreverse', 'fshl', 'fshr',
    'select', 'splat', 'copy', 'load', 'store', 'mload', 'mstore', 'gather', 'lookup', 'scatter', 'scalef', 'ptradd'}
PART = 12000  # operations in one crate, more or less
PLACES = 64  # units that a table has room for


@functools.lru_cache(None)
def parts(t):
    """(lanes, scalar), 0 lanes for a scalar"""
    if t[0] != 'v':
        return 0, t
    m = re.match(r'v(\d+)(\w+)', t)
    return int(m[1]), m[2]


def many(a):
    """The bits of a constant's lanes, or the one for all of them"""
    return a[2] if isinstance(a[2], list) else [a[2]]


def usual(n):
    """How wide a mask's lanes are if nothing says it."""
    return {2: 64, 4: 32, 8: 32, 16: 32, 32: 16, 64: 8}[n]


def rust(t, wide=None):
    n, e = parts(t)
    if not n:
        return 'bool' if e == 'i1' else INT.get(e, e)
    return f'Mask<i{wide or usual(n)}, {n}>' if e == 'i1' else f'Simd<{INT.get(e, e)}, {n}>'


def across(t):
    """Its type in a call to or from C"""
    return 'u8' if t == 'i1' else rust(t)


class Function:
    def __init__(self, f):
        self.f, self.name, self.types, self.nargs = f, f['name'], f['types'], f['nargs']
        self.blocks = {b['id']: b for b in f['blocks']}
        self.first = f['blocks'][0]['id']
        self.base = self.name[3:-5]
        self.out, self.half = [], None  # half: 0 or 1 while the text for one half of 16 lanes is made
        for b in f['blocks']:
            for op in b['ops']:
                op['to'] = op.pop('dsts', None) or ([op['dst']] if op.get('dst', -1) >= 0 else [])
        self.turns()
        self.graph()
        self.chains()
        self.lookups()
        self.tests()
        self.ranges()
        self.masks()
        self.addresses()
        self.where()

    def turns(self):
        """The sine and the cosine of one number come from one call, as g++ does it."""
        for b in self.blocks.values():
            made = {}
            for op in b['ops']:
                what = op.get('symbol')
                if op['op'] == 'call' and what in ('sin', 'cos', 'sinf', 'cosf') and len(op['to']) == 1 and self.types[op['to'][0]] == ('f32' if what[3:] else 'f64'):
                    pair = made.setdefault(what[3:] + str(op['args']), {})
                    pair.setdefault(what[:3], op)
                    if len(pair) == 2:
                        first = next(iter(pair.values()))
                        first.update(op='sincos', to=pair['sin']['to'] + pair['cos']['to'])
                        op['op'] = 'gone'
                        made.pop(what[3:] + str(op['args']))
            b['ops'] = [op for op in b['ops'] if op['op'] != 'gone']

    # ---- The shape of the code: dominators and loops
    def graph(self):
        self.next = {n: [e['to'] for e in self.edges(b['term'])] for n, b in self.blocks.items()}
        seen, order, stack = {self.first}, [], [(self.first, iter(self.next[self.first]))]
        while stack:
            b, it = stack[-1]
            for t in it:
                if t not in seen:
                    seen.add(t)
                    stack.append((t, iter(self.next[t])))
                    break
            else:
                order.append(b)
                stack.pop()
        order.reverse()
        self.order = order
        self.rank = rank = {b: i for i, b in enumerate(order)}
        before = {b: [] for b in order}
        for b in order:
            for t in self.next[b]:
                before[t].append(b)
        up = {self.first: self.first}
        changed = True
        while changed:
            changed = False
            for b in order[1:]:
                new = None
                for q in before[b]:
                    if q in up:
                        if new is None:
                            new = q
                        else:
                            a = q
                            while a != new:
                                while rank[a] > rank[new]:
                                    a = up[a]
                                while rank[new] > rank[a]:
                                    new = up[new]
                if up.get(b) != new:
                    up[b] = new
                    changed = True
        self.kids = collections.defaultdict(list)
        for b in order[1:]:
            self.kids[up[b]].append(b)
        # Numbers of a walk over the tree tell in one step who dominates whom.
        first, last, n, stack = {}, {}, 0, [(self.first, False)]
        while stack:
            b, done = stack.pop()
            if done:
                last[b] = n
                continue
            first[b] = n
            n += 1
            stack.append((b, True))
            stack += [(k, False) for k in self.kids[b]]
        rules = lambda a, b: first[a] <= first[b] < last[a]
        self.loops, self.tangled = {}, False
        for b in order:
            for t in self.next[b]:
                if rank[t] <= rank[b]:
                    if not rules(t, b):
                        self.tangled = True
                        continue
                    body = self.loops.setdefault(t, {t})
                    work = [b]
                    while work:
                        x = work.pop()
                        if x not in body:
                            body.add(x)
                            work += before[x]
        self.inloop = set().union(*self.loops.values()) if self.loops else set()
        forward = collections.Counter(t for b in order for t in self.next[b] if rank[t] > rank[b])
        self.joins = {b for b in order if forward[b] > 1}

    @staticmethod
    def edges(end):
        return ([end['edge']] if end['op'] == 'br' else [end['yes'], end['no']] if end['op'] == 'cbr'
                else [e for _, e in end['cases']] + [end['default']] if end['op'] == 'switch' else [])

    def chains(self):
        """Lanes that are inserted one after the other into the same vector become one step."""
        reads = self.reads = collections.Counter()
        for b in self.blocks.values():
            for a in [a for op in b['ops'] for a in op['args']] + self.last(b['term']):
                if a[0] == 'r':
                    reads[a[1]] += 1
        for b in self.blocks.values():
            made = {}
            for op in b['ops']:
                if op['op'] == 'insert' and op['args'][2][0] == 'k' and 'i1' not in self.types[op['to'][0]]:
                    base, x, i = op['args']
                    n = parts(self.types[op['to'][0]])[0] or 1
                    before = made.get(base[1]) if base[0] == 'r' and reads[base[1]] == 1 else None
                    op.update(op='lanes', args=[base, x], of=n, lanes={int(i[2]) % n: x})
                    if before:
                        op['lanes'] = {**before['lanes'], **op['lanes']}
                        op['args'] = [before['args'][0], *op['lanes'].values()]
                        before['op'] = 'gone'
                    made[op['to'][0]] = op
            b['ops'] = [op for op in b['ops'] if op['op'] != 'gone']

    def lookups(self):
        """A read at base + size * index in each lane keeps its index of 32 bits: addresses in lanes are four times as wide."""
        made = {op['to'][0]: op for b in self.blocks.values() for op in b['ops'] if len(op['to']) == 1}
        by = lambda a, *names: made[a[1]] if a[0] == 'r' and a[1] in made and made[a[1]]['op'] in names else None
        self.whole = set()  # floats without a fraction, so that nothing has to round them again before they become integers
        for op in (op for b in self.order for op in self.blocks[b]['ops']):
            if op['op'] in WHOLE or op['op'] in KEEPS_WHOLE and all(map(self.is_whole, op['args'][op['op'] == 'select':][:1 if op['op'] == 'extract' else None])):
                self.whole.update(op['to'])
        for op in made.values():
            if op['op'] in ('permute', 'permute2'):
                self.permute(op, made)
            if op['op'] != 'gather' or op['args'][1][0] != 'k' or not all(int(b) & 1 for b in many(op['args'][1])):
                continue
            n, e = parts(self.types[op['to'][0]])
            at = by(op['args'][0], 'ptradd')
            base, off = (by(at['args'][0], 'splat'), at['args'][1]) if at else (None, None)
            if not base or n not in (8, 16) or BITS[e] < 32:
                continue
            size, scaled = 1, by(off, 'mul', 'shl')
            if scaled and scaled['args'][1][0] == 'k' and len(set(many(scaled['args'][1]))) == 1:
                k = int(many(scaled['args'][1])[0])
                size, off = k if scaled['op'] == 'mul' else 1 << k, scaled['args'][0]
            index = by(off, 'sext')
            if index and parts(self.types[index['args'][0][1]] if index['args'][0][0] == 'r' else '')[1:] == ('i32',):
                op.update(op='lookup', args=[base['args'][0], index['args'][0]], size=size % (1 << 64))

    def permute(self, op, made):
        """Lanes chosen by an index: by one that never changes, or by one that has only two values, which a mask decides"""
        *tables, i = op['args']
        n, e = parts(self.types[op['to'][0]])
        if i[0] == 'k':
            lanes = many(i) * n if len(many(i)) == 1 else many(i)
            op.update(op='shuffle', args=(tables * 2)[:2], mask=[int(k) & (len(tables) * n - 1) for k in lanes])
            return
        steps = []
        while i[0] == 'r' and i[1] in made and made[i[1]]['op'] in ('or', 'add', 'copy') and made[i[1]]['args'][-1][0] == 'k' * (made[i[1]]['op'] != 'copy') + 'r' * (made[i[1]]['op'] == 'copy'):
            if made[i[1]]['op'] != 'copy':
                steps.append((made[i[1]]['op'], made[i[1]]['args'][1]))
            i = made[i[1]]['args'][0]
        two = made[i[1]] if i[0] == 'r' and i[1] in made else {'op': ''}
        if n == 16 and BITS[e] == 32 and two['op'] == 'select' and all(a[0] == 'k' and len(set(many(a))) == 1 for a in two['args'][1:] + [k for _, k in steps]):
            ks = [int(many(a)[0]) for a in two['args'][1:]]
            for how, k in reversed(steps):
                ks = [x | int(many(k)[0]) if how == 'or' else x + int(many(k)[0]) for x in ks]
            op.update(op='either', args=[two['args'][0], *tables], lanes=[k & (16 * len(tables) - 1) for k in ks])

    def ranges(self):
        """Between which two numbers each register of 32 bits stays, where that is known. A float with a range is a number.
        In a narrow range px.rt turns whole numbers into floats and back by one sum and one difference."""
        known, compared, whole = {}, {}, (-1 << 31, (1 << 31) - 1)
        exact = lambda t: struct.unpack('<f', struct.pack('<I', int(t)))[0]
        def of(a, one=lambda lo, hi: (lo, hi)):
            if a[0] == 'k':
                e = parts(a[1])[1]
                if e not in ('i32', 'f32'):
                    return None
                bits = [exact(b) if e == 'f32' else (int(b) + (1 << 31)) % (1 << 32) - (1 << 31) for b in many(a)]
                return None if any(b != b for b in bits) else (min(bits), max(bits))
            return known.get(a[1]) or (whole if a[0] == 'r' and parts(self.types[a[1]])[1] == 'i32' else None)

        def ints(c, a, b):
            (al, ah), (bl, bh) = a, b
            if c in ('add', 'sub', 'mul'):
                ends = [al + bl, ah + bh] if c == 'add' else [al - bh, ah - bl] if c == 'sub' else [x * y for x in a for y in b]
            elif c == 'and':
                ends = [0, min(x for x in (ah if al >= 0 else None, bh if bl >= 0 else None) if x is not None)] if al >= 0 or bl >= 0 else whole
            elif c in ('or', 'xor'):
                ends = [0, (1 << max(ah, bh).bit_length()) - 1] if al >= 0 and bl >= 0 else whole
            elif bl != bh or not 0 <= bl < 32:
                return whole
            elif c == 'shl':
                ends = [al << bl, ah << bl]
            else:
                ends = [al >> bl, ah >> bl] if c == 'ashr' or al >= 0 else [0, (1 << 32 - bl) - 1]
            return (min(ends), max(ends)) if min(ends) >= whole[0] and max(ends) <= whole[1] else whole

        def floats(c, *of):
            if None in of:
                return None
            a, b = of[0], of[1] if len(of) > 1 else None
            if c == 'fma':
                a, b, c = floats('fmul', a, b), of[2], 'fadd'
                if not a:
                    return None
            ends = [a[0] + b[0], a[1] + b[1]] if c == 'fadd' else [a[0] - b[1], a[1] - b[0]] if c == 'fsub' else [x * y for x in a for y in b]
            if any(abs(x) > 1e30 or x != x for x in ends):
                return None
            slack = max(map(abs, ends)) * 2 ** -22 + 1e-40  # the rounding of the sum itself
            return min(ends) - slack, max(ends) + slack

        def limited(how, a, b, yes, no):
            """What a selection of the two that were compared gives. All that is not a number fails the test, and with `u` passes it."""
            if how[0] not in 'ou' or how[1:] not in ('lt', 'le', 'gt', 'ge') or {str(yes), str(no)} != {str(a), str(b)}:
                return None
            if yes == b:  # b < a ? b : a
                how = how[0] + {'l': 'g', 'g': 'l'}[how[1]] + how[2]
            sure, other = of(no if how[0] == 'o' else yes), of(yes if how[0] == 'o' else no) or (-math.inf, math.inf)
            if not sure:
                return None
            return (min(sure[0], other[0]), sure[1]) if how[1] == 'l' else (sure[0], max(sure[1], other[1]))

        def result(op, c, args):
            e = parts(self.types[op['to'][0]])[1]
            if e == 'i1' and c[:5] == 'fcmp.':
                compared[op['to'][0]] = c[5:], *args
            if e not in ('i32', 'f32') or c in ('call', 'calli'):
                return None
            if c == 'select':
                if e == 'f32' and args[0][0] == 'r' and args[0][1] in compared:
                    found = limited(*compared[args[0][1]], *args[1:])
                    if found:
                        return found
                a, b = map(of, args[1:])
                return (min(a[0], b[0]), max(a[1], b[1])) if a and b else None
            if c in ('copy', 'splat') or c == 'extract' and args[1][0] == 'k':
                return of(args[0])
            if c == 'shuffle':
                a, b = map(of, args[:2])
                a, b = (x if any(i >= 0 and i // max(parts(self.kind(args[0]))[0], 1) == k for i in op['mask']) else None for k, x in enumerate((a, b)))
                both = [x for x in (a, b) if x]
                return None if len(both) < len({i // max(parts(self.kind(args[0]))[0], 1) for i in op['mask'] if i >= 0}) else (min(x[0] for x in both), max(x[1] for x in both))
            if e == 'i32':
                if c in ('add', 'sub', 'mul', 'and', 'or', 'xor', 'shl', 'lshr', 'ashr'):
                    return ints(c, *map(of, args))
                if c in ('zext', 'sext'):
                    bits = BITS[parts(self.kind(args[0]))[1]]
                    return (0, (1 << bits) - 1) if c == 'zext' else (-1 << bits - 1, (1 << bits - 1) - 1)
                if c in ('smin', 'smax'):
                    pick = min if c == 'smin' else max
                    a, b = map(of, args)
                    return pick(a[0], b[0]), pick(a[1], b[1])
                if c == 'fptosi.x86' and parts(self.kind(args[0]))[1] == 'f32':
                    a = of(args[0])
                    return (int(a[0]), int(a[1])) if a and max(map(abs, a)) < 2e9 else None
                return None
            if c in ('fadd', 'fsub', 'fmul', 'fma'):
                return floats(c, *map(of, args))
            a = of(args[0]) if args else None
            if c in ('sitofp', 'uitofp') and parts(self.kind(args[0]))[1] == 'i32' and a:
                return (float(a[0]) - abs(a[0]) * 2 ** -22, float(a[1]) + abs(a[1]) * 2 ** -22) if c == 'sitofp' or a[0] >= 0 else None
            if a and c in ('floor', 'ceil', 'ftrunc', 'rint') and max(map(abs, a)) < 1e30:
                return math.floor(a[0]), math.ceil(a[1])
            return (-a[1], -a[0]) if a and c == 'fneg' else (0, max(map(abs, a))) if a and c == 'fabs' else (0, math.sqrt(a[1]) * 1.000001 + 1e-20) if a and c == 'sqrt' and 0 <= a[0] and a[1] < 1e30 else None
        self.near = set()  # conversions whose input is a whole number of at most 22 bits and a sign
        for op in (op for b in self.order for op in self.blocks[b]['ops']):
            if len(op['to']) != 1:
                continue
            found = result(op, op['op'], op['args'])
            if found:
                known[op['to'][0]] = found
            if op['op'] in ('sitofp', 'uitofp', 'fptosi.x86') and {parts(self.kind(op['args'][0]))[1], parts(self.types[op['to'][0]])[1]} == {'i32', 'f32'}:
                a = of(op['args'][0])
                if a and max(map(abs, a)) <= 1 << 22 and (op['op'] != 'uitofp' or a[0] >= 0):
                    self.near.add(op['to'][0])

    def tests(self):
        """Whether none or all of 16 lanes are set is seen from both halves joined, without a number of 16 bits in between."""
        readers, made = collections.defaultdict(list), {}
        for b in self.blocks.values():
            for op in b['ops']:
                if op['op'] == 'bitcast' and self.kind(op['args'][0]) == 'v16i1' and self.types[op['to'][0]] == 'i16':
                    made[op['to'][0]] = op['args'][0]
                for a in op['args']:
                    readers[a[1] if a[0] == 'r' else None].append(op)
            for a in self.last(b['term']):
                readers[a[1] if a[0] == 'r' else None].append(None)
        for r, mask in made.items():
            if all(op and op['op'] in ('icmp.eq', 'icmp.ne') and op['args'][1][0] == 'k' and int(op['args'][1][2]) & 65535 in (0, 65535) for op in readers[r]):
                for op in readers[r]:
                    op.update(op=op['op'].replace('icmp', 'all' if int(op['args'][1][2]) & 1 else 'none'), args=[mask])

    def last(self, end):
        """What the end of a block reads"""
        return end.get('args', []) + ([end['cond']] if 'cond' in end else []) + [a for e in self.edges(end) for _, a in e['copies']]

    def is_whole(self, a):
        if a[0] != 'k':
            return a[0] == 'r' and a[1] in self.whole
        code = {'f32': '<If', 'f64': '<Qd'}.get(parts(a[1])[1])
        return bool(code) and all(struct.unpack('<' + code[2], struct.pack(code[:2], int(b)))[0] % 1 == 0 for b in many(a))

    # ---- How wide the lanes of each mask are
    def masks(self):
        self.wide, self.compared = {}, {}
        self.wide.update((r, usual(parts(t)[0])) for r, t in enumerate(self.types[:self.nargs]) if t[0] == 'v' and t.endswith('i1'))
        for b in self.order:
            for op in self.blocks[b]['ops']:
                for d in op['to']:
                    n, e = parts(self.types[d])
                    if not n or e != 'i1':
                        continue
                    if op['op'][:5] in ('icmp.', 'fcmp.'):
                        self.compared[d] = op['args']
                        w = max(8, BITS[parts(self.kind(op['args'][0]))[1]])
                        if w == 8 and parts(self.kind(op['args'][0]))[1] == 'i1':
                            w = self.wide.get(op['args'][0][1], usual(n)) if op['args'][0][0] == 'r' else usual(n)
                    elif op['op'] in ('and', 'or', 'xor', 'copy', 'select', 'shuffle', 'insert', 'permute', 'permute2'):
                        w = next((self.wide[a[1]] for a in op['args'] if a[0] == 'r' and a[1] in self.wide), usual(n))
                    else:
                        w = usual(n)
                    self.wide[d] = w
        for b in self.order:
            for e in self.edges(self.blocks[b]['term']):
                for d, a in e['copies']:
                    n, s = parts(self.types[d])
                    if n and s == 'i1' and d not in self.wide:
                        self.wide[d] = self.wide.get(a[1], usual(n)) if a[0] == 'r' else usual(n)

    # ---- Which values are used only in the block that makes them
    def addresses(self):
        """All frames share one room: each of its own would be aligned at run time and hold a register. A place in it, and any other
        address at a fixed distance, is written where it is used. It costs nothing there, but kept in a variable it takes a register."""
        ops = [op for b in self.order for op in self.blocks[b]['ops']]
        size, frames, self.sums = 0, [op for op in ops if op['op'] == 'frame'], {}
        for op in sorted(frames, key=lambda op: op['bytes']):
            n = max(op['align'], 8)
            size = -(-size // n) * n
            self.sums[op['to'][0]] = 'room', size
            size += op['bytes']
        self.room = frames and (size, max(op['align'] for op in frames))
        change = {d for b in self.order for e in self.edges(self.blocks[b]['term']) for d, _ in e['copies']}
        rest = {op['to'][0]: op['args'] for op in ops if op['op'] == 'ptradd' and op['args'][0][0] == 'r' and op['args'][1][1] == 'i64' and self.types[op['to'][0]] == 'p' and op['args'][0][1] not in change}
        def sum(r):
            if r not in self.sums and r in rest:
                (_, base), by = rest[r]
                at, more = sum(base) or (f'r{base}', 0)
                self.sums[r] = at, (more + int(by[2])) % (1 << 64)
            return self.sums.get(r)
        for r in rest:
            sum(r)

    def where(self):
        home, outside, self.used, self.deep = {r: self.first for r in range(self.nargs)}, set(), {}, set()

        def read(a, b):
            if a[0] == 'r' and a[1] in self.sums:
                at = self.sums[a[1]][0]
                if at != 'room':
                    read(['r', int(at[1:])], b)
            elif a[0] == 'r':
                if home.get(a[1], b) != b or a[1] not in home:
                    outside.add(a[1])
            elif a[0] == 'g':
                self.used.setdefault(a[1], len(self.used))
                if b in self.inloop:
                    self.deep.add(a[1])
        for b in self.order:
            for op in self.blocks[b]['ops']:
                for d in op['to']:
                    home[d] = b
        for b in self.order:
            block = self.blocks[b]
            for op in block['ops']:
                for a in op['args']:
                    read(a, b)
            end = block['term']
            for a in end.get('args', []) + ([end['cond']] if 'cond' in end else []):
                read(a, b)
            for e in self.edges(end):
                for d, a in e['copies']:
                    read(a, b)
                    outside.add(d)
        self.outside = {r for r in outside if r >= self.nargs}
        if self.tangled:
            self.outside = {r for r in range(self.nargs, len(self.types)) if r in home or r in outside}

    def kind(self, a):
        t = self.types[a[1]] if a[0] == 'r' else 'p' if a[0] == 'g' else a[1]
        return t if self.half is None or t[:3] != 'v16' else 'v8' + t[3:]

    def type(self, r):
        return rust(self.kind(['r', r]), self.wide.get(r))

    def halved(self, r):
        return self.types[r][:3] == 'v16'

    # ---- Values
    @staticmethod
    def number(t, bits):
        if t == 'i1':
            return 'true' if int(bits) & 1 else 'false'
        if t in ('f32', 'f64'):
            return f'{t}::from_bits({int(bits)}u{BITS[t]})'
        return f'{int(bits)}{INT[t]}'

    def value(self, a, wide=None):
        """The text of an operand. wide: how wide a mask's lanes have to be."""
        if a[0] == 'g':
            return f'g{self.used[a[1]]}' if a[1] in self.top else f'@d{a[1]}@'
        n, e = parts(self.kind(a))
        if a[0] == 'r':
            if a[1] in self.sums:
                base, more = self.sums[a[1]]
                return f'{base}.wrapping_add({more}u64)'
            if not self.halved(a[1]):
                r = f'r{a[1]}'
            elif self.half is not None:
                r = f'r{a[1]}{"ab"[self.half]}'
            elif e == 'i1':
                r = f'bc::<_, Mask<i{self.wide[a[1]]}, 16>>(cat(r{a[1]}a.to_simd(), r{a[1]}b.to_simd()))'
            else:
                r = f'cat(r{a[1]}a, r{a[1]}b)'
            if n and e == 'i1' and wide and self.wide[a[1]] != wide:
                return f'bc::<_, Mask<i{wide}, {n}>>({r}.to_simd().cast::<i{wide}>())'
            return r
        bits = many(a)
        if self.half is not None and len(bits) == 16:
            bits = bits[8 * self.half:][:8]
            if len(set(bits)) == 1:
                bits = bits[:1]
        if not n:
            return self.number(e, bits[0])
        if e == 'i1':
            w = wide or usual(n)
            word = sum((int(x) & 1) << i for i, x in enumerate(bits)) if len(bits) > 1 else (1 << n) - 1 if int(bits[0]) & 1 else 0
            return f'Mask::<i{w}, {n}>::splat({"true" if word else "false"})' if word in (0, (1 << n) - 1) else f'Mask::<i{w}, {n}>::from_bitmask({word}u64)'
        if len(bits) == 1:
            return f'sp::<{INT.get(e, e)}, {n}>({self.number(e, bits[0])})'
        if e in ('f32', 'f64'):
            return f'bc::<_, Simd<{e}, {n}>>(av([' + ', '.join(f'{x}u{BITS[e]}' for x in bits) + ']))'
        return 'av([' + ', '.join(self.number(e, x) for x in bits) + '])'

    def signed(self, a):
        n, e = parts(self.kind(a))
        i = f'i{BITS[e]}'
        return f'bc::<_, Simd<{i}, {n}>>({self.value(a)})' if n else f'({self.value(a)} as {i})'

    # ---- Operations
    def operation(self, op):
        """The text of what an operation gives."""
        c, args = op['op'], op['args']
        d = op['to'][0] if op['to'] else None
        t = self.kind(['r', d]) if d is not None else None
        n, e = parts(t) if t else (0, '')
        w = self.wide.get(d)
        v = lambda i: self.value(args[i], w if parts(self.kind(args[i]))[1] == 'i1' else None)
        u = INT.get(e, e)
        if self.half == 1 and c in ('load', 'store', 'mload', 'mstore'):  # further by 8 lanes
            m, f = parts(t or self.kind(args[-1]))
            at = f'{self.value(args[0])}.wrapping_add({8 * max(8, BITS[f]) // 8}u64)'
            v = lambda i, v=v: v(i) if i else at
        if c == 'load':
            if e == 'i1' and n:  # in memory each lane is a byte
                return f'bc::<_, Mask<i{w}, {n}>>(ld::<Simd<u8, {n}>>({v(0)}).cast::<i{w}>().simd_ne(sp(0)))'
            return f'ldb({v(0)})' if t == 'i1' else f'ld::<{rust(t)}>({v(0)})'
        if c == 'store':
            m, f = parts(self.kind(args[1]))
            if f == 'i1' and m:
                return f'st::<Simd<u8, {m}>>({v(0)}, ({v(1)}.to_simd() & sp(1)).cast::<u8>())'
            return f'stb({v(0)}, {v(1)})' if f == 'i1' else f'st::<{rust(self.kind(args[1]))}>({v(0)}, {v(1)})'
        if c == 'copy':
            return v(0)
        if c == 'sincos':
            return f'sine_cosine{"_f32" if self.kind(args[0]) == "f32" else ""}({v(0)})'
        if c in ('call', 'calli'):
            return f"@c{op['name']}@(" + ', '.join(self.value(a, usual(m) if m and f == 'i1' else None) for a in args for m, f in [parts(self.kind(a))]) + ')'
        if c == 'ptradd':
            return f'({v(0)} + {v(1)})' if n else f'{v(0)}.wrapping_add({v(1)})'
        if e == 'i1' and c in ('add', 'sub', 'mul', 'and', 'or', 'xor'):
            if c == 'xor' and args[1][0] == 'k' and all(int(x) & 1 for x in many(args[1])):
                return f'!{v(0)}'
            return f'({v(0)} {dict(add="^", sub="^", mul="&", xor="^").get(c, "&" if c == "and" else "|")} {v(1)})'
        if c == 'mul' and n and e == 'i64' and args[1][0] == 'k' and len(set(many(args[1]))) == 1 and bin(int(many(args[1])[0])).count('1') == 1:
            return f'({v(0)} << sp({int(many(args[1])[0]).bit_length() - 1}u64))'
        if c in ('add', 'sub', 'mul'):
            return f'({v(0)} {dict(add="+", sub="-", mul="*")[c]} {v(1)})' if n else f'{v(0)}.wrapping_{c}({v(1)})'
        if c in ('and', 'or', 'xor'):
            return f'({v(0)} {dict(zip(("and", "or", "xor"), "&|^"))[c]} {v(1)})'
        if c == 'fmul' and args[0][0] == 'r' and args[1][0] == 'k' and {int(x) for x in many(args[1])} == {2 << 29 if e == 'f32' else 2 << 61}:
            return f'({v(0)} + {v(0)})'
        if c in ('fadd', 'fsub', 'fmul', 'fdiv') or (c == 'frem' and not n):
            return f'({v(0)} {dict(fadd="+", fsub="-", fmul="*", fdiv="/", frem="%")[c]} {v(1)})'
        if c == 'fneg':
            return f'(-{v(0)})'
        if c in ('shl', 'lshr', 'ashr'):
            if n:
                if c == 'ashr':
                    return f'bc::<_, {rust(t)}>({self.signed(args[0])} >> {self.signed(args[1])})'
                return f'({v(0)} {"<<" if c == "shl" else ">>"} {v(1)})'
            if c == 'ashr':
                return f'({self.signed(args[0])}.wrapping_shr({v(1)} as u32) as {u})'
            return f'{v(0)}.wrapping_{"shl" if c == "shl" else "shr"}({v(1)} as u32)'
        if c in ('udiv', 'urem', 'sdiv', 'srem') and not n:
            if args[1][0] != 'k' or int(args[1][2]) == 0:
                return f'{c}_{e}({v(0)}, {v(1)})'
            if c[0] == 's':
                return f'({self.signed(args[0])}.wrapping_{c[1:]}({self.signed(args[1])}) as {u})'
            return f'{v(0)}.wrapping_{c[1:]}({v(1)})'
        if c in ('udiv', 'urem', 'sdiv', 'srem', 'frem'):
            one = 'a[{k}] % b[{k}]' if c == 'frem' else f'{c}_{e}(a[{{k}}], b[{{k}}])'
            return f'{{ let a = {v(0)}.to_array(); let b = {v(1)}.to_array(); av([' + ', '.join(one.format(k=k) for k in range(n)) + ']) }'
        if c[:5] in ('icmp.', 'fcmp.'):
            return self.compare(c, args, w)
        if c[:4] in ('none', 'all.'):
            a, b = self.each(lambda: v(0))
            return f'(({a} {"|" if c[0] == "n" else "&"} {b}).to_bitmask() {"==" if c[-2:] == "eq" else "!="} {0 if c[0] == "n" else 255}u64)'
        if c == 'select':
            return self.select(args, t, n, e, w)
        if c == 'splat':
            return f'Mask::<i{w}, {n}>::splat({v(0)})' if e == 'i1' else f'sp::<{u}, {n}>({v(0)})'
        if c == 'extract':
            m, _ = parts(self.kind(args[0]))
            if not m:  # one lane is no vector
                return v(0)
            if m == 16 and args[1][0] == 'k':
                i = int(args[1][2]) % 16
                self.half = i // 8
                text = self.operation({**op, 'args': [args[0], ['k', 'i64', str(i % 8)]]})
                self.half = None
                return text
            at = f'{int(args[1][2]) % m}usize' if args[1][0] == 'k' else f'{self.value(args[1])} as usize'
            x = self.value(args[0])
            return f'(({x}.to_bitmask() >> (({at}) & {m - 1}usize)) & 1u64 != 0u64)' if e == 'i1' else f'ex({x}, {at})'
        if c == 'lanes':
            return self.lanes(op, n, 0) if n else self.value(op['lanes'][0])
        if c == 'insert':
            at = f'{int(args[2][2]) % n}usize' if args[2][0] == 'k' else f'{self.value(args[2])} as usize'
            if e == 'i1':
                return f'{{ let k = (({at}) & {n - 1}usize) as u32; Mask::<i{w}, {n}>::from_bitmask(({v(0)}.to_bitmask() & !(1u64 << k)) | (({self.value(args[1])} as u64) << k)) }}'
            if args[2][0] != 'k' and BITS[e] in (32, 64):  # by way of the stack, the vector would be read back before the new lane has reached the memory
                k = f'u{BITS[e]}'
                ramp = ', '.join(f'{i}{k}' for i in range(n))
                return f'Simd::<{k}, {n}>::from_array([{ramp}]).simd_eq(sp::<{k}, {n}>({self.value(args[2])} as {k} & {n - 1}{k})).select(sp::<{u}, {n}>({self.value(args[1])}), {v(0)})'
            return f'ins({v(0)}, {self.value(args[1])}, {at})'
        if c == 'shuffle' and 16 in (n, parts(self.kind(args[0]))[0]):
            return self.mixed(op, w, op['mask'])
        if c == 'shuffle':
            m, _ = parts(self.kind(args[0]))
            if not m or not n:
                lane = lambda i: self.value(args[max(i, 0) // max(m, 1)]) if not m else f'ex({self.value(args[max(i, 0) // m])}, {max(i, 0) % m}usize)'
                text = ', '.join(map(lane, op['mask']))
                return text if not n else f'Mask::<i{w}, {n}>::from_array([{text}])' if e == 'i1' else f'av([{text}])'
            last, mask = -1, []
            for i in op['mask']:  # a lane that nobody reads follows the one before it
                last = i if i >= 0 else (last + 1) % (2 * m)
                mask.append(last)
            text = '[' + ', '.join(f'{i}usize' for i in mask) + ']'
            if e == 'i1':
                return f'bc::<_, {self.type(d)}>({v(0)}.to_simd().shuffle({v(1)}.to_simd(), {text}))'
            if all(i < m for i in mask):
                return f'{v(0)}.swizzle({text})'
            return f'{v(0)}.shuffle({v(1)}, {text})'
        if c in CASTS:
            self.close = d in self.near
            return self.cast(c, args, t, n, e, w)
        return self.other(op, c, args, t, n, e, w)

    def lanes(self, op, n, first):
        """A vector of which some lanes are set one by one. Setting them in registers one after the other would go through memory."""
        new, base = {i - first: a for i, a in op['lanes'].items() if first <= i < first + n}, op['args'][0]
        if not new:
            return self.value(base)
        u, e = (lambda e: (INT.get(e, e), e))(parts(self.kind(base))[1])
        if base[0] == 'k':
            half, self.half = self.half, None
            bits = (many(base) * op['of'] if len(many(base)) == 1 else many(base))[first:first + n]
            new = {i: new.get(i, ['k', e, bits[i]]) for i in range(n)}
            self.half = half
        if len(new) == 1 and n > 1:
            text = f'sp::<{u}, {n}>({self.value(*new.values())})'
        else:
            text = f'av::<{u}, {n}>([' + ', '.join(self.value(new.get(i, ['k', e, '0'])) for i in range(n)) + '])'
        return text if len(new) == n else f'{self.value(base)}.shuffle({text}, [' + ', '.join(f'{i + n * (i in new)}usize' for i in range(n)) + '])'

    def mixed(self, op, w, mask):
        """Lanes from up to four halves"""
        m, e = parts(self.kind(op['args'][0]))
        size, sources = m or 1, op['args']
        if m == 16:
            size, sources = 8, [(a, h) for a in op['args'] for h in (0, 1)]
        else:
            sources = [(a, None) for a in op['args']]

        def one(a, h):
            self.half = h
            text = self.value(a, w if e == 'i1' else None)
            self.half = None
            return f'{text}.to_simd()' if e == 'i1' and m else f'sp::<i{w}, 2>(-({text} as i{w}))' if e == 'i1' else text if m else f'sp::<{INT.get(e, e)}, 2>({text})'
        size = size if m else 2
        lanes = [None if i < 0 else (i // (m or 1) * (2 if m == 16 else 1) + (i % 16 // 8 if m == 16 else 0), i % (8 if m == 16 else m or 1)) for i in mask]
        used = sorted({l[0] for l in lanes if l})

        def some(which, lanes):
            """The text for lanes that come from at most two of the sources, the others anything"""
            last, order = -1, []
            for l in lanes:
                last = which.index(l[0]) * size + l[1] if l and l[0] in which else (last + 1) % (len(which) * size)
                order.append(last)
            order = '[' + ', '.join(f'{i}usize' for i in order) + ']'
            first = one(*sources[which[0]])
            return f'{first}.swizzle({order})' if len(which) == 1 else f'{first}.shuffle({one(*sources[which[1]])}, {order})'
        if not used:
            text = some([0], lanes)
        elif len(used) <= 2:
            text = some(used, lanes)
        else:
            n = len(lanes)
            order = ', '.join(f'{k + n * (l is not None and l[0] in used[2:])}usize' for k, l in enumerate(lanes))
            text = f'{some(used[:2], lanes)}.shuffle({some(used[2:], lanes)}, [{order}])'
        return f'bc::<_, Mask<i{w}, {len(mask)}>>({text})' if e == 'i1' else text

    def compare(self, c, args, w):
        how, t = c[5:], self.kind(args[0])
        n, e = parts(t)
        if n:
            sym = dict(eq='simd_eq', ne='simd_ne', lt='simd_lt', le='simd_le', gt='simd_gt', ge='simd_ge')
            test = lambda s, a, b: f'{a}.{sym[s]}({b})'
        else:
            sym = dict(eq='==', ne='!=', lt='<', le='<=', gt='>', ge='>=')
            test = lambda s, a, b: f'({a} {sym[s]} {b})'
        if c[0] == 'i':
            if e == 'i1':
                a, b = (self.value(x, w) for x in args)
                return {'eq': f'!({a} ^ {b})', 'ne': f'({a} ^ {b})', 'ult': f'(!{a} & {b})', 'ugt': f'({a} & !{b})', 'ule': f'(!{a} | {b})', 'uge': f'({a} | !{b})',
                        'slt': f'({a} & !{b})', 'sgt': f'(!{a} & {b})', 'sle': f'({a} | !{b})', 'sge': f'(!{a} | {b})'}[how]
            a, b = (self.signed(x) for x in args) if how[0] == 's' else (self.value(x) for x in args)
            text = test(how.lstrip('su') if how not in ('eq', 'ne') else how, a, b)
            # Comparing words of 8 to 64 bits gives a mask of that width, signed.
            return text if not n else f'bc::<_, Mask<i{w}, {n}>>({text})'
        a, b = (self.value(x) for x in args)
        no, either, both = '!', '|', '&'
        if how in ('true', 'false'):
            return f'Mask::<i{w}, {n}>::splat({how})' if n else how
        if how in ('ord', 'uno'):
            nan = f'({test("ne", a, a)} {either} {test("ne", b, b)})' if args[1][0] != 'k' else test('ne', a, a)
            return nan if how == 'uno' else no + nan
        if how == 'oeq':
            return test('eq', a, b)
        if how == 'une':
            return test('ne', a, b)
        if how in ('one', 'ueq'):
            text = f'({test("lt", a, b)} {either} {test("gt", a, b)})'
            return text if how == 'one' else no + text
        if how[0] == 'o':
            return test(how[1:], a, b)
        return no + test({'lt': 'ge', 'le': 'gt', 'gt': 'le', 'ge': 'lt'}[how[1:]], a, b)

    def select(self, args, t, n, e, w):
        m = parts(self.kind(args[0]))[0]
        if e == 'i1' and bool(m) == bool(n):
            test, a, b = (self.value(x, w) for x in args)
            yes, no = ({int(bit) & 1 for bit in many(x)} if x[0] == 'k' else () for x in args[1:])
            for known, text in ((yes, {1}), f'({test} | {b})'), ((no, {0}), f'({test} & {a})'), ((yes, {0}), f'(!{test} & {b})'), ((no, {1}), f'(!{test} | {a})'):
                if known[0] == known[1]:
                    return text
            return f'(({test} & {a}) | (!{test} & {b}))' if m else f'if {test} {{ {a} }} else {{ {b} }}'
        if not m:
            a, b = (self.value(x, w) for x in args[1:])
            return f'if {self.value(args[0])} {{ {a} }} else {{ {b} }}'
        test, yes, no = self.value(args[0], BITS[e]), *(self.value(a) for a in args[1:])
        if m * BITS[e] < 256 or args[0][0] == 'r' and self.compared.get(args[0][1]) in (args[1:], args[:0:-1]):
            return f'{test}.select({yes}, {no})'  # of the two that were compared: Rattle makes one vminps or vmaxps of it
        u = f'Simd<u{BITS[e]}, {m}>'
        for a, kept, sign in (args[2], yes, ''), (args[1], no, '!'):
            if a[0] == 'k' and not any(map(int, many(a))):
                return f'bc::<{u}, {rust(self.kind(args[1]))}>({sign}bc::<_, {u}>({test}) & bc::<_, {u}>({kept}))'
        return f'blend::<_, _, {m * BITS[e] // 8}>({test}, {yes}, {no})'

    def cast(self, c, args, t, n, e, w):
        a, s = args[0], self.kind(args[0])
        m, f = parts(s)
        x, u = self.value(a), INT.get(e, e)
        if c == 'mask':
            return f'({x}.to_bitmask() as {u})'
        if c in ('fptosi.sat', 'fptoui.sat'):
            i = ('i' if c == 'fptosi.sat' else 'u') + str(BITS[e])
            return f'sat_f32_i32({x})' if (f, i) == ('f32', 'i32') and n else f'bc::<_, {rust(t)}>({x}.cast::<{i}>())' if n else f'({x} as {i} as {u})'
        if n and f == 'f32' and (c in ('fptosi', 'fptosi.x86') and BITS[e] <= 32 or c == 'fptoui' and BITS[e] < 32):  # what does not fit becomes 0x80000000, then the lowest bits count
            text = f'near2i({x}{"" if a[0] == "r" and a[1] in self.whole else ".trunc()"})' if self.close else f'{"x86_whole" if a[0] == "r" and a[1] in self.whole else "x86_f32_i32s"}({x})'
            return text if BITS[e] == 32 else f'{text}.cast::<{u}>()'
        if c == 'fptosi.x86':
            return f'd2i({x})' if n and (f, e) == ('f64', 'i32') else f'x86_{f}_{e}{"s" if n else ""}({x})'
        if c == 'bitcast':
            if f == 'i1' and m == 16 and not n:
                a, b = self.each(lambda: self.value(args[0]))
                return f'(({a}.to_bitmask() | ({b}.to_bitmask() << 8u32)) as {u})'
            if f == 'i1' and m:
                return f'({x}.to_bitmask() as {u})' if not n else f'bc::<_, {rust(t)}>({x}.to_bitmask() as u{m})'
            if e == 'i1' and n:
                return f'Mask::<i{w}, {n}>::from_bitmask({x if not m else f"bc::<_, u{n}>({x})"} as u64)'
            if not m and not n:
                return x if rust(s) == rust(t) else f'{x}.to_bits()' if f[0] == 'f' else f'{u}::from_bits({x})'
            return x if rust(s) == rust(t) else f'bc::<_, {rust(t)}>({x})'
        if not n:
            if f == 'i1':
                if c in ('zext', 'ptrtoint', 'inttoptr'):
                    return f'({x} as {u})'
                if c == 'sext':
                    return f'({x} as {u}).wrapping_neg()'
                return f'({x} as u8 as {u})' if c == 'uitofp' else f'(if {x} {{ -1.0{u} }} else {{ 0.0{u} }})'
            if e == 'i1':
                return f'({x} & 1{INT[f]} != 0{INT[f]})' if c == 'trunc' else f'({x} != 0.0)'
            if c == 'sext' or c == 'sitofp':
                return f'({self.signed(a)} as {"i" + str(BITS[e]) + " as " if c == "sext" else ""}{u})'
            if c in ('fptosi', 'fptoui'):
                if c == 'fptoui' and BITS[e] >= 32:
                    return f'top_{f}_{e}({x})'
                return f'(x86_{f}_{"i64" if e == "i64" else "i32"}({x}) as {u})'
            return f'({x} as {u})'
        if f == 'i1':
            if c == 'zext':
                return f'{self.value(a, BITS[e])}.select(sp::<{u}, {n}>(1{u}), sp::<{u}, {n}>(0{u}))'
            if c == 'sext':
                return f'bc::<_, {rust(t)}>({self.value(a, BITS[e])})'
            one = f'{u}::from_bits({"1065353216u32" if e == "f32" else "4607182418800017408u64"})'
            return f'{self.value(a, BITS[e])}.select(sp::<{u}, {n}>({one if c == "uitofp" else "-" + one}), sp::<{u}, {n}>(0.0))'
        if e == 'i1':
            return f'bc::<_, Mask<i{w}, {n}>>(({x} & sp::<{INT[f]}, {n}>(1{INT[f]})).simd_ne(sp(0{INT[f]})).to_simd().cast::<i{w}>())'
        if c in ('zext', 'trunc', 'ptrtoint', 'inttoptr'):
            return x if INT[f] == u else f'{x}.cast::<{u}>()'
        if c == 'sext':
            return f'bc::<_, {rust(t)}>({self.signed(a)}.cast::<i{BITS[e]}>())'
        if c == 'fpext':
            return f'f2d({x})'
        if c == 'fptrunc':
            return f'd2f({x})'
        if c in ('sitofp', 'uitofp'):
            small = BITS[f] < 32
            if small:
                x = f'{self.signed(a)}.cast::<i32>()' if c == 'sitofp' else f'{x}.cast::<i32>()'
            elif c == 'sitofp' or self.close:
                x = self.signed(a)
            if self.close or small and e == 'f32':
                return f'i2near({x})'
            long = BITS[f] == 64
            return f'{("l" if long else "i") if c == "sitofp" or small else "ul" if long else "u"}2{"f" if e == "f32" else "d"}({x})'
        if c in ('fptosi', 'fptoui'):
            long = e == 'i64'
            text = f'{"f" if f == "f32" else "d"}2{("l" if c == "fptosi" else "ul") if long else "i" if c == "fptosi" or BITS[e] < 32 else "u"}({x})'
            return f'{text}.cast::<{u}>()' if BITS[e] < 32 else text
        raise ValueError((c, s, t))

    # ---- All other operations
    def other(self, op, c, args, t, n, e, w):
        x = [self.value(a) for a in args]
        u = INT.get(e, e)
        if self.half == 1 and c in ('mload', 'mstore'):
            x[0] += f'.wrapping_add({BITS[parts(self.kind(args[2]))[1]]}u64)'
        lanes = lambda text: '{ ' + ' '.join(f'let a{i} = {y}.to_array();' for i, y in enumerate(x)) + ' av([' + ', '.join(re.sub(r'\$(\d)', lambda m: f'a{m[1]}[{j}]', text) for j in range(n)) + ']) }'
        if c in ('memcpy', 'memmove', 'memset'):
            size = re.fullmatch(r'(\d+)(u64)?', x[2])
            size = int(size[1]) if size else 0
            if c == 'memcpy' and size in (16, 24, 40, 48, 56, 72):
                # Mostly points, stored number by number just before. A wider read would have to wait until all of them have reached the memory.
                return f'{{ let (to, from) = ({x[0]}, {x[1]}); ' + ' '.join(f'st::<f64>(to.wrapping_add({k}u64), ld::<f64>(from.wrapping_add({k}u64)));' for k in range(0, size, 8)) + ' }'
            if 0 < size < 256 and c != 'memmove':  # the library's fill takes a loop for 9 to 16 bytes, its copy one from 129
                return {'memcpy': 'copy_all', 'memset': 'fill_all'}[c] + f'::<{size}>({x[0]}, {x[1]})'
            return {'memcpy': 'copy', 'memmove': 'shift', 'memset': 'fill'}[c] + f'({x[0]}, {x[1]}, {x[2]} as u64)'
        if c in ('sqrt', 'floor', 'ceil', 'ftrunc', 'round', 'fabs'):
            return f'{x[0]}.{dict(fabs="abs", ftrunc="trunc").get(c, c)}()'
        if c == 'rint':
            return f'rint{BITS[e]}({x[0]})' if n else f'{x[0]}.round_ties_even()'
        if c == 'fma':
            return f'{x[0]}.mul_add({x[1]}, {x[2]})'
        if c == 'copysign':
            if not n:
                return f'{x[0]}.copysign({x[1]})'
            b = f'u{BITS[e]}'
            top = 1 << BITS[e] - 1
            return f'bc::<_, {rust(t)}>((bc::<_, Simd<{b}, {n}>>({x[0]}) & sp({top - 1}{b})) | (bc::<_, Simd<{b}, {n}>>({x[1]}) & sp({top}{b})))'
        if c in ('minnum', 'maxnum'):
            return f'{x[n > 0]}.{"simd_" if n else ""}{c[:3]}({x[n == 0]})'  # of 0 and -0 the first
        if c in ('smin', 'smax', 'umin', 'umax'):
            a, b = (self.signed(y) for y in args) if c[0] == 's' else x
            text = f'{a}.{"simd_" if n else ""}{c[1:]}({b})'
            return text if c[0] == 'u' else f'bc::<_, {rust(t)}>({text})' if n else f'({text} as {u})'
        if c in ('uadd.sat', 'usub.sat', 'sadd.sat', 'ssub.sat'):
            a, b = (self.signed(y) for y in args) if c[0] == 's' else x
            text = f'{a}.saturating_{c[1:4]}({b})'
            return text if c[0] == 'u' else f'bc::<_, {rust(t)}>({text})' if n else f'({text} as {u})'
        if c in ('ctlz', 'cttz', 'ctpop', 'bswap', 'bitreverse'):
            how = {'ctlz': 'leading_zeros()', 'cttz': 'trailing_zeros()', 'ctpop': 'count_ones()', 'bswap': 'swap_bytes()', 'bitreverse': 'reverse_bits()'}[c]
            return lanes(f'$0.{how} as {u}') if n else f'({x[0]}.{how} as {u})'
        if c in ('fshl', 'fshr'):
            b, left = BITS[e], c == 'fshl'
            if x[0] == x[1] and not n:
                return f'{x[0]}.rotate_{"left" if left else "right"}(({x[2]} as u32) & {b - 1}u32)'
            if args[2][0] == 'k' and len(set(many(args[2]))) == 1:
                k = int(many(args[2])[0]) % b
                if k == 0:
                    return x[0 if left else 1]
                k = k if left else b - k
                return f'(({x[0]} << sp({k}{u})) | ({x[1]} >> sp({b - k}{u})))' if n else f'(({x[0]} << {k}u32) | ({x[1]} >> {b - k}u32))'
            way = f'{{ let k = ($2 as u32) & {b - 1}u32; if k == 0u32 {{ ${0 if left else 1} }} else {{ ' + (f'($0 << k) | ($1 >> ({b}u32 - k))' if left else f'($0 << ({b}u32 - k)) | ($1 >> k)') + ' } }'
            return lanes(way) if n else re.sub(r'\$(\d)', lambda m: x[int(m[1])], way)
        if c.startswith('reduce.'):
            how, (m, f), y = c[7:], parts(self.kind(args[-1])), x[-1]
            if f == 'i1':
                full = (1 << m) - 1
                return {'or': f'({y}.to_bitmask() != 0u64)', 'umax': f'({y}.to_bitmask() != 0u64)', 'smin': f'({y}.to_bitmask() != 0u64)', 'and': f'({y}.to_bitmask() == {full}u64)', 'umin': f'({y}.to_bitmask() == {full}u64)', 'smax': f'({y}.to_bitmask() == {full}u64)',
                        'mul': f'({y}.to_bitmask() == {full}u64)', 'xor': f'({y}.to_bitmask().count_ones() & 1u32 != 0u32)', 'add': f'({y}.to_bitmask().count_ones() & 1u32 != 0u32)'}[how]
            if how in ('add', 'mul', 'and', 'or', 'xor', 'umin', 'umax'):
                return f'{y}.reduce_{dict(add="sum", mul="product", umin="min", umax="max").get(how, how)}()'
            if how in ('smin', 'smax'):
                return f'({self.signed(args[-1])}.reduce_{how[1:]}() as {u})'
            if how in ('fadd', 'fmul'):
                sign = '+' if how == 'fadd' else '*'
                return f'{{ let a = {y}.to_array(); ' + '(' * m + x[0] + ''.join(f' {sign} a[{k}])' for k in range(m)) + ' }'
            return f'{{ let a = {y}.to_array(); a[0]' + ''.join(f'.{how[:3]}(a[{k}])' for k in range(1, m)) + ' }'
        on = f'{x[1]}.to_bitmask()' if len(args) > 1 else ''
        if c in ('mload', 'gather'):
            always = args[1][0] == 'k' and all(int(b) & 1 for b in many(args[1]))
            if c == 'gather' and always:
                return f'gather::<{u}, {n}>({x[0]})'
            return f'{"loadm" if c == "mload" else "gatherm"}::<{u}, {n}>({x[0]}, {on}, {x[2]})'
        if c == 'lookup':
            return f'bc::<_, {rust(t)}>(gather{BITS[e]}({x[0]}, {x[1]}, {op["size"]}u64))'
        if c in ('mstore', 'scatter'):
            m, f = parts(self.kind(args[2]))
            return f'{"storem" if c == "mstore" else "scatter"}::<{INT.get(f, f)}, {m}>({x[0]}, {on}, {x[2]})'
        if c in ('compress', 'expand', 'mload.expand', 'mstore.compress'):
            way = {'mload.expand': 'loadx', 'mstore.compress': 'storec'}.get(c, c)
            m, f = parts(self.kind(args[2]))
            if m != 16 or BITS[f] != 32:
                return f'{way}({x[0]}, {on}, {x[2]})'
            whole = lambda y: f'bc::<_, Simd<u32, 16>>({y})'
            given = f'{x[0] if c[0] == "m" else whole(x[0])}, {on}, {whole(x[2])}'
            return f'{way}16({given})' if way == 'storec' else f'bc::<_, {rust(t)}>({way}16({given}))'
        if c == 'permute.bytes':
            return f'pickb({x[0]}, {x[1]})'
        if c == 'scalef':
            return lanes('scalef($0, $1)') if n else f'scalef({x[0]}, {x[1]})'
        if c in ('permute', 'permute2'):
            k, i = len(args) - 1, INT[parts(self.kind(args[-1]))[1]]
            if e == 'i1':
                x[:k] = [f'{self.value(a, w)}.to_simd()' for a in args[:k]]
            text = f'pick{"1" if k == 1 else ""}({", ".join(x[:k])}, {x[k]}{"" if i == "u32" else ".cast::<u32>()"}.to_array())'
            return f'bc::<_, {rust(t, w)}>({text})' if e == 'i1' else text
        if c == 'trap':
            return 'stop()'
        order = {'unordered': 'Relaxed', 'monotonic': 'Relaxed', 'acquire': 'Acquire', 'release': 'Release', 'acq_rel': 'AcqRel', 'seq_cst': 'SeqCst'}.get(op.get('order'))
        if c == 'fence':
            return f'core::sync::atomic::fence(Ordering::{order})'
        if c.startswith('atomic.'):
            how, f = c[7:], INT[self.kind(args[0 if c == 'atomic.load' else 1]) if c != 'atomic.load' else t]
            at = f'unsafe {{ &*({x[0]} as usize as *const core::sync::atomic::Atomic{f.upper()}) }}'
            if how == 'load':
                return f'({at}).load(Ordering::{order})'
            if how == 'store':
                return f'({at}).store({x[1]}, Ordering::{order})'
            if how == 'cmpxchg':
                less = {'SeqCst': 'SeqCst', 'AcqRel': 'Acquire', 'Acquire': 'Acquire'}.get(order, 'Relaxed')
                return f'match ({at}).compare_exchange({x[1]}, {x[2]}, Ordering::{order}, Ordering::{less}) {{ Ok(a) => a, Err(a) => a }}'
            return f'({at}).{"swap" if how == "xchg" else "fetch_" + how}({x[1]}, Ordering::{order})'
        raise ValueError(f'unknown operation {c}')

    # ---- The text
    def say(self, text):
        self.out.append(text)

    def each(self, make):
        """What make() gives for the two halves"""
        out = []
        for self.half in (0, 1):
            out.append(make())
        self.half = None
        return out

    def put(self, name, kind, text):
        self.say(f'{name} = {text};' if int(re.match(r'r(\d+)', name)[1]) in self.outside else f'let {name}: {kind} = {text};')

    def assign(self, op):
        c, to = op['op'], op['to']
        if to and to[0] in self.sums:
            return
        wide = [r for r in to if self.halved(r)]
        by_half = c in EACH or c[:5] in ('icmp.', 'fcmp.') or c == 'bitcast' and wide and 16 == parts(self.kind(op['args'][0]))[0] and 'i1' not in (self.types[to[0]][3:], self.kind(op['args'][0])[3:])
        if by_half and (wide or not to and parts(self.kind(op['args'][-1]))[0] == 16):
            one, two = self.each(lambda: (self.type(to[0]) if to else '', self.operation(op)))
            for half, (kind, text) in zip('ab', (one, two)):
                if to:
                    self.put(f'r{to[0]}{half}', kind, text)
                else:
                    self.say(text + ';')
            return
        if wide and len(to) == 1:
            r = to[0]
            if c == 'shuffle':
                for h, half in enumerate('ab'):
                    self.put(f'r{r}{half}', self.each(lambda: self.type(r))[0], self.mixed(op, self.wide.get(r), op['mask'][8 * h:][:8]))
                return
            if c == 'either':
                def lane(k):
                    self.half = k % 16 // 8
                    text = f'{self.value(op["args"][1 + k // 16])}.swizzle([{", ".join([f"{k % 8}usize"] * 8)}])'
                    self.half = None
                    return text
                yes, no = map(lane, op['lanes'])
                for half, (kind, mask) in zip('ab', self.each(lambda: (self.type(r), self.value(op['args'][0], 32)))):
                    self.put(f'r{r}{half}', kind, f'blend::<_, _, 32>({mask}, {yes}, {no})')
                return
            if c in ('permute', 'permute2') and self.types[r] in ('v16f32', 'v16i32'):
                tables = [f'{x}' for a in op['args'][:-1] for x in self.each(lambda: self.value(a))]
                for half, (kind, i) in zip('ab', self.each(lambda: (self.type(r), self.value(op['args'][-1])))):
                    self.put(f'r{r}{half}', kind, f'choose{len(tables) * 8}({", ".join(tables)}, {i})')
                return
            if c == 'lanes':
                for half, (kind, text) in zip('ab', self.each(lambda: (self.type(r), self.lanes(op, 8, 8 * self.half)))):
                    self.put(f'r{r}{half}', kind, text)
                return
        text = self.operation(op)
        if not to:
            self.say(text + ';')
        elif len(to) == 1 and not wide:
            r = to[0]
            if c == 'call' and r in self.wide and self.wide[r] != usual(parts(self.types[r])[0]):
                raise ValueError('a mask of another width')
            self.put(f'r{r}', self.type(r), text)
        else:
            names = [f't{to[0]}_{k}' for k in range(len(to))]
            self.say(f'let ({", ".join(names)}) = {text};' if len(to) > 1 else f'let {names[0]}: {self.type(to[0])} = {text};')
            for r, name in zip(to, names):
                self.parted(r, name)

    def parted(self, r, name):
        """A register from a value that is whole"""
        if not self.halved(r):
            return self.put(f'r{r}', self.type(r), name)
        for half, kind, part in zip('ab', self.each(lambda: self.type(r)), ('lo', 'hi')):
            self.put(f'r{r}{half}', kind, f'bc::<_, {kind}>({part}({name}.to_simd()))' if self.types[r][3:] == 'i1' else f'{part}({name})')

    def copies(self, edge):
        pairs = edge['copies']
        to = {d for d, _ in pairs}
        crossed = any(a[0] == 'r' and a[1] in to for _, a in pairs)
        after = []
        for k, (d, a) in enumerate(pairs):
            make = lambda: (self.type(d), self.value(a, self.wide.get(d)))
            for half, (kind, text) in zip('ab', self.each(make)) if self.halved(d) else [('', make())]:
                self.say(f'let c{k}{half}: {kind} = {text};' if crossed else f'r{d}{half} = {text};')
                after.append(f'r{d}{half} = c{k}{half};')
        if crossed:
            self.out += after

    def jump(self, b, edge):
        t = edge['to']
        self.copies(edge)
        if self.tangled:
            self.say(f'at = {t}u32; continue;')
        elif self.rank[t] <= self.rank[b]:
            self.say(f"continue 'l{t};")
        elif t in self.labels:
            self.say(f"break 'b{t};")
        else:
            self.tree(t)

    def steps(self, a, made):
        """What a jump goes by. Of several tests each jumps by itself, where joining them first took the compiler 8 instructions for 4."""
        if a[0] == 'r' and a[1] in made and self.reads[a[1]] == 1:
            return '(' + {'and': ' && ', 'or': ' || '}[made[a[1]]['op']].join(self.steps(x, made) for x in made[a[1]]['args']) + ')'
        return self.value(a)

    def body(self, b):
        before, self.out = self.out, []
        for op in self.blocks[b]['ops']:
            self.assign(op)
        self.out = before + later(self.out)
        end = self.blocks[b]['term']
        made = {op['to'][0]: op for op in self.blocks[b]['ops'] if op['op'] in ('and', 'or') and self.types[op['to'][0]] == 'i1'}
        if end['op'] == 'ret':
            args = [self.value(a, usual(m) if m and f == 'i1' else None) for a in end['args'] for m, f in [parts(self.kind(a))]]
            self.say('return' + (' ' + args[0] if len(args) == 1 else ' (' + ', '.join(args) + ')' if args else '') + ';')
        elif end['op'] == 'unreachable':
            self.say('stop();')
        elif end['op'] == 'br':
            self.jump(b, end['edge'])
        elif end['op'] == 'cbr':
            self.say(f'if {self.steps(end["cond"], made)} {{')
            self.jump(b, end['yes'])
            self.say('} else {')
            self.jump(b, end['no'])
            self.say('}')
        else:
            self.say(f'match {self.value(end["cond"])} {{')
            for k, edge in end['cases']:
                self.say(f'{self.number(self.kind(end["cond"]), k)} => {{')
                self.jump(b, edge)
                self.say('}')
            self.say('_ => {')
            self.jump(b, end['default'])
            self.say('} }')

    def tree(self, b):
        """A block and all that it dominates. What several ways lead to, or what follows a loop, comes after a labelled block."""
        loop = self.loops.get(b)
        after = sorted((k for k in self.kids[b] if k not in loop), key=self.rank.get) if loop else []
        inside = sorted((k for k in self.kids[b] if k in self.joins and k not in after), key=self.rank.get)
        self.labels.update(after)
        self.labels.update(inside)
        for k in reversed(after):
            self.say(f"'b{k}: {{")
        if loop:
            self.say(f"'l{b}: loop {{")
        for k in reversed(inside):
            self.say(f"'b{k}: {{")
        self.body(b)
        for k in inside:
            self.say('}')
            self.tree(k)
        if loop:
            self.say('}')
        for k in after:
            self.say('}')
            self.tree(k)

    def text(self):
        f = self.f
        self.top = set(self.used if self.tangled else self.deep)
        if f.get('noinline') or f.get('cold'):
            self.say('#[inline(never)]')
        self.say(head('@n@', self.types[:self.nargs], f['rets'], 'r') + ' {')
        for k, i in self.used.items():
            if k in self.top:
                self.say(f'let g{i}: u64 = @d{k}@;')
        if self.room:
            size, align = self.room
            more = align if align > 64 else 0
            self.say(f'let mut room: MaybeUninit<{"Room" if align > 16 else "Small"}<{size + more}>> = MaybeUninit::uninit();')  # here, because what is declared in a block ends with it
            self.say('let room: u64 = ' + (f'(room.as_mut_ptr() as usize as u64).wrapping_add({align - 1}u64) & !{align - 1}u64;' if more else 'room.as_mut_ptr() as usize as u64;'))
        start = len(self.out)
        for r in sorted(self.outside):
            make = lambda: (self.type(r), self.value(['k', self.types[r], '0'], self.wide.get(r)))
            for half, (kind, text) in zip('ab', self.each(make)) if self.halved(r) else [('', make())]:
                self.say(f'let mut r{r}{half}: {kind} = {text};')  # without a value, the compiler follows each through all branches: minutes
        for r in range(self.nargs):
            if self.halved(r):
                self.parted(r, f'r{r}')
        self.labels = set()
        if self.tangled:
            self.say(f'let mut at = {self.first}u32;')
            self.say('loop { match at {')
            for b in self.order:
                self.say(f'{b}u32 => {{')
                self.body(b)
                self.say('}')
            self.say('_ => stop(), } }')
        else:
            self.tree(self.first)
        body, size, table = (self.out[start:], 0, []) if self.tangled else registers.placed(shorter.shorter(self.out[start:]))
        first = [f'#[repr(align(32))] struct Table_@n@ ([u32; {len(table)}]);', f'static TABLE_@n@: Table_@n@ = Table_@n@ ([' + ', '.join(f'{x}u32' for x in table) + ']);'] if table else []
        more = [f'let table: u64 = (&raw const TABLE_@n@) as usize as u64;'] if table else []
        if size:
            more += [f'let mut hold: MaybeUninit<Room<{size}>> = MaybeUninit::uninit();', 'let hold: u64 = hold.as_mut_ptr() as usize as u64;']
        return '\n'.join(first + self.out[:start] + more + body + ['}']) + '\n'


def later(lines):
    """Puts off what the second halves of vectors compute until something needs it. So the first halves are done with, and
    their registers free, before the second ones need some. There are only 16 registers of 8 lanes, and with both halves side
    by side most of them went to the stack and back."""
    out, waiting = [], {}  # name: (text, what it reads, whether from memory)

    def give(name):
        text, reads, _ = waiting.pop(name)
        for r in reads:
            if r in waiting:
                give(r)
        out.append(text)
    for line in lines:
        m = re.match(r'(?:let )?(r\d+b)\b[^=]*= ', line)
        text = line[m.end():] if m else line
        reads = list(dict.fromkeys(re.findall(r'\br\d+b\b', text)))
        if m and not shorter.WRITES.search(text):
            waiting[m[1]] = line, reads, 'ld' in text or 'gather' in text or 'load' in text
            continue
        if shorter.WRITES.search(line):
            reads += [name for name, w in waiting.items() if w[2]]
        for r in reads:
            if r in waiting:
                give(r)
        out.append(line)
    while waiting:
        give(next(iter(waiting)))
    return out


def head(name, args, rets, letter='a'):
    ret = '' if not rets else f' -> {rust(rets[0])}' if len(rets) == 1 else ' -> (' + ', '.join(map(rust, rets)) + ')'
    return f'fn {name}(' + ', '.join(f'{letter}{i}: {rust(t)}' for i, t in enumerate(args)) + f'){ret}'


def across(name, args, rets):
    """The same function as C knows it"""
    c = lambda t: 'u8' if t == 'i1' else rust(t)
    return f'fn {name}(' + ', '.join(f'a{i}: {c(t)}' for i, t in enumerate(args)) + ')' + (f' -> {c(rets[0])}' if rets else '')


def way_in(name, target, first, args, rets):
    call = f'{target}({first}' + ', '.join(f'a{i} & 1u8 != 0u8' if t == 'i1' else f'a{i}' for i, t in enumerate(args)) + ')'
    return f'#[unsafe(export_name = "{name}")]\npub extern "C" {across("x" + name, args, rets)} {{ {call}{" as u8" if rets == ["i1"] else "" if rets else ";"} }}\n'


def out_of(name, args, rets, first, before, target):
    """A function that calls C."""
    call = f'{target}(' + ', '.join(f'a{i} as u8' if t == 'i1' else f'a{i}' for i, t in enumerate(args)) + ')'
    call = f'({call} & 1u8) != 0u8' if rets == ['i1'] else call if rets else call + ';'
    return f'#[inline]\npub {head(name, args, rets).replace("(", "(" + first, 1)} {{ unsafe {{ {before}{call} }} }}'


def crate(unit):
    return unit.replace('-', '_')


def lines(path):
    with open(path) as f:
        return [json.loads(line) for line in f]


def piece(job):
    """The functions of one piece of a stream: (name, C++ name, operations, without clean loops, its text, what the text refers to). The
    text has @0@, @1@... where it refers to data (d) or calls (c), in the order in which they turn up, and @n@ for its name."""
    path, offset, length = job
    with open(path, 'rb') as f:
        f.seek(offset)
        stream = subprocess.run(['zstd', '-qdc'], input=f.read(length), stdout=subprocess.PIPE, check=True).stdout
    out, failed = [], []

    def work():
        for line in stream.splitlines():
            f = Function(json.loads(line))
            try:
                refs = {}
                text = re.sub('@([dc][^@]+)@', lambda m: f'@{refs.setdefault(m[1], len(refs))}@', f.text())
                out.append((f.name, f.f['original'], sum(len(b['ops']) for b in f.f['blocks']), f.tangled, text, list(refs)))
            except Exception as e:
                failed.append(f"{f.name} {f.f['original']}: {type(e).__name__} {e}")
    sys.setrecursionlimit(1000000)
    threading.stack_size(1 << 29)
    t = threading.Thread(target=work)
    t.start()
    t.join()
    if failed:
        raise RuntimeError('\n'.join(failed[:5]))
    return out


def kept(jobs, pool, folder):
    """(unit, functions) for each piece of each unit. A unit's text is kept until its stream or this program changes."""
    os.makedirs(folder, exist_ok=True)
    program = b''
    for path in __file__, registers.__file__, shorter.__file__:
        with open(path, 'rb') as f:
            program += f.read()
    todo = []
    for unit, pieces in jobs:
        stream = hashlib.sha256(program)
        for f in ('functions.jsonl.zst', 'parts.tsv'):
            with open(f'{UNITS}/{unit}/{f}', 'rb') as g:
                stream.update(hashlib.file_digest(g, 'sha256').digest())
        path = f'{folder}/{unit}-{stream.hexdigest()[:24]}'
        todo.append((unit, path, None if os.path.exists(path) else [pool.apply_async(piece, (p,)) for p in pieces]))
    for unit, path, work in todo:
        if work:
            got = [w.get() for w in work]
            with open(path + '.new', 'wb') as f:
                pickle.dump(got, f, pickle.HIGHEST_PROTOCOL)
            os.replace(path + '.new', path)
        else:
            with open(path, 'rb') as f:
                got = pickle.load(f)
            os.utime(path)
        for functions in got:
            yield unit, functions


def short(unit):
    """What the bridge functions do that need no call, read from their machine code: the address of a variable that each thread
    has for itself ('own'), a number, or their argument as it is ('same')."""
    code = subprocess.run(['objdump', '-dr', '--no-show-raw-insn', f'{UNITS}/{unit}/bridge.o'], stdout=subprocess.PIPE, text=True, check=True).stdout
    found = {}
    for name, text in re.findall(r'^\w+ <(pxc\d+)>:\n((?:.+\n)+)', code, re.M):
        text = ' '.join(re.sub(r'^\s*\w+:|0x', '', line).strip() for line in text.splitlines()[:5])
        if re.match(r'mov\s+%fs:0,%rax (lea\s+\w+\(%rax\),%rax R_X86_64_TPOFF32|add\s+0\(%rip\),%rax\s+#[^:]*R_X86_64_GOTTPOFF)\s+\S+ ret\b', text):
            found[name] = 'own'
        elif re.match(r'mov\s+%rdi,%rax ret\b', text):
            found[name] = 'same'
        elif m := re.match(r'mov\s+\$(\w+),%[er]ax ret\b', text):
            found[name] = int(m[1], 16)
    return found


def save(path, data):
    """Leaves a file alone that would not change."""
    data = data.encode() if isinstance(data, str) else data
    try:
        with open(path, 'rb') as f:
            if f.read() == data:
                return
    except FileNotFoundError:
        pass
    with open(path, 'wb') as f:
        f.write(data)


TOP = '#![dialect(Rust)]\n#![targets("x86_64-linux")]\n#![allow(warnings)]\nuse px::*;\nuse core::mem::MaybeUninit;\nuse core::simd::*;\nuse core::simd::prelude::*;\nuse core::sync::atomic::Ordering;\n'
F = collections.namedtuple('F', 'name unit original ops tangled shape refs')


class Program:
    """All functions that C++ can reach, and which of them are the same."""

    def __init__(self, names, texts):
        # What several units share stands in the first of them. The scene changes most, and all that call into it are compiled again.
        names = sorted(names, key=lambda n: n in ('player', 'scene'))
        jobs, self.units, self.text, self.all = [], names, {}, {}
        with concurrent.futures.ThreadPoolExecutor() as pool:
            self.short = {f: what for found in pool.map(short, names) for f, what in found.items()}
        self.signature, self.service, self.data = {}, {}, collections.defaultdict(dict)
        exports = []
        for n in names:
            with open(f'{UNITS}/{n}/parts.tsv') as f:
                jobs.append((n, [(f'{UNITS}/{n}/functions.jsonl.zst', int(r[2]), int(r[3])) for r in map(lambda l: l.split('\t'), f.read().splitlines()[1:])]))
            for s in lines(f'{UNITS}/{n}/signatures.jsonl'):
                self.signature[s['name']] = s['args'], s['rets']
                if s['export']:
                    exports.append(s['name'])
            for s in lines(f'{UNITS}/{n}/imports.jsonl'):
                self.signature[s['name']] = s['args'], [] if s['ret'] == 'v' else [s['ret']]
                if (s['args'], s['ret']) != (['p'] if self.short.get(s['name']) == 'same' else [], 'p'):
                    self.short.pop(s['name'], None)
                self.service[s['name']] = s.get('symbol')
            for g in lines(f'{UNITS}/{n}/globals.jsonl'):
                self.data[n][g['base']] = self.data[n].get(g['base'], 0) + 1
        with multiprocessing.Pool(maxtasksperchild=8) as pool:
            for n, got in kept(jobs, pool, texts):
                for name, original, ops, tangled, text, refs in got:
                    shape = hashlib.sha256(text.encode()).digest()
                    self.text.setdefault(shape, text)
                    self.all[name] = F(name, n, original, ops, tangled, shape, refs)
        self.by_hand(names)
        self.exports, seen = exports, set(exports)
        todo = list(seen)
        while todo:
            new = {r[1:] for r in self.all[todo.pop()].refs if r[1:] in self.all} - seen
            seen |= new
            todo += new
        self.all = {n: f for n, f in self.all.items() if n in seen}
        self.classes()
        self.names()

    def by_hand(self, names):
        """A function that by-hand/ has becomes one call into that crate. In parts.tsv the C++ names of data may follow the part's
        name, also of data that each thread has for itself. Their addresses come after the arguments."""
        for unit, found in by_hand.parts('rattle', names).items():
            with open(f'{UNITS}/{unit}/globals.jsonl') as f:
                index = {(g['base'], g.get('name')): f'd{g["index"]}' for g in map(json.loads, f)}
            with open(f'{UNITS}/{unit}/services.tsv') as f:
                asked = {p[3]: f'f{p[0]}' for p in (l.rstrip('\n').split('\t') for l in f) if p[2] == 'constant'}
            for name, (part, *data) in ((n, p.split()) for n, p in found.items()):
                args, rets = self.signature[name]
                refs = [index.get((name[3:-5], d)) or asked[d] for d in data]
                given = [f'a{i}' for i in range(len(args))] + [f'@{i}@' + '()' * (r[0] == 'f') for i, r in enumerate(refs)]
                text = f'{head("@n@", args, rets)} {{\nby_hand::{part}({", ".join(given)})\n}}\n'
                shape = hashlib.sha256(text.encode()).digest()
                self.text[shape] = text
                self.all[name] = F(name, unit, self.all[name].original, 1, 0, shape, refs)

    def classes(self):
        """Two functions are the same if their text is, and what they call is the same or a C function with the same arguments.
        They may use other data and other C functions. Then they get a table of their unit's addresses as an argument, so one
        unit can have only one of them."""
        kind = lambda r: 'd' if r[0] == 'd' else 'f' if r[1:] in self.all else self.short[r[1:]] if r[1:] in self.short else self.service[r[1:]] or self.signature[r[1:]]
        group = lambda keys: (lambda ids: {n: ids.setdefault(k, len(ids)) for n, k in keys})({})
        calls = {n: [r[1:] for r in f.refs if r[1:] in self.all] for n, f in self.all.items()}
        same = group((n, (f.shape, str([kind(r) for r in f.refs]))) for n, f in self.all.items())
        own = {n: any(self.listed(r) for r in f.refs) for n, f in self.all.items()}
        while True:
            count = 0
            while count != (count := len(set(same.values()))):
                same = group((n, (same[n], *(same[c] for c in calls[n]))) for n in self.all)
            members = collections.defaultdict(list)
            for n in self.all:
                members[same[n]].append(n)
            needs = {k for k, m in members.items() if len(m) > 1 and any(own[n] for n in m)}
            callers = collections.defaultdict(set)
            for k, m in members.items():
                if len(m) > 1:
                    for c in calls[m[0]]:
                        callers[same[c]].add(k)
            todo = list(needs)
            while todo:
                new = callers[todo.pop()] - needs
                needs |= new
                todo += new
            turn = {}
            for k in needs:
                for unit, m in itertools.groupby(members[k], key=lambda n: self.all[n].unit):  # members come unit by unit
                    turn.update((n, i) for i, n in enumerate(m))
            if not any(turn.values()):
                break
            same = group((n, (same[n], turn.get(n, 0))) for n in self.all)
        self.members = {m[0]: m for m in members.values()}
        self.one = {n: members[k][0] for n, k in same.items()}
        self.needs = {members[k][0] for k in needs}

    def listed(self, r):
        """Whether functions that several units share find this in a table: data, the bridge's functions and variables of a thread."""
        return r[0] == 'd' or (self.short[r[1:]] == 'own' if r[1:] in self.short else r[1:] in self.service and not self.service[r[1:]])

    def names(self):
        """Each function's name in Rattle comes from its name in C++, not from its number in the stream. So a change renames nothing
        else, and what did not change is not compiled again."""
        self.title, seen = {}, collections.Counter()
        for one in self.members:
            f = self.all[one]
            name = 'f' + hashlib.sha256(f'{f.unit} {one[3:-5]} {f.original}'.encode()).hexdigest()[:12]
            seen[name] += 1
            self.title[one] = name + (f'_{seen[name]}' if seen[name] > 1 else '')

    def packed(self):
        """The functions of each crate: [(crate, unit, functions)]. A name says where a crate may end, so that a change of one function
        moves few of the cuts."""
        out, ops = [], 0
        for one in self.members:
            f, name = self.all[one], self.title[one]
            if not out or out[-1][1] != f.unit or ops + f.ops > 1.6 * PART or ops > .6 * PART and int(name[1:5], 16) % 8 == 0:
                out.append((f'{crate(f.unit)}_{name[1:]}', f.unit, []))
                ops = 0
            out[-1][2].append(one)
            ops += f.ops + 20
        return out

    def write(self, out):
        """Writes the source of all crates. A part has one table with all addresses that its functions need. First come those of functions
        that one unit has, then a row for each unit with those of functions that several have: these get the unit's number, u."""
        os.makedirs(out, exist_ok=True)
        packed = self.packed()
        home = {one: here for here, _, ones in packed for one in ones}
        number = {u: i for i, u in enumerate(self.units)}
        if len(number) > PLACES:
            raise RuntimeError('more units than PLACES')
        far, fill, crates = collections.defaultdict(set), [], []
        declared = lambda one: head(self.title[one], *self.signature[one]).replace('(', '(' + ('u: u64, ' if one in self.needs else ''), 1)

        source = lambda f, i: f.name[3:-5] if f.refs[i][0] == 'd' else ''  # the file of C++ whose data this is

        def call(name, unit, here, below):
            """How crate `here` calls a function of the stream."""
            one = self.one[name]
            if home[one] == here:
                return self.title[one]
            far[home[one]].add(one)
            below.add(f'{home[one]}_d')
            return f'{home[one]}_d::{self.title[one]}'
        for here, unit, ones in packed:
            text, below, ways = [], set(), {}  # below: the crates that declare the functions of other parts
            plain, rows = {}, []  # rows: (function, reference)
            for one in ones:
                f, shared = self.all[one], one in self.needs

                def place(i):
                    """The address or distance that this reference stands for"""
                    if shared:
                        rows.append((one, i))
                        return f'ld::<u64>(t.wrapping_add({8 * len(rows) - 8}u64))'
                    return f'at({plain.setdefault((source(f, i), f.refs[i][1:]), len(plain))})'

                def refer(m):
                    if m[1] == 'n':
                        return self.title[one] + (m[2] and ('(u: u64, ' if shared else '('))
                    i, open = int(m[1]), m[2] or ''
                    kind, name = f.refs[i][0], f.refs[i][1:]
                    if kind == 'd':
                        return place(i) + open
                    if name in self.all:
                        return call(name, unit, here, below) + '(' + (('u, ' if shared else f'{number[unit]}u64, ') if self.one[name] in self.needs else '')
                    what = self.short.get(name)
                    if what == 'own':
                        return f'(own.wrapping_add({place(i)})'
                    if what is not None:
                        return '(' if what == 'same' else f'({what}u64'
                    args, rets = self.signature[name]
                    way = 'by_' + ''.join([*args, '_', *rets])
                    ways[way] = args, rets
                    return f'{way}({place(i)}, '
                before = len(rows)
                body = re.sub(r'@(\w+)@(\(?)', refer, self.text[f.shape])
                if len(rows) > before:
                    body = body.replace('{\n', '{\nlet t = row(u);\n', 1)
                if any(self.short.get(r[1:]) == 'own' for r in f.refs):
                    body = body.replace('{\n', '{\nlet own = thread();\n', 1)
                text.append(body)
            crates.append((here, unit, ones, below, text))
            for way, (args, rets) in sorted(ways.items()):
                kind = across('', args, rets).replace('fn ', 'unsafe extern "C" fn', 1)
                text.append(out_of(way, args, rets, 'to: u64, ', f'let f: {kind} = core::mem::transmute(to as usize as *const u8); ', 'f'))
            if plain or rows:
                text.append(f'static T: Table<{len(plain) + PLACES * len(rows)}> = Table(UnsafeCell::new([0u64; {len(plain) + PLACES * len(rows)}]));\n'
                            f'#[inline(always)]\nfn at(i: usize) -> u64 {{ unsafe {{ (T.0.get() as *const u64).add(i).read() }} }}\n'
                            f'#[inline(always)]\nfn row(u: u64) -> u64 {{ (T.0.get() as usize as u64).wrapping_add({8 * len(plain)}u64).wrapping_add(u.wrapping_mul({8 * len(rows)}u64)) }}\n'
                            f'#[unsafe(export_name = "pxt_{here}")]\npub extern "C" fn table() -> u64 {{ T.0.get() as usize as u64 }}\n')
                to = [(*what, i) for what, i in plain.items()]
                to += [(source(f, i), f.refs[i][1:], len(plain) + number[f.unit] * len(rows) + k) for k, (one, i) in enumerate(rows) for f in map(self.all.get, self.members[one])]
                fill.append((here, sorted(to)))
        doors = collections.defaultdict(list)
        for n in self.exports:
            doors[self.all[n].unit].append(n)
        for unit, names in doors.items():  # C++ calls these by their numbers, which change
            below = set()
            crates.append((f'{crate(unit)}_doors', unit, [], below, [
                way_in(n, call(n, unit, '', below), f'{number[unit]}u64, ' if self.one[n] in self.needs else '', *self.signature[n]) for n in names]))
        for here, unit, ones, below, text in crates:
            if any('by_hand::' in t for t in text):
                below.add('by_hand')
            for one in ones:
                if one in far[here]:
                    below.add(f'{here}_d')
                    text.append(f'#[unsafe(defines({here}_d::{self.title[one]}))]\n{declared(one).replace("fn ", "fn d", 1)} {{ {self.title[one]}({"u, " if one in self.needs else ""}' + ', '.join(f'a{i}' for i in range(len(self.signature[one][0]))) + ') }\n')
            save(f'{out}/{here}.rt', TOP + ''.join(text))
        far = {here: ones for here, ones in far.items() if ones}  # asking made empty ones
        for here, ones in far.items():
            save(f'{out}/{here}_d.rt', TOP + 'unsafe extern "Rattle" {\n' + '\n'.join(f'pub safe {d};' for d in sorted(map(declared, ones))) + '\n}\n')
        names = [(f'{here}_d', []) for here in far] + [(here, sorted(below)) for here, _, _, below, _ in crates]
        for f in os.listdir(out):
            if f.endswith('.rt') and f[:-3] not in dict(names):
                os.remove(f'{out}/{f}')
        # For start.cpp: B a file of C++ and its table, F a function of the bridge, O one that gives a thread's variable, U a part and
        # its table, D entries of that one and the table that they come from
        called = dict.fromkeys(k for _, some in fill for b, k, _ in some if not b)
        variables = {k: i for i, k in enumerate(k for k in called if self.short.get(k) == 'own')}
        functions = {k: i for i, k in enumerate(k for k in called if k not in variables)}
        text, places = [f'B({b})' for u in self.units for b in sorted(self.data[u])] + [f'F({k})' for k in functions] + [f'O({k})' for k in variables], []
        for here, some in fill:
            text.append(f'U({here})')
            tables = collections.defaultdict(list)
            for b, k, to in some:
                table, at = (b, int(k)) if b else ('_functions', functions[k]) if k in functions else ('_distances', variables[k])
                tables[table].append(struct.pack('<II', at, to))
            for table, entries in tables.items():
                text.append(f'D({here}, {table}, {len(places)}, {len(entries)})')
                places += entries
        save(f'{out}/start.inc', '\n'.join(text) + '\n')
        save(f'{out}/places.bin', b''.join(places))
        save(f'{out}/crates.json', json.dumps(names))
        known = self.all.values()
        print(f'{len(known)} functions with {sum(f.ops for f in known)} operations, {len(self.members)} different ones with {sum(self.all[n].ops for n in self.members)}, '
              f'{len(self.needs)} of them get their unit\'s number, {len(crates)} parts with {len(places)} addresses, {sum(map(len, far.values()))} functions called across them, '
              f'{sum(self.all[n].tangled for n in self.members)} without clean loops')


if __name__ == '__main__':
    Program(sys.argv[2:] or [n for n in sorted(os.listdir(UNITS)) if n != 'core'], os.path.dirname(os.path.abspath(sys.argv[1])) + '/text').write(sys.argv[1])
