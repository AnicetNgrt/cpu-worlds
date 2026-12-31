// The way between C++ and Rattle: gives each part of the program the addresses of its data and of the C functions that it
// calls, before any of the game's code runs. All of it is data, since g++ takes minutes for a function with a line per address.
#include <cstdint>
using Word = std::uint64_t;
asm(".section .rodata\n.balign 8\nplaces: .incbin \"places.bin\"\n.previous");
struct Place { std::uint32_t from, to; };
extern const Place places[] asm("places");
extern "C" Word px_thread() { return reinterpret_cast<Word>(__builtin_thread_pointer()); }

#define B(base) extern "C" Word* pxa##base();
#define F(name) extern "C" void name();
#define O(name) extern "C" Word name();
#define U(part) extern "C" Word* pxt_##part();
#define D(part, table, first, count)
#include "start.inc"
#undef B
#undef F
#undef O
#undef U
#undef D

#define B(base)
#define U(part)
#define D(part, table, first, count)
#define O(name)
#define F(name) name,
static void (*const functions[])() = {
#include "start.inc"
};
#undef F
#undef O
#define F(name)
#define O(name) name,
static Word (*const variables[])() = {  // of a thread
#include "start.inc"
};
static Word distances[sizeof variables / sizeof *variables];
static Word* pxa_functions() { return reinterpret_cast<Word*>(const_cast<void (**)()>(functions)); }
static Word* pxa_distances() { return distances; }
#undef O
#undef D
#define O(name)
#define D(part, table, first, count) {pxt_##part, pxa##table, first, count},
static const struct { Word* (*to)(); Word* (*from)(); unsigned first, count; } rows[] = {
#include "start.inc"
};

__attribute__((constructor(101))) static void start() {
    for (unsigned i = 0; i < sizeof variables / sizeof *variables; ++i) distances[i] = variables[i]() - px_thread();
    for (const auto& r : rows) {
        Word *to = r.to(), *from = r.from();
        for (const Place* p = places + r.first; p < places + r.first + r.count; ++p) to[p->to] = from[p->from];
    }
}
