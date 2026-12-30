#include <iomanip>
#include <sstream>
#include "pilot.h"
namespace play {
namespace {
constexpr uint64_t STEP_NS = 1'000'000'000 / 120, LATE_NS = 250'000'000;
constexpr double ASK_EVERY = 1. / 60, ASK_AT_REST = 0.1;
double seconds(uint64_t ns) { return double(ns) * 1e-9; }
Vec vec(const double* p) { return {p[0], p[1], p[2]}; }

struct Queued { CpuwIntent in; uint64_t when, arrived; double lost; };  // lost: held time that jitter would swallow
struct Arrival { int place = -1; Vec up; int planet; double height, above, heading, pitch, zoom; bool falling, waiting; double asked; };
struct Route { Flight flight; uint64_t start; };
struct Player {
  uint32_t id; std::string identity; bool here = false;
  Pilot pilot; Air air; std::vector<Queued> inputs; std::unique_ptr<Route> route; Arrival arrival{};
  uint32_t number = 0; double page_at = 0, offset = INFINITY; uint64_t newest = 0, last_input = 0; double asked = -1; CpuwIntent before{};
};
struct Question { uint32_t id, player; int planet; Vec p; double t; uint64_t sent; bool arrival; };
}  // namespace

struct Game::State {
  Planets planets; std::vector<Place> places; std::vector<Player> players; std::vector<Mover> movers; uint64_t movers_at = 0;
  double time0, rate = 1; uint64_t ns0 = 0, last = 0; double delay = 0.02;
  std::array<Question, 4096> asked{}; uint32_t next_id = 1;

  double time(uint64_t now) const { return time0 + (seconds(now) - seconds(ns0)) * rate; }
  Player* find(uint32_t id) { return id && id <= players.size() ? &players[id - 1] : nullptr; }
  Vec mover_at(const Mover& m, double t) const { return vec(m.body.pos) + Vec{m.body.vel[0], m.body.vel[1], m.body.vel[2]} * ((t - seconds(movers_at)) * rate); }

  void put(Player& p, int planet, Vec pos, Quat rot, double zoom, bool stand) {
    Pilot q; q.held = p.pilot.held; q.planet = planet; q.pos = pos; q.rot = rot; q.zoom = std::log2(std::clamp(zoom, 1., 1000.));
    q.mode = stand ? Pilot::WALK : Pilot::FLY; p.pilot = q; p.air.clear(); p.asked = -1;
  }
  void travel(Player& p, int planet, double lat, double lon, double height, double heading, double pitch, double zoom) {
    double top = planets[planet].top; bool falling = height < top;
    p.arrival = {1, direction(lat, lon), planet, falling ? top : height, height, heading, pitch, zoom, falling, false, 0};
  }
  void arrive(Player& p, const Ball& b) {
    Arrival& a = p.arrival; a.waiting = false;
    if (a.falling) {
      a.height -= b.d;
      if (std::fabs(b.d) < 0.05) a.falling = false, a.height += a.above;
      return;
    }
    double need = std::min(0.5 * a.above, 5.);
    if (b.d < need) { a.height += need - b.d + 0.1; return; }
    put(p, a.planet, b.p, looking(a.up, a.heading, a.pitch), a.zoom, a.above < 2.5);
    p.route.reset(); p.air.add(b); a.place = -1;
  }

  // Runs a copy or the real pilot from one moment to another, with every input at its own time.
  void run(const Player& p, Pilot& q, uint64_t from, uint64_t to) const {
    uint64_t t = from;
    for (const Queued& i : p.inputs) {
      if (i.when > to) break;
      if (i.when > t) q.step(seconds(i.when - t), seconds(i.when), p.air, planets), t = i.when;
      if (i.lost > 0) q.step(i.lost, seconds(t), p.air, planets);
      q.take(i.in);
    }
    if (to > t) q.step(seconds(to - t), seconds(to), p.air, planets);
  }

  // Whoever comes closer to another planet than to its own is from then on measured from that one. Nothing moves on screen.
  void change_planet(Player& p, double t) {
    Pilot& q = p.pilot; double own = length(q.pos) - planets[q.planet].radius;
    if (own < planets[q.planet].radius) return;
    for (int i = 0; i < int(planets.size()); i++) {
      if (i == q.planet) continue;
      Hop h = hop(planets, q.planet, i, t); Vec there = h.point(q.pos);
      if (length(there) - planets[i].radius > 0.8 * own) continue;
      Vec drift = hop(planets, q.planet, i, t + 1).point(q.pos) - there;
      q.vel = rotate(h.rot, q.vel + q.carry) + drift; q.carry = q.safe = {}; q.pos = there; q.rot = unit(h.rot * q.rot); q.planet = i;
      for (Ball& b : p.air.balls) b.p = h.point(b.p), b.n = rotate(h.rot, b.n), b.speed = rotate(h.rot, b.speed), b.d *= 0.99;
      return;
    }
  }

  Ball ball(const Question& q, const CpuwAnswer& a) const {
    Ball b; b.p = q.p; b.n = unit(vec(a.normal)); b.d = a.distance; b.t = q.t; b.kind = a.kind;
    if (b.d > 1e6)  // other planets, which the engine may not count
      for (int i = 0; i < int(planets.size()); i++) if (i != q.planet)
        b.d = std::min(b.d, 0.99 * (length(q.p - hop(planets, q.planet, i, time0 + (q.t - seconds(ns0)) * rate).shift_back()) - planets[i].radius - planets[i].top));
    const Mover* owner = nullptr; double least = INFINITY; Vec touch = q.p - b.n * b.d;
    for (const Mover& m : movers) {
      if (m.planet != q.planet) continue;
      double top = (length(Vec{m.body.vel[0], m.body.vel[1], m.body.vel[2]}) + length(Vec{m.spin[0], m.spin[1], m.spin[2]}) * m.radius) * rate;
      Vec at = mover_at(m, q.t); if (length(q.p - at) - m.radius < b.d + top) b.closing = std::max(b.closing, top);
      if (a.kind != 4) continue;
      double off = length(touch - at) - m.radius, rank = off < 0 ? m.radius : 1e9 + off;  // the smallest thing that contains the spot
      if (rank < least) least = rank, owner = &m;
    }
    if (owner) {
      Vec spin{owner->spin[0], owner->spin[1], owner->spin[2]};
      b.speed = (Vec{owner->body.vel[0], owner->body.vel[1], owner->body.vel[2]} + cross(spin, touch - mover_at(*owner, q.t))) * rate; b.spin = dot(spin, unit(q.p)) * rate;
    }
    return b;
  }
};

Game::Game(Planets planets, std::vector<Place> places, double time) : s(new State) { s->planets = std::move(planets); s->places = std::move(places); s->time0 = time; }
Game::~Game() = default;
double Game::time(uint64_t now) const { return s->ns0 ? s->time(now) : s->time0; }
const std::vector<Place>& Game::places() const { return s->places; }
const Planets& Game::planets() const { return s->planets; }

void Game::clock(double time, double rate, uint64_t now) { s->time0 = time; s->rate = rate; s->ns0 = now; for (Player& p : s->players) p.air.clear(); }

uint32_t Game::join(std::string_view identity, uint64_t now) {
  if (!s->ns0) s->ns0 = s->last = now;
  Player* p = nullptr; for (Player& q : s->players) if (q.identity == identity) p = &q;
  if (!p) {
    p = &s->players.emplace_back(); p->id = uint32_t(s->players.size()); p->identity = identity;
    const Place& a = s->places[0]; double lon = std::isnan(a.hour) ? a.lon : a.lon + (a.hour - s->planets.hour(a.planet, a.lon, time(now))) * PI / 12; Vec up = direction(a.lat, lon);
    s->put(*p, a.planet, up * (s->planets[a.planet].radius + a.height), looking(up, a.heading, a.pitch), a.zoom, false);
  }
  p->here = true; p->number = 0; p->offset = INFINITY; p->inputs.clear(); p->pilot.held = p->before = {}; p->last_input = now;
  return p->id;
}
void Game::leave(uint32_t id) { if (Player* p = s->find(id)) p->here = false, p->inputs.clear(), p->pilot.held = {}, p->pilot.vel = {}, p->route.reset(), p->arrival.place = -1; }

void Game::input(uint32_t id, const CpuwIntent& in, uint64_t now) {
  Player* p = s->find(id); if (!p || !p->here || !std::isfinite(in.at) || (p->number && int32_t(in.number - p->number) <= 0)) return;
  bool first = p->number == 0; double arrived = seconds(now), gap = in.at - p->page_at;
  p->offset = std::min(p->offset + 1e-3 * std::clamp(gap, 0., 10.), arrived - in.at); p->page_at = in.at;  // the quickest message tells the two clocks apart
  double real = in.at + p->offset; uint64_t when = std::max({uint64_t(real * 1e9), s->last, p->last_input}); when = std::min(when, std::max(now, p->last_input));
  bool tap = !first && when == p->last_input && !std::equal(in.move, in.move + 3, p->before.move);
  bool idle = in.buttons == 0 && in.zoom == 0 && in.zooming == 0 && in.look[0] == 0 && in.look[1] == 0;
  for (int i = 0; i < 3; i++) idle = idle && in.move[i] == 0 && in.turn[i] == 0;
  if (p->route && !idle) p->route.reset();
  p->inputs.push_back({in, when, now, tap ? std::clamp(gap, 0., 0.05) : 0}); p->before = in; p->last_input = when; p->number = in.number;
}

bool Game::go(uint32_t id, std::string_view place) {
  Player* p = s->find(id); if (!p) return false;
  for (const Place& a : s->places) if (a.id == place) {
    double lon = std::isnan(a.hour) ? a.lon : a.lon + (a.hour - s->planets.hour(a.planet, a.lon, s->time(s->last))) * PI / 12;
    s->travel(*p, a.planet, a.lat, lon, a.height, a.heading, a.pitch, a.zoom); return true;
  }
  return false;
}
void Game::fly(uint32_t id, const Flight& f, uint64_t now) { if (Player* p = s->find(id)) p->route.reset(new Route{f, now}), p->arrival.place = -1; }
void Game::movers(std::vector<Mover> m, uint64_t now) { s->movers = std::move(m); s->movers_at = now; }

void Game::advance(uint64_t now) {
  if (!s->ns0) s->ns0 = s->last = now;
  if (now > s->last + LATE_NS) s->last = now - LATE_NS;  // after a long pause, do not replay it
  for (; s->last + STEP_NS <= now; s->last += STEP_NS) {
    uint64_t to = s->last + STEP_NS;
    for (Player& p : s->players) {
      if (!p.here) continue;
      if (p.route) {
        double t = seconds(to) - seconds(p.route->start); View v = p.route->flight.at(t); uint32_t planet = uint32_t(v.planet);
        if (p.pilot.planet != int(planet) || length(p.pilot.pos - v.pos) > 0 || p.pilot.mode != Pilot::FLY) s->put(p, v.planet, v.pos, v.rot, v.zoom, false);
        p.pilot.rot = v.rot; p.pilot.zoom = std::log2(v.zoom);
        if (t >= p.route->flight.seconds) p.route.reset();
        p.inputs.clear(); continue;
      }
      s->run(p, p.pilot, s->last, to); s->change_planet(p, s->time(to));
      for (const Queued& i : p.inputs) if (i.when <= to) p.newest = i.arrived;
      std::erase_if(p.inputs, [&](const Queued& i) { return i.when <= to; });
      if (p.pilot.trapped > 1.5 && p.arrival.place < 0) {  // buried, for instance by a new version of the world: up to the surface
        Vec u = unit(p.pilot.pos); s->travel(p, p.pilot.planet, std::asin(u.z), std::atan2(u.y, u.x), 2, 0, 0, 1);
      }
    }
  }
}

size_t Game::asks(uint64_t now, std::span<CpuwAsk> out) {
  size_t n = 0; double t = seconds(now), then = t + s->delay;
  auto ask = [&](Player& p, int planet, Vec at, bool arrival) {
    if (n == out.size()) return false;
    uint32_t id = s->next_id++; if (!s->next_id) s->next_id = 1;
    s->asked[id % s->asked.size()] = {id, p.id, planet, at, then, now, arrival};
    out[n++] = {uint32_t(planet), id, s->time(now) + s->delay * s->rate, {at.x, at.y, at.z}}; return true;
  };
  for (Player& p : s->players) {
    if (!p.here) continue;
    if (Arrival& a = p.arrival; a.place >= 0 && (!a.waiting || t - a.asked > 0.25))
      if (ask(p, a.planet, a.up * (s->planets[a.planet].radius + a.height), true)) a.waiting = true, a.asked = t;
    if (p.route || t - p.asked < (p.pilot.resting && s->movers.empty() ? ASK_AT_REST : ASK_EVERY) * 0.99) continue;
    std::array<Vec, 8> q; size_t k = p.pilot.questions(t, s->delay, p.air, q);
    for (size_t i = 0; i < k; i++) if (ask(p, p.pilot.planet, q[i], false)) p.asked = t;
  }
  return n;
}

void Game::answers(std::span<const CpuwAnswer> in, uint64_t now) {
  for (const CpuwAnswer& a : in) {
    Question& q = s->asked[a.id % s->asked.size()]; if (!a.id || q.id != a.id) continue;
    q.id = 0; Player* p = s->find(q.player); s->delay += (std::min(seconds(now - q.sent), 0.15) - s->delay) * 0.02;
    if (q.arrival) p->arrival.waiting = false;
    if (a.kind == 0 || !std::isfinite(a.distance) || !std::isfinite(a.normal[0] + a.normal[1] + a.normal[2])) continue;
    Ball b = s->ball(q, a);
    if (q.arrival) { if (p->arrival.place >= 0) s->arrive(*p, b); }
    else if (q.planet == p->pilot.planet) p->air.add(b);
  }
}

static Pilot ahead(const Pilot& q, double dt) { Pilot r = q; r.pos += (q.vel + q.carry) * dt; return r; }
static CpuwMover shown(const Pilot& q, uint32_t id) {
  Vec u = unit(q.pos), v = q.vel + q.carry, at = q.pos; Quat r = q.rot; bool person = q.mode == Pilot::WALK;
  if (person) at += u * (0.9 - q.legs), r = looking_along(u, unit(without(rotate(q.rot, {0, 0, -1}), u) + rotate(q.rot, {0, 1, 0}) * 1e-6));
  return {id, person ? CPUW_PERSON : CPUW_SHIP, {at.x, at.y, at.z}, {float(r.x), float(r.y), float(r.z), float(r.w)}, {float(v.x), float(v.y), float(v.z)}, CPUW_NOT_SOLID};
}

bool Game::camera(uint32_t id, uint64_t now, CpuwCamera& c) const {
  Player* p = s->find(id); if (!p || !p->here) return false;
  auto fill = [&](int planet, Vec pos, Quat r, double fov, double time) {
    c.planet = uint32_t(planet); c.pos[0] = pos.x; c.pos[1] = pos.y; c.pos[2] = pos.z; c.rot[0] = r.x; c.rot[1] = r.y; c.rot[2] = r.z; c.rot[3] = r.w; c.fov_y = fov; c.time = time;
  };
  c.mover_count = 0; c.input_ns = p->newest;
  if (p->route) { View v = p->route->flight.at(seconds(now) - seconds(p->route->start)); fill(v.planet, v.pos, v.rot, v.fov_y, v.time); return true; }
  Pilot q = p->pilot; s->run(*p, q, s->last, std::max(now, s->last)); double t = s->time(now);
  for (const Queued& i : p->inputs) if (i.when <= now) c.input_ns = i.arrived;
  fill(q.planet, q.pos, q.rot, q.fov(), t);

  std::vector<std::pair<double, CpuwMover>> near;
  auto add = [&](CpuwMover m, int planet) {
    if (planet != q.planet) {
      Hop h = hop(s->planets, planet, q.planet, t); Vec at = h.point(vec(m.pos)), v = rotate(h.rot, {m.vel[0], m.vel[1], m.vel[2]}); Quat r = h.rot * Quat{m.rot[0], m.rot[1], m.rot[2], m.rot[3]};
      m.pos[0] = at.x; m.pos[1] = at.y; m.pos[2] = at.z; m.vel[0] = float(v.x); m.vel[1] = float(v.y); m.vel[2] = float(v.z);
      m.rot[0] = float(r.x); m.rot[1] = float(r.y); m.rot[2] = float(r.z); m.rot[3] = float(r.w);
    }
    near.emplace_back(length(vec(m.pos) - q.pos), m);
  };
  for (const Mover& m : s->movers) {
    CpuwMover b = m.body; Vec at = s->mover_at(m, seconds(now)); b.pos[0] = at.x; b.pos[1] = at.y; b.pos[2] = at.z;
    Vec w{m.spin[0], m.spin[1], m.spin[2]}; double turn = length(w) * (seconds(now) - seconds(s->movers_at)) * s->rate;
    if (turn != 0) { Quat r = about(unit(w), turn) * Quat{b.rot[0], b.rot[1], b.rot[2], b.rot[3]}; b.rot[0] = float(r.x); b.rot[1] = float(r.y); b.rot[2] = float(r.z); b.rot[3] = float(r.w); }
    add(b, m.planet);
  }
  for (const Player& o : s->players) if (o.here && o.id != id) add(shown(ahead(o.pilot, seconds(now) - seconds(s->last)), o.id), o.pilot.planet);
  size_t n = std::min(near.size(), size_t(CPUW_MOVERS));
  std::partial_sort(near.begin(), near.begin() + long(n), near.end(), [](auto& a, auto& b) { return a.first < b.first; });
  for (size_t i = 0; i < n; i++) c.movers[i] = near[i].second;
  c.mover_count = uint32_t(n); return true;
}

Status Game::status(uint32_t id) const {
  Player* p = s->find(id); if (!p) return {};
  const Pilot& q = p->pilot; const Ball* b = p->air.nearest(q.pos, seconds(s->last));
  return {q.mode == Pilot::WALK, q.mode == Pilot::LAND, q.swimming, p->arrival.place >= 0, p->route != nullptr, q.planet, length(q.pos) - s->planets[q.planet].radius,
          length(q.vel + q.carry), std::exp2(q.zoom), b ? b->height(q.pos, seconds(s->last)) : 0, s->delay};
}
std::vector<Body> Game::snapshot() const {
  std::vector<Body> out; for (const Player& p : s->players) if (p.here) out.push_back({uint32_t(p.pilot.planet), 0, shown(p.pilot, p.id)}); return out;
}
std::string Game::save() const {
  std::ostringstream o; o << std::setprecision(17);
  for (const Player& p : s->players) { const Pilot& q = p.pilot; o << std::quoted(p.identity) << ' ' << q.planet << ' ' << q.pos.x << ' ' << q.pos.y << ' ' << q.pos.z << ' ' << q.rot.x << ' ' << q.rot.y << ' ' << q.rot.z << ' ' << q.rot.w << ' ' << q.zoom << ' ' << (q.mode == Pilot::WALK) << '\n'; }
  return o.str();
}
void Game::restore(const std::string& text) {
  std::istringstream in(text); std::string name; int planet; Vec v; Quat r; double zoom; bool walks;
  while (in >> std::quoted(name) >> planet >> v.x >> v.y >> v.z >> r.x >> r.y >> r.z >> r.w >> zoom >> walks) {
    if (planet < 0 || planet >= int(s->planets.size())) continue;
    Player& p = s->players.emplace_back(); p.id = uint32_t(s->players.size()); p.identity = name; s->put(p, planet, v, unit(r), std::exp2(zoom), walks);
  }
}
}  // namespace play
