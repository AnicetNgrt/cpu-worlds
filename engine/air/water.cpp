// Open water: waves, foam, glitter, reflection, and light from below the surface.
#include "inside.hpp"
namespace cw {
namespace {
constexpr double LONG = 200, SHORT = 0.05, FIELD = 2e5;  // metres: longest and shortest wave, width of a field
void sine(F16 turns, F16& s, F16& c) {  // error below 5e-5
  F16 t = turns - floor(turns + 0.5f), q = t * t;
  c = mad(mad(mad(mad(q, 45.64645289f, -82.40350284f), q, 64.67342439f), q, -19.73104139f), q, 0.99995979f);
  s = t * mad(mad(mad(mad(q, 32.78134376f, -74.47797496f), q, 81.36681021f), q, -41.33121399f), q, 6.28305579f);
}
double part(uint32_t i) { i = (i ^ (i >> 15)) * 0x2c1b3c6du; i = (i ^ (i >> 12)) * 0x297a2d39u; return ((i ^ (i >> 15)) >> 4) / double(1u << 28); }
}  // namespace

void Waves::open(int) {
  for (int i = 0; i < COUNT; i++) { double step = std::log(LONG / SHORT) / COUNT; wave[i] = {}; wave[i].k = float(2 * M_PI / LONG * std::exp((i + part(i * 7 + 1)) * step)); wave[i].share = float(step); wave[i].turn = float(2 * M_PI * std::fmod(i * 0.6180339887498949, 1.0)); }
}
void Waves::begin(const AirState& s) {
  const double R = RADIUS[s.planet], g = 9.8; FacePoint at = locate(unit(s.camera.at)); const double cells = std::floor(R * M_PI / 2 / FIELD);
  V3 up = unit(s.camera.at), a = unit(cross({0, 0, 1}, std::fabs(up.z) > 0.999 ? V3{1, 0, 0} : up)); east = narrow(a); north = narrow(cross(up, a));
  for (int i = 0; i < COUNT; i++) {
    Wave& w = wave[i]; double x = (at.a + 1) / 2 * cells + part(i * 7 + 2), y = (at.b + 1) / 2 * cells + part(i * 7 + 3), fx = x - std::floor(x), fy = y - std::floor(y); uint32_t field = uint32_t(int(std::floor(x)) * 7919 + int(std::floor(y)) * 104729 + at.face * 1299709 + i);
    auto fade = [](double f) { double t = std::clamp(std::min(f, 1 - f) / 0.06, 0.0, 1.0); return t * t * (3 - 2 * t); }; w.strength = float(fade(fx) * fade(fy));
    V3 middle = direction(at.face, std::clamp((std::floor(x) + 0.5 - part(i * 7 + 2)) / cells * 2 - 1, -1.0, 1.0), std::clamp((std::floor(y) + 0.5 - part(i * 7 + 3)) / cells * 2 - 1, -1.0, 1.0)), e = unit(cross({0, 0, 1}, middle)), n = cross(middle, e), way = e * std::cos(w.turn) + n * std::sin(w.turn);
    double run = dot(way, s.camera.at - middle * R) * w.k / (2 * M_PI) - std::sqrt(g * w.k + 7.2e-5 * std::pow(w.k, 3)) * s.camera.time / (2 * M_PI) + part(field); w.phase = float(run - std::floor(run)); w.way = narrow(way); w.east = dot(w.way, east); w.north = dot(w.way, north);
  }
}

Rgb16 Air::water(F16 x, F16 y, F16 z, F16 depth, F16 wind_y, F16 wind_z, F16 width, Rgb16 ground, F16 sun_shadow, Rgb16 lamps) const {
  const AirState& s = *state; Spot p = s.spot(x, y, z); F16 d2 = mad(x, x, mad(y, y, z * z)), back = F16(-1.f) / sqrt(max(d2, 1e-6f)), nv = max((x * p.up.x + y * p.up.y + z * p.up.z) * back, 1e-3f);
  const F3 &e = s.waves.east, &n = s.waves.north; F16 we = wind_y * e.y + wind_z * e.z, wn = wind_y * n.y + wind_z * n.z, wind = sqrt(we * we + wn * wn) + 0.1f, ex = we / wind, ey = wn / wind;
  F16 ve = x * e.x + y * e.y + z * e.z, vn = x * n.x + y * n.y + z * n.z, flat = F16(1.f) / sqrt(max(ve * ve + vn * vn, 1e-6f)), stretch = min(F16(1.f) / (nv * nv), 1e5f) - 1.f; ve = ve * flat; vn = vn * flat;
  // Cox and Munk 1954: spread of slopes from the wind, laid out evenly over ln k from the longest wave this wind can raise.
  F16 all = mad(wind, 0.00512f, 0.003f), peak = F16(6.9f) / (wind * wind), even = all / max(log2(F16(500.f) / min(peak, 60.f)) * 0.693147f, 1.f), wet = max(depth, 0.02f);
  F16 se = 0.f, sn = 0.f, seen = 0.f, crest = 0.f, high = 0.f, bend = 0.f, crest_all = 0.f, push_e = 0.f, push_n = 0.f, widest = width * width * 9.f; float finest = _mm512_reduce_min_ps(width.v);
  for (const Waves::Wave& w : s.waves.wave) {
    float length = 6.2831853f / w.k; if (length < 3 * finest) break;
    F16 head = max(mad(ex * w.east + ey * w.north, 0.5f, 0.5f), 0.f), along = ve * w.east + vn * w.north, foot = widest * mad(along * along, stretch, 1.f); if (!((head > 0.42f) & (foot < length * length))) continue;
    F16 keep = clamp(mad(F16(length * length) / foot, 0.35f, -0.35f), 0.f, 1.f), q = peak / w.k, part = even * exp2(q * q * -1.8f) * (head * head * head * 3.3f * w.share) * clamp(wet * w.k, 0.f, 1.f) * w.strength, now = part * keep * keep, steep = sqrt(now * 2.f), si, co;
    sine(mad(x, w.k * w.way.x * 0.15915494f, mad(y, w.k * w.way.y * 0.15915494f, mad(z, w.k * w.way.z * 0.15915494f, w.phase + (push_e * w.east + push_n * w.north) * (w.k * 0.15915494f)))), si, co);  // long waves carry the short ones to and fro, so no pattern repeats
    F16 slope = steep * co * mad(steep, -si * 2.f, 1.f); se = mad(slope, w.east, se); sn = mad(slope, w.north, sn); seen = seen + now; high = mad(steep * (1 / w.k), si, high); F16 carry = steep * co * (1.6f / w.k); push_e = mad(carry, w.east, push_e); push_n = mad(carry, w.north, push_n);  // crests sharper than troughs (Stokes)
    if (length > 0.4f) bend = mad(steep * w.k * exp(depth * (w.k * -0.7f)), si, bend); if (length > 0.12f) crest = mad(steep, si, crest), crest_all = crest_all + now;
  }
  Water16 o; F16 nx = p.up.x - se * e.x - sn * n.x, ny = p.up.y - se * e.y - sn * n.y, nz = p.up.z - se * e.z - sn * n.z; V16 normal = unit(V16{nx, ny, nz}); o.nx = normal.x; o.ny = normal.y; o.nz = normal.z;
  o.spread = max(all * clamp(wet * 3.f, 0.15f, 1.f) - seen, 0.f) + 2e-5f;
  // White caps cover 3.84e-6 wind^3.41 of the sea (Monahan 1980): the sharpest crests. Those too small to see are an average.
  F16 caps = clamp(pow(wind, 3.41f) * 3.84e-6f, 1e-7f, 0.4f), rank = crest / sqrt(crest_all + 1e-9f) - sqrt(max(log2(caps) * -1.386f, 0.f)) + 0.7f, surf = smooth(0.5f, 0.05f, depth + high * 0.7f) * smooth(-1.2f, 1.f, crest / sqrt(crest_all + 1e-6f));
  o.foam = max(mix(caps, smooth(-0.2f, 1.5f, rank) * 0.7f, smooth(0.f, 0.004f, crest_all)), surf * 0.8f);
  o.depth = max(depth + high * smooth(0.f, 1.f, depth), 0.f); o.absorb = {0.29f, 0.065f, 0.02f}; o.scatter = {0.0012f, 0.0020f, 0.0034f};
  F16 focus = F16(1.f) / max(mad(clamp(depth, 0.f, 4.f) * 0.25f, clamp(bend, -1.6f, 1.6f), 1.f), 0.45f);  // light on the ground gathers under crests
  ground = {ground.r * focus, ground.g * focus, ground.b * focus}; return water(x, y, z, o, ground, sun_shadow, lamps);
}

Rgb16 Air::water(F16 x, F16 y, F16 z, const Water16& w, Rgb16 ground, F16 sun_shadow, Rgb16 lamps) const {
  const AirState& s = *state; Spot p = s.spot(x, y, z); V16 n{w.nx, w.ny, w.nz}, v = unit(V16{-x, -y, -z}), toward{s.sun.x, s.sun.y, s.sun.z}, half = unit(v + toward);
  F16 away = max(F16(0.04f) - dot(n, v), 0.f); n = unit(n + v * away);  // the back of a wave is never seen: what shows there is water at a grazing angle
  F16 nv = max(dot(n, v), 0.01f), nl = dot(n, toward), rough = sqrt(w.spread);
  // The sun in countless small mirrors: what the pixel cannot show is spread, never lost. Shadowing after Smith.
  F16 spread = w.spread + 2e-5f, nh = max(dot(n, half), 0.05f), nh2 = nh * nh, facets = exp((nh2 - 1.f) / (nh2 * spread)) / (spread * nh2 * nh2 * float(M_PI));
  auto hidden = [&](F16 c) { F16 a = c / sqrt(max((F16(1.f) - c * c) * spread, 1e-9f)); return pick(a < 1.6f, (mad(a, mad(a, 0.396f, -1.259f), 1.f)) / max(mad(a * a, 2.181f, a * 3.535f), 1e-4f), 0.f); };
  F16 vh = F16(1.f) - clamp(dot(half, v), 0.f, 1.f), vh2 = vh * vh, glitter = pick(nl > 0.f, facets * mad(vh2 * vh2 * vh, 0.98f, 0.02f) / (nv * 4.f * (F16(1.f) + hidden(nv) + hidden(max(nl, 1e-4f)))), F16(0.f));
  F16 mirrored = F16(0.02f) + exp2(log2(max(F16(1.f) - nv, 1e-6f)) * exp(rough * -1.9f) * 5.f) * 0.98f / mad(rough * sqrt(rough), 13.5f, 1.f);  // mean over the small waves, Bruneton and others 2010
  V16 r = n * (dot(n, v) * 2.f) - v; F16 lift = dot(r, p.up), high = sqrt(mad(lift, lift, w.spread * 0.8f)); r = unit(r + p.up * (high - lift));
  Rgb16 light = sun(x, y, z), up = sky(x, y, z, p.up.x, p.up.y, p.up.z), back = mirror(x, y, z, r.x, r.y, r.z, rough); F16 out[3], low = max(p.sun, 0.f);
  const F16 *a = &w.absorb.r, *b = &w.scatter.r, *l = &light.r, *u = &up.r, *m = &back.r, *g = &ground.r, *lamp = &lamps.r;
  for (int c = 0; c < 3; c++) {
    F16 direct = l[c] * sun_shadow, down = direct * low + u[c] + lamp[c], gone = a[c] + b[c], left = exp(gone * w.depth * -2.3f), below = mad(down * b[c] / gone, (F16(1.f) - left) * (0.33f * 0.54f * 0.3183f), mix(0.54f, 1.f, left) * g[c] * left);
    F16 sea = mad(m[c], mirrored, direct * glitter) + (F16(1.f) - mirrored) * below; out[c] = mix(sea, down * (0.5f * 0.3183f), w.foam);
  }
  return {out[0], out[1], out[2]};
}
}  // namespace cw
