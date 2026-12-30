// Bare rock, soil, stones and dust by the rules of materials/material.hpp, for 16 rays at once. Included by terrain.hpp inside peri::geo.
// Here is only the bridge: what the game knows of a spot -> the state that the rules ask for. The rules themselves are in materials/material.hpp.
#pragma once
namespace madeof {
namespace rules = cw::material;
struct Bare { V colour, tilt; F sunlit, open, rough; };  // light sent back, linear; how far the small shapes lean the normal; share of sun and sky that gets past them; mean squared slope of shapes too small to see

inline rules::F lanes(float v) { return rules::F{} + v; }
// Colour under the light and small shapes. origin: the double precision place that `at` (metres) is counted from. up, face: of length 1.
inline Bare ask(rules::Spot& s, const double (&origin)[3], V at, V up, V face, F width, V sun) {
  auto axis = [](double from, F d, rules::I& cell, rules::F& rest) {
    const double fine = from * 64, base = std::floor(fine); const rules::F q = rules::F(d.v) * 64 + float(fine - base), w = rules::detail::whole(q);
    cell = int(base) + __builtin_convertvector(w, rules::I); rest = q - w;
  };
  axis(origin[0], at.x, s.x, s.fx); axis(origin[1], at.y, s.y, s.fy); axis(origin[2], at.z, s.z, s.fz);
  s.pixel = width.v; s.nx = face.x.v; s.ny = face.y.v; s.nz = face.z.v; s.ux = up.x.v; s.uy = up.y.v; s.uz = up.z.v; s.sx = sun.x.v; s.sy = sun.y.v; s.sz = sun.z.v;
  rules::Look l; rules::look(s, l);
  const V n{F(l.nx), F(l.ny), F(l.nz)};
  return {V(F(l.red), F(l.green), F(l.blue)), n * (1.f / hi(.2f, dot(n, face))) - face, F(l.sunlit), F(l.open), F(l.slope_variance)};
}
}  // namespace madeof
