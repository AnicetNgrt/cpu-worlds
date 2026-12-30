#include <chrono>
#include "json.h"
#include "vec.h"
namespace play {
static constexpr double G = 6.6743e-11;
static double mass(const Planet& p) { return p.density * 4 / 3 * PI * p.radius * p.radius * p.radius; }
static double part(double time, double period) { return 2 * PI * std::fmod(time / period, 1.); }
static Quat plane(const Planet& p) { return about({0, 0, 1}, p.node) * about({1, 0, 0}, p.incline); }
static Vec on_orbit(const Planet& p, double time) { double a = p.phase + part(time, p.year); return rotate(plane(p), {p.orbit * std::cos(a), p.orbit * std::sin(a), 0}); }

double shared_time() { return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count() - 1767225600.; }

Frame Planets::frame(int i, double time) const {
  const Planet& p = (*this)[i]; Frame f;
  double a = p.phase + part(time, p.year), locked = p.turn == p.year ? p.phase + PI : 0;  // locked: longitude 0 faces the middle
  Quat axis = plane(p) * about({0, 0, 1}, p.lean) * about({1, 0, 0}, p.tilt);
  f.rot = unit(axis * about({0, 0, 1}, locked + part(time, p.turn)));
  f.spin = rotate(axis, {0, 0, 2 * PI / p.turn});
  double v = 2 * PI * p.orbit / p.year;
  f.centre = on_orbit(p, time); f.speed = rotate(plane(p), {-v * std::sin(a), v * std::cos(a), 0});
  if (p.around >= 0) { Frame q = frame(p.around, time); f.centre += q.centre; f.speed += q.speed; }
  return f;
}
Vec Planets::between(int a, int b, double time) const {
  auto chain = [&](int i) { std::vector<int> c; for (; i >= 0; i = (*this)[i].around) c.push_back(i); return c; };
  auto ca = chain(a), cb = chain(b);
  while (!ca.empty() && !cb.empty() && ca.back() == cb.back()) ca.pop_back(), cb.pop_back();
  Vec v; for (int i : cb) v += on_orbit((*this)[i], time); for (int i : ca) v += -on_orbit((*this)[i], time);
  return v;
}
Vec Planets::sun(int i, double time) const { Frame f = frame(i, time); return unit(rotate(inverse(f.rot), -f.centre)); }
double Planets::hour(int i, double lon, double time) const {
  Vec s = sun(i, time); double h = 12 + (lon - std::atan2(s.y, s.x)) * 12 / PI; return h - 24 * std::floor(h / 24);
}

static const char* const NAMES[CPUW_PLANETS] = {"Pelagos", "Aurelia", "Cinder", "Vesper", "Glacia"};
static int planet_number(const std::string& name) {
  for (int i = 0; i < CPUW_PLANETS; i++) if (name == NAMES[i]) return i;
  throw std::runtime_error("no planet " + name);
}
Planets load_planets(const std::string& path) {
  Json j = Json::file(path); Planets all; auto& s = j["star"]; all.star = {s.num("mass_kg"), s.num("radius_m"), s.num("power_w")};
  for (auto& [_, p] : j["planets"].items) {
    Planet q{}; q.name = p["name"].text; q.radius = p.num("radius_m"); q.top = p.num("top_m"); q.density = p.num("density");
    q.gravity = G * mass(q) / (q.radius * q.radius); q.tilt = p.num("tilt_deg") * DEG; q.lean = p.num("lean_deg") * DEG;
    q.around = -1; const std::string& c = p["around"].text;
    for (size_t i = 0; i < all.size(); i++) if (all[i].name == c) q.around = int(i);
    if (q.around < 0 && c != "star") throw std::runtime_error(path + ": " + q.name + " circles " + c + ", which must come before it");
    q.orbit = p.num("orbit_m"); q.incline = p.num("incline_deg") * DEG; q.node = p.num("node_deg") * DEG; q.phase = p.num("phase_deg") * DEG;
    q.year = 2 * PI * std::sqrt(q.orbit * q.orbit * q.orbit / (G * (q.around < 0 ? all.star.mass : mass(all[q.around]))));
    q.turn = p["day_hours"].text == "locked" ? q.year : p.num("day_hours") * 3600;
    all.push_back(q);
  }
  if (all.size() != CPUW_PLANETS) throw std::runtime_error(path + ": wrong number of planets");
  for (int i = 0; i < CPUW_PLANETS; i++) if (all[i].name != NAMES[i]) throw std::runtime_error(path + ": planets must be in the order of frame.h");
  return all;
}

std::vector<Place> load_places(const std::string& path) {
  std::vector<Place> out; Json j = Json::file(path);
  for (auto& [_, p] : j.items)
    out.push_back({p["id"].text, p["name"].text, planet_number(p["planet"].text), p.num("lat") * DEG, p.num("lon", 0) * DEG, p.num("height"),
                   p.num("heading", 0) * DEG, p.num("pitch", 0) * DEG, p.num("zoom", 1), p.num("hour", NAN)});
  if (out.empty()) throw std::runtime_error(path + ": no places");
  return out;
}

void smooth(const Planets& all, std::span<const CpuwAsk> q, std::span<CpuwAnswer> a) {
  for (size_t i = 0; i < q.size(); i++) {
    Vec p{q[i].pos[0], q[i].pos[1], q[i].pos[2]}, n = unit(p);
    a[i] = {q[i].id, 1, length(p) - all[q[i].planet].radius, {n.x, n.y, n.z}, {}, 0};
  }
}

// ---- Flights

Flight load_flight(const std::string& path, const Planets& all) {
  Json j = Json::file(path); Flight f; f.id = j["id"].text; f.name = j["name"].text; f.planet = planet_number(j["planet"].text); f.planets = all;
  for (auto& [_, k] : j["keys"].items) {
    Flight::Key q{k.num("t"), k.num("lat") * DEG, k.num("lon") * DEG, k.num("height"), k.num("heading", 0) * DEG, k.num("pitch", 0) * DEG, k.num("zoom", 1), false, 0, 0, 0, 0, -1};
    if (auto* at = k.find("at")) {
      q.target = true;
      if (auto* p = at->find("planet")) q.at_planet = planet_number(p->text);
      else q.at_lat = at->num("lat") * DEG, q.at_lon = at->num("lon") * DEG, q.at_height = at->num("height", 0);
    }
    if (q.height <= 0 || q.zoom < 1 || q.zoom > 1000 || (!f.keys.empty() && q.t <= f.keys.back().t)) throw std::runtime_error(path + ": bad key at " + std::to_string(q.t) + " s");
    f.keys.push_back(q);
  }
  if (f.keys.size() < 2 || f.keys[0].t != 0) throw std::runtime_error(path + ": needs two keys, the first at 0 s");
  f.seconds = f.keys.back().t;
  double hour = j.num("hour"), turn = all[f.planet].turn; f.start = turn;  // the sun stands at that hour over the first key
  for (int i = 0; i < 5; i++) f.start += std::remainder(hour - all.hour(f.planet, f.keys[0].lon, f.start), 24.) / 24 * turn;
  return f;
}

// Slope at key i of a curve through all keys that never overshoots.
template <class F> static double slope(const std::vector<Flight::Key>& k, size_t i, F v) {
  if (i == 0 || i + 1 == k.size()) return 0;
  double a = (v(k[i]) - v(k[i - 1])) / (k[i].t - k[i - 1].t), b = (v(k[i + 1]) - v(k[i])) / (k[i + 1].t - k[i].t);
  return a * b <= 0 ? 0 : 2 * a * b / (a + b);
}
static double curve(double a, double b, double sa, double sb, double dt, double u) {
  double u2 = u * u, u3 = u2 * u; return a * (2 * u3 - 3 * u2 + 1) + b * (3 * u2 - 2 * u3) + dt * (sa * (u3 - 2 * u2 + u) + sb * (u3 - u2));
}
static double share_of_ground(double height) { return 1 - smoothstep(std::log(height / 5e4) / std::log(10.)); }

View Flight::at(double t) const {
  using K = const Key&;
  t = std::clamp(t, 0., seconds);
  size_t i = 0; while (i + 2 < keys.size() && t >= keys[i + 1].t) i++;
  K a = keys[i]; K b = keys[i + 1]; double dt = b.t - a.t, u = (t - a.t) / dt;
  auto along = [&](auto v) { return curve(v(a), v(b), slope(keys, i, v), slope(keys, i + 1, v), dt, u); };
  double height = std::exp(along([](K k) { return std::log(k.height); })), land = 0;
  if (!ground.empty()) {
    double x = t * 8; size_t n = ground.size(), g = std::min(size_t(x), n - 2); auto at = [&](size_t j) { return ground[std::min(j, n - 1)]; };
    double before = at(g ? g - 1 : 0), here = at(g), next = at(g + 1), after = at(g + 2);
    land = curve(here, next, (next - before) / 2, (after - here) / 2, 1, x - double(g)) * share_of_ground(height);
  }
  View v; v.planet = planet; v.time = start + t; v.zoom = std::exp(along([](K k) { return std::log(k.zoom); }));
  Vec up = direction(along([](K k) { return k.lat; }), along([](K k) { return k.lon; }));
  double radius = planets[planet].radius; v.pos = up * (radius + height + land);
  Vec east = east_of(up), north = cross(up, east);
  auto aim = [&](double heading, double pitch) { return (north * std::cos(heading) + east * std::sin(heading)) * std::cos(pitch) + up * std::sin(pitch); };
  auto look = [&](K k) {
    if (!k.target) return aim(k.heading, k.pitch);
    if (k.at_planet >= 0) return unit(rotate(inverse(planets.frame(planet, v.time).rot), planets.between(planet, k.at_planet, v.time)) - v.pos);
    return unit(direction(k.at_lat, k.at_lon) * (radius + k.at_height + k.at_ground) - v.pos);
  };
  Vec f;
  if (!a.target && !b.target) {  // both plain directions: one smooth curve, at rest where a target takes over
    bool free_a = i > 0 && !keys[i - 1].target, free_b = i + 2 < keys.size() && !keys[i + 2].target;
    auto turn = [&](auto p) { return curve(p(a), p(b), free_a ? slope(keys, i, p) : 0, free_b ? slope(keys, i + 1, p) : 0, dt, u); };
    f = aim(turn([](K k) { return k.heading; }), turn([](K k) { return k.pitch; }));
  } else {
    Vec from = look(a), to = look(b), axis = cross(from, to); double s = length(axis);
    f = s < 1e-12 ? from : rotate(about(axis * (1 / s), std::atan2(s, dot(from, to)) * smoothstep(u)), from);
  }
  v.rot = looking_along(up, f); v.fov_y = 2 * std::atan(std::tan(30 * DEG) / v.zoom);
  return v;
}

// Height of the first thing met on the way down, for many places at once.
static std::vector<double> drop(const Planets& all, const Surface& surface, int planet, const std::vector<Vec>& up, const std::vector<double>& time) {
  size_t n = up.size(); std::vector<double> h(n, all[planet].top); std::vector<CpuwAsk> q(n); std::vector<CpuwAnswer> a(n);
  for (int round = 0; round < 200; round++) {
    for (size_t i = 0; i < n; i++) { Vec p = up[i] * (all[planet].radius + h[i]); q[i] = {uint32_t(planet), uint32_t(i), time[i], {p.x, p.y, p.z}}; }
    surface(q, a); double far = 0;
    for (size_t i = 0; i < n; i++) if (a[i].kind) h[i] -= a[i].distance, far = std::max(far, std::fabs(a[i].distance));
    if (far < 0.01) break;
  }
  return h;
}
void Flight::settle(const Planets& all, const Surface& surface) {
  planets = all; ground.clear(); for (Key& k : keys) k.at_ground = 0;
  size_t n = size_t(std::ceil(seconds * 8)) + 1; std::vector<Vec> up(n), spot; std::vector<double> time(n), when; std::vector<size_t> who;
  for (size_t i = 0; i < n; i++) { View v = at(double(i) / 8); up[i] = unit(v.pos); time[i] = v.time; }
  for (size_t i = 0; i < keys.size(); i++) if (keys[i].target && keys[i].at_planet < 0) who.push_back(i), spot.push_back(direction(keys[i].at_lat, keys[i].at_lon)), when.push_back(start + keys[i].t);
  std::vector<double> g = drop(all, surface, planet, up, time), t = drop(all, surface, planet, spot, when), high = g, path(n, 0);
  for (size_t i = 0; i < who.size(); i++) keys[who[i]].at_ground = t[i];
  for (size_t i = 1; i < n; i++) path[i] = path[i - 1] + length(up[i] - up[i - 1]) * all[planet].radius;
  // Rise early enough for what lies ahead: never steeper than 0.7. Then widen by as much as the two averages blur.
  for (size_t i = 1; i < n; i++) high[i] = std::max(high[i], high[i - 1] - 0.7 * (path[i] - path[i - 1]));
  for (size_t i = n - 1; i--;) high[i] = std::max(high[i], high[i + 1] - 0.7 * (path[i + 1] - path[i]));
  auto widest = [&](const std::vector<double>& v, size_t r) {
    std::vector<double> out(n); for (size_t i = 0; i < n; i++) out[i] = *std::max_element(v.begin() + (i > r ? i - r : 0), v.begin() + std::min(n, i + r + 1)); return out;
  };
  auto average = [&](const std::vector<double>& v, size_t r) {
    std::vector<double> out(n);
    for (size_t i = 0; i < n; i++) { size_t from = i > r ? i - r : 0, to = std::min(n, i + r + 1); for (size_t j = from; j < to; j++) out[i] += v[j] / double(to - from); }
    return out;
  };
  ground = average(average(widest(high, 4), 2), 2);
}
}  // namespace play
