#!/usr/bin/env python3
"""The benchmark's player with all functions of the game in Blood.

  ports/blood/build.py OUT                the whole player, into OUT
  ports/blood/build.py --units cable      one unit as an object, like the one that game/build.py makes, into ~/cpuw-blood/units/cable.o

A unit's stream is cut into packages. `blood build --emit ir` compiles each to LLVM code, and Blood's own C compiler and flags make
the object. So functions of different packages call each other directly, without the wrapper that Blood puts around every @export.
A package is only compiled again if its source or the compiler changed."""
import argparse, collections, concurrent.futures as cf, functools, hashlib, inspect, json, os, re, shutil, subprocess, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.dirname(os.path.dirname(HERE))
sys.path[:0] = [f'{TOP}/game', f'{TOP}/ports/translate']
import build as game
import by_hand
sys.path.insert(0, HERE)
import emit, lanes

BLOOD = os.environ.get('BLOOD', '/opt/cpuw/blood/blood')
STREAMS = os.path.expanduser(os.environ.get('CPUW_TRANSLATE', '~/cpuw-translate')) + '/units'
OUT = os.path.expanduser(os.environ.get('CPUW_BLOOD', '~/cpuw-blood'))
SIZE = 9000  # ops in a package: small enough for every core to have one all the time
CC = ['clang-18', '-O3', '-ffp-contract=off', '-fPIC', '-Wno-override-module']


def run(command, cwd, **more):
    r = subprocess.run(command, cwd=cwd, capture_output=True, text=True, **more)
    if r.returncode:
        raise RuntimeError(f"{' '.join(command)[:300]}\n{(r.stdout + r.stderr)[:3000]}")
    return r.stdout


def rows(path):
    return [json.loads(l) for l in open(path)]


class Unit:
    def __init__(self, name):
        self.name, self.dir = name, f'{STREAMS}/{name}'
        self.signatures = {s['name']: s for s in rows(f'{self.dir}/signatures.jsonl')}
        self.imports = {s['name']: s for s in rows(f'{self.dir}/imports.jsonl')}
        self.globals = collections.defaultdict(dict)
        for g in rows(f'{self.dir}/globals.jsonl'):
            self.globals[g['base']][g['index']] = g['symbol']

        self.order = list(self.signatures.values())
        self.ways = {n: (s['args'], s['rets'], s['export']) for n, s in self.signatures.items()} | {n: (s['args'], [s['ret']], True) for n, s in self.imports.items()}

    def packages(self):
        """(where in the stream, march, its first function, which functions only this package calls) one after another. A function with a single caller goes into the
        package of that one: LLVM can then put it where it is called, as C++ does."""
        table = [l.split('\t') for l in open(f'{self.dir}/parts.tsv').read().splitlines()]
        order, at = self.order, {s['name']: i for i, s in enumerate(self.order)}
        piece, kind, callers, times = [], [], collections.defaultdict(set), collections.Counter()
        for r in table[1:]:
            part = dict(zip(table[0], r))
            for i, l in enumerate(self.lines((int(part['offset']), int(part['bytes']))), int(part['start'])):
                piece.append((int(part['offset']), int(part['bytes']), i - int(part['start'])))
                kind.append((part['base'], part['cpu']))
                for n in re.findall(rb'"(px[ef]\d+)"', l):
                    if (to := at.get(n.decode(), i)) != i:
                        callers[to].add(i)
                        times[to] += 1
        group, size = list(range(len(order))), [s['ops'] for s in order]

        def top(i):
            while group[i] != i:
                i = group[i]
            return i
        for i in sorted((i for i in times if times[i] == 1 and not order[i]['export']), key=lambda i: order[i]['ops']):
            a, b = sorted((top(i), top(*callers[i])))
            if a != b and kind[a] == kind[b] and size[a] + size[b] <= 2 * SIZE:
                group[b] = a
                size[a] += size[b]
        members = collections.defaultdict(list)
        for i in range(len(order)):
            members[top(i)].append(i)
        now, ops = [], 0
        for first, g in [*members.items(), (None, None)]:
            if now and (g is None or ops + size[first] > SIZE or kind[first] != kind[now[0]]):
                own = set(now)
                yield [piece[i] for i in now], kind[now[0]][1], order[now[0]]['name'], {order[i]['name'] for i in now if callers[i] and callers[i] <= own and not order[i]['export']}
                now, ops = [], 0
            if g:
                now, ops = now + g, ops + size[first]

    def lines(self, place):
        with open(f'{self.dir}/functions.jsonl.zst', 'rb') as f:
            f.seek(place[0])
            return subprocess.run(['zstd', '-qdc'], input=f.read(place[1]), stdout=subprocess.PIPE, check=True).stdout.splitlines()

    def functions(self, where):
        pieces = {place: self.lines(place) for place in {w[:2] for w in where}}
        return [json.loads(pieces[w[:2]][w[2]]) for w in where]


@functools.lru_cache(4)
def opened(name):
    return Unit(name)


def machine(text, own, foreign):
    """Blood's LLVM code of one package, ready to be an object of its own.
    - The game's functions get their plain names, and those of other packages are only declared.
    - Blood checks every address for null. C++ promises that these are not, so the check becomes that promise.
    - The library's functions and names of places in the source come along.
    - C++ is compiled with -fno-math-errno: sin and its like only give back a number. Said here too, sin and cos of one angle are one call.
    - Some functions of the towns are for AVX-512, although the rest of their unit is not.
    - A function that has a part written by hand asks that one. What was translated is left for the times when the part gives back that it cannot."""
    names = {}

    def plain(m):
        names[m[1]] = 1
        return '@' + m[1]
    text = re.sub(r'@"?blood\$[\w.]+?\.(px[ef]\d+)\$[0-9a-f]{32}"?', plain, text)
    out, drop, extra = [], False, set()
    for line in text.split('\n'):
        if drop:
            drop = line != '}'
            continue
        if line.startswith('define'):
            m = re.search(r'\.(\w+)\$[0-9a-f]{32}"?\(', line)
            if SHORT and m and m[1] in own['forms'] and (form := lanes.short(line, own['forms'][m[1]])):
                code, declared = form
                out += code
                extra |= declared
                drop = True
                continue
            if code := same_bits(line):
                out += code
                drop = True
                continue
            m = re.search(r'@(px[ef]\d+)\(', line)
            if m and m[1] in foreign:
                line = re.sub(r'^define (available_externally )?((internal|hidden) )?', 'declare hidden ', line).rsplit(' {', 1)[0]
                line = re.sub(r'\) [^()]*(#\d+)$', r') \1', line)
                out.append(line)
                drop = True
                continue
            if m:
                line = re.sub(r'^define ((internal|hidden) )?(?!available)', 'define hidden ', line)
                if m[1] not in own['noinline']:
                    line = line.replace(' noinline ', ' ')
                if m[1] in own['inner'] and m[1] not in own['hand']:
                    line = line.replace('define hidden ', 'define internal ', 1)
                if m[1] in own['avx512']:
                    line = re.sub(r' #(\d+)(?= [^#]*\{$)', r' #9000\1', line)
                if part := own['hand'].get(m[1]):
                    code, line = by_hand_first(line, m[1], part)
                    extra.add(code[0])
                    out += code[1:]
            elif re.search(r'@"?blood\$std\.ffi\.ffi_ptr_nonnull\$', line):
                out += [re.sub(r'^define ((available_externally|hidden|internal) )*', 'define internal ', line), '  %c = icmp ne i64 %arg_0, 0', '  call void @llvm.assume(i1 %c)', '  ret i8 0', '}']
                drop = True
                continue
            elif re.search(r'@"?blood\$\w+\.(main|all)\$', line):
                drop = True
                continue
            else:
                line = re.sub(r'^define ((available_externally|hidden|internal) )*', 'define internal ', line)
        elif re.match(r'@\S+ = external hidden (unnamed_addr )?constant ', line):
            line = re.sub(r'external hidden (.*?constant) (\[.*?\]|\S+?)(, align \d+)?$', r'internal \1 \2 zeroinitializer', line).replace('i8 zeroinitializer', 'i8 0')
        elif line.startswith('declare') and (m := re.search(r'@(blood_\w+|pxa\d+)\(', line)):
            helped = service(m[1])
            if helped:
                out.append(helped)
                continue
        if 'fastcc' in line:
            for n in set(re.findall(r'@(px[ef]\d+)\(', line)):
                if n in own['exports'] or n in foreign and foreign[n]:
                    line = re.sub(r'fastcc (?=[^@]*@' + n + r'\()', '', line)
        out.append(line)
    start, roomy = 0, set()
    for i, line in enumerate(out):  # a room is in use until its function returns, which Blood does not know
        if line.startswith('define'):
            start, roomy = i, set()
        elif m := re.search(r'@blood_room\w+\(ptr[^%)]*(%[\w.]+)', line):
            if m[1] in roomy:
                raise ValueError(f'two variables share the room {m[1]}')
            roomy.add(m[1])
        elif line == '}' and roomy:
            for j in range(start, i):
                if '@llvm.lifetime.' in out[j] and re.search(r'(%[\w.]+)\)', out[j])[1] in roomy:
                    out[j] = ''
    text = '\n'.join(out)
    text = re.sub(r'(?m)^(declare \w+ @(\w+)\([^)]*\)).*', lambda m: m[1] + ' nounwind willreturn memory(none)' if m[2] in emit.MATH else m[0], text)
    # As clang writes them for C++: the rest of Blood's own are for stacks that grow. The wide copies need theirs, the flag in CC only reaches C.
    text = re.sub(r' "(probe-stack|stack-probe-size|warn-stack-size)"="[^"]*"', '', text).replace('"frame-pointer"="non-leaf"', '"frame-pointer"="none" "prefer-vector-width"="512" "tune-cpu"="generic"')
    text += ''.join(f'\nattributes #9000{m[1]} = {{{m[2]} "target-cpu"="x86-64-v4" }}' for m in re.finditer(r'(?m)^attributes #(\d+) = \{(.*?)"target-cpu"="[^"]*".*\}$', text) if f' #9000{m[1]} ' in text)
    text += ''.join(f'\n{d}' for d in sorted(extra) if f'{d.split("(")[0]}(' not in text) + '\n'
    if '@llvm.assume(' in text and 'declare void @llvm.assume' not in text:
        text += '\ndeclare void @llvm.assume(i1 noundef)\n'
    if '@llvm.thread.pointer(' in text:
        text += '\ndeclare ptr @llvm.thread.pointer()\n'
    for f, t in (('memcpy.p0.p0', 'ptr'), ('memmove.p0.p0', 'ptr'), ('memset.p0', 'i8')):
        if f'@llvm.{f}.i64(' in text and f'declare void @llvm.{f}.i64(' not in text:
            text += f'\ndeclare void @llvm.{f}.i64(ptr, {t}, i64, i1 immarg)\n'
    for t in ('start', 'end'):
        if f'@llvm.lifetime.{t}.p0(' in text and f'declare void @llvm.lifetime.{t}.p0' not in text:
            text += f'\ndeclare void @llvm.lifetime.{t}.p0(i64 immarg, ptr nocapture)\n'
    return text


LLVM = {'f32': 'float', 'f64': 'double', 'i1': 'i8', 'p': 'i64'}


def handed(text, ways, wide):
    """How the game's functions hand things to each other. ways: of each function its arguments, what it gives back and whether C++ calls it.
    - Blood hands an address on as a number. As a pointer LLVM can follow it: then a place on the stack that one function lends to another
      is not taken for the memory behind every other address.
    - Blood hands lanes on and back through memory. Here they go in registers, as in C++. Up to `wide` bits: all functions of a unit have registers of that size."""
    out, begun, back, count = [], [], None, 0

    def lanes_of(t):
        m = re.fullmatch(r'v(\d+)([fip]\d*)', t)
        if m and int(m[1]) * emit.BITS[m[2]] <= wide:
            return f"<{m[1]} x {LLVM.get(m[2], m[2])}>", max(16, int(m[1]) * emit.BITS[m[2]] // 8)

    for line in text.split('\n'):
        if begun and not line.startswith('define'):
            labelled = re.match(r'\w+:', line)
            out += [line, *begun] if labelled else [*begun, line]
            begun = []
            continue
        if back and line.strip() == 'ret void':
            count += 1
            out += [f'  %back{count}.v = load {back[0]}, ptr %__sret, align {back[1]}', f'  ret {back[0]} %back{count}.v']
            continue
        if line == '}':
            back = None
        m = PLACED.match(line)
        if not m or not (way := ways.get(m[2])):
            out.append(line)
            continue
        kinds, rets, exported = way
        head, tail, after = m[1], m[4], []
        args = SPLIT.split(m[3]) if m[3] else []
        gives, room = len(rets) == 1 and not exported and lanes_of(rets[0]) or (None, 0)
        first = len(args) - len(kinds)
        if first not in (0, 1):
            raise ValueError(f'{m[2]} has {len(args)} arguments, not {len(kinds)}: {line[:300]}')
        if gives and first:
            to = args.pop(0).split()[-1]
            head = re.sub(r'\bvoid $', gives + ' ', head)
            if line.startswith('define'):
                back = gives, room
                begun.append(f'  %__sret = alloca {gives}, align {room}')
            elif not line.startswith('declare'):
                count += 1
                head = re.sub(r'^ +', f'  %got{count}.v = ', head)
                after.append(f'  store {gives} %got{count}.v, ptr {to}, align 16')
            first = 0
        for i, t in enumerate(kinds, first):
            name = args[i].split()[-1]
            if name.endswith(')'):
                raise ValueError(f'an argument in an unknown form: {line[:300]}')
            if t == 'p' and args[i].startswith('i64'):
                if line.startswith('define'):
                    begun.append(f'  {name} = ptrtoint ptr {name}.p to i64')
                    args[i] = f'ptr{args[i][3:]}.p'
                elif line.startswith('declare'):
                    args[i] = 'ptr' + args[i][3:]
                else:
                    count += 1
                    out.append(f'  %to{count}.p = inttoptr i64 {name} to ptr')
                    args[i] = f'ptr %to{count}.p'
            elif not exported and lanes_of(t) and args[i].startswith('ptr'):
                by, room = lanes_of(t)
                if line.startswith('define'):
                    begun += [f'  {name} = alloca {by}, align {room}', f'  store {by} {name}.v, ptr {name}, align {room}']
                    args[i] = f'{by} {name}.v'
                elif line.startswith('declare'):
                    args[i] = by
                else:
                    count += 1
                    out.append(f'  %to{count}.v = load {by}, ptr {name}, align 16')
                    args[i] = f'{by} %to{count}.v'
        out += [f"{head}@{m[2]}({', '.join(args)}){tail}", *after]
    return '\n'.join(out)


SPLIT = re.compile(r', (?![^{(]*[})])')
PLACED = re.compile(r'((?:define|declare| +(?:%\S+ = )?(?:tail |musttail |notail )?call) [^@]*)@(px[efc]\d+)\((.*)\)((?: [^()]*(?:\([^()]*\))?[^()]*)?)$')


def by_hand_first(line, name, part):
    """A function that asks the part, and the head under which the translated one goes on."""
    ret, args = re.match(rf'define hidden (?:fastcc )?(.*?) ?@{name}\((.*)\) [^()]*\{{$', line).groups()
    ret = re.sub(r'\b(noundef|nonnull) ', '', ret + ' ').strip()
    given = 'i32' if ret in ('i1', 'i8', 'i32') else ret
    own = re.sub(rf'^define hidden (.*)@{name}\(', rf'define internal \1@{name}_translated(', line)
    kind = 'fastcc ' if ' fastcc ' in line else ''
    code = [f"declare {given} @by_hand_{part}({re.sub(r' %[^,]+', '', args)})", re.sub(r' (align \d+ )?\{$', ' {', line)]
    if given != 'i32':
        end = ['  ret void'] if ret == 'void' else [f'  ret {ret} %x']
        return [*code, f"  {'' if ret == 'void' else '%x = '}call {given} @by_hand_{part}({args})", *end, '}'], own
    small = '%x' if ret == 'i32' else '%y'
    return [*code, f'  %x = call i32 @by_hand_{part}({args})', '  %no = icmp eq i32 %x, -1', '  br i1 %no, label %translated, label %done', 'done:',
            *([] if ret == 'i32' else [f'  %y = trunc i32 %x to {ret}']), f'  ret {ret} {small}', 'translated:', f'  %z = call {kind}{ret} @{name}_translated({args})', f'  ret {ret} %z', '}'], own


def same_bits(line):
    """The short form of a function of emit.cast."""
    m = re.match(r'define (.*?) ?(@"?blood\$[\w.]+\.as(\d+)_\w+\$[0-9a-f]{32}"?)\((.*)\) [^()]*\{$', line)
    if not m:
        return None
    ret = re.sub(r'\b(available_externally|hidden|internal|fastcc|noundef|nonnull)\b ?', '', m[1]).strip()
    size, args = m[3], m[4]
    into = '%__sret' if '%__sret' in args else None
    from_ = re.search(r'^(.*) (%arg_0)$', args.split('%__sret, ')[-1])
    if not from_ or (ret == 'void') != bool(into):
        raise ValueError(f'a cast in an unknown form: {line}')
    out = [f'define internal fastcc {ret} {m[2]}({args}) alwaysinline nounwind {{']
    if from_[1].startswith('ptr'):
        at = '%arg_0'
    else:
        at = '%s'
        out += [f'  %s = alloca [{size} x i8], align 64', f"  store {from_[1].replace('noundef', '').strip()} %arg_0, ptr %s, align 64"]
    if into:
        return out + [f'  call void @llvm.memcpy.p0.p0.i64(ptr {into}, ptr {at}, i64 {size}, i1 false)', '  ret void', '}']
    return out + [f'  %x = load {ret}, ptr {at}, align 1', f'  ret {ret} %x', '}']


def service(name):
    """The few things that Blood cannot say: the address of a variable or of the unit's data, and atomics on an address."""
    if m := re.match(r'blood_room(\d+)a\d+$', name):  # what was in it before does not matter, as on any stack
        return f'define internal i64 @{name}(ptr %p) alwaysinline nounwind {{\n  call void @llvm.lifetime.end.p0(i64 {m[1]}, ptr %p)\n  call void @llvm.lifetime.start.p0(i64 {m[1]}, ptr %p)\n  %i = ptrtoint ptr %p to i64\n  ret i64 %i\n}}'
    if m := re.match(r'blood_at_(\w+)$', name):
        return f'@{m[1]} = external hidden global i8\ndefine internal i64 @{name}() alwaysinline nounwind {{ ret i64 ptrtoint (ptr @{m[1]} to i64) }}'
    if m := re.match(r'blood_thread_(\w+)$', name):  # a thread's own data lies at the same distance from the thread's address in every thread
        return (f'@{m[1]} = external hidden constant i32\ndefine internal i64 @{name}() alwaysinline nounwind {{\n  %t = call ptr @llvm.thread.pointer()\n'
                f'  %f = load i32, ptr @{m[1]}\n  %d = sext i32 %f to i64\n  %a = getelementptr i8, ptr %t, i64 %d\n  %i = ptrtoint ptr %a to i64\n  ret i64 %i\n}}')
    if m := re.match(r'pxa(\d+)$', name):  # the table of the unit's addresses. The bridge has a function for it, but its place is known
        return f'@pxt{m[1]} = external hidden constant i8\ndefine internal i64 @{name}() alwaysinline nounwind {{ ret i64 ptrtoint (ptr @pxt{m[1]} to i64) }}'
    if name == 'blood_move':  # LLVM then knows that two places in one struct are not the same memory. Of a sum of two numbers it does not
        return ('define internal i64 @blood_move(i64 %p, i64 %n) alwaysinline nounwind {\n  %a = inttoptr i64 %p to ptr\n  %b = getelementptr i8, ptr %a, i64 %n\n'
                '  %i = ptrtoint ptr %b to i64\n  ret i64 %i\n}')
    if name == 'blood_nothing':
        return 'define internal i64 @blood_nothing() alwaysinline nounwind { ret i64 0 }'
    if name == 'blood_never':  # C++ says that this place is not reached
        return 'define internal void @blood_never() alwaysinline nounwind { unreachable }'
    if name == 'blood_stop':
        return 'declare void @llvm.trap()\ndefine internal void @blood_stop() alwaysinline nounwind {\n  call void @llvm.trap()\n  ret void\n}'
    if name == 'blood_fence':
        return 'define internal void @blood_fence() alwaysinline nounwind {\n  fence seq_cst\n  ret void\n}'
    if m := re.match(r'blood_(memcpy|memmove|memset)$', name):  # LLVM's own, which become a few moves where the length is known and small
        if m[1] == 'memset':
            return f'define internal void @{name}(i64 %a, i8 %b, i64 %n) alwaysinline nounwind {{\n  %p = inttoptr i64 %a to ptr\n  call void @llvm.memset.p0.i64(ptr %p, i8 %b, i64 %n, i1 false)\n  ret void\n}}'
        return (f'define internal void @{name}(i64 %a, i64 %b, i64 %n) alwaysinline nounwind {{\n  %p = inttoptr i64 %a to ptr\n  %q = inttoptr i64 %b to ptr\n'
                f'  call void @llvm.{m[1]}.p0.p0.i64(ptr %p, ptr %q, i64 %n, i1 false)\n  ret void\n}}')
    if m := re.match(r'blood_atomic_(\w+)_(i\d+|p)$', name):
        k, t = m[1], m[2]
        a = f'align {int(t[1:]) // 8}'
        head = '  %q = inttoptr i64 %p to ptr\n'
        if k == 'load':
            return f'define internal {t} @{name}(i64 %p) alwaysinline nounwind {{\n{head}  %x = load atomic {t}, ptr %q seq_cst, {a}\n  ret {t} %x\n}}'
        if k == 'store':
            return f'define internal void @{name}(i64 %p, {t} %x) alwaysinline nounwind {{\n{head}  store atomic {t} %x, ptr %q seq_cst, {a}\n  ret void\n}}'
        if k == 'cmpxchg':
            return f'define internal {t} @{name}(i64 %p, {t} %a, {t} %b) alwaysinline nounwind {{\n{head}  %x = cmpxchg ptr %q, {t} %a, {t} %b seq_cst seq_cst\n  %y = extractvalue {{ {t}, i1 }} %x, 0\n  ret {t} %y\n}}'
        return f'define internal {t} @{name}(i64 %p, {t} %a) alwaysinline nounwind {{\n{head}  %x = atomicrmw {k} ptr %q, {t} %a seq_cst\n  ret {t} %x\n}}'


def compile_one(unit, where, march, hand={}, inner=frozenset()):
    """One package to one object. Runs in a process of its own."""
    began = time.time()
    u = opened(unit)
    functions = u.functions(where)
    name = functions[0]['name'][1:]
    p = emit.Package(name, functions, u.signatures, u.imports, u.globals, march)
    package, source, stubs = p.source()
    hand = {f['name']: hand[f['name']] for f in functions if f['name'] in hand}
    h = hashlib.sha256('\0'.join([package, source, march, str(SHORT and sorted(p.forms.items())), *map(str, sorted(hand.items())), *(f['name'] for f in functions if f['name'] in inner), *sorted(f['name'] for f in functions if f.get('avx512')), *CC, VERSION]).encode()).hexdigest()[:24]
    target = f'{OUT}/kept/{h}.o'
    if os.path.exists(target):
        os.utime(target)
        return target, None
    keep = os.environ.get('CPUW_BLOOD_SOURCES')
    if keep:
        os.makedirs(f'{keep}/{name}', exist_ok=True)
        open(f'{keep}/{name}/package.blood', 'w').write(package)
        open(f'{keep}/{name}/render.blood', 'w').write(source)
    with tempfile.TemporaryDirectory(dir=f'{OUT}/work') as d:
        os.makedirs(f'{d}/{name}')
        open(f'{d}/{name}/package.blood', 'w').write(package)
        open(f'{d}/{name}/render.blood', 'w').write(source)
        wrote = time.time()
        run([BLOOD, 'build', f'{name}.main', '--release', '--emit', 'ir', '-o', f'{d}/ir'], f'{d}/{name}',
            env={**os.environ, 'BLOOD_TOOLCHAIN': 'local', 'BLOOD_DB': f'{d}/db', 'XDG_CACHE_HOME': d, 'BLOOD_CPU': march, 'BLOOD_JOBS': '1'})
        blood = time.time()
        own = {'forms': p.forms, 'noinline': {f['name'] for f in functions if f.get('noinline')}, 'avx512': {f['name'] for f in functions if f.get('avx512')}, 'exports': {f['name'] for f in functions if u.signatures[f['name']]['export']}, 'inner': inner, 'hand': hand}
        foreign = {n: u.signatures[n]['export'] for n in stubs}
        # As one module, so that LLVM can put every function where it is called.
        run(['llvm-link-18', '-S', '-o', f'{d}/raw.ll', *(f'{d}/ir/{f}' for f in sorted(os.listdir(f'{d}/ir')) if re.fullmatch(r'\d+-shard_\d+\.ll', f))], d)
        with open(f'{d}/all.ll', 'w') as f:
            f.write(handed(machine(open(f'{d}/raw.ll').read(), own, foreign), u.ways, 512 if march == 'x86-64-v4' else 128))
        if keep:
            shutil.copy(f'{d}/raw.ll', f'{keep}/{name}')
            shutil.copy(f'{d}/all.ll', f'{keep}/{name}')
        run([*CC, f'-march={march}', '-c', f'{d}/all.ll', '-o', f'{d}/all.o'], d)
        shutil.move(f'{d}/all.o', target)
    return target, (sum(u.signatures[f['name']]['ops'] for f in functions), wrote - began, blood - wrote, time.time() - blood)


SHORT = True  # whether lanes.py says how the small functions of lanes are written
VERSION = ''  # of what turns Blood source into objects


def ready():
    global VERSION
    for d in ('kept', 'work', 'units'):
        os.makedirs(f'{OUT}/{d}', exist_ok=True)
    VERSION = ''.join(map(inspect.getsource, (machine, handed, by_hand_first, same_bits, service, lanes))) + run([BLOOD, '--version'], OUT, env={**os.environ, 'BLOOD_TOOLCHAIN': 'local'}).strip()


def plan_of(unit):
    return list(Unit(unit).packages())


def compile_units(names, jobs):
    """All packages of these units, each unit then as one object with its bridge."""
    began, spent, failed = time.time(), [0.0] * 3, 0
    objects, left = {n: [] for n in names}, {}
    hand = by_hand.parts('blood', names)
    with cf.ProcessPoolExecutor(jobs, initializer=ready) as pool:
        waiting = {}
        for n, plan in zip(names, pool.map(plan_of, names)):
            for where, march, first, inner in plan:
                waiting[pool.submit(compile_one, n, where, march, hand.get(n, {}), inner)] = n, first
                left[n] = left.get(n, 0) + 1
        whole = dict(left)
        for job in cf.as_completed(waiting):
            n, first = waiting[job]
            left[n] -= 1
            try:
                path, took = job.result()
                objects[n].append(path)
                if took:
                    spent = [a + b for a, b in zip(spent, took[1:])]
                    if sum(took[1:]) > 100:
                        print(f'slow: {n} {first}, {took[0]} ops, Blood {took[2]:.0f} s, LLVM {took[3]:.0f} s', flush=True)
            except Exception as e:
                failed += 1
                print(f'FAILED {n} {first}: {type(e).__name__} {str(e)[:900]}', flush=True)
            if not left[n]:
                if len(objects[n]) == whole[n]:
                    out = f'{OUT}/units/{n}.o'
                    run(['ld', '-r', '-o', out + '.new', f'{STREAMS}/{n}/bridge.o', *sorted(objects[n])], OUT)
                    os.replace(out + '.new', out)
                print(f'{n}  {time.time() - began:.0f} s', flush=True)
    print(f'{len(waiting)} packages, {failed} failed, {time.time() - began:.0f} s; CPU: writing {spent[0]:.0f} s, Blood {spent[1]:.0f} s, LLVM {spent[2]:.0f} s', flush=True)
    if failed:
        raise SystemExit(1)


def hand():
    """The parts written by hand as one object, and where the linker finds what they use of the game."""
    folder, names, units = f'{HERE}/by-hand', [], {}
    run([sys.executable, f'{folder}/build.py', f'{OUT}/by-hand.o'], OUT)
    for f in sorted(os.listdir(folder)):
        if f.endswith('.blood'):
            for alias, unit, cpp in re.findall(r'(?m)^// uses (\w+) (\S+) (\S+)$', open(f'{folder}/{f}').read()):
                u = units.get(unit) or units.setdefault(unit, by_hand.Unit(unit))
                names += [f'-Wl,--defsym=hand_{alias}={x}' for x in (u.find(cpp) or [f'pxt{b}+{8 * i}' for (b, i), g in u.globals.items() if g['name'] == cpp])[:1]]
    return [f'{OUT}/by-hand.o', *names]


def link(out):
    t = game.load('places/places.json')
    order = ['player', 'scene', *(p['name'] for p in t['places']), *('places-' + c['source'][:-4] for c in t['controls']), 'cable', 'traffic', 'core']
    os.makedirs(out, exist_ok=True)
    run(['gcc', '-O2', '-fPIC', '-c', f'{HERE}/runtime.c', '-o', f'{OUT}/runtime.o'], OUT)
    run([*game.HOST, '-pie', '-Wl,-z,noexecstack', '-Wl,--build-id=none', *(f'{OUT}/units/{n}.o' for n in order), *hand(), f'{OUT}/runtime.o',
         '-pthread', '-lssl', '-lcrypto', '-lyuv', '-ljpeg', '-ldl', '-o', f'{out}/player.new'], OUT)
    os.replace(f'{out}/player.new', f'{out}/player')
    shutil.copy(f'{TOP}/game/settings/worker.json', out)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('out', nargs='?')
    a.add_argument('--units', help='only compile these, with commas between them')
    a.add_argument('--jobs', type=int, default=os.cpu_count())
    a = a.parse_args()
    if not a.out and not a.units:
        sys.exit(__doc__)
    ready()
    if a.units:
        return compile_units(a.units.split(','), a.jobs)
    subprocess.run([sys.executable, f'{TOP}/ports/translate/translate.py'], check=True)
    compile_units(sorted(os.listdir(STREAMS)), a.jobs)
    link(os.path.abspath(a.out))
    for f in os.scandir(f'{OUT}/kept'):
        if time.time() - f.stat().st_mtime > 2 * 86400:  # no build has used it for two days
            os.remove(f)
    by_hand.lost('blood')


if __name__ == '__main__':
    main()
