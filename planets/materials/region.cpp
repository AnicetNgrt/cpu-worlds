// What the look needs of a region, from its layers: one plain file for each layer, rows of n cells, <folder>/<layer>.f32 (in the unit of layers.def) or .u8 (stored as layers.def says).
// region <out> <picture.ppm> <layers> <latitude> <longitude> <n> <cell in m> [the same five of each wider square, finest first]
// Writes red, green and blue into <out>, by the same rules that draw the land from near: a view from so far that a pixel is wider than a cell shows means of these.
// Never the colour of a mean state, or half forest and half sand would turn all brown. Without the snow: that lies on top as a layer of its own. Layers that nobody has written yet get a first guess from height, slope and climate; those go to <out> too,
// so that near and far start from the same land. The picture shows the region from above.
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <vector>
#include "../live/squares.hpp"
#include "../state/tile.hpp"
#include "material.hpp"
using namespace cw; using namespace cw::material;
using Field = std::vector<float>;
struct Sheet { std::string folder; cw::live::Square at; };
static std::vector<Sheet> sheets;      // the one to colour, then wider ones
static Field moved_e, moved_n;
static Field file(const std::string& path, const char* name) {
  Field v; double scale = 1, offset = 0; for (auto& l : LAYERS) if (!strcmp(l.name, name)) scale = l.scale, offset = l.offset;
  for (const bool plain : {false, true}) if (FILE* f = fopen((path + (plain ? ".u8" : ".f32")).c_str(), "rb")) {
    fseek(f, 0, SEEK_END); const size_t cells = size_t(ftell(f)) / (plain ? 1 : 4); rewind(f); v.resize(cells); std::vector<unsigned char> b(plain ? cells : 0);
    if (plain ? fread(b.data(), 1, cells, f) != cells : fread(v.data(), 4, cells, f) != cells) { fprintf(stderr, "cannot read %s\n", path.c_str()); exit(1); }
    fclose(f); for (size_t i = 0; i < b.size(); i++) v[i] = float(b[i] * scale + offset); break;
  }
  return v;
}
// A layer comes from the finest square that has it. From a wider one it is blended between the cells, a kind takes the nearest.
// Where finer rivers moved the ridges, the layers shift_e and shift_n (m) say where the ground of a place stood before: wider layers are read there.
static Field load(const char* name) {
  const cw::live::Square& own = sheets[0].at; bool kind = false; for (auto& l : LAYERS) if (!strcmp(l.name, name)) kind = !strcmp(l.unit, "id");
  for (size_t k = 0; k < sheets.size(); k++) {
    const Field v = file(sheets[k].folder + "/" + name, name); if (v.empty()) continue;
    const cw::live::Square& q = sheets[k].at; const int n = own.n, m = q.n; if (v.size() != size_t(m) * m) { fprintf(stderr, "%s/%s does not fit\n", sheets[k].folder.c_str(), name); exit(1); }
    if (!k) return v;
    Field w(size_t(n) * n);
#pragma omp parallel for
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
      const size_t here = size_t(y) * n + x; double p[3], e = 0, f = 0; own.point(x + (moved_e.empty() ? 0 : moved_e[here] / own.cell), y + (moved_n.empty() ? 0 : moved_n[here] / own.cell), p);
      for (int c = 0; c < 3; c++) e += p[c] * q.e[c], f += p[c] * q.f[c];
      const float a = float(std::min(m - 1., std::max(0., e / q.cell + .5 * m - .5))), c = float(std::min(m - 1., std::max(0., f / q.cell + .5 * m - .5)));
      const int i = std::min(m - 2, int(a)), j = std::min(m - 2, int(c)); const float t = a - i, u = c - j; const float* s = &v[size_t(j) * m + i];
      w[here] = kind ? s[(t > .5f) + (u > .5f) * m] : (s[0] * (1 - t) + s[1] * t) * (1 - u) + (s[m] * (1 - t) + s[m + 1] * t) * u;
    }
    return w;
  }
  return {};
}
static void save(const std::string& path, const Field& v) { FILE* f = fopen((path + ".f32").c_str(), "wb"); if (!f || fwrite(v.data(), 4, v.size(), f) != v.size() || fclose(f)) { fprintf(stderr, "cannot write %s\n", path.c_str()); exit(1); } }
int main(int argc, char** a) {
  if (argc < 8 || argc % 5 != 3) return fprintf(stderr, "usage: region <out> <picture.ppm> <layers> <latitude> <longitude> <n> <cell in m> [the same five of each wider square]\n"), 2;
  for (int k = 3; k < argc; k += 5) sheets.push_back({a[k], cw::live::square(atof(a[k + 1]), atof(a[k + 2]), atoi(a[k + 3]), atof(a[k + 4]))});
  const std::string to = a[1]; const int n = sheets[0].at.n; const float cell = float(sheets[0].at.cell); const size_t cells = size_t(n) * n;
  { Field e = file(sheets[0].folder + "/shift_e", ""), f = file(sheets[0].folder + "/shift_n", ""); if (e.size() == cells && f.size() == cells) moved_e = std::move(e), moved_n = std::move(f); }
  std::map<std::string, Field> layer; std::string guessed;
  auto need = [&](const char* name, auto guess) -> const Field& {
    Field v = load(name);
    if (v.empty()) { v.resize(cells); guessed += std::string(" ") + name; for (size_t i = 0; i < cells; i++) v[i] = guess(i); save(to + "/" + name, v); }
    return layer[name] = std::move(v);
  };
  const Field ground = load("ground"); if (ground.empty()) return fprintf(stderr, "no ground in %s\n", a[3]), 1;
  Field east(cells), north(cells), steep(cells), hollow(cells);      // hollow: how far the ground lies under that round it, against the width of a cell
#pragma omp parallel for
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
    const size_t i = size_t(y) * n + x; const int l = x > 0, r = x < n - 1, d = y > 0, u = y < n - 1; const float w = ground[i - l], e = ground[i + r], s = ground[i - size_t(d) * n], t = ground[i + size_t(u) * n];
    east[i] = (e - w) / (cell * float(l + r)); north[i] = (t - s) / (cell * float(d + u)); steep[i] = std::sqrt(east[i] * east[i] + north[i] * north[i]); hollow[i] = ((w + e + s + t) / 4 - ground[i]) / cell;
  }
  auto ramp = [](float v, float from, float to) { const float t = std::min(1.f, std::max(0.f, (v - from) / (to - from))); return t * t * (3 - 2 * t); };
  auto none = [](size_t) { return 0.f; };
  const Field &water = need("water", [&](size_t i) { return std::max(0.f, -ground[i]); }), &warmth = need("warmth", [&](size_t i) { return 291 - 0.0065f * std::max(0.f, ground[i]); }), &rain = need("rain", [&](size_t i) { return 300 + 0.15f * std::max(0.f, ground[i]); });
  auto plain = [&](size_t i) { return ramp(steep[i], 0.12f, 0.02f) * ramp(ground[i], 900, 100); };
  // Soil needs water, summer warmth and a slope that lets it lie. Plants need the same, and dry places turn to straw first.
  auto lies = [&](size_t i) { return ramp(steep[i] - 0.25f * std::min(1.f, std::max(-1.f, 8 * hollow[i])), 0.75f, 0.25f); };
  auto grows = [&](size_t i) { return ramp(warmth[i], 271, 279) * (1 - std::exp(-rain[i] / 420)) * lies(i); };
  const Field &wetness = need("wetness", [&](size_t i) { return std::min(0.9f, rain[i] / 6000 + 0.6f * ramp(hollow[i], 0.002f, 0.06f)); });
  const Field &soil = need("soil", [&](size_t i) { return 0.6f * grows(i) * (0.6f + ramp(hollow[i], -0.03f, 0.05f)); });
  const Field& cover = need("cover", [&](size_t i) { return std::min(0.95f, 1.15f * grows(i)) * (water[i] > 0.3f ? 0 : 1); });
  const Field &swing = need("warmth_swing", [](size_t) { return 8.f; });
  const Field* fields[] = {&water, &warmth, &rain, &wetness, &soil, &cover, &need("bed_e", none), &need("bed_n", none), &need("bed_thickness", none), &need("bed_height", none), &need("crack_spacing", none),
    &need("loose", [&](size_t i) { return 8 * plain(i) + 1.5f * ramp(steep[i], 0.75f, 0.2f); }), &need("grain", [&](size_t i) { return 5.f - 7.f * plain(i) - 6 * ramp(soil[i], 0.02f, 0.25f) * (1 - plain(i)); }),
    &need("sorting", [&](size_t i) { return 0.3f + 0.6f * plain(i); }), &need("roundness", [&](size_t i) { return 0.15f + 0.6f * plain(i); }), &need("dust", none),
    &need("plant_health", [&](size_t i) { return std::min(0.9f, 0.12f + 0.7f * ramp(rain[i], 300, 1300) + 0.5f * wetness[i]); }), &need("lichen", [&](size_t i) { return 0.45f * ramp(rain[i], 150, 900) * ramp(warmth[i], 262, 272); }), &need("tree_cover", none), &need("needle_share", none), &need("shrub_share", none)};
  F Spot::*const real_to[] = {&Spot::water, &Spot::warmth, &Spot::rain, &Spot::wetness, &Spot::soil, &Spot::cover, &Spot::bed_e, &Spot::bed_n, &Spot::bed_thickness, &Spot::bed_height, &Spot::crack_spacing, &Spot::loose, &Spot::grain,
    &Spot::sorting, &Spot::roundness, &Spot::dust, &Spot::plant_health, &Spot::lichen, &Spot::trees, &Spot::needles, &Spot::shrubs};
  const Field &dunes = need("sand", none), &grass = need("sand_grass", none);
  const Field &rock = need("rock", none), &plant = need("plant", [&](size_t i) { return cover[i] < 0.02f ? 0.f : warmth[i] < 276 ? 12.f : rain[i] > 900 ? 5.f : 6.f; });
  Field out[3]; for (auto& o : out) o.resize(cells); std::vector<unsigned char> picture(cells * 3);
#pragma omp parallel for schedule(dynamic, 8)
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x += 16) {
    const size_t i = size_t(y) * n + x; Spot s{}; F half, sand, green;
    for (int k = 0; k < 16; k++) {
      for (size_t f = 0; f < std::size(fields); f++) (s.*real_to[f])[k] = (*fields[f])[i + k];
      s.rock[k] = int(rock[i + k]); s.plant[k] = int(plant[i + k]); s.pixel[k] = cell; s.water[k] = 0;      // the water has its own look; under it the sheet keeps the bed
      const float up = 1 / std::sqrt(1 + steep[i + k] * steep[i + k]); s.nx[k] = -east[i + k] * up; s.ny[k] = -north[i + k] * up; s.nz[k] = up; s.uz[k] = 1; half[k] = swing[i + k]; sand[k] = dunes[i + k]; green[k] = grass[i + k];
    }
    Look l; in_season(s, half); sanded(s, sand, green); look(s, l);
    for (int k = 0; k < 16; k++) {
      const float c[3] = {l.red[k], l.green[k], l.blue[k]}; for (int o = 0; o < 3; o++) out[o][i + k] = std::round(std::min(1.f, c[o]) * 2048) / 2048;      // finer than the eye, and the files pack to a fifth
      const float sun = std::max(0.f, -0.61f * s.nx[k] + 0.61f * s.ny[k] + 0.5f * s.nz[k]) * 1.7f, deep = std::min(1.f, water[i + k] / 12), sea[3] = {0.01f, 0.035f, 0.06f}, sky[3] = {0.12f, 0.16f, 0.24f};
      for (int o = 0; o < 3; o++) picture[(size_t(n - 1 - y) * n + x + k) * 3 + o] = (unsigned char)std::lround(255 * std::pow(std::min(1.f, 1.3f * (c[o] * (1 - deep) * (sun + sky[o]) + sea[o] * deep)), 1 / 2.2f));
    }
  }
  const char* names[] = {"red", "green", "blue"}; for (int o = 0; o < 3; o++) save(to + "/" + names[o], out[o]);
  FILE* f = fopen(a[2], "wb"); if (!f) return 1; fprintf(f, "P6 %d %d 255\n", n, n); fwrite(picture.data(), 1, picture.size(), f); fclose(f);
  printf("guessed:%s\n", guessed.empty() ? " nothing" : guessed.c_str());
}
