// A million random dives, walks and wall runs, with answers that arrive 0 to 50 ms late and some that never do.
// test [runs] [seed] [number of one world, or -] [v: name every bad run]. The default 14,000 take less than 10 s on 4 cores, a million 7 minutes.
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>
#include "worlds.h"
using namespace play;
using Rng = std::mt19937_64;
constexpr double STEP = 1. / 120;

struct Tally {
  long runs = 0, steps = 0, through = 0, stuck = 0, walk_stuck = 0, crushed = 0; double nearest = INFINITY, leap = 0, turn = 0, guess = 0, jerk = 0, path = 0, longest = 0;
  void add(const Tally& o) { runs += o.runs; steps += o.steps; through += o.through; stuck += o.stuck; walk_stuck += o.walk_stuck; crushed += o.crushed; nearest = std::min(nearest, o.nearest); leap = std::max(leap, o.leap); turn = std::max(turn, o.turn); guess = std::max(guess, o.guess); jerk = std::max(jerk, o.jerk); path += o.path; longest = std::max(longest, o.longest); }
};

struct Trial {
  const World& w; Rng& g; Game game; uint64_t now = 1'000'000'000; uint32_t me, number = 0; CpuwIntent in{}; Tally t;
  struct Late { uint64_t at; CpuwAnswer a; }; std::deque<Late> late; uint64_t arrives = 0; Vec before, speed; bool first = true, asked_look = false; double squeezed = 0;
  double r(double a, double b) { return std::uniform_real_distribution<>(a, b)(g); }
  Trial(const Planets& all, const World& w, Vec start, bool walks, Rng& g) : w(w), g(g), game(all, {{"a", "a", 0, 0, 0, 1e7, 0, 0, 1, NAN}}, 1000) {
    Vec p = w.place(start); Quat q = looking(unit(p), r(-PI, PI), 0); char s[400];
    snprintf(s, sizeof s, "\"me\" %d %.17g %.17g %.17g %.17g %.17g %.17g %.17g 0 %d", w.planet, p.x, p.y, p.z, q.x, q.y, q.z, q.w, walks);
    game.restore(s); me = game.join("me", now); before = p;
  }
  double clock() const { return double(now) * 1e-9; }
  void send() { in.number = ++number; in.at = clock(); game.input(me, in, now); asked_look = in.look[0] != 0 || in.look[1] != 0 || in.turn[0] != 0 || in.turn[1] != 0; in.look[0] = in.look[1] = 0; }
  Vec eye(CpuwCamera& c) { game.camera(me, now, c); return {c.pos[0], c.pos[1], c.pos[2]}; }
  void step(bool check = true) {
    static thread_local CpuwCamera c, guess;
    if (w.kind == World::MOVING) game.movers(w.movers(clock()), now);
    std::array<CpuwAsk, 64> q; size_t n = game.asks(now, q);
    for (size_t i = 0; i < n; i++) {
      if (r(0, 1) < 0.01) continue;  // lost
      Hit h = w.ask({q[i].pos[0], q[i].pos[1], q[i].pos[2]}, q[i].time - 1000 + 1);
      late.push_back({now + uint64_t(r(0, 0.05) * 1e9), h.answer(q[i].id)});
    }
    now += uint64_t(STEP * 1e9) + 1;
    bool guessed = check && t.steps % 4 == 0; Vec expected; if (guessed) expected = eye(guess);
    for (size_t i = 0; i < late.size();) if (late[i].at <= now) game.answers({&late[i].a, 1}, now), late[i] = late.back(), late.pop_back(); else i++;
    game.advance(now); Vec p = eye(c); t.steps++;
    double real = w.ask(p, clock(), false).d; Vec move = p - before; double far = length(move);
    // Anything solid on the way from the last step to this one?
    if (w.kind != World::MOVING) for (double s = 0; s < far;) { double d = w.ask(before + move * (s / far), clock(), false).d; if (d <= 0) { t.through++; break; } s += std::max(d, 1e-4); }
    if (real <= 0 && w.kind != World::MOVING) t.through++;
    if (w.kind == World::MOVING && real <= 0) {  // two things that close to less than 25 cm leave no room at all: not a fall
      Vec l = w.local(p); double first = l.y, second = INFINITY;
      for (auto& b : w.boxes) { World one = w; one.boxes = {b}; one.kind = World::CAVES; one.pipes.clear(); double d = one.hit({l.x, l.y, l.z}, clock()).d; if (d == l.y) continue; if (d < first) second = first, first = d; else second = std::min(second, d); }
      if (l.y > 0 && (first + second < 0.25 || squeezed > 0)) t.crushed++, t.longest = std::max(t.longest, squeezed += STEP); else t.through++;
    } else squeezed = 0;
    if (check) {
      t.nearest = std::min(t.nearest, real); t.leap = std::max(t.leap, far / std::max(real, 0.1)); if (guessed) t.guess = std::max(t.guess, length(p - expected) / std::max(real, 0.1));
      t.path += far; Vec v = move * (1 / STEP); if (!first) t.jerk = std::max(t.jerk, length(v - speed) * STEP / std::max(real, 0.1)); speed = v; first = false;
      if (guessed && !asked_look) { double d = std::fabs(guess.rot[0] * c.rot[0] + guess.rot[1] * c.rot[1] + guess.rot[2] * c.rot[2] + guess.rot[3] * c.rot[3]); t.turn = std::max(t.turn, 2 * std::acos(std::min(1., d))); }
    }
    before = p;
  }
  void hold(double seconds) { for (double s = 0; s < seconds; s += STEP) step(); }
  // Tries every way out. A player that cannot get 30 cm away by any of them is stuck.
  bool free_way(bool walking) {
    Vec from = before;
    for (int i = 0; i < 18; i++) {  // level all around, sloping up all around, straight up, straight down
      in = {}; in.look[0] = 0.75f; if (!walking) { in.look[1] = -8; send(); in.look[1] = i < 8 ? 1.5f : i < 16 ? 2.f : 0.f; }
      in.move[2] = i < 16; in.move[1] = walking || i < 16 ? 0.f : i == 16 ? 1.f : -.4f; send();
      for (double s = 0; s < 0.6; s += STEP) { step(false); if (length(before - from) > 0.3) return true; }
    }
    return false;
  }
};

Tally trial(const Planets& all, World::Kind kind, Rng& g) {
  auto r = [&](double a, double b) { return std::uniform_real_distribution<>(a, b)(g); };
  int planet = int(r(0, 4.999)); World w(kind, planet, all[planet].radius, g);
  int style = int(r(0, 3)); Vec start = w.start;
  if (style == 0 && kind != World::CAVES) start.y = 8 + std::exp(r(0, std::log(1e6)));
  Trial t(all, w, start, style == 1, g);
  if (t.w.hit(start, 1, false).d < 0.3) return {};
  for (int part = 0; part < 3; part++) {
    t.in = {}; if (r(0, 1) < .5) t.in.buttons = CPUW_FAST;
    if (style == 0) t.in.look[1] = float(r(-3, -.3)), t.in.move[2] = 1;                                        // dive
    if (kind == World::WATER && style && r(0, 1) < .4) t.in.look[1] = float(r(-1, 1)), t.in.move[1] = r(0, 1) < .5 ? -1.f : float(r(-1, 1));  // swim up and down
    if (style == 1) t.in.look[0] = float(r(-3, 3)), t.in.move[2] = 1, t.in.move[0] = float(r(-1, 1)), t.in.move[1] = r(0, 1) < .1 ? 1.f : r(0, 1) < .1 ? -1.f : t.in.move[1];  // walk
    if (style == 2) t.in.look[0] = float(r(-3, 3)), t.in.look[1] = float(r(-.5, .5)), t.in.move[2] = 1, t.in.move[0] = float(r(-1, 1));  // along walls
    t.send(); t.hold(0.1); if (style == 1 && t.in.move[1] > 0) t.in.move[1] = 0, t.send();
    t.in.turn[0] = float(r(-1, 1)) * (r(0, 1) < .5); t.send(); t.hold(r(0.1, 0.5));
  }
  bool out = true;
  if (style == 1) { out = t.free_way(true); if (!out) t.t.walk_stuck++; t.in = {}; t.in.buttons = CPUW_LAND; t.send(); t.step(false); t.in.buttons = 0; }
  if (style != 1 || !out) if (!t.free_way(false)) t.t.stuck++;
  t.t.runs = 1; return t.t;
}

int main(int argc, char** argv) {
  long runs = argc > 1 ? atol(argv[1]) : 14'000; uint64_t seed = argc > 2 ? strtoull(argv[2], nullptr, 10) : 1; int only = argc > 3 && argv[3][0] != '-' ? atoi(argv[3]) : -1; Planets all = load_planets("planets.json");
  auto t0 = std::chrono::steady_clock::now(); std::array<Tally, World::KINDS> sum; std::mutex lock; std::atomic<long> next = 0; std::vector<std::thread> pool;
  for (unsigned i = 0; i < std::thread::hardware_concurrency(); i++) pool.emplace_back([&] {
    std::array<Tally, World::KINDS> mine;
    for (long n; (n = next++) < runs;) { Rng g(seed * 1'000'003 + uint64_t(n)); int k = only >= 0 ? only : int(n % World::KINDS); Tally t = trial(all, World::Kind(k), g); mine[k].add(t);
      if (argc > 4 && (t.through || t.stuck)) printf("run %ld %s through %ld stuck %ld\n", n, World::NAMES[k], t.through, t.stuck); }
    std::lock_guard l(lock); for (int k = 0; k < World::KINDS; k++) sum[k].add(mine[k]);
  });
  for (auto& t : pool) t.join();
  Tally total; printf("%-14s %8s %8s %6s %10s %9s %9s %9s %9s %9s\n", "world", "runs", "through", "stuck", "walk stuck", "nearest m", "step/dist", "jerk/dist", "guess", "roll deg");
  auto line = [](const char* name, const Tally& t) { printf("%-14s %8ld %8ld %6ld %10ld %9.4f %9.4f %9.4f %9.4f %9.4f\n", name, t.runs, t.through, t.stuck, t.walk_stuck, t.nearest, t.leap, t.jerk, t.guess, t.turn / DEG); };
  for (int k = 0; k < World::KINDS; k++) line(World::NAMES[k], sum[k]), total.add(sum[k]);
  line("all", total); double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  printf("%ld steps squeezed between two things less than 25 cm apart, longest %.2f s\n", total.crushed, total.longest);
  printf("%.0f km travelled, %ld steps in %.1f s, %.2f us of CPU per step\n", total.path / 1000, total.steps, s, s * std::thread::hardware_concurrency() * 1e6 / double(total.steps));
  return total.through || total.stuck;
}
