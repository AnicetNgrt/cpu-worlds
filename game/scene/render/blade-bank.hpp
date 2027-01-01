#pragma once

namespace peri::bladeBank {
// Only dimensions live here. Sprays and crowns build their optical
// cells directly from the same growth rules as resolved geometry.
constexpr int side=24,words=side*side*side;
constexpr int kinds=8,variants=8,shoots=kinds*variants;
}
