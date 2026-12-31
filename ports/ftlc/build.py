#!/usr/bin/env python3
"""build.py OUT   the benchmark's player from the game's own source, compiled and linked by FTLC.
ONLY=scene,gorge build.py OUT   compiles only these again, to try a change. FTLC_LINK holds more options for the link.

FTLC links only what FTLC compiled, and puts all units together before it makes machine code. So what game/build.py does with
objects is done here with names: each town gets its own namespaces, and a table of its functions under the number of its slot.
"""
import concurrent.futures as cf, fcntl, json, os, re, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.dirname(os.path.dirname(HERE))
sys.path[:0] = [f'{TOP}/game', HERE]
import adapt, build as game, maths, order, twins, workshare

FTLC = os.environ.get('FTLC', '/opt/cpuw/ftlc/ftlc')
WORK = f'{game.OUT}/ftlc'
DROP = {'-fopenmp', '-pthread', '-fno-crash-diagnostics', '-fno-caret-diagnostics'}
# What more than one town defines, each in its own way.
OWN = ('civ', 'civcity', 'peri', 'craft', 'ephemeris', 'building', 'fair', 'lit_opening', 'fleet', 'moonsoil', 'moonfield', 'peri_fine', 'building_', 'civtree', 'carved',
       'Camera', 'FarLand', 'LandShade')
FASTER = {'nanite.cpp': 'city/kit/civ/structure/steps.hpp', 'lazy_share.cpp': 'city/render/civ-farlazy.hpp'}
# The controls and the traffic read this one from the settings, the scene has it fixed. All units are one program here, and of equal names FTLC takes the first.
SCREEN = '-Dscreen=screen_{}'
UNITS = {}  # what was compiled, for twins.py
WRAP = f"""
#include "{HERE}/erase.hpp"
#define FTL_OUT(NAME,F) extern "C" void* const NAME=(void*)&ftl_erase::As<F>::go;
"""


def calls(text):
    """places.cpp calls the towns through pointers that it casts. See erase.hpp."""
    text = re.sub(r'typedef ([\w:]+(?:<[^<>]*>)?)\(\*(\w+)\)(\((?:[^()]|\([^()]*\))*\));', r'typedef ftl_erase::Call<\1(*)\3> \2;', text)
    text, n = re.subn(r'\((\w+\(\*\)\((?:[^()]|\([^()]*\))*\))\)', r'(ftl_erase::Call<\1>)', text)
    return f'#include "{HERE}/erase.hpp"\n' + text


def player(name, text):
    """The player: the worker's network side stays out, only drawing uses several threads."""
    if name == 'draw.cpp':
        text = text.replace('omp_set_num_threads(threads); omp_set_dynamic(0);', 'ftlc_work::configure(threads);').replace('omp_get_thread_num()', 'ftlc_work::active->rank')
        text = re.sub(r'(#pragma omp parallel num_threads\(threads\)\n)(.*?\n    \})\n    return !bad', r'\1{\n\2\n}\n    return !bad', text, flags=re.S)
    elif name in ('main.cpp', 'coder.hpp', 'worker-landings-full.hpp'):
        text = re.sub(r'^\s*#pragma omp.*\n', '', text, flags=re.M)
        text = re.sub(r'\bomp_get_(num_threads|num_procs|max_threads|thread_num)\(\)', '1', re.sub(r'\bomp_set_\w+\(\w+\);', '', text)).replace('#include <omp.h>', '')
        text = text.replace('tcp_info way{};', 'struct {unsigned tcpi_rtt, tcpi_rttvar, tcpi_min_rtt, tcpi_total_retrans;} way{};').replace('TCP_INFO', '11')
    elif name == 'memory-keeper.hpp':
        text = text.replace('process_vm_readv(', 'syscall(310,')
    if name == 'player.cpp':
        text = '#include "../ftlc_work.hpp"\n' + text + f'\n#include "{HERE}/absent.hpp"\nvoid ftl_table_ready();\nstatic const int ftl_started = (ftl_table_ready(), 0);\n'
    if name == 'flight-memory.hpp':  # only one form of each: the others lead to these or to a pair of their own
        text = re.sub(r'(?m)^void\*? operator (new|delete)(\[\])?\([^)]*,[^)]*\)\s*noexcept\{.*\n|^void\* operator new(\[\])?\([^)]*,[^)]*\)\{.*\n', '', text)
    return adapt.adapt(name, text)


def put(folder, files, change, parallel=False):
    shutil.rmtree(folder, ignore_errors=True)
    for name, source in files.items():
        os.makedirs(os.path.dirname(f'{folder}/{name}'), exist_ok=True)
        with open(f'{game.GAME}/{source}', 'rb') as f:
            data = f.read()
        if name.endswith(('.h', '.hpp', '.cpp', '.inc')):
            adapt.now = name
            text = change(os.path.basename(name), data.decode(errors='surrogateescape'))
            if parallel and '#pragma omp' in text:
                text = workshare.lower(text, [])
            data = text.encode(errors='surrogateescape')
        with open(f'{folder}/{name}', 'wb') as f:
            f.write(data)


def compile(name, folder, flags, unit):
    UNITS[name] = folder, unit, flags
    out = f'{WORK}/{name}.o'
    r = subprocess.run([FTLC, '-j', '1', '-fstrict-std', '-include', f'{HERE}/wide.hpp', '-include', f'{HERE}/same.hpp', *(f for f in flags if f not in DROP and not f.startswith('-fno-builtin')), '-c', unit, '-o', out],
                       cwd=folder, capture_output=True, text=True)
    if r.returncode:
        raise RuntimeError(f'{name}: {r.stderr[-2500:]}')
    return out


def as_clang(top, files, root, unit, flags):
    """What the C++ build gives to clang and not to g++: the calls in clang's order and its root for pow, then the text as FTLC takes it."""
    calls = order.find(order.tool(WORK), os.path.realpath(top), unit, root, flags)
    for n in files:
        if n.endswith(('.h', '.hpp', '.cpp', '.inc')):
            with open(f'{top}/{n}', 'rb') as f:
                data = order.fix(f.read(), calls.get(os.path.realpath(f'{top}/{n}'), []))
            with open(f'{top}/{n}', 'wb') as f:
                text = adapt.city(os.path.basename(n), data.decode(errors='surrogateescape'))
                f.write(re.sub(r'\bstd::pow ?\(', 'FTL_POW(', text).encode(errors='surrogateescape'))


def cable(files, command, own):
    top, flags = f'{WORK}/cable', flags_of(command)
    unit = f"{top}/{command[command.index('-c') + 1]}"
    put(top, files, lambda n, text: text)
    as_clang(top, files, top, unit, flags)
    return [compile('cable', top, [*flags, *(f'-D{n}={n}_cable' for n in own)], unit)]


def outside(p, file):
    """What a town shows, under its number, and its own view of the settings."""
    slot = p['slot']
    return (f'#include <cstdlib>\nextern "C" char* civ{slot}_getenv(const char*);extern "C" [[noreturn]] void civ{slot}_exit(int);\n'
            f'namespace std{{using ::civ{slot}_getenv;using ::civ{slot}_exit;}}\n#define getenv civ{slot}_getenv\n#define exit civ{slot}_exit\n#include "{file}"\n{WRAP}'
            'static unsigned ftl_blocked(const civcity::View& v,const civcity::Probe& p,int n){return civcity::blocked(v,p,n);}  // it has two of them\n' +
            ''.join(f"FTL_OUT(civ{slot}_{e},&{'ftl_blocked' if e == 'blocked' else 'civcity::' + e})\n" for e in p['exports']))


def town(p, flags):
    """One town, or the lights."""
    name, slot = p['name'], p['slot']
    top = f'{WORK}/{name}'
    files = game.load(f"places/{p['folder']}/files.json")
    if 'paired' in p:  # two versions; the towns' settings all choose the newer one, PERI_CIV_MARKET=1
        files = {k: v for k, v in files.items() if not k.startswith('roles/') or k.startswith(f'roles/{slot}/market/')}
    if 'units' in p:
        # The linker of the C++ build takes a few functions of the towns' main unit from the faster units beside it. One unit with those files in place says the same.
        main_steps = files[FASTER['nanite.cpp']]
        for unit, header in FASTER.items():
            files[header] = files[unit]
        with open(f"{game.GAME}/{main_steps}") as f:
            rest = 'namespace civ {\nstruct Build:Kit' + f.read().split('struct Build:Kit', 1)[1]
    def arrange(n, text):
        if 'units' in p and n in ('steps.hpp', 'civ-farlazy.hpp'):
            text = '#pragma once\n' + text + (rest if n == 'steps.hpp' else '')
        return text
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
        main = p['units'][0]
        if {u['unit'] for u in p['units'][1:]} != set(FASTER):
            raise RuntimeError(f'{name}: its units changed, see FASTER')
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
    return [compile(name, root, [*flags, *(f'-D{n}={n}_{slot}' for n in OWN)], f'{unit}.town.cpp')]


def part(name, folder_files, change, flags, unit, own=()):
    put(f'{WORK}/{name}', folder_files, change, '-fopenmp' in flags)
    for f in ('ftlc_work.hpp',):
        shutil.copy(f'{HERE}/{f}', f'{WORK}/{name}')
    return [compile(name, f'{WORK}/{name}', [*flags, *(f'-D{n}={n}_{name}' for n in own)], unit)]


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
    """The part that chooses among the towns. A town's functions come as variables here, see outside()."""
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
            text = calls(text.replace('extern const CivCopy civCopies[]', 'extern CivCopy civCopies[]'))
        return adapt.city(name, re.sub(r'\bEVP_', 'ftl_EVP_', text.replace('#include <openssl/evp.h>', f'#include "{HERE}/evp.hpp"')))
    put(f'{WORK}/controls', files, change)
    return [compile('controls-' + c['source'][:-4], f'{WORK}/controls', [*c['flags'], SCREEN.format('controls')], c['source']) for c in t['controls'] if c['source'] in ('places-table.cpp', 'places.cpp')]


def main(out):
    os.makedirs(game.OUT, exist_ok=True)
    alone = open(f'{WORK}.lock', 'w')
    fcntl.flock(alone, fcntl.LOCK_EX)  # whoever began a build may be gone while it goes on, and two at once write over each other's files
    os.makedirs(WORK, exist_ok=True)
    steps, t = game.steps(), game.load('places/places.json')
    draw = steps['draw'][1]
    order.tool(WORK)
    jobs = {p['name']: (town, p, p.get('flags', t['flags'])) for p in t['places']}
    jobs['controls'] = (controls,)
    jobs['scene'] = part, 'scene', steps['scene'][0], adapt.adapt, [*flags_of(steps['scene'][1]), '-DPERI_SKY_ASM_OFF'], 'render/scene.cpp'
    jobs['traffic'] = part, 'traffic', steps['traffic'][0], adapt.city, [*flags_of(steps['traffic'][1]), SCREEN.format('traffic')], 'render/traffic-draw.cpp', ('civ', 'craft')
    jobs['cable'] = cable, *steps['cable'][:2], ('civ', 'craft', 'peri_fine', 'civtree', 'wheelstore')
    jobs['player'] = part, 'player', game.player()[0], player, [*flags_of(draw), '-I.', f'-I{libraries()}'], 'server/player.cpp'
    jobs['core'] = part, 'core', {'core.cpp': '../ports/ftlc/core.cpp'}, adapt.city, ['-O2'], 'core.cpp'
    jobs['maths'] = maths.objects, FTLC, game.OUT, f'{WORK}/maths'
    only = os.environ.get('ONLY')
    objects, failed = {}, []
    with cf.ThreadPoolExecutor(min(os.cpu_count(), 14)) as pool:
        running = {pool.submit(*j): n for n, j in jobs.items() if not only or n in (*only.split(','), 'maths')}
        for job in cf.as_completed(running):
            try:
                objects[running[job]] = job.result()
            except Exception as e:
                failed.append(f'FAILED {running[job]} {e}')
    if failed:
        sys.exit('\n'.join(failed))  # last, whoever reads the log sees only its end
    if twice := twins.differ(UNITS, f'{TOP}/game/settings/worker.json'):
        sys.exit('\n'.join([*twice, 'FTLC would take the first for both. Give one a name of its own, see SCREEN.']))
    # The maths first: its tables are made while the program starts, and others work out their fixed values with them then.
    # The controls next: a town asks for its settings while the program starts, and that needs the table of all towns.
    # The scene before the traffic, as in the C++ link: they share headers, and the scene's are the ones that count.
    first = ['maths', 'controls', *(p['name'] for p in t['places']), 'scene', 'cable', 'traffic', 'core', 'player']
    for n in jobs if only else ():  # the other parts as the last build left them
        objects.setdefault(n, [f"{WORK}/controls-{c['source'][:-4]}.o" for c in t['controls'] if c['source'] in ('places-table.cpp', 'places.cpp')] if n == 'controls' else [f'{WORK}/{n}.o'])
    os.makedirs(out, exist_ok=True)
    r = subprocess.run([FTLC, '-O3', '-ferror-limit=400', *os.environ.get('FTLC_LINK', '').split(), *(o for n in first for o in objects.get(n, [])), '-o', f'{out}/player'], capture_output=True, text=True)
    if r.returncode:
        sys.exit(r.stderr[-60000:])
    shutil.copy(f'{TOP}/game/settings/worker.json', out)


if __name__ == '__main__':
    main(os.path.abspath(sys.argv[1]))
