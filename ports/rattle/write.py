#!/usr/bin/env python3
"""write.py OUT [UNIT...]   turns the streams of ports/translate into Rattle source.

Each function becomes one Rattle function with real loops and blocks, and vectors stay vectors. A unit becomes the crate
UNIT_d, with what its parts share, and parts UNIT_0, UNIT_1... that compile independently. See README.md."""
import collections, functools, json, multiprocessing, os, re, subprocess, sys, threading

UNITS = os.path.expanduser(os.environ.get('CPUW_TRANSLATE', '~/cpuw-translate')) + '/units'
CASTS = {'trunc', 'zext', 'sext', 'fptrunc', 'fpext', 'uitofp', 'sitofp', 'fptoui', 'fptosi', 'ptrtoint', 'inttoptr', 'bitcast', 'fptosi.x86', 'fptosi.sat', 'fptoui.sat', 'mask'}
INT = {'i8': 'u8', 'i16': 'u16', 'i32': 'u32', 'i64': 'u64', 'p': 'u64'}
BITS = {'i1': 1, 'i8': 8, 'i16': 16, 'i32': 32, 'i64': 64, 'p': 64, 'f32': 32, 'f64': 64}
PART = 12000  # operations in one crate: about 15 s of compiling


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
        self.calls, self.out = set(), []
        for b in f['blocks']:
            for op in b['ops']:
                op['to'] = op.pop('dsts', None) or ([op['dst']] if op.get('dst', -1) >= 0 else [])
        self.graph()
        self.masks()
        self.where()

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

    # ---- How wide the lanes of each mask are
    def masks(self):
        self.wide = {}
        self.wide.update((r, usual(parts(t)[0])) for r, t in enumerate(self.types[:self.nargs]) if t[0] == 'v' and t.endswith('i1'))
        for b in self.order:
            for op in self.blocks[b]['ops']:
                for d in op['to']:
                    n, e = parts(self.types[d])
                    if not n or e != 'i1':
                        continue
                    if op['op'][:5] in ('icmp.', 'fcmp.'):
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
    def where(self):
        home, outside, self.used, self.deep = {r: self.first for r in range(self.nargs)}, set(), set(), set()

        def read(a, b):
            if a[0] == 'r':
                if home.get(a[1], b) != b or a[1] not in home:
                    outside.add(a[1])
            elif a[0] == 'g':
                self.used.add(a[1])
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
        return self.types[a[1]] if a[0] == 'r' else 'p' if a[0] == 'g' else a[1]

    def type(self, r):
        return rust(self.types[r], self.wide.get(r))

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
            return f'g{a[1]}' if a[1] in self.top else f'at{self.base}({a[1]})'
        n, e = parts(self.kind(a))
        if a[0] == 'r':
            if n and e == 'i1' and wide and self.wide[a[1]] != wide:
                return f'bc::<_, Mask<i{wide}, {n}>>(r{a[1]}.to_simd().cast::<i{wide}>())'
            return f'r{a[1]}'
        bits = many(a)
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
        t = self.types[d] if d is not None else None
        n, e = parts(t) if t else (0, '')
        w = self.wide.get(d)
        v = lambda i: self.value(args[i], w if parts(self.kind(args[i]))[1] == 'i1' else None)
        u = INT.get(e, e)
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
        if c in ('call', 'calli'):
            self.calls.add(op['name'])
            return op['name'] + '(' + ', '.join(self.value(a, usual(m) if m and f == 'i1' else None) for a in args for m, f in [parts(self.kind(a))]) + ')'
        if c == 'ptradd':
            return f'({v(0)} + {v(1)})' if n else f'{v(0)}.wrapping_add({v(1)})'
        if e == 'i1' and c in ('add', 'sub', 'mul', 'and', 'or', 'xor'):
            if c == 'xor' and args[1][0] == 'k' and all(int(x) & 1 for x in many(args[1])):
                return f'!{v(0)}'
            return f'({v(0)} {dict(add="^", sub="^", mul="&", xor="^").get(c, "&" if c == "and" else "|")} {v(1)})'
        if c in ('add', 'sub', 'mul'):
            return f'({v(0)} {dict(add="+", sub="-", mul="*")[c]} {v(1)})' if n else f'{v(0)}.wrapping_{c}({v(1)})'
        if c in ('and', 'or', 'xor'):
            return f'({v(0)} {dict(zip(("and", "or", "xor"), "&|^"))[c]} {v(1)})'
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
        if c == 'select':
            return self.select(args, t, n, e, w)
        if c == 'splat':
            return f'Mask::<i{w}, {n}>::splat({v(0)})' if e == 'i1' else f'sp::<{u}, {n}>({v(0)})'
        if c == 'extract':
            m, _ = parts(self.kind(args[0]))
            if not m:  # one lane is no vector
                return v(0)
            at = f'{int(args[1][2]) % m}usize' if args[1][0] == 'k' else f'{self.value(args[1])} as usize'
            x = self.value(args[0])
            return f'(({x}.to_bitmask() >> (({at}) & {m - 1}usize)) & 1u64 != 0u64)' if e == 'i1' else f'ex({x}, {at})'
        if c == 'insert' and not n:
            return self.value(args[1])
        if c == 'insert':
            at = f'{int(args[2][2]) % n}usize' if args[2][0] == 'k' else f'{self.value(args[2])} as usize'
            if e == 'i1':
                return f'{{ let k = (({at}) & {n - 1}usize) as u32; Mask::<i{w}, {n}>::from_bitmask(({v(0)}.to_bitmask() & !(1u64 << k)) | (({self.value(args[1])} as u64) << k)) }}'
            return f'ins({v(0)}, {self.value(args[1])}, {at})'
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
            return self.cast(c, args, t, n, e, w)
        return self.other(op, c, args, t, n, e, w)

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
        if not m:
            a, b = (self.value(x, w) for x in args[1:])
            return f'if {self.value(args[0])} {{ {a} }} else {{ {b} }}'
        if e == 'i1':
            test, a, b = (self.value(x, w) for x in args)
            return f'(({test} & {a}) | (!{test} & {b}))'
        return f'{self.value(args[0], BITS[e])}.select({self.value(args[1])}, {self.value(args[2])})'

    def cast(self, c, args, t, n, e, w):
        a, s = args[0], self.kind(args[0])
        m, f = parts(s)
        x, u = self.value(a), INT.get(e, e)
        if c == 'mask':
            return f'({x}.to_bitmask() as {u})'
        if c in ('fptosi.sat', 'fptoui.sat'):
            i = ('i' if c == 'fptosi.sat' else 'u') + str(BITS[e])
            return f'sat_f32_i32({x})' if (f, i) == ('f32', 'i32') and n else f'bc::<_, {rust(t)}>({x}.cast::<{i}>())' if n else f'({x} as {i} as {u})'
        if c == 'fptosi.x86':
            return f'x86_{f}_{e}{"s" if n else ""}({x})'
        if c == 'bitcast':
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
                return f'({x} as u8 as {u})' if c == 'uitofp' else f'(-({x} as u8 as {u}))'
            if e == 'i1':
                return f'({x} & 1{INT[f]} != 0{INT[f]})' if c == 'trunc' else f'({x} != 0.0)'
            if c == 'sext' or c == 'sitofp':
                return f'({self.signed(a)} as {"i" + str(BITS[e]) + " as " if c == "sext" else ""}{u})'
            if c in ('fptosi', 'fptoui'):
                if c == 'fptoui' and e == 'i64':
                    return f'wrap64({x})' if f == 'f64' else f'wrap64({x} as f64)'
                i = 'i64' if e == 'i64' or c == 'fptoui' and e == 'i32' else 'i32'
                return f'(x86_{f}_{i}({x}) as {u})'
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
            elif c == 'sitofp':
                x = self.signed(a)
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
        lanes = lambda text: '{ ' + ' '.join(f'let a{i} = {y}.to_array();' for i, y in enumerate(x)) + ' av([' + ', '.join(re.sub(r'\$(\d)', lambda m: f'a{m[1]}[{j}]', text) for j in range(n)) + ']) }'
        if c in ('memcpy', 'memmove', 'memset'):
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
            return f'{x[0]}.{"simd_" if n else ""}{c[:3]}({x[1]})'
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
        if c in ('mstore', 'scatter'):
            m, f = parts(self.kind(args[2]))
            return f'{"storem" if c == "mstore" else "scatter"}::<{INT.get(f, f)}, {m}>({x[0]}, {on}, {x[2]})'
        if c in ('compress', 'expand'):
            return f'{c}({x[0]}, {on}, {x[2]})'
        if c == 'mload.expand':
            return f'loadx::<{u}, {n}>({x[0]}, {on}, {x[2]})'
        if c == 'mstore.compress':
            return f'storec({x[0]}, {on}, {x[2]})'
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

    def assign(self, op):
        if op['op'] == 'frame':
            return
        text, to = self.operation(op), op['to']
        if not to:
            self.say(text + ';')
        elif len(to) == 1:
            r = to[0]
            if op['op'] == 'call' and r in self.wide and self.wide[r] != usual(parts(self.types[r])[0]):
                raise ValueError('a mask of another width')
            self.say(f'{"" if r in self.outside else "let "}r{r}{"" if r in self.outside else ": " + self.type(r)} = {text};')
        else:
            self.say('let (' + ', '.join(f't{k}' for k in range(len(to))) + f') = {text};')
            for k, r in enumerate(to):
                self.say(f'{"" if r in self.outside else "let "}r{r} = t{k};')

    def copies(self, edge):
        pairs = edge['copies']
        to = {d for d, _ in pairs}
        crossed = any(a[0] == 'r' and a[1] in to for _, a in pairs)
        for k, (d, a) in enumerate(pairs):
            self.say(f'let c{k}: {self.type(d)} = {self.value(a, self.wide.get(d))};' if crossed else f'r{d} = {self.value(a, self.wide.get(d))};')
        if crossed:
            for k, (d, _) in enumerate(pairs):
                self.say(f'r{d} = c{k};')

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

    def body(self, b):
        for op in self.blocks[b]['ops']:
            self.assign(op)
        end = self.blocks[b]['term']
        if end['op'] == 'ret':
            args = [self.value(a, usual(m) if m and f == 'i1' else None) for a in end['args'] for m, f in [parts(self.kind(a))]]
            self.say('return' + (' ' + args[0] if len(args) == 1 else ' (' + ', '.join(args) + ')' if args else '') + ';')
        elif end['op'] == 'unreachable':
            self.say('stop();')
        elif end['op'] == 'br':
            self.jump(b, end['edge'])
        elif end['op'] == 'cbr':
            self.say(f'if {self.value(end["cond"])} {{')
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
        self.say(f'{head(self.name, self.types[:self.nargs], f["rets"], "r")} {{')
        for k in sorted(self.top):
            self.say(f'let g{k}: u64 = at{self.base}({k});')
        frames = [op for b in self.order for op in self.blocks[b]['ops'] if op['op'] == 'frame']
        for op in frames:  # here, because what is declared in a block ends with it
            r, n, align = op['to'][0], op['bytes'], op['align']
            more = align if align > 64 else 0
            at = f'f{r}.as_mut_ptr() as usize as u64'
            self.say(f'let mut f{r}: MaybeUninit<Room<{n + more}>> = MaybeUninit::uninit();')
            self.say(f'let r{r}: u64 = ' + (f'(({at}).wrapping_add({align - 1}u64) & !{align - 1}u64);' if more else at + ';'))
            self.outside.discard(r)
        for r in sorted(self.outside):
            self.say(f'let mut r{r}: {self.type(r)} = {self.value(["k", self.types[r], "0"], self.wide.get(r))};')  # without a value, the compiler follows each through all branches: minutes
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
        self.say('}')
        if f['export']:
            self.say(way_in(self.name, self.types[:self.nargs], f['rets']))
        return '\n'.join(self.out) + '\n'


def head(name, args, rets, letter='a'):
    ret = '' if not rets else f' -> {rust(rets[0])}' if len(rets) == 1 else ' -> (' + ', '.join(map(rust, rets)) + ')'
    return f'fn {name}(' + ', '.join(f'{letter}{i}: {rust(t)}' for i, t in enumerate(args)) + f'){ret}'


def across(name, args, rets):
    """The same function as C knows it"""
    c = lambda t: 'u8' if t == 'i1' else rust(t)
    return f'fn {name}(' + ', '.join(f'a{i}: {c(t)}' for i, t in enumerate(args)) + ')' + (f' -> {c(rets[0])}' if rets else '')


def way_in(name, args, rets):
    call = f'{name}(' + ', '.join(f'a{i} & 1u8 != 0u8' if t == 'i1' else f'a{i}' for i, t in enumerate(args)) + ')'
    return f'#[unsafe(export_name = "{name}")]\npub extern "C" {across("x" + name, args, rets)} {{ {call}{" as u8" if rets == ["i1"] else "" if rets else ";"} }}'


def way_out(s):
    rets = [] if s['ret'] == 'v' else [s['ret']]
    call = f'unsafe {{ c::{s["name"]}(' + ', '.join(f'a{i} as u8' if t == 'i1' else f'a{i}' for i, t in enumerate(s['args'])) + ') }'
    return f'#[inline]\npub {head(s["name"], s["args"], rets)} {{ {f"({call} & 1u8) != 0u8" if rets == ["i1"] else call if rets else call + ";"} }}'


def lines(path):
    with open(path) as f:
        return [json.loads(line) for line in f]


def piece(job):
    """The functions of one piece of a stream: (name, operations, whom it calls, text)"""
    path, offset, length = job
    with open(path, 'rb') as f:
        f.seek(offset)
        stream = subprocess.run(['zstd', '-qdc'], input=f.read(length), stdout=subprocess.PIPE, check=True).stdout
    out, failed = [], []

    def work():
        for line in stream.splitlines():
            f = Function(json.loads(line))
            try:
                out.append((f.name, sum(len(b['ops']) for b in f.f['blocks']), f.calls, f.tangled, f.text()))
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


def save(path, text):
    """Leaves a file alone that would not change."""
    try:
        with open(path) as f:
            if f.read() == text:
                return
    except FileNotFoundError:
        pass
    with open(path, 'w') as f:
        f.write(text)


TOP = '#![dialect(Rust)]\n#![targets("x86_64-linux")]\n#![allow(warnings)]\nuse px::*;\nuse core::mem::MaybeUninit;\nuse core::simd::*;\nuse core::simd::prelude::*;\nuse core::sync::atomic::Ordering;\n'


def unit(name, out, functions):
    """Writes the crates of a unit. Only what C++ calls, and what that calls."""
    folder, crate = f'{UNITS}/{name}', name.replace('-', '_')
    known = {f[0]: f for f in functions}
    signatures = {s['name']: s for s in lines(f'{folder}/signatures.jsonl')}
    todo = [n for n, s in signatures.items() if s['export']]
    seen = set(todo)
    while todo:
        new = {n for n in known[todo.pop()][2] if n in known} - seen
        seen |= new
        todo += new
    crates, room = [], 0
    for f in functions:
        if f[0] in seen:
            if not crates or room + f[1] > PART:
                crates.append([])
                room = 0
            crates[-1].append(f)
            room += f[1] + 20
    where = {f[0]: k for k, c in enumerate(crates) for f in c}
    far = {n for f in functions if f[0] in seen for n in f[2] if n in where and where[n] != where[f[0]]}
    used = set().union(*(f[2] for f in functions if f[0] in seen)) - set(known)
    services = [s for s in lines(f'{folder}/imports.jsonl') if s['name'] in used]
    tables = collections.Counter(g['base'] for g in lines(f'{folder}/globals.jsonl'))
    bases = sorted({n[3:-5] for n in known})
    text = [TOP]
    for b in bases:
        n = max(1, tables[b])
        text.append(f'static T{b}: Table<{n}> = Table(UnsafeCell::new([0u64; {n}]));\n#[inline(always)]\npub fn at{b}(i: usize) -> u64 {{ unsafe {{ (T{b}.0.get() as *const u64).add(i).read() }} }}\n'
                    f'#[unsafe(export_name = "pxs{b}")]\npub extern "C" fn set{b}(from: u64) {{ copy(T{b}.0.get() as usize as u64, from, {8 * tables[b]}u64); }}')
    text.append('mod c { unsafe extern "C" {')
    text += ['pub ' + across(s['name'], s['args'], [] if s['ret'] == 'v' else [s['ret']]) + ';' for s in services]
    text += ['} }', *map(way_out, services), 'unsafe extern "Rattle" {']
    text += ['pub safe ' + head(n, signatures[n]['args'], signatures[n]['rets']) + ';' for n in sorted(far)]
    os.makedirs(f'{out}/{name}', exist_ok=True)
    names = [f'{crate}_d']
    save(f'{out}/{name}/{names[0]}.rt', '\n'.join(text) + '\n}\n')
    for k, c in enumerate(crates):
        names.append(f'{crate}_{k}')
        text = [TOP, f'use {crate}_d::*;\n']
        for f in c:
            text.append(f[4])
            if f[0] in far:
                s = signatures[f[0]]
                text.append(f'#[unsafe(defines({crate}_d::{f[0]}))]\n{head("d" + f[0], s["args"], s["rets"])} {{ {f[0]}(' + ', '.join(f'a{i}' for i in range(len(s['args']))) + ') }\n')
        save(f'{out}/{name}/{names[-1]}.rt', ''.join(text))
    for f in os.listdir(f'{out}/{name}'):
        if f.endswith('.rt') and f[:-3] not in names:
            os.remove(f'{out}/{name}/{f}')
    save(f'{out}/{name}/unit.json', json.dumps({'crates': names, 'bases': [b for b in bases if tables[b]]}))
    print(f'{name}: {len(seen)} of {len(known)} functions, {sum(known[n][1] for n in seen)} operations, {len(crates)} parts, {len(far)} called across them, '
          f'{len(services)} ways out, {sum(known[n][3] for n in seen)} without clean loops', flush=True)


def main():
    out, names = sys.argv[1], sys.argv[2:] or sorted(os.listdir(UNITS))
    jobs = []
    for n in names:
        with open(f'{UNITS}/{n}/parts.tsv') as f:
            rows = [r.split('\t') for r in f.read().splitlines()[1:]]
        jobs += [(n, (f'{UNITS}/{n}/functions.jsonl.zst', int(r[2]), int(r[3]))) for r in rows]
    with multiprocessing.Pool(maxtasksperchild=8) as pool:
        pieces = pool.imap(piece, [j for _, j in jobs])
        done = []
        for (n, _), got, after in zip(jobs, pieces, [j[0] for j in jobs[1:]] + [None]):
            done += got
            if n != after:
                unit(n, out, done)
                done = []


if __name__ == '__main__':
    main()
