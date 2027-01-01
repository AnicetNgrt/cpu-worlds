// g++ -std=c++20 -O2 -fno-access-control game/test/bearings.cpp -o /tmp/bearings && /tmp/bearings
// Exercise the actual dealer without opening a socket or starting the dealer's threads.
#ifdef NDEBUG
#error Enable assertions for this test
#endif
#include "../stream/deal.hpp"
#include <cassert>
#include <limits>

using deal::Dealer;

int main() {
  Dealer::Shot s{};
  auto &v = s.view;
  Camera c{};
  c.w = v.w = 1920;
  c.h = v.h = 1080;
  c.tanHalf = .25f;
  c.nearBody = 0;
  c.nearEye[1] = 10.001;
  c.forward = {.8f, -.6f, 0};
  for (int y = 0; y < c.h; y += 64) for (int x = 0; x < c.w; x += 128) {
    auto &p = s.pieces.emplace_back();
    p.x = x; p.y = y; p.w = 128; p.h = std::min(c.h - y, 64);
  }
  // The world may precede the camera by any number of bytes.
  auto order = [&](const Camera &eye) {
    v.state.resize(17 + sizeof(Camera));
    std::memcpy(v.state.data() + 17, &eye, sizeof eye);
    return Dealer::bearings(s);
  };
  assert(Dealer::bearings(s).empty());
  for (int i = 0; i < 360; ++i) {
    double angle = .017453292519943295 * i;
    float a = std::cos(angle), b = std::sin(angle);
    c.right = {.6f * b, .8f * b, a};
    c.up = {.6f * a, .8f * a, -b};
    const auto visit = order(c);
    assert(visit.size() == s.pieces.size());
    assert(std::is_sorted(visit.begin(), visit.end()));
    std::set<size_t> seen;
    for (auto [radians, k] : visit) {
      assert(seen.insert(k).second);
      const auto &p = s.pieces.at(k);
      assert(p.x == (k % 15) * 128 && p.y == (k / 15) * 64);
      // The local horizon is the xz plane. Independently project the ray through the centre.
      const double u = (2. * p.x + p.w - v.w) * c.tanHalf / v.h;
      const double t = (v.h - 2. * p.y - p.h) * c.tanHalf / v.h;
      const double x = c.forward.x + u * c.right.x + t * c.up.x;
      const double z = c.forward.z + u * c.right.z + t * c.up.z;
      assert(std::abs(radians - std::atan2(-z, x)) < 1e-12);
    }
  }
  auto fallback = [&](auto change) { Camera other = c; change(other); assert(order(other).empty()); };
  fallback([](Camera &q) { q.tanHalf = .5f; });
  fallback([](Camera &q) { q.nearBody = 4; });
  fallback([](Camera &q) { q.nearEye[1] = 11; });
  fallback([](Camera &q) { q.nearEye[1] = 0; });
  fallback([](Camera &q) { q.w -= 16; });
  fallback([](Camera &q) { q.forward = {0, -1, 0}; });
  fallback([](Camera &q) { q.forward = {.1f, -.995f, 0}; q.up = {.995f, .1f, 0}; });
  fallback([](Camera &q) { q.tanHalf = std::numeric_limits<float>::quiet_NaN(); });
  fallback([](Camera &q) { q.right.z = std::numeric_limits<float>::infinity(); });
  v.state.resize(sizeof(Camera) - 1);
  assert(Dealer::bearings(s).empty());
  std::puts("360 rolls and 11 fallback cases passed");
}
