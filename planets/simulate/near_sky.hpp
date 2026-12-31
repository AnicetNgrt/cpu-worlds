// The clouds near a player, one file for all of Pelagos: some simulated tiles of cloud (sky_tile.hpp) and a map that says which stands where.
// Written by near_sky.cpp, read by game/scene/render/near-sky.hpp. The map is made from the same weather bytes as the clouds seen from space.
#pragma once
#include <cstdint>
namespace cw {
constexpr int EDGE = 26;
struct NearKind {
  int32_t n = 0, m = 0, levels = 0, span = 1;      // cells along a side and up; the same tile in wider and wider cells; how many weather cells wide it is
  float wide = 0, step = 0, floor = 0, most = 0;   // m; floor: of the tile over the base of its clouds; most: light lost per metre at 127, rain a hundredth of it
  float cover = 0, high = 0; int32_t N = 0, M = 0; // share of the sky under cloud; m from the base to the tops; cells of light along a side and up
  int64_t bricks[6] = {}, cells[6] = {}, light = 0, columns = 0;  // where they start in the file
  uint8_t need[256] = {};                          // for each cover that a look from above finds, 255 all of it: how many of the tile's clouds must stand, 127.5 as many as it has, at twice that they have grown as far as they can
};
// bricks: (n / 8)^2 x (m / 8) int32: number of its brick, or below 0 how many bricks away the nearest cloud is. A brick that is almost cloud (above -EDGE) counts as cloud, so that clouds may grow a little.
// cells: 9 x 9 x 9 cells to a brick, the last of each row belongs to the next one; two signed bytes each, cloud and rain: loss = most (v / 127)^2, below 0 clear air.
// light: N x N x M cells of SkyTile::LIGHTS bytes. columns: N x N x 4 bytes: way to the middle of its cloud (two signed bytes, in cells of light), rank of the cloud: it stands where its rank is below the cover, how high its cloud reaches (255: `high`).
// eddies: EDDY^3 signed bytes that repeat in every direction, mean 0, spread 40: the smallest whirls of a simulated cloud, for shapes finer than the cells.
constexpr int EDDY = 128;
struct NearHead { char magic[8] = {'C', 'W', 'N', 'E', 'A', 'R', '0', '5'}; int32_t kinds = 0, weather = 0; int64_t map = 0, bytes = 0; double time = 0; NearKind kind[16]; int64_t eddies = 0; };
// The map: 6 faces of weather x weather cells, 12 bytes each.
struct NearPlace { uint8_t kind, cover, base, turn; uint8_t high_cover, high_base, stretch, high_thick; int8_t wind[4]; };  // kind: low deck | high deck << 4, 15 for none; cover: 255 all of the ground, seen from above; base: 40 m and 80 m; turn: 16ths of a circle, low | high << 4; stretch: height of the clouds times 64; high_thick: how many times the light loss of its tile the high deck has, 128 once, 32 more is twice; wind: half metres a second, east and north, of the low deck, then of the high one
}  // namespace cw
