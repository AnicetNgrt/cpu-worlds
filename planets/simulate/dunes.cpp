// Sand and dunes on one square of land, 4096 x 4096 cells of 16 m or any other size: step 6 of the one land.
// The sea lays sand on the beaches and rivers lay it on their banks. The wind takes it where it is dry and bare, builds dunes from it and carries them
// inland. Grass grows on sand that lies still, dies where it is buried or dug out too fast, and holds the wind off where it stands. Nothing is placed:
// bare dunes in a desert, a ridge behind the beach, hollows blown out of it and dunes shaped like a U with grassy arms where it rains, all follow from this.
// dunes <years> <latitude> <longitude> <cells> <cell in m> <folder> [the same five for each wider square, the next wider one first]
// A folder holds plain rows, <layer>.f32 (values) or .u8 (as stored), see live/sheet.cpp and state/layers.def. What the square does not have comes from the wider one.
// Where the wider square already has sand from the wind, it goes on here on finer cells.
// Cells over 40 m are too wide for the shape of dunes: there only the way of the sand is followed, and its mean depth.
// In: ground, wind_e, wind_n; loose, grain, water, wetness, beach, shore, discharge, rain, evaporation, cover where they are there; and winds.txt, a line for each month: wind to the east, to the north, m/s, and rain, mm.
// Out: ground, loose, grain, sorting, roundness, sand (m of sand that the wind laid down), sand_grass (0-1, the share of it that plants hide). The ground it got stays as ground_before_wind.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include "../live/squares.hpp"
#include "../refine/sand.hpp"
#include "../state/tile.hpp"
using namespace cw;
namespace {
using Field = std::vector<float>;
struct Place { cw::live::Square at; std::string folder; };
bool there(const Place& p, const std::string& name) { return std::filesystem::exists(p.folder + "/" + name + ".f32") || std::filesystem::exists(p.folder + "/" + name + ".u8"); }
Field read(const Place& p, const std::string& name) {
  const std::string path = p.folder + "/" + name; const bool plain = std::filesystem::exists(path + ".f32"); std::ifstream in(path + (plain ? ".f32" : ".u8"), std::ios::binary);
  const size_t bytes = std::filesystem::file_size(path + (plain ? ".f32" : ".u8")); Field f(plain ? bytes / 4 : bytes);
  if (plain) in.read(reinterpret_cast<char*>(f.data()), std::streamsize(bytes));
  else for (auto& l : LAYERS) if (name == l.name) { std::vector<uint8_t> b(bytes); in.read(reinterpret_cast<char*>(b.data()), std::streamsize(bytes)); for (size_t i = 0; i < bytes; i++) f[i] = float(l.scale * (l.type == Stored::i8 ? int8_t(b[i]) : b[i]) + l.offset); }
  if (!in) throw std::runtime_error("too short: " + path); return f;
}
Field load(const std::vector<Place>& places, const std::string& name, float missing) {  // on the cells of the first square, straight lines between the cells it comes from
  const cw::live::Square& s = places[0].at; Field out(size_t(s.n) * s.n, missing);
  for (auto& p : places) if (there(p, name)) {
    const Field f = read(p, name); const int n = int(std::lround(std::sqrt(double(f.size())))); if (n == s.n && &p == &places[0]) return f;
#pragma omp parallel for schedule(static)
    for (int y = 0; y < s.n; y++) for (int x = 0; x < s.n; x++) {
      double q[3], u = 0, v = 0; s.point(x, y, q); for (int k = 0; k < 3; k++) u += q[k] * p.at.e[size_t(k)], v += q[k] * p.at.f[size_t(k)];
      const double wide = p.at.n * p.at.cell, a = std::clamp((u / wide + 0.5) * n - 0.5, 0.0, n - 1.001), b = std::clamp((v / wide + 0.5) * n - 0.5, 0.0, n - 1.001); const int i = int(a), j = int(b); const double c = a - i, d = b - j; const float* r = &f[size_t(j) * n + i];
      out[size_t(y) * s.n + x] = float((r[0] * (1 - c) + r[1] * c) * (1 - d) + (r[n] * (1 - c) + r[n + 1] * c) * d);
    }
    return printf("  %s from %s, %d x %d\n", name.c_str(), p.folder.c_str(), n, n), out;
  }
  return printf("  no %s: %g everywhere\n", name.c_str(), missing), out;
}
void save(const Place& p, const std::string& name, const Field& f) { std::ofstream(p.folder + "/" + name + ".f32", std::ios::binary).write(reinterpret_cast<const char*>(f.data()), std::streamsize(f.size() * 4)); }
Field halve(const Field& a) { const int n = int(std::lround(std::sqrt(double(a.size())))), m = n / 2; Field b(size_t(m) * m); for (int y = 0; y < m; y++) for (int x = 0; x < m; x++) { const float* p = &a[size_t(2 * y) * n + 2 * x]; b[size_t(y) * m + x] = (p[0] + p[1] + p[n] + p[n + 1]) / 4; } return b; }
Field mean_around(Field a, int reach) {  // three means over a square, one after the other: soft on all sides. Beyond the edge lies what lies on it
  const int n = int(std::lround(std::sqrt(double(a.size())))); Field b(a.size());
  for (int pass = 0; pass < 6; pass++) {  // along the rows into columns, six times: each way three times
#pragma omp parallel for schedule(static)
    for (int y = 0; y < n; y++) { const float* row = &a[size_t(y) * n]; double sum = 0; for (int x = -reach; x <= reach; x++) sum += row[std::clamp(x, 0, n - 1)];
      for (int x = 0; x < n; x++) b[size_t(x) * n + y] = float(sum / (2 * reach + 1)), sum += row[std::min(n - 1, x + reach + 1)] - row[std::max(0, x - reach)]; }
    a.swap(b);
  }
  return a;
}
double smooth(double a, double b, double x) { const double t = std::clamp((x - a) / (b - a), 0.0, 1.0); return t * t * (3 - 2 * t); }

constexpr double BEACH = 3;     // m of sand that the waves keep on a beach
constexpr double SEA = 5;        // m3 of sand a year that waves bring to each metre of beach
constexpr double STRAND = 100;  // m, width of a dry beach
constexpr double BANK = 1;      // m of sand that floods keep on the banks of a river
constexpr double SANDY = 0.25, FINE = 0.7;  // share of river-laid ground that is dune sand, where its middle grain is 1 mm and where it is 0.25 mm
constexpr double REACH = 20;    // m of it that floods and wind have turned over
constexpr double GUSTS = 2.6;   // m/s, how much each part of the wind changes from day to day
constexpr double ROUGH = 3e-4;  // m, roughness of open sand under blown grains: sets how much of the wind reaches the sand. Sand then moves from 5 m/s on
constexpr double GROW = 0.3;    // m of sand a year, laid down or dug out, that grass stands where water never lacks (after Durán and Herrmann 2006; chosen by the shape of the dunes)
constexpr double AGE = 0.5;      // rain of the dry age in which the dunes were built against today's. Later grass came back to where the sand lies still
constexpr double WINDY = 1.25;  // its wind against today's (Stokes, Thomas and Washington 1997: the dunes of the Kalahari grew when it was windier, not only drier)
constexpr double MEMORY = 30;   // years over which roots feel burying and digging
constexpr double CLOSED = 0.6;  // share of ground under plants at which the wind moves no more sand
constexpr float LEFT = 1, MIXED = 0.3f;  // log2 mm, and how well sorted: the floor where the wind took the sand is stones that were too heavy for it, half sunk in what sand is left between them
constexpr int SLIDES = 24;      // more slides after each step: on tall dunes the wind brings more sand to the edge than the three of a step carry down
constexpr double WASH = 1;      // m3/s, mean of the year: from here on a river carries off the sand that dunes push into it
constexpr double LOAD = 3e-4;   // m3 of sand in a m3 of river water, laid down on its banks where they are of sand
constexpr double FULL = 2;      // m of sand, mean of a wide cell, at which sand covers it all
constexpr double HARD = 2;      // hard ground throws grains back, so thin sand travels faster (Bagnold 1941): sand gathers on sand
constexpr double HELD = 2;      // m of sand that roots hold where plants cover everything
constexpr double WALL = 0.015;  // rise of a whole wide cell that halves what gets up

constexpr double SHEET = 0.8;    // m of sand in the thin sheet between the dunes of a sand sea: grains on their way from one dune to the next
constexpr double AROUND = 400;  // m: so far off lies the sand that feeds it
constexpr double PLENTY = 2;    // m of sand, mean of the land around, from which the sheet is closed

float height_of_grass(double grow) { return float(std::sqrt(CLOSED * grow / GROW)); }  // against full height, where the sand lies still: the rain sets how much of the ground it hides
struct Month { double east, north, dry; };  // mean wind, m/s, and the share of the month in which sand is dry
struct Vector { double east, north; };
Vector usual_wind(std::vector<Month> m) {  // what the layers wind_e and wind_n hold: the mean of the driest quarter of the year
  std::stable_sort(m.begin(), m.end(), [](auto& a, auto& b) { return a.dry > b.dry; }); m.resize((m.size() + 3) / 4); Vector v{}; for (auto& a : m) v.east += a.east / double(m.size()), v.north += a.north / double(m.size()); return v;
}
// What the wind can move in a year over open sand, m2, for each of eight directions from the usual one; and how strong it is then against the threshold.
// Every day blows a little other than its month, and only the strong days move sand.
struct Days { double moves[8] = {}, over[8] = {}, all = 0, time = 0; };  // time: share of the year in which the wind moves sand
Days days(const std::vector<Month>& months, double scale, const Sand& sand) {
  const Vector usual = usual_wind(months); const double drag = 0.4 / std::log(10 / ROUGH), mean = std::atan2(usual.north, usual.east); Days d;
  for (auto& m : months) for (double u = 0.25; u < 30; u += 0.5) for (int k = 0; k < 64; k++) {
    const double a = 2 * M_PI * k / 64, x = u * std::cos(a + mean) - scale * m.east, y = u * std::sin(a + mean) - scale * m.north;
    const double part = std::exp(-(x * x + y * y) / (2 * GUSTS * GUSTS)) / (2 * M_PI * GUSTS * GUSTS) * u * 0.5 * 2 * M_PI / 64 / double(months.size()), q = part * m.dry * sand.flux(u * drag) * 3.156e7; const int c = (k + 4) / 8 % 8;
    d.moves[c] += q, d.over[c] += q * u * drag / sand.threshold(), d.all += q; if (q > 0) d.time += part; }
  for (int c = 0; c < 8; c++) d.over[c] = std::clamp(d.over[c] / std::max(d.moves[c], 1e-9), 1.2, 2.5);
  return d;
}
struct Land { double cell; Field floor, start, own, feed, fresh, open, sweep, grow, arid, grass; };  // hard floor, sand on it at the start, and how much of that the given ground already held, m; depth that sea or river keeps up, and how much they bring at most, m a year; how free the wind is; 1 where water takes the sand; sand a year that grass outgrows today and in the dry age, m; its height at the start, 0-1
Land coarser(const Land& a) { return {2 * a.cell, halve(a.floor), halve(a.start), {}, halve(a.feed), halve(a.fresh), halve(a.open), halve(a.sweep), halve(a.grow), halve(a.arid), halve(a.grass)}; }
// The way of the sand over wide cells: what leaves one enters the next. Hills hold it up, seas and rivers keep what falls in. Depth of sand after some years.
Field spread(const Land& a, const Field& we, const Field& wn, const Days* table, double usual, double years, double& given, double& lost) {
  const int n = int(std::lround(std::sqrt(double(a.floor.size())))); const size_t all = a.floor.size(); constexpr int dx[] = {1, 0, -1, 0}, dy[] = {0, 1, 0, -1};
  std::vector<float> rate(all * 4), out(all * 4); Field d = a.start; double fastest = 0;
#pragma omp parallel for reduction(max : fastest)
  for (size_t i = 0; i < all; i++) {
    const double u = std::hypot(we[i], wn[i]), turn = std::atan2(wn[i], we[i]); const Days& t = table[std::min(32, int(std::lround(16 * u / usual)))]; const double free = a.open[i] * std::max(0.f, 1 - a.grass[i] * a.grass[i] / float(CLOSED));
    for (int k = 0; k < 8; k++) { const double q = t.moves[k] * free / a.cell, x = q * std::cos(turn + k * M_PI / 4), y = q * std::sin(turn + k * M_PI / 4); rate[4 * i] += float(std::max(0.0, x)), rate[4 * i + 1] += float(std::max(0.0, y)), rate[4 * i + 2] += float(std::max(0.0, -x)), rate[4 * i + 3] += float(std::max(0.0, -y)); }
    fastest = std::max(fastest, double(rate[4 * i] + rate[4 * i + 1] + rate[4 * i + 2] + rate[4 * i + 3]));
  }
  const int steps = std::max(200, int(years * fastest / FULL * 2)); const double step = years / steps; printf("sand on its way: %d steps of %.1f years, up to %.0f m2 a year\n", steps, step, fastest * a.cell);
  for (int s = 0; s < steps; s++) {
#pragma omp parallel for schedule(static)
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
      const size_t i = size_t(y) * n + x; float* o = &out[4 * i]; double v[4], sum = 0; const double loose = std::max(0.0, d[i] - HELD * a.grass[i] * a.grass[i]), f = std::min(1.0, loose / FULL);
      for (int k = 0; k < 4; k++) { const int p = x + dx[k], q = y + dy[k]; v[k] = rate[4 * i + k]; if (v[k] > 0 && p >= 0 && q >= 0 && p < n && q < n) { const size_t j = size_t(q) * n + p; v[k] /= 1 + std::max(0.f, a.floor[j] + d[j] - a.floor[i] - d[i]) / (a.cell * WALL); } sum += v[k]; }
      const double leaves = loose * (1 - std::exp(-sum * f * (1 + HARD * (1 - f)) * step / std::max(loose, 1e-6))); for (int k = 0; k < 4; k++) o[k] = sum > 0 ? float(leaves * v[k] / sum) : 0;
    }
    double in = 0, gone = 0;
#pragma omp parallel for schedule(static) reduction(+ : in, gone)
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
      const size_t i = size_t(y) * n + x; float h = d[i] - out[4 * i] - out[4 * i + 1] - out[4 * i + 2] - out[4 * i + 3]; for (int k = 0; k < 4; k++) { const int p = x - dx[k], q = y - dy[k]; h += out[4 * (p >= 0 && q >= 0 && p < n && q < n ? size_t(q) * n + p : i) + k]; }  // from outside the square as much comes as its edge sends on
      const float wash = h * a.sweep[i], fresh = std::clamp(a.feed[i] - (h - wash), 0.f, float(a.fresh[i] * step)); d[i] = std::max(0.f, h + fresh - wash); in += std::max(0.f, fresh - wash), gone += std::max(0.f, wash - fresh);
    }
    given += in * a.cell * a.cell, lost += gone * a.cell * a.cell;
  }
  return d;
}
}  // namespace
int main(int argc, char** argv) try {
  if (argc < 7 || argc % 5 != 2) return fprintf(stderr, "usage: dunes <years> <latitude> <longitude> <cells> <cell in m> <folder> [the same five for each wider square, the next wider one first]\n"), 2;
  std::vector<Place> places; for (int k = 2; k < argc; k += 5) places.push_back({cw::live::square(atof(argv[k]), atof(argv[k + 1]), atoi(argv[k + 2]), atof(argv[k + 3])), argv[k + 4]});
  const double years = atof(argv[1]), CELL = places[0].at.cell; const int N = places[0].at.n; const size_t all = size_t(N) * N; const Sand sand = planet_sand(PELAGOS);
  auto layer = [&](const char* name, float missing = 0) { return load(places, name, missing); };
  const bool goes_on = places.size() > 1 && there(places[1], "sand"), wide = CELL > 40, dunes = goes_on && places[1].at.cell <= 40, untouched = there(places[0], "ground");  // the wider square has sand from the wind; and shapes; the ground here has none of it yet
  Field ground = layer("ground"), water = layer("water"), loose = layer("loose"), grain = layer("grain", -2), cover = layer("cover"), wet = layer("wetness"), beach = layer("beach"), shore = layer("shore", -1e9f), discharge = layer("discharge"); if (!there(places[0], "discharge") && places.size() > 1 && places[1].at.cell > 4 * CELL) discharge.assign(all, 0);  // rivers of far wider cells would be far too wide
  const Field rain = layer("rain"), dries = layer("evaporation", 1600), we = layer("wind_e"), wn = layer("wind_n"), lying = goes_on ? layer("sand") : Field(all), grown = goes_on ? layer("sand_grass") : Field(all);
  save(places[0], "ground_before_wind", ground);

  std::vector<Month> months; for (auto& p : places) if (std::ifstream in(p.folder + "/winds.txt"); in && months.empty()) for (double a, b, r; in >> a >> b >> r;) months.push_back({a, b, 1 - std::min(0.8, 12 * r / dries[all / 2 + size_t(N) / 2])});
  const size_t middle = all / 2 + size_t(N) / 2;
  if (months.empty()) { double e = 0, n = 0; for (size_t i = 0; i < all; i++) e += we[i] / double(all), n += wn[i] / double(all); months.push_back({e, n, 1 - std::min(0.8, double(rain[middle] / dries[middle]))}); }
  const Vector blows = usual_wind(months); const double usual = std::hypot(blows.east, blows.north); const Days d = days(months, 1, sand); double x = 0, y = 0; for (int k = 0; k < 8; k++) x += d.moves[k] * std::cos(k * M_PI / 4), y += d.moves[k] * std::sin(k * M_PI / 4);
  printf("usual wind %.1f m/s, strong enough for %.0f%% of the year; it can move %.0f m2 of sand a year in all, %.0f in the end, toward %.0f degrees from the east\n", usual, 100 * d.time, d.all, std::hypot(x, y), (std::atan2(blows.north, blows.east) + std::atan2(y, x)) * 180 / M_PI);
  Days table[33]; for (int k = 0; k <= 32; k++) table[k] = days(months, k / 16.0, sand);  // for winds up to twice the usual one

  // 1. Where sand comes from, and where the wind is free to move it.
  if (shore[0] < -1e8f) {  // no step for the coast yet: a beach lies along every shore of sand
    const int reach = std::max(1, int(1.5 * STRAND / CELL)); std::vector<char> near(all), next; for (size_t i = 0; i < all; i++) near[i] = water[i] > 0.3f && ground[i] < 0;
    for (int k = 0; k < reach; k++) { next = near; for (int y = 1; y < N - 1; y++) for (int x = 1; x < N - 1; x++) { const size_t i = size_t(y) * N + x; next[i] = near[i] | near[i - 1] | near[i + 1] | near[i - size_t(N)] | near[i + size_t(N)]; } near.swap(next); }
    for (size_t i = 0; i < all; i++) if (near[i] && !(water[i] > 0.3f)) shore[i] = -1, beach[i] = loose[i] > 1 && grain[i] < 1;
  }
  Land land{CELL, Field(all), Field(all), Field(all), Field(all), Field(all), Field(all), Field(all), Field(all), Field(all), Field(all)}; double dry = 0, from_sea = 0, from_river = 0;
#pragma omp parallel for schedule(static) reduction(+ : dry, from_sea, from_river)
  for (size_t i = 0; i < all; i++) {
    const bool sea = water[i] > 0.3f; const double sandy = smooth(-5, -3.5, grain[i]) * smooth(2, 0.5, grain[i]), wetted = rain[i] / std::max(1.f, dries[i]);  // sand: 0.06 to 2 mm
    const double damp = wet[i] * smooth(0.15, 0.6, wetted), now = std::hypot(we[i], wn[i]) / usual;
    auto freedom = [&](double wind, double rain) { return std::clamp((100 * table[std::min(32, int(std::lround(16 * wind)))].time / std::max(0.02, rain) - 50) / 150, 0.0, 1.0); };  // Lancaster 1988, hours of strong wind against rain: from 200 on all sand is free, at 100 only the crests, under 50 none
    const double bare = freedom(now, wetted), once = freedom(WINDY * now, AGE * wetted);
    const double share = SANDY + (FINE - SANDY) * smooth(0, -2, grain[i]);
    double open = smooth(0.6, 0.3, damp);  // near the water table sand is damp where it rains enough to keep that up
    const bool strand = !sea && beach[i] > 0.3f && shore[i] > -1.5 * STRAND && shore[i] <= 0, river = !sea && discharge[i] > 1e-3 && sandy > 0.3;
    land.grow[i] = float(strand ? 0 : GROW * (1 - bare)), land.arid[i] = float(strand ? 0 : GROW * (1 - once)); if (!(sandy > 0) || loose[i] < 0.5f) open *= std::clamp(1 - cover[i] / CLOSED, 0.0, 1.0);  // salt and waves keep a beach bare
    land.open[i] = float(sea ? 0 : open); const float laid = float(sea ? 0 : share * sandy * std::min(double(loose[i]), REACH) * smooth(0, 0.3, open));  // by rivers
    land.start[i] = goes_on ? (sea ? 0 : lying[i]) : laid; land.own[i] = goes_on && !untouched ? lying[i] : laid; land.floor[i] = ground[i] - land.own[i];
    land.feed[i] = float(strand ? BEACH * beach[i] : river ? BANK * open : 0); land.fresh[i] = float(strand ? SEA / std::max(CELL, STRAND) : river ? LOAD * 3.156e7 * discharge[i] / (CELL * CELL) : 0); land.sweep[i] = sea || discharge[i] > WASH ? 1.f : 0.f; land.grass[i] = dunes ? std::sqrt(grown[i]) : height_of_grass(GROW * (1 - (wide ? bare : once)));
    dry += land.open[i]; from_sea += strand; from_river += river;
  }
  printf("open to the wind %.1f%% of the square, beach %.2f%%, river banks %.2f%%\n", 100 * dry / double(all), 100 * from_sea / double(all), 100 * from_river / double(all));

  double given = 0, lost = 0; for (float d : land.start) given += d * CELL * CELL; Field depth, grass;
  if (wide) depth = spread(land, we, wn, table, usual, years, given, lost), grass = land.grass; else {
  // 2. The wind of the square.
  std::vector<Land> level{land}; double lying_sand = 0, lies_on = 0; for (float d : land.start) if (d > 0.5f) lying_sand += d, lies_on++;
  const double widest = dunes ? CELL : std::min(32.0, 10 * lying_sand / std::max(1.0, lies_on));  // from thin sand only small dunes rise, and they need small cells
  while (2 * level.back().cell <= widest && level.back().floor.size() > 512 * 512) level.push_back(coarser(level.back()));
  const int start = int(level.size()) - 1;
  auto winds = [&](double scale) { const Days d = days(months, scale, sand); std::vector<Wind> year; for (int k = 0; k < 8; k++) if (d.moves[k] > 0.03 * d.all) year.push_back({45.0 * k, d.moves[k], d.over[k], 15}); return year; };
  std::vector<Wind> year = winds(WINDY);
  auto blow = [&](SandPatch& p) {
    const int m = p.n / 64, span = N / m; p.winds.assign(p.year.size(), std::vector<SandPatch::Knot>(size_t(m) * m)); p.ripe.assign(size_t(m) * m, 1);
    for (size_t k = 0; k < p.year.size(); k++) for (int y = 0; y < m; y++) for (int x = 0; x < m; x++) {
      const size_t i = size_t(y * span) * N + size_t(x * span); const double a = std::atan2(wn[i], we[i]) + (year[k / 3].toward + 15 * (int(k % 3) - 1)) * M_PI / 180, own = std::hypot(we[i], wn[i]) / std::max(0.1, usual);
      p.winds[k][size_t(y) * m + x] = {float(std::cos(a)), float(std::sin(a)), float(std::clamp(own * own * own, 0.0, 2.0))}; } };

  // 3. The dry age, on wide cells first and then on finer ones, and the time since then. Grass follows the sand all the while.
  SandPatch p(int(std::lround(std::sqrt(double(level.back().floor.size())))), level.back().cell, sand, year); p.rock = level.back().floor, p.depth = level.back().start;
  grass = level.back().grass;  // its height against full height
  struct Stage { int level; bool dry; }; std::vector<Stage> stages; for (int l = start; l >= 0; l--) stages.push_back({l, true}); stages.push_back({0, false});
  for (const Stage& stage : stages) {
    const int l = stage.level; const Land& a = level[size_t(l)]; if (p.cell > a.cell) { p = p.finer(), p.rock = a.floor; Field g(p.depth.size()); for (int y = 0; y < p.n; y++) for (int x = 0; x < p.n; x++) g[size_t(y) * p.n + x] = grass[size_t(y / 2) * (p.n / 2) + x / 2]; grass.swap(g); }
    if (!stage.dry) year = winds(1), p.blow(year);
    const Field& grow = stage.dry ? a.arid : a.grow; blow(p); p.open.resize(p.depth.size()); auto bare = [&] { for (size_t i = 0; i < grass.size(); i++) p.open[i] = a.open[i] * std::max(0.f, 1 - grass[i] * grass[i] / float(CLOSED)); }; bare();
    
#pragma omp parallel for schedule(static)
    for (size_t i = 0; i < p.depth.size(); i++) p.depth[i] += std::min(p.depth[i], 1.f) * float(0.02 * disturbance(uint64_t(6100 + l), 0, int64_t(i), 0));
    double kept = 0; for (auto& w : year) kept += w.moves;
    const int TURN = std::clamp(int(10 * kept / p.step_sand()), 1, 8); const double span = TURN * p.step_sand() / kept; const int turns = std::max(4, int(std::ceil((stage.dry ? 0.85 / double(level.size()) : 0.15) * years / span)));  // years between two looks at the grass
    printf("%d x %d cells of %g m: %d turns of %.0f years\n", p.n, p.n, p.cell, turns, span); fflush(stdout); Field was, change(p.depth.size());
    for (int s = 0; s < turns; s++) {
      was = p.depth; for (int k = 0; k < TURN; k++) p.run(1), p.settle(SLIDES); double in = 0, out = 0;
      constexpr int EDGE = 32; auto inside = [&](int k) { return k < EDGE ? 2 * EDGE - 1 - k : k >= p.n - EDGE ? 2 * (p.n - EDGE) - 1 - k : k; };  // beyond the edge the dunes go on as they are just inside it, with the sand that lies there; or as the wider square has them
      double due = 0, got = 0; if (!dunes) for (int y = 0; y < p.n; y++) for (int x = 0; x < p.n; x += inside(y) == y && x == EDGE - 1 ? p.n - 2 * EDGE + 1 : 1) due += a.start[size_t(y) * p.n + x], got += p.depth[size_t(inside(y)) * p.n + inside(x)]; const float keeps = float(std::clamp(due / std::max(got, 1e-6), 0.5, 2.0));
#pragma omp parallel for schedule(static) reduction(+ : in, out)
      for (size_t i = 0; i < p.depth.size(); i++) {
        float& d = p.depth[i]; float& c = change[i]; c += ((d - was[i]) / float(span) - c) * float(1 - std::exp(-span / MEMORY)); const float full = grow[i] > 0 ? height_of_grass(grow[i]) * std::max(0.f, 1 - std::fabs(c) / grow[i]) : 0;
        grass[i] += (full - grass[i]) * float(1 - std::exp(-span * grow[i])); if (!(grow[i] > 0)) grass[i] = 0;
        if (const int y = int(i / size_t(p.n)), x = int(i % size_t(p.n)); inside(x) != x || inside(y) != y) { d = dunes ? a.start[i] : keeps * was[size_t(inside(y)) * p.n + inside(x)]; continue; }
        const float gone = d * a.sweep[i], fresh = std::clamp(a.feed[i] - (d - gone), 0.f, float(a.fresh[i] * span)); d += fresh - gone; in += std::max(0.f, fresh - gone), out += std::max(0.f, gone - fresh);
      }
      given += in * p.cell * p.cell, lost += out * p.cell * p.cell; bare();
    }
  }
  p.settle(600), depth = p.depth;
  }

  // 4. Between the dunes.
  if (!wide) { const Field mean = mean_around(depth, std::max(1, int(AROUND / CELL)));
#pragma omp parallel for schedule(static)
    for (size_t i = 0; i < all; i++) depth[i] = std::max(depth[i], float(SHEET * smooth(0, PLENTY, mean[i]) * land.open[i] * (1 - land.sweep[i]))); }

  // 5. Written down.
  double lies = 0, covered = 0, deepest = 0; Field sorting = layer("sorting"), round = layer("roundness");
#pragma omp parallel for schedule(static) reduction(+ : lies, covered) reduction(max : deepest)
  for (size_t i = 0; i < all; i++) {
    const float d = depth[i], f = float(smooth(0.05, 0.5, d)); if (land.sweep[i] == 0) loose[i] = std::max(0.f, loose[i] - land.own[i] + d), ground[i] = land.floor[i] + d;
    if (!wide) { const float left = float(smooth(0.1, 1, land.own[i] - d) * land.open[i]) * (1 - f); grain[i] += left * std::max(0.f, LEFT - grain[i]), sorting[i] += left * (MIXED - sorting[i]); }
    grain[i] += f * (float(std::log2(1000 * sand.grain)) - grain[i]); sorting[i] += f * (0.9f - sorting[i]); round[i] += f * (0.8f - round[i]); lies += d, covered += d > 0.5f, deepest = std::max(deepest, double(d));
  }
  for (float& g : grass) g *= g;
  save(places[0], "ground", ground), save(places[0], "loose", loose), save(places[0], "grain", grain), save(places[0], "sorting", sorting), save(places[0], "roundness", round), save(places[0], "sand", depth), save(places[0], "sand_grass", grass);
  printf("sand: %.2f km3 came, %.2f went into water, %.2f lies on %.1f%% of the square, up to %.0f m deep\n", given / 1e9, lost / 1e9, lies * CELL * CELL / 1e9, 100 * covered / double(all), deepest);
} catch (const std::exception& e) { return fprintf(stderr, "%s\n", e.what()), 1; }
