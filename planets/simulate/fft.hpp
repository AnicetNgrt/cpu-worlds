// Fourier transform of many rows side by side, any power of two long. Used by the clouds in depth and by the ring clumps.
#pragma once
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>
namespace cw {
struct Fft {
  int n; std::vector<float> co, si; std::vector<int> back;
  explicit Fft(int n_) : n(n_), co(n_ / 2), si(n_ / 2), back(n_) {
    for (int i = 0; i < n / 2; i++) { double a = 2 * 3.14159265358979323846 * i / n; co[i] = float(std::cos(a)); si[i] = float(-std::sin(a)); }
    int bits = __builtin_ctz(unsigned(n)); for (int i = 0; i < n; i++) for (int b = 0; b < bits; b++) back[i] |= (i >> b & 1) << (bits - 1 - b);
  }
  // Transforms along the long step: element i of row k is at i * wide + k. Going back does not divide by n.
  void run(float* re, float* im, int64_t wide, bool inverse) const {
    for (int i = 0; i < n; i++) if (back[i] > i) for (int64_t k = 0; k < wide; k++) std::swap(re[i * wide + k], re[back[i] * wide + k]), std::swap(im[i * wide + k], im[back[i] * wide + k]);
    for (int half = 1; half < n; half *= 2) for (int s = 0; s < n; s += 2 * half) for (int j = 0; j < half; j++) {
      float c = co[j * (n / 2 / half)], d = inverse ? -si[j * (n / 2 / half)] : si[j * (n / 2 / half)], *ar = re + (s + j) * wide, *ai = im + (s + j) * wide, *br = ar + half * wide, *bi = ai + half * wide;
#pragma omp simd
      for (int64_t k = 0; k < wide; k++) { float x = br[k] * c - bi[k] * d, y = br[k] * d + bi[k] * c; br[k] = ar[k] - x; bi[k] = ai[k] - y; ar[k] += x; ai[k] += y; }
    }
  }
};
}  // namespace cw
