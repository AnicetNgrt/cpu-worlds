// Offline picture of a planet's finished air (simulate/globe_air.cpp) over a dark sea without land. It reads only the six files.
// globe_air_view <in> out.ppm <latitude, longitude under the eye> <height km> <look: degrees off straight down, compass> <angle of view> <wide> <high> <toward the sun: x y z> <seconds after the moment of the weather>
#include <cstdlib>
#include "../state/ready_air.hpp"
#include "../state/sphere.hpp"
using namespace cw;
// The shapes of the clouds: contracts/ready-tiles.md.
struct Shapes {
  struct Seed { int8_t x, y; uint8_t at_x, at_y, turn, kind, cover; int8_t speed; }; static constexpr int WIDER = 7, S = 64, LOW = 4;  // LOW: kinds of low cloud; the last kind is ice
  double tile, seconds; std::vector<uint8_t> rank[WIDER][LOW + 1], cover; std::vector<float> deep[WIDER][LOW + 1], bright[WIDER][LOW + 1]; std::vector<Seed> seeds[2]; float lost[LOW];  // seeds: pieces of low cloud, of ice
  Shapes(const std::string& path, double later) : seconds(later) {  // later: seconds after the moment of the weather
    FILE* f = fopen(path.c_str(), "rb"); if (!f) throw std::runtime_error("cannot read " + path); auto get = [&](auto& v, size_t n) { v.resize(n); if (fread(v.data(), sizeof v[0], n, f) != n) throw std::runtime_error("short file " + path); };
    uint32_t head[8]; const uint32_t want[8] = {0x31485343, LOW, WIDER, 512, S, 256, 1024}; if (fread(head, 4, 8, f) != 8 || !std::equal(head, head + 7, want) || fread(lost, 4, LOW, f) != LOW) throw std::runtime_error("other shapes than this reads: " + path);
    tile = head[7];
    for (int w = 0; w < WIDER; w++) { for (auto& k : rank[w]) get(k, size_t(512 >> w) * (512 >> w)); for (auto& k : deep[w]) get(k, S * S); for (auto& k : bright[w]) get(k, S * S); }
    get(seeds[0], 6 * 258 * 258); get(seeds[1], 6 * 258 * 258); get(cover, 6 * 1026 * 1026); fclose(f);
  }
  // Thickness and light byte at p for those of the weather, for columns two pixels wide. size: m that a pixel covers
  void look(int ice, V3 p, double R, double size, double& thick, double& light) const {
    const double width = std::clamp(std::log2(2 * size / tile * 512), 0.0, WIDER - 1e-6); thick = light = 1; const FacePoint at = locate(p);
    constexpr int N = 256; const double X = (at.a + 1) * N / 2 + 0.5, Y = (at.b + 1) * N / 2 + 0.5; const int x = std::min(int(X), N), y = std::min(int(Y), N); const double u = X - x, v = Y - y, su = u * u * (3 - 2 * u), sv = v * v * (3 - 2 * v); const Seed* q[4]; double far[4], near = 1e9, much = 0; V3 off[4]; const V3 east = unit(cross({0, 0, 1}, p)), north = cross(p, east);
    for (int e = 0; e < 4; e++) { const int i = x + (e & 1), j = y + (e >> 1); q[e] = &seeds[ice][size_t((at.face * (N + 2) + j) * (N + 2) + i)]; much += (e & 1 ? u : 1 - u) * (e & 2 ? v : 1 - v) * q[e]->cover / 255; off[e] = p - direction(at.face, 2 * (i - 0.5 + 0.35 * q[e]->x / 127) / N - 1, 2 * (j - 0.5 + 0.35 * q[e]->y / 127) / N - 1); far[e] = R * length(off[e]); near = std::min(near, far[e]); }
    if (!ice) { const double X = (at.a + 1) * 512 + 0.5, Y = (at.b + 1) * 512 + 0.5; const int x = std::min(int(X), 1024), y = std::min(int(Y), 1024); for (int e = 0; e < 4; e++) much += (e & 1 ? X - x : 1 - X + x) * (e & 2 ? Y - y : 1 - Y + y) * cover[size_t((at.face * 1026 + y + (e >> 1)) * 1026 + x + (e & 1))] / 255; }
    double T = 0, L = 0;
    for (int w = int(width); w <= int(width) + 1; w++) {
      const double part = w > width ? width - int(width) : 1 - width + int(width); if (w == WIDER) { T += part, L += part; continue; }  // wider than that all is even
      // The pieces flow into each other with the contrast of one. So no cloud is cut, and none stands twice.
      const int side = 512 >> w; double best = 0, square = 0, weight[4];
      for (int e = 0; e < 4; e++) {
        const int k = q[e]->kind; const double left = std::max(1 - (far[e] - near) * lost[k], 0.0), s = weight[e] = ice ? (e & 1 ? su : 1 - su) * (e & 2 ? sv : 1 - sv) : left * left; if (s <= 0) continue;
        const double turn = q[e]->turn * M_PI / 128, E = R * dot(off[e], east), N_ = R * dot(off[e], north), c = double(side) / tile, A = q[e]->at_x * side / 256.0 + (E * std::cos(turn) + N_ * std::sin(turn) - q[e]->speed * seconds) * c - 0.5, B = q[e]->at_y * side / 256.0 + (N_ * std::cos(turn) - E * std::sin(turn)) * c - 0.5; const int i = int(std::floor(A)), j = int(std::floor(B)); double r = -0.5;
        for (int g = 0; g < 4; g++) r += (g & 1 ? A - i : 1 - A + i) * (g & 2 ? B - j : 1 - B + j) * rank[w][k][size_t(((j + (g >> 1)) & (side - 1)) * side + ((i + (g & 1)) & (side - 1)))] / 256;
        best += s * r; square += s * s;
      }
      best = 0.5 + best / std::sqrt(square);
      // Smooth between two covers and two ranks; each kind has its own table.
      const double a = std::clamp(much * S - 0.5, 0.0, S - 1.001), b = std::clamp(best * S - 0.5, 0.0, S - 1.001); const int i = int(a), j = int(b);
      for (int e = 0; e < 4; e++) if (weight[e] > 0) for (int g = 0; g < 4; g++) { const double s = weight[e] * weight[e] / square * part * (g & 1 ? b - j : 1 - b + j) * (g & 2 ? a - i : 1 - a + i); const size_t o = size_t((i + (g >> 1)) * S + j + (g & 1)); T += s * deep[w][q[e]->kind][o]; L += s * bright[w][q[e]->kind][o]; }
    }
    thick = T; light = L;
  }
};
int main(int argc, char** argv) {
  if (argc < 15) return fprintf(stderr, "globe_air_view in out.ppm lat lon km off compass angle wide high sun x y z seconds\n"), 2;
  std::vector<ReadyAir> air; for (int f = 0; f < 6; f++) air.push_back(ReadyAir::read(std::string(argv[1]) + "-" + std::to_string(f) + ".air"));
  const Shapes shapes(std::string(argv[1]) + "-shapes.bin", atof(argv[14])); const double rad = M_PI / 180, la = atof(argv[3]) * rad, lo = atof(argv[4]) * rad, R = RADIUS[air[0].head.planet], off = atof(argv[6]) * rad, way = atof(argv[7]) * rad, half = std::tan(atof(argv[8]) * rad / 2); const int wide = atoi(argv[9]), high = atoi(argv[10]), last = int(air[0].rings.size()) - 1;
  const V3 up{std::cos(la) * std::cos(lo), std::cos(la) * std::sin(lo), std::sin(la)}, east = unit(cross({0, 0, 1}, up)), north = cross(up, east), side = north * std::cos(way) + east * std::sin(way), eye = up * (R + atof(argv[5]) * 1e3), ahead = side * std::sin(off) - up * std::cos(off), top = side * std::cos(off) + up * std::sin(off), right = cross(ahead, top), sun = unit({atof(argv[11]), atof(argv[12]), atof(argv[13])});
  const auto& any = air[0].rings[0].head; const double roof = R + any.step * any.layers; const double low = R + 1500; std::vector<uint8_t> pic(size_t(3 * wide * high)); int64_t steps = 0;
#pragma omp parallel for schedule(dynamic, 4) reduction(+ : steps)
  for (int y = 0; y < high; y++) for (int x = 0; x < wide; x++) {
    const V3 d = unit(ahead + right * ((2 * (x + 0.5) / wide - 1) * half * wide / high) + top * ((1 - 2 * (y + 0.5) / high) * half)); double see = 1, c[3] = {};
    const double b = dot(eye, d), out = b * b - dot(eye, eye) + roof * roof, in = b * b - dot(eye, eye) + R * R; const bool sea = in > 0 && b < 0;
    if (out > 0) {
      const double end = sea ? -b - std::sqrt(in) : -b + std::sqrt(out), mu = dot(d, sun); auto hg = [&](double g) { return (1 - g * g) / std::pow(1 + g * g - 2 * g * mu, 1.5); }; const double straight = 0.75 * hg(0.8) + 0.25 * hg(-0.2), diffuse = 0.75 * hg(0.3) + 0.25 * hg(-0.1);
      double deep[2] = {1, 1}, bright[2] = {1, 1}; for (int ice = 0; ice < 2; ice++) if (const double at = low + ice * 6500, s = b * b - dot(eye, eye) + at * at; s > 0 && sea) { const double t = -b - std::sqrt(s); if (t > 0) shapes.look(ice, unit(eye + d * t), R, 2 * t * half / high, deep[ice], bright[ice]); }
      for (double t = std::max(0.0, -b - std::sqrt(out)); t < end && see > 0.004; steps++) {
        const V3 p = eye + d * t; const double r = length(p), size = 2 * t * half / high; const FacePoint at = locate(p); int l = last; while (l > 0 && size > 0.7 * air[0].rings[size_t(l - 1)].head.wide) l--;
        const auto& ring = air[size_t(at.face)].rings[size_t(l)]; const int n = int(ring.head.cells); const double X = std::min((at.a + 1) * n / 2, n - 1e-6), Y = std::min((at.b + 1) * n / 2, n - 1e-6), Z = std::clamp((r - R) / ring.head.step, 0.0, 7.999), rise = std::fabs(dot(d, p)) / r, go = std::min(0.35 * ring.head.wide / std::max(std::sqrt(1 - std::min(rise * rise, 1.0)), 1e-3), 0.35 * ring.head.step / std::max(rise, 1e-3));
        const ReadyBrick& brick = ring.bricks[size_t(int(Y) / 8 * (n / 8) + int(X) / 8)]; if (brick.place < 0) { t += brick.next > 1 ? (brick.next - 1) * 5.6 * ring.head.wide : go; continue; }
        const double gx = X - int(X) / 8 * 8 + 0.5, gy = Y - int(Y) / 8 * 8 + 0.5, gz = Z + 0.5; const int i = int(gx), j = int(gy), k = int(gz); const double u = gx - i, v = gy - j, w = gz - k; double thick = 0, lit = 0;
        const ReadyCell* q = &ring.cells[size_t(brick.place) * ReadyAir::VOLUME + size_t((k * 10 + j) * 10 + i)]; for (int e = 0; e < 8; e++) { const double s = (e & 1 ? u : 1 - u) * (e & 2 ? v : 1 - v) * (e & 4 ? w : 1 - w); const ReadyCell& m = q[(e & 1) + (e & 2 ? 10 : 0) + (e & 4 ? 100 : 0)]; thick += s * m.thick; lit += s * m.light; }
        const double sheer = std::clamp(2.5 - Z, 0.0, 1.0), hide = 1 - std::exp(-double(ReadyAir::open(float(thick), ring.head.most)) * (sheer * deep[0] + (1 - sheer) * deep[1]) * go), g = std::min(lit / 255 * (sheer * bright[0] + (1 - sheer) * bright[1]), 1.0), day = std::clamp(dot(p, sun) / r * 5 + 0.3, 0.0, 1.0), glow = day * (0.45 * straight * std::pow(g, 8) + 0.5 * diffuse * g * g + 0.3 * g * g), sky = day * 0.2 * (0.2 + 0.8 * g * g);
        c[0] += see * hide * (glow + 0.2 * sky); c[1] += see * hide * (0.894 * glow + 0.36 * sky); c[2] += see * hide * (0.745 * glow + 0.62 * sky); see *= 1 - hide; t += go;
      }
      if (sea) { const V3 p = unit(eye + d * end); const double day = std::clamp(dot(p, sun) * 1.2, 0.0, 1.0); c[0] += see * 0.012 * day; c[1] += see * 0.028 * day; c[2] += see * 0.06 * day; const double haze = day * 0.06 / std::max(-dot(d, p), 0.12); c[0] += 0.15 * haze; c[1] += 0.33 * haze; c[2] += 0.62 * haze; }
    }
    const double o[3] = {c[0], c[1] / .894, c[2] / .745}; for (int e = 0; e < 3; e++) { double s = o[e]; s = s * (2.51 * s + 0.03) / (s * (2.43 * s + 0.59) + 0.14); pic[size_t(3 * (y * wide + x) + e)] = uint8_t(255 * std::pow(std::clamp(s, 0.0, 1.0), 1 / 2.2)); }
  }
  printf("%.1f steps for each pixel\n", double(steps) / double(wide * high)); FILE* f = fopen(argv[2], "wb"); fprintf(f, "P6 %d %d 255\n", wide, high); fwrite(pic.data(), 1, pic.size(), f); fclose(f);
}
