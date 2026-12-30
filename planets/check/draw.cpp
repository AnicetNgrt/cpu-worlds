// Offline pictures of simulated or measured land, for judging and not for speed. Every ray walks over the height tiles.
// draw <planet> <data folder or -> <level of the World> <tiles folder or -> <out folder> <latitude> <longitude> [name=value ...]
//   at=all or 1,2,...24   distances of contracts/planet-state.md, 1 is 30 cm     view=both, down or slant
//   size=960x540   heading=0 (degrees from north, slant only)   sun=315,35 (from north toward east, above the horizon)   air=1 or 0
//   colour=0 or 1   1 also writes NN-down-colour.ppm, painted by materials/ from the layers of the tiles
// Writes NN-down.ppm and NN-slant.ppm in bare grey, and beside each a .spots file that says which place every eighth pixel shows.
#include <chrono>
#include <cstdlib>
#include <cstring>
#include "../materials/material.hpp"
#include "land.hpp"
using namespace cw;
namespace {
constexpr double DISTANCE[24] = {0.3, 0.67, 1.5, 3.3, 7.4, 16, 37, 82, 180, 405, 900, 2e3, 4.5e3, 1e4, 2.2e4, 5e4, 1.1e5, 2.45e5, 5.5e5, 1.2e6, 2.7e6, 6e6, 1.35e7, 3e7};
constexpr double RAD = 0.01745329251994329577, HIGH = 30'000, FOV = 45 * RAD;  // HIGH: no land is higher
struct Air { double height, haze_height; V3 blue; double haze; };                // scattering per metre at the ground
struct Colour { double r, g, b; };
Colour operator+(Colour a, Colour b) { return {a.r + b.r, a.g + b.g, a.b + b.b}; }
Colour operator*(Colour a, Colour b) { return {a.r * b.r, a.g * b.g, a.b * b.b}; }
Colour operator*(Colour a, double s) { return {a.r * s, a.g * s, a.b * s}; }
Colour fade(Colour depth) { return {std::exp(-depth.r), std::exp(-depth.g), std::exp(-depth.b)}; }

struct Picture {
  Land& land; const V3 sun; const bool air; const int w, h; double pixel = 0;  // pixel: its angle
  V3 eye{}, ahead{}, right{}, up{};
  const double R = land.radius;
  const Air gas = {7500, 1300, {5.8e-6, 13.5e-6, 33.1e-6}, 6e-6};

  struct Hit { bool land; double far; V3 dir; double height; int level; };

  // First land along a ray. Steps shrink near the ground; land steeper than 2:1 is caught by halving the last step.
  Hit walk(V3 from, V3 d, double start, double width, double grow, double* open = nullptr) {
    double b = dot(from, d), c = dot(from, from), top = R + HIGH, t = start, end = 1e30, q = b * b - c + top * top;
    if (q < 0) return {false, 0, {}, 0, 0};
    q = std::sqrt(q); end = -b + q; t = std::max(t, -b - q); if (end < t) return {false, 0, {}, 0, 0};
    double before = t;
    while (t < end) {
      V3 p = from + d * t; double r = length(p), size = width + grow * t; int level = land.level_for(size);
      V3 u = p * (1 / r); double gap = r - R;
      if (gap > 0.6 * HIGH) level = land.level_for(std::max(size, 2000.0));
      gap -= land.top(u, level);
      if (gap > 40 * size && level) { int rough = land.level_for(gap * 0.05); if (rough < level) gap = std::clamp(r - R - land.top(u, rough), size, gap); }  // only the fine land can stop a ray
      if (gap <= 0) {
        level = land.level_for(size);
        for (int k = 0; k < 12; k++) { double m = (before + t) / 2; V3 s = from + d * m; double l = length(s); (l - R < land.top(s * (1 / l), level) ? t : before) = m; }
        p = from + d * t; r = length(p); return {true, t, p * (1 / r), r - R, level};
      }
      if (open) *open = std::min(*open, gap / (t * 0.0047));  // the sun is a disc 0.0047 radians in radius
      double down = dot(u, d), along = std::sqrt(std::max(0.0, 1 - down * down));
      before = t; t += std::max(0.5 * size, gap / std::max(0.3, 2 * along - down));
    }
    return {false, 0, {}, 0, 0};
  }
  double shine(V3 u, double height, int level) {  // 0 in shadow, 1 in full sun
    if (dot(u, sun) < -0.2) return 0;
    double open = 1, size = land.cell(level);
    return walk(u * (R + height + 0.05 * size), sun, size, size, 0.009, &open).land ? 0 : std::clamp(open, 0.0, 1.0);
  }
  static void axes(V3 u, V3& east, V3& north) { east = Grid::east(u); north = cross(u, east); }
  V3 normal(V3 u, int level) {
    V3 e, n; axes(u, e, n); double s = land.cell(level), k = s / R;
    double ge = (land.top(unit(u + e * k), level) - land.top(unit(u - e * k), level)) / (2 * s), gn = (land.top(unit(u + n * k), level) - land.top(unit(u - n * k), level)) / (2 * s);
    return unit(u - e * ge - n * gn);
  }
  // Light from the open sky on a slope, 0 to 1: the sky above the highest land in 8 directions, brighter toward the sun.
  double sky(V3 u, double height, V3 face, int level) {
    V3 e, n; axes(u, e, n); double sum = 0, all = 0; const double near = land.cell(level) * 1.5;
    for (int k = 0; k < 8; k++) {
      double a = (k + 0.5) * 45 * RAD, rise = 0; V3 d = e * std::cos(a) + n * std::sin(a);
      for (int i = 0; i < 9 && level - i >= 0; i++) { double s = near * (1 << i); rise = std::max(rise, (land.top(unit(u + d * (s / R)), level - i) - height) / s); }
      double sine = rise / std::sqrt(1 + rise * rise), middle = (1 + sine) / 2, weight = 1 + 0.8 * dot(d, sun);
      sum += weight * (1 - sine) * std::max(0.0, dot(face, d * std::sqrt(1 - middle * middle) + u * middle)) * 2, all += weight;
    }
    return sum / all;
  }
  double depth(double height, double cosine, double scale) const {  // air between a point and space, in metres of ground-level air
    double x = (R + height) / scale, c = std::fabs(cosine), slant = std::sqrt(M_PI_2 * x); slant /= (slant - 1) * c + 1;
    if (cosine >= 0) return scale * std::exp(-height / scale) * slant;
    double low = (R + height) * std::sqrt(std::max(0.0, 1 - c * c)) - R; if (low < -2000) return 1e9;
    return 2 * scale * std::exp(-low / scale) * std::sqrt(M_PI_2 * x) - scale * std::exp(-height / scale) * slant;
  }
  Colour thickness(double thin, double haze) const { return {gas.blue.x * thin + gas.haze * haze * 1.1, gas.blue.y * thin + gas.haze * haze * 1.1, gas.blue.z * thin + gas.haze * haze * 1.1}; }
  Colour sunlight(V3 u, double height) const { double c = dot(u, sun); return air ? fade(thickness(depth(height, c, gas.height), depth(height, c, gas.haze_height))) : Colour{1, 1, 1}; }
  Colour skylight(V3 u) const { double c = std::clamp(dot(u, sun) + 0.1, 0.0, 1.0); return air ? Colour{0.10, 0.128, 0.175} * std::sqrt(c) : Colour{0, 0, 0}; }

  Colour through_air(V3 d, double far, Colour behind) const {
    double b = dot(eye, d), c = dot(eye, eye), top = R + 70'000, q = b * b - c + top * top; if (!air || q < 0) return behind;
    double from = std::max(0.0, -b - std::sqrt(q)), to = std::min(far, -b + std::sqrt(q)); if (to <= from) return behind;
    double low = std::clamp(-b, from, to); Colour depth_so_far{0, 0, 0}, light{0, 0, 0};  // steps are finest where the air is thickest
    const double m = dot(d, sun), thin_phase = 0.0597 * (1 + m * m), haze_phase = 0.0796 * (1 - 0.58) / std::pow(1.58 - 1.52 * m + 0.02, 1.5);
    constexpr int STEPS = 24; double at = from;
    for (int i = 1; i <= STEPS; i++) {
      double f = double(i) / STEPS, to_here = low > from && low < to ? (f < 0.5 ? low - (low - from) * std::pow(1 - 2 * f, 2) : low + (to - low) * std::pow(2 * f - 1, 2)) : low >= to ? to - (to - from) * std::pow(1 - f, 2) : from + (to - from) * f * f;
      double step = to_here - at; if (step <= 0) continue;
      V3 p = eye + d * (at + step / 2); double r = length(p), high = std::max(0.0, r - R), thin = std::exp(-high / gas.height) * step, haze = std::exp(-high / gas.haze_height) * step; at = to_here;
      Colour add = thickness(thin, haze), sunny = sunlight(p * (1 / r), high); Colour mid = fade(depth_so_far + add * 0.5), soft = skylight(p * (1 / r)) * 0.25;
      light = light + mid * (sunny * Colour{gas.blue.x * thin * thin_phase + gas.haze * haze * haze_phase, gas.blue.y * thin * thin_phase + gas.haze * haze * haze_phase, gas.blue.z * thin * thin_phase + gas.haze * haze * haze_phase} + soft * add);
      depth_so_far = depth_so_far + add;
    }
    return behind * fade(depth_so_far) + light * M_PI;
  }
  // Colour of the ground itself, from materials/. The rule for water here is only for judging pictures: what the bed sends back through the water.
  void paint(const Hit& hit, V3& face, double width, Colour& albedo, double& mirror, double& rough, Colour& glow, double& lit, double& open) {
    double x, y; const Node& n = land.under(land.spot(hit.dir, hit.level), hit.level, x, y); const Tile& t = n.tile; const double fx = std::floor(x), fy = std::floor(y), ax = x - fx, ay = y - fy;
    const int c = Tile::at(int(fx), int(fy)), nearest = Tile::at(int(std::floor(x + 0.5)), int(std::floor(y + 0.5))); material::Spot s{}; material::Look out;
    auto mean = [&](L l) { return t.has(l) ? float((1 - ay) * ((1 - ax) * t.get(l, c) + ax * t.get(l, c + 1)) + ay * ((1 - ax) * t.get(l, c + SIDE) + ax * t.get(l, c + SIDE + 1))) : 0.f; };
    V3 p = hit.dir * ((R + hit.height) * 64); auto put = [](material::F& f, double v) { f = f * 0 + float(v); };
    s.x += int(std::floor(p.x)), s.y += int(std::floor(p.y)), s.z += int(std::floor(p.z)); put(s.fx, p.x - std::floor(p.x)), put(s.fy, p.y - std::floor(p.y)), put(s.fz, p.z - std::floor(p.z));
    put(s.pixel, width), put(s.nx, face.x), put(s.ny, face.y), put(s.nz, face.z), put(s.ux, hit.dir.x), put(s.uy, hit.dir.y), put(s.uz, hit.dir.z), put(s.sx, sun.x), put(s.sy, sun.y), put(s.sz, sun.z);
    s.rock += int(t.get(L::rock, nearest)), s.plant += int(t.get(L::plant, nearest)), s.cause += int(t.get(L::cause, nearest));
#define TAKE(name) put(s.name, mean(L::name));
    TAKE(surface_age) TAKE(loose) TAKE(grain) TAKE(sorting) TAKE(roundness) TAKE(soil) TAKE(dust) TAKE(wetness) TAKE(snow) TAKE(snow_density) TAKE(snow_age) TAKE(ice) TAKE(warmth) TAKE(rain)
    TAKE(cover) TAKE(plant_health) TAKE(lichen) TAKE(heat) TAKE(sulphur) TAKE(melt) TAKE(water) TAKE(wind_e) TAKE(wind_n) TAKE(bed_e) TAKE(bed_n) TAKE(bed_thickness) TAKE(bed_height) TAKE(crack_spacing)
    put(s.crack_direction, t.has(L::crack_direction) ? t.get(L::crack_direction, nearest) : 0);
#undef TAKE
    material::look(s, out); lit *= out.sunlit[0], open *= out.open[0]; albedo = {out.red[0], out.green[0], out.blue[0]}, mirror = out.mirror[0], rough = out.roughness[0], glow = Colour{out.glow_red[0], out.glow_green[0], out.glow_blue[0]} * 2e-5; face = unit({out.nx[0], out.ny[0], out.nz[0]});  // now with the small shapes
    if (double depth = mean(L::water); depth > 0) { Colour kept = fade(Colour{0.35, 0.07, 0.03} * (2 * depth)); albedo = albedo * kept + Colour{0.008, 0.025, 0.045} * Colour{1 - kept.r, 1 - kept.g, 1 - kept.b}; }
  }
  Colour look(double px, double py, Hit& hit, Colour* painted) {
    double s = 2 * std::tan(FOV / 2) / h; V3 d = unit(ahead + right * ((px - w / 2.0) * s) + up * ((h / 2.0 - py) * s));
    hit = walk(eye, d, 0, 0, pixel); Colour c{0, 0, 0}, full{0, 0, 0};
    if (hit.land) {
      const bool wet = land.wet(hit.dir, hit.level);
      V3 face = wet ? hit.dir : normal(hit.dir, hit.level); double lit = dot(face, sun) > -0.3 ? shine(hit.dir, hit.height, hit.level) : 0, open = sky(hit.dir, hit.height, face, hit.level);
      Colour from_sun = sunlight(hit.dir, hit.height), from_sky = skylight(hit.dir);
      auto light = [&](V3 face, double lit, double open) { return from_sun * (lit * std::max(0.0, dot(face, sun))) + from_sky * open + from_sun * (0.08 * (1 - open) * std::max(0.0, dot(hit.dir, sun))) + Colour{1, 1, 1} * (air ? 0 : 0.01 * open); };
      auto gloss = [&](V3 face, double base, double rough) {  // sun and sky mirrored
        V3 half = unit(sun - d); double tilt = 1 - std::pow(std::max(0.0, dot(half, face)), 2), a = std::max(0.02, rough * rough), fresnel = base + (1 - base) * std::pow(1 - std::max(0.0, -dot(d, face)), 5) * (1 - 0.8 * rough);
        return from_sky * (2 * fresnel * open) + from_sun * (std::exp(-tilt / a) / (4 * a) * std::min(fresnel, 0.3) * lit);
      };
      c = light(face, lit, open) * (wet ? 0.10 : 0.45); if (wet) c = c + gloss(face, 0.02, 0.2);
      if (painted) { Colour albedo, glow; double mirror, rough, sunny = lit, clear = open; V3 small = face; paint(hit, small, std::max(hit.far * pixel, 1e-4) / std::sqrt(std::clamp(-dot(d, face), 0.05, 1.0)), albedo, mirror, rough, glow, sunny, clear); full = (wet ? light(face, lit, open) : light(small, sunny, clear)) * albedo + glow + (wet ? gloss(face, 0.02, 0.2) : gloss(small, mirror, rough)); }
    }
    if (painted) *painted = through_air(d, hit.land ? hit.far : 1e30, full);
    return through_air(d, hit.land ? hit.far : 1e30, c);
  }
};
void place_eye(Picture& p, V3 spot, double distance, bool slant, double heading) {
  Land& land = p.land; double width = distance * p.pixel; int level = land.level_for(width); double ground = land.top(spot, level); V3 e, n; Picture::axes(spot, e, n);
  V3 at = spot * (p.R + ground);
  if (!slant) { p.eye = at + spot * distance; p.ahead = spot * -1; p.up = n; p.right = e; return; }
  double best = -1; V3 chosen{}, course{};
  for (double tilt = 20; tilt <= 60 && best < 0.999; tilt += 10) for (int k = 0; k < 8 && best < 0.999; k++) {  // turn, then rise, until nothing stands in the way
    double a = (heading + (k + 1) / 2 * (k % 2 ? 45 : -45)) * RAD; V3 to = n * std::cos(a) + e * std::sin(a), eye = at + (spot * std::sin(tilt * RAD) - to * std::cos(tilt * RAD)) * distance; double clear = 1;
    for (double f = 0; f < 0.9; f += 0.05) { V3 q = eye + (at - eye) * f; double r = length(q); if (r - p.R < land.top(q * (1 / r), level) + (1 - f) * distance * 0.06) { clear = f; break; } }
    if (clear > best || best < 0) best = clear, chosen = eye, course = to;
  }
  p.eye = chosen; double r = length(chosen); V3 zenith = chosen * (1 / r); course = unit(course - zenith * dot(course, zenith)); p.right = cross(course, zenith);
  double dip = std::acos(std::min(1.0, p.R / r)), target = std::atan2(-dot(at - chosen, zenith), dot(at - chosen, course));  // angles below level
  double look = std::max(dip + 0.32 * FOV, std::min(target, dip + 0.32 * FOV));
  p.ahead = course * std::cos(look) - zenith * std::sin(look); p.up = cross(p.right, p.ahead);
}
std::string option(int argc, char** argv, const char* name, const char* otherwise) {
  for (int i = 8; i < argc; i++) if (size_t n = strlen(name); !strncmp(argv[i], name, n) && argv[i][n] == '=') return argv[i] + n + 1;
  return otherwise;
}
}  // namespace
int main(int argc, char** argv) {
  if (argc < 8) return fprintf(stderr, "usage: see the top of draw.cpp\n"), 2;
  int planet = 0; while (planet < PLANETS && strcmp(NAME[planet], argv[1])) planet++;
  if (planet == PLANETS) return fprintf(stderr, "no planet %s\n", argv[1]), 2;
  auto folder = [&](int i) { return strcmp(argv[i], "-") ? std::string(argv[i]) : std::string(); };
  Land land(Planet(planet), folder(2), atoi(argv[3]), folder(4)); std::string out = argv[5]; std::filesystem::create_directories(out);
  double lat = atof(argv[6]) * RAD, lon = atof(argv[7]) * RAD; V3 spot{std::cos(lat) * std::cos(lon), std::cos(lat) * std::sin(lon), std::sin(lat)}, e, n; Picture::axes(spot, e, n);
  auto opt = [&](const char* name, const char* other) { return option(argc, argv, name, other); };
  int w, h; double az, high; if (sscanf(opt("size", "960x540").c_str(), "%dx%d", &w, &h) != 2 || sscanf(opt("sun", "315,35").c_str(), "%lf,%lf", &az, &high) != 2) return 2;
  az *= RAD, high *= RAD; bool still = planet == CINDER || planet == MOON; V3 sun = spot * std::sin(high) + (n * std::cos(az) + e * std::sin(az)) * std::cos(high);
  const bool colour = opt("colour", "0") == "1"; std::string at = opt("at", "all"), view = opt("view", "both"); bool air = opt("air", still ? "0" : "1") == "1";
  std::vector<int> list; if (at == "all") for (int i = 1; i <= 24; i++) list.push_back(i); else for (size_t i = 0; i < at.size(); i = at.find(',', i) == std::string::npos ? at.size() : at.find(',', i) + 1) list.push_back(std::clamp(atoi(at.c_str() + i), 1, 24));
  for (int i : list) for (bool slant : {false, true}) {
    if ((slant && view == "down") || (!slant && view == "slant")) continue;
    auto began = std::chrono::steady_clock::now(); Picture p{land, sun, air, w, h}; p.pixel = FOV / h; place_eye(p, spot, DISTANCE[i - 1], slant, atof(opt("heading", "0").c_str()));
    std::vector<unsigned char> rgb(size_t(w) * h * 3), paint(colour ? rgb.size() : 0); struct Place { double x, y, z; float height; int32_t level; }; std::vector<Place> places(size_t(w / 8) * (h / 8));
#pragma omp parallel for schedule(dynamic, 1) collapse(2)
    for (int ty = 0; ty < (h + 31) / 32; ty++) for (int tx = 0; tx < (w + 31) / 32; tx++)
      for (int y = ty * 32; y < std::min(h, ty * 32 + 32); y++) for (int x = tx * 32; x < std::min(w, tx * 32 + 32); x++) {
        Colour c{0, 0, 0}, full{0, 0, 0}, one; Picture::Hit hit; for (int k = 0; k < 4; k++) { c = c + p.look(x + (k % 2 ? 0.75 : 0.25), y + (k / 2 ? 0.75 : 0.25), hit, colour ? &one : nullptr) * 0.25; if (colour) full = full + one * 0.25; }
        double grey = 0.3 * c.r + 0.5 * c.g + 0.2 * c.b; auto tone = [](double v) { return (unsigned char)(255 * std::pow(std::min(1.0, 1 - std::exp(-2 * v)), 1 / 2.2) + 0.5); };
        for (int k = 0; k < 3; k++) rgb[(size_t(y) * w + x) * 3 + k] = tone(grey);
        if (colour) { const double v[3] = {full.r, full.g, full.b}; for (int k = 0; k < 3; k++) paint[(size_t(y) * w + x) * 3 + k] = tone(1.6 * v[k]); }
        if (x % 8 == 4 && y % 8 == 4 && x / 8 < w / 8 && y / 8 < h / 8) places[size_t(y / 8) * (w / 8) + x / 8] = {hit.dir.x, hit.dir.y, hit.dir.z, float(hit.height), hit.land ? hit.level : -1};
      }
    char name[32]; snprintf(name, sizeof name, "/%02d-%s", i, slant ? "slant" : "down");
    auto save = [&](const char* kind, const std::vector<unsigned char>& pic) { FILE* f = fopen((out + name + kind + ".ppm").c_str(), "wb"); if (!f) throw std::runtime_error("cannot write in " + out); fprintf(f, "P6\n%d %d\n255\n", w, h); fwrite(pic.data(), 1, pic.size(), f); fclose(f); };
    save("", rgb); if (colour) save("-colour", paint);
    FILE* f = fopen((out + name + ".spots").c_str(), "wb"); if (!f) return 1; fwrite(places.data(), sizeof(Place), places.size(), f); fclose(f);
    printf("%s %g m, %.1f s, %zu tiles made\n", name + 1, DISTANCE[i - 1], std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count(), land.made()); fflush(stdout);
  }
}
