// The way between C++ and Rattle: gives each part of the program the table of its data before any of the game's code runs.
#include <cstdint>
#define X(base) extern "C" void* pxa##base(); extern "C" void pxs##base(std::uint64_t);
#include "bases.inc"
#undef X
__attribute__((constructor(101))) static void start() {
#define X(base) pxs##base(reinterpret_cast<std::uint64_t>(pxa##base()));
#include "bases.inc"
}
