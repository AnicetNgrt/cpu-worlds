"""Writes the calls of the towns and the cables so that FTLC works their arguments out from left to right, as clang does, and names that FTLC takes for others. See order.cpp."""
import hashlib, json, os, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))


def tool(folder):
    """The program that finds the calls, built once for each version of its source."""
    with open(f'{HERE}/order.cpp', 'rb') as f:
        path = f'{folder}/order-{hashlib.sha256(f.read()).hexdigest()[:16]}'
    if not os.path.exists(path):
        flags = [w for w in subprocess.run(['llvm-config-18', '--cxxflags'], check=True, capture_output=True, text=True).stdout.split() if w[:2] in ('-I', '-D')]
        libraries = subprocess.run(['llvm-config-18', '--libdir'], check=True, capture_output=True, text=True).stdout.strip()
        subprocess.run(['clang++-18', '-std=c++20', '-O1', '-fno-rtti', '-w', *flags, f'{HERE}/order.cpp', '-o', path + '.new', f'-L{libraries}', '-l:libclang-cpp.so.18.1', '-lLLVM-18'], check=True)
        os.rename(path + '.new', path)
    return path


def find(program, what, folder, unit, root, flags):
    """{file: the calls, or only the names, in it} for all files of the folder that the unit reads. See order.cpp."""
    resources = subprocess.run(['clang++-18', '-print-resource-dir'], check=True, capture_output=True, text=True).stdout.strip()
    openmp = subprocess.run(['g++', '-print-file-name=include'], check=True, capture_output=True, text=True).stdout.strip()  # omp.h is there, and has one attribute that clang does not know
    r = subprocess.run([program, what, folder, unit, '--', *(f for f in flags if f != '-c'), '-w', '-resource-dir', resources, '-idirafter', openmp, '-D__malloc__(free)=__nothrow__'], cwd=root, capture_output=True, text=True)
    if r.returncode:
        raise RuntimeError(f'{unit}: {r.stderr[-2500:]}')
    if r.stderr:
        sys.stderr.write(r.stderr.replace(folder + '/', f'{os.path.basename(folder)}: '))
    calls = {}
    for line in r.stdout.splitlines():
        call = json.loads(line)
        calls.setdefault(call['file'], []).append(call)
    return calls


def fix(data, calls):
    """The text of a file, as bytes, with these calls and names written anew. One may lie in an argument of another."""
    calls = sorted(calls, key=lambda c: (c['begin'], -c['end'], 'wrap' not in c))

    def part(begin, end, inside):
        """The text from begin to end, with the calls that lie in it."""
        out, at = [], begin
        for c in inside:
            if at <= c['begin'] and c['end'] <= end:
                out += data[at:c['begin']], call(c, inside)
                at = c['end']
        return b''.join(out) + data[at:end]

    def call(c, inside):
        if 'text' in c:
            return c['text'].encode()
        inside = [d for d in inside if c['begin'] <= d['begin'] and d['end'] <= c['end'] and d is not c]
        if 'wrap' in c:
            return c['wrap'].encode() + b'(' + part(c['begin'], c['end'], inside) + b')'
        made, text, at = [], [], c['begin']
        for i, (begin, end, acts, value, type) in enumerate(c['args']):
            if acts:
                name = f"ftl_{c['begin']}_{i}".encode()
                made.append((type.encode() + b' ' if type else b'auto&& ') + name + b'=' + part(begin, end, inside) + b';')
                text += part(at, begin, inside), b'static_cast<decltype(' + name + b')&&>(' + name + b')'
                at = end
        text.append(part(at, c['end'], inside))
        return b'[&]()->' + (b'auto{' if c['copy'] else b'decltype(auto){') + b''.join(made) + b'return ' + b''.join(text) + b';}()'

    return part(0, len(data), calls)
