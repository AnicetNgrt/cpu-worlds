// Compiled once per old city, with CITY = the path of that city's own civ-city.cpp. Writes everything mesh.cpp needs into one raw file:
// parts with their solids and copies, lamps, and what each solid looks like. The looks come from the old renderer's own trace(), so no colour is guessed.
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
struct Use { int part; V at, u, v, w; };                                                                                      // one place where a part stands, axes with scale
template <class T> void put(FILE* f, const T& v) { if (fwrite(&v, sizeof v, 1, f) != 1) { perror("dump"); exit(1); } }
static V turn(const Use& a, V q) { return a.u * q.x + a.v * q.y + a.w * q.z; }
// The generators come in several versions. Set a field only where it exists.
#define MAYBE(name, field, value) template <class T> auto name(T& v, int) -> decltype(void(v.field = value)) { v.field = value; } template <class T> void name(T&, long) {}
MAYBE(no_clock, clock, 0) MAYBE(no_still, still, nullptr) MAYBE(no_list, list, nullptr) MAYBE(no_store, kept, nullptr) MAYBE(no_more, more, 0) MAYBE(not_moved, moved, false)
static bool glows(int m) { return m == civ::Pane || m == civ::Shopfront || m == civ::Workpane || m == civ::Lamp; }

int run(int n, char** arg) {
  auto& town = civcity::place(); const civ::Forest& f = town.kit.lib.f; const int root = town.root;
  double region[4] = {-1e9, -1e9, 1e9, 1e9}; if (n >= 6) for (int i = 0; i < 4; i++) region[i] = atof(arg[2 + i]);
  auto in = [&](V p) { return p.x >= region[0] && p.z >= region[1] && p.x < region[2] && p.z < region[3]; };
  auto box_mid = [&](const civ::Copy& c) { auto& b = f.part[c.part].box; V m = (b.lo + b.hi) * .5; return c.at + c.u * (m.x * c.sx) + c.v * (m.y * c.sy) + c.w * (m.z * c.sz); };
  std::vector<int> solids, copies;
  for (size_t i = 0; i < f.part[root].solid.size(); i++) if (in(f.part[root].solid[i].c)) solids.push_back(int(i));
  for (size_t i = 0; i < f.part[root].copy.size(); i++) if (in(box_mid(f.part[root].copy[i]))) copies.push_back(int(i));

  // A shape is a part in one set of materials: `dress` numbers from the inside out. The town's own part is shape 0 and holds only the region.
  struct Shape { int part; std::vector<int> dress; std::vector<int> panes; std::vector<Use> uses; double count = 0; std::vector<std::pair<int, int>> child; std::vector<Look> look; };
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
  for (Shape& s : shape) for (size_t i = 0; i < count_of(s); i++) if (const int m = solid_of(s, i).mat; glows(m) && m != civ::Lamp) s.panes.push_back(int(i));
  // Every window has a room of its own behind it, so windows are asked one by one wherever they stand.
  struct Pane { Use at; const civ::Solid* solid; Look look; }; std::vector<Pane> pane;
  // Up to four real places of every shape, chosen evenly among all, to ask for its looks.
  std::function<void(int, const Use&, int)> visit = [&](int s, const Use& at, int depth) {
    Shape& q = shape[s]; q.count++; if (q.uses.size() < 4) q.uses.push_back(at); else if (size_t k = size_t(dice() % uint64_t(q.count)); k < 4) q.uses[k] = at;
    for (int i : q.panes) pane.push_back({at, &solid_of(q, size_t(i)), {}});
    for (auto& [i, to] : q.child) { const civ::Copy& c = f.part[q.part].copy[i]; visit(to, {to, at.at + turn(at, c.at), turn(at, c.u) * c.sx, turn(at, c.v) * c.sy, turn(at, c.w) * c.sz}, depth + 1); }
  };
  visit(0, {0, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, 0);

  // Ask the old renderer. A view by day, one in the evening and one late at night, all without lamps, people and stored pictures.
  Camera cam{}; cam.w = 1920; cam.h = 1080; cam.tanHalf = .55f; cam.nearBody = 0; const V eye = (town.origin + town.outside((town.box.lo + town.box.hi) * .5)) * 1e-6; cam.nearEye[0] = eye.x; cam.nearEye[1] = eye.y; cam.nearEye[2] = eye.z;
  const V ahead = town.outside({0, 0, 1}), right = town.outside({1, 0, 0}), up = town.outside({0, 1, 0}); auto vec = [](V p) { return Vec{float(p.x), float(p.y), float(p.z)}; }; cam.forward = vec(ahead); cam.right = vec(right); cam.up = vec(up);
  const float sun[3] = {float(up.x), float(up.y), float(up.z)}; const auto view = civcity::prepare(cam, sun, sun, .005f, .005f); if (!view) { fprintf(stderr, "no view\n"); return 1; }
  auto empty = std::make_shared<civcity::Crowd>(); no_clock(*empty, 0);
  struct Job { int shape; size_t from, to; }; std::vector<Job> job; size_t total = 0;
  for (size_t s = 0; s < shape.size(); s++) { size_t c = count_of(shape[s]); shape[s].look.resize(c); total += c; for (size_t i = 0; i < c; i += 256) job.push_back({int(s), i, std::min(c, i + 256)}); }
  for (size_t i = 0; i < pane.size(); i += 256) job.push_back({-1, i, std::min(pane.size(), i + 256)});
  std::atomic<size_t> next{0}, unseen{0}; std::vector<std::thread> crew;
  auto work = [&] {
    auto day = *view; day.forms = empty; no_store(day, 0); no_still(day, 0); no_list(day, 0); day.open = 0; no_more(day, 0); day.sun[0] = day.sun[1] = {0, 1, 0}; day.hour = 12.5;
    auto evening = day; evening.sun[0] = evening.sun[1] = {0, -.6, .8}; evening.hour = 21; auto late = evening; late.hour = 2.5;
    std::mt19937 r; auto some = [&] { return (r() >> 8) * (1. / (1 << 24)); }; auto rays = std::make_unique<civcity::Rays>(); auto hits = std::make_unique<civcity::Hits>();
    auto look_at = [&](const civ::Solid& q, const Use* uses, size_t many, Look& l) {
      const bool shines = glows(q.mat); double sum[11] = {}; int got = 0;
      for (int t = 0; t < 40 && got < 4; t++) {
        const Use& a = uses[size_t(t) % many]; auto way = [&] { return some() * 1.7 - .85; };
        V k; k.x = way(); k.y = way(); k.z = way(); const int face = int(some() * 3); (face == 0 ? k.x : face == 1 ? k.y : k.z) = some() < .5 ? -1 : 1;
        const V local = q.c + q.u * (k.x * q.h.x) + q.v * (k.y * q.h.y) + q.w * (k.z * q.h.z), target = a.at + turn(a, local);
        V out = turn(a, (face == 0 ? q.u * k.x : face == 1 ? q.v * k.y : q.w * k.z)).unit(), lean; lean.x = way(); lean.y = way(); lean.z = way(); out = (out + lean * .35).unit();
        const double back = .08 + .6 * some(); const V o = target + out * back, d = out * -1; civ::Found h; h.t = back + 2 * q.reach().size() + .5;
        if (!f.trace(root, o, d, 1e-4, h) || h.what != &q) continue;
        const V world = town.outside(d); rays->d[0][0] = float(world.x); rays->d[1][0] = float(world.y); rays->d[2][0] = float(world.z);
        const double wide = std::clamp(2 * std::max({q.h.x, q.h.y, q.h.z}) * .3, .02, .4); rays->far[0] = 3e9f; rays->pixel[0] = float(wide / h.t); not_moved(*rays, 0);
        auto ask = [&](auto& v) { v.eye = o; std::memset(hits.get(), 0, sizeof *hits); return civcity::trace(v, *rays, 1, *hits) & 1; };
        if (!ask(day)) continue;
        for (int c = 0; c < 3; c++) sum[c] += hits->colour[c][0]; sum[3] += hits->rough[0]; sum[4] += hits->metal[0]; got++;
        if (shines) { if (ask(evening)) for (int c = 0; c < 3; c++) sum[5 + c] += hits->glow[c][0]; if (ask(late)) for (int c = 0; c < 3; c++) sum[8 + c] += hits->glow[c][0]; }
      }
      l.seen = got; if (!got) { unseen++; return; }
      for (int c = 0; c < 3; c++) l.colour[c] = float(sum[c] / got), l.evening[c] = float(sum[5 + c] / got * 250 / M_PI), l.late[c] = float(sum[8 + c] / got * 250 / M_PI);
      l.rough = float(sum[3] / got); l.metal = float(sum[4] / got);
    };
    for (size_t j; (j = next++) < job.size();) {
      r.seed(unsigned(j) * 7919 + 1); const Job& w = job[j];
      if (w.shape < 0) { for (size_t i = w.from; i < w.to; i++) look_at(*pane[i].solid, &pane[i].at, 1, pane[i].look); continue; }
      Shape& s = shape[size_t(w.shape)]; for (size_t i = w.from; i < w.to; i++) look_at(solid_of(s, i), s.uses.data(), s.uses.size(), s.look[i]);
    }
  };
  for (unsigned i = 0; i < std::max(1u, std::thread::hardware_concurrency()); i++) crew.emplace_back(work); for (auto& t : crew) t.join();

  FILE* o = fopen(arg[1], "wb"); if (!o) { perror(arg[1]); return 1; }
  fwrite("CITYRAW2", 8, 1, o); for (V p : {town.origin, town.east, town.up, town.north}) put(o, p);
  put(o, uint32_t(shape.size()));
  for (const Shape& s : shape) {
    const size_t c = count_of(s); put(o, int32_t(s.part)); put(o, uint32_t(c)); put(o, uint32_t(s.child.size())); put(o, double(s.count));
    for (size_t i = 0; i < c; i++) {
      const civ::Solid& q = solid_of(s, i); int m = q.mat; for (int d : s.dress) m = civ::dressed(d, m);
      put(o, int32_t(q.kind)); put(o, int32_t(m)); for (V p : {q.c, q.u, q.v, q.w, q.h}) put(o, p); for (double k : q.s) put(o, k); put(o, s.look[i]);
    }
    for (auto& [i, to] : s.child) { const civ::Copy& k = f.part[s.part].copy[i]; put(o, int32_t(to)); for (V p : {k.at, k.u * k.sx, k.v * k.sy, k.w * k.sz}) put(o, p); }
  }
  put(o, uint32_t(pane.size()));
  for (const Pane& p : pane) { const civ::Solid& q = *p.solid; put(o, p.at.at + turn(p.at, q.c)); put(o, turn(p.at, q.u) * q.h.x); put(o, turn(p.at, q.v) * q.h.y); put(o, turn(p.at, q.w) * q.h.z); put(o, p.look); }
  uint32_t lamps = 0; for (auto& l : town.lamps) lamps += in({l.at[0], l.at[1], l.at[2]}); put(o, lamps);
  for (auto& l : town.lamps) if (in({l.at[0], l.at[1], l.at[2]})) { put(o, l.at); put(o, l.power); put(o, l.size); put(o, l.aim); put(o, l.edge); put(o, l.full); }
  if (fclose(o)) { perror(arg[1]); return 1; }
  fprintf(stderr, "DUMP %zu shapes, %zu solids stored, %zu never seen, %zu windows, %u lamps\n", shape.size(), total, unseen.load(), pane.size(), lamps); return 0;
}
}
int main(int n, char** arg) { if (n != 2 && n != 6) return fprintf(stderr, "usage: dump OUT [x0 z0 x1 z1]\n"), 2; return dump::run(n, arg); }
