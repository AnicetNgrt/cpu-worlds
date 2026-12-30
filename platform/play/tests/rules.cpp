// One check for each promise of the game, each with its number. rules: runs all, in a few seconds.
#include <cstdio>
#include <deque>
#include <filesystem>
#include <random>
#include "worlds.h"
using namespace play;
static int bad = 0;
static void check(bool ok, const char* format, auto... v) { if (!ok) bad++; printf(ok ? "ok    " : "WRONG "); printf(format, v...); puts(""); }
static Vec vec(const auto* p) { return {p[0], p[1], p[2]}; }

// A whole world with mountains, 3 km high at 100 km and 40 m at 1 km.
static const Planets all = load_planets("planets.json");
static double hill(Vec u) { return 1500 * (std::sin(u.x * 97) * std::sin(u.y * 113) + std::sin(u.z * 131)) + 20 * (std::sin(u.x * 9100) + std::sin(u.y * 8300) * std::sin(u.z * 9700)); }
static CpuwAnswer world(const CpuwAsk& q) {
  Vec p = vec(q.pos), u = unit(p); double r = all[q.planet].radius, h = length(p) - r, e = 1e-7, y = hill(u); Vec a = east_of(u), b = cross(u, a);
  Vec n = unit(u - a * ((hill(unit(u + a * e)) - y) / (e * r)) - b * ((hill(unit(u + b * e)) - y) / (e * r)));
  double d = (h - y) * (h - y < 50 ? dot(n, u) : 0.9); return {q.id, 1, d, {n.x, n.y, n.z}, {}, 0};
}

struct Table {  // a game, an engine that answers late, and a clock
  Game game; uint64_t now = 5'000'000'000; double late = 0.01; bool silent = false; std::deque<std::pair<uint64_t, CpuwAnswer>> post; std::vector<Mover> movers; CpuwCamera c{}; const World* small = nullptr;
  explicit Table(std::vector<Place> places) : game(all, std::move(places), 0) {}
  Vec eye(uint32_t who) { game.camera(who, now, c); return vec(c.pos); }
  void step() {
    std::array<CpuwAsk, 256> q; size_t n = game.asks(now, q);
    for (size_t i = 0; i < n && !silent; i++) {
      CpuwAnswer a = world(q[i]);
      if (!movers.empty()) {  // a wide floor that glides, 20 m up, over flat ground
        Vec p = vec(q[i].pos), u = unit(p); double h = length(p) - all[q[i].planet].radius - 20; const CpuwMover& m = movers[0].body; Vec v = vec(m.vel) + cross(vec(movers[0].spin), p - vec(m.pos)); a = {q[i].id, 4, std::fabs(h), {u.x, u.y, u.z}, {float(v.x), float(v.y), float(v.z)}, 0};
        if (h < 0) for (double& v : a.normal) v = -v;
      }
      if (small) { a = small->ask(vec(q[i].pos), 0).answer(q[i].id); }
      post.emplace_back(now + uint64_t(late * 1e9), a);
    }
    now += 1'000'000'000 / 120 + 1; while (!post.empty() && post.front().first <= now) game.answers({&post.front().second, 1}, now), post.pop_front();
    game.advance(now);
  }
  void run(double s) { for (double t = 0; t < s; t += 1. / 120) step(); }
};
static uint32_t number = 0;
static CpuwIntent keys(double right, double up, double ahead, uint32_t buttons = 0) { CpuwIntent i{}; i.number = ++number; i.move[0] = float(right); i.move[1] = float(up); i.move[2] = float(ahead); i.buttons = buttons; return i; }
static void send(Table& t, uint32_t who, CpuwIntent i) { i.at = double(t.now) * 1e-9 + 77; t.game.input(who, i, t.now); }
static Place spot(int planet, double lat, double lon, double height, double pitch) { return {"p", "p", planet, lat, lon, height, 0, pitch, 1, NAN}; }
static double turned(const double* a, const double* b) { return 2 * std::acos(std::min(1., std::fabs(a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3]))); }

static void flood(World& w, double deep) { w.boxes.clear(); for (auto& v : w.wave) v[3] = 0; w.ground = -deep; }  // flat sea

int main() {
  for (int i = 0; i < CPUW_PLANETS; i++) printf("      %-8s gravity %5.2f m/s2, turn %6.1f h, year %7.1f days\n", all[i].name.c_str(), all[i].gravity, all[i].turn / 3600, all[i].year / 86400);
  for (uint32_t buttons : {0u, uint32_t(CPUW_FAST)}) for (int planet = 0; planet < CPUW_PLANETS; planet++) {  // space to ground by one key
    Table t({spot(planet, 0.4, 1, 3e7, -PI / 2)}); uint32_t me = t.game.join("a", t.now); t.run(0.3); send(t, me, keys(0, 0, 0, CPUW_LAND | buttons)); double s = 0, leap = 0, most = 0; Vec was = t.eye(me); double rot[4];
    for (; s < 60 && !(t.game.status(me).walking && t.game.status(me).speed < 0.01); s += 1. / 120) {
      std::copy(t.c.rot, t.c.rot + 4, rot); t.step(); Vec p = t.eye(me); CpuwAsk q{uint32_t(planet), 0, 0, {p.x, p.y, p.z}}; leap = std::max(leap, length(p - was) / std::max(world(q).distance, 0.3)); most = std::max(most, turned(rot, t.c.rot)); was = p;
    }
    double h = length(was) - all[planet].radius - hill(unit(was));
    check(s < 60 && std::fabs(h - 1.7) < 0.05 && leap < 0.1, "30,000 km to standing on %s%s: %.1f s, eye %.2f m above the ground, largest step %.3f of the distance, largest turn %.3f deg", all[planet].name.c_str(), buttons ? ", fast" : "", s, h, leap, most / DEG);
  }
  for (int to : {CPUW_CINDER, CPUW_AURELIA, CPUW_GLACIA}) {  // from planet to planet
    Table t({spot(0, 0.2, 1, 3e7, 0)}); uint32_t me = t.game.join("a", t.now); t.run(0.3); double s = 0, sway = 0, jump = 0; int hops = 0;
    for (; s < 90; s += 1. / 120) {
      Vec p = t.eye(me); int at = int(t.c.planet); double time = t.c.time; Hop h = hop(all, at, to, time); Vec there = h.point(p); if (at == to && length(there) < all[to].radius * 1.5) break;
      Quat q{t.c.rot[0], t.c.rot[1], t.c.rot[2], t.c.rot[3]}; Vec aim = rotate(inverse(q), unit(rotate(inverse(h.rot), -there)));  // where it stands in the picture
      CpuwIntent i = keys(0, 0, 1); i.look[0] = float(std::clamp(aim.x / (PI / 3), -.02, .02)); i.look[1] = float(std::clamp(aim.y / (PI / 3), -.02, .02)); if (aim.z > 0) i.look[0] = .02f; send(t, me, i);
      // Same moment before and after the change of planet: the star must not move in the picture, nor the place in space.
      Frame f = all.frame(at, time); Vec space = rotate(f.rot, p); Vec star = rotate(inverse(q), unit(rotate(inverse(f.rot), -f.centre) - p)); double speed = t.game.status(me).speed;
      t.step(); Vec p2 = t.eye(me); int now_at = int(t.c.planet);
      if (now_at != at) { hops++; Frame g = all.frame(now_at, t.c.time); Vec moved = rotate(g.rot, p2) - space - all.between(now_at, at, t.c.time); Quat q2{t.c.rot[0], t.c.rot[1], t.c.rot[2], t.c.rot[3]};
        Vec star2 = rotate(inverse(q2), unit(rotate(inverse(g.rot), -g.centre) - p2)); sway = std::max(sway, length(star2 - star)); jump = std::max(jump, std::fabs(length(moved) - speed / 120) / (speed / 120)); }
    }
    check(s < 90 && hops > 0, "Pelagos to %s: %.1f s, %d change of planet, there the star moves %.4f deg in one step and the step is off by %.2f%%", all[to].name.c_str(), s, hops, sway / DEG, jump * 100);
  }
  {  // an input shows in the very next picture, without a step in between
    Table t({spot(0, 0.2, 1, 6000, 0)}); uint32_t me = t.game.join("a", t.now); t.run(1); t.eye(me); CpuwCamera a = t.c; CpuwIntent i = keys(0, 0, 1); i.look[0] = 0.1f; i.zoom = 1; t.now += 1'000'000; send(t, me, i); t.eye(me);
    check(turned(a.rot, t.c.rot) > 0.09 * PI / 3 && t.c.fov_y < 0.6 * a.fov_y && t.c.input_ns == t.now, "look and zoom are in the picture asked for 0 ms later: %.2f deg, field of view %.1f to %.1f deg", turned(a.rot, t.c.rot) / DEG, a.fov_y / DEG, t.c.fov_y / DEG);
  }
  {  // the engine falls silent
    Table t({spot(0, 0.2, 1, 2000, -1)}); uint32_t me = t.game.join("a", t.now); t.run(1); send(t, me, keys(0, 0, 1, CPUW_FAST)); t.run(0.3); Vec p = t.eye(me); t.silent = true; t.post.clear(); double worst = 0, was = t.game.status(me).speed;
    for (int i = 0; i < 1200; i++) { t.step(); double v = t.game.status(me).speed; worst = std::max(worst, was - v); was = v; }
    Vec e = t.eye(me); double h = length(e) - all[0].radius - hill(unit(e)); check(was < 0.5 && h > 0, "no answers for 10 s in a fast dive: stops after %.0f m, still %.0f m above the ground", length(e - p), h);
  }
  {  // down to the feet and up again, from any small tilt
    std::mt19937_64 g(5); auto r = [&](double a, double b) { return std::uniform_real_distribution<>(a, b)(g); }; double worst = 0;
    for (int n = 0; n < 200; n++) {
      Table t({spot(0, r(-1, 1), r(-3, 3), 3000, r(-1, 1))}); uint32_t me = t.game.join("a", t.now); t.run(0.05); CpuwIntent i = keys(0, 0, 0); i.turn[2] = float(r(-1, 1)); send(t, me, i); t.run(r(0.02, 0.2));
      i = keys(0, 0, 0); i.look[0] = float(r(-1, 1)); i.look[1] = -8; send(t, me, i); t.run(r(0, 0.3)); i = keys(0, 0, 0); i.look[1] = 1.5f; send(t, me, i); Vec u = unit(t.eye(me)); worst = std::max(worst, std::fabs(std::asin(dot(rotate({t.c.rot[0], t.c.rot[1], t.c.rot[2], t.c.rot[3]}, {0, 0, -1}), u)) / DEG));
    }
    check(worst < 20, "looking at the feet and 90 deg up again, 200 times with some roll: at most %.1f deg off the horizon", worst);
  }
  {  // standing still is still, at 1000 times
    Table t({spot(0, 0.2, 1, 1.7, 0)}); uint32_t me = t.game.join("a", t.now); t.game.go(me, "p"); t.run(3); CpuwIntent i = keys(0, 0, 0); i.zoom = 10; send(t, me, i); t.run(0.5); Vec p = t.eye(me); double most = 0; for (int n = 0; n < 600; n++) { t.step(); most = std::max(most, length(t.eye(me) - p)); }
    check(t.game.status(me).walking && most == 0 && std::fabs(t.game.status(me).zoom - 1000) < 0.01, "standing for 5 s at %.0f times: the eye moves %g m", t.game.status(me).zoom, most);
  }
  for (double late : {0.005, 0.05}) {  // on foot, always straight ahead
    std::mt19937_64 g(3); World w(World::WATER, 0, all[0].radius, g); flood(w, 6); struct Course { const char* name; double run; double rise; double want; }; 
    for (Course c : {Course{"stairs of 18 cm", 0.30, 0.18, 1}, {"stairs of 40 cm", 0.40, 0.40, 1}, {"a block of 1.2 m", 9, 1.2, 1}, {"a wall of 2.5 m", 9, 2.5, 0}, {"open water", 0, 0, 0}}) {
      w.boxes.clear(); w.kind = c.run ? World::STAIRS : World::WATER; int n = c.rise > 1 ? 1 : 10;
      for (int i = 0; i < n; i++) w.boxes.push_back({{0, c.rise * (i + 1) / 2, -3 - c.run * i - (i + 1 == n ? 10 : c.run / 2)}, {3, c.rise * (i + 1) / 2, i + 1 == n ? 10 : c.run / 2}, {}});
      if (!c.run) w.boxes.clear();
      Table t({spot(0, 0.2, 1, 1.7, 0)}); t.small = &w; t.late = late; Vec p = w.place({0, 1.7, 0}); Quat q = looking(unit(p), 0, 0); char s[300]; snprintf(s, sizeof s, "\"a\" 0 %.17g %.17g %.17g %.17g %.17g %.17g %.17g 0 1", p.x, p.y, p.z, q.x, q.y, q.z, q.w);
      t.game.restore(s); uint32_t me = t.game.join("a", t.now); t.run(0.3); send(t, me, keys(0, 0, 1)); double bump = 0, was = 0, speed = 0;
      for (int i = 0; i < 840; i++) { t.step(); double y = w.local(t.eye(me)).y; if (i > 1) bump = std::max(bump, std::fabs((y - was) * 120 - speed)); speed = i ? (y - was) * 120 : 0; was = y; }
      Vec l = w.local(t.eye(me)); double want = c.run ? c.want * c.rise * n + 1.7 : 0.145;
      check(std::fabs(l.y - want) < 0.08, "walking into %s for 7 s, answers %.0f ms late: %.2f m on, eye %.2f m up, height changes speed by at most %.2f m/s in a step", c.name, late * 1000, -l.z, l.y, bump);
    }
  }
  {  // a gliding floor under the feet
    Table t({spot(0, 0, 0, 21.7, 0)}); uint32_t me = t.game.join("a", t.now); Vec start = t.eye(me); double r = all[0].radius + 20; auto at = [&] { return double(t.now - 5'000'000'000) * 1e-9; };
    auto floor = [&] { double a = 10 * at() / r; Mover m{}; m.body = {900, 9, {r * std::cos(a), r * std::sin(a), 0}, {0, 0, 0, 1}, {float(-10 * std::sin(a)), float(10 * std::cos(a)), 0}, 0}; m.radius = 50; return m; };
    t.movers = {floor()}; t.game.movers(t.movers, t.now); send(t, me, keys(0, 0, 0, CPUW_LAND)); t.late = 0.05; double slip = 0; Vec rel;
    for (int n = 0; n < 1200; n++) { t.step(); t.movers = {floor()}; t.game.movers(t.movers, t.now); Vec o = t.eye(me) - vec(t.movers[0].body.pos); if (n == 300) rel = o; if (n > 300) slip = std::max(slip, length(o - rel)); }
    check(t.game.status(me).walking && slip < 0.1, "standing on a floor that glides at 10 m/s, answers 50 ms late: moved %.0f m, slipped %.3f m in 7.5 s", length(t.eye(me) - start), slip);
  }
  {  // a floor that turns
    Table t({spot(0, 0, 0, 21.7, 0)}); uint32_t me = t.game.join("a", t.now); double r = all[0].radius + 20, spin = 0.3; Mover m{}; m.body = {900, 9, {r, 0, 2}, {0, 0, 0, 1}, {}, 0}; m.spin[0] = float(spin); m.radius = 50;
    t.movers = {m}; t.game.movers(t.movers, t.now); send(t, me, keys(0, 0, 0, CPUW_LAND)); t.late = 0.03; t.run(3); Vec a = t.eye(me); double rot[4]; std::copy(t.c.rot, t.c.rot + 4, rot); t.run(5); Vec b = t.eye(me), o = vec(m.body.pos);
    auto angle = [&](Vec p) { p = p - o; return std::atan2(p.z, p.y); }; double on = std::remainder(angle(b) - angle(a), 2 * PI), view = turned(rot, t.c.rot);
    check(std::fabs(std::remainder(on - spin * 5, 2 * PI)) < 0.03 && std::fabs(view - spin * 5) < 0.05, "standing on a floor that turns 86 deg in 5 s: carried %.1f deg around, view turned %.1f deg, distance from the middle %.2f to %.2f m", on / DEG, view / DEG, std::hypot(a.y, a.z - 2), std::hypot(b.y, b.z - 2));
  }
  for (double late : {0.005, 0.05}) {  // in the sea, 12 m deep
    std::mt19937_64 g(3); World w(World::WATER, 0, all[0].radius, g); flood(w, 12); Table t({spot(0, 0.2, 1, 1.7, 0)}); t.small = &w; t.late = late;
    Vec p = w.place({0, 6, 0}); Quat q = looking(unit(p), 0, 0); char s[300]; snprintf(s, sizeof s, "\"a\" 0 %.17g %.17g %.17g %.17g %.17g %.17g %.17g 0 1", p.x, p.y, p.z, q.x, q.y, q.z, q.w); t.game.restore(s); uint32_t me = t.game.join("a", t.now);
    auto at = [&] { return w.local(t.eye(me)); }; double low = 0, fall = 0; for (int i = 0; i < 1200; i++) { t.step(); low = std::min(low, at().y); if (i < 240) fall = std::max(fall, t.game.status(me).speed); }
    Vec a = at(); t.run(2); double drift = length(at() - a); check(std::fabs(a.y - 0.145) < 0.03 && drift < 0.001, "falls 4 m into the sea at %.1f m/s, answers %.0f ms late: goes %.2f m under, floats with the eye %.2f m above the water, then moves %.4f m in 2 s", fall, late * 1000, -low, a.y, drift);
    send(t, me, keys(0, -1, 0)); double down = 0; for (; down < 30 && at().y > -10.2; down += 1. / 120) t.step();
    send(t, me, keys(0, 0, 0)); t.run(2); a = at(); send(t, me, keys(0, 0, 1)); t.run(3); Vec b = at(); send(t, me, keys(0, 0, 0)); t.run(2); Vec c = at(); t.run(5); double still = length(at() - c);
    check(down < 15 && std::fabs(b.y + 10.3) < 0.05 && a.z - b.z > 2 && still < 0.001, "dives to the bed in %.1f s, walks there at %.2f m/s with the eye %.2f m above it, then stands still within %.4f m", down, (a.z - b.z) / 3, b.y + 12, still);
    send(t, me, keys(0, 1, 0)); double up = 0, high = -99; for (; up < 30 && at().y < 0; up += 1. / 120) t.step(); for (int i = 0; i < 240; i++) { t.step(); high = std::max(high, at().y); }
    check(up < 15 && high < 0.6 && t.game.status(me).walking, "swims up from the bed in %.1f s, comes out at most %.2f m, does not take off", up, high);
    send(t, me, keys(0, 0, 0)); t.run(1); send(t, me, keys(0, 1, 0)); t.run(1.5); double off = at().y; check(off > 1 && !t.game.status(me).walking, "pressing up again at the surface flies: %.1f m up after 1.5 s", off);
    CpuwIntent i = keys(0, 0, 1, CPUW_FAST); i.look[1] = -1.2f; t.run(2); double from = at().y; send(t, me, i); double lowest = 99; for (int n = 0; n < 1200; n++) { t.step(); lowest = std::min(lowest, at().y); }
    check(lowest > -12 && t.game.status(me).swimming, "dives fast from %.0f m up through the surface: lowest eye %.2f m above the bed", from, lowest + 12);
  }
  {  // several players, leaving and coming back, and a new process
    Table t({spot(0, 0.2, 1, 5000, 0)}); uint32_t a = t.game.join("a", t.now), b = t.game.join("b", t.now); t.run(0.3); send(t, b, keys(0, 0, 1)); t.run(1); t.eye(a); check(t.c.mover_count == 1 && t.c.movers[0].id == b && t.game.snapshot().size() == 2, "two players see each other, %zu bytes each in a snapshot", sizeof(Body));
    Vec p = t.eye(b); t.game.leave(b); t.eye(a); bool gone = t.c.mover_count == 0; t.run(1); uint32_t again = t.game.join("b", t.now); check(gone && again == b && length(t.eye(b) - p) < 0.01, "leaves, disappears, comes back to the same spot within %g m", length(t.eye(b) - p));
    Table n({spot(0, 0.2, 1, 5000, 0)}); n.game.restore(t.game.save()); uint32_t c = n.game.join("b", n.now); check(length(n.eye(c) - p) < 0.01, "a new process puts it back within %g m", length(n.eye(c) - p));
  }
  {  // every place
    Table t(load_places("places.json")); uint32_t me = t.game.join("a", t.now); t.late = 0.02; double longest = 0, lowest = INFINITY; size_t n = 0;
    for (const Place& p : t.game.places()) { t.game.go(me, p.id); double s = 0; for (; s < 10 && t.game.status(me).arriving; s += 1. / 120) t.step(); longest = std::max(longest, s); Vec e = t.eye(me); double h = length(e) - all[p.planet].radius - hill(unit(e)); lowest = std::min(lowest, h / p.height); if (s < 10 && t.game.status(me).planet == p.planet) n++; t.run(0.5); }
    check(n == t.game.places().size() && lowest > 0.5, "%zu of %zu places reached, longest wait %.2f s with answers 20 ms late, lowest arrival %.2f of the height asked for", n, t.game.places().size(), longest, lowest);
  }
  std::vector<std::filesystem::path> files; for (auto& f : std::filesystem::directory_iterator("flights")) files.push_back(f.path());
  std::sort(files.begin(), files.end());
  for (auto& path : files) {
    Flight f = load_flight(path, all); f.settle(all, [](std::span<const CpuwAsk> q, std::span<CpuwAnswer> a) { for (size_t i = 0; i < q.size(); i++) a[i] = world(q[i]); });
    double low = INFINITY, sun = 90, turn = 0, jerk = 0, moon = -90; View was = f.at(0); Vec speed;
    for (int i = 0; i <= int(f.seconds * 120); i++) {
      View v = f.at(i / 120.); Vec u = unit(v.pos); double h = length(v.pos) - all[f.planet].radius - hill(u); low = std::min(low, h); sun = std::min(sun, std::asin(dot(u, all.sun(f.planet, v.time))) / DEG);
      for (auto& k : f.keys) if (k.at_planet >= 0 && std::fabs(k.t - i / 120.) < 0.01) moon = std::max(moon, std::asin(dot(u, rotate(v.rot, {0, 0, -1}))) / DEG);
      double a[4] = {v.rot.x, v.rot.y, v.rot.z, v.rot.w}, b[4] = {was.rot.x, was.rot.y, was.rot.z, was.rot.w}; turn = std::max(turn, turned(a, b) * 120 / DEG * v.zoom);
      Vec s = v.pos - was.pos; if (i > 1) jerk = std::max(jerk, length(s - speed) / std::max(h, 0.3)); speed = s; was = v;
    }
    char at[60] = ""; if (moon > -90) snprintf(at, sizeof at, ", planet it looks at stands %.0f deg high", moon);
    check(low > 0.2 && sun > 8 && jerk < 0.01 && turn < 120 && (moon == -90 || moon > 5), "%s: %.0f s, never below %.2f m, sun at least %.0f deg up, turns at most %.0f deg/s (times zoom), largest change of step %.4f of the height%s", f.id.c_str(), f.seconds, low, sun, turn, jerk, at);
  }
  printf("%d wrong\n", bad); return bad != 0;
}
