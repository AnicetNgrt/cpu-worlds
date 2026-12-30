// Windows one can look through, and the rooms behind them. Proposed by platform, owned by engine. See "Windows" in scene.md.
//
// A room is a shape of its own, kept once and shown behind many windows. The house stays closed: a ray that goes through the glass
// goes on in the room's own axes. So rooms never collide with walls or with each other, and far away nobody needs them:
// there the window's own material already has the mean colour and light of what is behind the glass.
//
//   Behind b = look_in(window, p, d, hour);              // hour: local time, 0 to 24. p: where the ray d meets the glass, both in the object's axes
//   if (b.cloth) ... the curtain: b.colour, b.fold, window.through
//   else trace room window.room with b.from + b.way * t  // t in metres of the town: b.way is not of length 1
//   lamps(window, hour, share);                          // how much of each group of the room's lamps burns
//   mirror(cosine)                                       // share that the two faces of the glass reflect
#pragma once
#include <cmath>
#include <cstdint>
namespace cw::room {
// 108 bytes, little endian, as it lies in the file.
struct Window {
  float mid[3], right[3], up[3], out[3];   // in the object's axes, metres; the last three have length 1
  float half[2];                           // half width and half height of the glass
  float at[2], scale[2];                   // the middle of the glass in the room, and room metres for one metre of glass. scale[0] < 0: the room is mirrored
  uint16_t room;
  uint8_t curtain[2];                      // covered by cloth from the left and from the right: 255 is all
  uint8_t through;                         // share of light the cloth lets through, 255 is all
  uint8_t cloth[3];                        // colour, square root of the linear value times 255
  uint8_t changes;                         // how many of the following count
  uint8_t change[6][4];                    // from this time on (in 10 minutes of the local day): hundredths of the main lamps that burn, of the small ones, and how far the blind is down
  uint8_t spare[3];
};
static_assert(sizeof(Window) == 108);
struct Behind { bool cloth; float colour[3], fold; float from[3], way[3]; };   // fold: brightness of the cloth here, 1 on average

inline const uint8_t* now(const Window& w, float hour) { int k = w.changes ? w.changes - 1 : 0; for (int i = 0; i < w.changes; i++) if (hour * 6 >= w.change[i][0]) k = i; return w.change[k]; }
inline Behind look_in(const Window& w, const float p[3], const float d[3], float hour) {
  auto dot = [](const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }; const float q[3] = {p[0] - w.mid[0], p[1] - w.mid[1], p[2] - w.mid[2]}; float in = -dot(d, w.out); if (in < .03f) in = .03f;
  const float u = dot(q, w.right), v = dot(q, w.up), du = dot(d, w.right), dv = dot(d, w.up); Behind b{false, {0, 0, 0}, 1, {w.at[0] + u * w.scale[0], w.at[1] + v * w.scale[1], 0}, {du * w.scale[0], dv * w.scale[1], in}};
  // Cloth hangs 9 to 13 cm behind the glass, in folds.
  float t = .11f / in; for (int i = 0; i < 2; i++) t = (.11f + .02f * std::sin((u + du * t) * 42)) / in; const float U = u + du * t, V = v + dv * t, s = (U + w.half[0]) / (2 * w.half[0]) * 255, z = (w.half[1] - V) / (2 * w.half[1]) * 255;
  const bool side = (w.curtain[0] && s < w.curtain[0]) || (w.curtain[1] && 255 - s < w.curtain[1]), top = z < float(now(w, hour)[3]); if (!side && !top) return b;
  b.cloth = true; for (int c = 0; c < 3; c++) b.colour[c] = float(w.cloth[c]) * float(w.cloth[c]) / 65025; const float r = std::fabs(V) * 20; b.fold = side ? 1 + .38f * std::cos(U * 42) : r - std::floor(r) < .12f ? .75f : 1.03f; return b;
}
inline void lamps(const Window& w, float hour, float share[2]) {
  const uint8_t* k = now(w, hour); share[0] = k[1] * .01f; share[1] = k[2] * .01f;
}
inline float mirror(float cosine) {   // both faces of a clear pane, index 1.5
  const float c = cosine < 0 ? 0 : cosine > 1 ? 1 : cosine, t = std::sqrt(1 - (1 - c * c) / 2.25f), a = (c - 1.5f * t) / (c + 1.5f * t), b = (t - 1.5f * c) / (t + 1.5f * c), r = (a * a + b * b) / 2; return 2 * r / (1 + r);
}
}  // namespace cw::room
