#!/usr/bin/env python3
"""test_shorter.py [COUNT]   random programs with masks, numbers of 16 bits, gathers and memory give the same with and without shorter.py"""
import random, re, sys

import shorter


class Lanes(tuple):
    """8 lanes: whole numbers, or true and false"""
    def both(f):
        return lambda a, b: Lanes(map(f, a, b if isinstance(b, tuple) else (b,) * len(a)))
    __and__, __or__, __xor__ = both(lambda x, y: x & y), both(lambda x, y: x | y), both(lambda x, y: x ^ y)
    __add__, __lshift__ = both(lambda x, y: x + y & (1 << 64) - 1), both(lambda x, y: x << y & (1 << 64) - 1)
    bits = lambda a: sum(bool(x) << i for i, x in enumerate(a))
    off = lambda a: Lanes(not x for x in a)


def program(g):
    """Lines as write.py makes them: comparisons, their 16 bits, sums of those, masks from them, places in memory, in blocks and loops"""
    out, count = [], 0

    def name():
        nonlocal count
        count += 1
        return f'r{count}'

    changing = set()

    def block(bits, vectors, depth, starts=('room', 'r9001')):
        bits, vectors, starts = list(bits), list(vectors), list(starts)

        def place():
            return g.choice(starts[-g.choice([2, 99]):]) + f'.wrapping_add({4 * g.randint(0, 20)}u64)' * g.randint(0, 2)
        for _ in range(g.randint(2, 12)):
            x, n = g.random(), name()
            if g.random() < .4:
                half = g.choice('ab')
                if x < .1:
                    out.append(f'let {n}: u64 = {place()};')
                    starts.append(n)
                elif x < .2:
                    out.append(f'let mut {n}: u64 = {place()};')
                    starts.append(n)
                    changing.add(n)
                elif x < .25 and changing & set(starts):  # a place that stays where it was, while its start moves on
                    m, k = g.choice(sorted(changing & set(starts))), [4 * g.randint(0, 9) for _ in range(3)]
                    out.append(f'let {n}: u64 = {m}.wrapping_add({k[0]}u64);')
                    out.append(f'st::<Simd<u32, 8>>({n}, {g.choice(vectors)}b);')
                    out.append(f'{m} = {m}.wrapping_add({k[1]}u64);')
                    out.append(f'st::<Simd<u32, 8>>({m}.wrapping_add({k[2]}u64), {g.choice(vectors)}{half});')
                elif x < .3 and changing & set(starts):
                    out.append(f'{g.choice(sorted(changing & set(starts)))} = {place()};')
                elif x < .6:
                    out.extend(f'let {n}{h}: Simd<u32, 8> = ld::<Simd<u32, 8>>({place()});' for h in 'ab')
                    vectors.append(n)
                elif x < .8:
                    out.append(f'st::<Simd<u32, 8>>({place()}, {g.choice(vectors)}{half});')
                elif x < .9:
                    out.extend(f'let mut {n}{h}: Simd<u32, 8> = {g.choice(vectors)}{h};' for h in 'ab')
                    vectors.append(n)
                    changing.add(n)
                elif changing & set(vectors):
                    out.append(f'{g.choice(sorted(changing & set(vectors)))}{half} = ({g.choice(vectors)}{half} ^ {g.choice(vectors)}{half});')
            elif x < .25:
                for h in 'ab':
                    out.append(f'let {n}{h}: Mask<i32, 8> = less({g.choice(vectors)}{h}, {g.choice(vectors)}{h});')
                m = name()
                out.append(f'let {m}: u16 = (({n}a.to_bitmask() | ({n}b.to_bitmask() << 8u32)) as u16);')
                bits.append(m)
            elif x < .5 and bits:
                out.append(f'let {n}: u16 = ({g.choice(bits)} {g.choice("&|^")} {g.choice(bits)});' if g.random() < .7 else f'let {n}: u16 = ({g.choice(bits)} ^ 65535u16);')
                bits.append(n)
            elif x < .55 and bits:
                out.append(f'let mut {n}: u16 = {g.choice(bits)};')
                bits.append(n)
                changing.add(n)
            elif x < .62 and changing & set(bits):
                n = g.choice(sorted(changing & set(bits)))
                out.append(f'{n} = ({g.choice([n, g.choice(bits)])} {g.choice("&|^")} {g.choice(bits)});')
            elif x < .85 and bits:
                out.append(f'let t{n[1:]}_0: Mask<i32, 16> = Mask::<i32, 16>::from_bitmask({g.choice(bits)} as u64);')
                m = name()
                for h, half in ('a', 'lo'), ('b', 'hi'):
                    out.append(f'let {n}{h}: Mask<i32, 8> = bc::<_, Mask<i32, 8>>({half}(t{n[1:]}_0.to_simd()));')
                    out.append(f'let {m}{h}: Simd<u32, 8> = blend::<_, _, 32>({n}{h}, {g.choice(vectors)}{h}, {g.choice(vectors)}{h});')
                vectors.append(m)
            elif x < .95:
                k, v, on = [name() for _ in range(5)], g.choice(vectors), None
                for h, half in ('a', 'lo'), ('b', 'hi'):
                    on = k[4]
                    if h == 'a':
                        out.append(f'let t{on[1:]}_0: Mask<i32, 16> = Mask::<i32, 16>::from_bitmask({g.choice(bits or ["77u16"])} as u64);')
                    out.append(f'let {on}{h}: Mask<i32, 8> = bc::<_, Mask<i32, 8>>({half}(t{on[1:]}_0.to_simd()));')
                if changing & set(bits) and g.random() < .3:
                    n = g.choice(sorted(changing & set(bits)))
                    out.append(f'{n} = ({n} ^ {g.choice(bits)});')
                    n = name()
                start, far, size = g.choice(starts), 4 * g.randint(0, 5), g.randint(0, 4)

                def between(h):
                    """What may stand between a gather and its neighbour in the table"""
                    for _ in range(g.randint(0, 2)):
                        y, c = g.random(), sorted(changing & {*bits, *starts}) + sorted(f'{x}{j}' for x in changing & set(vectors) for j in 'ab')
                        if y < .2:
                            out.append(f'st::<Simd<u32, 8>>({place()}, {g.choice(vectors)}{h});')
                        elif y < .6 and c:
                            c = g.choice(c)
                            out.append(f'{c} = {c}.wrapping_add(4u64);' if c in starts else f'{c} = ({c} ^ {g.choice(vectors) + h if c[-1] in "ab" else g.choice(bits)});')
                        elif y < .7:
                            out.append(f'see({g.choice(vectors)}{h});')
                zero = 'sp::<u32, 8>(0u32)'
                for h in 'ab':
                    out.append(f'let {k[0]}{h}: Simd<u64, 8> = bc::<_, Simd<u64, 8>>(bc::<_, Simd<i32, 8>>({v}{h}).cast::<i64>());')
                    out.append(f'let {k[1]}{h}: Simd<u64, 8> = sp::<u64, 8>({start}.wrapping_add({far}u64));')
                    out.append(f'let {k[2]}{h}: Simd<u64, 8> = ({k[0]}{h} << sp({size}u64));')
                    out.append(f'let {k[3]}{h}: Simd<u64, 8> = ({k[1]}{h} + {k[2]}{h});' if g.random() < .5 else f'let {k[3]}{h}: Simd<u64, 8> = ({k[2]}{h} + {k[1]}{h});')
                    if v in changing and g.random() < .3:
                        out.append(f'{v}{h} = ({v}{h} ^ {g.choice(vectors)}{h});')
                    out.append(f'let {n}{h}: Simd<u32, 8> = gatherm::<u32, 8>({k[3]}{h}, {on}{h}.to_bitmask(), {zero if g.random() < .6 else g.choice(vectors) + h});')
                    if g.random() < .2:
                        out.append(f'see({k[3]}{h});')
                    if g.random() < .6:
                        between(h)
                        m, w, q = name(), name(), name()
                        out.append(f'let {m}{h}: Simd<u64, 8> = sp::<u64, 8>({start}.wrapping_add({max(0, far + g.choice([4, -4, 8]))}u64));')
                        out.append(f'let {q}{h}: Simd<u64, 8> = ({m}{h} + {k[2]}{h});')
                        out.append(f'let {w}{h}: Simd<u32, 8> = gatherm::<u32, 8>({q}{h}, {on}{h}.to_bitmask(), {zero});')
                        out.append(f'see({w}{h});')
                if g.random() < .5:  # the same without masks
                    for h in 'ab':
                        for _ in range(g.randint(1, 3)):
                            head = f'let {name()}{h}: Simd<u32, 8> = '
                            if changing & set(vectors) and g.random() < .4:
                                head = f'{g.choice(sorted(changing & set(vectors)))}{h} = '
                            out.append(f'{head}bc::<_, Simd<u32, 8>>(gather32({start}.wrapping_add({4 * g.randint(0, 3)}u64), {v}{h}, {1 << size}u64));')
                            m = out[-1].split(' = ')[0].replace('let ', '').split(':')[0]
                            between(h)
                            out.append(f'see({m});')
                vectors.append(n)
            elif bits:
                out.append(f'see({g.choice(bits)});')
            if depth and g.random() < .15:
                out.append(g.choice([f'if {g.choice(["true", "false"])} {{', "'b1: {", "'b2: loop {", "'b2: loop {"]))
                block(bits, vectors, depth - 1, starts)
                if out[-1][0] != "'" and g.random() < .5 and any(l.startswith('if ') for l in out[-1:]):
                    out.append('} else {')
                out.append('}')
        out.append(f'see({vectors[-1]}a);')
    block([], ['in0', 'in1', 'in2'], 3)
    return out


def run(lines, seed):
    """What the program shows"""
    g, seen = random.Random(seed), []
    known = dict(bc=lambda v: v, less=lambda a, b: Lanes(map(int.__lt__, a, b)), lo=lambda t: Lanes(t[:8]), hi=lambda t: Lanes(t[8:]), blend=lambda m, a, b: Lanes(y if on else n for on, y, n in zip(m, a, b)),
                 on8=lambda n: Lanes(bool(n >> i & 1) for i in range(8)), on16=lambda n: Lanes(bool(n >> i & 1) for i in range(16)), sp=lambda x: Lanes([x] * 8), see=seen.append,
                 long=lambda v: Lanes((x ^ 1 << 31) - (1 << 31) & (1 << 64) - 1 for x in v))
    at = lambda p: (p * 2654435761 >> 7) & 0xffffffff
    words = {}
    read = lambda p: words.get(p, at(p))
    known['ld'] = lambda p: Lanes(read(p + 4 * i) for i in range(8))
    known['st'] = lambda p, v: words.update((p + 4 * i, x) for i, x in enumerate(v))
    known.update(room=4000, r9001=4032)
    known['gatherm'] = lambda p, on, other: Lanes(read(x) if on >> i & 1 else other[i] for i, x in enumerate(p))
    there = lambda p, x, size: p + ((x ^ 1 << 31) - (1 << 31)) * size & (1 << 64) - 1
    known['gather32'] = lambda p, v, size: Lanes(read(there(p, x, size)) for x in v)
    known['gatherm32'] = lambda p, v, size, m, on, other: Lanes(read(there(p, x, size)) if on >> i & 1 else other[i] for i, x in enumerate(v)) if m.bits() == on & 255 else 'mask and number differ'
    known['gatherz32'] = lambda p, v, size, m, on: known['gatherm32'](p, v, size, m, on, (0,) * 8)
    for f in 'gather32', 'gatherz32':
        known[f + 'x2'] = lambda p, *more, f=f: (known[f](p, *more), known[f](p + 4, *more))
    for i in range(3):
        for h in 'ab':
            known[f'in{i}{h}'] = Lanes(g.choice([0, 1, 5, 1 << 31, g.getrandbits(32)]) for _ in range(8))
    text, depth = [], 0
    for line in lines:
        depth -= line[0] == '}'
        if line[-1] == '{':
            line = 'if 0:' if line == 'if false {' else 'else:' if line == '} else {' else 'for _ in range(3):' if 'loop' in line else 'if 1:'
        elif line == '}':
            continue
        else:
            line = re.sub(r'bc::<_, Simd<u64, 8>>\(bc::<_, Simd<i32, 8>>\((\w+)\)\.cast::<i64>\(\)\)', r'long(\1)', line)
            line = line.replace('.wrapping_add', '+').replace('bc::<_, Mask<i32, 8>>', '').replace('Mask::<i32, 16>::from_bitmask', 'on16').replace('.to_simd()', '').replace('.to_bitmask()', '.bits()')
            line = re.sub(r'::<[^(]*>(?=\()|\blet (mut )?|: [A-Z(][^=]*(?= = )|: u(?:16|64)| as u\d+|(?<=\d)u(16|32|64)\b', '', line)
            line = re.sub(r'!(\w+)', r'\1.off()', line).rstrip(';')
            line = re.sub(r'\b(p\d+)\.(\d)', r'\1[\2]', line)
        text.append(' ' * depth + line)
        depth += line[-1] == ':'
    exec('\n'.join(text), known)
    return seen, words


if __name__ == '__main__':
    count, fewer, pairs = int(sys.argv[1]) if len(sys.argv) > 1 else 1000, [0, 0], 0
    for k in range(count):
        g = random.Random(k)
        shorter.NEAR = g.choice([0, 3, 10, 40])
        before = program(g)
        after = [shorter.shorter(before)]
        for i, l in enumerate((before, after[0])):
            fewer[i] += sum('from_bitmask' in x or 'gatherm::' in x for x in l)
        pairs += sum('x2(' in x for x in after[0])
        for seed in range(3):
            for l in after:
                if run(before, seed) != run(l, seed):
                    sys.exit(f'program {k} gives something else with {shorter.NEAR}, way {after.index(l)}:\n' + '\n'.join(before) + '\n-----\n' + '\n'.join(l))
    print(f'{count} programs give the same; masks from bits and gathers by long numbers: {fewer[0]}, after it {fewer[1]}; gathers read two at once: {pairs}')
