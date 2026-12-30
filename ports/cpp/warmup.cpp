// Warm-up: a lit sphere with a noise surface, 16 samples per pixel, all cores.
//   warmup draw CAMERA PICTURE   CAMERA holds one CpuwCamera, PICTURE gets the raw I420 picture
//   warmup serve                 the engine's side of contracts/frame.h, in $CPUW_SHM/bench
// Built twice, for 8 and 16 lanes. The other languages follow this file step by step.
#include "frame.h"
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <immintrin.h>
#include <linux/futex.h>
#include <string>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <thread>
#include <time.h>
#include <unistd.h>
#include <vector>

typedef void Rows(const CpuwCamera &, uint8_t *pixels, int pair);
Rows rows8, rows16; // draws two rows of pixels, 2*pair and 2*pair+1

#ifdef LANES
#define JOIN2(a, b) a##b
#define JOIN(a, b) JOIN2(a, b)
#define L static inline __attribute__((always_inline))
namespace { // the two builds give these names different types
typedef float V __attribute__((vector_size(LANES * 4)));
typedef int I __attribute__((vector_size(LANES * 4)));
typedef unsigned U __attribute__((vector_size(LANES * 4)));
struct V3 { V x, y, z; };

L V all(float a) { return a - (V){}; }
L V pick(I m, V a, V b) { return (V)((m & (I)a) | (~m & (I)b)); }
#if LANES == 16
L V root(V a) { return (V)_mm512_sqrt_ps((__m512)a); }
L bool any(I m) { return _mm512_test_epi32_mask((__m512i)m, (__m512i)m) != 0; }
#else
L V root(V a) { return (V)_mm256_sqrt_ps((__m256)a); }
L bool any(I m) { return _mm256_movemask_ps((__m256)m) != 0; }
#endif
L V clamp01(V a) { a = pick(a > 0, a, all(0)); return pick(a < 1, a, all(1)); }
L V dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

// Value at a lattice corner, 0 to 1.
L V corner(U x, U y, U z) {
  U h = x * 0x8da6b343u ^ y * 0xd8163841u ^ z * 0xcb1ab31fu;
  h = (h ^ h >> 15) * 0x2c1b3c6du;
  h = h ^ h >> 12;
  return __builtin_convertvector((I)(h >> 9), V) * 0x1p-23f;
}

// Value noise with its slope.
L V noise(V3 p, V3 &slope) {
  I ix = __builtin_convertvector(p.x, I), iy = __builtin_convertvector(p.y, I), iz = __builtin_convertvector(p.z, I);
  ix += __builtin_convertvector(ix, V) > p.x; // truncation to floor: a true comparison is -1
  iy += __builtin_convertvector(iy, V) > p.y;
  iz += __builtin_convertvector(iz, V) > p.z;
  V x = p.x - __builtin_convertvector(ix, V), y = p.y - __builtin_convertvector(iy, V), z = p.z - __builtin_convertvector(iz, V);
  V u = x * x * (3 - 2 * x), v = y * y * (3 - 2 * y), w = z * z * (3 - 2 * z);
  U X = (U)ix, Y = (U)iy, Z = (U)iz;
  V a = corner(X, Y, Z), b = corner(X + 1, Y, Z), c = corner(X, Y + 1, Z), d = corner(X + 1, Y + 1, Z);
  V e = corner(X, Y, Z + 1), f = corner(X + 1, Y, Z + 1), g = corner(X, Y + 1, Z + 1), h = corner(X + 1, Y + 1, Z + 1);
  V k1 = b - a, k2 = c - a, k3 = e - a, k4 = a - b - c + d, k5 = a - c - e + g, k6 = a - b - e + f, k7 = b - a + c - d + e - f - g + h;
  slope.x = 6 * x * (1 - x) * (k1 + k4 * v + k6 * w + k7 * v * w);
  slope.y = 6 * y * (1 - y) * (k2 + k5 * w + k4 * u + k7 * w * u);
  slope.z = 6 * z * (1 - z) * (k3 + k6 * u + k5 * v + k7 * u * v);
  return a + k1 * u + k2 * v + k3 * w + k4 * u * v + k5 * v * w + k6 * w * u + k7 * u * v * w;
}
} // namespace

void JOIN(rows, LANES)(const CpuwCamera &cam, uint8_t *out, int pair) {
  // The camera's axes, and its place in units of the planet's radius.
  static const double radius[CPUW_PLANETS] = {10000e3, 16000e3, 1420e3, 14000e3, 11000e3};
  const double *q = cam.rot, r = radius[cam.planet % CPUW_PLANETS];
  double ox = cam.pos[0] / r, oy = cam.pos[1] / r, oz = cam.pos[2] / r, tall = tan(cam.fov_y / 2);
  double axis[9] = {1 - 2 * (q[1] * q[1] + q[2] * q[2]), 2 * (q[0] * q[1] + q[2] * q[3]), 2 * (q[0] * q[2] - q[1] * q[3]),
                    2 * (q[0] * q[1] - q[2] * q[3]), 1 - 2 * (q[0] * q[0] + q[2] * q[2]), 2 * (q[1] * q[2] + q[0] * q[3]),
                    2 * (q[0] * q[2] + q[1] * q[3]), 2 * (q[1] * q[2] - q[0] * q[3]), 1 - 2 * (q[0] * q[0] + q[1] * q[1])};
  float m[9];
  for (int i = 0; i < 9; i++) m[i] = (float)axis[i];
  V3 o = {all((float)ox), all((float)oy), all((float)oz)}, sun = {all(0.48f), all(0.36f), all(0.8f)};
  float c = (float)(ox * ox + oy * oy + oz * oz - 1), step = (float)(tall * 2 / CPUW_HEIGHT);
  V lane;
  for (int i = 0; i < LANES; i++) lane[i] = (float)i;

  alignas(64) float red[2][CPUW_WIDTH], green[2][CPUW_WIDTH], blue[2][CPUW_WIDTH];
  for (int row = 0; row < 2; row++)
    for (int left = 0; left < CPUW_WIDTH; left += LANES) {
      V3 sum = {};
      for (int s = 0; s < 16; s++) {
        V px = (lane + ((float)left + ((float)(s % 4) + 0.5f) * 0.25f - CPUW_WIDTH / 2)) * step;
        V py = all((CPUW_HEIGHT / 2 - (float)(pair * 2 + row) - ((float)(s / 4) + 0.5f) * 0.25f) * step);
        V3 d = {m[0] * px + m[3] * py - m[6], m[1] * px + m[4] * py - m[7], m[2] * px + m[5] * py - m[8]};
        V inv = 1 / root(dot(d, d));
        d = {d.x * inv, d.y * inv, d.z * inv};
        V b = dot(o, d), under = b * b - c;
        I hit = (under > 0) & (b < 0);
        V near = clamp01(1 + under * 6); // glow of the air beside the planet
        near = pick(b < 0, near * near * near, all(0));
        V3 colour = {near * 0.10f, near * 0.22f, near * 0.45f};
        if (any(hit)) {
          V t = -b - root(pick(hit, under, all(0)));
          V3 p = {o.x + d.x * t, o.y + d.y * t, o.z + d.z * t}, tilt = {};
          V height = {}, size = all(0.5f);
          float often = 3;
          for (int octave = 0; octave < 8; octave++) {
            V3 slope;
            V n = noise({p.x * often + 17.5f, p.y * often + 31.25f, p.z * often + 5.75f}, slope);
            height += n * size;
            tilt = {tilt.x + slope.x, tilt.y + slope.y, tilt.z + slope.z}; // size falls as often rises
            size *= 0.5f;
            often *= 2;
          }
          I land = height > 0.5f;
          V rough = pick(land, all(0.09f), all(0.01f));
          V3 n = {p.x - tilt.x * rough, p.y - tilt.y * rough, p.z - tilt.z * rough};
          V light = clamp01(dot(n, sun) / root(dot(n, n))) * 1.1f + 0.01f, high = clamp01((height - 0.5f) * 5);
          V3 ground = {pick(land, 0.10f + 0.55f * high, all(0.02f)), pick(land, 0.22f + 0.38f * high, all(0.07f)), pick(land, 0.05f + 0.50f * high, all(0.20f))};
          V air = 1 + dot(p, d); // 0 looking straight down, 1 at the edge
          air = air * air * clamp01(dot(p, sun) * 2 + 0.2f) * 0.6f;
          colour = {pick(hit, ground.x * light + air * 0.35f, colour.x), pick(hit, ground.y * light + air * 0.55f, colour.y), pick(hit, ground.z * light + air * 0.95f, colour.z)};
        }
        sum = {sum.x + colour.x, sum.y + colour.y, sum.z + colour.z};
      }
      V R = root(clamp01(sum.x * 0.0625f)), G = root(clamp01(sum.y * 0.0625f)), B = root(clamp01(sum.z * 0.0625f));
      memcpy(red[row] + left, &R, sizeof R);
      memcpy(green[row] + left, &G, sizeof G);
      memcpy(blue[row] + left, &B, sizeof B);
    }

  // BT.709, limited range.
  for (int row = 0; row < 2; row++) {
    uint8_t *y = out + (pair * 2 + row) * CPUW_WIDTH;
    for (int x = 0; x < CPUW_WIDTH; x++) y[x] = (uint8_t)(16.5f + 46.5594f * red[row][x] + 156.6288f * green[row][x] + 15.8118f * blue[row][x]);
  }
  uint8_t *cb = out + CPUW_WIDTH * CPUW_HEIGHT + pair * (CPUW_WIDTH / 2), *cr = cb + CPUW_WIDTH * CPUW_HEIGHT / 4;
  for (int x = 0; x < CPUW_WIDTH / 2; x++) {
    float R = 0.25f * (red[0][2 * x] + red[0][2 * x + 1] + red[1][2 * x] + red[1][2 * x + 1]);
    float G = 0.25f * (green[0][2 * x] + green[0][2 * x + 1] + green[1][2 * x] + green[1][2 * x + 1]);
    float B = 0.25f * (blue[0][2 * x] + blue[0][2 * x + 1] + blue[1][2 * x] + blue[1][2 * x + 1]);
    cb[x] = (uint8_t)(128.5f - 25.6642f * R - 86.3358f * G + 112.0f * B);
    cr[x] = (uint8_t)(128.5f + 112.0f * R - 101.7303f * G - 10.2697f * B);
  }
}

#else

static uint64_t now(clockid_t clock = CLOCK_MONOTONIC) {
  timespec t;
  clock_gettime(clock, &t);
  return t.tv_sec * 1000000000ull + t.tv_nsec;
}

// All cores take pairs of rows from one counter until none is left.
struct Crew {
  std::vector<std::jthread> threads;
  std::atomic<int> turn = 0, next = 0, busy = 0;
  Rows *rows = getenv("CPUW_LANES") && !strcmp(getenv("CPUW_LANES"), "8") || !__builtin_cpu_supports("avx512f") ? rows8 : rows16;
  const CpuwCamera *cam;
  uint8_t *pixels;

  void work() {
    for (int pair; (pair = next.fetch_add(1)) < CPUW_HEIGHT / 2;) rows(*cam, pixels, pair);
  }
  Crew() {
    for (unsigned i = 1; i < std::thread::hardware_concurrency(); i++)
      threads.emplace_back([this](std::stop_token stop) {
        for (int seen = 0; !stop.stop_requested();) {
          turn.wait(seen);
          seen = turn;
          if (stop.stop_requested()) return;
          work();
          if (busy.fetch_sub(1) == 1) busy.notify_one();
        }
      });
  }
  ~Crew() {
    for (auto &t : threads) t.request_stop();
    turn++;
    turn.notify_all();
  }
  void draw(const CpuwCamera &c, uint8_t *out) {
    cam = &c, pixels = out, next = 0, busy = (int)threads.size();
    turn++;
    turn.notify_all();
    work();
    for (int left; (left = busy);) busy.wait(left);
  }
};

template <class T> static T *map(const std::string &path, bool write) {
  int f = open(path.c_str(), write ? O_RDWR | O_CREAT : O_RDONLY, 0600);
  if (f < 0 || (write && ftruncate(f, sizeof(T)))) return nullptr;
  void *p = mmap(nullptr, sizeof(T), write ? PROT_READ | PROT_WRITE : PROT_READ, MAP_SHARED, f, 0);
  close(f);
  return p == MAP_FAILED ? nullptr : (T *)p;
}

static void futex_wait(const uint32_t *at, uint32_t seen) {
  timespec limit = {0, 100000000};
  syscall(SYS_futex, at, FUTEX_WAIT, seen, &limit, nullptr, 0);
}

int main(int argc, char **argv) {
  std::string mode = argc > 1 ? argv[1] : "";
  Crew crew;
  if (mode == "draw" && argc == 4) {
    CpuwCamera cam;
    FILE *in = fopen(argv[2], "rb"), *out = fopen(argv[3], "wb");
    if (!in || !out || fread(&cam, sizeof cam, 1, in) != 1) return 1;
    std::vector<uint8_t> picture(CPUW_PIXEL_BYTES);
    uint64_t best = ~0ull;
    for (int i = 0; i < 20; i++) {
      uint64_t start = now();
      crew.draw(cam, picture.data());
      best = std::min(best, now() - start);
    }
    printf("%.3f ms\n", best * 1e-6);
    return fwrite(picture.data(), picture.size(), 1, out) != 1 || fclose(out);
  }
  if (mode != "serve") return 2;
  std::string folder = std::string(getenv("CPUW_SHM") ?: "/dev/shm/cpuw") + "/bench/";
  CpuwFrame *frame = map<CpuwFrame>(folder + "frame", true);
  const CpuwCamera *shared;
  while (!(shared = map<const CpuwCamera>(folder + "camera", false))) usleep(1000);
  if (!frame) return 1;
  *(uint32_t *)frame->slot = 0;
  frame->width = CPUW_WIDTH, frame->height = CPUW_HEIGHT, frame->slots = CPUW_SLOTS, frame->version = CPUW_FRAME_VERSION, frame->magic = 'CPUF';
  uint32_t seen = 0;
  for (uint64_t number = 1;;) {
    uint32_t lock = __atomic_load_n(&shared->lock, __ATOMIC_ACQUIRE);
    if (lock & 1) continue;
    if (lock == seen) { futex_wait(&shared->lock, lock); continue; }
    CpuwCamera cam = *shared;
    if (__atomic_load_n(&shared->lock, __ATOMIC_ACQUIRE) != lock) continue;
    seen = lock;
    CpuwSlot &slot = frame->slot[number % CPUW_SLOTS];
    __atomic_store_n(&slot.number, 0, __ATOMIC_RELEASE);
    uint64_t cpu = now(CLOCK_PROCESS_CPUTIME_ID);
    crew.draw(cam, slot.pixels);
    memset(slot.cpu_s, 0, sizeof slot.cpu_s);
    slot.cpu_s[5] = (now(CLOCK_PROCESS_CPUTIME_ID) - cpu) * 1e-9f;
    slot.camera = cam.number, slot.input_ns = cam.input_ns, slot.time = cam.time, slot.vms = 1, slot.done_ns = now();
    __atomic_store_n(&slot.number, number, __ATOMIC_RELEASE);
    __atomic_store_n(&frame->newest, number++, __ATOMIC_RELEASE);
    __atomic_fetch_add(&frame->wake, 1, __ATOMIC_RELEASE);
    syscall(SYS_futex, &frame->wake, FUTEX_WAKE, 1 << 30, nullptr, nullptr, 0);
  }
}
#endif
