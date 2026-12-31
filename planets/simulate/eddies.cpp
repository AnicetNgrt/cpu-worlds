// What turbulence does to air within one turn of its largest eddy: where every point of a cube came from. eddies <out file> <out file for the live game>
// Clouds are simulated in cells of hundreds of metres. This cube holds the stirring of all smaller sizes; state/air.hpp carries cloud edges along it.
// The equations of motion without weight in a cube that repeats on all sides (128 cells, waves instead of cells, Orszag and Patterson 1972).
#include <algorithm>
#include <cstdio>
#include <string>
#include "../state/sphere.hpp"
#include "fft.hpp"
using std::vector;
constexpr int64_t N = 128, NN = N * N, ALL = N * NN;
constexpr double WIDE = 2 * M_PI, SMOOTH = 0.010;  // width of the cube, viscosity: the smallest eddies are about 5 cells wide
struct Waves { vector<float> re = vector<float>(ALL), im = vector<float>(ALL); };
static const cw::Fft fft{int(N)};
static void transform(Waves& a, bool inverse) {
#pragma omp parallel
  {
    vector<float> t(NN); auto flip = [&](float* s) { for (int64_t j = 0; j < N; j++) for (int64_t i = 0; i < N; i++) t[i * N + j] = s[j * N + i]; std::copy(t.begin(), t.end(), s); };
#pragma omp for
    for (int64_t k = 0; k < N; k++) { float *x = &a.re[k * NN], *y = &a.im[k * NN]; fft.run(x, y, N, inverse); flip(x); flip(y); fft.run(x, y, N, inverse); flip(x); flip(y); }
    vector<float> p(NN), q(NN);
#pragma omp for
    for (int64_t j = 0; j < N; j++) {
      for (int64_t k = 0; k < N; k++) std::copy_n(&a.re[k * NN + j * N], N, &p[k * N]), std::copy_n(&a.im[k * NN + j * N], N, &q[k * N]);
      fft.run(p.data(), q.data(), N, inverse); for (int64_t k = 0; k < N; k++) std::copy_n(&p[k * N], N, &a.re[k * NN + j * N]), std::copy_n(&q[k * N], N, &a.im[k * NN + j * N]);
    }
  }
}
static float wave(int64_t i) { return float(i < N / 2 ? i : i - N); }
template <class F> static void each(F f) {
#pragma omp parallel for collapse(2)
  for (int64_t k = 0; k < N; k++) for (int64_t j = 0; j < N; j++) for (int64_t i = 0; i < N; i++) f(i, j, k, (k * N + j) * N + i);
}
int main(int argc, char** argv) {
  if (argc != 3) return fprintf(stderr, "eddies <out file> <out file for the live game>\n"), 2;
  Waves u[3], was[3], push[3], a, b, c; vector<float> wind[3], from[3], next[3]; for (int v = 0; v < 3; v++) wind[v].resize(ALL), from[v].assign(ALL, 0), next[v].resize(ALL);
  // Two sets of smooth rolls across each other, and a tiny disturbance. The rolls bend each other and fall apart.
  each([&](int64_t i, int64_t j, int64_t k, int64_t o) { const double s = WIDE / double(N), x = s * double(i), y = s * double(j), z = s * double(k); u[0].re[o] = float(0.6 * (std::sin(z) + std::cos(y)) + 1.6 * std::sin(2 * x) * std::cos(2 * y) * std::cos(2 * z)); u[1].re[o] = float(0.6 * (std::sin(x) + std::cos(z)) + 1.6 * std::sin(2 * y) * std::cos(2 * z) * std::cos(2 * x)); u[2].re[o] = float(0.6 * (std::sin(y) + std::cos(x)) - 3.2 * std::sin(2 * z) * std::cos(2 * x) * std::cos(2 * y)); for (int v = 0; v < 3; v++) u[v].re[o] += float(1e-3 * cw::disturbance(11, v, i, k * N + j)); });
  for (auto& w : u) { transform(w, false); for (auto& x : w.re) x /= float(ALL); for (auto& x : w.im) x /= float(ALL); }
  auto slopes = [&] {  // push = wind x spin, kept free of pile-ups; leaves the wind itself in `wind`
    each([&](int64_t i, int64_t j, int64_t k, int64_t o) {
      const float x = wave(i), y = wave(j), z = wave(k); auto spin = [&](float p, int v, float q, int w, float& re, float& im) { re = -(p * u[v].im[o] - q * u[w].im[o]); im = p * u[v].re[o] - q * u[w].re[o]; };
      float r0, i0, r1, i1, r2, i2; spin(y, 2, z, 1, r0, i0); spin(z, 0, x, 2, r1, i1); spin(x, 1, y, 0, r2, i2);
      a.re[o] = u[0].re[o] - u[1].im[o]; a.im[o] = u[0].im[o] + u[1].re[o]; b.re[o] = u[2].re[o] - i0; b.im[o] = u[2].im[o] + r0; c.re[o] = r1 - i2; c.im[o] = i1 + r2;  // two real fields in one
    });
    transform(a, true); transform(b, true); transform(c, true);
    each([&](int64_t, int64_t, int64_t, int64_t o) { const float X = a.re[o], Y = a.im[o], Z = b.re[o], p = b.im[o], q = c.re[o], r = c.im[o]; wind[0][o] = X; wind[1][o] = Y; wind[2][o] = Z; a.re[o] = Y * r - Z * q; a.im[o] = Z * p - X * r; b.re[o] = X * q - Y * p; b.im[o] = 0; });
    transform(a, false); transform(b, false);
    each([&](int64_t i, int64_t j, int64_t k, int64_t o) {
      const int64_t m = (((N - k) % N) * N + (N - j) % N) * N + (N - i) % N; const float K[3] = {wave(i), wave(j), wave(k)}, k2 = K[0] * K[0] + K[1] * K[1] + K[2] * K[2], s = 0.5f / float(ALL);
      float re[3] = {s * (a.re[o] + a.re[m]), s * (a.im[o] + a.im[m]), 2 * s * b.re[o]}, im[3] = {s * (a.im[o] - a.im[m]), s * (a.re[m] - a.re[o]), 2 * s * b.im[o]};
      const bool keep = k2 > 0 && k2 < float(NN) / 9; const float dr = keep ? (K[0] * re[0] + K[1] * re[1] + K[2] * re[2]) / k2 : 0, di = keep ? (K[0] * im[0] + K[1] * im[1] + K[2] * im[2]) / k2 : 0;
      for (int v = 0; v < 3; v++) push[v].re[o] = keep ? re[v] - K[v] * dr : 0, push[v].im[o] = keep ? im[v] - K[v] * di : 0;
    });
  };
  auto large = [&] { double e = 0; for (auto& w : u) for (int64_t k = 0; k < N; k++) for (int64_t j = 0; j < N; j++) for (int64_t i = 0; i < N; i++) { float x = wave(i), y = wave(j), z = wave(k); if (x * x + y * y + z * z < 6.5f) { int64_t o = (k * N + j) * N + i; e += w.re[o] * w.re[o] + w.im[o] * w.im[o]; } } return e; };
  const double calm = 7, turn = 1.2; double hold = 0;  // time to let the rolls fall apart, and one turn of the largest eddies
  for (double t = 0, dt; t < calm + turn; t += dt) {
    slopes(); double fast = 0, all = 0;
#pragma omp parallel for reduction(max : fast) reduction(+ : all)
    for (int64_t o = 0; o < ALL; o++) { double s = wind[0][o] * wind[0][o] + wind[1][o] * wind[1][o] + wind[2][o] * wind[2][o]; fast = std::max(fast, s); all += s; }
    dt = std::min(1.0 * WIDE / double(N) / std::sqrt(fast), t < calm ? calm - t + 1e-9 : calm + turn - t + 1e-9); static int count = 0; if (count++ % 50 == 0) printf("time %5.2f  wind %.2f  fastest %.2f\n", t, std::sqrt(all / ALL), std::sqrt(fast)), fflush(stdout);
    if (t >= calm) {  // where the air came from: carried back along the wind, cubic between cells
#pragma omp parallel for
      for (int64_t k = 0; k < N; k++) for (int64_t j = 0; j < N; j++) for (int64_t i = 0; i < N; i++) {
        const int64_t o = (k * N + j) * N + i; const float s = float(dt * double(N) / WIDE); float w[3][4]; int64_t at[3][4]; const int64_t here[3] = {i, j, k};
        for (int v = 0; v < 3; v++) { float x = -s * wind[v][o], f = std::floor(x), q = x - f; for (int64_t e = 0; e < 4; e++) at[v][e] = (here[v] + int64_t(f) + e - 1 + N) % N; w[v][0] = q * (-0.5f + q * (1 - 0.5f * q)); w[v][1] = 1 + q * q * (-2.5f + 1.5f * q); w[v][2] = q * (0.5f + q * (2 - 1.5f * q)); w[v][3] = q * q * (-0.5f + 0.5f * q); }
        float sum[3] = {}; for (int z = 0; z < 4; z++) for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) { const float q = w[2][z] * w[1][y] * w[0][x]; const int64_t p = (at[2][z] * N + at[1][y]) * N + at[0][x]; for (int v = 0; v < 3; v++) sum[v] += q * from[v][p]; }
        for (int v = 0; v < 3; v++) next[v][o] = sum[v] - s * wind[v][o] / float(N);  // in widths of the cube
      }
      for (int v = 0; v < 3; v++) from[v].swap(next[v]);
    }
    for (int v = 0; v < 3; v++) was[v] = u[v];
    for (int stage = 0; stage < 2; stage++) {  // half a step, then the whole step with the slopes from the middle
      if (stage) slopes(); const float d = float(stage ? dt : dt / 2);
      each([&](int64_t i, int64_t j, int64_t k, int64_t o) { const float x = wave(i), y = wave(j), z = wave(k), k2 = x * x + y * y + z * z, e = std::exp(-float(SMOOTH) * k2 * d), h = stage ? std::exp(-float(SMOOTH) * k2 * d / 2) : e; for (int v = 0; v < 3; v++) u[v].re[o] = was[v].re[o] * e + d * h * push[v].re[o], u[v].im[o] = was[v].im[o] * e + d * h * push[v].im[o]; });
    }
    // Something larger keeps stirring: the widest waves keep their energy.
    double e = large(); if (hold == 0) hold = e; const float up = float(std::sqrt(hold / e)); each([&](int64_t i, int64_t j, int64_t k, int64_t o) { const float x = wave(i), y = wave(j), z = wave(k); if (x * x + y * y + z * z < 6.5f) for (auto& w : u) w.re[o] *= up, w.im[o] *= up; });
  }
  double far = 0, most = 0; for (auto& f : from) for (float x : f) far += x * x, most = std::max<double>(most, std::fabs(x)); printf("air moved %.3f cube widths, at most %.2f\n", std::sqrt(far / ALL), most);
  vector<int16_t> out(3 * ALL); for (int64_t o = 0; o < ALL; o++) for (int v = 0; v < 3; v++) out[3 * o + v] = int16_t(std::lround(std::clamp(from[v][o], -0.999f, 0.999f) * 32767));
  // For the live game: half as fine, three numbers of 10 bits in a word. For live/aurelia_film.cpp.
  const int64_t h = N / 2; std::vector<uint32_t> game(size_t(h * h * h));
  for (int64_t c = 0; c < h * h * h; c++) for (int v = 0; v < 3; v++) {
    double sum = 0; for (int k = 0; k < 8; k++) sum += out[size_t(((((c / h / h) * 2 + (k >> 2)) * N + (c / h % h) * 2 + (k >> 1 & 1)) * N + c % h * 2 + (k & 1)) * 3 + v)];
    game[size_t(c)] |= uint32_t(sum / 8 / 32767 * 1023 + 512) << (10 * v);
  }
  auto save = [](const char* path, const void* data, size_t bytes) { FILE* f = fopen(path, "wb"); if (!f || fwrite(data, 1, bytes, f) != bytes || fclose(f)) { perror(path); exit(1); } };
  save(argv[1], out.data(), out.size() * 2); save(argv[2], game.data(), game.size() * 4);
}
