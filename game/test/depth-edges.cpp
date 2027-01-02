// c++ -std=c++20 -O2 -march=x86-64-v4 -pthread game/test/depth-edges.cpp -lx264 -ljpeg -o /tmp/edges && /tmp/edges
#ifdef NDEBUG
#error This test requires assertions
#endif
#include "../stream/join.hpp"
#include <cassert>
#include <future>
#include <numeric>

using namespace depth_edges;

static uint32_t word(const Bytes &b, size_t k) {
  uint32_t n;
  assert(k + 4 <= b.size());
  std::memcpy(&n, b.data() + k, 4);
  return n;
}

// Four pieces arrive out of order with most of the nearest edges in one.
// Include a duplicate, ties at the cutoff and an off-center depth minimum.
static void check(unsigned side, unsigned percent, bool jpeg) {
  const unsigned area = side * side, w = 48 * side, h = 24 * side, cells = w * h / area;
  std::promise<Bytes> got;
  join::Player player(1, [&](const Bytes &b) { got.set_value(b); });
  join::Head head{};
  head.picture = 71, head.w = 2*w, head.h = 2*h, head.left = jpeg, head.top = percent;
  head.quality = jpeg ? 92 : 100;
  player.begin(head, join::Clock::now());
  head.w = w, head.h = h, head.left = head.top = 0;
  std::vector<std::pair<float, uint32_t>> expected;
  for (unsigned piece : {3, 0, 2, 1}) {
    head.x = (piece & 1) * w, head.y = (piece >> 1) * h;
    std::vector<float> depth(w*h, 100.f);
    for (unsigned i = 0; i < cells; ++i) {
      const unsigned x = i % 48, y = i / 48;
      const unsigned pixel = (head.y / side + y) * 96 + head.x / side + x;
      const unsigned at = (y * w + x) * side;
      if (side == 3) depth[at + w + 1] = .5f; // the center is never sampled
      if (i % 11 == 0) continue;
      if (i % 7 == 0) { depth[at] = 99.99f; continue; }
      const float z = 1.f + piece * 10 + (i % 5);
      const unsigned index = i % area;
      if (side == 3 && index == 4) continue;
      depth[at + index / side * w + index % side] = z;
      if (percent) expected.emplace_back(z, pixel * area + index);
    }
    Bytes body, planes(w*h*3/2, 97);
    strip::write(body, planes.data(), w, h);
    if (percent) write(body, depth.data(), head.x, head.y, w, h, 2*w, 2*h, .1f, side);
    strip::light(body, {12, 34});
    assert(player.put(head, body));
    if (piece == 3) assert(player.put(head, body));
  }
  auto result = got.get_future();
  assert(result.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
  const Bytes b = result.get();
  join::Coded c;
  std::memcpy(&c, b.data(), sizeof c);
  assert(c.size + 4 == b.size() && c.picture == 71);
  const size_t prefix = sizeof c + c.config;
  assert(prefix + c.light < b.size());
  const size_t take = (expected.size() * percent + 99) / 100;
  const size_t selected = percent ? 4 * (take + 1) : 0;
  assert(c.light == selected + (jpeg ? 0 : 24));
  if (jpeg) assert(b[prefix + selected] == 0xff && b[prefix + selected + 1] == 0xd8);
  else assert(c.config && word(b, prefix + selected) == 2);
  if (!percent) return;
  assert(word(b, prefix) == expected.size());
  std::sort(expected.begin(), expected.end());
  std::vector<uint32_t> a, wanted;
  for (size_t i = 0; i < take; ++i) {
    a.push_back(word(b, prefix + 4 + i * 4));
    wanted.push_back(expected[i].second);
  }
  std::sort(a.begin(), a.end());
  std::sort(wanted.begin(), wanted.end());
  assert(a == wanted);
}

int main() {
  for (unsigned side : {2, 3, 4}) for (unsigned percent : {0, 1, 10, 73, 100})
    for (bool jpeg : {false, true}) check(side, percent, jpeg);
  std::vector<Edge> edges;
  size_t at = 0;
  assert(!read({1, 0, 0, 0}, at, 1, edges));
  assert(!read(Bytes(3), at, 1, edges));
  assert(!read({1,0,0,0,0,0,0,0,0,0,0,0}, at, 0, edges));
  Bytes b;
  select(b, edges, 10);
  assert(b.size() == 4 && word(b, 0) == 0);
  puts("All 30 sample grids, edge cutoffs and codecs agree with a full-frame sort.");
}
