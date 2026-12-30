// Exposure that adapts like an eye. finish() measures the light of every tile. The one place that sends out cameras (the joining VM, or the bench)
// owns an Iris and puts its answer into the next View, so exposure is an input like the camera and every VM draws the same picture.
#pragma once
#include <algorithm>
#include "picture.hpp"
namespace cw {
class Iris {
 public:
  // seconds: game time since the last call; negative to adapt at once (first picture, or after a jump). Returns the exposure of the next picture.
  float look(const float* meter, double seconds) {
    std::vector<float> v; for (int i = 0; i < METERS; i++) if (meter[i] > -1e9f) v.push_back(meter[i]);
    if (v.empty()) return value(at);
    std::sort(v.begin(), v.end());  // the middle of the picture's light: a few lamps, or a black sky, do not decide
    size_t a = v.size() * 3 / 10, b = std::max(a + 1, v.size() * 19 / 20); double sum = 0; for (size_t i = a; i < b; i++) sum += v[i];
    double bright = v[v.size() * 97 / 100];  // but a planet before black space must not burn out
    double want = std::clamp(std::max(sum / double(b - a), bright - 2.2), -5.0, 17.0), gap = want - at;
    if (seconds < 0) at = want;
    else { double still = 0.25, move = gap > still ? gap - still : gap < -still ? gap + still : 0; at += move * (1 - std::exp(-seconds / (move > 0 ? 0.6 : 1.8))); }  // small changes are left alone; bright is faster than dark
    return value(at);
  }
 private:
  double at = 12;  // log2 of the light the eye is used to, cd/m2
  static float value(double l) {  // a dark place should look dark: by day the middle becomes a middle grey, at night a sixth of that
    double light = std::exp2(l), key = 0.38 * (1.03 - 2 / (2 + std::log10(light + 1))); return float(key / light);
  }
};
}  // namespace cw
