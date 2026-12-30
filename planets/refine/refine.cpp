// First version: carries every value down smoothly and keeps the average of each parent cell. It adds no detail yet.
#include "refine.hpp"
#include "craters.hpp"
namespace cw {
namespace {
constexpr int HALF = SIDE / 2 + 4, FROM = 2;  // parent cells used: the quarter, its border of 4, and 2 more on each side
bool whole(L l) { return l == L::rock || l == L::plant || l == L::cause || l == L::cause2 || l == L::crack_direction; }
void smooth_up(const std::vector<float>& p, std::vector<float>& c) {  // quadratic spline, one parent cell of reach
  for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) {
    int px = x / 2 + FROM, py = y / 2 + FROM, sx = x & 1 ? 1 : -1, sy = y & 1 ? HALF : -HALF, i = py * HALF + px;
    c[y * SIDE + x] = (9 * p[i] + 3 * (p[i + sx] + p[i + sy]) + p[i + sx + sy]) * 0.0625f;
  }
}
}  // namespace
Tile refine(const Tile& parent, int qx, int qy) {
  Tile child;
  child.id = {parent.id.planet, parent.id.face, uint8_t(parent.id.level + 1), parent.id.x * 2 + qx, parent.id.y * 2 + qy};
  int x0 = BORDER - BORDER / 2 + qx * CELLS / 2 - FROM, y0 = BORDER - BORDER / 2 + qy * CELLS / 2 - FROM;  // place of [0] in the parent, border included
  std::vector<float> p(HALF * HALF), c(AREA);
  for (L l : parent.layers()) {
    if (whole(l)) {
      const uint8_t* from = parent.raw<uint8_t>(l); uint8_t* to = child.raw<uint8_t>(l);
      for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) to[y * SIDE + x] = from[(y0 + FROM + y / 2) * SIDE + x0 + FROM + x / 2];
      continue;
    }
    if (l == L::ground) child.base = parent.base;
    for (int y = 0; y < HALF; y++) for (int x = 0; x < HALF; x++) p[y * HALF + x] = float(parent.get(l, (y0 + y) * SIDE + x0 + x));
    smooth_up(p, c);
    for (int y = 0; y < SIDE; y += 2) for (int x = 0; x < SIDE; x += 2) {  // give each group of four its parent's average back
      int i = y * SIDE + x;
      float miss = p[(y / 2 + FROM) * HALF + x / 2 + FROM] - (c[i] + c[i + 1] + c[i + SIDE] + c[i + SIDE + 1]) * 0.25f;
      c[i] += miss, c[i + 1] += miss, c[i + SIDE] += miss, c[i + SIDE + 1] += miss;
    }
    bool amount = info(l).offset == 0 && info(l).type != Stored::i8 && l != L::ground && l != L::flow_e && l != L::flow_n && l != L::bed_height;
    for (int i = 0; i < AREA; i++) child.set(l, i, amount && c[i] < 0 ? 0 : c[i]);
  }
  if (child.id.planet == CINDER) craters(parent, qx, qy, child);
  return child;
}
}  // namespace cw
