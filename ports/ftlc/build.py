#!/usr/bin/env python3
"""build.py OUT   the benchmark's player from the game's own source, compiled and linked by FTLC.
ONLY=scene,gorge build.py OUT   compiles only these again, to try a change. FTLC_LINK holds more options for the link.

FTLC links only what FTLC compiled, and puts all units together before it makes machine code. So what game/build.py does with
objects is done here with names: each town gets its own namespaces, and a table of its functions under the number of its slot.
"""
import concurrent.futures as cf, contextlib, fcntl, hashlib, json, math, os, re, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.dirname(os.path.dirname(HERE))
sys.path[:0] = [f'{TOP}/game', HERE]
import adapt, build as game, maths, order, small, twins, workshare

FTLC = os.environ.get('FTLC', '/opt/cpuw/ftlc/ftlc')
WORK = f'{game.OUT}/ftlc'
DROP = {'-fopenmp', '-pthread', '-fno-crash-diagnostics', '-fno-caret-diagnostics'}
# What more than one town defines, each in its own way.
OWN = ('civ', 'civcity', 'peri', 'craft', 'ephemeris', 'building', 'fair', 'lit_opening', 'fleet', 'moonsoil', 'moonfield', 'peri_fine', 'building_', 'civtree', 'carved',
       'Camera', 'FarLand', 'LandShade')
FASTER = {'nanite.cpp': 'city/kit/civ/structure/steps.hpp'}
# The controls and the traffic read this one from the settings, the scene has it fixed. All units are one program here, and of equal names FTLC takes the first.
SCREEN = '-Dscreen=screen_{}'
UNITS = {}  # what was compiled, for twins.py
# What game/build.py joins, so that nothing new of it is left out here in silence, as the store for large blocks once was.
STORE = {'new', 'newv', 'newa', 'newav', 'mmap', 'mmap64', 'munmap', 'fread', 'stream', 'getenv', 'exit'}
STEPS = {'scene', 'entry', 'draw', 'deal', 'land', 'traffic', 'cable', 'core', 'places-place-seen', 'places-place-store', 'places-places-table', 'places-places'}
PLACE = {'slot', 'name', 'folder', 'unit', 'units', 'includes', 'exports', 'flags', 'paired', 'build_root', 'generator'}
WRAP = f"""
#include "{HERE}/erase.hpp"
#define FTL_OUT(NAME,F,...) extern "C" void* const NAME=(void*)&ftl_erase::As<F,__VA_ARGS__>::go;
"""


def calls(text):
    """places.cpp calls the towns through pointers that it casts. See erase.hpp. A cast that stays as it is would call nothing, and say nothing."""
    kind, args = r'([\w:]+(?:<[^<>]*>)?)', r'(\((?:[^()]|\([^()]*\))*\))'
    text = re.sub(rf'typedef {kind}\(\*(\w+)\){args};', r'typedef ftl_erase::Call<\1(*)\3> \2;', text)
    text, names = re.sub(rf'using (\w+)={kind}\(\*\){args};', r'using \1=ftl_erase::Call<\2(*)\3>;', text), re.findall(rf'using (\w+)={kind}\(\*\){args};', text)
    for name, *_ in names:
        text = text.replace(f'reinterpret_cast<{name}>(', f'static_cast<{name}>(')
    text = re.sub(rf'\({kind}\(\*\){args}\)', r'(ftl_erase::Call<\1(*)\2>)', text)
    left = re.search(r'.{0,60}(?:\(\*+\)\(|reinterpret_cast<\w+>).*', re.sub(rf'Call<{kind}\(\*\){args}>', '', text))
    if left:
        raise SystemExit(f'places.cpp casts a function in a way that calls() does not know: {left[0][:200]}')
    return f'#include "{HERE}/erase.hpp"\n' + text


def player(name, text):
    """The player: the worker's network side stays out, only drawing uses several threads."""
    if name == 'draw.cpp':
        text = text.replace('omp_set_num_threads(threads); omp_set_dynamic(0);', 'ftlc_work::configure(threads);').replace('omp_get_thread_num()', 'ftlc_work::active->rank')
        text = re.sub(r'(#pragma omp parallel num_threads\(threads\)\n)(.*?\n    \})\n    return !bad', r'\1{\n\2\n}\n    return !bad', text, flags=re.S)
    elif 'omp_' in text or name == 'worker-landings-full.hpp':
        text = re.sub(r'^\s*#pragma omp.*\n', '', text, flags=re.M)
        text = re.sub(r'\bomp_get_(num_threads|num_procs|max_threads|thread_num)\(\)', '1', re.sub(r'\bomp_set_\w+\([^;]*\);', '', text)).replace('#include <omp.h>', '')
    elif name == 'memory-keeper.hpp':
        text = text.replace('process_vm_readv(', 'syscall(310,')
    text = text.replace('tcp_info way{};', 'struct {unsigned tcpi_rtt, tcpi_rttvar, tcpi_min_rtt, tcpi_total_retrans;} way{};').replace('TCP_INFO', '11')
    if name == 'player.cpp':
        text = adapt.replace_once(text, 'int main(int argc, char** argv) {', 'int main(int argc, char** argv) { ftl_place::town = ftl_place::none;')
        text = '#include "../ftlc_work.hpp"\n' + text + f'\n#include "{HERE}/absent.hpp"\nvoid ftl_table_ready();\nstatic const int ftl_started = (ftl_table_ready(), 0);\n'
    if name == 'flight-memory.hpp':  # only one form of each: the others lead to these or to a pair of their own
        text = re.sub(r'(?m)^void\*? operator (new|delete)(\[\])?\([^)]*,[^)]*\)\s*noexcept\{.*\n|^void\* operator new(\[\])?\([^)]*,[^)]*\)\{.*\n', '', text)
        text = adapt.replace_once(text, 'bool fail=false){\n', 'bool fail=false){\n    if(ftl_place::asked(n,align))if(void* p=ftl_place::block(n,align))return p;\n')
    return adapt.adapt(name, text)


def inner():
    """The inline namespace of the towns' header, whose name counts its versions."""
    with open(f'{game.GAME}/scene/render/civ-city.hpp') as f:
        return re.search(r'(?m)^inline namespace (\w+)', f.read()).group(1)


def put(folder, files, change=lambda name, text: text):
    shutil.rmtree(folder, ignore_errors=True)
    for name, source in files.items():
        os.makedirs(os.path.dirname(f'{folder}/{name}'), exist_ok=True)
        with open(f'{game.GAME}/{source}', 'rb') as f:
            data = f.read()
        if name.endswith(('.h', '.hpp', '.cpp', '.inc')):
            text = change(os.path.basename(name), data.decode(errors='surrogateescape'))
            if os.path.basename(name) == 'civ-places.hpp':  # one of its functions has another form in the inline namespace, and FTLC calls it only if both stand there
                text = re.sub(r'(?m)^(bool middle\(const View& v,.*?;)', rf'inline namespace {inner()} {{\1}}', text)
            data = text.encode(errors='surrogateescape')
        with open(f'{folder}/{name}', 'wb') as f:
            f.write(data)


def compile(name, folder, flags, unit):
    UNITS[name] = folder, unit, flags
    out = f'{WORK}/{name}.o'
    r = subprocess.run([FTLC, '-j', '1', '-fstrict-std', '-include', f'{HERE}/wide.hpp', '-include', f'{HERE}/choose.hpp', '-include', f'{HERE}/ready.hpp', '-include', f'{HERE}/same.hpp', f'-I{WORK}/primes', '-include', f'{HERE}/table.hpp', '-include', f'{HERE}/place.hpp', *(f for f in flags if f not in DROP and not f.startswith('-fno-builtin')), '-c', unit, '-o', out],
                       cwd=folder, capture_output=True, text=True, errors='replace')  # it cuts long lines of the source inside a letter
    if r.returncode:
        raise RuntimeError(f'{name}: {r.stderr[-2500:]}')
    return out


def primes():
    """How many buckets a hash table of GNU's library may have: its own list, for table.hpp."""
    d = f'{WORK}/primes'
    os.makedirs(d, exist_ok=True)
    with open(f'{d}/ftl_primes.cpp', 'w') as f:
        f.write('#include <cstdio>\nnamespace std::__detail { extern const unsigned long __prime_list[]; }\n'
                'int main() { for (int i = 0; std::__detail::__prime_list[i] < 1ul << 40; ++i) std::printf("%luu,\\n", std::__detail::__prime_list[i]); }\n')
    game.run(['g++', '-O1', 'ftl_primes.cpp', '-o', 'ftl_primes'], d)
    with open(f'{d}/ftl_primes.inc', 'w') as f:
        f.write(game.run(['./ftl_primes'], d))


def heap():
    """malloc and free, see heap.cpp."""
    d = f'{WORK}/heap'
    os.makedirs(d, exist_ok=True)
    if not os.path.exists(f'{d}/malloc.c'):
        data = maths.fetched(['https://gee.cs.oswego.edu/pub/misc/'], 'malloc.c', 'be7be56b40b4b31417e74e77687f9b96127ea6cae534cf236aee40a4c739508d')
        with open(f'{d}/malloc.new', 'wb') as f:
            f.write(data)
        os.rename(f'{d}/malloc.new', f'{d}/malloc.c')
    game.run([FTLC, '-w', '-j', '1', '-O3', '-std=c++20', f'-I{d}', '-c', f'{HERE}/heap.cpp', '-o', f'{d}/heap.o'], d)
    return [f'{d}/heap.o']


def contents(*places):
    """One name for all that is in these files and folders."""
    h = hashlib.sha256()
    for top in places:
        for d, inside, files in os.walk(top) if os.path.isdir(top) else [(os.path.dirname(top), [], [os.path.basename(top)])]:
            inside[:] = sorted(i for i in inside if i != '__pycache__')
            for n in sorted(files):
                with open(f'{d}/{n}', 'rb') as f:
                    h.update(f'{os.path.relpath(d, top)}/{n} '.encode() + hashlib.sha256(f.read()).digest())
    return h.hexdigest()


def rewrite(what, top, files, root, unit, flags, change):
    """The files of a unit as FTLC takes them. What order.cpp finds in them comes first: it reads the game's own text."""
    asked = order.tool(WORK), what, os.path.realpath(top), unit, root, flags
    built, kept = f'{contents(top)} {asked}', f'{top}.found'  # it takes longer than FTLC's own part: 20 to 50 s for a town
    old = json.load(open(kept)) if os.path.exists(kept) else {}
    found = old['found'] if old.get('built') == built else order.find(*asked)
    with open(kept + '.new', 'w') as f:
        json.dump({'built': built, 'found': found}, f)
    os.rename(kept + '.new', kept)  # a build that is stopped here leaves no half of it
    for n in files:
        if n.endswith(('.h', '.hpp', '.cpp', '.inc')):
            with open(f'{top}/{n}', 'rb') as f:
                data = order.fix(f.read(), found.get(os.path.realpath(f'{top}/{n}'), []))
            with open(f'{top}/{n}', 'wb') as f:
                f.write(change(os.path.basename(n), data.decode(errors='surrogateescape')).encode(errors='surrogateescape'))


def as_clang(top, files, root, unit, flags):
    """What the C++ build gives to clang and not to g++: the calls in clang's order and its root for pow."""
    rewrite('calls', top, files, root, unit, flags, lambda n, text: re.sub(r'\bstd::pow ?\(', 'FTL_POW(', adapt.city(n, text)))


def cable(files, command, own):
    top, flags = f'{WORK}/cable', flags_of(command)
    unit = f"{top}/{command[command.index('-c') + 1]}"
    put(top, files)
    as_clang(top, files, top, unit, flags)
    return [compile('cable', top, [*flags, *(f'-D{n}={n}_cable' for n in own)], unit)]


def outside(p, file):
    """What a town shows, under its number, and its own view of the settings."""
    slot = p['slot']
    return (f'#include <cstdlib>\nextern "C" char* civ{slot}_getenv(const char*);extern "C" [[noreturn]] void civ{slot}_exit(int);\n'
            f'namespace std{{using ::civ{slot}_getenv;using ::civ{slot}_exit;}}\n#define getenv civ{slot}_getenv\n#define exit civ{slot}_exit\n#include "{file}"\n{WRAP}'
            'static unsigned ftl_blocked(const civcity::View& v,const civcity::Probe& p,int n){return civcity::blocked(v,p,n);}  // it has two of them\n' +
            ''.join(f"FTL_OUT(civ{slot}_{e},&{'ftl_blocked' if e == 'blocked' else 'civcity::' + e},{slot},{str(e in ('prepare', 'distant')).lower()})\n" for e in p['exports']))


def faster(main, unit):
    """A header with the functions that a faster unit has for it. The linker of the C++ build takes those that the unit defines outside
    their class, and of all that stand inside of one the main unit's: the faster unit has some of these too, and older."""
    a, b = (twins.functions(t, {}, [])[0] for t in (main, unit))
    text = unit
    for full in a:
        name = full.split('(')[0].split('::')[-1]
        if full in b and a[full] != b[full] and not re.search(rf'\w::{name}\(', unit):
            whole = [re.search(rf'(?m)^ *[\w:&*<> ]+ {name}\(', t) for t in (main, unit)]
            mine, old = (t[m.start():small.close(t, t.index('{', m.end())) + 1] for t, m in zip((main, unit), whole))
            for other in a:  # and what only the main unit has for it
                other = other.split('(')[0].split('::')[-1]
                if f'{other}(' in mine and not re.search(rf'\b{other}\(', unit):
                    m = re.search(rf'(?m)^ *[\w:&*<> ]+ {other}\(', main)
                    mine = main[m.start():small.close(main, main.index('{', m.end())) + 1] + '\n' + mine
            text = text.replace(old, mine)
    rest = 'struct Build:Kit'  # the faster unit ends before it
    return '#pragma once\n' + text + (f'namespace civ {{\n{rest}' + main.split(rest, 1)[1] if rest in main else '')


def town(p, flags):
    """One town, or the lights."""
    name, slot = p['name'], p['slot']
    top = f'{WORK}/{name}'
    files = game.load(f"places/{p['folder']}/files.json")
    if 'paired' in p:  # two versions; the towns' settings all choose the newer one, PERI_CIV_MARKET=1
        files = {k: v for k, v in files.items() if not k.startswith('roles/') or k.startswith(f'roles/{slot}/market/')}
    if 'units' in p:
        made = {os.path.basename(header): faster(*(open(f'{game.GAME}/{files[f]}').read() for f in (header, unit))) for unit, header in FASTER.items()}
        main, *more = p['units']
        more = [os.path.relpath(u['unit'], os.path.dirname(main['unit'])) for u in more if u['unit'] not in FASTER]  # these define what the main unit only declares
    def arrange(n, text):
        if 'units' not in p:
            return text
        return made.get(n, text) + (''.join(f'\n#include "{u}"' for u in more) if n == os.path.basename(main['unit']) else '')
    put(top, files, arrange)
    if not os.path.exists(f'{top}/core.h'):
        shutil.copy(f'{game.GAME}/scene/core.h', top)
    if 'generator' in p:  # a table that the town's own source makes
        g = p['generator']
        game.run(['clang++-18', *flags, *(f'-I{i}' for i in p['includes']), 'generate.cpp', '-pthread', '-o', 'generate'], top)
        game.run(['./generate'], top)
        table = open(f"{top}/{g['out']}", 'rb').read()
        open(f"{top}/{g['include']}", 'w').write(''.join('"' + ''.join(f'\\x{b:02x}' for b in table[i:i + 64]) + '"\n' for i in range(0, len(table), 64)))
    if 'units' in p:
        flags, unit, root, includes = main['flags'], f"{top}/{main['unit']}", top, []
    elif 'paired' in p:
        root, includes = f'{top}/roles/{slot}/market/source/tree/render', p['paired']['halves']['market']
        unit = f'{root}/civ-city.cpp'
    else:
        root, includes = os.path.normpath(f"{top}/{p.get('build_root', '.')}"), p.get('includes', [])
        unit = f"{top}/{p['unit']}"
    flags = [*flags, *(f'-I{top}/{i}' for i in includes)]
    as_clang(top, files, root, unit, flags)
    with open(f'{unit}.town.cpp', 'w') as f:
        f.write(outside(p, os.path.basename(unit)))
    return [compile(name, root, [*flags, '-DFTL_PLACE', *(f'-D{n}={n}_{slot}' for n in OWN)], f'{unit}.town.cpp')]


def part(name, files, change, flags, unit, own=()):
    top = f'{WORK}/{name}'
    put(top, files)
    def parallel(n, text):
        text = change(n, text)
        return workshare.lower(text, []) if '-fopenmp' in flags and '#pragma omp' in text else text
    rewrite('names', top, files, top, f'{top}/{unit}', [f for f in flags if f not in DROP], parallel)
    shutil.copy(f'{HERE}/ftlc_work.hpp', top)
    return [compile(name, top, [*flags, *(f'-D{n}={n}_{name}' for n in own)], unit)]


def libraries():
    """The headers of the libraries that the worker's network side names. The rest of the system's headers are FTLC's own."""
    d = f'{WORK}/libraries'
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(f'{d}/openssl')
    for top in ('/usr/include', '/usr/include/x86_64-linux-gnu'):
        for f in os.listdir(top):
            if re.match(r'(jpeglib|jconfig|jmorecfg|jerror|x264\w*)\.h|libyuv(\.h)?$', f):
                os.symlink(f'{top}/{f}', f'{d}/{f}')
        for f in os.listdir(f'{top}/openssl') if os.path.isdir(f'{top}/openssl') else ():
            os.symlink(f'{top}/openssl/{f}', f'{d}/openssl/{f}')
    return d


def flags_of(command):
    """The options of one of game/build.py's commands, without its files."""
    to, skip = [], False
    for a, b in zip(command[1:], [*command[2:], '']):
        if skip:
            skip = False
        elif a in ('-c', '-o'):
            skip = True
        else:
            to.append(a)
    return to


def controls():
    """The part that chooses among the towns, and the store for large blocks, see place.hpp. A town's functions come as variables here, see outside()."""
    t, jobs = game.load('places/places.json'), []
    files = game.load('places/controls/files.json')
    with open(f"{game.GAME}/{files['places.cpp']}") as f:
        shape = re.search(r'^struct CivCopy \{.*\};$', f.read(), re.M).group()
    def change(name, text):
        if name == 'places-table.cpp':
            text = re.sub(r'(?m)^struct CivCopy \{.*\};$', shape, text)
            text = re.sub(r'(\{"[^"]*",\d+,)\{([^{}]*)\}\}', r'\1\2}', text)
            text = re.sub(r'extern "C" void (civ\d+_)(\w+?)(_seen)?\(\);', r'extern "C" void* const \1\2;', text)
            text = re.sub(r'\(void\*\)&?(civ\d+_\w+?)(_seen)?\b', r'(void*)&\1', text)
            text = re.sub(r'\bconst CivCopy civCopies', 'CivCopy civCopies', text)
            text += '''
// The table is ready before the towns are, see order in main(): until all have started it holds where their functions will be named.
void ftl_table_ready(){for(int i=0;i<civCopyCount;++i)for(void** f=&civCopies[i].prepare;f<=&civCopies[i].hasLampsAt;++f)if(*f)*f=*(void**)*f;}
'''
        elif name == 'places.cpp':
            text = calls(re.sub(r'(?<!\w)::read\(', 'ftl_read(', text).replace('extern const CivCopy civCopies[]', 'extern CivCopy civCopies[]'))
            if '\nbool middle(const View& v,' in text:  # versions before a3e6be3b have none, and the round flies them too
                text = adapt.replace_once(text, '\nbool middle(const View& v,', f'\nbool {inner()}::middle(const View& v,')
        elif name == 'place-store.cpp':  # what its own threads need is not for the store, and the player has its own delete
            text = re.sub(r'(?ms)^#ifndef PLACE_WORKER\n.*?^#endif', '', text)
            text = adapt.replace_once(text, 'if(al>__STDCPP_DEFAULT_NEW_ALIGNMENT__)return ::operator new(n,std::align_val_t(al));return ::operator new(n);}', 'return nullptr;}')  # the player's own new goes on, see flight-memory.hpp
            text = re.sub(r'(?m)^(void\* \w+\(void\*\)\{)', r'\1ftl_place::town=ftl_place::none;', text)
            text += '\nextern "C" size_t placeSize(const void* p)noexcept{const size_t d=uintptr_t(p)-uintptr_t(whole);return ours(p)?size_t(ranges[d/WIDE].pages[d%WIDE/PAGE])*PAGE:0;}\n'
        return adapt.city(name, re.sub(r'\bEVP_', 'ftl_EVP_', text.replace('#include <openssl/evp.h>', f'#include "{HERE}/evp.hpp"')))
    put(f'{WORK}/controls', files, change)
    return [compile('controls-' + c['source'][:-4], f'{WORK}/controls', [*c['flags'], SCREEN.format('controls'), *(['-DFTL_STORE', '-DSEEK_DATA=3', '-DSEEK_HOLE=4'] if c['source'] == 'place-store.cpp' else [])], c['source']) for c in t['controls'] if c['source'] != 'place-seen.cpp']


@contextlib.contextmanager
def room(gigabytes):
    """So much memory for the link. What is missing is added as swap and goes away afterwards; without it the system kills the link, and says so nowhere that a log shows.
    Gives what comes before the link's command. A session of ssh may be allowed no swap, whatever the machine has, so the link then counts as the system's."""
    with open('/proc/meminfo') as f:
        memory, spare = (int(line.split()[1]) / 2**20 for line in f if line.startswith(('MemAvailable:', 'SwapFree:')))
    free, swap = memory + spare, f'{WORK}/swap'
    more, outside = math.ceil(gigabytes - free), ['sudo', '-n', 'systemd-run', '--scope', '-q', '--slice=system.slice', f'--uid={os.getuid()}', f'--gid={os.getgid()}']
    if more <= 0:
        yield outside if memory < gigabytes else []
        return
    try:
        for c in (['rm', '-f', swap], ['fallocate', '-l', f'{more}G', swap], ['chmod', '600', swap], ['mkswap', swap], ['swapon', swap]):
            if (r := subprocess.run(['sudo', '-n', *c], capture_output=True, text=True)).returncode:
                sys.exit(f'FTLC needs {gigabytes} GB of memory and swap for the link, {free:.0f} GB are free, and {more} GB more swap could not be made: {" ".join(c)}: {r.stderr.strip()}')
        yield outside
    finally:
        for c in ['swapoff', swap], ['rm', '-f', swap]:
            subprocess.run(['sudo', '-n', *c], capture_output=True)


def main(out):
    os.makedirs(game.OUT, exist_ok=True)
    alone = open(f'{WORK}.lock', 'w')
    fcntl.flock(alone, fcntl.LOCK_EX)  # whoever began a build may be gone while it goes on, and two at once write over each other's files
    os.makedirs(WORK, exist_ok=True)
    steps, t = game.steps(), game.load('places/places.json')
    draw = steps['draw'][1]
    unknown = {*game.STORE.values()} - STORE | {s for s in steps if not s.startswith('sim-')} - STEPS - {p['name'] for p in t['places']} | {k for p in t['places'] for k in p} - PLACE
    with open(f'{game.GAME}/scene/scene.names') as f:
        unknown |= {w.split('_', 1)[1] for w in f.read().split()[1::2]} - STORE
    if unknown:
        sys.exit(f"game/build.py joins something that ports/ftlc does not know: {', '.join(sorted(unknown))}. See STORE, STEPS and PLACE in build.py.")
    order.tool(WORK)
    primes()
    headers, link = libraries(), [FTLC, '-O3', '-ferror-limit=400', *os.environ.get('FTLC_LINK', '').split()]
    only = os.environ.get('ONLY')
    # FTLC makes the machine code of all units together, so any change needs the whole link. Without a change the player of the last build is the same.
    built, last = contents(game.GAME, HERE, f'{TOP}/benchmark/player.cpp', FTLC, headers) + ' '.join(link), f'{WORK}/last'
    os.makedirs(out, exist_ok=True)
    if not only and os.path.exists(f'{last}/player') and open(f'{last}/built').read() == built:
        shutil.copy(f'{last}/player', out)
        shutil.copy(f'{TOP}/game/settings/worker.json', out)
        return
    shutil.rmtree(last, ignore_errors=True)
    jobs = {p['name']: (town, p, p.get('flags', t['flags'])) for p in t['places']}
    jobs['controls'] = (controls,)
    jobs['scene'] = part, 'scene', steps['scene'][0], adapt.adapt, [*flags_of(steps['scene'][1]), '-DPERI_SKY_ASM_OFF', '-DFTL_PLACE', '-DFTL_AWAY=none'], 'render/scene.cpp'
    jobs['traffic'] = part, 'traffic', steps['traffic'][0], adapt.city, [*flags_of(steps['traffic'][1]), SCREEN.format('traffic')], 'render/traffic-draw.cpp', ('civ', 'craft')
    jobs['cable'] = cable, *steps['cable'][:2], ('civ', 'craft', 'peri_fine', 'civtree', 'wheelstore')
    jobs['player'] = part, 'player', game.player()[0], player, [*flags_of(draw), '-I.', f'-I{headers}', '-DFTL_AWAY=scene'], 'server/player.cpp'
    jobs['core'] = part, 'core', {'core.cpp': '../ports/ftlc/core.cpp'}, adapt.city, ['-O2'], 'core.cpp'
    jobs['maths'] = maths.objects, FTLC, game.OUT, f'{WORK}/maths'
    jobs['heap'] = (heap,)
    objects, failed = {}, []
    with cf.ThreadPoolExecutor(min(os.cpu_count(), 14)) as pool:
        running = {pool.submit(*j): n for n, j in jobs.items() if not only or n in (*only.split(','), 'maths', 'heap')}
        for job in cf.as_completed(running):
            try:
                objects[running[job]] = job.result()
            except Exception as e:
                failed.append(f'FAILED {running[job]} {e}')
    if failed:
        sys.exit('\n'.join(failed))  # last, whoever reads the log sees only its end
    def twice():
        return twins.differ({n: UNITS[n] for n in sorted(UNITS, key=lambda n: (n != 'scene', n))}, f'{TOP}/game/settings/worker.json')
    again = {}
    for unit, name, line in twice():  # the later one gets a name of its own, in all of its unit
        print(line, file=sys.stderr)
        again.setdefault(unit, set()).add(name)
    for unit, names in again.items():
        folder, source, flags = UNITS[unit]
        compile(unit, folder, [*flags, *(f'-D{n}={n}_{unit.replace("-", "_")}' for n in sorted(names) if re.fullmatch(r'\w+', n) and not n.startswith('operator'))], source)
    if again and (left := twice()):
        sys.exit('\n'.join([*(line for *_, line in left), 'FTLC would take the first for both, and a name of its own for one of them did not help.']))
    # The maths first: its tables are made while the program starts, and others work out their fixed values with them then.
    # The controls next: a town asks for its settings while the program starts, and that needs the table of all towns.
    # The scene before the traffic, as in the C++ link: they share headers, and the scene's are the ones that count.
    first = ['heap', 'maths', 'controls', *(p['name'] for p in t['places']), 'scene', 'cable', 'traffic', 'core', 'player']
    for n in jobs if only else ():  # the other parts as the last build left them
        objects.setdefault(n, [f"{WORK}/controls-{c['source'][:-4]}.o" for c in t['controls'] if c['source'] != 'place-seen.cpp'] if n == 'controls' else [f'{WORK}/{n}.o'])
    with room(34) as outside:  # it takes 31
        r = subprocess.run([*outside, *link, *(o for n in first for o in objects.get(n, [])), '-o', f'{out}/player'], capture_output=True, text=True)
    if r.returncode:
        sys.exit(r.stderr[-60000:] + ('The system killed the link. Something beside it took the memory.' if r.returncode in (-9, 137) else ''))
    shutil.copy(f'{TOP}/game/settings/worker.json', out)
    if not only:
        os.makedirs(last)
        shutil.copy(f'{out}/player', last)
        with open(f'{last}/built', 'w') as f:
            f.write(built)


if __name__ == '__main__':
    main(os.path.abspath(sys.argv[1]))
