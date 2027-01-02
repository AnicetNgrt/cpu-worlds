"""Turns functions of a stream (ports/translate/README.md) into the source of one Blood package.

Vectors stay whole: 16 lanes of f32 are a `simd<f32, 16>`. Blood's library has functions for some widths only, so what is missing is
written here from arrays and from the integer vectors, as small inlined functions that every package gets if it needs them.
Loops and branches are made again from the blocks: Blood has no labels, so a jump over more than one loop sets `go` first.
"""
import re, sys
from collections import Counter, defaultdict

sys.setrecursionlimit(1 << 20)
SCALAR = {'p': 'u64', 'i1': 'bool', 'i8': 'u8', 'i16': 'u16', 'i32': 'u32', 'i64': 'u64', 'f32': 'f32', 'f64': 'f64'}
BITS = {'p': 64, 'i1': 8, 'i8': 8, 'i16': 16, 'i32': 32, 'i64': 64, 'f32': 32, 'f64': 64}
LIBRARY = {'bool': (2, 4, 8, 16, 32, 64), 'u8': (16, 32, 64), 'u16': (16,), 'u32': (4, 8, 16), 'u64': (2, 4, 8), 'f32': (2, 4, 8), 'f64': (2, 4)}  # widths that std.simd has functions for
BINARY = {'add': '+', 'sub': '-', 'mul': '*', 'and': '&', 'or': '|', 'xor': '^', 'shl': '<<', 'lshr': '>>', 'fadd': '+', 'fsub': '-', 'fmul': '*', 'fdiv': '/'}
COMPARE = {'eq': '==', 'ne': '!=', 'gt': '>', 'ge': '>=', 'lt': '<', 'le': '<='}
UNARY = {'sqrt': 'sqrt', 'floor': 'floor', 'ceil': 'ceil', 'ftrunc': 'trunc', 'rint': 'round_ties_even', 'round': 'round', 'fabs': 'abs'}
COUNT = {'ctlz': 'leading_zeros', 'cttz': 'trailing_zeros', 'ctpop': 'popcount', 'bswap': 'swap_bytes', 'bitreverse': 'reverse_bits'}
# Functions of the C library that are the same for everybody. All others are called through the bridge: a town can have its own.
MATH = {n + f for n in ('sin', 'cos', 'tan', 'asin', 'acos', 'atan', 'atan2', 'sinh', 'cosh', 'tanh', 'exp', 'exp2', 'expm1', 'log', 'log2', 'log10', 'log1p', 'pow', 'cbrt', 'hypot') for f in ('', 'f')}
PERMUTES = {('permute', 'v16f32'), ('permute', 'v16i32'), ('permute', 'v8f32'), ('permute', 'v8i32'), ('permute2', 'v16f32'), ('permute2', 'v16i32')}  # one instruction each
IMPURE = ('store', 'mstore', 'scatter', 'mem', 'atomic', 'fence', 'call', 'trap', 'frame')
FFI = ' needs { Native, std.Unsafe }'


def lanes(t):
    m = re.match(r'v(\d+)', t)
    return int(m[1]) if m else 1


def element(t):
    return re.sub(r'^v\d+', '', t) if t != 'v' else t


def size(t):
    return lanes(t) * BITS[element(t)] // 8


def ty(t):
    e, n = SCALAR[element(t)], lanes(t)
    return e if n == 1 else f'simd<{e}, {n}>'


def array(t):
    return f'[{SCALAR[element(t)]}; {lanes(t)}]'


def word(t):  # the same bits as whole numbers
    e = {'f32': 'i32', 'f64': 'i64', 'p': 'i64'}.get(element(t), element(t))
    return e if lanes(t) == 1 else f'v{lanes(t)}{e}'


def known(t):
    return lanes(t) in LIBRARY[SCALAR[element(t)]]


def std(t):
    return f'std.simd.{SCALAR[element(t)]}x{lanes(t)}'


def number(e, bits):
    bits = int(bits)
    if e == 'i1':
        return 'true' if bits & 1 else 'false'
    if e in ('f32', 'f64'):
        return f'std.{e}.from_bits({bits}u{BITS[e]})'
    return f'{bits & (1 << BITS[e]) - 1}{SCALAR[e]}'


class Package:
    """Functions that are compiled together. `foreign`: signatures of functions of other packages, `imports`: those of the bridge."""

    def __init__(self, name, functions, signatures, imports, globals_, march):
        self.v4 = march == 'x86-64-v4'
        self.name, self.functions, self.signatures, self.imports, self.globals = name, functions, signatures, imports, globals_
        self.own = {f['name'] for f in functions}
        self.helpers, self.externs, self.stubs, self.rooms, self.addresses, self.forms = {}, {}, set(), set(), set(), {}

    # Small functions, each written once.
    def helper(self, name, params, ret, body, form=None):
        """`form`: the op that it is, for lanes.py."""
        if name not in self.helpers:
            if form:
                self.forms[name] = form
            self.helpers[name] = None  # helpers may need others: keep the order in which they were asked for
            lines = body() if callable(body) else body
            self.helpers[name] = f'@inline(always)\n@overflow(wrap)\npriv fn {name}({params}){" -> " + ret if ret else ""}{FFI} {{\n    {lines}\n}}\n'
        return name

    def room(self, bytes_, align=64):
        self.rooms.add((bytes_, align))
        self.externs[f'room{bytes_}a{align}'] = f'fn room{bytes_}a{align}(mut s: Room{bytes_}a{align}) -> u64 = "blood_room{bytes_}a{align}";'
        return f'{bytes_}a{align}'

    def cast(self, a, b, bytes_):
        """The same bits as another type, by way of memory. build.py writes the same in two lines of LLVM code, because there are so many."""
        name = f'as{bytes_}_' + re.sub(r'\W+', '_', f'{a}_to_{b}').strip('_')
        r = self.room(bytes_)
        return self.helper(name, f'x: {a}', b, f'let s = Room{r} {{ b: [0; {bytes_}] }}\n    let p = Native.room{r}(mut s)\n    std.ffi.MutPtr.from_raw<{a}>(p).write(x)\n    let y = std.ffi.Ptr.from_raw<{b}>(p).read()\n    y')

    def drop(self, t, x):
        """A result that nobody reads. `let _` would count as a variable, see shelf."""
        return f"{self.helper(f'drop_{t}', f'_x: {ty(t)}', '', '')}({x})"

    def bitcast(self, x, a, b):
        return x if ty(a) == ty(b) else f'{self.cast(ty(a), ty(b), size(a))}({x})'

    def arr(self, x, t):  # vector to array
        return f'{std(t)}.to_array({x})' if known(t) else f'{self.cast(ty(t), array(t), size(t))}({x})'

    def vec(self, x, t):  # array to vector
        return f'{std(t)}.from_array({x})' if known(t) else f'{self.cast(array(t), ty(t), size(t))}({x})'

    def each(self, name, types, out, one, form=None):
        """A helper that works lane by lane: one(i, 'a[i]', 'b[i]', ...) gives lane i of the result."""
        n = lanes(out)

        def body():
            s = [f'let {v}s = {self.arr(v, t)}' if lanes(t) > 1 else f'let {v}s = {v}' for v, t in zip('abcd', types)]
            args = lambda i: [f'{v}s[{i}]' if lanes(t) > 1 else f'{v}s' for v, t in zip('abcd', types)]
            s.append(self.vec('[' + ', '.join(one(i, *args(i)) for i in range(n)) + ']', out))
            return '\n    '.join(s)
        return self.helper(name, ', '.join(f'{v}: {ty(t)}' for v, t in zip('abcd', types)), ty(out), body, form)

    def splat(self, t, x):
        e = element(t)
        if known(t):
            return f'{std(t)}.splat({x})'
        if known(word(t)):
            return self.bitcast(f'{std(word(t))}.splat({x}.to_bits())', word(t), t)
        return f"{self.each(f'splat_{t}', [e], t, lambda i, a: a)}({x})"

    def constant(self, a):
        t, v = a[1], a[2]
        if lanes(t) == 1:
            return number(t, v)
        e = element(t)
        if isinstance(v, list) and len(set(v)) > 1:
            w = word(t)
            if e != 'i1' and known(w) and not known(t):
                return self.bitcast(self.vec('[' + ', '.join(number(element(w), x) for x in v) + ']', w), w, t)
            return self.vec('[' + ', '.join(number(e, x) for x in v) + ']', t)
        v = v[0] if isinstance(v, list) else v
        return self.splat(t, number(e, v))

    def select(self, t, m, a, b):
        """Lane by lane. m has as many lanes as t."""
        n, e = lanes(t), element(t)
        if e == 'i1':
            f = self.helper(f'select_{t}', f'm: {ty(t)}, a: {ty(t)}, b: {ty(t)}', ty(t), lambda: f'(m & a) | ((m ^ {self.splat(t, "true")}) & b)')
        elif known(t):
            f = f'{std(t)}.select'
        elif known(word(t)):
            w = word(t)
            f = self.helper(f'select_{t}', f'm: simd<bool, {n}>, a: {ty(t)}, b: {ty(t)}', ty(t), lambda: self.bitcast(f'{std(w)}.select(m, {self.bitcast("a", t, w)}, {self.bitcast("b", t, w)})', w, t))
        else:
            f = self.each(f'select_{t}', [f'v{n}i1', t, t], t, lambda i, m, a, b: f'if {m} {{ {a} }} else {{ {b} }}')
        return f'{f}({m}, {a}, {b})'

    def signed(self, t, x):  # the same bits as numbers with a sign
        e, n = element(t), lanes(t)
        b = 'i' + str(BITS[e])
        return f'{x}.to_{b}()' if n == 1 else f'{self.cast(ty(t), f"simd<{b}, {n}>", size(t))}({x})'

    def unsigned(self, t, x):
        e, n = element(t), lanes(t)
        return f'{x}.to_{SCALAR[e]}()' if n == 1 else f'{self.cast(f"simd<i{BITS[e]}, {n}>", ty(t), size(t))}({x})'

    def compare(self, k, t, a, b):
        family, how = k.split('.')
        n = lanes(t)
        if family == 'icmp':
            if how[0] == 's':
                return f'{self.signed(t, a)} {COMPARE[how[1:]]} {self.signed(t, b)}'
            if element(t) == 'i1' and n == 1 and how in ('eq', 'ne'):
                return f'{a} {COMPARE[how]} {b}'
            return f'{a} {COMPARE[how[-2:]]} {b}'
        no = (lambda x: f'!({x})') if n == 1 else (lambda x: f'({x}) ^ {self.splat(f"v{n}i1", "true")}')
        either, both = ('||', '&&') if n == 1 else ('|', '&')
        if how in ('ogt', 'oge', 'olt', 'ole', 'oeq'):
            return f'{a} {COMPARE[how[1:]]} {b}'
        if how == 'une':
            return f'{a} != {b}'
        if how in ('ugt', 'uge', 'ult', 'ule'):
            return no(f'{a} {COMPARE[{"ugt": "le", "uge": "lt", "ult": "ge", "ule": "gt"}[how]]} {b}')
        if how in ('one', 'ueq'):
            x = f'({a} < {b}) {either} ({a} > {b})'
            return x if how == 'one' else no(x)
        x = f'({a} == {a}) {both} ({b} == {b})'
        return x if how == 'ord' else no(x)

    def unary(self, k, t, x):
        n, e = lanes(t), element(t)
        if n == 1:
            return f'{x}.{UNARY[k]}()'
        if k == 'fabs':
            w = word(t)
            return self.bitcast(f'({self.bitcast(x, t, w)} & {self.constant(["k", w, (1 << BITS[e] - 1) - 1])})', w, t)
        return f"{self.each(f'{k}_{t}', [t], t, lambda i, a: f'{a}.{UNARY[k]}()', (k, t, (t,), 0, ()))}({x})"

    def extreme(self, k, t, a, b):  # smin smax umin umax minnum maxnum
        less = 'lt' if 'min' in k else 'gt'
        if k in ('minnum', 'maxnum'):
            test = self.compare('fcmp.o' + less, t, 'a', 'b')
            test = f'({test}) {"||" if lanes(t) == 1 else "|"} (b != b)'
        else:
            test = self.compare('icmp.' + k[0] + less, t, 'a', 'b')
        body = f'if {test} {{ a }} else {{ b }}' if lanes(t) == 1 else f'let m = {test}\n    ' + self.select(t, 'm', 'a', 'b')
        return f"{self.helper(f'{k}_{t}', f'a: {ty(t)}, b: {ty(t)}', ty(t), body)}({a}, {b})"

    def one(self, k, a, b, x):
        """A conversion of one value."""
        A, B = SCALAR[a], SCALAR[b]
        one, minus = (number(b, x if b == 'f32' else y) for x, y in ((0x3f800000, 0x3ff0000000000000), (0xbf800000, 0xbff0000000000000))) if b[0] == 'f' else ('', '')
        if a == 'i1' and k in ('zext', 'uitofp'):
            return f'if {x} {{ {number(b, 1) if k == "zext" else one} }} else {{ {number(b, 0)} }}'
        if a == 'i1' and k in ('sext', 'sitofp'):
            return f'if {x} {{ {number(b, (1 << BITS[b]) - 1) if k == "sext" else minus} }} else {{ {number(b, 0)} }}'
        if b == 'i1':  # trunc
            return f'({x} & 1{A}) != 0{A}' if k == 'trunc' else f'{x}.to_u32() != 0u32'
        if k in ('sext', 'sitofp'):
            return f'{x}.to_i{BITS[a]}().to_{B}()'
        if k in ('fptosi.sat', 'fptoui.sat'):  # what Blood's own conversion does
            return f'{x}.to_{"i" if k[4] == "s" else "u"}{BITS[b]}()' + (f'.to_{B}()' if k[4] == 's' else '')
        if k in ('fptosi', 'fptoui', 'fptosi.x86'):
            return self.whole(k, a, b, x)
        return x if A == B else f'{x}.to_{B}()'

    def whole(self, k, a, b, x):
        """A float as a whole number, towards zero. One that does not fit becomes what the processor's instruction gives:
        the smallest number, or without a sign the largest. Without AVX-512 there is no instruction for one without a sign."""
        A, B, w = SCALAR[a], SCALAR[b], BITS[b]
        if w < 32:  # cut off a longer one
            return f'{self.whole("fptosi", a, "i32", x)}.to_{B}()'
        top = 9223372036854775808  # 2 to the power of 63
        if k == 'fptoui' and not self.v4 and w == 32:  # g++ takes the lower half of the longer signed one
            body = f'if x >= -{top}.0 && x < {top}.0 {{ (x.to_i64().to_u64() & 4294967295u64).to_u32() }} else {{ 0u32 }}'
        elif k == 'fptoui' and not self.v4:  # and here the signed one, or that of what lies above its largest
            body = f'if x >= {top}.0 {{ if x < {2 * top}.0 {{ x.to_u64() }} else {{ 0u64 }} }} else {{ if x >= -{top}.0 {{ x.to_i64().to_u64() }} else {{ {top}u64 }} }}'
        elif k == 'fptoui':
            body = f'if x > -1.0 && x < {1 << w}.0 {{ x.to_{B}() }} else {{ {(1 << w) - 1}{B} }}'
        else:
            body = f'if x >= -{1 << w - 1}.0 && x < {1 << w - 1}.0 {{ x.to_i{w}().to_{B}() }} else {{ {1 << w - 1}{B} }}'
        return self.helper(f'whole_{k[4]}_{a}_{b}', f'x: {A}', B, body, (k + '.v4' * self.v4, b, (a,), 0, ())) + f'({x})'

    def convert(self, k, a, b, x):
        n = lanes(b)
        if n == 1:
            return self.one(k, a, b, x)
        ea, eb = element(a), element(b)
        if ea == 'i1' and k in ('zext', 'sext', 'uitofp', 'sitofp'):
            on = {'zext': 1, 'sext': (1 << BITS[eb]) - 1, 'uitofp': 0x3f800000 if eb == 'f32' else 0x3ff0000000000000, 'sitofp': 0xbf800000 if eb == 'f32' else 0xbff0000000000000}[k]
            return self.select(b, x, self.constant(['k', b, on]), self.constant(['k', b, 0]))
        if eb == 'i1' and k == 'trunc':
            return f'({x} & {self.constant(["k", a, 1])}) != {self.constant(["k", a, 0])}'
        if ty(a) == ty(b):
            return x
        form = k + '.v4' if self.v4 and k in ('fptosi', 'fptoui', 'fptosi.x86') else k
        return f"{self.each(f'{k.replace(chr(46), chr(95))}_{a}_{b}', [a], b, lambda i, v: self.one(k, ea, eb, v), (form, b, (a,), 0, ()))}({x})"

    def bits(self, a, b, x):
        """bitcast. A lane of i1 is one bit there, but one byte in Blood."""
        ea, eb = element(a), element(b)
        if a == b:
            return x
        if 'i1' in (ea, eb) and lanes(a) > 1 and lanes(b) > 1:  # by way of one number
            whole = f'i{lanes(a) * (1 if ea == "i1" else BITS[ea])}'
            return self.bits(whole, b, self.bits(a, whole, x))
        if ea == 'i1' and lanes(a) > 1:
            n = lanes(a)
            if n < 8 or lanes(b) > 1:
                raise ValueError(f'bitcast {a} {b}')
            return f'{std(a)}.bitmask({x})' + ('' if n >= 32 else f'.to_{SCALAR[b]}()')
        if eb == 'i1' and lanes(b) > 1:
            n = lanes(b)
            t = {8: 'v8i32', 16: 'v16i32'}.get(n)
            if t:
                f = self.helper(f'lanes_{b}', f'x: {ty(a)}', ty(b), lambda: f'({self.splat(t, "x.to_u32()")} & {self.constant(["k", t, [1 << i for i in range(n)]])}) != {self.constant(["k", t, 0])}')
            else:
                f = self.each(f'lanes_{b}', [a], b, lambda i, v: f'({v} >> {i}{ty(a)}) & 1{ty(a)} != 0{ty(a)}')
            return f'{f}({x})'
        if lanes(a) == lanes(b) == 1:
            return x if ty(a) == ty(b) else f'{x}.to_bits()' if ea[0] == 'f' else f'std.{b}.from_bits({x})'
        return self.bitcast(x, a, b)

    def aligned(self, t, align):
        n = lanes(t)
        return align >= (min(16, max(size(t), 1)) if n > 1 else BITS[element(t)] // 8)

    def load(self, t, p, align):
        e, n = element(t), lanes(t)
        if t == 'i1':
            return f'std.ffi.Ptr.from_raw<u8>({p}).read() != 0u8'
        if self.aligned(t, align):
            return f'std.ffi.Ptr.from_raw<{ty(t)}>({p}).read()'
        if n > 1 and align >= BITS[e] // 8:
            return self.vec(f'std.ffi.Ptr.from_raw<{array(t)}>({p}).read()', t)
        return f"{self.cast(f'[u8; {size(t)}]', ty(t), size(t))}(std.ffi.Ptr.from_raw<[u8; {size(t)}]>({p}).read())"

    def store(self, t, p, x, align):
        e, n = element(t), lanes(t)
        if t == 'i1':
            return f'std.ffi.MutPtr.from_raw<u8>({p}).write(if {x} {{ 1u8 }} else {{ 0u8 }})'
        if self.aligned(t, align):
            return f'std.ffi.MutPtr.from_raw<{ty(t)}>({p}).write({x})'
        if n > 1 and align >= BITS[e] // 8:
            return f'std.ffi.MutPtr.from_raw<{array(t)}>({p}).write({self.arr(x, t)})'
        return f"std.ffi.MutPtr.from_raw<[u8; {size(t)}]>({p}).write({self.cast(ty(t), f'[u8; {size(t)}]', size(t))}({x}))"

    def extern(self, name, args, ret, symbol=None):
        c = lambda t: 'u8' if t == 'i1' else SCALAR[t]
        self.externs[name] = f'fn {name}({", ".join(f"a{i}: {c(t)}" for i, t in enumerate(args))}){"" if ret == "v" else " -> " + c(ret)} = "{symbol or name}";'
        return name

    def result(self, rets):
        r = [ty(t) for t in rets]
        return '' if not r else f' -> {r[0]}' if len(r) == 1 else f' -> ({", ".join(r)})'

    def signature(self, s):
        """An exported function takes and gives an i1 as a byte, as C does."""
        c = (lambda t: 'u8' if t == 'i1' else ty(t)) if s['export'] else ty
        rets = [('i8' if t == 'i1' and s['export'] else t) for t in s['rets']]
        return f'({", ".join(f"a{i}: {c(t)}" for i, t in enumerate(s["args"]))}){self.result(rets)}'

    def source(self):
        """The package file, its source, and the names of the functions that other packages have to bring."""
        body = []
        for f in self.functions:
            try:
                body += Function(self, f).lines()
            except Exception as e:
                raise ValueError(f"{f['name']} {f['original'][:100]}: {type(e).__name__} {e}") from e
        back = lambda t: f'std.ffi.Ptr.from_raw<{t}>(Native.nothing()).read()'
        self.extern('nothing', [], 'p', 'blood_nothing')
        stubs, calls = [], []
        for n in sorted(self.stubs):  # their body is only here for the compiler, the linker puts the real one in its place
            s = self.signatures[n]
            r = [('u8' if t == 'i1' and s['export'] else ty(t)) for t in s['rets']]
            stubs.append(f'@inline(never)\npriv fn {n}{self.signature(s)}{FFI} {{\n    ' + ('let _ = Native.nothing()' if not r else back(r[0]) if len(r) == 1 else '(' + ', '.join(map(back, r)) + ')') + '\n}\n')
        for f in self.functions:
            s = self.signatures[f['name']]
            calls.append(f'        let _ = {f["name"]}(' + ', '.join(back('u8' if t == 'i1' and s['export'] else ty(t)) for t in s['args']) + ')')
        out = [f'namespace {self.name}', '']
        for b, a in sorted(self.rooms):
            out += [f'@repr(C)\n@align({a})\npub struct Room{b}a{a} {{ b: [u8; {b}] }}']
        out += ['extern service Native {', *(f'    {v}' for _, v in sorted(self.externs.items())), '}', '']
        out += [v for v in self.helpers.values()] + stubs + body
        # Never runs: everything reachable from here is compiled.
        out += ['priv fn all()' + FFI + ' {', *calls, '}', 'pub fn main() {', '    if std.u64.black_box(0u64) != 0u64 { provide { Native } { provide { std.Unsafe } { all() } } }', '}', '']
        symbols = sorted({re.search(r'= "(\w+)"', v)[1] for v in self.externs.values()})
        return f'Package {{ name: "{self.name}", ffi: Ffi {{ symbols: [{", ".join(chr(34) + s + chr(34) for s in symbols)}] }} }}\n', '\n'.join(out), sorted(self.stubs)


class TooMany(ValueError):
    pass


class Frame:
    """A loop around the code that is being written. `on`: where `continue` goes, `out`: where `break` goes, `row`: where it goes with `go`."""
    def __init__(self, on, out, row=()):
        self.on, self.out, self.row, self.through = on, out, row, set()


def flat(lines):
    """`if a { A } else { b  if c { C } else { ... } }` many times over becomes `loop { if a { A break } b  if c { C break } ... break }`.
    It does the same, and Blood runs out of nesting after about 60 of the first. Where a `break` follows anyway, the loop around it serves."""
    inside = lambda l: (len(l) - len(l.lstrip())) // 4

    def close(i, end):
        """The line after i that is as far in."""
        return next((n for n in range(i + 1, end) if inside(lines[n]) == inside(lines[i])), end)

    def split(i, end):
        """Where the `else` of the `if` at i is, if the whole of it ends just before `end`."""
        j = close(i, end) if re.match(r' *if .*\{$', lines[i]) else end
        return j if j < end and lines[j].strip() == '} else {' and close(j, end) == end - 1 else None
    out, i = [], 0
    while i < len(lines):
        k, links, at = inside(lines[i]), [], i
        j = close(i, len(lines)) if re.match(r' *if .*\{$', lines[i]) else None
        e = end = (close(j, len(lines)) if j and j < len(lines) and lines[j].strip() == '} else {' else j or i) + 1
        serves = e < len(lines) and lines[e] == '    ' * k + 'break'
        free = lambda part: any(re.search(r'\bcontinue\b' if serves else r'\b(break|continue)\b', l) for l in part)  # also of loops within: only a chance missed
        while (j := split(at, end)) and not free(lines[at + 1:j]):
            links.append((at, j))
            end, k = end - 1, k + 1
            last = max((n for n in range(j + 1, end) if inside(lines[n]) == k and lines[n].lstrip().startswith('if ')), default=None)
            if last is None or not split(last, end) or free(lines[j + 1:last]):
                break
            at = last
        if len(links) < 8 or free(lines[links[-1][1] + 1:end]):
            out.append(lines[i])
            i += 1
            continue
        base = inside(lines[i]) + (not serves)
        put = lambda part, by: out.extend('    ' * (by + inside(l) - inside(part[0])) + l.lstrip() for l in part)
        if not serves:
            out.append('    ' * (base - 1) + 'loop {')
        for n, (at, j) in enumerate(links):
            put(lines[at:at + 1], base)
            put(flat(lines[at + 1:j]), base + 1)
            out += ['    ' * (base + 1) + 'break', '    ' * base + '}']
            put(flat(lines[j + 1:links[n + 1][0] if n + 1 < len(links) else end]), base)
        if not serves:
            out += ['    ' * base + 'break', '    ' * (base - 1) + '}']
        i = e
    return out


class Function:
    def __init__(self, package, f):
        self.k, self.f, self.types, self.blocks = package, f, f['types'], f['blocks']
        self.s = package.signatures[f['name']]
        self.temp, self.joined = 0, None
        self.made = {o['dst']: o for b in self.blocks for o in b['ops'] if o['dst'] >= 0}
        self.lookups()
        self.extremes()
        self.uses = Counter(a[1] for b in self.blocks for a in self.reads(b) if a[0] == 'r')
        self.graph()

    def lookups(self):
        """A gather from one table: its place and a short number for each lane, as the processor's own instruction takes them. Written out as an
        address for each lane, 16 of them no longer fit in one register, and the lookup becomes two."""
        def of(a, *kinds):
            o = self.made.get(a[1]) if a[0] == 'r' else None
            return o if o and o['op'] in kinds else None
        for o in self.made.values():
            if o['op'] != 'gather' or not (at := of(o['args'][0], 'ptradd')) or not (table := of(at['args'][0], 'splat')):
                continue
            step, scale = at['args'][1], 1
            if (by := of(step, 'mul')) and by['args'][1][0] == 'k' and not isinstance(by['args'][1][2], list):
                step, scale = by['args'][0], int(by['args'][1][2])
            long = of(step, 'sext')
            if long and scale in (1, 2, 4, 8) and element(self.tp(long['args'][0])) == 'i32':
                o['op'], o['args'] = f'gather.{scale}', [table['args'][0], long['args'][0], *o['args'][1:]]

    def extremes(self):
        """The larger or the smaller of two, as the processor takes it: the second, if one is not a number. LLVM 18 makes a single one of max(max(0, x), 0)
        where it is written as a comparison and a choice, and what is not a number then stays. C++ gives the instruction."""
        for o in self.made.values():
            if o['op'] != 'select' or o['args'][0][0] != 'r' or element(self.types[o['dst']])[0] != 'f':
                continue
            test = self.made.get(o['args'][0][1])
            if test and test['op'] in ('fcmp.ogt', 'fcmp.olt') and (o['args'][1:] == test['args'] or o['args'][1:] == test['args'][::-1]):
                o['op'], o['args'] = 'max.x86' if (test['op'] == 'fcmp.ogt') == (o['args'][1:] == test['args']) else 'min.x86', o['args'][1:]

    @staticmethod
    def edges(term):
        k = term['op']
        return [term['edge']] if k == 'br' else [term['yes'], term['no']] if k == 'cbr' else [e for _, e in term['cases']] + [term['default']] if k == 'switch' else []

    def reads(self, b):
        for o in b['ops']:
            yield from o['args']
        t = b['term']
        yield from t.get('args', [])
        if 'cond' in t:
            yield t['cond']
        for e in self.edges(t):
            for _, a in e['copies']:
                yield a

    # The shape of the function: order, dominators, loops.
    def graph(self):
        n = len(self.blocks)
        next_ = [[e['to'] for e in self.edges(b['term'])] for b in self.blocks]
        order, seen, stack = [], [False] * n, [(0, iter(next_[0]))]
        seen[0] = True
        while stack:
            b, it = stack[-1]
            for c in it:
                if not seen[c]:
                    seen[c] = True
                    stack.append((c, iter(next_[c])))
                    break
            else:
                order.append(b)
                stack.pop()
        order.reverse()
        self.rank = rank = {b: i for i, b in enumerate(order)}
        before = defaultdict(list)
        for b in order:
            for c in next_[b]:
                before[c].append(b)
        up = {0: 0}
        changed = True
        while changed:
            changed = False
            for b in order[1:]:
                new = None
                for p in before[b]:
                    if p in up:
                        if new is None:
                            new = p
                        else:
                            q = p
                            while q != new:
                                while rank[q] > rank[new]:
                                    q = up[q]
                                while rank[new] > rank[q]:
                                    new = up[new]
                if up.get(b) != new:
                    up[b], changed = new, True
        self.loops, forward = set(), Counter()
        for b in order:
            for c in next_[b]:
                if rank[c] > rank[b]:
                    forward[c] += 1
                    continue
                q = b
                while q != c and q != 0:
                    q = up[q]
                if q != c:
                    raise ValueError('a loop with two ways in')
                self.loops.add(c)
        self.merge = {b for b in order if forward[b] > 1}
        self.below = defaultdict(list)
        for b in order[1:]:
            if b in self.merge:
                self.below[up[b]].append(b)
        self.leave(order, next_, before, up)
        self.phis = {b: [] for b in order}
        for b in order:
            for e in self.edges(self.blocks[b]['term']):
                if not self.phis[e['to']]:
                    self.phis[e['to']] = [r for r, _ in e['copies']]
                elif len(e['copies']) > len(self.phis[e['to']]):
                    self.phis[e['to']] = [r for r, _ in e['copies']]
        # A copy of a register to itself is left out of an edge, so take all that any edge writes.
        for b in order:
            for e in self.edges(self.blocks[b]['term']):
                have = set(self.phis[e['to']])
                self.phis[e['to']] += [r for r, _ in e['copies'] if r not in have]

    def leave(self, order, next_, before, up):
        """What follows a loop stands after it, not in it. Registers from the loop that are read there are declared before the loop."""
        rank, size_ = self.rank, Counter()
        for b in reversed(order):
            size_[b] += 1
            if b:
                size_[up[b]] += size_[b]
        around = defaultdict(list)  # loops around a block, the outermost first
        for h in sorted(self.loops, key=rank.get):
            stack = [p for p in before[h] if rank[p] >= rank[h]]
            members = {h}
            while stack:
                p = stack.pop()
                if p not in members:
                    members.add(p)
                    stack += before[p]
            for m in members:
                around[m].append(h)
        self.after_loop, self.hoist = defaultdict(list), defaultdict(set)
        home, text = {}, {0: around[0]}  # loops in whose text a block stands
        for b in order[1:]:
            left = next((h for h in around[up[b]] if h not in around[b]), None)
            if left is not None and (size_[b] > 4 or b in self.merge):
                self.after_loop[left].append(b)
                if b in self.merge:
                    self.below[up[b]].remove(b)
                self.merge.add(b)
                text[b] = text[left][:text[left].index(left)] + [h for h in around[b] if h not in text[left]]
            else:
                text[b] = text[up[b]] + [h for h in around[b] if h not in text[up[b]]]
        made = {o['dst']: b for b in order for o in self.blocks[b]['ops'] if o['dst'] >= 0}
        made.update({r: b for b in order for o in self.blocks[b]['ops'] for r in o.get('dsts', [])})
        met = {r: e['to'] for b in order for e in self.edges(self.blocks[b]['term']) for r, _ in e['copies']}  # those of a loop's head stand before it
        for b in order:
            for a in self.reads(self.blocks[b]):
                if a[0] == 'r' and (a[1] in made or a[1] in met):
                    d = made.get(a[1], met.get(a[1]))
                    h = next((h for h in text[d] if h not in text[b] and (a[1] in made or h != d)), None)
                    if h is not None and a[1] not in home:
                        home[a[1]] = h
                    elif h is not None and rank[h] < rank[home[a[1]]]:
                        home[a[1]] = h
        for r, h in home.items():
            self.hoist[h].add(r)
        self.hoisted = set(home)

    def value(self, a):
        if a[0] == 'r':
            return f'r{a[1]}'
        if a[0] == 'g':
            base = self.f['name'][3:-5]
            symbol = self.k.globals[base][a[1]]
            if symbol:
                self.k.addresses.add(symbol)
                return f"Native.{self.k.extern('at_' + symbol, [], 'p', 'blood_at_' + symbol)}()"
            return f"std.ffi.Ptr.from_raw<u64>(Native.{self.k.extern('pxa' + base, [], 'p')}() + {8 * a[1]}u64).read()"
        return self.k.constant(a)

    def tp(self, a):
        return self.types[a[1]] if a[0] == 'r' else 'p' if a[0] == 'g' else a[1]

    def pure(self, o):
        return not o['op'].startswith(IMPURE)

    def op(self, o):
        """Lines for one op."""
        k, d, K = o['op'], o['dst'], self.k
        if k == 'frame':  # room on the stack is a variable of its own
            if not self.uses[d]:
                return []
            n = (o['bytes'] + 7) // 8 * 8
            if self.joined is not None:
                at = (self.joined[0] + o['align'] - 1) // o['align'] * o['align']
                self.joined = at + n, max(self.joined[1], o['align'])
                return [f'let r{d} = r_room + {at}u64']
            align = max(16, o['align'])
            n = (n + align - 1) // align * align  # else the rest of the variable is filled with zeros at each call
            room = K.room(n, align)
            return [f'let f{d} = Room{room} {{ b: [0; {n}] }}', f'let r{d} = Native.room{room}(mut f{d})']
        if d >= 0 and not self.uses[d] and self.pure(o):
            return []
        out = self.types[d] if d >= 0 else 'v'
        t = self.tp(o['args'][0]) if o['args'] else 'v'
        if k == 'insert' and lanes(out) > 1:
            return self.insert(o, out)
        v = [self.value(a) for a in o['args']]
        n = lanes(out) if out != 'v' else 1
        a, b, c = (v + [None] * 3)[:3]
        if k in ('extract', 'insert', 'shuffle') and lanes(t) == 1:  # one lane is a plain value
            x = b if k == 'insert' else a if k == 'extract' or n == 1 else K.splat(out, a)
        elif k == 'shuffle' and n == 1:
            i = max(0, o['mask'][0])
            x = self.lane(t, (a, b)[i // lanes(t)], i % lanes(t))
        elif k in ('compress', 'expand'):
            x = self.squeeze(k, out, v, None)
        elif k == 'mload.expand':
            x = self.squeeze('expand', out, v, min(o['align'], BITS[element(out)] // 8) if 'align' in o else 1)
        elif k == 'mstore.compress':
            return [self.squeeze('compress', self.tp(o['args'][2]), v, min(o['align'], BITS[element(self.tp(o['args'][2]))] // 8) if 'align' in o else 1)]
        elif k == 'permute.bytes':
            f = K.each('permute_bytes_' + out, [out, out], out, lambda i, p, q: f'if {q} >= 128u8 {{ 0u8 }} else {{ as[{i // 16 * 16}u64 + ({q} & 15u8).to_u64()] }}', (k, out, (out, out), 0, ()))
            x = f'{f}({a}, {b})'
        elif k == 'scalef':
            f = K.extern('ldexpf' if element(out) == 'f32' else 'ldexp', [element(out), 'i32'], element(out))
            x = K.each(f'scalef_{out}', [out] * 2, out, lambda i, p, q: f'Native.{f}({p}, {q}.floor().to_i32().to_u32())', (k, out, (out, out), 0, ())) + f'({a}, {b})'
        elif k in BINARY:
            if element(out) == 'i1' and n == 1:
                x = {'and': f'{a} && {b}', 'or': f'{a} || {b}', 'xor': f'{a} != {b}', 'add': f'{a} != {b}', 'sub': f'{a} != {b}', 'mul': f'{a} && {b}'}[k]
            else:
                x = f'{a} {BINARY[k]} {b}'
        elif k == 'ashr':
            x = K.unsigned(out, f'({K.signed(out, a)} >> {K.signed(out, b)})')
        elif k in ('udiv', 'urem', 'sdiv', 'srem'):
            x = self.divide(k, out, o['args'], a, b)
        elif k == 'fneg':
            x = f'-{a}'
        elif k in UNARY:
            x = K.unary(k, out, a)
        elif k in ('minnum', 'maxnum', 'smin', 'smax', 'umin', 'umax'):
            x = K.extreme(k, out, a, b)
        elif k in ('max.x86', 'min.x86'):
            test = K.compare('fcmp.o' + ('gt' if k[1] == 'a' else 'lt'), out, 'a', 'b')
            f = K.helper(f'{k[:3]}_x86_{out}', f'a: {ty(out)}, b: {ty(out)}', ty(out), lambda: f'if {test} {{ a }} else {{ b }}' if n == 1 else f'let m = {test}\n    ' + K.select(out, 'm', 'a', 'b'), (k + '.v4' * K.v4, out, (out, out), 0, ()))
            x = f'{f}({a}, {b})'
        elif k == 'fma':
            f = f'std.{element(out)}.fma' if n == 1 else f'{std(out)}.fma' if known(out) else K.each(f'fma_{out}', [out] * 3, out, lambda i, *q: f'std.{element(out)}.fma({", ".join(q)})', ('fma', out, (out,) * 3, 0, ()))
            x = f'{f}({a}, {b}, {c})'
        elif k == 'frem':
            f = K.extern('fmodf' if element(out) == 'f32' else 'fmod', [element(out)] * 2, element(out))
            x = f'Native.{f}({a}, {b})' if n == 1 else K.each(f'frem_{out}', [out] * 2, out, lambda i, p, q: f'Native.{f}({p}, {q})') + f'({a}, {b})'
        elif k == 'copysign':
            w, high = word(out), 1 << BITS[element(out)] - 1
            one = lambda q: K.bits(out, w, q)
            x = K.bits(w, out, f'(({one(a)} & {K.constant(["k", w, high - 1])}) | ({one(b)} & {K.constant(["k", w, high])}))')
        elif k in COUNT:
            x = f'{a}.{COUNT[k]}()' if n == 1 else K.each(f'{k}_{out}', [out], out, lambda i, q: f'{q}.{COUNT[k]}()') + f'({a})'
        elif k in ('uadd.sat', 'usub.sat', 'sadd.sat', 'ssub.sat'):
            x = f'{self.saturate(k, out)}({a}, {b})'
        elif k in ('fshl', 'fshr'):
            w = BITS[element(out)]
            u = SCALAR[element(out)]
            left = lambda p, q, r: f'if {r} & {w - 1}{u} == 0{u} {{ {p if k == "fshl" else q} }} else {{ ({p} << {f"({r} & {w - 1}{u})" if k == "fshl" else f"({w}{u} - ({r} & {w - 1}{u}))"}) | ({q} >> {f"({w}{u} - ({r} & {w - 1}{u}))" if k == "fshl" else f"({r} & {w - 1}{u})"}) }}'
            if o['args'][0] == o['args'][1] and n == 1:
                x = f'{a}.{"rotate_left" if k == "fshl" else "rotate_right"}({c})'
            elif n == 1:
                x = left(a, b, c)
            else:
                x = K.each(f'{k}_{out}', [out] * 3, out, lambda i, p, q, r: left(p, q, r)) + f'({a}, {b}, {c})'
        elif k.startswith(('icmp.', 'fcmp.')):
            x = K.compare(k, t, a, b)
        elif k == 'select':
            x = f'if {a} {{ {b} }} else {{ {c} }}' if lanes(t) == 1 else K.select(out, a, b, c)
        elif k == 'copy':
            x = a
        elif k == 'bitcast':
            x = K.bits(t, out, a)
        elif k in ('trunc', 'zext', 'sext', 'fptrunc', 'fpext', 'uitofp', 'sitofp', 'fptoui', 'fptosi', 'ptrtoint', 'inttoptr', 'fptosi.x86', 'fptosi.sat', 'fptoui.sat'):
            x = K.convert(k, t, out, a)
        elif k == 'mask':
            m = lanes(t)
            x = f'{std(t)}.bitmask({a})' + ('' if BITS[out] == 32 else f'.to_{SCALAR[out]}()')
        elif k == 'splat':
            x = K.splat(out, a)
        elif k == 'extract':
            i = o['args'][1]
            if i[0] == 'k':
                x = f'{std(t)}.lane({a}, {int(i[2])}u64)' if known(t) else self.lane(t, a, int(i[2]))
            else:
                f = K.helper(f'pick_{t}', f'v: {ty(t)}, i: u64', SCALAR[element(t)], lambda: f'let s = {K.arr("v", t)}\n    s[i & {lanes(t) - 1}u64]')
                x = f'{f}({a}, {b})'
        elif k == 'shuffle':
            x = self.shuffle(o['mask'], t, out, a, b, o['args'][1])
        elif k in ('permute', 'permute2'):
            idx = self.tp(o['args'][-1])
            u = SCALAR[element(idx)]
            m = lanes(t)

            def body():
                s = [f'let s = {K.arr("a", t)}', f'let i = {K.arr("i", idx)}'] + ([f'let z = {K.arr("b", t)}'] if k == 'permute2' else [])
                s.append(K.vec('[' + ', '.join(f's[i[{j}] & {m - 1}{u}]' if k == 'permute' else f'if i[{j}] & {m}{u} == 0{u} {{ s[i[{j}] & {m - 1}{u}] }} else {{ z[i[{j}] & {m - 1}{u}] }}' for j in range(m)).replace('] & ', '].to_u64() & ').replace(f'{m - 1}{u}', f'{m - 1}u64').replace(f'{m}{u} == 0{u}', f'{m}u64 == 0u64') + ']', out))
                return '\n    '.join(s)
            f = K.helper(f'{k}_{t}', f'a: {ty(t)}, ' + (f'b: {ty(t)}, ' if k == 'permute2' else '') + f'i: {ty(idx)}', ty(out), body, (k, out, (t,) * (2 if k == 'permute2' else 1) + (idx,), 0, ()) if (k, out) in PERMUTES else None)
            x = f'{f}({", ".join(v)})'
        elif k.startswith('reduce.'):
            x = self.reduce(k[7:], o, out, v)
        elif k == 'ptradd':
            x = f'{a} + {b}' if lanes(out) > 1 else f"Native.{K.extern('blood_move', ['p', 'i64'], 'p')}({a}, {b})"
        elif k == 'load':
            x = K.load(out, a, o['align'])
        elif k == 'store':
            return [K.store(self.tp(o['args'][1]), a, b, o['align'])]
        elif k.startswith('gather.'):
            x = self.lookup(k, o, out, v)
        elif k in ('mload', 'gather'):
            x = self.masked_load(k, o, out, v)
        elif k in ('mstore', 'scatter'):
            return self.masked_store(k, o, v)
        elif k in ('memcpy', 'memmove', 'memset'):
            name = K.extern(f'blood_{k}', ['p', 'i8' if k == 'memset' else 'p', 'i64'], 'v')
            return [f'Native.{name}({a}, {b}, {c})']
        elif k == 'fence':
            return [f"Native.{K.extern('blood_fence', [], 'v')}()"]
        elif k.startswith('atomic.'):
            return self.atomic(k[7:], o, d, v)
        elif k in ('call', 'calli'):
            return self.call(o, d, v)
        elif k == 'trap':
            return [self.never('blood_stop')]
        else:
            raise ValueError(f'unknown op {k}')
        if d >= 0 and not self.uses[d]:
            return [K.drop(out, x)]
        return [f'let r{d} = {x}']

    def saturate(self, k, t):
        K, e, n, how = self.k, element(t), lanes(t), k[1:4]
        if k[0] == 'u':  # in the form that LLVM knows
            body = f'{K.extreme("umax", t, "a", "b")} - b' if how == 'sub' else f'a + {K.extreme("umin", t, "b", "(a ^ " + K.constant(["k", t, (1 << BITS[e]) - 1]) + ")")}'
            return K.helper(f'u{how}_{t}', f'a: {ty(t)}, b: {ty(t)}', ty(t), body)
        w = BITS[e]
        if w > 32:
            raise ValueError(f'{k} {t}')

        def one(i, p, q):
            wide = lambda z: f'{z}.to_i{w}().to_i64()'
            keep = K.helper(f'keep_i{w}', 'x: i64', 'i64', f'if x < -{1 << w - 1}i64 {{ -{1 << w - 1}i64 }} else {{ if x > {(1 << w - 1) - 1}i64 {{ {(1 << w - 1) - 1}i64 }} else {{ x }} }}')
            return f'{keep}({wide(p)} {"+" if how == "add" else "-"} {wide(q)}).to_{SCALAR[e]}()'
        if n == 1:
            return K.helper(f's{how}_{t}', f'a: {ty(t)}, b: {ty(t)}', ty(t), lambda: one(0, 'a', 'b'))
        return K.each(f's{how}_{t}', [t, t], t, one)

    def lane(self, t, v, i):
        w, e = word(t), element(t)
        if known(w) and e != 'i1':
            x = f'{std(w)}.lane({self.k.bitcast(v, t, w)}, {i}u64)'
            return x if w == t or e == 'p' else f'std.{e}.from_bits({x})'
        return f"{self.k.helper(f'lane{i}_{t}', f'v: {ty(t)}', SCALAR[e], lambda: f'let s = {self.k.arr(chr(118), t)}{chr(10)}    s[{i}]')}({v})"

    def insert(self, o, t):
        """Several of them in a row, each used only by the next, are one array."""
        v, x, i = o['args']
        if i[0] != 'k':
            f = self.put(t)
            return [f'let r{o["dst"]} = {f}({", ".join(map(self.value, o["args"]))})']
        if o.get('inner'):
            return []
        at, row = {}, o
        while True:
            at.setdefault(int(row['args'][2][2]), self.value(row['args'][1]))
            base = row['args'][0]
            row = self.made.get(base[1]) if base[0] == 'r' else None
            if not (row and row.get('inner')):
                break
        n = lanes(t)
        if len(at) == n:
            return [f'let r{o["dst"]} = ' + self.k.vec('[' + ', '.join(at[j] for j in range(n)) + ']', t)]
        if base[0] == 'k':
            bits = base[2] if isinstance(base[2], list) else [base[2]] * n
            return [f'let r{o["dst"]} = ' + self.k.vec('[' + ', '.join(at[j] if j in at else number(element(t), bits[j]) for j in range(n)) + ']', t)]
        if len(at) < 5:
            f, x = self.put(t), self.value(base)
            for j, y in sorted(at.items()):
                x = f'{f}({x}, {y}, {j}u64)'
            return [f'let r{o["dst"]} = {x}']
        self.temp += 1
        s = f's{self.temp}'
        return [f'let {s} = {self.k.arr(self.value(base), t)}', *(f'{s}[{j}] = {x}' for j, x in sorted(at.items())), f'let r{o["dst"]} = {self.k.vec(s, t)}']

    def put(self, t):
        return self.k.helper(f'put_{t}', f'v: {ty(t)}, x: {SCALAR[element(t)]}, i: u64', ty(t), lambda: f'let s = {self.k.arr("v", t)}\n    s[i & {lanes(t) - 1}u64] = x\n    {self.k.vec("s", t)}',
                             ('insert', t, (t, element(t), 'i64'), 0, ()))

    def chains(self):
        """Marks an insert that only the next insert of the same block reads."""
        for b in self.blocks:
            here = {o['dst'] for o in b['ops'] if o['op'] == 'insert' and o['args'][2][0] == 'k'}
            for o in b['ops']:
                if o['op'] == 'insert' and o['args'][2][0] == 'k' and o['args'][0][0] == 'r' and o['args'][0][1] in here and self.uses[o['args'][0][1]] == 1:
                    self.made[o['args'][0][1]]['inner'] = True

    def divide(self, k, t, args, a, b):
        K, e, n = self.k, element(t), lanes(t)
        if e == 'i1':
            return a if k in ('udiv', 'sdiv') else 'false'
        sign, how = k[0] == 's', '/' if k.endswith('div') else '%'
        u = SCALAR[e]

        def one(p, q, fixed):
            x = f'({K.signed(e, p)} {how} {K.signed(e, q)}).to_{u}()' if sign else f'{p} {how} {q}'
            if fixed:
                return x
            return f'if {q} == 0{u} {{ 0{u} }} else {{ {x} }}' if not sign else f'if {q} == 0{u} {{ 0{u} }} else {{ if {q} == {(1 << BITS[e]) - 1}{u} {{ {"0" + u + " - " + p if how == "/" else "0" + u} }} else {{ {x} }} }}'
        q = args[1]
        fixed = q[0] == 'k' and all(int(z) not in (0, (1 << BITS[e]) - 1) for z in (q[2] if isinstance(q[2], list) else [q[2]]))
        form = (k, t, (t, t), 0, ()) if sign else None  # C++ promises a divisor that works, except in overflow checks, which are unsigned
        if n == 1:
            return one(f'{a}', b, True) if fixed else f"{K.helper(f'{k}_{t}', f'a: {ty(t)}, b: {ty(t)}', ty(t), lambda: one('a', 'b', False), form)}({a}, {b})"
        if fixed and not sign:
            return f'{a} {how} {b}'
        return K.each(f'{k}_{t}{"k" if fixed else ""}', [t, t], t, lambda i, p, q: one(p, q, fixed), form) + f'({a}, {b})'

    def shuffle(self, mask, t, out, a, b, second):
        K, n, m = self.k, lanes(t), lanes(out)
        name = f'shuffle_{t}_' + '_'.join('u' if i < 0 else str(i) for i in mask)
        if len(name) > 120:
            import hashlib
            name = f'shuffle_{t}_h' + hashlib.sha256(name.encode()).hexdigest()[:16]
        two = any(i >= n for i in mask)

        def body():
            s = [f'let s = {K.arr("a", t)}'] + ([f'let z = {K.arr("b", t)}'] if two else [])
            fill = next((i for i in mask if i >= 0), 0)
            pick = lambda i: f's[{i}]' if i < n else f'z[{i - n}]'
            s.append(K.vec('[' + ', '.join(pick(i if i >= 0 else fill) for i in mask) + ']', out))
            return '\n    '.join(s)
        f = K.helper(name, f'a: {ty(t)}' + (f', b: {ty(t)}' if two else ''), ty(out), body, ('shuffle', out, (t,) * (1 + two), 0, tuple(mask)))
        return f'{f}({a}, {b})' if two else f'{f}({a})'

    def reduce(self, k, o, out, v):
        K = self.k
        t = self.tp(o['args'][-1])
        n, e = lanes(t), element(t)
        if e == 'i1' and k in ('and', 'or', 'umax', 'umin', 'smax', 'smin', 'mul'):
            return f"{std(t)}.{'any' if k in ('or', 'umax', 'smin') else 'all'}({v[-1]})"
        if k in ('fadd', 'fmul'):
            f = K.helper(f'reduce_{k}_{t}', f'x: {SCALAR[e]}, v: {ty(t)}', SCALAR[e], lambda: f'let s = {K.arr("v", t)}\n    ' + '(' * n + 'x' + ''.join(f' {BINARY[k]} s[{i}])' for i in range(n)))
            return f'{f}({v[0]}, {v[1]})'

        def two(p, q):
            return f'({p} {BINARY[k]} {q})' if k in BINARY and e != 'i1' else f'({p} != {q})' if e == 'i1' else K.extreme(k, e, p, q)

        def body():
            row = [f's[{i}]' for i in range(n)]
            s, step = [f'let s = {K.arr("v", t)}'], 0
            while len(row) > 1:
                half = len(row) // 2
                new = []
                for i in range(half):
                    step += 1
                    s.append(f'let q{step} = {two(row[i], row[i + half])}')
                    new.append(f'q{step}')
                row = new
            return '\n    '.join(s + row)
        return f"{K.helper(f'reduce_{k}_{t}', f'v: {ty(t)}', SCALAR[e], body)}({v[0]})"

    def masked_load(self, k, o, out, v):
        """Args: address(es), mask, the rest."""
        K, n, e = self.k, lanes(out), element(out)
        mt = self.tp(o['args'][1])
        at, w = self.tp(o['args'][0]), BITS[e] // 8
        every = o['args'][1][0] == 'k' and o['args'][1][2] not in (0, '0') and not isinstance(o['args'][1][2], list)
        align = min(o['align'], w)

        def body():
            s = [f'let q = {K.arr("p", at)}'] if k == 'gather' else []
            if not every:
                s += [f'let on = {K.arr("m", mt)}', f'let z = {K.arr("x", out)}']
            get = lambda i: K.load(e, f'q[{i}]' if k == 'gather' else f'p + {i * w}u64', align)
            s.append(K.vec('[' + ', '.join(get(i) if every else f'if on[{i}] {{ {get(i)} }} else {{ z[{i}] }}' for i in range(n)) + ']', out))
            return '\n    '.join(s)
        f = K.helper(f'{k}_{out}_{align}{"_every" if every else ""}', f'p: {ty(at)}, m: {ty(mt)}, x: {ty(out)}', ty(out), body, (k, out, (at, mt, out), align, ()))
        return f'{f}({", ".join(v)})'

    def lookup(self, k, o, out, v):
        """Args: the table, each lane's place in it, mask, the rest."""
        K, n, e = self.k, lanes(out), element(out)
        it, mt = (self.tp(a) for a in o['args'][1:3])
        align = min(o['align'], BITS[e] // 8)

        def body():
            s = [f'let q = {K.arr("i", it)}', f'let on = {K.arr("m", mt)}', f'let z = {K.arr("x", out)}']
            get = lambda i: K.load(e, f'p + {K.convert("sext", "i32", "i64", f"q[{i}]")} * {k[7:]}u64', align)
            s.append(K.vec('[' + ', '.join(f'if on[{i}] {{ {get(i)} }} else {{ z[{i}] }}' for i in range(n)) + ']', out))
            return '\n    '.join(s)
        f = K.helper(f'gather{k[7:]}_{out}_{align}', f'p: {ty("p")}, i: {ty(it)}, m: {ty(mt)}, x: {ty(out)}', ty(out), body, (k + '.v4' * K.v4, out, ('p', it, mt, out), align, ()))
        return f'{f}({", ".join(v)})'

    def squeeze(self, k, t, v, align):
        """compress and expand. With `align`, one side is memory."""
        K, n, e = self.k, lanes(t), element(t)
        store = align and k == 'compress'

        def body():
            s = [f'let on = {K.arr("m", f"v{n}i1")}', 'let k = 0u64']
            if not (align and k == 'expand'):
                s.append(f'let from = {K.arr("x", t)}')
            if not store:
                s.append(f'let to = {K.arr("y", t)}')
            at = f'p + k * {BITS[e] // 8}u64'
            for i in range(n):
                move = [K.store(e, at, f'from[{i}]', align)] if store else [f'to[k & {n - 1}u64] = from[{i}]'] if k == 'compress' else [f'to[{i}] = ' + (K.load(e, at, align) if align else f'from[k & {n - 1}u64]')]
                s += [f'if on[{i}] {{', *('    ' + l for l in move), '    k = k + 1u64', '}']
            if store:
                return '\n    '.join(s)
            return '\n    '.join(s + [K.vec('to', t)])
        if store:  # p, m, x
            f = K.helper(f'store_compress_{t}_{align}', f'p: u64, m: simd<bool, {n}>, x: {ty(t)}', '', body, ('mstore.compress', 'v', ('p', f'v{n}i1', t), align, ()))
        elif align:  # p, m, y
            f = K.helper(f'load_expand_{t}_{align}', f'p: u64, m: simd<bool, {n}>, y: {ty(t)}', ty(t), body, ('mload.expand', t, ('p', f'v{n}i1', t), align, ()))
        else:  # x, m, y
            f = K.helper(f'{k}_{t}', f'x: {ty(t)}, m: simd<bool, {n}>, y: {ty(t)}', ty(t), body, (k, t, (t, f'v{n}i1', t), 0, ()))
        return f'{f}({", ".join(v)})'

    def masked_store(self, k, o, v):
        K = self.k
        at, mt, t = (self.tp(a) for a in o['args'])
        n, e = lanes(t), element(t)
        w = BITS[e] // 8
        align = min(o['align'], w)
        if mt == 'i32' or lanes(mt) != n:
            raise ValueError(f'{k} with a mask of {mt}')

        def body():
            s = ([f'let q = {K.arr("p", at)}'] if k == 'scatter' else []) + [f'let on = {K.arr("m", mt)}', f'let z = {K.arr("x", t)}']
            s += [f'if on[{i}] {{ {K.store(e, f"q[{i}]" if k == "scatter" else f"p + {i * w}u64", f"z[{i}]", align)} }}' for i in range(n)]
            return '\n    '.join(s)
        return [f"{K.helper(f'{k}_{t}_{align}', f'p: {ty(at)}, m: {ty(mt)}, x: {ty(t)}', '', body, (k, 'v', (at, mt, t), align, ()))}({', '.join(v)})"]

    def atomic(self, k, o, d, v):
        """Blood's own atomics work on its own variables only, not on an address."""
        t = self.tp(o['args'][-1]) if k != 'load' else self.types[d]
        real = {'i1': 'i8'}.get(t, t)
        name = f'blood_atomic_{k}_{real}'
        wide = {'f32': 'i32', 'f64': 'i64', 'p': 'i64'}.get(t, real)
        name = f'blood_atomic_{k}_{wide}'
        self.k.extern(name, ['p'] + [wide] * (0 if k == 'load' else 2 if k == 'cmpxchg' else 1), 'v' if k == 'store' else wide)
        inn = lambda x: f'{x}.to_bits()' if t[0] == 'f' else f'(if {x} {{ 1u8 }} else {{ 0u8 }})' if t == 'i1' else x
        x = f'Native.{name}({", ".join([v[0]] + [inn(q) for q in v[1:]])})'
        if k == 'store':
            return [x]
        x = f'std.{t}.from_bits({x})' if t[0] == 'f' else f'{x} != 0u8' if t == 'i1' else x
        return [f'let r{d} = {x}' if self.uses[d] else self.k.drop(t, x)]

    def call(self, o, d, v):
        K, name = self.k, o['name']
        types = [self.tp(a) for a in o['args']]
        byte = lambda x, t: f'(if {x} {{ 1u8 }} else {{ 0u8 }})' if t == 'i1' else x
        ret = self.types[d] if d >= 0 else 'v'
        if 'thread' in o:
            x = f"Native.{K.extern('blood_thread_' + o['thread'], [], 'p')}()"
            return [f'let r{d} = {x}' if self.uses[d] else K.drop('p', x)]
        if name.startswith('pxc'):
            s = K.imports[name]
            K.extern(name, s['args'], s['ret'], s['symbol'] if s.get('symbol') in MATH else None)
            x = f'Native.{name}({", ".join(map(byte, v, types))})'
            out = s['ret'] == 'i1'
        else:
            s = K.signatures[name]
            if name not in K.own:
                K.stubs.add(name)
            x = f'{name}({", ".join(map(byte, v, types) if s["export"] else v)})'
            out = s['export'] and ret == 'i1'
        given = s['rets'] if 'rets' in s else [s['ret']]
        drop = K.drop('i8' if given[0] == 'i1' and (s.get('export') or 'ret' in s) else given[0], x) if len(given) == 1 and given[0] != 'v' else f'let _ = {x}'
        if o.get('dsts'):
            self.temp += 1
            return [f'let t{self.temp} = {x}'] + [f'let r{r} = t{self.temp}.{i}' for i, r in enumerate(o['dsts']) if self.uses[r]]
        if d < 0:
            return [x] if not s.get('rets') and s.get('ret', 'v') == 'v' else [drop]
        if not self.uses[d]:
            return [drop]
        return [f'let r{d} = {x}' + (' != 0u8' if out else '')]

    # Control.
    def copies(self, edge, fresh=False):
        """All values are read before any is written."""
        todo = [(r, a) for r, a in edge['copies'] if a != ['r', r] and self.uses[r]]
        if fresh:
            return [f'let r{r} = {self.value(a)}' for r, a in todo]
        waiting = {r for r, _ in todo}
        out = []
        free = [x for x in todo]
        while free:
            read = Counter(a[1] for _, a in free if a[0] == 'r')
            ready = [x for x in free if not read[x[0]]]
            if not ready:  # a ring: put one aside
                r, a = free[0]
                self.temp += 1
                out.append(f'let h{self.temp} = r{r}')
                free = [(q, ['h', self.temp] if b == ['r', r] else b) for q, b in free]
                continue
            r, a = ready[0]
            out.append(f'r{r} = ' + (f'h{a[1]}' if a[0] == 'h' else self.value(a)))
            free.remove(ready[0])
        return out

    def zero(self, t):
        return {'i1': 'false', 'f32': '0.0', 'f64': '0.0'}.get(t) or (number(t, 0) if lanes(t) == 1 else self.k.constant(['k', t, 0]))

    def jump(self, to, follow, frames):
        """How to get to a block from here, or None if the code that comes next is that block."""
        if to == follow:
            return []
        for i, f in enumerate(reversed(frames)):
            if f.on == to or f.out == to or to in f.row:
                if i == 0 and to not in f.row:
                    return ['continue' if f.on == to else 'break']
                for g in frames[len(frames) - i:]:
                    g.through.add(to)
                return [f'go = {to + 1}u32', 'break']
        return None

    def after(self, frame, frames, follow):
        """After a loop that was left on the way to somewhere further."""
        if not frame.through:
            return []
        out = []
        for to in sorted(frame.through):
            if to == follow:
                raise ValueError('a jump past its own target')
            g = frames[-1]
            if to in (g.on, g.out):
                out += [f'if go == {to + 1}u32 {{', '    go = 0u32', '    continue' if to == g.on else '    break', '}']
                continue
            if to not in g.row:
                g.through.add(to)
            out += [f'if go == {to + 1}u32 {{', '    break', '}']
        return out

    def place(self, b, follow, frames, dry):
        """Block b and all it dominates. The second result says whether the end of this code can be reached."""
        if b not in self.loops:
            return self.inside(b, follow, frames, dry)

        def head(follow, frames):
            f = Frame(b, follow)
            body, _ = self.inside(b, b, frames + [f], dry)
            if not dry and not self.leaves(body):  # Blood wants to see a way out of every loop
                self.k.extern('nothing', [], 'p', 'blood_nothing')
                body = ['if Native.nothing() != 0u64 { break }'] + body
            return ['loop {', *('    ' + l for l in body), '}'] + self.after(f, frames, follow), True
        first = [] if dry else [f'let! r{r} = {self.zero(self.types[r])}' for r in sorted(self.hoist[b])]
        code, falls = self.row(('after', b), self.after_loop[b], head, follow, frames, dry)
        return first + code, falls

    @staticmethod
    def leaves(body):
        skip = None
        for l in body:
            t = l.lstrip()
            at = len(l) - len(t)
            if t.startswith('return'):
                return True
            if skip is None:
                if t == 'break':
                    return True
                if t == 'loop {':
                    skip = at
            elif at == skip and t == '}':
                skip = None
        return False

    def inside(self, b, follow, frames, dry):
        out = []
        if not dry:
            for o in self.blocks[b]['ops']:
                out += self.op(o)
        code, falls = self.row(b, self.below[b], lambda follow, frames: self.end(b, follow, frames, dry), follow, frames, dry)
        return out + code, falls

    def row(self, key, rows, head, follow, frames, dry):
        """Code that ends in jumps, and then the blocks where those jumps meet, one after another."""
        if not rows:
            return head(follow, frames)
        out, need = [], self.need.setdefault(key, set())
        if not dry:
            for m in rows:
                out += [f'let r{r} = {self.zero(self.types[r])}' for r in self.phis[m] if self.uses[r] and r not in self.hoisted]
        if len(need) > 2:
            # Many of them would nest too deep. So they stand in a row, and `go` says which is next. It is known at every jump, and all jumps
            # lead down the row, so LLVM makes them direct.
            def alone(write):
                f = Frame(None, follow, rows)
                code, _ = write(frames + [f])
                return ['loop {', *('    ' + l for l in code), '    break', '}'], self.after(f, frames, follow)
            code, rest = alone(lambda fs: head(follow, fs))
            out += code + rest
            for m in rows:
                code, rest = alone(lambda fs: self.place(m, follow, fs, dry))
                out += [f'if go == {m + 1}u32 {{', '    go = 0u32', *('    ' + l for l in code + rest), '}']
            return out, True
        # Each merge block follows the code before it. Where a jump leaves out a part of that, a loop that runs once gives it a target.
        def build(i, frames):
            """The code before merge block i, that leads to it."""
            to = rows[i] if i < len(rows) else follow
            if i < len(rows) and rows[i] in need:
                f = Frame(None, rows[i])
                code, falls = piece(i, to, frames + [f])
                if falls:
                    code = code + ['break']
                return ['loop {', *('    ' + l for l in code), '}'] + self.after(f, frames, to), True
            return piece(i, to, frames)

        def piece(i, to, frames):
            if i == 0:
                return head(to, frames)
            code, _ = build(i - 1, frames)
            more, falls = self.place(rows[i - 1], to, frames, dry)
            return code + more, falls
        code, falls = build(len(rows), frames)
        return out + code, falls

    def go(self, edge, follow, frames, dry):
        """One edge: its copies, and then the block itself or a jump to it."""
        to = edge['to']
        back = to in self.merge or (to in self.loops and any(f.on == to for f in frames))
        if not back:
            head = [] if dry else self.copies(edge, True)
            code, falls = self.place(to, follow, frames, dry)
            return head + code, falls
        head = [] if dry else self.copies(edge)
        how = self.jump(to, follow, frames)
        if how is None:
            if not dry:
                raise ValueError('no way to a block')
            self.need[self.up_of[to]].add(to)
            return [], False
        return head + how, not how

    def end(self, b, follow, frames, dry):
        t = self.blocks[b]['term']
        k = t['op']
        if k == 'br':
            return self.go(t['edge'], follow, frames, dry)
        if k == 'ret':
            if dry:
                return [], False
            rets = self.s['rets']
            v = [self.value(a) for a in t['args']]
            if self.s['export']:
                v = [f'if {x} {{ 1u8 }} else {{ 0u8 }}' if r == 'i1' else x for x, r in zip(v, rets)]
            return ['return' + ('' if not v else f' {v[0]}' if len(v) == 1 else f' ({", ".join(v)})')], False
        if k == 'unreachable':
            return [self.never()] + ([] if dry else self.nothing()), False
        c = '' if dry else self.value(t['cond'])
        if k == 'cbr':
            yes, a = self.go(t['yes'], follow, frames, dry)
            no, z = self.go(t['no'], follow, frames, dry)
            if dry:
                return [], a or z
            if not a:
                return [f'if {c} {{', *('    ' + l for l in yes), '}', *no], z
            if not z:
                return [f'if !{c} {{', *('    ' + l for l in no), '}', *yes], a
            if not yes:
                return [f'if !{c} {{', *('    ' + l for l in no), '}'], True
            return [f'if {c} {{', *('    ' + l for l in yes), *(['} else {', *('    ' + l for l in no)] if no else []), '}'], True
        # switch: a block that several cases share is a merge block already
        out, falls = [f'match {c} {{'], False
        u = SCALAR[self.tp(t['cond'])]
        for name, e in [(f'{int(v)}{u}' if u != 'bool' else ('true' if int(v) else 'false'), e) for v, e in t['cases']] + [('_', t['default'])]:
            code, f = self.go(e, follow, frames, dry)
            falls |= f
            out += [f'    {name} => {{', *('        ' + l for l in code), '    }']
        return out + ['}'], falls

    def never(self, name='blood_never'):
        return f"Native.{self.k.extern(name, [], 'v')}()"

    def nothing(self):
        r = self.s['rets']
        if not r:
            return ['return']
        z = [('0u8' if t == 'i1' and self.s['export'] else self.zero(t)) for t in r]
        return [f'return {z[0]}' if len(z) == 1 else f'return ({", ".join(z)})']

    def lines(self):
        self.up_of = {m: b for b, rows in self.below.items() for m in rows} | {m: ('after', b) for b, rows in self.after_loop.items() for m in rows}
        self.chains()
        self.need, before = {}, -1
        while before != (now := sum(map(len, self.need.values()))):  # which merge blocks need a loop around the code before them
            before = now
            self.place(0, None, [], True)
        try:
            return self.written()
        except TooMany:  # all rooms on the stack are one: LLVM knows less about it, but it is one variable
            self.temp, self.joined = 0, (0, 16)
            return self.written()

    def written(self):
        code, falls = self.place(0, None, [], False)
        again = lambda m: f'{m[1]}{m[2]} = ' if int(m[2][1:]) in self.hoisted else m[0]
        code = [re.sub(r'^( *)let! ', r'\1let ', re.sub(r'^( *)let (r\d+) = ', again, l)) for l in code]
        out = []
        if self.f.get('noinline'):
            out.append('@inline(never)')
        out += ['@overflow(wrap)', f"priv fn {self.f['name']}{self.signature_()}{FFI} {{"]
        body = []
        if self.joined and self.joined[0]:
            room = self.k.room((self.joined[0] + 63) // 64 * 64, self.joined[1])
            body = [f'let f_room = Room{room} {{ b: [0; {room.split("a")[0]}] }}', f'let r_room = Native.room{room}(mut f_room)']
        n = self.f['nargs']
        for i, t in enumerate(self.types[:n]):
            if self.uses[i]:
                body.append(f'let r{i} = a{i}' + (' != 0u8' if t == 'i1' and self.s['export'] else ''))
        if any(l.lstrip().startswith(('go = ', 'if go ==')) for l in code):
            body.append('let go = 0u32')
        if falls or (code and code[-1] == '}'):  # never reached, but the compiler wants a value here
            code = code + [self.never()] + self.nothing()
        shape, lines = self.shelf([q for l in body + flat(code) for q in self.own(l)])
        return shape + out + ['    ' + l for l in lines] + ['}', '']

    def own(self, line):
        """`let a = b` gives lanes a second name, not a copy: what is written to `a` later is in `b` as well. `a = b` copies.
        So this stands for every `let` whose right side is only a name: another register, an argument, or one of several results."""
        m = re.match(r'( *)let (r(\d+)|h\d+) = (r(\d+)|a\d+|t\d+\.\d+)$', line)
        t = m and self.types[int(m[3] or m[5])]
        if not m or lanes(t) == 1:
            return [line]
        return [f'{m[1]}let {m[2]} = {self.zero(t)}', f'{m[1]}{m[2]} = {m[4]}']

    def shelf(self, lines):
        """Blood nests 512 deep at most, and every variable in sight counts as one, so does every change from `let` to other statements, and a
        block as one to three. Where that is not enough, the registers of the outer blocks become fields of one variable. LLVM takes it apart
        again, so it costs nothing."""
        made = [re.match(r'( *)let (\w+) = ', l) for l in lines]
        inside = [(len(l) - len(l.lstrip())) // 4 for l in lines]
        for deep in range(-1, max(inside) + 1):
            count, last, most = [0] * (max(inside) + 2), [False] * (max(inside) + 2), 0
            for m, i in zip(made, inside):
                count[i + 1:] = [0] * (len(count) - i - 1)
                last[i + 1:] = [False] * (len(count) - i - 1)
                let = bool(m and not (re.match(r'r\d', m[2]) and i <= deep))
                count[i] += let or last[i]
                last[i] = let
                most = max(most, sum(count) + 2.5 * i)
            if most < 490:
                break
        else:
            raise TooMany(f'{most} variables and blocks at one place')
        if deep < 0:
            return [], lines
        put = sorted({int(m[2][1:]) for m, i in zip(made, inside) if m and re.match(r'r\d', m[2]) and i <= deep})
        fields = {f'r{r}' for r in put}
        name = 'Shelf' + self.f['name'][3:]

        def apart(m):  # lanes go to other functions by address. One into `z` would keep all of it in memory
            t = self.types[int(m[1])]
            return m[0] if lanes(t) == 1 else f"{self.k.helper(f'own_{t}', f'v: {ty(t)}', ty(t), 'v')}({m[0]})"
        move = lambda l: re.sub(r'\br\d+\b', lambda m: 'z.' + m[0] if m[0] in fields else m[0], re.sub(r'^( *)let (r\d+) = ', lambda m: f'{m[1]}{m[2]} = ' if m[2] in fields else m[0], l))
        change = lambda l: re.sub(r'\bz\.r(\d+)\b(?! = )', apart, move(l)) if re.search(r'\bpx[fc]\d+\(', l) else move(l)
        shape = [f'pub struct {name} {{ ' + ', '.join(f'r{r}: {ty(self.types[r])}' for r in put) + ' }']
        return shape, [f'let z = {name} {{ ' + ', '.join(f'r{r}: {self.zero(self.types[r])}' for r in put) + ' }'] + [change(l) for l in lines]

    def signature_(self):
        return self.k.signature(self.s)

