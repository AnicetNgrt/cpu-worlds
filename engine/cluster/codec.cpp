// Is packing worth it? codec FILE.i420...: size and speed on one core, and whether every byte comes back.
#include "wire.hpp"
using namespace cw;
int main(int argc, char** argv) {
  for (int f = 1; f < argc; f++) {
    std::string s = read_file(argv[f]); if (s.size() < CPUW_PIXEL_BYTES) { fprintf(stderr, "%s is too small\n", argv[f]); return 1; }
    auto from = reinterpret_cast<const uint8_t*>(s.data()); std::vector<uint8_t> back(CPUW_PIXEL_BYTES), out(PACKED); double in_s = 1e9, out_s = 1e9; size_t bytes = 0, broken = 0;
    for (int again = 0; again < 20; again++) {
      bytes = 0; double pack = 0, unpack = 0;
      for (int y = 0; y < HEIGHT; y += 64) for (int x = 0; x < WIDTH; x += 64) { Rect t{x, y, x + 64, std::min(y + 64, HEIGHT)}; double a = now_s(); size_t n = pack_tile(from, t, out.data()); double b = now_s(); if (!unpack_tile(out.data(), n, back.data(), t)) broken++; pack += b - a; unpack += now_s() - b; bytes += n; }
      in_s = std::min(in_s, pack); out_s = std::min(out_s, unpack);
    }
    printf("%-32s %.2f times smaller, %.2f MB, packs in %.2f ms, unpacks in %.2f ms, %s\n", argv[f], double(CPUW_PIXEL_BYTES) / double(bytes), double(bytes) / 1e6, in_s * 1000, out_s * 1000, !broken && !memcmp(from, back.data(), CPUW_PIXEL_BYTES) ? "exact" : "BROKEN");
    for (size_t cut = 0; cut < 3000; cut++) { std::vector<uint8_t> bad(out.begin(), out.begin() + long(cut % 700)); for (auto& b : bad) if ((b ^ cut) % 7 == 0) b = uint8_t(cut * 31); unpack_tile(bad.data(), bad.size(), back.data(), {0, 0, 64, 64}); }  // broken data must not crash
  }
}
