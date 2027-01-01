#pragma once

// Coordinates in a table with a sample at each end of each interval.
// Misses can share a packet with real hits. Clamp before the integer
// conversion so neither a gather nor a scalar fast path sees a miss
// as an address. The second operand of max is the result for NaN.
namespace peri {
struct TableCell {
    F start, fraction;
    template<int Cells> static inline TableCell at(F x) {
        static_assert(Cells>0 && Cells<=(1<<24));
        const F here=lo(hi(x,0.f),float(Cells));
        const F first=lo(floorF(here),float(Cells-1));
        return {first,here-first};
    }
};
}
