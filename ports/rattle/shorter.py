"""Masks and places in memory, said once more in a shorter way. The C++ compiler keeps the result of a comparison as 16 bits and finds
places in memory with numbers of 64 bits. Both cost many operations on 8 lanes, and these work on 16 bytes: the compiler then leaves
all sums that hang together with them in halves of 16 bytes too. `shorter` walks over the finished lines of a function."""
import re

NEAR = 40  # lines: a comparison that stands farther back is not kept in a register for its second use, its bits are
NAME = re.compile(r'\b[rt]\d+(?:[ab]|_0)?\b')
LET = re.compile(r'let (\w+)(?:: ([^=]*))? = (.*);$')
BITS = re.compile(r'\(\((r\d+a)\.to_bitmask\(\) \| \((r\d+b)\.to_bitmask\(\) << 8u32\)\) as u16\)$')
WHOLE = re.compile(r'let (t\d+_0): Mask<i32, 16> = Mask::<i32, 16>::from_bitmask\((\w+) as u64\);$')
HALF = re.compile(r'((?:let )?r\d+[ab](?:: [^=]*)? = )bc::<_, Mask<i32, 8>>\((lo|hi)\((t\d+_0)\.to_simd\(\)\)\);$')
GATHER = re.compile(r'gatherm::<([uf]32), 8>\((\w+), (.*)\);$')
SUM = re.compile(r'\((\w+) \+ (\w+)\)$')
SAME = re.compile(r'sp::<u64, 8>\((.*)\)$')
TIMES = re.compile(r'\((\w+) << sp\((\d+)u64\)\)$')
ON = re.compile(r'(r\d+[ab]?)\.to_bitmask\(\), (.*)$')
ZERO = re.compile(r'sp::<\w+, 8>\((?:0u32|f32::from_bits\(0u32\))\)$')
SET = re.compile(r'(?<![\w.])(?<!let )(r\d+[ab]?) (?:[-+*/%&|^]|<<|>>)?= ')
ENDS = re.compile(r'break|continue|return|stop\(|at = ')
WRITES = re.compile(r'\b(st|stb|storem|storec|storec16|scatter|copy|copy_all|shift|fill|fill_all)(::<[^(]*>)?\(|Atomic|atomic|@c|stop\(')
PLACE = re.compile(r'([rg]\d+|room)((?:\.wrapping_add\(\d+u64\))+)$')
ALIAS = re.compile(r'[rv]\d+[ab]?$')
ALL = re.compile(r'((?:let )?(r\d+[ab]?)(?:: [^=]*)? = )(?:bc::<_, (Simd<[uf]32, 8>)>\()?gather(z?)32(?:::<(\w+)>)?\(((?:at\(\d+\)|\w+)(?:\.wrapping_add\(\d+u64\))*), (\w+), (\d+)u64(?:, (r\d+[ab]?), ([^,]*))?\)\)?;$')
LOOP = re.compile(r"(?:'\w+: )?(?:loop|while|for)\b")
LONGER = re.compile(r'bc::<_, Simd<u64, 8>>\(bc::<_, Simd<i32, 8>>\((\w+)\)\.cast::<i64>\(\)\)$')


class Masks:
    """Two halves of 8 lanes that say the same as a number of 16 bits. They come from the halves of the comparisons the number was made of.
    A part that is no comparison, or one from long ago, gets its halves from its bits, once for all that ask."""

    def __init__(self, out):
        self.out, self.of, self.fixed, self.ready, self.count = out, {}, set(), {}, 0
        self.blocks, self.loops, self.set = [], [0], {}  # names made ready in each open block, the loops around, where a name was set last

    def note(self, name, kind, text, i):
        if kind == 'Mask<i32, 8>':
            self.fixed.add(name)
        elif kind == 'u16':
            if m := BITS.match(text):
                if self.fixed.issuperset(m.groups()):
                    self.of[name] = 'compared', i, self.loops[-1], m[1], m[2]
            elif m := re.match(r'\((r\d+) \^ 65535u16\)$', text):
                self.of[name] = 'not', i, self.loops[-1], m[1]
            elif m := re.match(r'\((r\d+) ([&|^]) (r\d+)\)$', text):
                self.of[name] = 'two', i, self.loops[-1], m[1], m[3], m[2]

    def same(self, name, since, loop):
        """Does the name still hold what it held in that line?"""
        return name not in self.set or self.loops[-1] == loop and self.set[name] < since

    def twins(self, name, i, steps=6):
        """Does a comparison that is still near say a part of this?"""
        how, at, loop, *parts = self.of.get(name, ('', 0, 0))
        if how in ('', 'compared') or not steps:
            return bool(steps and how and i - at < NEAR)
        parts = parts[:2 if how == 'two' else 1]
        return all(self.same(p, at, loop) for p in parts) and any(self.twins(p, i, steps - 1) for p in parts)

    def halves(self, name, i, steps=6):
        if name in self.ready and self.same(name, *self.ready[name][:2]):
            return self.ready[name][2]
        how, at, loop, *parts = self.of.get(name, ('', 0, 0))
        if not self.twins(name, i, steps):
            pair = [f'on8({name} as u64)', f'on8({name} as u64 >> 8u32)']
        elif how == 'compared':
            return parts
        else:
            both = [self.halves(p, i, steps - 1) for p in parts[:2 if how == 'two' else 1]]
            pair = [f'({x} {parts[2]} {y})' for x, y in zip(*both)] if how == 'two' else ['!' + x for x in both[0]]
        self.count += 1
        for h, text in zip('ab', pair):
            self.out.append(f'let v{self.count}{h}: Mask<i32, 8> = {text};')
        if self.blocks:
            self.blocks[-1].append((name, self.ready.get(name)))
        self.ready[name] = i, self.loops[-1], [f'v{self.count}{h}' for h in 'ab']
        return self.ready[name][2]

    def enter(self, loop, i):
        self.blocks.append([])
        self.loops.append(i + 1 if loop else self.loops[-1])

    def leave(self):
        """What was made ready in a block ends with it."""
        self.loops.pop()
        for name, before in reversed(self.blocks.pop() if self.blocks else []):
            self.ready.pop(name)
            if before:
                self.ready[name] = before


def near(lets, name):
    """The start, the lanes and the size, where these addresses are a start and lanes of 32 bits times a size"""
    if m := SUM.match(lets.get(name, '')):
        for start, step in m.groups(), m.groups()[::-1]:
            start, times = SAME.match(lets.get(start, '')), TIMES.match(lets.get(step, ''))
            if start and times and (long := LONGER.match(lets.get(times[1], ''))):
                return start[1], long[1], 1 << int(times[2])


def together(lines, lets, changing):
    """Two gathers with the same lanes, 4 bytes apart, read 8 bytes at once: the value and its neighbour in a table. The later one moves up to
    the first, so nothing may be written between them, and nothing may leave the block."""
    out, waiting, seen, count = [], {}, set(), 0  # waiting: the gathers of this stretch that have no partner yet; seen: the names in it

    def same(name):
        while name not in changing and ALIAS.match(lets.get(name, '')) and lets[name] not in changing:
            name = lets[name]
        return name

    def start(text):
        more = sum(map(int, re.findall(r'\((\d+)u64\)', text[text.index('.'):]))) if '.' in text else 0
        text = text.partition('.')[0]
        while text not in changing and (m := PLACE.match(lets.get(text, ''))) and m[1] not in changing:
            text, more = m[1], more + sum(map(int, re.findall(r'\((\d+)u64\)', m[2])))
        return text, more
    for line in lines:
        if line[-1] == '{' or line[0] == '}' or ENDS.match(line) or WRITES.search(line):
            waiting, seen = {}, set()
        m, names = ALL.match(line), set(NAME.findall(line))
        if m:
            head, name, kind, z, single, p, i, size, mask, on = m.groups()
            kind, (p, more), key = kind or f'Simd<{single}, 8>', start(p), (same(i), size, same(mask) if z else None)
            for d in (4, -4) if name not in seen else ():
                if other := waiting.pop((p, more + d, key), None):
                    k, what, first, its, _ = other
                    count += 1
                    pair, low = f'p{count}', min(more, more + d)
                    out[k] = '\n'.join([f'let {pair}: (Simd<u64, 4>, Simd<u64, 4>) = gather{"z" if z else ""}32x2({p}.wrapping_add({low}u64), {what});',
                                        f'{first}bc::<_, {its}>({pair}.{int(d < 0) ^ 1});', f'{head}bc::<_, {kind}>({pair}.{int(d < 0)});'])
                    break
            else:
                waiting[p, more, key] = len(out), f'{i}, {size}u64' + (f', {mask}, {on}' if z else ''), head, kind, names - {name} | {p, *key}
                out.append(line)
        else:
            out.append(line)
        seen |= names
        if new := {name for name in SET.findall(line)}:
            waiting = {k: w for k, w in waiting.items() if not new & w[4]}
    return [l for line in out for l in line.split('\n')]


def shorter(lines):
    out, lets, wholes, bits = [], {}, {}, {}
    masks = Masks(out)
    for line in lines:
        masks.set.update((name, -1) for name in SET.findall(line))
    for i, line in enumerate(lines):
        if line[0] == '}':
            for _ in range(re.match('[} ]*', line)[0].count('}')):
                masks.leave()
        if m := WHOLE.match(line):
            wholes[m[1]] = m[2], i, masks.loops[-1], masks.halves(m[2], i)
            out.append(line)
            continue
        if (m := HALF.match(line)) and m[3] in wholes:
            k = m[2] == 'hi'
            line = m[1] + wholes[m[3]][3][k] + ';'
            if name := re.match(r'let (\w+)', line):
                bits[name[1]] = *wholes[m[3]][:3], ' >> 8u32' if k else ''
        elif (m := GATHER.search(line)) and (at := near(lets, m[2])) and not masks.set.keys() & NAME.findall(at[0] + ' ' + at[1]):
            if on := ON.match(m[3]):
                has = bits.get(on[1])
                has = f'{has[0]} as u64{has[3]}' if has and masks.same(*has[:3]) else f'{on[1]}.to_bitmask()'
                zero = ZERO.match(on[2])
                line = line[:m.start()] + f'gather{"z" if zero else "m"}32::<{m[1]}>({at[0]}, {at[1]}, {at[2]}u64, {on[1]}, {has}{"" if zero else ", " + on[2]});'
        out.append(line)
        masks.set.update((name, i) for name in SET.findall(line))
        if m := LET.match(line):
            lets[m[1]] = m[3]
            masks.note(*m.groups(), i)
        if line[-1] == '{':
            masks.enter(LOOP.match(line), i)
    out = together(out, lets, masks.set)
    read, kept = set(), []
    for line in reversed(out):  # what nothing reads any more
        m = LET.match(line)
        if m and m[1] not in read and (m[1][0] == 'v' or WHOLE.match(line) or any(p.match(m[3]) for p in (SUM, SAME, TIMES, LONGER))):
            continue
        read.update(re.findall(r'\b[rtv]\d+(?:[ab]|_0)?\b', line[m.start(3):] if m else line))
        kept.append(line)
    return kept[::-1]
