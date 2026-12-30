// The way between C++ and Rattle: gives each part of the program the addresses of its data and of the C functions that it
// calls, before any of the game's code runs.
#include <cstdint>
using Word = std::uint64_t;
asm(".section .rodata\n.balign 8\nplaces: .incbin \"places.bin\"\n.previous");
struct Place { std::uint32_t from, to; };
extern const Place places[] asm("places");
#define B(base) extern "C" Word* pxa##base(); extern "C" void pxs##base(Word*);
#define U(unit) extern "C" Word* pxt_##unit();
#define D(unit, base, first, count)
#define S(unit, name, to) extern "C" void name();
#define O(unit, name, to) extern "C" Word name();
#include "start.inc"
#undef B
#undef U
#undef D
#undef S
#undef O
#define B(base)
#define U(unit)
#define D(unit, base, first, count)
#define S(unit, name, to) {pxt_##unit, name, to},
#define O(unit, name, to)
static const struct { Word* (*table)(); void (*from)(); Word to; } functions[] = {
#include "start.inc"
{}};
#undef B
#undef D
#undef S
#undef O
#define B(base) pxs##base(pxa##base());
#define D(unit, base, first, count) for (unsigned k = first; k < first + count; ++k) pxt_##unit()[places[k].to] = pxa##base()[places[k].from];
#define S(unit, name, to)
#define O(unit, name, to) pxt_##unit()[to] = name() - px_thread();
extern "C" Word px_thread() { return reinterpret_cast<Word>(__builtin_thread_pointer()); }
__attribute__((constructor(101))) static void start() {
#include "start.inc"
    for (const auto* f = functions; f->table; ++f) f->table()[f->to] = reinterpret_cast<Word>(f->from);
}
