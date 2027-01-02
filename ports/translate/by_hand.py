#!/usr/bin/env python3
"""Which parts that were written by hand still stand for the game's code of today. See ../SPEED.md.

  ports/translate/by_hand.py blood                  every line of ports/blood/by-hand/parts.tsv: valid, STALE or GONE
  ports/translate/by_hand.py --hash UNIT FUNCTION   the line for parts.tsv, for today's code
  ports/translate/by_hand.py --find UNIT WORDS      functions whose C++ name has all these words, the longest first
  ports/translate/by_hand.py --show UNIT FUNCTION   what the function reaches, with today's names

parts.tsv has four columns: unit, C++ function (its mangled name), hash, and the name of the part in the language. The unit may be
"*" for a function that many places have: the part then counts in each unit where the hash is the same. A unit with a line of its own
for that function goes by its own line.

The hash covers the function in the stream, everything it reaches in its unit, also through an address, what its tables start
with, and which functions outside it calls. Numbers that the translation gives to names do not count. New options
of the compiler can make a part STALE too: then see what differs, and take the new hash if it is only the spelling. A build asks
parts(), and lost() at its very end."""
import hashlib, json, os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
UNITS = os.path.expanduser(os.environ.get('CPUW_TRANSLATE', '~/cpuw-translate')) + '/units'
REFERENCE = re.compile(r'"name":"(px[a-z]\d+)"|\["g",(\d+)\]')
UNNAMED = re.compile(r'\.|alloc_|anon\.')  # constants that the compiler named
ACCESS = re.compile(r',"(?:symbol|thread)":"[^"]*"')  # another way to the same thing


def table(path):
    with open(path, encoding='utf-8') as f:
        return [l.split('\t') for l in f.read().splitlines()[1:]]


def rows(path):
    with open(path, encoding='utf-8') as f:
        return [json.loads(l) for l in f]


class Unit:
    """One unit of the stream. Only the pieces that are asked for are unpacked."""

    def __init__(self, name):
        self.name, self.dir = name, f'{UNITS}/{name}'
        self.cpp = {r[0]: r[4] for r in table(f'{self.dir}/coverage.tsv')}  # stream name: C++ name
        self.named = {}
        for n, c in self.cpp.items():
            self.named.setdefault(c, []).append(n)
        self.texts, self.normal, self.lazy = {}, {}, {}

    def __getattr__(self, k):
        load = {'at': lambda: {s['name']: i for i, s in enumerate(self.signatures)},
                'signatures': lambda: rows(f'{self.dir}/signatures.jsonl'),
                'pieces': lambda: [[*map(int, r[:4]), r[5]] for r in table(f'{self.dir}/parts.tsv')],
                'globals': lambda: {(g['base'], g['index']): g for g in rows(f'{self.dir}/globals.jsonl')},
                'services': lambda: {r[0]: r[2:] for r in table(f'{self.dir}/services.tsv')},
                'imports': lambda: {i['name']: i for i in rows(f'{self.dir}/imports.jsonl')}}.get(k)
        if not load:
            raise AttributeError(k)
        self.__dict__[k] = v = load()
        return v

    def text(self, function):
        """The function's line of the stream."""
        i = self.at[function]
        if i not in self.texts:
            start, count, offset, size, _ = next(p for p in self.pieces if p[0] <= i < p[0] + p[1])
            with open(f'{self.dir}/functions.jsonl.zst', 'rb') as f:
                f.seek(offset)
                lines = subprocess.run(['zstd', '-qdc'], input=f.read(size), capture_output=True, check=True).stdout.decode().splitlines()
            assert len(lines) == count
            self.texts.update(enumerate(lines, start))
        text = self.texts[i]
        assert text.startswith(f'{{"name":"{function}"'), function
        return text

    def base(self, function):
        return next(p[4] for p in self.pieces if p[0] <= self.at[function] < p[0] + p[1])

    def thing(self, base, m):
        """What a reference means: ('function', stream name) or ('other', text)."""
        if m[1]:
            if m[1] in self.at:
                return 'function', m[1]
            kind, source = self.services[m[1]]
            i = self.imports[m[1]]
            own = self.inside(base, source) if kind in ('own', 'constant') else None
            return ('function', own) if own else ('other', f'{kind} {plain(source)} {i["args"]} {i["ret"]}')
        g = self.globals[base, int(m[2])]
        if 'mark' not in g:
            sys.exit(f'{self.dir}/globals.jsonl is of an older translation: run translate.py again')
        own = self.inside(base, g['name'])
        return ('function', own) if own else ('other', f'data {"" if UNNAMED.match(g["name"]) else plain(g["name"])} {g["mark"]} {g["bytes"]} {g["constant"]}')

    def inside(self, base, cpp):
        return next((n for n in self.named.get(cpp, []) if self.base(n) == base), None)

    def body(self, function):
        """The function's text in pieces, with the references between them."""
        if function not in self.normal:
            text, base = ACCESS.sub('', self.text(function)), self.base(function)
            text = text[text.index('"rets"'):]
            out, to, end = [], [], 0
            for m in REFERENCE.finditer(text):
                out.append(text[end:m.start()])
                to.append(self.thing(base, m))
                end = m.end()
            self.normal[function] = out, to, text[end:]
        return self.normal[function]

    def reach(self, function):
        """The function and all it reaches, in the order in which they are met, and their text with that order for names."""
        order, all_ = {function: 0}, []
        for f in (met := [function]):  # grows while it is read
            out, to, end = self.body(f)
            for text, (kind, what) in zip(out, to):
                if kind == 'function':
                    if what not in order:
                        order[what] = len(met)
                        met.append(what)
                    what = f'#{order[what]}'
                all_ += [text, '<', what, '>']
            all_ += [end, '\n']
        return met, ''.join(all_)

    def hash(self, function):
        return hashlib.sha256(self.reach(function)[1].encode()).hexdigest()[:24]

    def find(self, cpp):
        """The stream names of a C++ function in this unit."""
        return self.named.get(cpp, [])


def plain(name):
    return re.sub(r'(\.\d+)+$', '', name)


def written(language):
    path = f'{os.path.dirname(HERE)}/{language}/by-hand/parts.tsv'
    return table(path) if os.path.exists(path) else []


def check(language, units=None):
    """For each line of parts.tsv and each unit that has the function: (state, unit, stream name, line)."""
    loaded, own = {}, {tuple(row[:2]) for row in written(language)}
    for row in written(language):
        met = False
        for u in sorted(os.listdir(UNITS)) if row[0] == '*' else [row[0]]:
            if units and u not in units:
                met = True  # not asked for
                continue
            if row[0] == '*' and (u, row[1]) in own:
                continue
            unit = loaded.get(u) or loaded.setdefault(u, Unit(u))
            for n in unit.find(row[1]):
                met = True
                yield 'valid' if unit.hash(n) == row[2] else 'STALE', u, n, row
        if not met:
            yield 'GONE', row[0], None, row


def parts(language, units=None):
    """{unit: {stream name: name of the part}} for a build, which says itself what is no longer valid."""
    out = {}
    for state, u, n, row in check(language, units):
        if state == 'valid':
            out.setdefault(u, {})[n] = row[3]
        else:
            print(f'{state}  {row[3]} by hand for {row[1]} in {u}: the translated function is used', file=sys.stderr, flush=True)
    return out


def lost(language, units=None):
    """The last line of a build, if parts by hand are not in it: whoever reads only the end of the log must see it."""
    states = {}
    for state, _, _, row in check(language, units):
        states.setdefault(tuple(row), set()).add(state)
    without = [row[3].split()[0] for row, found in states.items() if 'valid' not in found]
    if without:
        print(f'{language.capitalize()} flies without {len(without)} of {len(states)} hand-written parts: {", ".join(without)}', flush=True)


def main(args):
    if len(args) == 1 and args[0][0] != '-':
        for state, u, n, row in check(args[0]):
            print(state, u, n or '-', row[3], row[1], sep='\t')
        return
    if len(args) < 3 or args[0] not in ('--hash', '--find', '--show'):
        sys.exit(__doc__)
    unit = Unit(args[1])
    if args[0] == '--find':
        found = [(unit.signatures[unit.at[n]]['ops'], n, c) for n, c in unit.cpp.items() if all(w in c for w in args[2:])]
        for ops, n, c in sorted(found, reverse=True)[:60]:
            print(ops, n, c, sep='\t')
        return
    for cpp in args[2:]:
        for n in unit.find(cpp) or sys.exit(f'{cpp} is not in {args[1]}'):
            if args[0] == '--hash':
                print(args[1], cpp, unit.hash(n), 'NAME', sep='\t')
                continue
            for f in unit.reach(n)[0]:
                print(f, unit.signatures[unit.at[f]]['ops'], unit.cpp.get(f, '-'), sep='\t')
                for kind, what in sorted({t for t in unit.body(f)[1] if t[0] == 'other'}):
                    print('', what, sep='\t')


if __name__ == '__main__':
    main(sys.argv[1:])
