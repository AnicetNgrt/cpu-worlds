"""One function of the stream (../translate/README.md) as Odin source.

Registers are variables, i1 is bool, whole numbers are unsigned, lanes are #simd. Blocks become labelled loops and blocks."""
import re

BITS = {'p': 64, 'i1': 1, 'i8': 8, 'i16': 16, 'i32': 32, 'i64': 64, 'f32': 32, 'f64': 64}
ONE = {'p': 'rawptr', 'i1': 'bool', 'i8': 'u8', 'i16': 'u16', 'i32': 'u32', 'i64': 'u64', 'f32': 'f32', 'f64': 'f64'}
INFIX = {'add': '+', 'sub': '-', 'mul': '*', 'and': '&', 'or': '|', 'xor': '~', 'fadd': '+', 'fsub': '-', 'fmul': '*', 'fdiv': '/'}
LANES = {'<': 'lt', '<=': 'le', '>': 'gt', '>=': 'ge', '==': 'eq', '!=': 'ne'}
SIGNS = {'eq': '==', 'ne': '!=', 'lt': '<', 'le': '<=', 'gt': '>', 'ge': '>='}
BITWISE = {'and': 'and', 'or': 'or', 'xor': 'xor'}
# Ops that are LLVM's own function of the same meaning.
LLVM = {'fabs': 'fabs', 'sqrt': 'sqrt', 'fma': 'fma', 'floor': 'floor', 'ceil': 'ceil', 'ftrunc': 'trunc', 'rint': 'rint', 'round': 'round', 'copysign': 'copysign', 'minnum': 'minnum', 'maxnum': 'maxnum',
        'umin': 'umin', 'umax': 'umax', 'uadd.sat': 'uadd.sat', 'usub.sat': 'usub.sat', 'sadd.sat': 'sadd.sat', 'ssub.sat': 'ssub.sat', 'smin': 'smin', 'smax': 'smax',
        'ctpop': 'ctpop', 'bswap': 'bswap', 'bitreverse': 'bitreverse', 'fshl': 'fshl', 'fshr': 'fshr'}
FOLDS = {'add', 'mul', 'and', 'or', 'xor', 'smin', 'smax', 'umin', 'umax'}
ORDER = {'unordered': 'Relaxed', 'monotonic': 'Relaxed', 'acquire': 'Acquire', 'release': 'Release', 'acq_rel': 'Acq_Rel', 'seq_cst': 'Seq_Cst'}
PERMUTE = {'v16f32': 'avx512.permvar.sf.512', 'v16i32': 'avx512.permvar.si.512', 'v8f64': 'avx512.permvar.df.512', 'v8i64': 'avx512.permvar.di.512', 'v8f32': 'avx2.permps', 'v8i32': 'avx2.permd',
           'v64i8': 'avx512.permvar.qi.512', 'v32i16': 'avx512.permvar.hi.512'}
PERMUTE2 = {'v16f32': 'avx512.vpermi2var.ps.512', 'v16i32': 'avx512.vpermi2var.d.512', 'v8f64': 'avx512.vpermi2var.pd.512', 'v8i64': 'avx512.vpermi2var.q.512'}

EXTREME = {'f32': 'sse.#.ss', 'f64': 'sse2.#.sd', 'v4f32': 'sse.#.ps', 'v2f64': 'sse2.#.pd', 'v8f32': 'avx.#.ps.256', 'v4f64': 'avx.#.pd.256', 'v16f32': 'avx512.#.ps.512', 'v8f64': 'avx512.#.pd.512'}


def lanes(t):
    return int(re.match(r'v(\d+)', t)[1]) if t[0] == 'v' else 1


def element(t):
    return re.sub(r'^v\d+', '', t)


def wide(n, e):
    return e if n == 1 else f'v{n}{e}'


def odin(t, signed=False):
    e = ONE[element(t)]
    if signed:
        e = 'i' + e[1:]
    return e if t[0] != 'v' else f'#simd[{lanes(t)}]{e}'


def suffix(t):
    """How LLVM writes a type at the end of a name."""
    e = element(t)
    return (f'v{lanes(t)}' if t[0] == 'v' else '') + ('p0' if e == 'p' else e)


def edges(term):
    op = term['op']
    if op == 'br':
        return [term['edge']]
    if op == 'cbr':
        return [term['yes'], term['no']]
    if op == 'switch':
        return [e for _, e in term['cases']] + [term['default']]
    return []


COST = {'path': 2, 'loop': 3, 'end': 0, 'block': 0}  # levels of Odin's parser, which ends at 100
DEEPEST = 84


def components(region, graph, parents):
    """The parts of a region that loop, in the order they are reached."""
    seen, post = set(), []
    for root in sorted(region):
        todo = [(root, False)]
        while todo:
            n, done = todo.pop()
            if done:
                post.append(n)
            elif n not in seen:
                seen.add(n)
                todo.append((n, True))
                todo += [(v, False) for v in reversed(graph[n]) if v in region and v not in seen]
    seen.clear()
    for root in reversed(post):
        if root in seen:
            continue
        nodes, todo = {root}, [root]
        seen.add(root)
        while todo:
            for v in parents[todo.pop()]:
                if v in region and v not in seen:
                    seen.add(v), nodes.add(v), todo.append(v)
        yield nodes


def layout(graph):
    """The blocks in order, with loops around loops, and around what comes before a meeting point a block that ends there.
    When that is too deep, it gives instead the blocks before and after a point where the jumps between them should meet."""
    parents = [[] for _ in graph]
    for i, out in enumerate(graph):
        for v in out:
            parents[v].append(i)

    def sequence(region, leader=None):
        groups = [(leader, {leader}, [('block', leader)])] if leader is not None else []
        for nodes in components(region, graph, parents):
            h = next(iter(nodes))
            if len(nodes) == 1 and h not in graph[h]:
                groups.append((h, nodes, [('block', h)]))
                continue
            heads = [i for i in nodes if i == 0 or any(p not in nodes for p in parents[i])]
            if len(heads) != 1:
                raise ValueError('a loop with two ways in')
            h = heads[0]
            groups.append((h, nodes, [('loop', h), *sequence(nodes - {h}, h), ('end', h)]))
        owner = {n: i for i, (_, g, _) in enumerate(groups) for n in g}
        begin, spans = [[] for _ in groups], []
        for j, (head, members, _) in enumerate(groups[1:], 1):
            start = min(owner[p] for p in parents[head] if p not in members and p in owner)
            while spans and spans[-1][1] > start:
                start = min(start, spans.pop()[0])
            spans.append((start, j))
            begin[start].append(j)
        out = []
        for j, (head, _, items) in enumerate(groups):
            if j:
                out.append(('end', head))
            out += [('path', groups[k][0], groups, k) for k in reversed(begin[j])]
            out += items
        return out

    events, open_ = sequence(set(range(len(graph)))), []
    for e in events:
        if e[0] == 'end':
            open_.pop()
        elif e[0] != 'block':
            open_.append(e)
            if sum(COST[o[0]] for o in open_) > DEEPEST:
                paths = [o for o in open_ if o[0] == 'path']
                same = max(([o for o in paths if o[2] is q[2]] for q in paths), key=len)
                if len(same) < 4:
                    raise ValueError('loops too deep')
                groups, middle = same[len(same) // 2][2:]
                return None, set().union(*(g[1] for g in groups[:middle])), {g[0] for g in groups[middle:]}
    return events, None, None


class Function:
    def __init__(self, fn, signatures, symbols, base, globals_):
        self.fn, self.types, self.blocks = fn, fn['types'], fn['blocks']
        self.name, self.signatures, self.symbols, self.base, self.globals = fn['name'], signatures, symbols, base, globals_
        self.foreign, self.calls, self.data, self.table, self.features, self.helpers = {}, set(), set(), False, set(), {}
        self.scopes, self.picks, self.compared = {}, False, {}
        self.ops = sum(len(b['ops']) for b in self.blocks)

    # Values

    def constant(self, t, v):
        e = element(t)
        if isinstance(v, list):
            return f'{odin(t)}{{' + ', '.join(self.constant(e, x) for x in v) + '}'
        if t[0] == 'v':
            return f'(transmute({odin(t)})#simd[{lanes(t)}]u64{{0..<{lanes(t)} = {v}}})' if e == 'p' else f'{odin(t)}{{0..<{lanes(t)} = {self.constant(e, v)}}}'
        v = int(v)
        if e == 'i1':
            return 'true' if v & 1 else 'false'
        if e == 'p':
            return f'rawptr(uintptr({v}))' if v else 'rawptr(nil)'
        if e[0] == 'f':
            return f'{e}(0h{v:0{BITS[e] // 4}x})'
        return f'{ONE[e]}({v})'

    def value(self, a):
        if a[0] == 'r':
            return f'r{a[1]}'
        if a[0] == 'pick':
            return 'pick'
        if a[0] == 'g':
            symbol = self.globals[a[1]]
            if symbol:
                self.data.add(symbol)
                return f'rawptr(&{symbol})'
            self.table = True
            return f'pxt{self.base}[{a[1]}]'
        return self.constant(a[1], a[2])

    def type(self, a):
        return self.types[a[1]] if a[0] == 'r' else {'g': 'p', 'pick': 'i32'}.get(a[0]) or a[1]

    def llvm(self, name, args, ret):
        """Declares one of LLVM's functions and gives its name here."""
        own = 'l_' + name.replace('.', '_')
        self.foreign[own] = f'@(link_name="llvm.{name}") {own} :: proc(' + ', '.join(f'a{i}: {a}' for i, a in enumerate(args)) + ')' + (f' -> {ret}' if ret else '') + ' ---'
        return own

    def pack(self, op, d):
        """The lanes of a mask moved together, or apart again. LLVM's own operation takes lanes of one bit, which Odin cannot
        hand over, so the ranks of the lanes are worked out as half bytes: 11 instructions, none of them slow."""
        n, name = lanes(d), f'{op}_{d}'
        if n not in (8, 16) or d not in PERMUTE or '512' not in PERMUTE[d]:
            raise ValueError(f'{op} of {d}')
        to, index, size = odin(d), odin(f'v{n}i{512 // n}'), 512 // n
        pext, pdep = (self.llvm(f'x86.bmi.{x}.64', ['u64', 'u64'], 'u64') for x in ('pext', 'pdep'))
        permute = self.llvm('x86.' + PERMUTE[d], [to, index], to)
        spread = f'{index}{{0..<8 = u32(r), 8..<16 = u32(r >> 32)}}' if n == 16 else f'{index}{{0..<8 = r}}'
        many = f'u{size}(intrinsics.count_ones(mask))'
        keep = f'intrinsics.simd_lanes_lt({index}{{{", ".join(map(str, range(n)))}}}, {index}{{0..<{n} = {many}}})' if op == 'compress' else \
            f'intrinsics.simd_lanes_ne({index}{{0..<{n} = u{size}(mask)}} & {index}{{{", ".join(str(1 << i) for i in range(n))}}}, {index}{{}})'
        self.helpers[name] = f'''{name} :: #force_inline proc "contextless" (v, rest: {to}, mask: u64) -> {to} {{
r := {pext if op == 'compress' else pdep}(0xFEDCBA9876543210, {pdep}(mask, 0x1111111111111111) * 15)
return intrinsics.simd_select({keep}, {permute}(v, intrinsics.simd_shr({spread}, {index}{{{", ".join(str(4 * (i % 8)) for i in range(n))}}})), rest)
}}'''
        return name

    # Ops

    @staticmethod
    def signed(t, v):
        if t[0] == 'v':
            return f'transmute({odin(t, True)})({v})'
        k = re.fullmatch(r'u(\d+)\((\d+)\)', v)
        return f'{odin(t, True)}({(int(k[2]) + (1 << int(k[1]) - 1)) % (1 << int(k[1])) - (1 << int(k[1]) - 1) if k else v})'

    @staticmethod
    def flags(t, v):
        """The lanes that a comparison gives, as bool."""
        return f'(#simd[{lanes(t)}]bool)({v})'

    def compare(self, t, sign, a, b):
        if t[0] != 'v':
            return f'({a} {sign} {b})'
        return self.flags(t, f'intrinsics.simd_lanes_{LANES[sign]}({a}, {b})')

    def negate(self, t, v):
        return f'(!{v})' if t[0] != 'v' else f'intrinsics.simd_bit_xor({v}, #simd[{lanes(t)}]bool{{0..<{lanes(t)} = true}})'

    def icmp(self, how, t, a, b):
        e = element(t)
        if e == 'i1':  # as bits
            if how in ('eq', 'ne'):
                return self.compare(t, SIGNS[how], a, b) if t[0] != 'v' else (lambda x: x if how == 'ne' else self.negate(t, x))(f'intrinsics.simd_bit_xor({a}, {b})')
            return self.icmp(how, wide(lanes(t), 'i8'), self.cast('sext', t, wide(lanes(t), 'i8'), a), self.cast('sext', t, wide(lanes(t), 'i8'), b))
        if e == 'p':
            u = odin(wide(lanes(t), 'i64'))
            a, b = (f'transmute({u})({x})' for x in (a, b))
        if how[0] == 's':
            a, b = self.signed(t, a), self.signed(t, b)
        return self.compare(t, SIGNS[how if how in ('eq', 'ne') else how[1:]], a, b)

    def fcmp(self, how, t, a, b):
        both = (lambda x, y: f'({x} && {y})') if t[0] != 'v' else (lambda x, y: f'intrinsics.simd_bit_and({x}, {y})')
        either = (lambda x, y: f'({x} || {y})') if t[0] != 'v' else (lambda x, y: f'intrinsics.simd_bit_or({x}, {y})')
        if how == 'une':
            return self.compare(t, '!=', a, b)
        if how == 'one':
            return either(self.compare(t, '<', a, b), self.compare(t, '>', a, b))
        if how == 'ueq':
            return self.negate(t, self.fcmp('one', t, a, b))
        if how == 'ord':
            return both(self.compare(t, '==', a, a), self.compare(t, '==', b, b))
        if how == 'uno':
            return either(self.compare(t, '!=', a, a), self.compare(t, '!=', b, b))
        if how[0] == 'o':
            return self.compare(t, SIGNS[how[1:]], a, b)
        return self.negate(t, self.compare(t, {'ult': '>=', 'ule': '>', 'ugt': '<=', 'uge': '<'}[how], a, b))

    def cast(self, op, s, d, v):
        n, es, ed, to = lanes(d), element(s), element(d), odin(d)
        many = d[0] == 'v'
        if op == 'copy':
            return v
        if op == 'bitcast':
            if s == d:
                return v
            if 'i1' in (es, ed) and s[0] == d[0] == 'v':  # lanes of bits to lanes of bytes, and back
                whole = f'i{lanes(s) * BITS[es]}'
                return self.cast(op, whole, d, self.cast(op, s, whole, v))
            if es == 'i1' and not many:
                return self.bits(s, d, v)
            if ed == 'i1' and s[0] != 'v':
                w = 'i' + str(max(8, n))
                one = odin(wide(n, w))
                return self.flags(d, f'intrinsics.simd_lanes_ne(intrinsics.simd_bit_and(({one})({v}), {one}{{' + ', '.join(str(1 << k) for k in range(n)) + f'}}), {one}{{}})')
            return f'transmute({to})({v})'
        if op in ('ptrtoint', 'inttoptr'):
            if many:
                return f'transmute({to})({v})'
            if op == 'inttoptr':
                return f'rawptr(uintptr({v}))'
            return self.cast('trunc', 'i64', d, f'u64(uintptr({v}))') if d != 'i64' else f'u64(uintptr({v}))'
        if ed == 'i1':
            if es[0] == 'f':
                return self.cast('trunc', wide(n, 'i32'), d, self.cast(op, s, wide(n, 'i32'), v))
            return f'({v} & 1 != 0)' if not many else self.flags(d, f'intrinsics.simd_lanes_ne(intrinsics.simd_bit_and({v}, {odin(s)}{{0..<{n} = 1}}), {odin(s)}{{}})')
        if es == 'i1':
            if op == 'sext':
                return f'({odin(d)}(0) - {odin(d)}({v}))' if not many else f'intrinsics.simd_sub({odin(d)}{{}}, ({odin(d)})({v}))'
            if op == 'sitofp':
                return self.cast(op, wide(n, 'i32'), d, self.cast('sext', s, wide(n, 'i32'), v))
            return f'({to})(({odin(wide(n, "i32"))})({v}))'
        if op in ('sext', 'sitofp'):
            v = self.signed(s, v)
            if op == 'sext':
                return f'transmute({to})(({odin(d, True)})({v}))' if many else f'{to}({odin(d, True)}({v}))'
        return f'({to})({v})'

    def bits(self, s, d, v):
        """Lanes of bool as the lowest bits of a whole number."""
        n = lanes(s)
        w = max(8, n)
        x = f'transmute(u{w})intrinsics.simd_extract_lsbs({v})'
        return x if d == f'i{w}' else f'{odin(d)}({x})'

    def each(self, d, make):
        """Lane after lane, for the few ops without lanes."""
        return f'{odin(d)}{{' + ', '.join(make(k) for k in range(lanes(d))) + '}'

    def expression(self, ins, d):
        op, args = ins['op'], ins['args']
        t = [self.type(a) for a in args]
        v = [self.value(a) for a in args]
        many = d[0] == 'v'
        if op in INFIX:
            if element(d) == 'i1':
                if op in ('add', 'sub'):
                    op = 'xor'
                if op == 'mul':
                    op = 'and'
                if not many:
                    return {'and': f'({v[0]} && {v[1]})', 'or': f'({v[0]} || {v[1]})', 'xor': f'({v[0]} != {v[1]})'}[op]
                return f'intrinsics.simd_bit_{BITWISE[op]}({v[0]}, {v[1]})'
            return f'({v[0]} {INFIX[op]} {v[1]})'
        if op in ('shl', 'lshr', 'ashr'):
            w = BITS[element(d)]
            if many:
                a = self.signed(d, v[0]) if op == 'ashr' else v[0]
                x = f'intrinsics.simd_{"shl" if op == "shl" else "shr"}_masked({a}, {v[1]})'
                return f'transmute({odin(d)})({x})' if op == 'ashr' else x
            x = f'({self.signed(d, v[0]) if op == "ashr" else v[0]} {"<<" if op == "shl" else ">>"} ({v[1]} & {w - 1}))'
            return f'{odin(d)}{x}' if op == 'ashr' else x
        if op in ('udiv', 'urem', 'sdiv', 'srem'):
            sign, s = '/' if op.endswith('div') else '%', op[0] == 's'
            def one(a, b):
                return f'{ONE[element(d)]}({self.signed(element(d), a)} {sign} {self.signed(element(d), b)})' if s else f'({a} {sign} {b})'
            return self.each(d, lambda k: one(f'intrinsics.simd_extract({v[0]}, {k})', f'intrinsics.simd_extract({v[1]}, {k})')) if many else one(*v)
        if op == 'frem':
            f = 'fmodf' if element(d) == 'f32' else 'fmod'
            self.foreign[f] = f'@(link_name="{f}") {f} :: proc "c" (x, y: {ONE[element(d)]}) -> {ONE[element(d)]} ---'
            return self.each(d, lambda k: f'{f}(intrinsics.simd_extract({v[0]}, {k}), intrinsics.simd_extract({v[1]}, {k}))') if many else f'{f}({v[0]}, {v[1]})'
        if op == 'fneg':
            return f'intrinsics.simd_neg({v[0]})' if many else f'(-{v[0]})'
        if op in LLVM:
            return f'{self.llvm(f"{LLVM[op]}.{suffix(d)}", [odin(d)] * len(v), odin(d))}({", ".join(v)})'
        if op in ('ctlz', 'cttz'):
            return f'{self.llvm(f"{op}.{suffix(d)}", [odin(d), "bool"], odin(d))}({v[0]}, false)'
        if op.startswith('icmp.'):
            return self.icmp(op[5:], t[0], *v)
        if op.startswith('fcmp.'):
            return self.fcmp(op[5:], t[0], *v)
        if op == 'select' and (x := self.extreme(args, d, v)):
            return x
        if op == 'select':
            if t[0][0] != 'v':
                return f'({v[0]} ? {v[1]} : {v[2]})'
            if element(d) == 'i1':
                return f'intrinsics.simd_bit_or(intrinsics.simd_bit_and({v[0]}, {v[1]}), intrinsics.simd_bit_and({self.negate(t[0], v[0])}, {v[2]}))'
            if element(d) == 'p':
                u = odin(wide(lanes(d), 'i64'))
                return f'transmute({odin(d)})intrinsics.simd_select({v[0]}, transmute({u})({v[1]}), transmute({u})({v[2]}))'
            return f'intrinsics.simd_select({v[0]}, {v[1]}, {v[2]})'
        if op in ('fptosi.sat', 'fptoui.sat'):
            r = odin(d, op[4] == 's')
            x = f'{self.llvm(f"{op}.{suffix(d)}.{suffix(t[0])}", [odin(t[0])], r)}({v[0]})'
            return f'transmute({odin(d)}){x}' if r != odin(d) else x
        if op in ('fptosi', 'fptosi.x86', 'fptoui'):
            return self.x86_int(t[0], d, v[0], 'u' if op == 'fptoui' else '')
        if op == 'mask':
            return self.bits(t[0], d, v[0])
        if op == 'splat':
            if element(d) == 'p':
                return f'transmute({odin(d)})(#simd[{lanes(d)}]u64)(u64(uintptr({v[0]})))'
            return f'({odin(d)})({v[0]})'
        if op in ('extract', 'insert') and t[0][0] != 'v':  # one lane is a plain value
            return v[0] if op == 'extract' else v[1]
        if op in ('extract', 'insert'):
            i = args[-1]
            index = str(int(i[2]) % lanes(t[0])) if i[0] == 'k' else f'uint({v[-1]})'
            if element(t[0]) == 'p':
                u = odin(wide(lanes(t[0]), 'i64'))
                if op == 'extract':
                    return f'rawptr(uintptr(intrinsics.simd_extract(transmute({u})({v[0]}), {index})))'
                return f'transmute({odin(d)})intrinsics.simd_replace(transmute({u})({v[0]}), {index}, u64(uintptr({v[1]})))'
            return f'intrinsics.simd_extract({v[0]}, {index})' if op == 'extract' else f'intrinsics.simd_replace({v[0]}, {index}, {v[1]})'
        if op == 'shuffle' and t[0][0] != 'v':
            return self.expression({'op': 'splat', 'args': args[:1]}, d) if many and max(ins['mask']) == 0 else self.each(d, lambda k: v[max(0, ins['mask'][k])]) if many else v[max(0, ins['mask'][0])]
        if op == 'shuffle' and not many:
            k = max(0, ins['mask'][0])
            return self.expression({'op': 'extract', 'args': [args[k // lanes(t[0])], ['k', 'i32', k % lanes(t[0])]]}, d)
        if op == 'shuffle':
            picks = ', '.join(str(max(0, m)) for m in ins['mask'])
            as_ = {'p': 'i64', 'i1': 'i8'}.get(element(d))
            if as_:
                u = odin(wide(lanes(t[0]), as_))
                go = f'transmute({u})' if as_ == 'i64' else f'({u})'
                x = f'intrinsics.simd_shuffle({go}({v[0]}), {go}({v[1]}), {picks})'
                return f'transmute({odin(d)}){x}' if as_ == 'i64' else self.flags(d, x)
            return f'intrinsics.simd_shuffle({v[0]}, {v[1]}, {picks})'
        if op == 'permute':
            if d == 'v64i8':
                self.features.add('avx512vbmi')
            i = odin(t[1])
            return f'{self.llvm("x86." + PERMUTE[d], [odin(d), i], odin(d))}({v[0]}, {v[1]})'
        if op == 'permute2':
            return f'{self.llvm("x86." + PERMUTE2[d], [odin(d), odin(t[2]), odin(d)], odin(d))}({v[0]}, {v[2]}, {v[1]})'
        if op == 'permute.bytes':
            return f'{self.llvm("x86." + {16: "ssse3.pshuf.b.128", 32: "avx2.pshuf.b", 64: "avx512.pshuf.b.512"}[lanes(d)], [odin(d)] * 2, odin(d))}({v[0]}, {v[1]})'
        if op in ('compress', 'expand'):
            mask = f'i{max(8, lanes(d))}'
            return f'{self.pack(op, d)}({v[0]}, {v[2]}, u64({self.bits(t[1], mask, v[1])}))'
        if op == 'scalef':
            return f'{self.llvm("x86.avx512.mask.scalef.ps.512", [odin(d)] * 3 + ["u16", "i32"], odin(d))}({v[0]}, {v[1]}, {odin(d)}{{}}, max(u16), 4)'
        if op.startswith('reduce.'):
            how = op[7:]
            if how in ('fadd', 'fmul'):
                return f'{self.llvm(f"vector.reduce.{how}.{suffix(t[1])}", [odin(d), odin(t[1])], odin(d))}({v[0]}, {v[1]})'
            if element(t[0]) == 'i1':
                w = odin(f'i{max(8, lanes(t[0]))}')
                bits, full = self.bits(t[0], f'i{max(8, lanes(t[0]))}', v[0]), (1 << lanes(t[0])) - 1
                if how in ('and', 'umin', 'smax'):
                    return f'({bits} == {full})'
                if how in ('or', 'umax', 'smin'):
                    return f'({bits} != 0)'
                return f'({self.llvm("ctpop.i" + w[1:], [w], w)}({bits}) & 1 != 0)'
            name = {'minnum': 'fmin', 'maxnum': 'fmax'}.get(how, how)
            return f'{self.llvm(f"vector.reduce.{name}.{suffix(t[0])}", [odin(t[0])], odin(d))}({v[0]})'
        if op == 'ptradd':
            if many:
                u = odin(wide(lanes(d), 'i64'))
                return f'transmute({odin(d)})(transmute({u})({v[0]}) + {v[1]})'
            by = args[1][2] if args[1][0] == 'k' else None
            by = f'int({v[1]})' if by is None else str((int(by) + (1 << 63)) % (1 << 64) - (1 << 63))
            return f'rawptr(intrinsics.ptr_offset((^u8)({v[0]}), {by}))'
        if op == 'load':
            return self.load(d, v[0], ins['align'])
        if op in ('mload', 'gather', 'mload.expand'):
            return f'intrinsics.simd_{ {"mload": "masked_load", "mload.expand": "masked_expand_load"}.get(op, op)}({v[0]}, {v[2]}, {v[1]})'
        if op.startswith('atomic.'):
            return self.atomic(op[7:], d, v, ORDER[ins['order']])
        return self.cast(op, t[0], d, v[0])

    def extreme(self, args, d, v):
        """a > b ? a : b is the processor's own max(a, b), and gives b if one is no number. The game counts on that: max(max(0, x), 0) makes
        0 of no number. LLVM makes one max of the two and forgets it, if it sees them as comparison and choice."""
        c = self.compared.get(args[0][1]) if args[0][0] == 'r' else None
        if not c or d not in EXTREME or c['op'] not in ('fcmp.ogt', 'fcmp.olt'):
            return None
        if c['args'] == args[1:]:
            how, a, b = 'max' if c['op'] == 'fcmp.ogt' else 'min', v[1], v[2]
        elif c['args'] == args[:0:-1]:  # a > b ? b : a is b < a ? b : a
            how, a, b = 'min' if c['op'] == 'fcmp.ogt' else 'max', v[1], v[2]
        else:
            return None
        name, t = EXTREME[d].replace('#', how), d if d[0] == 'v' else 'v4f32' if d == 'f32' else 'v2f64'
        own = self.llvm('x86.' + name, [odin(t)] * 2 + ['i32'] * name.endswith('.512'), odin(t))
        x = f'{own}(({odin(t)})({a}), ({odin(t)})({b}){", 4" * name.endswith(".512")})'
        return x if t == d else f'intrinsics.simd_extract({x}, 0)'

    def x86_int(self, s, d, v, u):
        """The processor's own conversion. What does not fit becomes the smallest number, or without a sign (u) the largest. C++ promises
        nothing there, but pictures show it. Nor does Odin's conversion: its compiler makes a plain floor() of a floor() to i32 and back."""
        f64, size = element(s) == 'f64', lanes(s) * BITS[element(s)]
        if d[0] != 'v':
            name, lane = 's' + 'sd'[f64] + '2' + u + 'si' + {'i32': '', 'i64': '64'}[d], '#simd[2]f64' if f64 else '#simd[4]f32'
            if u:
                return f'{self.llvm("x86.avx512.cvtt" + name, [lane, "i32"], odin(d))}(({lane})({v}), 4)'
            return f'{self.llvm(("x86.sse2.cvtt" if f64 else "x86.sse.cvtt") + name, [lane], odin(d))}(({lane})({v}))'
        if d == 'v2i32':  # the instruction gives four lanes, of which two count
            x = self.x86_int('v4f32', 'v4i32', f'intrinsics.simd_shuffle({v}, {v}, 0, 1, 0, 1)', u) if not f64 else self.x86_int(s, 'v4i32', v, u)
            return f'intrinsics.simd_shuffle({x}, {x}, 0, 1)'
        short = {'v4f32': 'x86.sse2.cvttps2dq', 'v8f32': 'x86.avx.cvtt.ps2dq.256', 'v2f64': 'x86.sse2.cvttpd2dq', 'v4f64': 'x86.avx.cvtt.pd2dq.256'}
        if element(d) == 'i32' and not u and s in short:
            return f'{self.llvm(short[s], [odin(s)], odin(d))}({v})'
        mask = f'u{max(8, lanes(s))}'
        how, last = ([mask, 'i32'], ', 4') if size == 512 else ([mask], '')  # 512 bits also say how to round
        name = f'x86.avx512.mask.cvttp{"sd"[f64]}2{u}{"dq" if element(d) == "i32" else "qq"}.{size}'
        return f'{self.llvm(name, [odin(s), odin(d), *how], odin(d))}({v}, {odin(d)}{{}}, max({mask}){last})'

    def load(self, d, p, align):
        e, size = element(d), lanes(d) * max(1, BITS[element(d)] // 8)
        t = odin(wide(lanes(d), 'i8')) if e == 'i1' else odin(d)
        x = f'(^{t})({p})^' if align >= size else f'intrinsics.unaligned_load((^{t})({p}))'
        return x if e != 'i1' else f'({x} & 1 != 0)' if d[0] != 'v' else self.flags(d, x)

    def store(self, s, p, v, align):
        e, size = element(s), lanes(s) * max(1, BITS[element(s)] // 8)
        t = odin(wide(lanes(s), 'i8')) if e == 'i1' else odin(s)
        if e == 'i1':
            v = f'({t})({v})'
        return f'(^{t})({p})^ = {v}' if align >= size else f'intrinsics.unaligned_store((^{t})({p}), {v})'

    def atomic(self, op, d, v, order):
        t = 'u8' if d == 'i1' else 'uintptr' if d == 'p' else odin(d)
        to = (lambda x: x) if t == odin(d) else (lambda x: f'{t}({x})')
        back = (lambda x: x) if t == odin(d) else (lambda x: f'({x} != 0)') if d == 'i1' else (lambda x: f'rawptr({x})')
        at = f'(^{t})(at({v[0]}))'
        if op == 'load':
            return back(f'intrinsics.atomic_load_explicit({at}, .{order})')
        name = {'xchg': 'exchange'}.get(op, op)
        return back(f'intrinsics.atomic_{name}_explicit({at}, {to(v[1])}, .{order})')

    # Calls

    def call(self, ins):
        """The call, and what its result needs around it."""
        args = [self.value(a) for a in ins['args']]
        types = [self.type(a) for a in ins['args']]
        name, ret = ins['name'], ins['dst']
        r = 'v' if ret < 0 else self.types[ret]
        inner = name[:3] == 'pxf' and not self.signatures[name]['export']
        if 'thread' in ins:  # where a variable of this thread lies
            self.data.add(ins['thread'])
            return f'rawptr(uintptr({self.llvm("thread.pointer", [], "rawptr")}()) + uintptr(int((^i32)(&{ins["thread"]})^)))'
        self.calls.add(name) if name[:3] in ('pxf', 'pxe') else None
        if inner:
            return f'{name}({", ".join(args)})'
        args = [f'u8({v})' if t == 'i1' else v for v, t in zip(args, types)]
        ctypes = ['u8' if t == 'i1' else odin(t) for t in types]
        cret = '' if r == 'v' else ' -> ' + ('u8' if r == 'i1' else odin(r))
        if ins['op'] == 'calli':
            sign = 'proc "c" (' + ', '.join(ctypes[:-1]) + ')' + cret
            x = f'(transmute({sign})({args[-1]}))({", ".join(args[:-1])})'
        else:
            if name[:3] == 'pxc':
                symbol = self.symbols.get(name)
                own = name
                if symbol and not {'i1', 'i8', 'i16'} & {*types, r}:
                    own = 'c_' + re.sub(r'\W', '_', symbol)
                    clash = f'@(link_name="{symbol}") {own} :: '
                else:
                    clash = f'{name} :: '
                text = clash + 'proc "c" (' + ', '.join(f'a{i}: {t}' for i, t in enumerate(ctypes)) + ')' + cret + ' ---'
                if self.foreign.setdefault(own, text) != text:  # the same C function with two signatures
                    own = name
                    self.foreign[own] = f'{name} :: ' + text.split(' :: ', 1)[1]
                name = own
            x = f'{name}({", ".join(args)})'
        return f'({x} & 1 != 0)' if r == 'i1' else x

    def instruction(self, ins):
        op, d = ins['op'], ins['dst']
        if op == 'frame':
            return [f'm{d}: struct #align({ins["align"]}) {{b: [{ins["bytes"]}]u8}} = ---', f'r{d}{self.define(d)}rawptr(&m{d})']
        v = lambda i: self.value(ins['args'][i])
        t = lambda i: self.type(ins['args'][i])
        if op in ('call', 'calli'):
            x = self.call(ins)
            if 'dsts' in ins:
                names = ', '.join(f'r{k}' for k in ins['dsts'])
                for k in ins['dsts']:
                    self.local.discard(k)
                return [f'{names} = {x}']
            return [x] if d < 0 else [f'r{d}{self.define(d)}{x}']
        if op == 'store':
            return [self.store(t(1), v(0), v(1), ins['align'])]
        if op in ('mstore', 'scatter', 'mstore.compress'):
            return [f'intrinsics.simd_{ {"mstore": "masked_store", "mstore.compress": "masked_compress_store"}.get(op, op)}({v(0)}, {v(2)}, {v(1)})']
        if op == 'memcpy':
            return [f'intrinsics.mem_copy_non_overlapping({v(0)}, {v(1)}, int({v(2)}))']
        if op == 'memmove':
            return [f'intrinsics.mem_copy({v(0)}, {v(1)}, int({v(2)}))']
        if op == 'memset':
            return [f'{self.llvm("memset.p0.i64", ["rawptr", "u8", "u64", "bool"], "")}({v(0)}, {v(1)}, {v(2)}, false)']
        if op == 'atomic.store':
            s = t(1)
            u = 'u8' if s == 'i1' else 'uintptr' if s == 'p' else odin(s)
            x = v(1) if u == odin(s) else f'{u}({v(1)})'
            return [f'intrinsics.atomic_store_explicit((^{u})(at({v(0)})), {x}, .{ORDER[ins["order"]]})']
        if op == 'fence':
            return [f'intrinsics.atomic_thread_fence(.{ORDER[ins["order"]]})']
        if op == 'trap':
            return ['if true { intrinsics.trap() }']
        if op == 'atomic.cmpxchg':
            s, order = self.types[d], ORDER[ins['order']]
            u = 'uintptr' if s == 'p' else odin(s)
            x = f'intrinsics.atomic_compare_exchange_strong_explicit((^{u})(at({v(0)})), {u}({v(1)}), {u}({v(2)}), .{order}, .{ {"Release": "Relaxed", "Acq_Rel": "Acquire"}.get(order, order)})'
            return [f'o{d}, _ := {x}', f'r{d}{self.define(d)}{odin(s)}(o{d})']
        x = self.expression(ins, self.types[d])
        return [f'r{d}{self.define(d)}{x}']

    def define(self, d):
        return ' := ' if d in self.local else ' = '

    # Control

    def jump(self, to):
        return [f'continue l{to}' if self.scopes[to] == 'loop' else f'break b{to}']

    def go(self, edge):
        copies = [(f'r{d}', self.value(a)) for d, a in edge['copies']]
        out = []
        if copies:
            targets = {d for d, _ in copies}
            if any(v in targets and v != d for d, v in copies):  # all are read before one is written
                out = [f't_{d} := {v}' for d, v in copies] + [f'{d} = t_{d}' for d, _ in copies]
                out = ['{', *out, '}']
            else:
                out = [f'{d} = {v}' for d, v in copies if d != v]
        if 'pick' in edge:
            out.append(f'pick = {edge["pick"]}')
        return out + self.jump(edge['to'])

    def end(self, term):
        op = term['op']
        if op == 'ret':
            v = [self.value(a) for a in term['args']]
            if self.fn['export'] and self.fn['rets'] == ['i1']:
                v = [f'u8({v[0]})']
            return ['return ' + ', '.join(v) if v else 'return']
        if op == 'unreachable':
            return ['intrinsics.trap()']
        if op == 'br':
            return self.go(term['edge'])
        if op == 'cbr':
            return [f'if {self.value(term["cond"])} {{', *self.go(term['yes']), '} else {', *self.go(term['no']), '}']
        t, out = odin(self.type(term['cond'])), [f'switch {self.value(term["cond"])} {{']
        for value, edge in term['cases']:
            out += [f'case {t}({value}):', *self.go(edge)]
        return out + ['case:', *self.go(term['default']), '}']

    def block(self, i):
        b = self.blocks[i]
        self.compared = {ins['dst']: ins for ins in b['ops'] if ins['op'].startswith('fcmp.')}
        return [l for ins in b['ops'] for l in self.instruction(ins)] + self.end(b['term'])

    def short_lived(self):
        """Registers that only their own block uses can be declared there."""
        owner = [None] * len(self.types)
        def read(a, b):
            if a[0] == 'r' and owner[a[1]] != b:
                owner[a[1]] = -1
        for i in range(self.fn['nargs']):
            owner[i] = -1
        for b in self.blocks:
            i, term = b['id'], b['term']
            for ins in b['ops']:
                for a in ins['args']:
                    read(a, i)
                for d in ins.get('dsts', [ins['dst']]):
                    if d >= 0:
                        owner[d] = i if owner[d] is None and 'dsts' not in ins else -1
            for a in [*term.get('args', []), *([term['cond']] if 'cond' in term else [])]:
                read(a, i)
            for e in edges(term):
                for d, a in e['copies']:
                    owner[d] = -1
                    read(a, i)
        return {r for r, b in enumerate(owner) if b is not None and b >= 0}

    def meet(self, before, after):
        """All jumps from before to after go through one new block, which sends them on."""
        meeting, targets = len(self.blocks), {}
        for i in before:
            for e in edges(self.blocks[i]['term']):
                if e['to'] in after:
                    e.setdefault('pick', e['to'])
                    targets[e['pick']] = e['to']
                    e['to'] = meeting
        ways = [[pick, {'to': to, 'copies': []}] for pick, to in sorted(targets.items())]
        self.blocks.append({'id': meeting, 'ops': [], 'term': {'op': 'switch', 'cond': ['pick'], 'cases': ways[1:], 'default': ways[0][1]}})
        self.picks = True

    def body(self):
        while True:
            graph = [[e['to'] for e in edges(b['term'])] for b in self.blocks]
            if len(graph) == 1 and not graph[0]:
                return self.block(0)
            events, before, after = layout(graph)
            if events:
                break
            self.meet(before, after)
        out = ['pick: u32 = ---'] if self.picks else []
        for at, (what, i, *_) in enumerate(events):
            if what == 'block':
                out += self.block(i)
            elif what == 'end':
                del self.scopes[i]
                out.append('}')
            else:
                self.scopes[i] = what
                out.append(f'l{i}: for {{' if what == 'loop' else f'b{i}: {{')
                if what == 'loop' and self.wraps(events, at):
                    out.append(f'{self.llvm("var.annotation.p0.p0", ["rawptr", "rawptr", "rawptr", "u32", "rawptr"], "")}(nil, nil, nil, 0, nil)')
        if events[-1][0] == 'end':
            out.append('intrinsics.trap()')
        return out

    def wraps(self, events, at):
        """Whether an index in this loop may wrap within a few bits, `(x + 1) & 127`. LLVM 20 reads several numbers from there at
        once, as if it did not. It leaves a loop alone that has a call it does not know, and this one makes no machine code."""
        deep, found = 0, False
        for what, i, *_ in events[at:]:
            deep += (what in ('path', 'loop')) - (what == 'end')
            if not deep:
                return found
            for ins in self.blocks[i]['ops'] if what == 'block' else []:
                t = self.types[ins['dst']] if ins['dst'] >= 0 else self.type(ins['args'][-1]) if ins['args'] else 'i64'
                if t[0] == 'v':
                    return False  # nor does it touch loops that have lanes already
                if ins['op'] == 'and':
                    k = ins['args'][1]
                    found |= t != 'i1' and k[0] == 'k' and int(k[2]) & int(k[2]) + 1 == 0
                else:
                    found |= ins['op'] == 'trunc' and t in ('i8', 'i16') or ins['op'] == 'call' and ins['name'][:3] == 'pxf'  # it may come here

    def head(self):
        """The name and signature, without a body."""
        n, export, rets = self.fn['nargs'], self.fn['export'], self.fn['rets']
        return signature(self.name, self.types[:n], rets, export)

    def source(self, visible):
        self.local = self.short_lived()
        body = self.body()
        n, export = self.fn['nargs'], self.fn['export']
        rows = []
        for i, t in enumerate(self.types):
            if i < n:
                if export and t == 'i1':
                    rows.append(f'r{i} := a{i} & 1 != 0')
            elif i not in self.local:
                rows.append(f'r{i}: {odin(t)} = ---')
        marks = ['@(export)' if visible else '@(private)', *(f'@(enable_target_feature="{f}")' for f in sorted(self.features))]
        return '\n'.join([*marks, self.head() + ' #no_bounds_check {', *rows, *body, '}', ''])


def signature(name, args, rets, export):
    c = lambda t: 'u8' if t == 'i1' else odin(t)
    if export:
        a = ', '.join(f'{"a" if t == "i1" else "r"}{i}: {c(t)}' for i, t in enumerate(args))
        return f'{name} :: proc "c" ({a})' + (f' -> {c(rets[0])}' if rets else '')
    a = ', '.join(f'r{i}: {odin(t)}' for i, t in enumerate(args))
    r = '' if not rets else f' -> {odin(rets[0])}' if len(rets) == 1 else ' -> (' + ', '.join(odin(t) for t in rets) + ')'
    return f'{name} :: proc "contextless" ({a}){r}'


def module(package, functions, visible, signatures, base, count):
    """Functions as one source file. visible: those that other files call."""
    bodies = [f.source(f.fn['export'] or f.name in visible) for f in functions]
    own = {f.name for f in functions}
    foreign, data, calls, helpers = {}, set(), set(), {}
    for f in functions:
        helpers |= f.helpers
        for k, text in f.foreign.items():
            if foreign.setdefault(k, text) != text:
                raise ValueError(f'{k} with two signatures')
        data |= f.data
        calls |= f.calls
    out = [f'package {package}', 'import "base:intrinsics"', '@(default_calling_convention="none") foreign _ {', *(v for k, v in sorted(foreign.items()) if k.startswith('l_')), '}', 'foreign _ {']
    out += [v for k, v in sorted(foreign.items()) if not k.startswith('l_')]
    out += [f'{d}: u8' for d in sorted(data)]
    if any(f.table for f in functions):
        out.append(f'pxt{base}: [{count}]rawptr')
    for n in sorted(calls - own):
        s = signatures[n]
        out.append(signature(n, s['args'], s['rets'], s['export']) + ' ---')
    out.append('}\nat :: #force_inline proc "contextless" (p: rawptr) -> rawptr { return p }  // hides from Odin that data is declared as bytes')
    return '\n'.join([*out, *helpers.values(), *bodies])
