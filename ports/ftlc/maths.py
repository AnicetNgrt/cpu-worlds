"""glibc's own mathematical functions, compiled by FTLC, for the link of the player.

FTLC brings its own: std::atan2, hypot, cbrt, tanh and the ones for floats give another last bit than glibc's, which the C++ player has.
A town that throws its dice with them puts a stone or a plant elsewhere. A function that the program defines itself comes before FTLC's.
"""
import concurrent.futures as cf, hashlib, io, os, re, subprocess, tarfile, urllib.request

HERE = os.path.dirname(os.path.abspath(__file__)) + '/maths'
VERSION, SUM = '2.39', 'f77bd47cf8170c57365ae7bf86696c118adb3b120d3259c64c502d3dc1e2d926'
FROM = 'https://ftp.gnu.org/gnu/glibc/', 'https://mirrors.kernel.org/gnu/glibc/'
D, F = 'sysdeps/ieee754/dbl-64', 'sysdeps/ieee754/flt-32'
# What glibc compiles once more for processors with FMA, and picks there. GCC makes a*b+c one step in these, see fused.hpp.
FUSED = {'s_sin': {'__sin': 'sin', '__cos': 'cos'}, 's_sincos': {'__sincos': 'sincos'}, 's_tan': {'__tan': 'tan'}, 's_atan': {'__atan': 'atan'}, 'e_atan2': {'__ieee754_atan2': 'atan2'},
         'e_asin': {'__ieee754_asin': 'asin', '__ieee754_acos': 'acos'}, 's_expm1': {'__expm1': 'expm1'}, 's_log1p': {'__log1p': 'log1p'}}
PLAIN = {D: {'sincostab': {}, 'branred': {}, 'e_hypot': {'__hypot': 'hypot'}, 's_cbrt': {'__cbrt': 'cbrt'}, 's_tanh': {'__tanh': 'tanh'}, 's_erf': {'__erf': 'erf', '__erfc': 'erfc'}, 'e_sinh': {'__ieee754_sinh': 'sinh'},
             'e_cosh': {'__ieee754_cosh': 'cosh'}, 's_asinh': {'__asinh': 'asinh'}, 'e_atanh': {'__ieee754_atanh': 'atanh'}, 'e_log10': {'__ieee754_log10': 'log10'}},
         F: {'s_sinf': {'SINF': 'sinf'}, 's_cosf': {'COSF': 'cosf'}, 's_sincosf': {'SINCOSF': 'sincosf'}, 's_sincosf_data': {}, 's_tanf': {'__tanf': 'tanf'}, 'k_tanf': {}, 'e_asinf': {'__ieee754_asinf': 'asinf'},
             'e_acosf': {'__ieee754_acosf': 'acosf'}, 's_atanf': {'__atanf': 'atanf'}, 'e_atan2f': {'__ieee754_atan2f': 'atan2f'}, 's_cbrtf': {'__cbrtf': 'cbrtf'}, 's_tanhf': {'__tanhf': 'tanhf'},
             's_expm1f': {'__expm1f': 'expm1f'}, 'e_sinhf': {'__ieee754_sinhf': 'sinhf'}, 'e_coshf': {'__ieee754_coshf': 'coshf'}, 's_log1pf': {'__log1pf': 'log1pf'}, 's_asinhf': {'__asinhf': 'asinhf'},
             'e_atanhf': {'__ieee754_atanhf': 'atanhf'}, 's_erff': {'__erff': 'erff', '__erfcf': 'erfcf'}, 'e_log10f': {'__ieee754_log10f': 'log10f'}}}
# How these call one another. exp, log and pow are the same in FTLC's own library.
INNER = {'__branred': 'ftl_branred', '__ieee754_exp': 'exp', '__ieee754_log': 'log', '__ieee754_sqrt': 'sqrt', '__ieee754_expf': 'expf', '__ieee754_logf': 'logf', '__ieee754_sqrtf': 'sqrtf',
         **{f'__{n}': n for n in ('expm1', 'log1p', 'expm1f', 'log1pf', 'atanf', 'cosf', 'sinf')}}
# A product under a name of its own: GCC fuses it into the sums that use it, unless another branch needs it as well. And constants that must be of the same type as the other side.
NAMED = {
    's_sin': [(r't1 = (xn \* pp3);(\s+t2 = y - )t1;(\s+db = \(y - t2\) - )t1;', r'Product q3 = \1;\2q3;\3q3;'),
              (r't1 = (xn \* pp4);(\s+b = t2 - )t1;(\s+db \+= \(t2 - b\) - )t1;', r'Product q4 = \1;\2q4;\3q4;'), ('extern const union', 'extern "C" const union')],
    's_sincos': [(r': __branred \(x, &a, &da\)', ': int4(__branred (x, &a, &da))')],
    's_tan': [(r't2 \*= x \* x2;\s+y = x \+ t2;', 'y = x + t2 * (x * x2);'), (r'da = (xn \* \w+\.d);(\s+\w+ = t1 - )da;(\s+da = \(t1 - \w+\) - )da;', r'{Product q = \1;\2q;\3q;}'),
              (r't1 = (xn \* pp4\.d);(\s+a = t - )t1;(\s+da = \(\(t - a\) - )t1\)', r'Product q4 = \1;\2q4;\3q4)')],
    's_atan': [(r'yy \*= ([^;]+);(\s+t1 = [^;]+;)?\s+y = (x|t1) \+ yy;', r'\2 y = \3 + yy * (\1);'), (r'\bww = ', 'Product ww = '), (r'yy \*= (w \* v);(.*?) - yy;', r'\2 - yy * (\1);')],
    'e_atan2': [('ret : DBL_MIN', 'ret : N(DBL_MIN)')],
    'e_asin': [(r't=c\*\(1\.5-0\.5\*t\*c\);', 'Product tc = c*(1.5-0.5*t*c);'), (r'/\(t\+y\)', '/(tc+y)'), (r't = asncs\.x\[n\+1\]\*xx;', ''), (r't\+=p;', 't = asncs.x[n+1]*xx+p;'), (r't = (\(+f6)', r'Product q = \1'),
               (r'res = x\+t;', 'res = x+q;'), (r'\+hp1\.x\)-t;', '+hp1.x)-q;'), (r'-\(y\+cc\)\*p;', '-N((y+cc)*p);'), (r'\+p\*\(y\+cc\);', '+N((y+cc)*p);'), (r'\?0:2\.0\*hp0\.x', '?N(0):N(2.0*hp0.x)')],
    's_expm1': [(r'\? x : -1\.0', '? x : N(-1.0)')],
    's_log1p': [(r'\bR1 = ', 'Product P1 = '), ('R = R1 ', 'R = P1 '), (r's \* \(hfsq \+ R\)', 'N(s * (hfsq + R))')]}


def fetched(places, name, check):
    """A file from the first of these places that answers, if it is the one we know."""
    for place in places:
        try:
            with urllib.request.urlopen(place + name, timeout=60) as f:
                data = f.read()
            break
        except OSError as e:
            failed = e
    else:
        raise failed
    if hashlib.sha256(data).hexdigest() != check:
        raise RuntimeError(f'{name} is not the one we know')
    return data


def source(folder):
    """The two folders of glibc's source that hold these functions, fetched once."""
    top = f'{folder}/glibc-{VERSION}'
    if not os.path.isdir(top):
        data = fetched(FROM, f'glibc-{VERSION}.tar.xz', SUM)
        new = f'{top}.{os.getpid()}'
        with tarfile.open(fileobj=io.BytesIO(data)) as tar:
            for m in tar:
                folder, _, name = m.name.partition('/')[2].rpartition('/')
                if m.isfile() and folder in (D, F):
                    os.makedirs(f'{new}/{folder}', exist_ok=True)
                    with open(f'{new}/{folder}/{name}', 'wb') as f:
                        f.write(tar.extractfile(m).read())
        os.rename(new, top)
    return top


def fused(name, text):
    for a, b in NAMED[name]:
        text, n = re.subn(a, b, text, flags=re.S)
        if not n:
            raise RuntimeError(f'{name}.c of glibc has no {a}')
    return text


def objects(ftlc, folder, work):
    """Compiles them. Returns the object files."""
    top = source(folder)
    os.makedirs(f'{work}/empty', exist_ok=True)
    for d in (D, F):  # headers of glibc's inside: glibc.h says what is needed of them
        for n in os.listdir(f'{top}/{d}'):
            with open(f'{top}/{d}/{n}', errors='replace') as f:
                for h in re.findall(r'^\s*#\s*include\s*[<"]([\w.-]+\.h)[>"]', f.read(), re.M):
                    if h not in ('math.h', 'errno.h', 'float.h', 'stdint.h', 'inttypes.h', 'limits.h', 'fenv.h', 'stdbool.h', 'stdlib.h') and not any(os.path.exists(f'{top}/{e}/{h}') for e in (D, F)):
                        open(f'{work}/empty/{h}', 'w').close()
    jobs = {'names': ['-O2', f'{HERE}/names.c']}
    for name, functions in FUSED.items():
        with open(f'{top}/{D}/{name}.c') as f:
            text = fused(name, f.read())
        with open(f'{work}/{name}.c', 'w') as f:  # s_sincos.c brings in s_sin.c
            f.write(text)
        out = ''.join('void ftl_sincos(double x, double* s, double* c) { ftl_fused::N a, b; ftl_fused::m_sincos(x, &a, &b); *s = a; *c = b; }\n' if n == 'sincos' else
                      'double ftl_atan2(double y, double x) { return ftl_fused::m_atan2(y, x); }\n' if n == 'atan2' else f'double ftl_{n}(double x) {{ return ftl_fused::m_{n}(x); }}\n' for n in functions.values())
        with open(f'{work}/{name}.cpp', 'w') as f:
            f.write('#include "fused.hpp"\nnamespace ftl_fused {\n#define __branred branred\n#define double N\n' + ''.join(f'#define {a} m_{b}\n' for a, b in functions.items()) +
                    f'#include "{name}.c"\n#undef double\n}}\nextern "C" {{\n{out}}}\n')
        jobs[name] = ['-O2', '-std=gnu++17', '-march=x86-64-v3', '-ffp-contract=off', f'-I{HERE}', f'-I{work}/empty', f'-I{top}/{D}', f'{work}/{name}.cpp']
    for d, files in PLAIN.items():
        for name, functions in files.items():
            jobs[name] = ['-O2', '-std=gnu17', '-ffp-contract=off', '-include', f'{HERE}/glibc.h', f'-I{work}/empty', f'-I{top}/{d}', f'-I{top}/{D}', *(f'-D{a}={b}' for a, b in {**INNER, **functions}.items()), f'{top}/{d}/{name}.c']

    def one(name):
        r = subprocess.run([ftlc, '-w', '-j', '1', *jobs[name][:-1], '-c', jobs[name][-1], '-o', f'{work}/{name}.o'], cwd=work, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError(f'maths, {name}: {r.stderr[-1500:]}')
        return f'{work}/{name}.o'
    with cf.ThreadPoolExecutor(4) as pool:
        return list(pool.map(one, jobs))
