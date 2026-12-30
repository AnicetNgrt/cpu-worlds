// The finished picture: I420, BT.709, limited range, as in contracts/frame.h. And a PNG writer for tests.
#pragma once
#include <cstdio>
#include <string>
#include "core.hpp"
#include "simd.hpp"
namespace cw {
inline constexpr int METERS = (WIDTH / 32) * ((HEIGHT + 31) / 32);  // one light meter per 32 x 32 pixels, row by row: mean log2 of cd/m2
struct Picture {
  std::vector<uint8_t> bytes = std::vector<uint8_t>(WIDTH * HEIGHT * 3 / 2);
  std::vector<float> meter = std::vector<float>(METERS, -1e10f);  // filled by finish(); see iris.hpp
  std::function<void(Rect)> done;  // called by finish() from any thread, so a tile can travel while others are still drawn
  uint8_t* y() { return bytes.data(); }
  uint8_t* u() { return y() + WIDTH * HEIGHT; }
  uint8_t* v() { return u() + WIDTH * HEIGHT / 4; }
};
// Light in cd/m2 to a screen value 0..1: a soft shoulder for bright light, a slight toe, colours fade to white when very bright.
inline void tone(F16& r, F16& g, F16& b, F16 exposure) {
  r = max(r * exposure, 0.f); g = max(g * exposure, 0.f); b = max(b * exposure, 0.f);
  F16 top = max(max(r, g), max(b, 1e-9f)), white = clamp((top - 1.5f) * 0.08f, 0.f, 0.7f);  // bright saturated light runs into white
  r = mix(r, top, white); g = mix(g, top, white); b = mix(b, top, white);
  auto curve = [](F16 x) {  // Hable-like rational curve, 0 to 0, 0.18 to about 0.18, infinity to 1
    F16 y = x * mad(x, 2.51f, 0.03f) / mad(x, mad(x, 2.43f, 0.59f), 0.14f);
    y = clamp(y, 0.f, 1.f);
    return pick(y <= 0.0031308f, y * 12.92f, mad(pow(y, 1 / 2.4f), 1.055f, -0.055f));
  };
  r = curve(r * 0.8f); g = curve(g * 0.8f); b = curve(b * 0.8f);
}
// Finishes one tile. r, g, b: light in cd/m2, row by row, `stride` floats per row. Corners and sizes are multiples of 32,
// except at the bottom edge. Dither is fixed per pixel so smooth skies show no bands.
inline void finish(Picture& out, Rect t, const float* r, const float* g, const float* b, int stride, float exposure) {
  alignas(64) float cb[2][WIDTH + 16], cr[2][WIDTH + 16];
  for (int y = t.y0; y < t.y1; y++) {
    int row = (y - t.y0) * stride;
    for (int x = t.x0; x < t.x1; x += 16) {
      int i = row + x - t.x0, n = t.x1 - x; M16 m = n >= 16 ? 0xffff : M16((1 << n) - 1);
      F16 R = _mm512_maskz_loadu_ps(m, r + i), G = _mm512_maskz_loadu_ps(m, g + i), B = _mm512_maskz_loadu_ps(m, b + i);
      tone(R, G, B, exposure);
      F16 Y = R * 0.2126f + G * 0.7152f + B * 0.0722f;
      I16 h = (STEPS + I16(x)) * I16(0x2127599b) ^ I16(int(uint32_t(y) * 0x9e3779b9u)); h = (h ^ (h >> 15)) * I16(0x2c1b3c6d); h = h ^ (h >> 12);
      F16 d = to_float(h & I16(0xffff)) * (1 / 65536.f);
      _mm_mask_storeu_epi8(out.y() + y * WIDTH + x, m, _mm512_cvtusepi32_epi8(to_int(Y * 219.f + d + 16.f).v));
      ((B - Y) * (224 / 1.8556f)).store(cb[y & 1] + x); ((R - Y) * (224 / 1.5748f)).store(cr[y & 1] + x);
    }
    if (y & 1) for (int x = t.x0; x < t.x1; x += 2) {
      auto put = [&](uint8_t* p, float (*c)[WIDTH + 16]) { float s = (c[0][x] + c[0][x + 1] + c[1][x] + c[1][x + 1]) * 0.25f + 128.5f; p[y / 2 * (WIDTH / 2) + x / 2] = uint8_t(s < 16 ? 16 : s > 240 ? 240 : s); };
      put(out.u(), cb); put(out.v(), cr);
    }
  }
  for (int cy = t.y0 & ~31; cy < t.y1; cy += 32) for (int cx = t.x0 & ~31; cx < t.x1; cx += 32) {  // every fourth row is enough
    F16 sum = 0.f; int rows = 0; for (int y = std::max(cy, t.y0); y < std::min(cy + 32, t.y1); y += 4, rows++) for (int x = cx; x < cx + 32; x += 16) { int i = (y - t.y0) * stride + x - t.x0; sum = sum + log2(max(F16::load(r + i) * 0.2126f + F16::load(g + i) * 0.7152f + F16::load(b + i) * 0.0722f, 1e-3f)); }
    out.meter[size_t(cy / 32 * (WIDTH / 32) + cx / 32)] = _mm512_reduce_add_ps(sum.v) / float(rows * 32);
  }
  if (out.done) out.done(t);
}
inline void write_png(const std::string& path, Picture& p) {  // stored without compression; big but simple
  std::vector<uint8_t> raw; raw.reserve((WIDTH * 3 + 1) * HEIGHT);
  auto byte = [](float v) { return uint8_t(v < 0 ? 0 : v > 255 ? 255 : v + 0.5f); };
  for (int y = 0; y < HEIGHT; y++) { raw.push_back(0); for (int x = 0; x < WIDTH; x++) {
    float Y = (p.y()[y * WIDTH + x] - 16) * 1.16438f, U = p.u()[y / 2 * (WIDTH / 2) + x / 2] - 128.f, V = p.v()[y / 2 * (WIDTH / 2) + x / 2] - 128.f;
    raw.push_back(byte(Y + 1.79274f * V)); raw.push_back(byte(Y - 0.21325f * U - 0.53291f * V)); raw.push_back(byte(Y + 2.11240f * U)); } }
  static const auto table = [] { std::vector<uint32_t> t(256); for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1; t[i] = c; } return t; }();
  std::vector<uint8_t> z = {0x78, 1}; uint32_t a = 1, b = 0;
  for (uint8_t c : raw) { a = (a + c) % 65521; b = (b + a) % 65521; }
  for (size_t i = 0; i < raw.size(); i += 65535) { size_t n = std::min<size_t>(65535, raw.size() - i); z.insert(z.end(), {uint8_t(i + n == raw.size()), uint8_t(n), uint8_t(n >> 8), uint8_t(~n), uint8_t(~n >> 8)}); z.insert(z.end(), raw.begin() + i, raw.begin() + i + n); }
  auto be = [](std::vector<uint8_t>& o, uint32_t v) { for (int s = 24; s >= 0; s -= 8) o.push_back(uint8_t(v >> s)); };
  be(z, b << 16 | a);
  FILE* f = fopen(path.c_str(), "wb"); if (!f) throw std::runtime_error("cannot write " + path);
  fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
  auto chunk = [&](const char* name, const std::vector<uint8_t>& d) {
    std::vector<uint8_t> o; be(o, uint32_t(d.size())); o.insert(o.end(), name, name + 4); o.insert(o.end(), d.begin(), d.end());
    uint32_t c = ~0u; for (size_t i = 4; i < o.size(); i++) c = table[(c ^ o[i]) & 255] ^ (c >> 8);
    be(o, ~c); fwrite(o.data(), 1, o.size(), f);
  };
  std::vector<uint8_t> head; be(head, WIDTH); be(head, HEIGHT); head.insert(head.end(), {8, 2, 0, 0, 0});
  chunk("IHDR", head); chunk("IDAT", z); chunk("IEND", {}); fclose(f);
}
}  // namespace cw
