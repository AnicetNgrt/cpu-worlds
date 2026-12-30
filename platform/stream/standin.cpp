// A stand-in for the engine: a sphere with a grid, ground texture and stars, at a steady rate, exactly as contracts/frame.h says.
// The picture number is a bar code in the top left corner, so a test can prove that every picture was shown.
// standin [pictures per second, 60] [threads, 8]
#include "../../planets/state/sphere.hpp"
#include "shm.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <condition_variable>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <sys/socket.h>
#include <sys/un.h>
#include <thread>
#include <vector>

namespace {
constexpr int W = CPUW_WIDTH, H = CPUW_HEIGHT, LEVELS = 28;

using cw::RADIUS;
constexpr float COLOUR[CPUW_PLANETS][3] = {{.20f, .34f, .22f}, {.62f, .48f, .32f}, {.30f, .16f, .12f}, {.52f, .44f, .30f}, {.62f, .70f, .78f}};

double seconds() {
  timespec t;
  clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t);
  return double(t.tv_sec) + 1e-9 * double(t.tv_nsec);
}

class Pool { // runs f(0..n-1) on all threads
  std::vector<std::thread> threads;
  std::mutex m;
  std::condition_variable go, done;
  std::function<void(int)> f;
  std::atomic<int> next{0};
  int n = 0, left = 0;
  uint64_t round = 0;
  void work() {
    for (int i; (i = next.fetch_add(1)) < n;) f(i);
  }

public:
  explicit Pool(int count) {
    for (int i = 1; i < count; i++)
      threads.emplace_back([this] {
        for (uint64_t seen = 0;;) {
          std::unique_lock l(m);
          go.wait(l, [&] { return round != seen; });
          seen = round;
          l.unlock();
          work();
          l.lock();
          if (!--left) done.notify_one();
        }
      });
  }
  void run(int count, std::function<void(int)> g) {
    std::unique_lock l(m);
    f = std::move(g), n = count, next = 0, left = int(threads.size()), round++;
    go.notify_all();
    l.unlock();
    work();
    l.lock();
    done.wait(l, [&] { return !left; });
  }
};

inline uint32_t hash(int32_t x, int32_t y, int32_t z) {
  uint32_t h = uint32_t(x) * 0x8da6b343u ^ uint32_t(y) * 0xd8163841u ^ uint32_t(z) * 0xcb1ab31fu;
  h = (h ^ h >> 15) * 0x2c1b3c6du;
  return h ^ h >> 13;
}
inline float corner(int32_t x, int32_t y, int32_t z) { return float(hash(x, y, z) >> 8) * (1.f / 16777216.f); }

struct View {
  float right[3], up[3], back[3], tx, ty; // of the camera, and half the picture's size at distance 1
  float down[3];                          // camera position / radius
  float b0, c0;                           // of the ray and sphere equation, scaled by the radius
  float radius, pixel;                    // pixel: angle of one pixel
  float colour[3];
  int32_t cell[LEVELS][3]; // the camera's cell in each lattice of 2^(level-3) metres, and the place inside it
  float in[LEVELS][3];
};

View view(const CpuwCamera &c) {
  View v{};
  const double *q = c.rot, x = q[0], y = q[1], z = q[2], w = q[3];
  const double r[9] = {1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w), 2 * (x * y - z * w), 1 - 2 * (x * x + z * z),
                       2 * (y * z + x * w),     2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y)};
  for (int i = 0; i < 3; i++) v.right[i] = float(r[i]), v.up[i] = float(r[3 + i]), v.back[i] = float(r[6 + i]);
  v.ty = float(tan(c.fov_y / 2));
  v.tx = v.ty * float(W) / float(H);
  v.pixel = 2 * v.ty / float(H);
  const uint32_t planet = c.planet < CPUW_PLANETS ? c.planet : 0;
  const double R = RADIUS[planet], len = std::max(1.0, sqrt(c.pos[0] * c.pos[0] + c.pos[1] * c.pos[1] + c.pos[2] * c.pos[2]));
  v.radius = float(R);
  v.b0 = float(len / R);
  v.c0 = float((len - R) / R * (len / R + 1));
  for (int i = 0; i < 3; i++) v.down[i] = float(c.pos[i] / len), v.colour[i] = COLOUR[planet][i];
  for (int l = 0; l < LEVELS; l++)
    for (int i = 0; i < 3; i++) {
      double p = ldexp(c.pos[i], 3 - l), f = floor(p);
      v.cell[l][i] = int32_t(int64_t(f));
      v.in[l][i] = float(p - f);
    }
  return v;
}

// Smooth noise and grid lines of one lattice at `offset` metres from the camera.
inline void lattice(const View &v, int l, float ox, float oy, float oz, float &noise, float &line) {
  const float s = std::bit_cast<float>((127 + 3 - l) << 23);
  const float px = v.in[l][0] + ox * s, py = v.in[l][1] + oy * s, pz = v.in[l][2] + oz * s;
  const float fx = std::floor(px), fy = std::floor(py), fz = std::floor(pz);
  const int32_t x = v.cell[l][0] + int32_t(fx), y = v.cell[l][1] + int32_t(fy), z = v.cell[l][2] + int32_t(fz);
  const float ax = px - fx, ay = py - fy, az = pz - fz;
  const float u = ax * ax * (3 - 2 * ax), t = ay * ay * (3 - 2 * ay), k = az * az * (3 - 2 * az);
  auto mix = [](float a, float b, float m) { return a + (b - a) * m; };
  noise = mix(mix(mix(corner(x, y, z), corner(x + 1, y, z), u), mix(corner(x, y + 1, z), corner(x + 1, y + 1, z), u), t),
              mix(mix(corner(x, y, z + 1), corner(x + 1, y, z + 1), u), mix(corner(x, y + 1, z + 1), corner(x + 1, y + 1, z + 1), u), t), k);
  // A line every 8 cells
  auto near = [](float a, int32_t c) {
    float q = float(c & 7) + a;
    return std::min(q, 8 - q);
  };
  line = std::min(near(ax, x), std::min(near(ay, y), near(az, z)));
}

inline float luma(float r, float g, float b) { return 16 + 219 * (.2126f * r + .7152f * g + .0722f * b); }

void row(const View &v, int y, float *__restrict R, float *__restrict G, float *__restrict B) {
  const float sy = (1 - 2 * (float(y) + .5f) / float(H)) * v.ty;
#pragma clang loop vectorize(enable) interleave(disable)
  for (int x = 0; x < W; x++) {
    const float sx = (2 * (float(x) + .5f) / float(W) - 1) * v.tx;
    float dx = v.right[0] * sx + v.up[0] * sy - v.back[0], dy = v.right[1] * sx + v.up[1] * sy - v.back[1],
          dz = v.right[2] * sx + v.up[2] * sy - v.back[2];
    const float n = 1 / std::sqrt(dx * dx + dy * dy + dz * dz);
    dx *= n, dy *= n, dz *= n;
    const float cosine = dx * v.down[0] + dy * v.down[1] + dz * v.down[2], b = cosine * v.b0, d = b * b - v.c0;
    const bool hit = d > 0 && b < 0;
    const float root = std::sqrt(std::max(d, 0.f)), t = std::max(v.c0, 0.f) / std::max(root - b, 1e-12f) * v.radius;
    // Ground: two neighbouring lattices, each cell a few pixels wide, blended so that nothing pops
    const float slope = std::max(root, .02f), want = std::max(t * v.pixel / slope * 4, .13f) * 8;
    const int32_t bits = std::bit_cast<int32_t>(want);
    const int l = std::min(std::max((bits >> 23) - 127, 0), LEVELS - 5);
    const float far = l == LEVELS - 5 ? 0.f : float(bits & 0x7fffff) * (1.f / 8388608.f);
    float n0, n1, n2, l0, l1, l2;
    lattice(v, l, dx * t, dy * t, dz * t, n0, l0);
    lattice(v, l + 1, dx * t, dy * t, dz * t, n1, l1);
    lattice(v, l + 4, dx * t, dy * t, dz * t, n2, l2);
    const float fine = n0 + (n1 - n0) * far, w = std::min(std::max(1.5f - l2 * 6, 0.f), 1.f) * .5f;
    const float light = (.45f + .5f * fine + .5f * n2) * (.55f + .45f * slope), air = 1 - 1 / (1 + t * 3e-7f);
    const float gr = v.colour[0] * light + w * .5f, gg = v.colour[1] * light + w * .6f, gb = v.colour[2] * light + w * .4f;
    // Stars: one in some cells of a lattice on the sky
    const float s = 160, qx = dx * s, qy = dy * s, qz = dz * s, cx = std::floor(qx), cy = std::floor(qy), cz = std::floor(qz);
    const uint32_t h = hash(int32_t(cx), int32_t(cy), int32_t(cz));
    const float ex = qx - cx - .5f, ey = qy - cy - .5f, ez = qz - cz - .5f, e = ex * ex + ey * ey + ez * ez;
    const float star = (h & 63) == 0 ? std::max(1 - e * 90, 0.f) * float(h >> 24) * (1.f / 255.f) : 0.f;
    const float halo = d > -.05f ? .25f * std::max(1 + d * 20, 0.f) * (d < 0 ? 1.f : 0.f) : 0.f;
    R[x] = hit ? gr + (.45f - gr) * air : star + halo * .4f;
    G[x] = hit ? gg + (.60f - gg) * air : star + halo * .6f;
    B[x] = hit ? gb + (.80f - gb) * air : star + halo;
  }
}

void draw(Pool &pool, const CpuwCamera &c, uint8_t *yuv) {
  const View v = view(c);
  pool.run(H / 2, [&](int pair) {
    alignas(64) static thread_local float R[2][W], G[2][W], B[2][W];
    for (int k = 0; k < 2; k++) {
      row(v, pair * 2 + k, R[k], G[k], B[k]);
      uint8_t *out = yuv + (pair * 2 + k) * W;
      for (int x = 0; x < W; x++) {
        R[k][x] = std::min(R[k][x], 1.f), G[k][x] = std::min(G[k][x], 1.f), B[k][x] = std::min(B[k][x], 1.f);
        out[x] = uint8_t(luma(R[k][x], G[k][x], B[k][x]) + .5f);
      }
    }
    uint8_t *cb = yuv + W * H + pair * W / 2, *cr = cb + W * H / 4;
    for (int x = 0; x < W / 2; x++) {
      auto mean = [&](float (*p)[W]) { return (p[0][2 * x] + p[0][2 * x + 1] + p[1][2 * x] + p[1][2 * x + 1]) * .25f; };
      const float r = mean(R), g = mean(G), b = mean(B), l = .2126f * r + .7152f * g + .0722f * b;
      cb[x] = uint8_t(128.5f + 224 * (b - l) / 1.8556f);
      cr[x] = uint8_t(128.5f + 224 * (r - l) / 1.5748f);
    }
  });
}

// 40 blocks of 12 x 12 pixels, white is 1: 32 bits of the picture number, highest first, then 8 bits that check them.
void bar_code(uint64_t number, uint8_t *yuv) {
  const uint32_t n = uint32_t(number);
  const uint64_t code = uint64_t(n) << 8 | (hash(int32_t(n), 1, 2) & 255);
  for (int i = 0; i < 40; i++)
    for (int y = 0; y < 12; y++) memset(yuv + y * W + i * 12, code >> (39 - i) & 1 ? 235 : 16, 12);
  for (int plane = 0; plane < 2; plane++)
    for (int y = 0; y < 6; y++) memset(yuv + W * H + plane * W * H / 4 + y * W / 2, 128, 240);
}

struct Player {
  Mapped<CpuwCamera> camera;
  Mapped<CpuwFrame> frame;
  uint32_t seen = 0;
  uint64_t number = 0;
};

void answer_surface(const std::string &path) {
  int s = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0);
  sockaddr_un at{};
  at.sun_family = AF_UNIX;
  strncpy(at.sun_path, path.c_str(), sizeof at.sun_path - 1);
  unlink(at.sun_path);
  if (bind(s, reinterpret_cast<sockaddr *>(&at), sizeof at) || listen(s, 16)) {
    perror(at.sun_path);
    exit(1);
  }
  for (;;) {
    int fd = accept4(s, nullptr, nullptr, SOCK_CLOEXEC);
    if (fd < 0) continue;
    std::thread([fd] {
      CpuwAsk ask[64];
      CpuwAnswer out[64];
      for (ssize_t n; (n = recv(fd, ask, sizeof ask, 0)) > 0;) {
        const size_t count = size_t(n) / sizeof *ask;
        for (size_t i = 0; i < count; i++) {
          const double *p = ask[i].pos, len = std::max(1e-9, sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]));
          out[i] = {ask[i].id, 1, len - RADIUS[ask[i].planet < CPUW_PLANETS ? ask[i].planet : 0], {p[0] / len, p[1] / len, p[2] / len}, {}, 0}; // solid, still, dry
        }
        if (send(fd, out, count * sizeof *out, MSG_NOSIGNAL) < 0) break;
      }
      close(fd);
    }).detach();
  }
}
} // namespace

int main(int argc, char **argv) {
  const double rate = argc > 1 ? atof(argv[1]) : 60;
  Pool pool(argc > 2 ? atoi(argv[2]) : 8);
  const std::string root = shm_folder();
  std::filesystem::create_directories(root);
  std::thread(answer_surface, root + "/surface").detach();
  std::map<std::string, std::unique_ptr<Player>> players;
  CpuwCamera camera;
  const uint64_t step = uint64_t(1e9 / rate);
  uint64_t next = now_ns(), looked = 0;
  for (;;) {
    if (now_ns() - looked > 50000000) { // who came, who left
      looked = now_ns();
      std::error_code e;
      for (auto i = players.begin(); i != players.end();) i = std::filesystem::exists(root + "/" + i->first + "/camera", e) ? std::next(i) : players.erase(i);
      for (auto &d : std::filesystem::directory_iterator(root, e)) {
        const std::string id = d.path().filename();
        if (!d.is_directory(e) || players.count(id)) continue;
        auto p = std::make_unique<Player>();
        if (!p->camera.open(d.path() / "camera", false) || !p->frame.open(d.path() / "frame", true)) continue;
        CpuwFrame &f = *p->frame;
        f.version = CPUW_FRAME_VERSION, f.width = W, f.height = H, f.slots = CPUW_SLOTS;
        p->number = f.newest;
        atom(f.magic).store(CPUW_FRAME_MAGIC, std::memory_order_release);
        players[id] = std::move(p);
      }
    }
    bool drew = false;
    for (auto &[id, p] : players) {
      if (atom(p->camera->lock).load(std::memory_order_acquire) == p->seen) continue;
      p->seen = read_camera(*p->camera, camera);
      if (camera.magic != CPUW_CAMERA_MAGIC) continue;
      drew = true;
      const double cpu = seconds();
      const uint64_t number = p->number + 1;
      CpuwFrame &f = *p->frame;
      CpuwSlot &s = f.slot[number % CPUW_SLOTS];
      atom(s.number).store(0);
      std::atomic_thread_fence(std::memory_order_seq_cst);
      draw(pool, camera, s.pixels);
      bar_code(number, s.pixels);
      s.camera = camera.number, s.input_ns = camera.input_ns, s.time = camera.time, s.vms = 1;
      std::fill_n(s.cpu_s, 6, 0.f);
      s.cpu_s[2] = float(seconds() - cpu);
      s.done_ns = now_ns();
      p->number = number;
      atom(s.number).store(number, std::memory_order_release);
      atom(f.newest).store(number, std::memory_order_release);
      atom(f.wake).fetch_add(1);
      futex_wake(f.wake);
    }
    const uint64_t now = now_ns();
    if (!drew) {
      if (players.size() == 1) futex_wait(players.begin()->second->camera->lock, players.begin()->second->seen, 20000000);
      else usleep(500);
      continue;
    }
    next = std::max(next + step, now > step ? now - step : 0);
    if (next > now) usleep(useconds_t((next - now) / 1000));
  }
}
