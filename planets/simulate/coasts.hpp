// The law of the coasts: what sea, tide, rivers and rock make of every shore of a world. Rules and sources: rules/pelagos.md, "Every shore of a world".
#pragma once
#include "../world/piece.hpp"
namespace cw {
// In: ground; wind_e, wind_n, wind_turn; hardness and discharge where they are there. Out: wave_height, wave_period, tide, shore, wash, beach, cliff.
// It moves no ground: on cells wider than a beach these causes are all that can be known, and the drawing makes beach, bars and cliff from them (refine/shore.hpp).
// Reach: waves that come from outside the window are taken from the coarser level, or grow anew at its edge if there is none. Give 1,000 km there, and 100 km where a coarser level has them.
void coasts(Piece& p, const Facts& f);
}  // namespace cw
