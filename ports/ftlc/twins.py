"""Functions that two units define under one name with other contents. FTLC puts all units into one program, takes the first for both and says nothing."""
import concurrent.futures as cf, json, os, re

SKIP = re.compile(r'//[^\n]*|/\*.*?\*/|^[ \t]*#(?:[^\n\\]|\\.)*(?:\\\n(?:[^\n\\]|\\.)*)*', re.S | re.M)
PIECE = re.compile(r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'|[{}();]|\x01[^\x02]*\x02|\x03[^\x04]*\x04')
ASKED = re.compile(r'\x03([^\x04]*)\x04')
PLACE = re.compile(r'\x05([^\x06]*)\x06')  # a setting that is not common to all: a place may have one of its own
SCOPE = re.compile(r'(?:inline\s+)?namespace\s*([\w:]*)\s*$|(?:template\s*<.*>\s*)?(?:struct|class|union)\s+(?:alignas\s*\([^)]*\)\s*|__attribute__\s*\(\(.*?\)\)\s*)?(\w+)(?:\s*<[^{}]*>)?(?:\s*final)?\s*(?::[^:].*)?$', re.S)
NAME = re.compile(r'(operator\s*(?:\(\)|[^\s\w(]+|[\w ]+)|~?\w+(?:::~?\w+)*)\s*\(')
OPEN = re.compile(r'extern\s*"C(?:\+\+)?"\s*$')


def plain(m):
    """No comments, and of the lines for the preprocessor only the files they bring in and what they ask, each as one sign."""
    file, asks = re.match(r'\s*#\s*include\s*["<]([^">]+)', m[0]), re.match(r'\s*#\s*(?:el)?if(.*)', m[0], re.S)
    return f'\x01{file[1]}\x02' if file else f'\x03{asks[1]}\x04' if asks else '\n' if m[0].lstrip()[:1] == '#' else ' '


def macros(flags):
    """What the options of a unit say about a macro: its value, or nothing."""
    given = dict((f[2:].split('=', 1) + ['1'])[:2] for f in flags if f.startswith('-D'))
    wide = '-march=x86-64-v4' in flags
    return lambda name: given.get(name, '1' if wide and name.startswith('__AVX512') else '')


def bare(text):
    """Without the notes of place.hpp: who calls a part from outside has one, and the part itself has none."""
    while (at := text.find('ftl_away(')) >= 0:
        deep, end = 1, at + 9
        while deep:
            deep += (text[end] == '(') - (text[end] == ')')
            end += 1
        text = text[:at] + text[at + 9:end - 1] + text[end:]
    return text


def functions(text, settings, scopes):
    """{full name with its arguments: contents} of a file that is brought in inside these scopes, and [(file, scopes)] that it brings in"""
    text = bare(SKIP.sub(plain, text))
    found, files, scopes, begin, at = {}, [], list(scopes), 0, 0
    pieces = list(PIECE.finditer(text))
    def end(i):  # the piece that closes the one at i
        deep = 0
        for j in range(i, len(pieces)):
            deep += (pieces[j][0] in ('{', '(')) - (pieces[j][0] in ('}', ')'))
            if not deep:
                return j
        return len(pieces) - 1
    while at < len(pieces):
        p = pieces[at]
        if p[0] == '(':
            at = end(at)
        elif p[0] == ';':
            begin = p.end()
        elif p[0][0] == '\x01':
            files.append((p[0][1:-1], list(scopes)))
            begin = p.end()
        elif p[0] == '}':
            if scopes:
                scopes.pop()
            begin = p.end()
        elif p[0] == '{':
            head = ' '.join(ASKED.sub(' ', text[begin:p.start()]).split())
            head = re.sub(r'^(?:(?:public|private|protected) ?: ?)+', '', head)
            scope = SCOPE.match(head)
            if scope or OPEN.match(head):
                scopes.append(scope and (scope[1] or scope[2]) or ('' if not scope or scope[2] is None and 'namespace' not in head else '(here)'))
                begin = p.end()
            else:
                last, name = end(at), NAME.search(re.sub(r'__attribute__ ?\(\(.*?\)\)|alignas ?\([^)]*\)|decltype\(.*?\)|noexcept\([^)]*\)', '', head))
                if name and '(here)' not in scopes and '=' not in head[:head.find(name[0])].replace('operator', ''):
                    body = re.sub(r'(?:std::|::)?getenv\("(\w+)"\)', lambda m: '"%s"' % settings[m[1]] if m[1] in settings else f'\x05{m[1]}\x06', text[p.start():pieces[last].end()])
                    sign = re.sub(r'\s+', '', head[head.find(name[1]):])
                    found['::'.join([*(s for s in scopes if s), sign])] = ''.join(body.split())
                at, begin = last, pieces[last].end()
        at += 1
    return found, files


def unit(folder, source, flags, settings):
    """The functions of a unit, without those under a name that only this unit has."""
    value, town = macros(flags), source.endswith('.town.cpp')
    own = {m[1] for m in (re.match(r'-D(\w+)=\1_\w+$', f) for f in flags) if m}
    places = [os.path.join(folder, f[2:]) for f in flags if f.startswith('-I')]
    found, seen, todo = {}, set(), [(os.path.normpath(os.path.join(folder, source)), [])]
    while todo:
        file, scopes = todo.pop()
        if file in seen:
            continue
        seen.add(file)
        with open(file, errors='replace') as f:
            here, files = functions(f.read(), settings, scopes)
        for name, body in here.items():
            if own.isdisjoint(name.split('(')[0].split('::')):
                body = PLACE.sub(lambda m: f'{m[1]} of {source}' if town else 'nullptr', body)
                found[name] = ASKED.sub(lambda m: '#' + ','.join(f'{n}={value(n)}' for n in re.findall(r'[A-Za-z_]\w*', m[1]) if value(n)), body), os.path.basename(file)
        for name, scopes in reversed(files):
            at = next((d for d in (os.path.dirname(file), *places) if os.path.isfile(f'{d}/{name}')), None)
            if at:
                todo.append((os.path.normpath(f'{at}/{name}'), scopes))
    return found


def differ(units, settings):
    """units: {name: (folder, source, flags)}. For each function that two of them define differently: the later unit, the outermost name, and a line that says it."""
    with open(settings) as f:
        settings = json.load(f)
    first, lines = {}, []
    with cf.ProcessPoolExecutor(min(os.cpu_count(), 14)) as pool:
        for name, found in zip(units, pool.map(unit, *zip(*units.values()), [settings] * len(units))):
            for function, (body, file) in found.items():
                if first.setdefault(function, (body, file, name))[0] != body:
                    lines.append((name, function.split('(')[0].split('::')[0], f'{function[:160]} is one thing in {first[function][2]} {first[function][1]} and another in {name} {file}'))
    return lines
