#!/usr/bin/env python3
"""test_registers.py [COUNT]   random programs with loops, branches and copies give the same with and without registers.py"""
import random, re, sys

import registers

T, P = 'Simd<f32, 8>', (1 << 61) - 1


def program(g):
    """Lines as write.py makes them: variables of the whole function, set in several places, and values of one block"""
    out, outside = [], [f'r{i}a' for i in range(g.randint(3, 14))]
    made, labels = len(outside), 0

    def value(known):
        return f'sp::<f32, 8>(f32::from_bits({g.randint(1, 6)}u32))' if g.random() < .2 or not known else g.choice(known)

    def sum(known):
        x = g.random()
        if x < .7:
            return f'({value(known)} {g.choice("+-*")} {value(known)})'
        return f'mix({value(known)}, {value(known)}, {value(known)})' if x < .85 else f'neg({value(known)})'

    def steps(known, count):
        nonlocal made
        known = list(known)
        for _ in range(count):
            if g.random() < .04:
                out.append(f'@c9@({value(known)});')
            if g.random() < .25:
                v = g.choice(outside)
                out.append(f'{v} = {sum(known) if g.random() < .6 else value(known)};')
                known += [v] * (v not in known)
            else:
                made += 1
                out.append(f'let r{made}a: {T} = {sum(known)};')
                known.append(f'r{made}a')
        return known

    def copies(known, most):
        """What a jump to the next turn of a loop does"""
        from_ = [k for k in known if k in outside]
        for _ in range(g.randint(0, most) if from_ else 0):
            v, w = g.choice(outside), g.choice(from_)
            if v != w:
                out.append(f'{v} = {w};')
                known = known + [v] * (v not in known)
        return known

    def block(known, depth):
        nonlocal labels
        known = steps(known, g.randint(0, 14))
        if depth and g.random() < .8:
            here = [k for k in known if k not in outside]
            if g.random() < .5:
                out.append(f'if test({value(known)}) {{')
                a = block(known, depth - 1)
                out.append('} else {')
                b = block(known, depth - 1)
                out.append('}')
                known = here + [k for k in a if k in b]
            else:
                labels += 1
                label = labels
                out.extend([f"'b{label}: {{", f"'l{label}: loop {{"])
                a = copies(block(known, depth - 1), 4)
                out.append(f'if more({value(a)}) {{')
                copies(a, 3)
                out.extend([f"continue 'l{label};", '} else {', f"break 'b{label};", '}', '}', '}'])
                known = here + a
            known = steps(known, g.randint(0, 10))
        return [k for k in known if k in outside]
    known = [v for v in outside if g.random() < .7]
    out.extend(f'{v} = arg({v[1:-1]});' for v in known)
    out.extend(f'see({v});' for v in block(known, 3))
    return [f'let mut {v}: {T} = zero();' for v in outside] + out


def run(lines, seed, limit):
    """What the program shows, and whether it came to its end. Who reads a variable that has no value yet, fails."""
    values, memory, seen, turns, opened, close = {}, {}, [], 0, [], {}
    for i, line in enumerate(lines):
        for c in line:
            if c == '{':
                opened.append(i)
            elif c == '}':
                close[opened.pop()] = i
    start = {m[1]: i for i, line in enumerate(lines) if (m := re.match(r"('\w+): ", line))}
    known = dict(ld=lambda p: memory[p], const=lambda b: b * 7919, mix=lambda a, b, c: a * 3 + b * 5 + c * 7 + 1, neg=lambda a: -a, arg=lambda k: hash((k, seed)) * 2862933555777941757)

    def give(text):
        text = re.sub(r'sp::<f32, 8>\(f32::from_bits\((\d+)u32\)\)', r'const(\1)', text).replace(f'::<{T}>', '')
        return eval(re.sub(r'(hold|table)\.wrapping_add\((\d+)u64\)', r'("\1", \2)', text), known, values) % P
    i = 0
    for _ in range(limit):
        if i == len(lines):
            return seen, True
        line = lines[i]
        i += 1
        if line.startswith('if '):
            what, text = re.match(r'if (\w+)\((.*)\) \{$', line).groups()
            x = give(text)
            turns += what == 'more'
            if not (x % 5 < 3 and turns < 60 if what == 'more' else x % 2):
                i = close[i - 1] + 1
        elif line == '} else {':
            i = close[i - 1] + 1
        elif line.startswith("continue '"):
            i = start[line[9:-1]] + 1
        elif line.startswith("break '"):
            i = close[start[line[6:-1]]] + 1
        elif line.startswith(('see(', '@c9@(')):
            seen.append(give(line[line.index('('):-1]))
        elif line.startswith('st::'):
            m = re.match(r'st::<.*?>>\((\w+)\.wrapping_add\((\d+)u64\), (.*)\);$', line)
            memory[m[1], int(m[2])] = give(m[3])
        elif line[0] not in "}'" and not line.startswith('let mut '):
            m = re.match(r'(?:let )?(\w+)(?:: [^=]*)? = (.*);$', line)
            values[m[1]] = give(m[2])
    return seen, False


if __name__ == '__main__':
    count, changed = int(sys.argv[1]) if len(sys.argv) > 1 else 1000, 0
    for k in range(count):
        g = random.Random(k)
        registers.KEEP = g.choice([1, 2, 3, 5, 8])
        before = program(g)
        after, size, table = registers.placed(before)
        table = [f'st::<{T}>(table.wrapping_add({4 * i}u64), sp::<f32, 8>(f32::from_bits({table[i]}u32)));' for i in range(0, len(table), 8)]
        changed += size > 0
        for seed in range(3):
            (a, ends), (b, also) = run(before, seed, 3000), run(table + after, seed, 30000)
            if ends and (not also or a != b) or a[:len(b)] != b[:len(a)]:
                sys.exit(f'program {k} gives something else with {registers.KEEP} registers:\n' + '\n'.join(before) + '\n-----\n' + '\n'.join(after))
    print(f'{count} programs give the same, {changed} of them with values in the frame')
