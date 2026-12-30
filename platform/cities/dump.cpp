// Compiled once per old city, with CITY = the path of that city's own civ-city.cpp. Writes everything mesh.cpp needs into one raw file:
// parts with their solids and copies, the colours of every copy, lamps, windows and the rooms behind them.
// The looks come from the old renderer's own trace(), so no colour is guessed. How a window finds its room comes from the old room code:
// `export` puts one line into the VM's copy of rooms.hpp that notes the choice in dumpnote::at.
// Usage, with the city's settings in the environment: dump OUT [x0 z0 x1 z1]   (metres in the town's chart; only what stands in there)
#include CITY
#include <functional>
#include <memory>
#include <random>
#include <set>
#include <thread>
#include <cstdint>
namespace dump {
using V = civ::P;
struct Look { float colour[3] = {.4f, .4f, .4f}, rough = .8f, metal = 0, evening[3] = {}, late[3] = {}; int32_t seen = 0; };  // evening, late: own light in cd/m2 at 21:00 and 2:30
struct Use { int part; V at, u, v, w; size_t tone = 0; };                                                                     // one place where a part stands, axes with scale; tone: where the colours of this copy begin
struct Tone { float colour[3] = {}; };
struct Bar { float x0, x1, y0, y1; };                                                                                         // on a window, metres from its middle
// One sheet of glass before one room, axes in town metres. room: number, -1 if none. A spot u, v metres from the middle sees the room at x = at[0] + u * scale[0], y = at[1] + v * scale[1].
struct Glass { V mid, right, up, out, frame_mid; double half[2], thick; int32_t room = -1, frame = -1, frame_mat = 0; float at[2] = {}, scale[2] = {1, 1}, curtain[2] = {}, cloth[3] = {}, through = 0; uint8_t change[6][4] = {}; int32_t changes = 0; Look look; };
template <class T> void put(FILE* f, const T& v) { if (fwrite(&v, sizeof v, 1, f) != 1) { perror("dump"); exit(1); } }
static V turn(const Use& a, V q) { return a.u * q.x + a.v * q.y + a.w * q.z; }
static Use inside(const Use& at, const civ::Copy& c, int part) { return {part, at.at + turn(at, c.at), turn(at, c.u) * c.sx, turn(at, c.v) * c.sy, turn(at, c.w) * c.sz, 0}; }
// The generators come in several versions. Set a field only where it exists.
#define MAYBE(name, field, value) template <class T> auto name(T& v, int) -> decltype(void(v.field = value)) { v.field = value; } template <class T> void name(T&, long) {}
MAYBE(no_clock, clock, 0) MAYBE(no_still, still, nullptr) MAYBE(no_list, list, nullptr) MAYBE(no_store, kept, nullptr) MAYBE(no_more, more, 0) MAYBE(not_moved, moved, false)
template <class R, class Q> auto paint(const R& r, const civ::Found& h, const Q& q, int) -> decltype(r.albedo(h, .3, 7u, q)) { return r.albedo(h, .3, 7u, q); }
template <class R, class Q> auto paint(const R& r, const civ::Found& h, const Q&, long) { return r.albedo(h, .3, 7u); }
static bool glows(int m) { return m == civ::Pane || m == civ::Shopfront || m == civ::Workpane || m == civ::Lamp; }
template <class F> void share_out(size_t n, F work) {      // work(from, to) in blocks of 256, on every core
  std::atomic<size_t> next{0}; std::vector<std::thread> crew;
  for (unsigned i = 0; i < std::max(1u, std::thread::hardware_concurrency()); i++) crew.emplace_back([&] { auto mine = work(); for (size_t j; (j = next.fetch_add(256)) < n;) for (size_t k = j; k < std::min(n, j + 256); k++) mine(k); }); for (auto& t : crew) t.join();
}

int run(int n, char** arg) {
  auto& town = civcity::place(); const civ::Forest& f = town.kit.lib.f; const int root = town.root;
  double region[4] = {-1e9, -1e9, 1e9, 1e9}; if (n >= 6) for (int i = 0; i < 4; i++) region[i] = atof(arg[2 + i]);
  auto in = [&](V p) { return p.x >= region[0] && p.z >= region[1] && p.x < region[2] && p.z < region[3]; };
  auto box_mid = [&](const civ::Copy& c) { auto& b = f.part[c.part].box; V m = (b.lo + b.hi) * .5; return c.at + c.u * (m.x * c.sx) + c.v * (m.y * c.sy) + c.w * (m.z * c.sz); };
  std::vector<int> solids, copies;
  for (size_t i = 0; i < f.part[root].solid.size(); i++) if (in(f.part[root].solid[i].c)) solids.push_back(int(i));
  for (size_t i = 0; i < f.part[root].copy.size(); i++) if (in(box_mid(f.part[root].copy[i]))) copies.push_back(int(i));

  // A shape is a part in one set of materials: `dress` numbers from the inside out. The town's own part is shape 0 and holds only the region.
  // The copies of one house differ in colour, so every copy has one colour for each stuff of its shape. sample: a large solid of each stuff.
  struct Shape { int part; std::vector<int> dress; std::vector<int> panes, stuff, sample, kind; std::vector<Use> uses; double count = 0; std::vector<std::pair<int, int>> child; std::vector<Look> look; };
  std::vector<Shape> shape; std::map<std::pair<int, std::vector<int>>, int> known; std::mt19937 dice(7);
  std::function<int(int, const std::vector<int>&, int)> shape_of = [&](int part, const std::vector<int>& dress, int depth) -> int {
    auto key = std::make_pair(part, dress); auto k = known.find(key); if (k != known.end()) return k->second;
    int me = int(shape.size()); known[key] = me; shape.push_back({}); shape[me].part = part; shape[me].dress = dress;
    std::vector<std::pair<int, int>> child; auto& all = f.part[part].copy;
    auto add = [&](int i) { std::vector<int> d; if (all[i].dress) d.push_back(all[i].dress); d.insert(d.end(), dress.begin(), dress.end()); child.push_back({i, shape_of(all[i].part, d, depth + 1)}); };
    if (depth) for (size_t i = 0; i < all.size(); i++) add(int(i)); else for (int i : copies) add(i);
    shape[me].child = child; return me;
  };
  shape_of(root, {}, 0);
  auto count_of = [&](const Shape& s) { return &s == &shape[0] ? solids.size() : f.part[s.part].solid.size(); };
  auto solid_of = [&](const Shape& s, size_t i) -> const civ::Solid& { return f.part[s.part].solid[&s == &shape[0] ? size_t(solids[i]) : i]; };
  auto area = [](const civ::Solid& q) { return q.h.x * q.h.y + q.h.y * q.h.z + q.h.z * q.h.x; };
  for (Shape& s : shape) { s.kind.assign(count_of(s), -1); for (size_t i = 0; i < count_of(s); i++) { const civ::Solid& q = solid_of(s, i); if (glows(q.mat)) { if (q.mat != civ::Lamp) s.panes.push_back(int(i)); continue; } if (&s == &shape[0]) continue;
      size_t k = size_t(std::find(s.stuff.begin(), s.stuff.end(), q.mat) - s.stuff.begin()); if (k == s.stuff.size()) s.stuff.push_back(q.mat), s.sample.push_back(int(i)); else if (area(q) > area(solid_of(s, size_t(s.sample[k])))) s.sample[k] = int(i); s.kind[i] = int(k); } }

  // Walk through the town: every place of every shape, in the order in which mesh.cpp walks too.
  struct Window { Use at; const civ::Solid* solid; }; std::vector<Window> window; struct Ask { Use at; const civ::Solid* solid; }; std::vector<Ask> ask_tone; std::vector<size_t> first_tone;
  std::function<void(int, Use, int)> visit = [&](int s, Use at, int depth) {
    Shape& q = shape[s]; at.tone = ask_tone.size(); for (int i : q.sample) ask_tone.push_back({at, &solid_of(q, size_t(i))}); q.count++; if (q.uses.size() < 4) q.uses.push_back(at); else if (size_t k = size_t(dice() % uint64_t(q.count)); k > 0 && k < 4) q.uses[k] = at;      // the first stays: its colours are the shape's own
    for (int i : q.panes) window.push_back({at, &solid_of(q, size_t(i))});
    for (auto& [i, to] : q.child) { if (!depth) first_tone.push_back(ask_tone.size()); visit(to, inside(at, f.part[q.part].copy[i], to), depth + 1); }
  };
  visit(0, {0, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, 0}, 0);

  // Ask the old renderer by day, without lamps, people and stored pictures.
  Camera cam{}; cam.w = 1920; cam.h = 1080; cam.tanHalf = .55f; cam.nearBody = 0; const V eye = (town.origin + town.outside((town.box.lo + town.box.hi) * .5)) * 1e-6; cam.nearEye[0] = eye.x; cam.nearEye[1] = eye.y; cam.nearEye[2] = eye.z;
  const V ahead = town.outside({0, 0, 1}), right = town.outside({1, 0, 0}), up = town.outside({0, 1, 0}); auto vec = [](V p) { return Vec{float(p.x), float(p.y), float(p.z)}; }; cam.forward = vec(ahead); cam.right = vec(right); cam.up = vec(up);
  const float sun[3] = {float(up.x), float(up.y), float(up.z)}; const auto view = civcity::prepare(cam, sun, sun, .005f, .005f); if (!view) { fprintf(stderr, "no view\n"); return 1; }
  auto empty = std::make_shared<civcity::Crowd>(); no_clock(*empty, 0);
  // A ray that meets `q` from outside, at a random spot. only: the two sides across this axis, or -1; side: just the one towards +1 or -1. False: something stands before it.
  auto aim = [&](std::mt19937& r, const civ::Solid& q, const Use& a, int only, V& o, V& d, civ::Found& h, int side = 0) {
    auto some = [&] { return (r() >> 8) * (1. / (1 << 24)); }; auto way = [&] { return some() * 1.7 - .85; }; V k; k.x = way(); k.y = way(); k.z = way(); const int face = only >= 0 ? only : int(some() * 3); (face == 0 ? k.x : face == 1 ? k.y : k.z) = side ? side : some() < .5 ? -1 : 1;
    const V target = a.at + turn(a, q.c + q.u * (k.x * q.h.x) + q.v * (k.y * q.h.y) + q.w * (k.z * q.h.z)); V out = turn(a, (face == 0 ? q.u * k.x : face == 1 ? q.v * k.y : q.w * k.z)).unit(), lean; lean.x = way(); lean.y = way(); lean.z = way(); out = (out + lean * .35).unit();
    const double back = .08 + .6 * some(); o = target + out * back; d = out * -1; h = civ::Found{}; h.t = back + 2 * q.reach().size() + .5; return f.trace(root, o, d, 1e-4, h) && h.what == &q; };
  // The side of a pane that lies in the open, +1 or -1 along its axis: where rays that rise a little get farther before something stops them. Behind the glass are a ceiling and walls.
  auto open_side = [&](std::mt19937& r, V mid, V axis, double thick) { double more = 0; auto some = [&] { return (r() >> 8) * (1. / (1 << 24)); }; for (int k = 0; k < 32; k++) { V d; d.x = some() - .5; d.y = .1 + 1.2 * some(); d.z = some() - .5; for (int side : {1, -1}) { const V way = d - axis * (d.dot(axis) - side * (.3 + std::abs(d.dot(axis)))); civ::Found h; h.t = 60; f.trace(root, mid + axis * (side * (thick + .1)), way.unit(), 1e-6, h); more += side * std::min(h.t, 60.); } } return more > 0 ? 1 : -1; };
  auto asker = [&](double hour = 12.5) {      // colour, roughness and metal as seen with a pixel of about a metre: the mean of every pattern
    auto day = std::make_shared<std::decay_t<decltype(*view)>>(*view); day->forms = empty; no_store(*day, 0); no_still(*day, 0); no_list(*day, 0); day->open = 0; no_more(*day, 0); day->sun[0] = day->sun[1] = hour > 6 && hour < 18 ? V{0, 1, 0} : V{0, -.6, .8}; day->hour = hour;
    auto rays = std::make_shared<civcity::Rays>(); auto hits = std::make_shared<civcity::Hits>();
    return [&, day, rays, hits](V o, V d, const civ::Found& h, const civ::Solid& q, double* sum) {
      const V world = town.outside(d); rays->d[0][0] = float(world.x); rays->d[1][0] = float(world.y); rays->d[2][0] = float(world.z); rays->far[0] = 3e9f; rays->pixel[0] = float(std::clamp(1.2 * std::max({q.h.x, q.h.y, q.h.z}), .02, 1.) / h.t); not_moved(*rays, 0);
      day->eye = o; std::memset(hits.get(), 0, sizeof *hits); if (!(civcity::trace(*day, *rays, 1, *hits) & 1)) return false; for (int c = 0; c < 3; c++) sum[c] += hits->colour[c][0]; sum[3] += hits->rough[0]; sum[4] += hits->metal[0]; for (int c = 0; c < 3; c++) sum[5 + c] += hits->glow[c][0] * 250 / M_PI; return true; }; };
  std::atomic<size_t> unseen{0}; std::vector<Tone> tone(ask_tone.size());
  share_out(ask_tone.size(), [&] { return [&, ask = asker()](size_t i) mutable { std::mt19937 r{unsigned(i) * 7919u + 1}; double sum[8] = {}; int got = 0; V o, d; civ::Found h; const Ask& a = ask_tone[i];
    for (int t = 0; t < 24 && got < 3; t++) if (aim(r, *a.solid, a.at, -1, o, d, h) && ask(o, d, h, *a.solid, sum)) got++; if (got) for (int c = 0; c < 3; c++) tone[i].colour[c] = float(sum[c] / got); }; });
  struct Job { int shape; size_t i; }; std::vector<Job> job; for (size_t s = 0; s < shape.size(); s++) { shape[s].look.resize(count_of(shape[s])); for (size_t i = 0; i < shape[s].look.size(); i++) if (const int m = solid_of(shape[s], i).mat; !glows(m) || m == civ::Lamp) job.push_back({int(s), i}); }
  share_out(job.size(), [&] { return [&, ask = asker(), evening = asker(21), late = asker(2.5)](size_t j) mutable { std::mt19937 r{unsigned(j) * 7919u + 5}; Shape& s = shape[size_t(job[j].shape)]; const size_t i = job[j].i; const civ::Solid& q = solid_of(s, i); Look& l = s.look[i]; double sum[8] = {}; int got = 0; V o, d; civ::Found h;
    for (int t = 0; t < 40 && got < 4; t++) { const Use& a = s.uses[size_t(t) % s.uses.size()]; double one[8] = {}; if (!aim(r, q, a, -1, o, d, h) || !ask(o, d, h, q, one)) continue; got++; if (q.mat == civ::Lamp) { double e[8] = {}, n[8] = {}; evening(o, d, h, q, e); late(o, d, h, q, n); for (int c = 0; c < 3; c++) l.evening[c] += float(e[5 + c]), l.late[c] += float(n[5 + c]); }
      for (int c = 0; c < 5; c++) { double k = 1; if (const int m = s.kind[i]; c < 3 && m >= 0) { const float mine = tone[a.tone + size_t(m)].colour[c], first = tone[s.uses[0].tone + size_t(m)].colour[c]; if (mine > 0 && first > 0) k = first / mine; } sum[c] += one[c] * k; } }      // as if it stood in the first copy
    l.seen = got; if (!got) { unseen++; return; } for (int c = 0; c < 3; c++) l.colour[c] = float(std::min(.95, sum[c] / got)); l.rough = float(sum[3] / got); l.metal = float(sum[4] / got); for (int c = 0; c < 3; c++) l.evening[c] /= float(got), l.late[c] /= float(got); }; });

  // Windows. The old room code is asked with a ray through the glass: which room, where in it, curtains, and the lamps for every ten minutes of the day.
  const auto& rooms = civcity::rooms(); std::vector<std::vector<Glass>> glass(window.size()); std::mutex lock; std::map<std::vector<std::array<int, 4>>, int> frame_known; std::vector<std::vector<Bar>> frame;
  share_out(window.size(), [&] { return [&](size_t i) { std::mt19937 r{unsigned(i) * 7919u + 9}; const civ::Solid& q = *window[i].solid; const Use& at = window[i].at; const double hs[3] = {q.h.x, q.h.y, q.h.z}; const V as[3] = {q.u, q.v, q.w}; const int thin = hs[0] <= hs[1] && hs[0] <= hs[2] ? 0 : hs[1] <= hs[2] ? 1 : 2;
    Glass whole; const V u = turn(at, q.u) * q.h.x, v = turn(at, q.v) * q.h.y, w = turn(at, q.w) * q.h.z; V ax[3] = {u, v, w}; whole.mid = at.at + turn(at, q.c); const int side = open_side(r, whole.mid, ax[thin].unit(), ax[thin].size()); ax[thin] = ax[thin] * side;
    V o, d; civ::Found h; bool met = false; for (int t = 0; t < 60 && !met; t++) met = aim(r, q, at, thin, o, d, h, side) && h.ln.dot(as[thin]) * side > 0; whole.look.colour[0] = whole.look.colour[1] = whole.look.colour[2] = .08f; whole.look.rough = .1f; whole.look.seen = 1;
    const V ln = h.ln.unit(); if (!met || std::abs(ln.y) > .7) { whole.out = ax[thin].unit(); whole.right = ax[(thin + 1) % 3].unit(); whole.up = ax[(thin + 2) % 3].unit(); whole.thick = ax[thin].size(); whole.half[0] = ax[(thin + 1) % 3].size(); whole.half[1] = ax[(thin + 2) % 3].size(); glass[i].push_back(whole); return; }
    // Axes of the glass in the part's own metres: `a` level along it, up, and out. s: real metres in one of the part's.
    const V a = V{ln.x, 0, ln.z}.unit().cross({0, 1, 0}), n1 = V{ln.x, 0, ln.z}.unit(); auto half = [&](V e) { return std::abs(q.u.dot(e)) * q.h.x + std::abs(q.v.dot(e)) * q.h.y + std::abs(q.w.dot(e)) * q.h.z; }; const double HW = half(a), HH = half({0, 1, 0}), HT = half(n1); const V R = turn(at, a), U = turn(at, {0, 1, 0}), N = turn(at, n1); const double sx = R.size(), sy = U.size();
    auto note = [&](double x, double y, double hour) { civ::Found g = h; g.local = q.c + a * x + V{0, y, 0} + n1 * HT; g.ld = n1 * -1; dumpnote::at.room = nullptr; dumpnote::on = true; rooms.look(g, .001, hour); dumpnote::on = false; return dumpnote::at; };
    // Bars: where neither of two rows (or columns) of looks meets glass. Their edges are found by halving.
    auto runs = [&](bool across) { const double L = across ? HW : HH, M = across ? HH : HW; const double at_[5] = {-.83, -.47, .03, .41, .79}; auto clear = [&](double p) { for (double k : at_) if ((across ? note(p, k * M, 12) : note(k * M, p, 12)).room) return true; return false; };
      std::vector<std::pair<double, double>> bar; const int steps = std::clamp(int(L * 2 / .012), 8, 1500); bool was = true; double from = -L; for (int k = 0; k <= steps + 1; k++) { const double p = -L + 2 * L * (k + .5) / (steps + 1); const bool now = k > steps || clear(p); if (now == was) continue; double lo = p - 2 * L / (steps + 1), hi = std::min(p, L); if (k == 0) lo = -L, hi = lo; else if (k <= steps) for (int b = 0; b < 8; b++) { const double m = (lo + hi) / 2; (clear(m) == was ? lo : hi) = m; } else hi = L; if (!now) from = hi; else bar.push_back({from, hi}); was = now; } return bar; };
    const auto bx = runs(true), by = runs(false); std::vector<Bar> bars; for (auto& b : bx) bars.push_back({float(b.first * sx), float(b.second * sx), float(-HH * sy), float(HH * sy)}); for (auto& b : by) { double x = -HW; for (size_t k = 0; k <= bx.size(); k++) { const double to = k < bx.size() ? bx[k].first : HW; if (to - x > .004) bars.push_back({float(x * sx), float(to * sx), float(b.first * sy), float(b.second * sy)}); if (k < bx.size()) x = bx[k].second; } }
    // One sheet for each room: cut in the middle of the bars where the room changes.
    std::vector<double> xs{-HW}, ys{-HH}; auto free_of = [&](const std::vector<std::pair<double, double>>& b, double p, double L) { for (auto& e : b) if (p >= e.first && p <= e.second) return e.second + .003 < L ? e.second + .003 : e.first - .003; return p; };
    auto same = [&](const dumpnote::Note& p, const dumpnote::Note& e, double dx, double dy) { return p.room == e.room && p.mirror == e.mirror && std::abs((e.cx + e.x) - (p.cx + p.x) - dx) < .01 && std::abs((e.cy + e.y) - (p.cy + p.y) - dy) < .01; };
    for (auto& b : bx) if (b.first > -HW + .01 && b.second < HW - .01) { const double l = free_of(bx, b.first - .003, HW), e = free_of(bx, b.second + .003, HW), y = free_of(by, .03 * HH, HH); if (!same(note(l, y, 12), note(e, y, 12), e - l, 0)) xs.push_back((b.first + b.second) / 2); }
    for (auto& b : by) if (b.first > -HH + .01 && b.second < HH - .01) { const double l = free_of(by, b.first - .003, HH), e = free_of(by, b.second + .003, HH), x = free_of(bx, .03 * HW, HW); if (!same(note(x, l, 12), note(x, e, 12), 0, e - l)) ys.push_back((b.first + b.second) / 2); }
    xs.push_back(HW); ys.push_back(HH); int id = -1; for (Bar& b : bars) { const float x = b.x0; b.x0 = -b.x1; b.x1 = -x; } if (!bars.empty()) { std::vector<std::array<int, 4>> key; for (auto& b : bars) key.push_back({int(std::lround(b.x0 * 500)), int(std::lround(b.x1 * 500)), int(std::lround(b.y0 * 500)), int(std::lround(b.y1 * 500))}); std::lock_guard<std::mutex> l(lock); auto k = frame_known.insert({key, int(frame.size())}); if (k.second) frame.push_back(bars); id = k.first->second; }
    for (size_t gx = 0; gx + 1 < xs.size(); gx++) for (size_t gy = 0; gy + 1 < ys.size(); gy++) {
      Glass g = whole; const double x = (xs[gx] + xs[gx + 1]) / 2, y = (ys[gy] + ys[gy + 1]) / 2; g.right = R * (1 / sx); g.up = U * (1 / sy); g.out = N.unit(); g.mid = at.at + turn(at, q.c + a * x + V{0, y, 0}); g.half[0] = (xs[gx + 1] - xs[gx]) / 2 * sx; g.half[1] = (ys[gy + 1] - ys[gy]) / 2 * sy; g.thick = HT * N.size(); if (!gx && !gy) g.frame = id, g.frame_mid = whole.mid;
      const double px = free_of(bx, x, HW), py = free_of(by, y, HH); const auto k = note(px, py, 21); if (k.room) {
        g.room = int(static_cast<const typename std::decay_t<decltype(rooms.room[0])>*>(k.room) - &rooms.room[0]); const auto& m = rooms.room[size_t(g.room)]; g.scale[0] = float(k.kx * k.mirror / sx); g.scale[1] = float(k.ky / sy); const double X = (k.cx + k.x - (px - x)) * k.kx; g.at[0] = float(k.mirror < 0 ? m.w - X : X); g.at[1] = float((k.cy + k.y - (py - y)) * k.ky);
        for (int c = 0; c < 3; c++) g.cloth[c] = float(k.cloth[c]); { const auto noon = note(px, py, 12); for (int c = 0; c < 2; c++) g.curtain[c] = float(std::clamp(noon.curtain[c], 0., 1.)); } g.through = float(k.through);
        auto state = [&](double hour) { const auto e = note(px, py, hour); return std::array<uint8_t, 3>{uint8_t(std::clamp(e.share[0] * 100, 0., 255.)), uint8_t(std::clamp(e.share[1] * 100, 0., 255.)), uint8_t(std::clamp(e.curtain[2] * 255, 0., 255.))}; };
        std::array<uint8_t, 3> was{}; for (int t = 0; t < 144 && g.changes < 6; t++) if (const auto now = state(t / 6.); !t || now != was) { g.change[g.changes][0] = uint8_t(t); for (size_t c = 0; c < 3; c++) g.change[g.changes][c + 1] = now[c]; g.changes++; was = now; }
        // From afar: what a wide pixel sees by day and at night, straight on and from both sides.
        double day[3] = {}, night[2][3] = {}; for (int s = -1; s <= 1; s++) { civ::Found e = h; e.local = q.c + a * px + V{0, py, 0} + n1 * HT; e.ld = (n1 * -1 + a * (.6 * s)).unit(); const double wide = 6 * std::min(HW, HH) + .5; const auto e1 = rooms.look(e, wide, 21), e2 = rooms.look(e, wide, 2.5); auto add = [](double* to, V p) { to[0] += p.x / 3; to[1] += p.y / 3; to[2] += p.z / 3; }; add(day, e1.day); add(night[0], e1.glow); add(night[1], e2.glow); }
        for (int c = 0; c < 3; c++) g.look.colour[c] = float(std::clamp(M_PI * day[c] + .04, .02, .8)), g.look.evening[c] = float(night[0][c]), g.look.late[c] = float(night[1][c]); }
      if (const auto e = h.mat; e == civ::Pane) g.frame_mat = dumpnote::bar; else g.frame_mat = civ::Dark; g.right = g.right * -1; g.scale[0] = -g.scale[0]; std::swap(g.curtain[0], g.curtain[1]); glass[i].push_back(g); } }; });      // right, up and out as in a right hand

  // The rooms that some window looks into, from inside.
  std::vector<int> number(rooms.room.size(), -1), used; for (auto& l : glass) for (Glass& g : l) if (g.room >= 0) { int& k = number[size_t(g.room)]; if (k < 0) k = int(used.size()), used.push_back(g.room); g.room = k; }
  struct Thing { const civ::Solid* solid; Use at; Look look; }; std::vector<std::vector<Thing>> thing(used.size());
  share_out(used.size(), [&] { return [&](size_t i) { const auto& m = rooms.room[size_t(used[i])]; auto& all = thing[i]; std::mt19937 r{unsigned(i) + 3}; auto some = [&] { return (r() >> 8) * (1. / (1 << 24)); };
    std::function<void(int, const Use&)> walk = [&](int part, const Use& at) { for (auto& s : rooms.f.part[size_t(part)].solid) all.push_back({&s, at, {}}); for (auto& c : rooms.f.part[size_t(part)].copy) walk(c.part, inside(at, c, c.part)); }; walk(m.part, {0, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, 0});
    std::map<const civ::Solid*, std::array<double, 4>> seen; auto look = [&](V o, V d) { civ::Found h; h.t = 60; if (!rooms.f.trace(m.part, o, d, 1e-4, h) || !h.what) return; const V c = paint(rooms, h, m, 0); auto& s = seen[h.what]; if (s[3] < 12) s[0] += c.x, s[1] += c.y, s[2] += c.z, s[3]++; };
    for (Thing& t : all) for (int k = 0; k < 12; k++) { V e; e.x = some() * 1.7 - .85; e.y = some() * 1.7 - .85; e.z = some() * 1.7 - .85; const V to = t.at.at + turn(t.at, t.solid->c + t.solid->u * (e.x * t.solid->h.x) + t.solid->v * (e.y * t.solid->h.y) + t.solid->w * (e.z * t.solid->h.z)); V o; o.x = m.w * (.03 + .94 * some()); o.y = m.h * (.03 + .94 * some()); o.z = m.d * (.02 + .9 * some()); look(o, (to - o).unit()); }
    for (Thing& t : all) if (auto k = seen.find(t.solid); k != seen.end()) { t.look.seen = 1; t.look.colour[0] = float(k->second[0] / k->second[3]); t.look.colour[1] = float(k->second[1] / k->second[3]); t.look.colour[2] = float(k->second[2] / k->second[3]); } }; });

  FILE* o = fopen(arg[1], "wb"); if (!o) { perror(arg[1]); return 1; }
  fwrite("CITYRAW3", 8, 1, o); for (V p : {town.origin, town.east, town.up, town.north}) put(o, p); size_t total = 0, sheets = 0;
  auto put_solid = [&](const civ::Solid& q, int m, const Use* at, int kind, const Look& l) { put(o, int32_t(q.kind)); put(o, int32_t(m)); put(o, int32_t(kind));
    if (at) { const double k = std::cbrt(std::abs(at->u.cross(at->v).dot(at->w))); put(o, at->at + turn(*at, q.c)); for (V e : {q.u, q.v, q.w}) put(o, turn(*at, e) * (1 / k)); put(o, q.h * k); } else for (V p : {q.c, q.u, q.v, q.w, q.h}) put(o, p); for (double k : q.s) put(o, k); put(o, l); };
  put(o, uint32_t(shape.size()));
  for (const Shape& s : shape) {
    const size_t c = count_of(s); total += c; put(o, int32_t(s.part)); put(o, uint32_t(c)); put(o, uint32_t(s.child.size())); put(o, uint32_t(s.stuff.size())); put(o, double(s.count));
    for (size_t i = 0; i < c; i++) { const civ::Solid& q = solid_of(s, i); int m = q.mat; for (int d : s.dress) m = civ::dressed(d, m); put_solid(q, m, nullptr, s.kind[i], s.look[i]); }
    for (auto& [i, to] : s.child) { const civ::Copy& k = f.part[s.part].copy[i]; put(o, int32_t(to)); for (V p : {k.at, k.u * k.sx, k.v * k.sy, k.w * k.sz}) put(o, p); }
  }
  put(o, uint64_t(tone.size())); fwrite(tone.data(), sizeof(Tone), tone.size(), o); for (size_t t : first_tone) put(o, uint64_t(t));
  put(o, uint32_t(frame.size())); for (auto& l : frame) { put(o, uint32_t(l.size())); for (auto& b : l) put(o, b); }
  for (auto& l : glass) sheets += l.size(); put(o, uint32_t(sheets)); for (auto& l : glass) for (auto& g : l) put(o, g);
  put(o, uint32_t(used.size())); for (size_t i = 0; i < used.size(); i++) { const auto& m = rooms.room[size_t(used[i])]; put(o, m.w); put(o, m.h); put(o, m.d); put(o, uint32_t(m.lamp.size())); for (auto& l : m.lamp) { put(o, l.at); put(o, l.r); put(o, l.flux); put(o, l.tint); put(o, int32_t(l.group)); } put(o, uint32_t(thing[i].size())); for (auto& t : thing[i]) put_solid(*t.solid, t.solid->mat, &t.at, -1, t.look); }
  uint32_t lamps = 0; for (auto& l : town.lamps) lamps += in({l.at[0], l.at[1], l.at[2]}); put(o, lamps);
  for (auto& l : town.lamps) if (in({l.at[0], l.at[1], l.at[2]})) { put(o, l.at); put(o, l.power); put(o, l.size); put(o, l.aim); put(o, l.edge); put(o, l.full); }
  if (fclose(o)) { perror(arg[1]); return 1; }
  fprintf(stderr, "DUMP %zu shapes, %zu solids stored, %zu never seen, %zu colours of copies, %zu windows, %zu sheets of glass, %zu frames, %zu rooms, %u lamps\n", shape.size(), total, unseen.load(), tone.size(), window.size(), sheets, frame.size(), used.size(), lamps); return 0;
}
}
int main(int n, char** arg) { if (n != 2 && n != 6) return fprintf(stderr, "usage: dump OUT [x0 z0 x1 z1]\n"), 2; return dump::run(n, arg); }
