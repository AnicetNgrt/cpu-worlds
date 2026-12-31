// The weather of a world of the live game: live_weather <planet> <data> <level> <waves> <first second of the game's clock> <folder> <hours>
// It reads ground, water, ice, rain and climate_state of that level, from simulate/climate. About every hour of air it writes <folder>/<second of the game>.air, packed with zstd: the volume of clouds and rain
// that the live game reads (channel 4 of game/scene/render/planet-air.hpp), and beside it <second>.decks: the clouds of every 15 km, for finer clouds near a player. Started again, it goes on where it stopped.
#include <cstdio>
#include "frame.hpp"
#include "../simulate/clouds.hpp"
#include "render/ephemeris.hpp"
namespace {
cw::Cell near(const cw::Grid& g, cw::V3 d) { const cw::FacePoint p = cw::locate(d); auto at = [&](double a) { return std::clamp<int64_t>(int64_t((a + 1) * double(g.n) / 2), 0, g.n - 1); }; return {p.face, at(p.a), at(p.b)}; }
constexpr int W = 640, H = 320, LAYERS = 8;
const std::vector<double> HEIGHTS = {0, 640, 1480, 2630, 4170, 6210, 8880, 12400, 17200};
struct Head { uint32_t magic = 0x32524941, sequence; uint16_t version = 1; uint8_t channel = 4, planes = LAYERS; uint16_t columns = W, rows = H; double seconds; uint32_t words = LAYERS * W * H, seed = 0; };
static_assert(sizeof(Head) == 32);
uint8_t code(double grams) { const double s = std::sqrt(std::max(0.0, grams)); return uint8_t(255 * s / (0.63 + s) + 0.5); }
void game_air(cw::World& world, double second, const std::string& path) {
  std::vector<std::span<float>> drops, ice; for (int k = 0; k < LAYERS; k++) { drops.push_back(world.field("drops_" + std::to_string(k))); ice.push_back(world.field("ice_" + std::to_string(k))); }
  auto shower = world.field("shower"), thaw = world.field("thaw"); constexpr size_t ALL = size_t(LAYERS) * W * H; std::vector<uint8_t> out(4 * ALL);  // first all drops, then all ice, rain and snow: a quarter smaller when packed
#pragma omp parallel for schedule(static)
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {  // the mean over the cell, 98 km wide
    const double la = (double(y) / (H - 1) - 0.5) * M_PI, lo = (double(x) / W - 0.5) * 2 * M_PI; const cw::V3 d = {std::cos(la) * std::sin(lo), std::sin(la), std::cos(la) * std::cos(lo)}, e = {std::cos(lo), 0, -std::sin(lo)}, n = cw::cross(d, e);
    double w[LAYERS] = {}, f[LAYERS] = {}, rain = 0, zero = 0; constexpr int S = 7;
    for (int j = 0; j < S; j++) for (int i = 0; i < S; i++) { const double u = ((i + 0.5) / S - 0.5) * M_PI / H, v = ((j + 0.5) / S - 0.5) * M_PI / H; const size_t c = size_t(world.grid.index(near(world.grid, cw::live::from_game(cw::unit(d + e * u + n * v)))));
      for (int k = 0; k < LAYERS; k++) { w[k] += drops[size_t(k)][c]; f[k] += ice[size_t(k)][c]; } rain += shower[c]; zero += thaw[c]; }
    int top = -1; for (int k = 0; k < LAYERS; k++) { w[k] /= S * S; f[k] /= S * S; if (w[k] + f[k] > 0.02) top = k; } rain /= S * S; zero /= S * S;
    for (int k = 0; k < LAYERS; k++) { const bool wet = k <= top && rain > 0.05, snow = HEIGHTS[size_t(k)] > zero; const size_t c = (size_t(k) * H + size_t(y)) * W + size_t(x); out[c] = code(w[k]); out[c + ALL] = code(f[k]); out[c + 2 * ALL] = code(wet && !snow ? rain / 22 : 0); out[c + 3 * ALL] = code(wet && snow ? rain / 4.5 : 0); }  // drops fall 6.1 m/s, flakes 1.26
  }
  Head h; h.sequence = 0; h.seconds = second; FILE* o = popen(("zstd -q -f -19 -T0 -o " + path + ".part && mv " + path + ".part " + path).c_str(), "w"); if (!o || fwrite(&h, sizeof h, 1, o) != 1 || fwrite(out.data(), 1, out.size(), o) != out.size() || pclose(o)) throw std::runtime_error("cannot write " + path);
}
// The decks, one byte for each number: 32 bytes of head (DEC1, cells along a face, fields, steps in the square root of thickness and rain, second as double, 0), then field after field in the order of cw::DECKS.
// The low deck has every cell, the high one the first of every two each way, winds, rain and lid the first of every four. Each number is the difference to the one before it in its row.
void decks(cw::World& world, double second, const std::string& path) {
  struct { uint32_t magic = 0x31434544, across, fields, steps = 64; double second; uint64_t rest = 0; } h; static_assert(sizeof h == 32); const cw::Grid& g = world.grid; h.across = uint32_t(g.n); h.fields = uint32_t(cw::DECKS.size()); h.second = second;
  for (const std::string& name : cw::DECKS) if (name.ends_with("thick") || name.ends_with("rain")) { const auto v = world.field(name); if (*std::max_element(v.begin(), v.end()) > 15.8f) h.steps = 16; }  // worlds with hardly any water need finer steps
  std::vector<uint8_t> out;
  for (size_t f = 0; f < cw::DECKS.size(); f++) { const std::string& name = cw::DECKS[f]; auto v = world.field(name); const auto ends = [&](const char* e) { return name.ends_with(e); };
    const int64_t apart = f < 4 ? 1 : f < 8 ? 2 : 4, row = g.n / apart; const size_t start = out.size(); out.resize(start + size_t(6 * row * row));
#pragma omp parallel for schedule(static)
    for (int64_t j = 0; j < 6 * row; j++) { uint8_t last = 0; for (int64_t i = 0; i < row; i++) { const float x = v[size_t(g.index({int(j / row), i * apart, j % row * apart}))];  // share / 255, 40 m under and 80 m over 5 km, square root for thickness and rain, half a m/s round 128, a tenth of a kelvin
      const uint8_t now = uint8_t(std::clamp(ends("cover") ? x * 255 : ends("thick") || ends("rain") ? float(h.steps) * std::sqrt(x) : ends("lid") ? x * 10 : ends("east") || ends("north") ? 128 + 2 * x : x / (name[0] == 'l' ? 40 : 80), 0.f, 255.f) + 0.5f); out[start + size_t(j * row + i)] = uint8_t(now - last); last = now; } } }
  FILE* o = popen(("zstd -q -f -9 -T0 -o " + path + ".part && mv " + path + ".part " + path).c_str(), "w"); if (!o || fwrite(&h, sizeof h, 1, o) != 1 || fwrite(out.data(), 1, out.size(), o) != out.size() || pclose(o)) throw std::runtime_error("cannot write " + path);
}
}  // namespace
int main(int argc, char** argv) {
  if (argc < 8) return 2;
  setenv("PERI_COMPACT", "1", 1);  // as in game/settings: the worlds near Pelagos turn round the suns together with it
  int planet = 0; while (planet < cw::PLANETS && std::string(argv[1]) != cw::NAME[planet]) planet++;
  if (planet == cw::PLANETS || !cw::facts(cw::Planet(planet)).blows()) { fprintf(stderr, "%s has no weather\n", argv[1]); return 2; }
  cw::World world(argv[2], cw::Planet(planet), atoi(argv[3])); const int waves = atoi(argv[4]), hours = atoi(argv[7]); const double start = atof(argv[5]); const std::string out = argv[6]; std::filesystem::create_directories(out);
  cw::ClimateRules rules = cw::climate_rules(cw::facts(cw::Planet(planet)));
  if (planet == cw::PELAGOS) rules.toward_sun = [](double t) {  // both suns, 40 seconds of air for each second of the game. The other worlds have no axis in planets/ yet that agrees with the game's
    const auto l = ephemeris::sampleSolar(0, t / 40); const double a = l.mainFlux / (l.mainFlux + l.amberFlux); return cw::unit(cw::live::from_game({l.key.x * a + l.amber.x * (1 - a), l.key.y * a + l.amber.y * (1 - a), l.key.z * a + l.amber.z * (1 - a)})); };
  if (cw::weather_second(world, 0) < 0) {  // the first time: from the yearly climate to weather, with ever finer air
    const int steps[] = {42, 85, 170}; const double days[] = {40, 2, 1}; double left = 1; for (int k = 0; k < 3; k++) if (steps[k] < waves) left += days[k];
    for (int k = 0; k < 3; k++) if (steps[k] < waves) { left -= days[k]; cw::days_on(world, rules, steps[k], days[k], start * 40 - left * 86400); }
    cw::days_on(world, rules, waves, 1, start * 40);
  }
  cw::CloudRules how; how.heights = HEIGHTS;
  how.each = [&](int, double second) { char name[32]; snprintf(name, sizeof name, "/%09ld", std::lround(second / 40)); decks(world, second / 40, out + name + ".decks"); game_air(world, second / 40, out + name + ".air"); };
  constexpr int DAY = 24;  // files at a time
  for (int done = 0; done < hours; done += DAY) {
    const bool waiting = cw::weather_second(world, 0) >= 0 && cw::clouds_second(world) != cw::kept_second(world) && cw::weather_second(world, DAY) == cw::kept_second(world);  // stopped between air and clouds
    if (!waiting) { if (cw::weather_second(world, DAY) == cw::kept_second(world)) std::filesystem::rename(cw::weather_path(world, DAY), cw::weather_path(world, 0)); cw::weather(world, rules, waves, DAY); }
    cw::clouds(world, rules, how, 0, DAY, 0); printf("weather up to second %.0f of the game\n", cw::clouds_second(world) / 40); fflush(stdout);
  }
}
