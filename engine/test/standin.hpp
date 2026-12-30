// A stand-in planet until real planet state arrives: sea, beach, meadow, forest edge, city ground and mountains around the middle of face 0
// of Pelagos, continents elsewhere. Same tiles as contracts/planet-state.md. To be deleted, so nothing may depend on how it is made.
#pragma once
#include <list>
#include <memory>
#include <unordered_map>
#include "../shared/core.hpp"
#include "../shared/simd.hpp"
namespace cw {
struct Tree { V3 at; float height, turn; int kind; };  // foot on the ground, along the local up; kind 0 broad, 1 needle
class Standin {
 public:
  // A tile of any level. Safe from every thread; the result stays valid while it is held.
  std::shared_ptr<const Tile> tile(TileId id) {
    uint64_t key = uint64_t(id.face) << 61 ^ uint64_t(id.level) << 56 ^ uint64_t(id.x) << 28 ^ id.y;
    { std::lock_guard l(m); if (auto i = known.find(key); i != known.end()) { order.splice(order.begin(), order, i->second.second); return i->second.first; } }
    auto t = std::make_shared<Tile>(make(id));
    std::lock_guard l(m); if (auto i = known.find(key); i != known.end()) return i->second.first;
    order.push_front(key); known[key] = {t, order.begin()};
    if (known.size() > 1500) { known.erase(order.back()); order.pop_back(); }
    return t;
  }
  double height(V3 direction) const { float h, w; double y[1] = {direction.y}, z[1] = {direction.z}, x[1] = {direction.x}; ground(x, y, z, 1, 0.24, &h, &w); return h; }  // above the radius, finest detail
  // Trees standing on a tile of level 16 (240 m on Pelagos). Always the same ones.
  std::vector<Tree> trees(TileId id) const {
    std::vector<Tree> r; const int N = 40; if (id.planet != PELAGOS) return r; double n = double(1u << id.level); struct Seed { uint64_t h; V3 d; double f; }; std::vector<Seed> seeds;
    auto part = [](uint64_t h, int k) { return double(h >> (k * 12) & 4095) / 4096; };
    for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) {
      uint64_t h = cw::mix(cw::mix(uint64_t(id.x) * N + i + (uint64_t(id.face) << 60)) ^ (uint64_t(id.y) * N + j));
      V3 d = direction(id.face, 2 * (id.x + (i + 0.1 + 0.8 * part(h, 0)) / N) / n - 1, 2 * (id.y + (j + 0.1 + 0.8 * part(h, 1)) / N) / n - 1);
      double f = forest(d); if (part(h, 2) < f) seeds.push_back({h, d, f});
    }
    for (size_t from = 0; from < seeds.size(); from += 256) {  // heights many at a time
      int count = int(std::min<size_t>(256, seeds.size() - from)); double x[256], y[256], z[256]; float high[SIDE + 16], rough[SIDE + 16]; for (int i = 0; i < count; i++) { V3 d = seeds[from + i].d; x[i] = d.x, y[i] = d.y, z[i] = d.z; } ground(x, y, z, count, 0.24, high, rough);
      for (int i = 0; i < count; i++) {
        auto [h, d, f] = seeds[from + i]; double g = high[i]; if (g < 1.5 || g > 1700) continue;
        int kind = g + 400 * (part(h, 4) - 0.5) > 500 || part(h, 4) > 0.8; r.push_back({d * (RADIUS[PELAGOS] + g - 0.05), float((kind ? 14 : 11) * (0.6 + 0.7 * part(h, 3)) * (0.5 + 0.5 * f)), float(part(h, 4) * 6.2832), kind});
      }
    }
    return r;
  }
  static F3 wind(V3 at, double t) {  // metres per second at 2 m, gusts travel with it
    double e = at.y, n = at.z, g = std::sin(e * 0.021 - t * 0.55 + 1.3 * std::sin(n * 0.013)) * std::sin(n * 0.017 + e * 0.006 - t * 0.23); return {0, float(4 + 2.5 * g), float(1.5 + 1.5 * g)};
  }
 private:
  static double smooth(double a, double b, double x) { x = std::clamp((x - a) / (b - a), 0.0, 1.0); return x * x * (3 - 2 * x); }
  static double shore(double n) { return -400 + 90 * std::sin(n / 310) + 40 * std::sin(n / 97 + 1); }
  static double city(double e, double n) { return smooth(170, 100, std::max(std::fabs(e - 728) - 100, std::fabs(n + 368) - 100)); }
  static double forest(V3 d) {
    double R = RADIUS[PELAGOS], e = d.y * R, n = d.z * R; if (d.x < 0 || std::hypot(e, n) > 60000) return 0;
    double edge = 130 + 35 * std::sin(e / 83) + 20 * std::sin(e / 29 + 2), glade = std::sin(e / 210 + 1) * std::sin(n / 170); return smooth(edge - 15, edge + 40, n) * (0.95 - 0.8 * smooth(0.55, 0.8, glade)) * (1 - city(e, n)) + 0.004;
  }
  // Ground height and roughness (0 plain, 1 mountain) for up to 272 directions. Only shapes wider than two cells.
  static void ground(const double* x, const double* y, const double* z, int count, double cell, float* height, float* rough) {
    const double R = RADIUS[PELAGOS]; alignas(64) float base[SIDE + 16] = {}, small[SIDE + 16] = {}, ridge[SIDE + 16] = {};
    alignas(64) double px[SIDE + 16] = {}, py[SIDE + 16] = {}, pz[SIDE + 16] = {}; for (int i = 0; i < count; i++) px[i] = x[i] * R, py[i] = y[i] * R, pz[i] = z[i] * R;
    alignas(64) float land[SIDE + 16] = {}, chain[SIDE + 16] = {}, sum[SIDE + 16] = {};
    for (int o = 0; o < 5; o++) octave(px, py, pz, count, 9e6 * std::pow(0.47, o), 11 + o, 0.55f * std::pow(0.55f, float(o)), false, land);
    for (int o = 0; o < 3; o++) octave(px, py, pz, count, 5e6 * std::pow(0.4, o), 31 + o, 0.7f * std::pow(0.5f, float(o)), false, chain);
    for (int i = 0; i < count; i++) {
      double e = py[i], n = pz[i], near = px[i] > 0 ? smooth(60000, 15000, std::hypot(e, n)) : 0, c = land[i] + 0.02, far = c < 0 ? -200 - 9000 * smooth(0, 0.25, -c) : 400 * smooth(0, 0.05, c), mountain = smooth(0.05, 0.3, chain[i]) * smooth(0, 0.08, c);
      double s = e - shore(n), here = s < 0 ? std::max(-70.0, s * 0.045) : 15 * (1 - std::exp(-s / 260)), hills = smooth(60, 900, n) * smooth(-100, 400, s), high = smooth(2200, 7000, n) * smooth(26000, 15000, n) * smooth(-3000, 5000, s);
      here += hills * 18 * (1 + std::sin(e / 410) * std::cos(n / 530)) + high * 500; double k = city(e, n); here += (14 - here) * k;
      base[i] = float(here * near + (far + mountain * 900) * (1 - near)); rough[i] = float(high * near + mountain * (1 - near)); small[i] = float((1 - k) * smooth(-60, 40, s) * near + (1 - near) * 0.6); ridge[i] = rough[i];
    }
    for (int o = 0; o < 24; o++) {
      double wide = 12000 * std::pow(0.5, o); if (wide < 2 * cell) break;
      float fade = float(smooth(2, 4, wide / cell)), big = float(wide * 0.16 * std::pow(wide / 12000, 0.08)) * fade, little = float(std::min(0.02 * std::pow(wide, 0.85), 6.0)) * fade;
      std::fill(sum, sum + SIDE + 16, 0.f); octave(px, py, pz, count, wide, 51 + o, 1, wide > 300, sum);
      for (int i = 0; i < count; i++) base[i] += sum[i] * (big * ridge[i] + little * small[i]);
    }
    for (int i = 0; i < count; i++) height[i] = base[i];
  }
  static void octave(const double* x, const double* y, const double* z, int count, double wide, int seed, float gain, bool ridged, float* out) {
    __m512d k = _mm512_set1_pd(1 / wide);
    auto split = [&](const double* p, I16& cell, F16& part) {
      __m512d a = _mm512_mul_pd(_mm512_loadu_pd(p), k), b = _mm512_mul_pd(_mm512_loadu_pd(p + 8), k), fa = _mm512_floor_pd(a), fb = _mm512_floor_pd(b);
      cell = _mm512_inserti64x4(_mm512_castsi256_si512(_mm512_cvtpd_epi32(fa)), _mm512_cvtpd_epi32(fb), 1);
      part = _mm512_insertf32x8(_mm512_castps256_ps512(_mm512_cvtpd_ps(_mm512_sub_pd(a, fa))), _mm512_cvtpd_ps(_mm512_sub_pd(b, fb)), 1);
    };
    for (int i = 0; i < count; i += 16) {
      I16 cx, cy, cz; F16 fx, fy, fz; split(x + i, cx, fx); split(y + i, cy, fy); split(z + i, cz, fz);
      auto fade = [](F16 t) { return t * t * t * mad(t, mad(t, 6.f, -15.f), 10.f); }; F16 u = fade(fx), v = fade(fy), w = fade(fz);
      auto corner = [&](int a, int b, int c) {
        I16 h = (cx + I16(a)) * I16(0x8da6b343) ^ (cy + I16(b)) * I16(0xd8163841) ^ (cz + I16(c)) * I16(0xcb1ab31f) ^ I16(seed * 0x9e3779b9); h = (h ^ (h >> 15)) * I16(0x2c1b3c6d); h = (h ^ (h >> 12)) * I16(0x297a2d39); h = h ^ (h >> 15);
        auto g = [&](int s) { return mad(to_float((h >> s) & I16(1023)), 2 / 1023.f, -1.f); };
        return mad(g(0), fx - float(a), mad(g(10), fy - float(b), g(20) * (fz - float(c))));
      };
      F16 n = mix(mix(mix(corner(0, 0, 0), corner(1, 0, 0), u), mix(corner(0, 1, 0), corner(1, 1, 0), u), v), mix(mix(corner(0, 0, 1), corner(1, 0, 1), u), mix(corner(0, 1, 1), corner(1, 1, 1), u), v), w);
      if (ridged) n = F16(0.55f) - abs(n) * 2.2f;
      mad(n, gain, F16::load(out + i)).store(out + i);
    }
  }
  static Tile make(TileId id) {
    Tile t; t.id = id; const double q = 0.78539816339744830962, n = 256.0 * double(1u << id.level), cell = id.cell_size(); alignas(64) double x[SIDE + 16], y[SIDE + 16], z[SIDE + 16], ta[SIDE];
    std::vector<float> h(AREA), rough(AREA); std::vector<double> dx(AREA), dy(AREA), dz(AREA); for (int i = 0; i < SIDE; i++) ta[i] = std::tan(q * ((2.0 * (double(id.x) * 256 + i - BORDER) + 1) / n - 1));
    for (int j = 0; j < SIDE; j++) {
      double tb = std::tan(q * ((2.0 * (double(id.y) * 256 + j - BORDER) + 1) / n - 1));
      for (int i = 0; i < SIDE; i++) { V3 d = unit(FACE_N[id.face] + FACE_U[id.face] * ta[i] + FACE_V[id.face] * tb); dx[j * SIDE + i] = x[i] = d.x, dy[j * SIDE + i] = y[i] = d.y, dz[j * SIDE + i] = z[i] = d.z; }
      ground(x, y, z, SIDE, cell, &h[j * SIDE], &rough[j * SIDE]);
    }
    float low = *std::min_element(h.begin(), h.end()); t.base = std::floor(low);
    float *g = t.raw<float>(L::ground), *w = t.raw<float>(L::water); t.raw<float>(L::loose); for (L l : {L::rock, L::plant, L::cover, L::plant_height, L::plant_health, L::wetness, L::soil, L::snow}) t.raw<uint8_t>(l);
    float* loose = t.raw<float>(L::loose); uint16_t* deep = t.raw<uint16_t>(L::snow); struct Fast { uint8_t* p; double scale, offset; void operator()(int c, double v) const { p[c] = uint8_t(std::lround(std::clamp((v - offset) / scale, 0.0, 255.0))); } };  // as Tile::set, found once
    auto fast = [&](L l) { return Fast{t.raw<uint8_t>(l), info(l).scale, info(l).offset}; }; const Fast rock = fast(L::rock), plant = fast(L::plant), cover = fast(L::cover), plant_height = fast(L::plant_height), plant_health = fast(L::plant_health), wetness = fast(L::wetness), soil = fast(L::soil); const LayerInfo &li = info(L::loose), &si = info(L::snow);
    double seen = -1, tall = 0; for (int j = 0; j < SIDE; j++) for (int i = 0; i < SIDE; i++) {
      int c = j * SIDE + i, a = std::min(i, SIDE - 2), b = std::min(j, SIDE - 2) * SIDE; double e = h[b + a + 1] - h[b + a], f = h[b + SIDE + a] - h[b + a], slope = std::hypot(e, f) / cell, H = h[c];
      g[c] = float(H - t.base); w[c] = H < 0 ? float(-H) : 0;
      double cold = std::fabs(double(id.face == 4 || id.face == 5)) * 1200, steep = smooth(0.55, 0.95, slope), snow = smooth(1500, 1900, H + cold) * (1 - steep), beach = smooth(3.0, 1.2, H), green = H > 0 ? (1 - steep) * (1 - beach) * smooth(1700, 1300, H + cold) : 0;
      V3 d{dx[c], dy[c], dz[c]}; double town = d.x > 0.99 ? city(d.y * RADIUS[0], d.z * RADIUS[0]) : 0, wood = forest(d);
      green *= 1 - smooth(0.4, 0.6, town);
      rock(c, 1); loose[c] = float((2 * (1 - steep) - li.offset) / li.scale); soil(c, 0.8 * green); plant(c, green > 0.05 ? (wood > 0.4 ? 4 : 5) : 0); cover(c, green); if (wood != seen) seen = wood, tall = std::log2(0.42 * (1 - 0.6 * wood)); plant_height(c, tall); plant_health(c, 0.8);
      wetness(c, std::max(0.25, smooth(0.8, 0.1, H))); deep[c] = uint16_t(std::lround(std::clamp((snow * 1.2 - si.offset) / si.scale, 0.0, 65535.0)));
    }
    return t;
  }
  std::mutex m; std::list<uint64_t> order; std::unordered_map<uint64_t, std::pair<std::shared_ptr<const Tile>, std::list<uint64_t>::iterator>> known;
};
}  // namespace cw
