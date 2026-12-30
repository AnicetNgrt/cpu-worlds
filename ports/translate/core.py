"""The part of the game written in Rattle, as LLVM code. It is written in Rattle's Rust dialect with Rust's own lane types, so
a Rust compiler from the time of LLVM 18 reads it after four words are changed. Checked against the same pictures as the rest."""
import os, re

RUST = 'nightly-2024-07-28'
COMMIT = 'fbccf50533b1f287edccb1fc0dd847cd78a1a27e'


def build(source, out, run):
    if f'commit-hash: {COMMIT}' not in run(['rustc', f'+{RUST}', '-vV'], source):
        raise RuntimeError(f'rustc {RUST} is another one: rustup toolchain install {RUST} --profile minimal')
    os.makedirs(f'{source}/rust')
    for n in os.listdir(f'{source}/src'):
        text = open(f'{source}/src/{n}').read().replace('core::simd', 'std::simd')
        if n == 'main.rt':
            text = text.replace('#![dialect(Rust)]', '#![feature(portable_simd, unsafe_attributes)]')
            text = re.sub(r'(?m)^(#!\[targets.*|std::default_allocator!\(\);)$', '', text)
        open(f'{source}/rust/{n[:-3]}.rs', 'w').write(text)
    run(['rustc', f'+{RUST}', '--edition', '2021', '--crate-type', 'staticlib', '--crate-name', 'worker', '--emit', 'llvm-bc', '-A', 'warnings', '-C', 'opt-level=3', '-C', 'target-cpu=x86-64-v4',
         '-C', 'panic=abort', '-C', 'codegen-units=1', '-C', 'no-vectorize-loops', '-C', 'no-vectorize-slp', '-C', 'relocation-model=pic', 'rust/main.rs', '-o', f'{out}/input.bc'], source)


def library(source, run):
    """What Rust's own library brings, for the bridge: files, memory, locks and threads."""
    folder = run(['rustc', f'+{RUST}', '--print', 'target-libdir'], source).strip()
    return sorted(f'{folder}/{n}' for n in os.listdir(folder) if n.endswith('.rlib') and not n.startswith(('libtest', 'libgetopts', 'libproc_macro')))
