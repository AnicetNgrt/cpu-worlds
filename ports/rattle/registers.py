"""Which values stand in registers. The compiler has 16 for vectors, and hot functions have far more values of 32 bytes alive at once.
What it puts on the stack itself costs an operation of its own for each read: it reads a vector straight from memory, as the operand
of a sum, only where the program has the load right there. So the program does it. `placed` walks over the finished lines of a function
as a processor would, and gives each value that finds no register a place in the function's frame. Constants come from a table."""
import bisect, re

KEEP = 15  # registers for what is alive, besides the one in which something is being computed
SHARE = .8  # of a function's steps that make 32 bytes. Where less do, other things want the registers, and the function gets longer
FAR = 1 << 40
NAME = re.compile(r'\b(?:r\d+[ab]?|k[fu]\d\dx\d_\d+)\b')
MADE = re.compile(r'(?:let (?:mut )?)?(r\d+[ab]?)\b(: [^=]*)? = ')
WIDE = re.compile(r': (Simd<[fui]32, 8>|Simd<[fui]64, 4>)$')
ALSO = re.compile(r': (f32|f64|Simd<|Mask<i(?:32, 8|64, 4)>)')  # needs a register too, and the compiler reads single floats from its stack well
CONSTANT = re.compile(r'(?<!<< )(?<!>> )sp::<([fu])(32|64), ([48])>\((?:f\d\d::from_bits\((\d+)u\d\d\)|(\d+)u\d\d)\)')
ONLY = re.compile(r'(?:let )?r\d+[ab]?(?:: [^=]*)? = sp::<\w+, \d>\([^ ]*\);$')
TWO = re.compile(r'\((\w+) ([-+*/&|^]) (\w+)\);$')
COPY = re.compile(r'(r\d+[ab]?) = (r\d+[ab]?);$')
CALL = re.compile(r'@c|\bsine_cosine')


def literal(n):
    kind, lanes, bits = n[1:4], n[5], n[7:]
    return f'sp::<{kind}, {lanes}>(' + (f'{kind}::from_bits({bits}u{kind[1:]})' if kind[0] == 'f' else f'{bits}{kind}') + ')'


def words(n):
    """The 32 bytes of a constant, as eight numbers of 32 bits"""
    bits = int(n[7:])
    return (bits,) * 8 if n[2:4] == '32' else (bits & 0xffffffff, bits >> 32) * 4


class Walk:
    def __init__(self, lines):
        """Where each value is set and read, and from which line to which it is alive."""
        self.lines = lines = [l if l.startswith('let mut ') or ONLY.match(l) else CONSTANT.sub(lambda m: f'k{m[1]}{m[2]}x{m[3]}_{m[4] or m[5]}' if int(m[2]) * int(m[3]) == 256 else m[0], l) for l in lines]
        self.made = [MADE.match(l) for l in lines]
        self.kind, self.also, self.sets, self.reads, self.depth, self.loops = {}, set(), {}, {}, [], []
        for l, m in zip(lines, self.made):
            if m and m[2]:
                if wide := WIDE.match(m[2]):
                    self.kind[m[1]] = wide[1]
                elif ALSO.match(m[2]):
                    self.also.add(m[1])
        depth, inside, self.calls = 0, [], []
        for i, (l, m) in enumerate(zip(lines, self.made)):
            self.depth.append(depth)
            if not l.startswith('let mut '):
                if m and (m[1] in self.kind or m[1] in self.also):
                    self.sets.setdefault(m[1], []).append(i)
                for n in self.names(i):
                    if n[0] == 'k':
                        self.kind[n] = f'Simd<{n[1:4]}, {n[5]}>'
                    if n in self.kind or n in self.also:
                        self.reads.setdefault(n, []).append(i)
            if CALL.search(l):
                self.calls.append(i)
            if l[:2] == "'l":
                inside.append((i, depth))
            depth += l.count('{') - l.count('}')
            while inside and depth <= inside[-1][1]:
                self.loops.append((inside.pop()[0], i))
        self.loops.sort()
        for n, reads in self.reads.items():
            if n[0] == 'k':
                self.sets[n] = reads[:1]
        self.hard = {n: [i for i in reads if not self.fits(n, i)] for n, reads in self.reads.items() if n in self.kind}
        self.life = {n: self.alive(self.sets[n], reads) for n, reads in self.reads.items() if n in self.sets}

    def names(self, i):
        m = self.made[i]
        return list(dict.fromkeys(NAME.findall(self.lines[i], m.end() if m else 0)))

    def fits(self, n, i):
        """Whether the operation in this line can read the value from memory: as its second operand only."""
        m = self.made[i]
        two = TWO.match(self.lines[i], m.end()) if m else None
        return bool(two) and two[1] != two[3] and (two[3] == n or two[2] in '+*&|^' and two[1] == n)

    def alive(self, sets, reads):
        a, b = min(sets + reads), max(sets + reads)
        for s, e in self.loops:
            there = [i for i in reads if s <= i <= e]
            if there and s <= b and e >= a:
                made = [i for i in sets if s <= i <= e]
                if a < s or not made or there[0] <= made[0]:  # it goes round the loop
                    a, b = min(a, s), max(b, e)
        return a, b

    def most(self, first, last):
        """How many values that live only between two lines are alive at once"""
        change = sorted(x for a, b in self.life.values() if first < a and b <= last for x in ((a, 1), (b + 1, -1)))
        now = most = 0
        for _, by in change:
            now += by
            most = max(most, now)
        return most

    def run(self):
        """For each line what is loaded before it, and what each name in it becomes: the name of a register, or None for memory."""
        lines, life, kind = self.lines, self.life, self.kind
        starts, ends, fresh = {}, dict(self.loops), 0
        for n, (a, _) in life.items():
            starts.setdefault(a, []).append(n)
        room = {s: 0 if any(s <= c <= e for c in self.calls) else max(0, KEEP - self.most(s, e)) for s, e in self.loops}
        active, pinned, calls, plan = {}, {}, set(self.calls), []  # active: its name there, and how deep in blocks that name was made
        self.homed = homed = set()
        next_in = lambda where, i: where[k] if (k := bisect.bisect_right(where, i)) < len(where) else FAR

        def leave(n):
            del active[n]
            if n in kind and n[0] != 'k':
                homed.add(n)

        def gain(n, i):
            """For how many lines its register is free, for each operation that costs"""
            again = next_in(self.hard[n], i)
            return (min(again, life[n][1]) - i) / ((n not in homed and n[0] != 'k') + (again < FAR) + .25)
        for i, line in enumerate(lines):
            m, names, loads, become = self.made[i], [n for n in self.names(i) if n in kind], [], {}
            if line.startswith('let mut '):
                plan.append((loads, become))
                continue
            depth = self.depth[i] - len(re.match('[} ]*', line)[0].replace(' ', ''))
            for n in list(active):
                if life[n][1] < i:
                    del active[n]
                elif active[n][1] > depth:
                    leave(n)

            def load(n):
                nonlocal fresh
                fresh += 1
                loads.append((n, f'h{fresh}'))
                active[n] = f'h{fresh}', self.depth[i]
            if i in ends:  # what goes round a loop has its register all the time, or none
                e = ends[i]
                for n in [n for n, (name, _) in active.items() if name != n and n[0] != 'k' and next_in(self.sets[n], i) <= e]:
                    leave(n)  # the copy would be old in the next turn
                across = [n for n in dict.fromkeys([*active, *starts.get(i, [])]) if n in kind and life[n][1] > i]
                across.sort(key=lambda n: -sum(i <= x <= e for x in self.hard[n]))
                for k, n in enumerate(across):
                    if k < room[i]:
                        pinned[n] = e
                        if n[0] == 'k' and n not in active and i < next_in(self.hard[n], i) <= e:
                            load(n)
                    elif n in active:
                        leave(n)
                    elif n[0] != 'k':
                        homed.add(n)
            away = [n for n in names if n not in active and (n in homed or n[0] == 'k')]
            one = m and COPY.match(line, m.start(1))
            operand = away if one else [n for n in away if self.fits(n, i)][-1:]
            for n in names:
                if n in active:
                    become[n] = active[n][0]
                elif n in away:
                    if n not in operand and next_in(self.reads[n], i) < FAR:
                        load(n)
                    become[n] = active[n][0] if n in active else None
            for n in starts.get(i, []):
                if n not in homed and n[0] != 'k':
                    active.setdefault(n, (n, 0))
            new = m and m[1]
            if new in active or new in life and new not in homed:
                active[new] = new, 0  # what was read of it before is old now
            if i in calls:  # no register outlives a call
                for n in [n for n in active if n in kind and life[n][1] > i and n != new]:
                    leave(n)
            while len(active) > KEEP:
                could = [n for n in active if n in kind and n not in names and n != new]
                could = [n for n in could if pinned.get(n, -1) < i] or could
                if not could:
                    break
                leave(max(could, key=lambda n: gain(n, i)))
            plan.append((loads, become))
        return plan

    def needed(self, values):
        """For each line the values that are read later before they are set again, as bits. Where a path is not clear, it counts."""
        lines, opened, close, labels = self.lines, [], {}, {}
        for i, line in enumerate(lines):
            if line[0] == '}':
                for _ in range(len(re.match('[} ]*', line)[0].replace(' ', ''))):
                    close[opened.pop()] = i
            if line[-1] == '{':
                opened.append(i)
                if line[0] == "'":
                    labels[line[:line.index(':')]] = i
        loops = {e: s for s, e in close.items() if lines[s][:2] == "'l"}
        after = []
        for i, line in enumerate(lines):
            if line[:10] == "continue '":
                to = [labels[line[9:-1]]]
            elif line[:7] == "break '":
                to = [close[labels[line[6:-1]]] + 1]
            elif line[:6] == 'return':
                to = []
            else:
                to = [i + 1]
                if line[-1] == '{' and line[0] != "'":  # a condition, its other side, or one case of several
                    to.append(close[i] + 1)
                if i in loops:
                    to.append(loops[i])
            after.append(to)
        bit = {n: 1 << k for k, n in enumerate(values)}
        sets, reads, needed, changed = [0] * len(lines), [0] * len(lines), [0] * (len(lines) + 1), True
        for n in values:
            for i in self.sets[n]:
                sets[i] |= bit[n]
            for i in self.reads[n]:
                reads[i] |= bit[n]
        out = [0] * len(lines)
        while changed:
            changed = False
            for i in range(len(lines) - 1, -1, -1):
                now = 0
                for t in after[i]:
                    now |= needed[t]
                out[i] = now
                now = now & ~sets[i] | reads[i]
                if now != needed[i]:
                    needed[i], changed = now, True
        return bit, out

    def places(self):
        """A place for each value in the frame. What is copied into each other shares one if it is never needed at once."""
        of = {n: n for n in self.homed}
        members = {n: [n] for n in sorted(self.homed)}
        copies = [(i, one[1], one[2]) for i, line in enumerate(self.lines) if (one := COPY.match(line)) and one[1] in of and one[2] in of and self.kind[one[1]] == self.kind[one[2]]]
        if copies:
            bit, needed = self.needed(sorted({n for _, *two in copies for n in two}))

        def clash(x, y):
            return any(needed[i] & bit[b] and not ((one := COPY.match(self.lines[i])) and one[1] == a and one[2] == b) for a, b in ((x, y), (y, x)) for i in self.sets[a])
        for _, a, b in copies:
            x, y = of[a], of[b]
            if x != y and not any(clash(a, b) for a in members[x] for b in members[y]):
                for n in members[y]:
                    of[n] = x
                members[x] += members.pop(y)
        return {n: 32 * k for k, x in enumerate(members) for n in members[x]}


def placed(lines):
    """The lines with those values in the frame, how many bytes the frame has, and the constants of the table"""
    walk = Walk(lines)
    wide, steps = sum(len(walk.sets.get(n, [])) for n in walk.kind), sum(m is not None and not line.startswith('let mut ') for line, m in zip(lines, walk.made))
    if walk.most(-1, len(lines)) <= KEEP or wide < steps * SHARE:
        return lines, 0, []
    plan = walk.run()
    place = walk.places()
    named = {n for _, become in plan for n, r in become.items() if r == n}  # read as registers somewhere
    wanted = sorted({n for loads, become in plan for n in [n for n, _ in loads] + [n for n, r in become.items() if not r] if n[0] == 'k'})
    rows = sorted({words(n) for n in wanted})
    table = {n: 32 * rows.index(words(n)) for n in wanted}
    at = lambda n: f'ld::<{walk.kind[n]}>(table.wrapping_add({table[n]}u64))' if n[0] == 'k' else f'ld::<{walk.kind[n]}>(hold.wrapping_add({place[n]}u64))'
    out = []
    for line, m, (loads, become) in zip(walk.lines, walk.made, plan):
        out += [f'let {name}: {walk.kind[n]} = {at(n)};' for n, name in loads]
        head, text = (line[:m.end()], line[m.end():]) if m else ('', line)
        if (one := COPY.match(line)) and one[1] in place and place[one[1]] == place.get(one[2]) and one[1] not in named:
            continue
        two = TWO.match(text)
        if two and two[2] in '+*&|^' and become.get(two[1], 0) is None and become.get(two[3], 0) is not None:
            text = f'({two[3]} {two[2]} {two[1]});'
        out.append(head + NAME.sub(lambda n: (become[n[0]] or at(n[0])) if n[0] in become else literal(n[0]) if n[0][0] == 'k' else n[0], text))
        if m and m[1] in place and not line.startswith('let mut '):
            out.append(f'st::<{walk.kind[m[1]]}>(hold.wrapping_add({place[m[1]]}u64), {m[1]});')
    return out, 32 * (max(place.values()) // 32 + 1) if place else 0, [x for row in rows for x in row]
