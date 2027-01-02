"""Ops of the stream as LLVM code. Blood has no word for some of them: gather, permute, masked loads, rounding of 16 lanes.
emit.py writes these lane by lane in Blood, and build.py puts the code from here in the place of those small functions."""
import re
from emit import BITS, element, lanes

E = {'p': 'i64', 'f32': 'float', 'f64': 'double'}


def ll(t, memory=False):
    e = 'i8' if memory and element(t) == 'i1' else E.get(element(t), element(t))
    return e if lanes(t) == 1 else f'<{lanes(t)} x {e}>'


LLVM = {'fabs': 'fabs', 'sqrt': 'sqrt', 'floor': 'floor', 'ceil': 'ceil', 'ftrunc': 'trunc', 'rint': 'rint', 'round': 'round', 'fma': 'fma', 'copysign': 'copysign', 'minnum': 'minnum', 'maxnum': 'maxnum',
        'smin': 'smin', 'smax': 'smax', 'umin': 'umin', 'umax': 'umax', 'uadd.sat': 'uadd.sat', 'usub.sat': 'usub.sat', 'sadd.sat': 'sadd.sat', 'ssub.sat': 'ssub.sat',
        'ctpop': 'ctpop', 'bswap': 'bswap', 'bitreverse': 'bitreverse', 'fshl': 'fshl', 'fshr': 'fshr'}


def name(t):
    return re.sub(r'\W', '', ll(t).replace('float', 'f32').replace('double', 'f64').replace(' x ', '')) if lanes(t) == 1 else f'v{lanes(t)}' + {'p': 'i64'}.get(element(t), element(t))


GATHER = {'v16f32': 'gather.dps.512', 'v16i32': 'gather.dpi.512', 'v8f64': 'gather.dpd.512', 'v8i64': 'gather.dpq.512',
          'v8f32': 'gather3siv8.sf', 'v8i32': 'gather3siv8.si', 'v4f64': 'gather3siv4.df', 'v4i64': 'gather3siv4.di'}
# What holds so many lanes, and the end of the names of its instructions. Only AVX-512 has the last two.
REGISTER = {'f32': ('sse.%s.ss', 'v4f32', ''), 'f64': ('sse2.%s.sd', 'v2f64', ''), 'v4f32': ('sse.%s.ps', '', ''), 'v2f64': ('sse2.%s.pd', '', ''), 'v8f32': ('avx.%s.ps.256', '', ''),
            'v4f64': ('avx.%s.pd.256', '', ''), 'v16f32': ('avx512.%s.ps.512', '', 'i32 4'), 'v8f64': ('avx512.%s.pd.512', '', 'i32 4')}

# The instructions that make whole numbers of floats: their name, how many lanes go in, and how many come out.
TRUNCATE = {
    (0, 'f32', 'i32'): [('sse.cvttss2si', 1, 1), ('sse2.cvttps2dq', 4, 4), ('avx.cvtt.ps2dq.256', 8, 8), ('avx512.mask.cvttps2dq.512', 16, 16)],
    (0, 'f64', 'i32'): [('sse2.cvttsd2si', 1, 1), ('sse2.cvttpd2dq', 2, 4), ('avx.cvtt.pd2dq.256', 4, 4), ('avx512.mask.cvttpd2dq.512', 8, 8)],
    (0, 'f32', 'i64'): [('sse.cvttss2si64', 1, 1)],
    (0, 'f64', 'i64'): [('sse2.cvttsd2si64', 1, 1), ('avx512.mask.cvttpd2qq.128', 2, 2), ('avx512.mask.cvttpd2qq.256', 4, 4), ('avx512.mask.cvttpd2qq.512', 8, 8)],
    (1, 'f32', 'i32'): [('avx512.cvttss2usi', 1, 1), ('avx512.mask.cvttps2udq.128', 4, 4), ('avx512.mask.cvttps2udq.256', 8, 8), ('avx512.mask.cvttps2udq.512', 16, 16)],
    (1, 'f64', 'i32'): [('avx512.cvttsd2usi', 1, 1), ('avx512.mask.cvttpd2udq.128', 2, 4), ('avx512.mask.cvttpd2udq.256', 4, 4), ('avx512.mask.cvttpd2udq.512', 8, 8)],
    (1, 'f32', 'i64'): [('avx512.cvttss2usi64', 1, 1)],
    (1, 'f64', 'i64'): [('avx512.cvttsd2usi64', 1, 1), ('avx512.mask.cvttpd2uqq.128', 2, 2), ('avx512.mask.cvttpd2uqq.256', 4, 4), ('avx512.mask.cvttpd2uqq.512', 8, 8)],
}


def whole(op, d, t, x, call):
    """Floats as whole numbers, with the instruction itself: see `whole` in emit.py. None where there is no single one."""
    a, b, n, v4 = element(t), element(d), lanes(d), op.endswith('.v4')
    middle = 'i32' if BITS[b] < 32 else b  # shorter ones are cut off
    fit = [f for f in TRUNCATE[op.startswith('fptoui') and middle == b, a, middle] if (n > 1) <= (f[1] > 1) and f[1] >= n and (v4 or 'avx512' not in f[0])]
    if not fit:
        return None
    f, take, give = fit[0]
    out, lane = [], ll(a)
    if n == 1:
        take = 4 if a == 'f32' else 2
        out.append(f'%in = insertelement <{take} x {lane}> zeroinitializer, {x}, i64 0')
    elif take > n:
        out.append(f'%in = shufflevector {x}, {ll(t)} zeroinitializer, <{take} x i32> <{", ".join(f"i32 {min(i, n)}" for i in range(take))}>')
    r = f'<{give} x {middle}>' if n > 1 else middle
    more = [f'{r} zeroinitializer', f'i{max(take, 8)} -1'] if '.mask.' in f else []
    if f.endswith('.512') or 'usi' in f:
        more.append('i32 4')
    out.append(f'%all = {call(f"llvm.x86.{f}", r, f"<{take} x {lane}> %in" if out else x, *more)}')
    v = f'{r} %all'
    if give > n > 1:
        out.append(f'%some = shufflevector {v}, {r} poison, <{n} x i32> <{", ".join(f"i32 {i}" for i in range(n))}>')
        v = f'<{n} x {middle}> %some'
    return [*out, f'%x = {"trunc" if middle != b else "bitcast"} {v} to {ll(d)}']


def plain(op, d, ts, align, mask, v, declared):
    """The op as LLVM code: lines, with %x as the result."""
    D, T = ll(d) if d != 'v' else '', [ll(t) for t in ts]

    def call(f, ret, *args):
        declared.add(f'declare {ret} @{f}({", ".join(a.rsplit(" ", 1)[0] for a in args)})')
        return f'call {ret} @{f}({", ".join(args)})'
    a = [f'{t} {x}' for t, x in zip(T, v)]
    if op in ('insert', 'extract') and lanes(ts[0]) == 1:
        return [f'%x = bitcast {a[op == "insert"]} to {D}']
    if op in ('add', 'sub', 'mul', 'and', 'or', 'xor', 'shl', 'lshr', 'ashr', 'udiv', 'urem', 'sdiv', 'srem', 'fadd', 'fsub', 'fmul', 'fdiv', 'frem'):
        return [f'%x = {op} {a[0]}, {v[1]}']
    if op == 'ptradd':
        return [f'%x = add {a[0]}, {v[1]}']
    if op == 'fneg':
        return [f'%x = fneg {a[0]}']
    if op in LLVM:
        return [f'%x = {call(f"llvm.{LLVM[op]}.{name(d)}", D, *a)}']
    if op[:7] in ('max.x86', 'min.x86'):
        f, wide, more = REGISTER.get(d, ('', '', ''))
        if not f or more and not op.endswith('.v4'):
            return None
        W = ll(wide or d)
        r = call(f'llvm.x86.{f % op[:3]}', W, *(f'{W} {x}' for x in (('%a', '%b') if wide else v)), *([more] if more else []))
        return [f'%a = insertelement {W} poison, {a[0]}, i64 0', f'%b = insertelement {W} poison, {a[1]}, i64 0', f'%r = {r}', f'%x = extractelement {W} %r, i64 0'] if wide else [f'%x = {r}']
    if op in ('ctlz', 'cttz'):
        return [f'%x = {call(f"llvm.{op}.{name(d)}", D, a[0], "i1 false")}']
    if op[:5] in ('icmp.', 'fcmp.'):
        return [f'%x = {op[:4]} {op[5:]} {a[0]}, {v[1]}']
    if op == 'select':
        return [f'%x = select {a[0]}, {a[1]}, {a[2]}']
    if op in ('trunc', 'zext', 'sext', 'fptrunc', 'fpext', 'uitofp', 'sitofp', 'bitcast'):
        return [f'%x = {op} {a[0]} to {D}' if D != T[0] else f'%x = bitcast {a[0]} to {D}']
    if op in ('ptrtoint', 'inttoptr', 'copy'):
        return [f'%x = bitcast {a[0]} to {D}']
    if op in ('fptosi.sat', 'fptoui.sat'):
        return [f'%x = {call(f"llvm.{op}.{name(d)}.{name(ts[0])}", D, a[0])}']
    if op in ('fptosi', 'fptoui', 'fptosi.x86', 'fptosi.v4', 'fptoui.v4', 'fptosi.x86.v4'):
        return whole(op, d, ts[0], a[0], call)
    if op == 'mask':
        return [f'%m = bitcast {a[0]} to i{lanes(ts[0])}', f'%x = zext i{lanes(ts[0])} %m to {D}' if lanes(ts[0]) < BITS[d] else f'%x = bitcast i{lanes(ts[0])} %m to {D}']
    if op == 'splat':
        n = lanes(d)
        return [f'%i = insertelement {D} poison, {a[0]}, i64 0', f'%x = shufflevector {D} %i, {D} poison, <{n} x i32> zeroinitializer']
    if op == 'extract':
        return [f'%x = extractelement {a[0]}, {a[1]}']
    if op == 'insert':
        return [f'%x = insertelement {a[0]}, {a[1]}, {a[2]}']
    if op in ('permute', 'permute2'):
        f = {('permute', 'v16f32'): 'avx512.permvar.sf.512', ('permute', 'v16i32'): 'avx512.permvar.si.512', ('permute', 'v8f32'): 'avx2.permps', ('permute', 'v8i32'): 'avx2.permd',
             ('permute2', 'v16f32'): 'avx512.vpermi2var.ps.512', ('permute2', 'v16i32'): 'avx512.vpermi2var.d.512'}.get((op, d))
        return f and [f'%x = {call(f"llvm.x86.{f}", D, *(a if op == "permute" else (a[0], a[2], a[1])))}']
    if op == 'shuffle' and lanes(ts[0]) == 1:
        return plain('splat', d, ts[:1], 0, (), v[:1], declared) if lanes(d) > 1 and max(mask) < 1 else None
    if op == 'shuffle' and lanes(d) == 1:
        return [f'%x = extractelement {a[max(mask[0], 0) // lanes(ts[0])]}, i64 {max(mask[0], 0) % lanes(ts[0])}']
    if op == 'shuffle':
        return [f'%x = shufflevector {a[0]}, {a[1] if len(a) > 1 else T[0] + " poison"}, <{len(mask)} x i32> <{", ".join("i32 " + ("poison" if m < 0 else str(m)) for m in mask)}>']
    if op.startswith('reduce.'):
        k = op[7:]
        k = {'minnum': 'fmin', 'maxnum': 'fmax'}.get(k, k)
        return [f'%x = {call(f"llvm.vector.reduce.{k}.{name(ts[-1])}", D, *a)}']
    if op == 'load':
        return [f'%q = inttoptr {a[0]} to ptr', *([f'%b = load {ll(d, True)}, ptr %q, align {align}', f'%x = trunc {ll(d, True)} %b to {D}'] if element(d) == 'i1' else [f'%x = load {D}, ptr %q, align {align}'])]
    if op == 'store':
        return [f'%q = inttoptr {a[0]} to ptr', *([f'%b = zext {a[1]} to {ll(ts[1], True)}', f'store {ll(ts[1], True)} %b, ptr %q, align {align}'] if element(ts[1]) == 'i1' else [f'store {a[1]}, ptr %q, align {align}'])]
    n = lanes(ts[0])
    if op == 'mload':
        return [f'%q = inttoptr {a[0]} to ptr', f'%x = {call(f"llvm.masked.load.{name(d)}.p0", D, "ptr %q", f"i32 {align}", a[1], a[2])}']
    if op == 'mstore':
        return [f'%q = inttoptr {a[0]} to ptr', call(f'llvm.masked.store.{name(ts[2])}.p0', 'void', a[2], 'ptr %q', f'i32 {align}', a[1])]
    if op == 'gather':
        return [f'%q = inttoptr {a[0]} to <{n} x ptr>', f'%x = {call(f"llvm.masked.gather.{name(d)}.v{n}p0", D, f"<{n} x ptr> %q", f"i32 {align}", a[1], a[2])}']
    if op.startswith('gather.'):
        n, scale = lanes(d), int(op.split('.')[1])
        table = f'%b = inttoptr {a[0]} to ptr'
        if f := op.endswith('.v4') and GATHER.get(d):  # LLVM makes long numbers of the short ones, and where it does that in another block, two lookups of one
            return [table, f'%x = {call(f"llvm.x86.avx512.mask.{f}", D, a[3], "ptr %b", a[1], a[2], f"i32 {scale}")}']
        return [table, f'%q = getelementptr i{8 * scale}, ptr %b, {a[1]}', f'%x = {call(f"llvm.masked.gather.{name(d)}.v{n}p0", D, f"<{n} x ptr> %q", f"i32 {align}", a[2], a[3])}']
    if op == 'scatter':
        return [f'%q = inttoptr {a[0]} to <{n} x ptr>', call(f'llvm.masked.scatter.{name(ts[2])}.v{n}p0', 'void', a[2], f'<{n} x ptr> %q', f'i32 {align}', a[1])]
    if op in ('compress', 'expand') and BITS[element(d)] >= 32 and n >= 8:
        return [f'%x = {call(f"llvm.x86.avx512.mask.{op}.{name(d)}", D, a[0], a[2], a[1])}']
    if op == 'mload.expand' and BITS[element(d)] >= 32:
        return [f'%q = inttoptr {a[0]} to ptr', f'%x = {call(f"llvm.masked.expandload.{name(d)}", D, "ptr %q", a[1], a[2])}']
    if op == 'mstore.compress' and BITS[element(ts[2])] >= 32:
        return [f'%q = inttoptr {a[0]} to ptr', call(f'llvm.masked.compressstore.{name(ts[2])}', 'void', a[2], 'ptr %q', a[1])]
    if op == 'permute.bytes':
        return [f'%x = {call("llvm.x86." + {16: "ssse3.pshuf.b.128", 32: "avx2.pshuf.b", 64: "avx512.pshuf.b.512"}[lanes(d)], D, *a)}']
    if op == 'scalef' and d in ('v16f32', 'v8f64'):
        return [f'%x = {call("llvm.x86.avx512.mask.scalef." + ("ps" if d == "v16f32" else "pd") + ".512", D, *a, f"{D} zeroinitializer", f"i{lanes(d)} -1", "i32 4")}']
    return None


def short(line, kind):
    """A function of emit.each with the header `line` as that one op, or as few as LLVM needs. None if it is better as it stands."""
    op, d, ts, align, mask = kind
    m = re.match(r'define (.*?) ?(@"?blood\$[\w.]+\$[0-9a-f]{32}"?)\((.*)\) [^()]*\{$', line)
    ret = re.sub(r'\b(available_externally|hidden|internal|fastcc|noundef|nonnull)\b ?', '', m[1]).strip()
    into = '%__sret' in m[3]
    args = re.findall(r'(?:^|, )((?:[^,<\[{(]|<[^>]*>|\[.*?\]+|\{[^}]*\}|\([^)]*\))*?) (%arg_\d+)(?=,|$)', m[3].split('%__sret, ')[-1])
    if len(args) != len(ts):
        raise ValueError(f'{len(args)} arguments for {kind}: {line}')
    out, v, declared = [f'define internal fastcc {ret} {m[2]}({m[3]}) alwaysinline nounwind {{'], [], set()
    for k, ((form, x), t) in enumerate(zip(args, ts)):
        form = form.replace('noundef', '').strip()
        if form == ll(t):
            v.append(x)
            continue
        at = x
        if not form.startswith('ptr'):
            at = f'%room{k}'
            out += [f'{at} = alloca {ll(t, True)}, align 64', f'store {form} {x}, ptr {at}, align 64']
        out.append(f'%in{k} = load {ll(t, True)}, ptr {at}, align {1 if form.startswith("ptr") else 64}')
        if element(t) == 'i1':
            out.append(f'%on{k} = trunc {ll(t, True)} %in{k} to {ll(t)}')
        v.append(f'%on{k}' if element(t) == 'i1' else f'%in{k}')
    code = plain(op, d, ts, align, mask, v, declared)
    if code is None:
        return None
    out += code
    if d == 'v':
        return [*out, 'ret void' if ret == 'void' else f'ret {ret} 0', '}'], declared
    x = '%x'
    if ret == ll(d):
        return [*out, f'ret {ret} %x', '}'], declared
    if element(d) == 'i1':
        out.append(f'%byte = zext {ll(d)} %x to {ll(d, True)}')
        x = '%byte'
    if into:
        return [*out, f'store {ll(d, True)} {x}, ptr %__sret, align 1', 'ret void', '}'], declared
    return [*out, f'%back = alloca {ll(d, True)}, align 64', f'store {ll(d, True)} {x}, ptr %back, align 64', f'%y = load {ret}, ptr %back, align 64', f'ret {ret} %y', '}'], declared
