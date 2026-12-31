// See climate.hpp and rules/pelagos.md. Alone: climate <data> pelagos|earth <level> [waves] [years]
// climate <data> <planet> <level> weather <count> [waves]: goes on from the kept state and writes the air about every hour, for clouds.cpp
#include "climate.hpp"
#include <cstdio>
#include <cstring>
#include <fstream>
#include "climate_flow.hpp"
namespace cw {
namespace {
constexpr double SIGMA = 5.670374e-8, SEA = 1025, CSEA = 3990, ICE = 917, CONDUCT = 2.2, BUCKET = 150;  // W/m2/K4, kg/m3, J/kg/K, kg/m3, W/m/K, kg/m2 of water that soil holds
constexpr int MONTHS = 12, LAYERS = 10, EVERY = 2;  // columns are worked out and vapour is carried every second step, one whole leap of the flow

// e^x to 1 part in 10^9, short enough to stand inside the columns.
inline double quick_exp(double x) {
  x = std::clamp(x, -700.0, 700.0) * 1.4426950408889634; double n = std::floor(x + 0.5), y = (x - n) * 0.6931471805599453; int64_t bits = (int64_t(n) + 1023) << 52; double two; std::memcpy(&two, &bits, 8);
  return two * (1 + y * (1 + y * (0.5 + y * (1.0 / 6 + y * (1.0 / 24 + y * (1.0 / 120 + y * (1.0 / 720 + y * (1.0 / 5040 + y / 40320))))))));
}

struct Month { float warm = 0, warm2 = 0, rain = 0, snow = 0, runoff = 0, e = 0, n = 0, speed = 0, speed2 = 0, sun = 0, wet_e = 0, wet_n = 0, wet = 0, lapse = 0, vapour = 0, cloud = 0, mid = 0, high = 0; };  // sums over the steps of a month

struct Air {
  const ClimateRules& r; const double radius; Flow f; int nlat, nlon, L; size_t cells; double g, kappa, eps, dt, time = 0;
  Vec land, height, glacier;           // share of land 0 or 1, metres, 0 or 1
  Vec big, be, bn;                     // vapour and wind with their neighbours across the edges of the map
  Vec pu, pv, pt;                      // what the columns do to wind and temperature, held for EVERY steps
  Vec q, qn, tp, up, vp;               // vapour (kg/kg); temperature and wind of the step before
  Vec ts, sea, ice, soil, snow;        // K at the surface, K of the mixed layer, m of sea ice, kg/m2 of water, kg/m2 of snow
  Vec fallen;                          // kg/m2 of rain and snow since the last file of weather()
  Vec stress_e, stress_n, gyre;        // N/m2 over a month, and the stream function of the sea, m2/s
  std::vector<Month> sums;             // [month][cell]
  Vec steps = Vec(MONTHS, 0); bool record = false, days = false;  // days: with day and night
  V3 sunward = {1, 0, 0};
  double exner[LAYERS], climb[LAYERS], step_up[LAYERS];  // (1/sigma)^kappa, and from each layer to the one above it: ln of the pressure ratio, cooling of a dry parcel
  double energy_in = 0, energy_out = 0, rained = 0, rose = 0;

  Air(const ClimateRules& rules, double radius_, int waves)
      : r(rules), radius(radius_), f(waves, LAYERS, radius_, 2 * M_PI * (1 / rules.day + 1 / rules.year), rules.gas, rules.gas / rules.heat, std::floor(std::min(radius_ / (waves * 105.0), 0.5 * rules.day / (4 * M_PI)))),  // the step must also be short beside the turning of the wind
        nlat(f.nlat), nlon(f.nlon), L(LAYERS), cells(size_t(nlat) * nlon), g(rules.gravity), kappa(rules.gas / rules.heat), eps(rules.gas / rules.vapour), dt(f.dt) {
    land.assign(cells, 0); height = glacier = ts = sea = ice = soil = snow = fallen = stress_e = stress_n = gyre = land; q.assign(cells * L, 0); qn = tp = up = vp = pu = pv = pt = q; sums.resize(MONTHS * cells);
    for (int k = 0; k < L; k++) { exner[k] = std::pow(f.mid[k], -kappa); climb[k] = k + 1 < L ? std::log(f.mid[k] / f.mid[k + 1]) : 0; step_up[k] = std::exp(kappa * climb[k]); }
  }
  double brought(int j, double sea_now) const {  // W/m2 from the deep sea
    if (r.known_sea.empty()) return 0;
    const double x = f.mu[j] * f.mu[j] * double(r.known_sea.size() - 1); const size_t k = std::min(r.known_sea.size() - 2, size_t(x)); return r.deep * (std::max(r.freezing - 1.8, r.freezing + r.known_sea[k] + (x - double(k)) * (r.known_sea[k + 1] - r.known_sea[k])) - sea_now);
  }
  double latitude(int j) const { return std::asin(f.mu[j]); }
  // Over water, brine and thin acid alike: what is dissolved moves the freezing point far more than the vapour
  double saturation(double t, double p) const { double e = 610.78 * quick_exp(r.latent / r.vapour * (1 / 273.15 - 1 / t)); return e >= p ? 1 : eps * e / (p - (1 - eps) * e); }

  void begin() {
    double solar = r.sunlight / 4, mean = std::pow(solar * 0.7 / SIGMA, 0.25) + 33;
    Vec h(cells); for (size_t c = 0; c < cells; c++) h[c] = height[c];
    f.start(h, g, mean - 25, r.pressure, [&](int j, int i) { double s = f.mu[j]; return 15 - 45 * s * s + r.disturbance * disturbance(r.seed, 0, i, j); });
    Vec smooth = f.smooth_hills(g);
    for (int j = 0; j < nlat; j++) for (int i = 0; i < nlon; i++) { size_t c = f.at(j, i); double s = f.mu[j];
      sea[c] = std::max(r.freezing - 1.8, mean + 14 - 45 * s * s); ts[c] = land[c] > 0 ? mean + 14 - 45 * s * s - 0.0065 * smooth[c] : sea[c]; soil[c] = 80;
      for (int k = 0; k < L; k++) { double t = mean - 10 - 45 * s * s, p = r.pressure * f.mid[k]; tp[c * L + k] = t; q[c * L + k] = 0.5 * saturation(t - 60 * (1 - f.mid[k]), p); } }
  }

  // Sunlight above the air, mean of one day.
  double sun(int j) const {
    double season = 2 * M_PI * (time / r.year - 79.3 / 365.25), dec = std::asin(std::sin(r.tilt * M_PI / 180) * std::sin(season)), lat = latitude(j);
    double x = -std::tan(lat) * std::tan(dec), h = x >= 1 ? 0 : x <= -1 ? M_PI : std::acos(x);
    return r.sunlight / M_PI * (h * std::sin(lat) * std::sin(dec) + std::cos(lat) * std::cos(dec) * std::sin(h));
  }

  // Sunlight above the air at this moment, with day and night.
  double sun_now(int j, int i) const { const double lon = 2 * M_PI * i / nlon, c = std::sqrt(1 - f.mu[j] * f.mu[j]); return r.sunlight * std::max(0.0, c * std::cos(lon) * sunward.x + c * std::sin(lon) * sunward.y + f.mu[j] * sunward.z); }
  V3 toward_sun() const {
    if (r.toward_sun) return r.toward_sun(time);
    const double season = 2 * M_PI * (time / r.year - 79.3 / 365.25), dec = std::asin(std::sin(r.tilt * M_PI / 180) * std::sin(season)), lon = M_PI - 2 * M_PI * std::fmod(time / r.day, 1.0);  // midnight at longitude 0 at time 0
    return {std::cos(dec) * std::cos(lon), std::cos(dec) * std::sin(lon), std::sin(dec)};
  }

  struct Tally { double in = 0, out = 0, rain = 0, rise = 0; };

  void column(int j, int i, double light, double* dU, double* dV, double* dT, Month& m, Tally& tally) {
    const size_t c = f.at(j, i); const double cosl = std::sqrt(1 - f.mu[j] * f.mu[j]), ps = std::exp(f.lnp[c]), two = 2 * this->dt, dt = EVERY * this->dt;
    double t[LAYERS], w[LAYERS], u[LAYERS], v[LAYERS], p[LAYERS], mass[LAYERS], z[LAYERS], sat[LAYERS], t0[LAYERS], q0[LAYERS];
    double zz = 0;
    for (int k = L - 1; k >= 0; k--) {
      t[k] = t0[k] = std::clamp(tp[c * L + k], 120.0, 400.0); w[k] = q0[k] = q[c * L + k]; u[k] = up[c * L + k] / cosl; v[k] = vp[c * L + k] / cosl;
      p[k] = ps * f.mid[k]; mass[k] = ps * f.thick[k] / g; sat[k] = saturation(t[k], p[k]);
      z[k] = zz + r.gas * t[k] / g * f.alpha[k]; if (k) zz += r.gas * t[k] / g * f.lnr[k];
    }
    const bool sealand = land[c] < 0.5; const int B = L - 1;

    // Clouds where the air is nearly full of water; they send light back and hold heat, as far as there is water: 3% of the vapour of a layer, of which 1 g/m2 has an optical depth of 0.15. Cold air has thin clouds.
    double cloud[LAYERS], cover = 0, deck = 0;
    for (int k = 0; k < L; k++) { double x = std::clamp((w[k] / sat[k] - 0.7) / 0.3, 0.0, 1.0); cloud[k] = x * x * (1 - quick_exp(-4.5 * w[k] * mass[k])); if (f.mid[k] > 0.15) cover = std::max(cover, cloud[k]); }
    if (sealand) {  // a lid of warm air over cooler water traps a low deck (Klein and Hartmann 1993)
      int k = B; while (k > 0 && f.mid[k] > 0.7) k--; const double x = (0.7 - f.mid[k]) / (f.mid[k + 1] - f.mid[k]), lid = (1 - x) * t[k] * exner[k] + x * t[k + 1] * exner[k + 1] - ts[c];
      deck = std::clamp(0.057 * lid - 0.557, 0.0, 0.9); cover = 1 - (1 - cover) * (1 - deck);
    }
    double white;  // share of light the ground sends back
    if (sealand) white = ice[c] > 0 ? 0.07 + 0.42 * std::min(1.0, ice[c] / 0.5) * (ts[c] > r.freezing - 0.5 ? 0.75 : 1) : 0.07;
    else { double dry = 0.33 - 0.17 * std::min(1.0, soil[c] / (0.6 * BUCKET)), s = std::min(1.0, snow[c] / 30); white = glacier[c] > 0 ? 0.55 + 0.2 * s : dry + (0.65 - dry) * s; }  // old ice where the wind takes all snow, fresh snow on ice, snow between plants and stones
    double down = light * (1 - r.haze_white) * (1 - r.cloud_white * cover) * 0.97, absorbed = 0;
    {
      double x = down; for (int k = 0; k < L; k++) { double a = 1 - quick_exp(-(r.sun_dry + r.sun_wet * w[k]) * mass[k] / 1e4); t[k] += two * x * a / (mass[k] * r.heat); absorbed += x * a; x *= 1 - a; }
      down = x;
    }
    double net = down * (1 - white), flux[LAYERS + 1], through[LAYERS], glow[LAYERS]; flux[0] = 0;
    for (int k = 0; k < L; k++) { through[k] = quick_exp(-((r.grey_dry + r.grey_wet * w[k]) * mass[k] / 1e4 + r.cloud_grey * cloud[k])); glow[k] = SIGMA * t0[k] * t0[k] * t0[k] * t0[k]; flux[k + 1] = flux[k] * through[k] + glow[k] * (1 - through[k]); }
    double upward = SIGMA * ts[c] * ts[c] * ts[c] * ts[c], back = flux[L];
    for (int k = L - 1; k >= 0; k--) { double next = upward * through[k] + glow[k] * (1 - through[k]); t[k] += two * (flux[k] + upward - flux[k + 1] - next) / (mass[k] * r.heat); upward = next; }
    tally.in += absorbed + net; tally.out += upward;

    // The ground and the lowest air trade heat, water and push.
    const double rho = p[B] / (r.gas * t0[B]), wind = std::sqrt(u[B] * u[B] + v[B] * v[B] + 4), warm = t0[B] * exner[B];
    double calm = ts[c] < warm ? 1 / (1 + 10 * g * z[B] * (warm - ts[c]) / (warm * wind * wind)) : std::min(2.0, std::sqrt(1 + 16 * g * z[B] * (ts[c] - warm) / (warm * wind * wind)));
    const double drag0 = sealand ? 0.0011 : 0.0035, drag = drag0 * calm, trade = rho * drag * wind;
    double wetness = sealand || snow[c] > 1 || glacier[c] > 0 ? 1 : std::min(1.0, soil[c] / (0.75 * BUCKET));
    double qs = saturation(ts[c], ps), slope = qs * r.latent / (r.vapour * ts[c] * ts[c]), rise = trade * wetness * (qs - w[B]); if (rise < 0) { rise = trade * (qs - w[B]); wetness = 1; }
    double warmth = trade * r.heat * (ts[c] - warm), gain = net + back - SIGMA * ts[c] * ts[c] * ts[c] * ts[c] - warmth - r.latent * rise;
    double stiff = 4 * SIGMA * ts[c] * ts[c] * ts[c] + trade * (r.heat + r.latent * wetness * slope), change = 0, out = 0;
    if (sealand && ice[c] <= 0) {
      double cap = SEA * CSEA * r.mixed_layer; change = dt * (gain + brought(j, sea[c])) / (cap + dt * stiff); sea[c] += change; ts[c] = sea[c];
      if (sea[c] < r.freezing - 1.8) { ice[c] = (r.freezing - 1.8 - sea[c]) * cap / (ICE * r.melting); sea[c] = r.freezing - 1.8; }
    } else if (sealand) {
      double cap = ICE * 2100 * std::clamp(ice[c], 0.1, 0.5), lead = CONDUCT / std::max(ice[c], 0.1), tf = r.freezing - 1.8, from = lead * (tf - ts[c]);
      change = dt * (gain + from) / (cap + dt * (stiff + lead)); ts[c] += change; from -= lead * change; ice[c] += dt * (from - brought(j, sea[c])) / (ICE * r.melting);
      if (ts[c] > r.freezing) { ice[c] -= (ts[c] - r.freezing) * cap / (ICE * r.melting); ts[c] = r.freezing; }
      double cs = SEA * CSEA * r.mixed_layer; ice[c] -= (sea[c] - tf) * cs / (ICE * r.melting); sea[c] = tf;
      if (ice[c] <= 0) { sea[c] = tf - ice[c] * ICE * r.melting / cs; ice[c] = 0; ts[c] = sea[c]; }
      ice[c] = std::min(ice[c], 5.0);
    } else {
      double cap = 8e6; change = dt * gain / (cap + dt * stiff); ts[c] += change;
      if (ts[c] > r.freezing && (snow[c] > 0 || glacier[c] > 0)) { double melt = (ts[c] - r.freezing) * cap / r.melting; if (glacier[c] > 0) { ts[c] = r.freezing; snow[c] = std::max(0.0, snow[c] - melt); } else { melt = std::min(melt, snow[c]); snow[c] -= melt; soil[c] += melt; ts[c] -= melt * r.melting / cap; } }
    }
    rise += trade * wetness * slope * change; warmth += trade * r.heat * change;
    if (!sealand) { double from = std::min(snow[c], std::max(0.0, dt * rise)); snow[c] -= from; if (glacier[c] <= 0) { soil[c] -= dt * rise - from; if (soil[c] < 0) { rise += soil[c] / dt; soil[c] = 0; } } }
    t[B] += two * warmth / (mass[B] * r.heat); w[B] += two * rise / mass[B]; tally.rise += rise;
    const double push = trade;
    if (sealand) { double keep = dt / (30 * 86400.0); stress_e[c] += keep * (push * u[B] - stress_e[c]); stress_n[c] += keep * (push * v[B] - stress_n[c]); }

    // Turbulence mixes layers that shear or stand on their head (Louis 1979).
    {
      double kz[LAYERS] = {0}; for (int k = 0; k < B; k++) {
        double dz = z[k] - z[k + 1], a = t[k] * exner[k], b = t[k + 1] * exner[k + 1], sh2 = ((u[k] - u[k + 1]) * (u[k] - u[k + 1]) + (v[k] - v[k + 1]) * (v[k] - v[k + 1])) / (dz * dz) + 1e-7, ri = g * (a - b) / (0.5 * (a + b) * dz * sh2);
        double h = 0.4 * (z[k] + z[k + 1]) / 2, len = h / (1 + h / 150), fr = ri < 0 ? std::sqrt(1 - 16 * ri) : 1 / ((1 + 5 * ri) * (1 + 5 * ri)); kz[k] = std::min(300.0, 0.1 + len * len * std::sqrt(sh2) * fr) * rho * f.mid[k] / f.mid[B] / dz; }
      double up_[LAYERS], x[4][LAYERS]; double* set[4] = {u, v, t, w}; double lift[LAYERS]; for (int k = 0; k < L; k++) { lift[k] = g * z[k] / r.heat; t[k] += lift[k]; }
      for (int n = 0; n < 4; n++) { double d = 0; for (int k = 0; k < L; k++) {
          double A = k ? two * kz[k - 1] / mass[k] : 0, C = k < B ? two * kz[k] / mass[k] : 0, D = 1 + A + C + (k == B && n < 2 ? two * push / mass[B] : 0) + (k == 0 && n < 2 ? two / (5 * 86400.0) : 0);
          double den = D - A * (k ? up_[k - 1] : 0); up_[k] = C / den; x[n][k] = d = (set[n][k] + A * (k ? d : 0)) / den; }
        for (int k = B; k >= 0; k--) set[n][k] = x[n][k] + (k < B ? up_[k] * set[n][k + 1] : 0); }
      for (int k = 0; k < L; k++) t[k] -= lift[k];
    }

    // Warm wet air rises in towers and rains (Frierson 2007): the column leans toward the warmth of a rising parcel.
    double fall = 0;
    {
      double tr[LAYERS], qr[LAYERS], a = t[B], qa = w[B], sum = 0; int top = -1; bool wet = false;
      for (int k = B; k >= 0; k--) {
        if (k < B) { const double dl = climb[k];
          if (!wet) a *= step_up[k];
          else { auto rate = [&](double x, double at) { double s = saturation(x, at); return (r.gas * x + r.latent * s) / (r.heat + r.latent * r.latent * s * eps / (r.gas * x * x)); }; double mid = a + 0.5 * dl * rate(a, p[k + 1]); a += dl * rate(mid, 0.5 * (p[k] + p[k + 1])); } }
        double s = saturation(a, p[k]);
        if (!wet && s < qa) { wet = true; for (int n = 0; n < 3; n++) { double ds = s * r.latent / (r.vapour * a * a), d = (qa - s) / (1 + r.latent / r.heat * ds); a += r.latent / r.heat * d; qa -= d; s = saturation(a, p[k]); } }
        tr[k] = a; qr[k] = 0.7 * std::min(s, 1.0); if (k < B) sum -= (a - t[k]) * climb[k];
        if (a > t[k] && sum > 0 && k < B) top = k;
        if (a < 130 || (sum < -8)) break;
      }
      if (top >= 0) {
        auto totals = [&](int from, double& dry, double& heat, double& m) { dry = heat = m = 0; for (int k = from; k < L; k++) { dry += (w[k] - qr[k]) * mass[k]; heat += (tr[k] - t[k]) * mass[k]; m += mass[k]; } };
        double water, heat, m; totals(top, water, heat, m); const double part = 1 - quick_exp(-two / 7200);
        if (heat > 0 && water > 0) { double shift = (r.latent / r.heat * water - heat) / m; for (int k = top; k < L; k++) { t[k] += part * (tr[k] + shift - t[k]); w[k] += part * (qr[k] - w[k]); } fall += part * water; }
        else if (heat > 0) {
          while (top < B && water <= 0) totals(++top, water, heat, m);
          if (top < B) { double all = 0, ref = 0; for (int k = top; k < L; k++) { all += w[k] * mass[k]; ref += qr[k] * mass[k]; } for (int k = top; k < L; k++) { t[k] += part * (tr[k] - heat / m - t[k]); w[k] += part * (qr[k] * all / ref - w[k]); } }
        }
      }
    }
    // Air fuller than full rains at once.
    for (int k = 0; k < L; k++) { double s = saturation(t[k], p[k]); if (w[k] > s) { double d = (w[k] - s) / (1 + r.latent * r.latent * s / (r.heat * r.vapour * t[k] * t[k])); w[k] -= d; t[k] += r.latent / r.heat * d; fall += d * mass[k]; } }

    fall /= two; tally.rain += fall; fallen[c] += dt * fall; const double near = t[B] * exner[B];
    if (!sealand && near < r.freezing + 1) snow[c] = std::min(snow[c] + dt * fall, 2000.0);
    if (!sealand && glacier[c] <= 0) {
      if (near >= r.freezing + 1) soil[c] += dt * fall;
      double fill = soil[c] / BUCKET; out = fall * (near < r.freezing + 1 ? 0 : 1) * std::min(1.0, fill * fill * fill); soil[c] -= dt * out;  // patches of ground are full before the rest is
      if (soil[c] > BUCKET) { out += (soil[c] - BUCKET) / dt; soil[c] = BUCKET; }
    }
    for (int k = 0; k < L; k++) { dU[k] += (u[k] - up[c * L + k] / cosl) / two * cosl; dV[k] += (v[k] - vp[c * L + k] / cosl) / two * cosl; dT[k] += (t[k] - t0[k]) / two; q[c * L + k] = std::max(0.0, w[k]); }

    if (record) {
      double low = std::log(10 / 0.05) / std::log(std::max(z[B], 30.0) / (sealand ? 0.0005 : 0.05)); if (sealand) low = std::log(10 / 0.0005) / std::log(z[B] / 0.0005);
      double e = u[B] * low, n = v[B] * low, s = std::hypot(e, n), two_m = 0.5 * near + 0.5 * ts[c]; int a = L - 3;
      m.warm += two_m; m.warm2 += (two_m - 273) * (two_m - 273); m.rain += fall; m.snow += near < r.freezing + 1 ? fall : 0; m.runoff += out; m.e += e; m.n += n; m.speed += s; m.speed2 += s * s; m.sun += down;
      m.wet_e += fall * u[a]; m.wet_n += fall * v[a]; m.wet += fall; m.lapse += (t[a] - near) / (z[a] - 2);
      { const double hill = height[c]; auto free = [&](double up) { int k = L - 1; while (k > 1 && hill + z[k - 1] < up) k--; return t[k] + (t[k - 1] - t[k]) * (up - hill - z[k]) / (z[k - 1] - z[k]); }; m.mid += free(2500); m.high += free(5000); } double all = 0; for (int k = 0; k < L; k++) all += w[k] * mass[k]; m.vapour += all; m.cloud += cover;
    }
  }

  // Vapour rides with the wind: look where the air came from, and read the vapour there.
  void carry() {
    const int H = 3, W = nlon + 2 * H; const double dt = EVERY * this->dt; big.resize(size_t(nlat + 2 * H) * W * L); be.resize(big.size()); bn.resize(big.size());
    auto from = [&](int j, int i, double& sign) { sign = 1; i -= H; if (j < 0) { j = -1 - j; i += nlon / 2; sign = -1; } if (j >= nlat) { j = 2 * nlat - 1 - j; i += nlon / 2; sign = -1; } return f.at(j, ((i % nlon) + nlon) % nlon) * L; };
#pragma omp parallel for
    for (int jj = 0; jj < nlat + 2 * H; jj++) for (int ii = 0; ii < W; ii++) { double s; size_t c = from(jj - H, ii, s), b = (size_t(jj) * W + ii) * L; for (int k = 0; k < L; k++) { big[b + k] = q[c + k]; be[b + k] = s * f.U[c + k]; bn[b + k] = s * f.V[c + k]; } }
    Vec lat(nlat + 2 * H); for (int j = 0; j < nlat; j++) lat[j + H] = latitude(j); for (int h = 0; h < H; h++) { lat[H - 1 - h] = -M_PI - lat[H + h]; lat[nlat + H + h] = M_PI - lat[nlat + H - 1 - h]; }
    const double step = 2 * M_PI / nlon; Vec before(nlat), after(nlat);
#pragma omp parallel for schedule(static)
    for (int j = 0; j < nlat; j++) {
      double la = latitude(j), sl = std::sin(la), cl = std::cos(la);
      for (int i = 0; i < nlon; i++) for (int k = 0; k < L; k++) {
        const size_t c = f.at(j, i) * L + k; double e = f.U[c] / cl, n = f.V[c] / cl, ll = 0, ph = 0, value = 0; const double lo = i * step;
        for (int pass = 0; pass < 2; pass++) {
          double s = std::hypot(e, n) * dt / radius * (pass ? 1 : 0.5), cs = std::cos(s), sn = s > 1e-12 ? std::sin(s) / s * dt / radius * (pass ? 1 : 0.5) : 0, x = cs * cl + sn * n * sl, y = -sn * e, zz = cs * sl - sn * n * cl;
          ll = lo + std::atan2(y, x); ph = std::asin(std::clamp(zz, -1.0, 1.0));
          double xf = ll / step + H, yf; int xi = int(std::floor(xf)); xf -= xi; int yi = std::clamp(int((ph / M_PI + 0.5) * nlat - 0.5) + H, 1, nlat + 2 * H - 3); while (yi > 1 && lat[yi] > ph) yi--; while (yi < nlat + 2 * H - 3 && lat[yi + 1] <= ph) yi++; yf = (ph - lat[yi]) / (lat[yi + 1] - lat[yi]);
          xi = ((xi - H) % nlon + nlon) % nlon + H; const size_t b = (size_t(yi) * W + xi) * L + k, dx = L, dy = size_t(W) * L;
          if (!pass) { auto mix = [&](const Vec& a) { return (1 - yf) * ((1 - xf) * a[b] + xf * a[b + dx]) + yf * ((1 - xf) * a[b + dy] + xf * a[b + dy + dx]); }; double cm = std::max(0.02, std::cos(ph)); e = 0.5 * (e + mix(be) / cm); n = 0.5 * (n + mix(bn) / cm); if (std::fabs(la) > 1.45) { e = f.U[c] / cl; n = f.V[c] / cl; } }
          else {
            auto cubic = [](double x, double* w) { w[0] = -x * (x - 1) * (x - 2) / 6; w[1] = (x + 1) * (x - 1) * (x - 2) / 2; w[2] = -(x + 1) * x * (x - 2) / 2; w[3] = (x + 1) * x * (x - 1) / 6; }; double wx[4], wy[4]; cubic(xf, wx); cubic(yf, wy);
            for (int a = 0; a < 4; a++) { double row = 0; for (int d = 0; d < 4; d++) row += wx[d] * big[b + (a - 1) * dy + (d - 1) * dx]; value += wy[a] * row; }
            double c0 = big[b], c1 = big[b + dx], c2 = big[b + dy], c3 = big[b + dy + dx]; value = std::clamp(value, std::min({c0, c1, c2, c3}), std::max({c0, c1, c2, c3}));
          }
        }
        qn[c] = value;
      }
    }
    // Up and down, then one factor for the whole planet so that no water is made or lost. Without a sea the air keeps its known stock: what the ground swallows, vents give back.
#pragma omp parallel for schedule(static)
    for (int j = 0; j < nlat; j++) { double b0 = 0, b1 = 0;
      for (int i = 0; i < nlon; i++) { const size_t c = f.at(j, i); const double* x = &qn[c * L]; double flow[LAYERS + 1] = {0}, air = std::exp(f.lnp[c]) * f.weight[j];
        for (int k = 0; k + 1 < L; k++) { double s = f.rise[c * L + k] * dt; flow[k + 1] = s > 0 ? s * x[k] : s * x[k + 1]; }
        for (int k = 0; k < L; k++) { double div = ((k + 1 < L ? f.rise[c * L + k] : 0) - (k ? f.rise[c * L + k - 1] : 0)) * dt / f.thick[k], y = std::max(0.0, x[k] * (1 + div) - (flow[k + 1] - flow[k]) / f.thick[k]); b0 += q[c * L + k] * f.thick[k] * air; b1 += y * f.thick[k] * air; q[c * L + k] = y; } }
      before[j] = b0; after[j] = b1; }
    double b0 = 0, b1 = 0; for (int j = 0; j < nlat; j++) { b0 += before[j]; b1 += after[j]; } if (r.steam > 0) { b0 = 0; for (int j = 0; j < nlat; j++) b0 += r.steam * r.gravity * nlon * f.weight[j]; } const double keep = b1 > 0 ? b0 / b1 : 1;
#pragma omp parallel for schedule(static)
    for (size_t c = 0; c < cells * L; c++) q[c] *= keep;
  }

  // The wind drags the sea: great gyres (Stommel 1948), a surface layer pushed aside (Ekman 1905), cold water rising where it leaves.
  void ocean(double span) {
    const double dy = M_PI * radius / nlat, dl = 2 * M_PI / nlon, depth = 500; auto open = [&](int j, int i) { return j >= 0 && j < nlat && land[f.at(j, (i + nlon) % nlon)] < 0.5; };
    Vec curl(cells, 0), me(cells, 0), mn(cells, 0);
    for (int j = 1; j + 1 < nlat; j++) { double cl = std::cos(latitude(j)), dx = radius * cl * dl, cor = 2 * f.omega * f.mu[j], slow = 1.0 / (2.5 * 86400);
      for (int i = 0; i < nlon; i++) { size_t c = f.at(j, i); if (land[c] > 0.5) continue; size_t w = f.at(j, (i + nlon - 1) % nlon), e = f.at(j, (i + 1) % nlon), s = f.at(j - 1, i), n = f.at(j + 1, i);
        auto pick = [&](const Vec& a, size_t o) { return land[o] > 0.5 ? a[c] : a[o]; };
        curl[c] = ((pick(stress_n, e) - pick(stress_n, w)) / (2 * dx) - (pick(stress_e, n) * std::cos(latitude(j + 1)) - pick(stress_e, s) * std::cos(latitude(j - 1))) / (2 * dy * cl)) / SEA;
        double d = SEA * (cor * cor + slow * slow); me[c] = (slow * stress_e[c] + cor * stress_n[c]) / d; mn[c] = (slow * stress_n[c] - cor * stress_e[c]) / d; } }
    for (int it = 0; it < 30; it++) for (int colour = 0; colour < 2; colour++)
#pragma omp parallel for
      for (int j = 1; j < nlat - 1; j++) { double cl = std::cos(latitude(j)), dx = radius * cl * dl, beta = 2 * f.omega * cl / radius, fr = beta * 1.2 * radius * dl;  // the western current is as wide as the grid can carry
        for (int i = (j + colour) & 1; i < nlon; i += 2) { size_t c = f.at(j, i); if (land[c] > 0.5) continue;
          double e = gyre[f.at(j, (i + 1) % nlon)], w = gyre[f.at(j, (i + nlon - 1) % nlon)], n = gyre[f.at(j + 1, i)], s = gyre[f.at(j - 1, i)], ax = fr / (dx * dx), ay = fr / (dy * dy), up = beta / dx;
          double next = (ax * (e + w) + ay * (n + s) + up * e - curl[c]) / (2 * ax + 2 * ay + up); gyre[c] += 1.3 * (next - gyre[c]); } }
    // Move heat through the edges of the cells. What leaves one cell enters the next.
    Vec east(cells, 0), north(cells, 0), next = sea; const int parts = std::max(1, int(std::ceil(span / 21600)));
    double deep = 0, size = 0; for (int j = 0; j < nlat; j++) if (std::fabs(latitude(j)) > 0.9) for (int i = 0; i < nlon; i++) if (open(j, i)) { deep += sea[f.at(j, i)] * std::cos(latitude(j)); size += std::cos(latitude(j)); } deep = size > 0 ? deep / size : 275;
    // The wind piles warm water up against the far coast until its slope pushes back: the cold water lies deep there and shallow at the other side.
    Vec warm(cells, 130);  // m of warm water
#pragma omp parallel for
    for (int j = 0; j < nlat; j++) { const double dx = radius * std::cos(latitude(j)) * dl; if (std::fabs(latitude(j)) > 0.7) continue;
      int shore = 0; while (shore < nlon && open(j, shore)) shore++; if (shore == nlon) continue;
      for (int i = 1; i < nlon;) { if (!open(j, shore + i)) { i++; continue; }
        int n = 0; double h = 0, sum = 0; while (i + n < nlon && open(j, shore + i + n)) { const size_t c = f.at(j, (shore + i + n) % nlon); h += stress_e[c] * dx / (SEA * 0.05 * 130); warm[c] = h; sum += h; n++; }
        for (int k = 0; k < n; k++) { double& h1 = warm[f.at(j, (shore + i + k) % nlon)]; h1 = std::max(15.0, 130 + h1 - sum / n); } i += n; } }
    Vec lost(nlat), wide(nlat);
    for (int part = 0; part < parts; part++) {
      const double d = span / parts;
#pragma omp parallel for
      for (int j = 0; j < nlat; j++) { double cl = std::cos(latitude(j)), dx = radius * cl * dl;
        for (int i = 0; i < nlon; i++) { size_t c = f.at(j, i), e = f.at(j, (i + 1) % nlon), n = f.at(std::min(j + 1, nlat - 1), i); east[c] = north[c] = 0; if (land[c] > 0.5) continue;
          if (open(j, i + 1)) { int a = std::max(j - 1, 0), b = std::min(j + 1, nlat - 1); double v = -0.25 * (gyre[f.at(b, i)] + gyre[f.at(b, (i + 1) % nlon)] - gyre[f.at(a, i)] - gyre[f.at(a, (i + 1) % nlon)]) / dy / depth + 0.5 * (me[c] + me[e]) / r.mixed_layer; v = std::clamp(v, -0.3 * dx / d, 0.3 * dx / d); east[c] = v * (v > 0 ? sea[c] : sea[e]) + 1500 * (sea[c] - sea[e]) / dx * std::min(1.0, dx * dx / (6000 * d)); north[c] = 0; }
          if (open(j + 1, i)) { double w = 0.25 * (gyre[f.at(j, (i + 1) % nlon)] + gyre[f.at(j + 1, (i + 1) % nlon)] - gyre[f.at(j, (i + nlon - 1) % nlon)] - gyre[f.at(j + 1, (i + nlon - 1) % nlon)]) / dx / depth + 0.5 * (mn[c] + mn[n]) / r.mixed_layer; w = std::clamp(w, -0.3 * dy / d, 0.3 * dy / d); north[c] = w * (w > 0 ? sea[c] : sea[n]) + 1500 * (sea[c] - sea[n]) / dy; } } }
#pragma omp parallel for
      for (int j = 0; j < nlat; j++) { double cl = std::cos(latitude(j)), dx = radius * cl * dl, cn = std::cos(latitude(j) + 0.5 * M_PI / nlat), cs = std::cos(latitude(j) - 0.5 * M_PI / nlat); lost[j] = wide[j] = 0;
        for (int i = 0; i < nlon; i++) { size_t c = f.at(j, i), w = f.at(j, (i + nlon - 1) % nlon); if (land[c] > 0.5) continue; double s = j ? north[c - nlon] : 0;
          // water that leaves a cell is replaced from below, water that gathers sinks as warm as it is
          double leave = 0; auto speed = [&](double flow, double here, double there) { return flow / (0.5 * (here + there)); };
          if (open(j, i + 1)) leave += speed(east[c], sea[c], sea[f.at(j, (i + 1) % nlon)]) / dx;
          if (open(j, i - 1)) leave -= speed(east[w], sea[c], sea[w]) / dx;
          if (open(j + 1, i)) leave += speed(north[c], sea[c], sea[c + nlon]) * cn / (dy * cl);
          if (open(j - 1, i)) leave -= speed(s, sea[c], sea[c - nlon]) * cs / (dy * cl);
          double below = sea[c] - 0.7 * std::max(0.0, sea[c] - deep) * std::exp(-warm[c] / 60), fill = leave > 0 ? leave * below : leave * sea[c];
          next[c] = sea[c] + d * (fill - (east[c] - east[w]) / dx - (north[c] * cn - s * cs) / (dy * cl)); lost[j] += (sea[c] - next[c]) * cl; wide[j] += cl; } }
      // What the deep sea takes it gives back everywhere, slowly: over a year it neither warms nor cools.
      double gone = 0, all = 0; for (int j = 0; j < nlat; j++) { gone += lost[j]; all += wide[j]; } gone = all > 0 ? gone / all : 0;
#pragma omp parallel for
      for (size_t c = 0; c < cells; c++) sea[c] = land[c] > 0.5 ? sea[c] : next[c] + gone;
    }
  }

  void run(double years, bool keep) {
    const int64_t n = int64_t(years * r.year / dt), per = std::max<int64_t>(1, int64_t(86400 / dt)); record = keep; if (keep) { std::fill(sums.begin(), sums.end(), Month{}); std::fill(steps.begin(), steps.end(), 0); }
    std::vector<Tally> rows(nlat);
    for (int64_t s = 0; s < n; s++) {
      if (f.mean_lnp == 0) f.lnp.assign(cells, std::log(r.pressure));
      const bool work = s % EVERY == 0; const int month = std::min(MONTHS - 1, int(std::fmod(time / r.year, 1.0) * MONTHS)); Vec light(nlat); for (int j = 0; j < nlat; j++) light[j] = sun(j);
      if (days) sunward = toward_sun();
      // The columns see the air of the step before, then the flow overwrites it.
      if (work) { if (f.T[0] > 0) { tp = f.T; up = f.U; vp = f.V; } for (Vec* v : {&pu, &pv, &pt}) std::fill(v->begin(), v->end(), 0); std::fill(rows.begin(), rows.end(), Tally{}); }
      f.step([&](int j, int i, double* a, double* b, double* c) {
        const size_t o = f.at(j, i) * L; if (work) column(j, i, days ? sun_now(j, i) : light[j], &pu[o], &pv[o], &pt[o], sums[month * cells + f.at(j, i)], rows[j]);
        for (int k = 0; k < L; k++) { a[k] = pu[o + k]; b[k] = pv[o + k]; c[k] = pt[o + k]; }
      });
      if (s % EVERY == EVERY - 1) carry();
      if (s % per == per - 1) ocean(per * dt);
      if (keep && work) steps[month]++;
      for (int j = 0; j < nlat; j++) { double w = f.weight[j] / (2.0 * nlon); energy_in += rows[j].in * w; energy_out += rows[j].out * w; rained += rows[j].rain * w; rose += rows[j].rise * w; }
      time += dt;
      if (n > per && (s + 1) % std::max<int64_t>(1, n / std::max(1, int(4 * years))) == 0) {
        double warm = 0, fast = 0, frozen = 0, k = double(std::max<int64_t>(1, n / std::max(1, int(4 * years)))); for (int j = 0; j < nlat; j++) for (int i = 0; i < nlon; i++) { size_t c = f.at(j, i); double w = f.weight[j] / (2.0 * nlon); warm += ts[c] * w; frozen += (ice[c] > 0) * w; for (int l = 0; l < L; l++) fast = std::max(fast, std::fabs(f.U[c * L + l]) / std::sqrt(1 - f.mu[j] * f.mu[j])); }
        printf("  year %.2f: surface %.2f K, sun in %.1f, heat out %.1f W/m2, rain %.0f, evaporation %.0f mm/year, sea ice %.1f%%, fastest wind %.0f m/s\n", time / r.year, warm, energy_in / k, energy_out / k, rained / k * r.year, rose / k * r.year, 100 * frozen, fast); fflush(stdout);
        energy_in = energy_out = rained = rose = 0; if (!(warm > 50 && warm < 1000)) throw std::runtime_error("the air blew up");
      }
    }
    record = false;
  }

  std::vector<Vec*> state() { return {&f.now, &f.old, &f.hills, &f.U, &f.V, &f.T, &f.lnp, &q, &ts, &sea, &ice, &soil, &snow, &stress_e, &stress_n, &gyre}; }
  bool load(const std::string& path) { std::ifstream in(path, std::ios::binary); double head[3]; if (!in.read(reinterpret_cast<char*>(head), sizeof head) || head[0] != f.M || head[1] != L) return false; time = head[2]; for (Vec* v : state()) in.read(reinterpret_cast<char*>(v->data()), std::streamsize(v->size() * 8)); f.mean_lnp = std::log(r.pressure); return bool(in); }
  // Goes on from air kept on another number of waves. Ground and sea come from the nearest place of the same kind. A lake too small for the coarser grid starts as warm as the land there.
  void take(const Air& o) {
    f.take(o.f); time = o.time;
#pragma omp parallel for
    for (int j = 0; j < nlat; j++) for (int i = 0; i < nlon; i++) {
      const size_t c = f.at(j, i); const double y = (latitude(j) / M_PI + 0.5) * (o.nlat + 0.5) - 0.75, x = double(i) * o.nlon / nlon; const int y0 = std::clamp(int(std::floor(y)), 0, o.nlat - 2), x0 = int(x); const double fy = std::clamp(y - y0, 0.0, 1.0), fx = x - x0;
      const size_t at[4] = {o.f.at(y0, x0), o.f.at(y0, (x0 + 1) % o.nlon), o.f.at(y0 + 1, x0), o.f.at(y0 + 1, (x0 + 1) % o.nlon)}; const double w[4] = {(1 - fy) * (1 - fx), (1 - fy) * fx, fy * (1 - fx), fy * fx};
      auto mix = [&](const Vec& a, size_t n, size_t k) { double s = 0; for (int p = 0; p < 4; p++) s += w[p] * a[at[p] * n + k]; return s; };
      for (int k = 0; k < L; k++) { q[c * L + k] = mix(o.q, L, k); tp[c * L + k] = mix(o.f.T, L, k); up[c * L + k] = mix(o.f.U, L, k); vp[c * L + k] = mix(o.f.V, L, k); }
      f.lnp[c] = mix(o.f.lnp, 1, 0); size_t best = o.f.at(std::clamp(int(y + 0.5), 0, o.nlat - 1), int(x + 0.5) % o.nlon); double near = 1e9;
      for (int dj = -4; dj <= 4; dj++) for (int di = -4; di <= 4; di++) { const int jj = std::clamp(y0 + dj, 0, o.nlat - 1), ii = (x0 + di + o.nlon) % o.nlon; const size_t p = o.f.at(jj, ii); const double d = std::hypot(jj - y, di - fx); if ((o.land[p] > 0.5) == (land[c] > 0.5) && d < near) { near = d; best = p; } }
      ts[c] = o.ts[best] + (land[c] > 0.5 ? 0.0065 * (o.height[best] - height[c]) : 0); if (land[c] < 0.5) { double all = 0, sum = 0, thick = 0; for (int p = 0; p < 4; p++) if (o.land[at[p]] < 0.5) { all += w[p]; sum += w[p] * o.sea[at[p]]; thick += w[p] * o.ice[at[p]]; } if (all > 0.05) { sea[c] = sum / all; ice[c] = thick / all < 0.05 ? 0 : thick / all; } else if (near < 1e9) { sea[c] = o.sea[best]; ice[c] = o.ice[best]; } else { sea[c] = std::max(r.freezing, o.ts[best]); ice[c] = 0; } if (ice[c] <= 0) ts[c] = sea[c]; }
      soil[c] = o.soil[best]; snow[c] = o.snow[best]; stress_e[c] = o.stress_e[best]; stress_n[c] = o.stress_n[best]; gyre[c] = land[c] > 0.5 ? 0 : o.gyre[best];
    }
    f.T = tp; f.U = up; f.V = vp;
  }
  static int kept_waves(const std::string& path) { std::ifstream in(path, std::ios::binary); double m = 0; in.read(reinterpret_cast<char*>(&m), 8); return int(m); }
  void save(const std::string& path) { { std::ofstream out(path + ".part", std::ios::binary); double head[3] = {double(f.M), double(L), time}; out.write(reinterpret_cast<char*>(head), sizeof head); for (Vec* v : state()) out.write(reinterpret_cast<const char*>(v->data()), std::streamsize(v->size() * 8)); } std::filesystem::rename(path + ".part", path); }
};

// From the grid of the air down to the cells of the land.
struct Fine {
  const Air& a; explicit Fine(const Air& air) : a(air) {}
  struct Spot { size_t c[16]; float w[16]; };
  Spot spot(V3 d) const {  // smooth weights (cubic B-spline): no kinks at the lines of the coarse grid
    double la = std::asin(std::clamp(d.z, -1.0, 1.0)), x = std::atan2(d.y, d.x) / (2 * M_PI) * a.nlon, y = (la / M_PI + 0.5) * (a.nlat + 0.5) - 0.25 - 0.5;
    int xi = int(std::floor(x)), yi = int(std::floor(y)); double wx[4], wy[4]; auto spline = [](double t, double* w) { w[0] = (1 - t) * (1 - t) * (1 - t) / 6; w[1] = (3 * t * t * t - 6 * t * t + 4) / 6; w[2] = (-3 * t * t * t + 3 * t * t + 3 * t + 1) / 6; w[3] = t * t * t / 6; }; spline(x - xi, wx); spline(y - yi, wy);
    Spot s; for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) { int jj = yi + j - 1, ii = xi + i - 1; if (jj < 0) { jj = -1 - jj; ii += a.nlon / 2; } if (jj >= a.nlat) { jj = 2 * a.nlat - 1 - jj; ii += a.nlon / 2; } s.c[j * 4 + i] = a.f.at(jj, ((ii % a.nlon) + a.nlon) % a.nlon); s.w[j * 4 + i] = float(wx[i] * wy[j]); }
    return s;
  }
};
// The land as the air sees it.
void look(Air& air, World& world) {
  const Grid& grid = world.grid; const int64_t N = grid.cells; auto ground = world.field("ground"), water = world.field("water"), ice = world.field("ice"); const std::vector<float> felt = air_ground(world);
  Vec size(air.cells, 0), dry(air.cells, 0), top(air.cells, 0), cold(air.cells, 0);
  for (int64_t c = 0; c < N; c++) { V3 d = grid.middle(c); int j = std::clamp(int((std::asin(d.z) / M_PI + 0.5) * air.nlat), 0, air.nlat - 1), i = int(std::floor(std::atan2(d.y, d.x) / (2 * M_PI) * air.nlon + 0.5) + air.nlon) % air.nlon; size_t o = air.f.at(j, i); double w = grid.area(c);
    bool isle = !(water[c] > 1 && ground[c] < 0); size[o] += w; dry[o] += isle * w; top[o] += felt[size_t(c)] * w; cold[o] += (ice[c] > 50) * w; }
  for (size_t c = 0; c < air.cells; c++) if (size[c] > 0) { air.land[c] = dry[c] > 0.5 * size[c]; air.height[c] = top[c] / size[c]; air.glacier[c] = cold[c] > 0.5 * size[c]; }
}
// Goes on from the kept state, also from one of another number of waves. False when there is none.
bool resume(Air& air, World& world) {
  const std::string path = world.path("climate_state"); const int kept = Air::kept_waves(path);
  if (kept && kept != air.f.M) { Air coarse(air.r, world.grid.radius, kept); look(coarse, world); coarse.load(path); air.take(coarse); }
  else if (!air.load(path)) return false;
  for (size_t c = 0; c < air.cells; c++) if (air.land[c] < 0.5 && air.sea[c] < air.r.freezing - 2) air.ts[c] = air.sea[c] = std::max(air.r.freezing, air.ts[c]);  // the land may have changed since: new sea starts as warm as the land was
  air.f.ground(air.height, air.r.gravity); return true;
}
}  // namespace

std::vector<float> air_ground(World& world) {
  const Grid& grid = world.grid; const int64_t n = grid.n, N = grid.cells; auto ground = world.field("ground"), water = world.field("water"), ice = world.field("ice"); std::vector<float> o(static_cast<size_t>(N)), was(o.size());
  for (int64_t c = 0; c < N; c++) o[size_t(c)] = water[size_t(c)] > 1 && ground[size_t(c)] < 0 ? 0 : std::max(0.f, ground[size_t(c)] + ice[size_t(c)]);
  // Means of 1 2 1 each way, wide ones first: each adds half the square of its reach, in cells.
  for (double left = std::pow(75e3 / (M_PI / 2 / double(n) * grid.radius), 2); left > 0.25;) { const int64_t s = std::max<int64_t>(1, int64_t(std::sqrt(left / 2))); left -= 0.5 * double(s * s); std::swap(o, was);
#pragma omp parallel for schedule(static)
    for (int64_t c = 0; c < N; c++) { const Cell q = grid.cell(c); const bool inside = q.x >= s && q.y >= s && q.x < n - s && q.y < n - s; float sum = 0;
      for (int64_t y = -1; y <= 1; y++) for (int64_t x = -1; x <= 1; x++) sum += float((2 - std::abs(x)) * (2 - std::abs(y))) * was[size_t(inside ? c + (y * n + x) * s : grid.index(wrap(n, {q.face, q.x + x * s, q.y + y * s})))]; o[size_t(c)] = sum / 16; } }
  return o;
}

void climate(World& world, const ClimateRules& r, int waves, int years, bool months) {
  const Grid& grid = world.grid; const int64_t N = grid.cells;
  auto ground = world.field("ground"), water = world.field("water"), ice = world.field("ice");
  Air air(r, grid.radius, waves);
  look(air, world);
  const bool warm = resume(air, world); if (!warm) air.begin();
  Vec smooth = air.f.smooth_hills(r.gravity);
  printf("air: %d waves, %d x %d x %d, step %.0f s, %s\n", waves, air.nlat, air.nlon, air.L, air.dt, warm ? "from the kept state" : "from rest"); fflush(stdout);
  const int last = warm ? years : std::max(1, years / 2); if (years > last) air.run(years - last, false);
  air.run(last, true); air.save(world.path("climate_state"));

  auto out = [&](const char* n) { return world.field(n); };
  auto warmth = out("warmth"), swing = out("warmth_swing"), rain = out("rain"), runoff = out("runoff"), we = out("wind_e"), wn = out("wind_n"), turn = out("wind_turn"), light = out("sunlight"), frozen = out("frozen_days"), season = out("rain_swing"), clouds = out("cloudiness");
  std::vector<std::span<float>> by[7]; if (months) for (int m = 1; m <= MONTHS; m++) { const char* names[7] = {"warmth_", "rain_", "wind_e_", "wind_n_", "wind_square_", "air_2500_", "air_5000_"}; for (int k = 0; k < 7; k++) by[k].push_back(world.field(names[k] + std::to_string(m))); }
  std::vector<float> hottest(N, -1e9f), coldest(N, 1e9f), speed(N, 0), strong(N, 0), wet(N, 0), sweep(N), next(N), lift(N), gain(N), now(N), feed(4 * N); std::vector<V3> blow(N);
  for (auto f : {warmth, rain, runoff, we, wn, light, frozen, season, clouds}) std::fill(f.begin(), f.end(), 0);
  Fine fine(air); const double cell = M_PI / 2 / grid.n * grid.radius;
  for (int m = 0; m < MONTHS; m++) {
    const Month* s = &air.sums[size_t(m) * air.cells]; const float per = float(1 / std::max(1.0, air.steps[m]));
#pragma omp parallel for schedule(static)
    for (int64_t c = 0; c < N; c++) {
      V3 d = grid.middle(c); auto sp = fine.spot(d); const bool sea = water[c] > 1 && ground[c] < 0; const double top = std::max(0.0f, ground[c] + ice[c]);
      double sw = 0, t = 0, t2 = 0, sun = 0, la = 0, all = 0, rn = 0, e = 0, n = 0, sv = 0, s2 = 0, we_ = 0, wn_ = 0, ww = 0, ro = 0, vap = 0, hill = 0, shade = 0, mid = 0, high = 0;
      for (int k = 0; k < 16; k++) { size_t o = sp.c[k]; const Month& x = s[o]; float w = sp.w[k], same = w * ((air.land[o] > 0.5) == !sea ? 1.0f : 0.02f); double l = std::clamp(-double(x.lapse) * per, 0.003, 0.0098);
        sw += same; t += same * (x.warm * per + 0.0060 * smooth[o]); t2 += same * std::max(0.0, x.warm2 * per - std::pow(x.warm * per - 273.0, 2)); la += same * l; e += same * x.e * per; n += same * x.n * per; sv += same * x.speed * per; s2 += same * x.speed2 * per; ro += same * x.runoff; ww += same * x.wet;
        all += w; rn += w * x.rain * per; sun += w * x.sun * per; we_ += w * x.wet_e; wn_ += w * x.wet_n; vap += w * x.vapour * per; shade += w * x.cloud * per; hill += w * smooth[o]; mid += w * x.mid * per; high += w * x.high * per; }
      t = t / sw - 0.0060 * top; double sd = std::sqrt(t2 / sw + 4), x = (r.freezing - t) / sd; e /= sw; n /= sw; sv /= sw;
      warmth[c] += float(t / MONTHS); hottest[c] = std::max(hottest[c], float(t)); coldest[c] = std::min(coldest[c], float(t)); frozen[c] += float(0.5 * std::erfc(-x / std::sqrt(2.0)) * r.year / 86400 / MONTHS); light[c] += float(sun / MONTHS); clouds[c] += float(shade / MONTHS);
      we[c] += float(e * sv / MONTHS); wn[c] += float(n * sv / MONTHS); speed[c] += float(sv / MONTHS); strong[c] += float(sv * sv / MONTHS);
      double sum = std::max(1e-12, double(0)); for (int k = 0; k < 16; k++) sum += sp.w[k] * s[sp.c[k]].wet; blow[c] = Grid::east(d) * (we_ / sum) + Grid::north(d) * (wn_ / sum);
      next[c] = float(rn); wet[c] = float(sw > 0 && ww > 0 ? std::clamp(ro / ww, 0.0, 1.0) : 0); lift[c] = float(top - hill);
      if (months) { by[0][m][c] = float(t); by[2][m][c] = float(e); by[3][m][c] = float(n); by[4][m][c] = float(s2 / sw); by[5][m][c] = float(mid); by[6][m][c] = float(high); }
    }
    // Rain drifts while it forms and falls (Smith and Barstad 2004): more where the wet wind climbs, less where it comes down.
#pragma omp parallel
    {
#pragma omp for schedule(static)
      for (int64_t c = 0; c < N; c++) {  // how strongly each of the four neighbours feeds this cell, and how fast the wind climbs here
        const V3 here = grid.middle(c); double up = 0;
        for (int k = 0; k < 4; k++) { const int64_t o = grid.neighbour(c, 2 * k); const V3 way = (grid.middle(o) - here) * grid.radius; const double along = dot(blow[c], way) / dot(way, way); up += 0.5 * along * (lift[o] - lift[c]); feed[4 * c + k] = float(std::max(0.0, -1000 * along)); }
        gain[c] = now[c] = float(std::clamp(up / 0.35, -1.0, 4.0));
      }
      const int turns = std::max(8, int(4 * 1000 * 12 / cell));
      for (int stage = 0; stage < 2; stage++) {
        for (int it = 0; it < turns; it++) {
#pragma omp for schedule(static)
          for (int64_t c = 0; c < N; c++) { float num = gain[c], den = 1; const float* in = &feed[4 * c]; for (int k = 0; k < 4; k++) if (in[k] > 0) { num += in[k] * now[grid.neighbour(c, 2 * k)]; den += in[k]; } sweep[c] = num / den; }
#pragma omp single
          std::swap(sweep, now);
        }
#pragma omp for schedule(static)
        for (int64_t c = 0; c < N; c++) gain[c] = now[c];
      }
#pragma omp for schedule(static)
      for (int64_t c = 0; c < N; c++) { double x = next[c] * r.year * std::max(0.15, 1 + double(now[c])); rain[c] += float(x / MONTHS); runoff[c] += float(x * wet[c] / MONTHS / 1000); season[c] -= float(x * 2 / MONTHS * std::cos(2 * M_PI * (m - 0.7) / 12)); if (months) by[1][m][c] = float(x); }  // the coldest time in the north is three weeks after the shortest day
    }
  }
  double sums[4] = {0, 0, 0, 0};
  for (int64_t c = 0; c < N; c++) {
    swing[c] = (hottest[c] - coldest[c]) / 2; season[c] = rain[c] > 0 ? std::clamp((grid.middle(c).z > 0 ? 1 : -1) * season[c] / rain[c], -1.f, 1.f) : 0; double e = we[c], n = wn[c], mean = std::hypot(e, n), usual = std::max(1e-6, double(strong[c]));
    turn[c] = float(1 - std::min(1.0, mean / usual)); double fast = 1.5 * speed[c]; we[c] = float(mean > 0 ? e / mean * fast : 0); wn[c] = float(mean > 0 ? n / mean * fast : 0);
    double w = grid.area(c); bool sea = water[c] > 1 && ground[c] < 0; sums[0] += w; sums[1] += w * warmth[c]; if (!sea) { sums[2] += w; sums[3] += w * rain[c]; } if (sea) runoff[c] = 0;
  }
  printf("fine: warmth %.1f K everywhere, rain on land %.0f mm/year\n", sums[1] / sums[0], sums[3] / std::max(1.0, sums[2]));
}
double kept_second(World& world) { std::ifstream in(world.path("climate_state"), std::ios::binary); double head[3]; return in.read(reinterpret_cast<char*>(head), sizeof head) ? head[2] : -1; }
double weather_second(const World& world, int number) { std::ifstream in(weather_path(world, number), std::ios::binary); WeatherHead h; return in.read(reinterpret_cast<char*>(&h), sizeof h) ? h.time : -1; }
void days_on(World& world, const ClimateRules& r, int waves, double days, double until) {
  Air air(r, world.grid.radius, waves); look(air, world);
  if (!resume(air, world)) throw std::runtime_error("no kept state: run climate first");
  if (until > 0) air.time = until - days * 86400;
  air.days = true; air.run(days * 86400 / r.year, false); if (until > 0) air.time = until;
  air.save(world.path("climate_state"));
  printf("air: %d waves, %d x %d x %d, step %.0f s, now day %.1f of the year\n", waves, air.nlat, air.nlon, air.L, air.dt, std::fmod(air.time, r.year) / 86400); fflush(stdout);
}
void weather(World& world, const ClimateRules& r, int waves, int count) {
  Air air(r, world.grid.radius, waves); look(air, world);
  if (!resume(air, world)) throw std::runtime_error("no kept state: run climate first");
  air.days = true; const int64_t per = EVERY * std::max<int64_t>(1, std::lround(3600 / air.dt / EVERY));
  for (int h = std::fabs(weather_second(world, 0) - air.time) < 1 ? 1 : 0; h <= count; h++) {
    const double before = air.time; std::fill(air.fallen.begin(), air.fallen.end(), 0); if (h) air.run((double(per) + 0.5) * air.dt / r.year, false); if (h) for (double& x : air.fallen) x *= 3600 / (air.time - before);
    std::ofstream out(weather_path(world, h), std::ios::binary); WeatherHead head; head.nlat = air.nlat; head.nlon = air.nlon; head.layers = air.L; head.time = air.time; out.write(reinterpret_cast<const char*>(&head), sizeof head);
    auto put = [&](const Vec& v) { std::vector<float> f(v.begin(), v.end()); out.write(reinterpret_cast<const char*>(f.data()), std::streamsize(f.size() * 4)); };
    Vec e = air.f.U, n = air.f.V; for (size_t c = 0; c < e.size(); c++) { double cl = std::sqrt(1 - std::pow(air.f.mu[c / air.L / air.nlon], 2)); e[c] /= cl; n[c] /= cl; }
    put(air.f.mu); put(air.f.mid); put(air.f.half); put(air.f.smooth_hills(r.gravity)); put(air.f.lnp); put(air.ts); put(e); put(n); put(air.f.rise); put(air.f.T); put(air.q); put(air.fallen);
  }
  air.save(world.path("climate_state"));
}

}  // namespace cw

#ifdef CLIMATE_MAIN
int main(int argc, char** argv) {
  if (argc < 4) return fprintf(stderr, "climate <data> <planet> <level> [waves] [years]\n"), 2;
  int planet = 0; while (planet < cw::PLANETS && strcmp(argv[2], cw::NAME[planet])) planet++;
  if (planet == cw::PLANETS || !cw::facts(cw::Planet(planet)).blows()) return fprintf(stderr, "%s has no air\n", argv[2]), 2;
  cw::World world(argv[1], cw::Planet(planet), atoi(argv[3])); const cw::ClimateRules rules = cw::climate_rules(cw::facts(cw::Planet(planet)));
  if (argc > 5 && !strcmp(argv[4], "weather")) { cw::weather(world, rules, argc > 6 ? atoi(argv[6]) : 21, atoi(argv[5])); return 0; }
  cw::climate(world, rules, argc > 4 ? atoi(argv[4]) : 21, argc > 5 ? atoi(argv[5]) : 6, true);
}
#endif
