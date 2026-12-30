#!/usr/bin/env python3
"""dice.py FILES   finds calls in which two arguments throw the same dice, as in turn(up, dice(), dice()).

C++ leaves open which argument is worked out first. g++, which builds the scene, goes from right to left, and clang, from which all
translations come, from left to right: other grass grows there. Write each throw as a named value before the call, the rightmost first.
Dice are the types with a next() or an operator()() that takes nothing and changes them, and a lambda that throws dice is dice too.
Reads the text only. A throw inside another function is not seen; ports/ftlc/order.cpp sees those, but also many calls that do no harm.
"""
import re, sys

TYPE = re.compile(r'\b(?:struct|class)\s+(\w+)\s*(?:final\s*)?\{')
THROW = re.compile(r'\b(?:operator\(\)|next)\s*\(\s*\)\s*(?:noexcept\s*)?\{')
LAMBDA = re.compile(r'\bauto\s+(\w+)\s*=\s*\[[^\]]*\]\s*(?:\(\s*\))?\s*(?:mutable\s*)?(?:->\s*\w+\s*)?\{')


def plain(text):
    """The same text with comments and strings blank, every character in its place."""
    blank = lambda m: re.sub(r'[^\n]', ' ', m[0])
    return re.sub(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"', blank, text, flags=re.S)


def body(text, at):
    """From the brace at this place to the one that closes it."""
    depth = 0
    for i in range(at, len(text)):
        depth += (text[i] == '{') - (text[i] == '}')
        if not depth:
            return text[at:i + 1]
    return text[at:]


def types(texts):
    return {m[1] for t in texts for m in TYPE.finditer(t) if THROW.search(body(t, m.end() - 1))}


def twice(text, kinds):
    """(line, call) for each call in which two arguments throw the same dice."""
    names = set(re.findall(rf"\b(?:{'|'.join(sorted(kinds))})\s*&?\s+?&?(\w+)\s*[{{(=;,)]", text)) if kinds else set()
    thrown = lambda part: {m[1] for m in re.finditer(r'\b(\w+)(?:\.next)?\s*\(\s*\)', part)} & names
    for m in LAMBDA.finditer(text):
        if thrown(body(text, m.end() - 1)):
            names.add(m[1])
    open_ = []
    for i, c in enumerate(text):
        if c in '([{':
            open_.append((c, i, [i + 1]))
        elif c == ',' and open_:
            open_[-1][2].append(i + 1)
        elif c in ')]}' and open_:
            kind, start, cuts = open_.pop()
            if kind != '(' or len(cuts) < 2 or not re.search(r'[\w>)\]]\s*$', text[max(0, start - 9):start]):
                continue
            seen = set()
            for a, b in zip(cuts, [*cuts[1:], i + 1]):
                now = thrown(re.sub(r'\[[&=][^\]]*\]\s*\(.*', '', text[a:b - 1], flags=re.S))  # making a lambda throws nothing
                if now & seen:
                    yield text.count('\n', 0, start) + 1, ' '.join(text[start:i + 1].split())
                    break
                seen |= now


def find(paths):
    """'file:line: call' for all of them. The dice of one file are known in the others."""
    texts = {}
    for p in sorted(paths):
        with open(p, encoding='utf-8', errors='replace') as f:
            texts[p] = plain(f.read())
    kinds = types(texts.values())
    return [f'{p}:{line}: {call[:160]}' for p, t in texts.items() for line, call in twice(t, kinds)]


if __name__ == '__main__':
    print('\n'.join(find(sys.argv[1:])))
