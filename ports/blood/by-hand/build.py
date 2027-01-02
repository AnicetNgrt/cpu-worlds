#!/usr/bin/env python3
"""The parts of the renderer that are written by hand in Blood, as one object.

  ports/blood/by-hand/build.py OUT.o [--march x86-64-v4] [--keep FOLDER]     --keep: also what the compilers were given

Every *.blood file here is source of one package. What it may write shorter than Blood asks for:
- `fn` is inlined where it is called, `pub fn` is a part: a C function with the name by_hand_NAME. Neither checks sums for overflow.
  A part has the arguments of the translated function that it stands for. One that gives a truth or a number gives a u32, where 0xffffffff
  means: not this time, the translated function shall do it.
- `f32x16` is simd<f32, 16>, and so on.
- An op on lanes is a function with its type at the end: fma_f32x16(a, b, c), load_u32x8(p), select_f64x8(m, a, b). OPS lists them.
  Each is one instruction: ../emit.py writes it in Blood, ../lanes.py has the instruction that takes its place.
- Native.cos(x) is the C library's. Blood's own one for all sizes brings a table along.
- list_f32x16(x) is the array of its lanes, from_f32x16([...]) the way back.
- `// uses NAME UNIT C++-NAME` makes something of the game known: Native.NAME() calls that function, which has no arguments and gives an
  address. Native.at_NAME() is where the address of that data lies. ../build.py tells the linker which they are.
- `let x = room(512)` is the address of 512 bytes on the stack, on a border of 64.
- mix_f64x8[0, 8, 1, 9, ...](a, b) picks these lanes from a and b in a row."""
import argparse, collections, glob, os, re, shutil, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import build, emit, lanes

USES = re.compile(r'(?m)^// uses (\w+) (\S+) (\S+)$')
STREAM = {'f32': 'f32', 'f64': 'f64', 'u64': 'i64', 'u32': 'i32', 'u16': 'i16', 'u8': 'i8', 'bool': 'i1'}
T = r'(?:f32|f64|u64|u32|u16|u8|bool)(?:x\d+)?'
# The op's name in the stream, its result and its arguments. T: the type at the end of the name, S: the type before it, M: its mask, P: an address.
OPS = {'load': ('load', 'T', 'P'), 'store': ('store', 'v', 'PT'), 'splat': ('splat', 'T', 'E'), 'fma': ('fma', 'T', 'TTT'), 'select': ('select', 'T', 'MTT'),
       'load_if': ('mload', 'T', 'PMT'), 'store_if': ('mstore', 'v', 'PMT'), 'gather': ('gather.index', 'T', 'PI'), 'compress': ('compress', 'T', 'TMT'), 'expand': ('expand', 'T', 'TMT'),
       'permute': ('permute', 'T', 'TI'), 'permute2': ('permute2', 'T', 'TTI'), 'bits': ('mask', 'u32', 'M'), 'lane': ('extract', 'E', 'TN'), 'put': ('insert', 'T', 'TEN'),
       **{n: (n, 'T', 'T') for n in ('sqrt', 'floor', 'ceil', 'rint', 'fabs')}, **{n: (n, 'T', 'TT') for n in ('smin', 'smax', 'umin', 'umax', 'ashr', 'copysign')},
       'cut': ('fptosi', 'T', 'S'), 'float': ('sitofp', 'T', 'S'), 'count': ('uitofp', 'T', 'S'), 'narrow': ('fptrunc', 'T', 'S'), 'wide': ('fpext', 'T', 'S'), 'same': ('bitcast', 'T', 'S'),
       'less': ('trunc', 'T', 'S'), 'more': ('zext', 'T', 'S'), 'signed': ('sext', 'T', 'S'), 'sum': ('reduce.fadd', 'E', 'ET'), 'least': ('reduce.minnum', 'E', 'T'), 'most': ('reduce.maxnum', 'E', 'T'), 'mix': ('shuffle', 'T', 'TT'), 'low': ('shuffle', 'T', 'S'), 'high': ('shuffle', 'T', 'S'), 'join': ('shuffle', 'T', 'SS')}


def stream(t):
    e, _, n = t.partition('x')
    return f'v{n}{STREAM[e]}' if n else STREAM[e]


def gather(op, d, ts, align, mask, v, declared, plain=lanes.plain):
    """Lanes from a table: its address and a whole number for each lane. ../lanes.py has gathers from full addresses only, which take two instructions."""
    if op != 'gather.index':
        return plain(op, d, ts, align, mask, v, declared)
    n, e, D = lanes.lanes(d), lanes.ll(lanes.element(d)), lanes.ll(d)
    f = f'llvm.masked.gather.{lanes.name(d)}.v{n}p0'
    declared.add(f'declare {D} @{f}(<{n} x ptr>, i32, <{n} x i1>, {D})')
    every = f'<{", ".join(["i1 true"] * n)}>'
    return [f'%q = inttoptr i64 {v[0]} to ptr', f'%at = getelementptr {e}, ptr %q, {lanes.ll(ts[1])} {v[1]}', f'%x = call {D} @{f}(<{n} x ptr> %at, i32 {align}, <{n} x i1> {every}, {D} poison)']


def op(package, name, kind, source, t):
    """The op on lanes that a file calls `name`."""
    if kind in ('list', 'from'):
        array = emit.array(stream(t))
        return package.helper(name, f"x: {array if kind == 'from' else emit.ty(stream(t))}", emit.ty(stream(t)) if kind == 'from' else array, (package.vec if kind == 'from' else package.arr)('x', stream(t)))
    picked = [int(i) for i in kind[3:].split('o')] if kind[:3] == 'mix' else ()
    k, ret, args = OPS['mix' if picked else kind]
    t, s = stream(t), stream(source) if source else None
    n, e = emit.lanes(t), emit.element(t)
    of = {'T': t, 'S': s, 'E': e, 'M': f'v{n}i1' if n > 1 else 'i1', 'P': 'p', 'N': 'i64', 'I': f'v{n}i{emit.BITS[e] if kind != "gather" else 32}', 'v': 'v', 'u32': 'i32'}
    ts, out = tuple(of[a] for a in args), of[ret]
    align = max(1, emit.BITS[e] // 8)
    mask = {'low': range(n), 'high': range(n, 2 * n), 'join': range(n)}.get(kind, picked)
    f = emit.Function.__new__(emit.Function)
    f.k, f.types, f.uses, f.made, f.f, f.joined, f.temp = package, [*ts, out], collections.Counter([len(ts)]), {}, {'name': 'pxf10x'}, None, 0
    if k == 'gather.index':
        body = '\n    '.join([f'let i = {package.arr("r1", ts[1])}', package.vec('[' + ', '.join(package.load(e, f'r0 + i[{i}].to_u64() * {align}u64', align) for i in range(n)) + ']', out)])
    else:
        lines = f.op({'op': k, 'dst': -1 if out == 'v' else len(ts), 'args': [['r', i] for i in range(len(ts))] + [['r', 0]] * (k == 'shuffle'), 'align': align, 'mask': list(mask)})
        body = '\n    '.join(lines + ([f'r{len(ts)}'] if out != 'v' else []))
    package.helper(name, ', '.join(f'r{i}: {emit.ty(a)}' for i, a in enumerate(ts)), emit.ty(out) if out != 'v' else '', body, (k, out, ts, align, tuple(mask)))


def package(path, march):
    """One file as a Blood package: its two sources, its parts and what lanes.py has to know."""
    name = 'hand' + os.path.basename(path)[:-6].replace('-', '')
    text = open(path).read()
    uses = [m[1] for m in USES.finditer(text)]
    text = re.sub(r'(?m)^ *//.*\n| +//.*$', '', text)
    text = re.sub(rf'\bmix_({T})\[([\d, ]+)\]', lambda m: f'mix{re.sub(", *", "o", m[2])}_{m[1]}', text)
    p = emit.Package(name, [], {}, {}, {}, march)
    for full, kind, source, t in sorted(set(re.findall(rf'\b((\w+?)(?:_({T}))?_({T}))\(', text))):
        if (kind in OPS or kind in ('list', 'from') or kind[:3] == 'mix') and not re.search(rf'\bfn {full}\(', text):
            op(p, full, kind, source, t)
    for n in uses:
        if f'Native.{n}(' in text:
            p.extern(n, [], 'p', f'hand_{n}')
        if f'Native.at_{n}(' in text:
            p.extern(f'at_{n}', [], 'p', f'blood_at_hand_{n}')
    for n in sorted(set(re.findall(r'\bNative\.(\w+)\(', text)) & emit.MATH):
        t = 'f32' if n[-1] == 'f' else 'f64'
        p.extern(n, [t] * (2 if n.rstrip('f') in ('atan2', 'pow', 'hypot') else 1), t)
    text = re.sub(r'\blet (\w+) = room\((\d+)\)', lambda m: f'let f_{m[1]} = Room{p.room(int(m[2]), 64)} {{ b: [0; {m[2]}] }}\n    let {m[1]} = Native.room{p.room(int(m[2]), 64)}(mut f_{m[1]})', text)
    parts = {}

    def head(m):
        row = m[1] or ''
        if m[2]:
            parts[f'pxf90{len(parts)}'] = m[3], m[4]
            return f'@inline(never)\n@overflow(wrap)\npriv fn {list(parts)[-1]}({m[4]}){m[5].rstrip()}{emit.FFI} {{'
        return f'{row or "@inline(always)" + chr(10)}@overflow(wrap)\npriv fn {m[3]}({m[4]}){m[5].rstrip()}{emit.FFI} {{'
    text = re.sub(r'(?m)^(@inline\(never\)\n)?(pub )?fn (\w+)\((.*?)\)([^{\n]*)\{', head, text)
    back = lambda t: f'std.ffi.Ptr.from_raw<{t.strip()}>(Native.nothing()).read()'
    calls = [f'        let _ = {n}(' + ', '.join(back(a.split(':')[1]) for a in args.split(',')) + ')' for n, (_, args) in parts.items()]
    p.extern('nothing', [], 'p', 'blood_nothing')
    rooms = [f'@repr(C)\n@align({a})\npub struct Room{b}a{a} {{ b: [u8; {b}] }}' for b, a in sorted(p.rooms)]
    out = [f'namespace {name}', '', *rooms, 'extern service Native {', *(f'    {v}' for _, v in sorted(p.externs.items())), '}', '', *p.helpers.values(), text,
           'priv fn all()' + emit.FFI + ' {', *calls, '}', 'pub fn main() {', '    if std.u64.black_box(0u64) != 0u64 { provide { Native } { provide { std.Unsafe } { all() } } }', '}', '']
    source = re.sub(r'(?<![\w.])(f32|f64|u64|u32|u16|u8|bool)x(\d+)\b(?!\.)', r'simd<\1, \2>', '\n'.join(out))
    symbols = sorted({re.search(r'= "(\w+)"', v)[1] for v in p.externs.values()})
    return name, f'Package {{ name: "{name}", ffi: Ffi {{ symbols: [{", ".join(chr(34) + s + chr(34) for s in symbols)}] }} }}\n', source, parts, p.forms


def compile_file(path, march, d):
    name, about, source, parts, forms = package(path, march)
    os.makedirs(f'{d}/{name}')
    open(f'{d}/{name}/package.blood', 'w').write(about)
    open(f'{d}/{name}/render.blood', 'w').write(source)
    build.run([build.BLOOD, 'build', f'{name}.main', '--release', '--emit', 'ir', '-o', f'{d}/{name}/ir'], f'{d}/{name}',
              env={**os.environ, 'BLOOD_TOOLCHAIN': 'local', 'BLOOD_DB': f'{d}/db{name}', 'XDG_CACHE_HOME': d, 'BLOOD_CPU': march, 'BLOOD_JOBS': '1'})
    shards = sorted(glob.glob(f'{d}/{name}/ir/*-shard_*.ll'))
    build.run(['llvm-link-18', '-S', '-o', f'{d}/{name}/raw.ll', *shards], d)
    with open(f'{d}/{name}/all.ll', 'w') as f:
        f.write(build.machine(open(f'{d}/{name}/raw.ll').read(), {'forms': forms, 'noinline': set(), 'avx512': set(), 'exports': set(parts), 'inner': set(), 'hand': {}}, {}))
    build.run([*build.CC, f'-march={march}', '-c', f'{d}/{name}/all.ll', '-o', f'{d}/{name}/raw.o'], d)
    build.run(['objcopy', *(w for n, (part, _) in parts.items() for w in ('--redefine-sym', f'{n}=by_hand_{part}')), f'{d}/{name}/raw.o', f'{d}/{name}/all.o'], d)
    return f'{d}/{name}/all.o'


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('out')
    a.add_argument('--march', default='x86-64-v4')
    a.add_argument('--keep')
    a = a.parse_args()
    lanes.plain = gather
    with tempfile.TemporaryDirectory() as d:
        try:
            objects = [compile_file(f, a.march, d) for f in sorted(glob.glob(f'{HERE}/*.blood'))]
            build.run(['ld', '-r', '-o', os.path.abspath(a.out), *objects], d)
        finally:
            if a.keep:
                shutil.copytree(d, a.keep, dirs_exist_ok=True)


if __name__ == '__main__':
    main()
