"""FTLC inlines nothing more into a function of 4000 instructions, however small the other is. Small functions and lambdas must therefore ask for it."""
import re

MOST = 400  # characters of a body
MUST = '__attribute__((always_inline)) '
LAMBDA = re.compile(r'\[[&=][^\[\]{}();]*\]\s*(?=\()')
LAMBDA_BODY = re.compile(r'\s*(?:mutable)?\s*(?:->\s*[\w:<>,&* ]+?)?\s*\{')
FUNCTION = re.compile(r'^([ \t]*(?:template ?<[^<>{}]*(?:<[^<>]*>[^<>]*)*> ?)?)(?:static )?inline (?!constexpr|thread_local|static|const bool|namespace)[\w:<>,&* ]+?[ &*](\w+)(?=\()', re.M)
FUNCTION_BODY = re.compile(r'\s*(?:noexcept)?\s*\{')
SKIP = re.compile(r'''//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|(?<![0-9a-fA-F])'(?:\\.|[^'\\])+'|[(){}]''', re.S)  # texts and remarks hold no brackets

def close(text, at):
    """Where the bracket at `at` closes, or -1."""
    a, b, deep = text[at], {'(': ')', '{': '}'}[text[at]], 0
    for m in SKIP.finditer(text, at):
        deep += (m[0] == a) - (m[0] == b)
        if not deep: return m.start()
    return -1

def body(text, at, before):
    """The end of the arguments that open at `at`, and the body behind them if it is small."""
    end = close(text, at)
    m = end > 0 and before.match(text, end + 1)
    if m and 0 < (last := close(text, m.end() - 1)) <= m.end() + MOST: return end + 1, text[m.end():last]
    return end, None

def inline(text):
    put = []
    for m in LAMBDA.finditer(text):
        end, inside = body(text, m.end(), LAMBDA_BODY)
        if inside is not None: put.append((end, ' ' + MUST))
    for m in FUNCTION.finditer(text):
        _, inside = body(text, m.end(), FUNCTION_BODY)
        if inside is not None and 'always_inline' not in m[0] and not re.search(r'\bstatic\b|\basm\b|\b' + m[2] + r'\s*\(', inside): put.append((m.end(1), MUST))
    for at, what in sorted(put, reverse=True): text = text[:at] + what + text[at:]
    return text
