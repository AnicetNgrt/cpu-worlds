// Made by make_table.py from USGS Spectral Library 7. Reflectance, linear Rec.709 under daylight, dry.
#pragma once
namespace cw::material::detail {
// fresh r, g, b, weathered r, g, b, its sand of 0.25 mm r, g, b. In the order of rocks.def. Ice has its own rule: see material.hpp.
inline constexpr float ROCK_COLOUR[][9] = {
  {0.320f, 0.300f, 0.263f, 0.201f, 0.165f, 0.117f, 0.313f, 0.279f, 0.241f},  // unknown
  {0.366f, 0.332f, 0.284f, 0.289f, 0.243f, 0.192f, 0.280f, 0.255f, 0.217f},  // granite
  {0.071f, 0.065f, 0.060f, 0.089f, 0.079f, 0.068f, 0.112f, 0.097f, 0.083f},  // basalt
  {0.326f, 0.305f, 0.265f, 0.256f, 0.229f, 0.186f, 0.229f, 0.212f, 0.181f},  // gneiss
  {0.219f, 0.206f, 0.166f, 0.184f, 0.158f, 0.113f, 0.285f, 0.261f, 0.214f},  // schist
  {0.110f, 0.105f, 0.094f, 0.103f, 0.097f, 0.086f, 0.275f, 0.249f, 0.197f},  // slate
  {0.423f, 0.376f, 0.319f, 0.365f, 0.325f, 0.278f, 0.313f, 0.279f, 0.241f},  // sandstone
  {0.171f, 0.166f, 0.144f, 0.267f, 0.235f, 0.186f, 0.330f, 0.286f, 0.219f},  // shale
  {0.378f, 0.356f, 0.321f, 0.377f, 0.338f, 0.287f, 0.501f, 0.432f, 0.347f},  // limestone
  {0.348f, 0.318f, 0.270f, 0.304f, 0.267f, 0.224f, 0.288f, 0.255f, 0.220f},  // conglomerate
  {0.465f, 0.420f, 0.362f, 0.384f, 0.283f, 0.202f, 0.376f, 0.327f, 0.259f},  // quartzite
  {0.135f, 0.128f, 0.117f, 0.128f, 0.114f, 0.095f, 0.139f, 0.131f, 0.121f},  // andesite
  {0.206f, 0.197f, 0.165f, 0.193f, 0.173f, 0.136f, 0.191f, 0.182f, 0.160f},  // gabbro
  {0.308f, 0.294f, 0.194f, 0.230f, 0.140f, 0.071f, 0.348f, 0.324f, 0.205f},  // peridotite
  {0.431f, 0.377f, 0.290f, 0.347f, 0.274f, 0.186f, 0.338f, 0.293f, 0.231f},  // tuff
  {0.045f, 0.045f, 0.045f, 0.114f, 0.098f, 0.084f, 0.123f, 0.106f, 0.091f},  // obsidian
  {0.510f, 0.505f, 0.443f, 0.432f, 0.427f, 0.378f, 0.466f, 0.461f, 0.400f},  // anorthosite
  {0.315f, 0.308f, 0.273f, 0.194f, 0.189f, 0.173f, 0.202f, 0.197f, 0.179f},  // impact_breccia
  {0.750f, 0.750f, 0.750f, 0.750f, 0.750f, 0.750f, 0.750f, 0.750f, 0.750f},  // water_ice
  {0.750f, 0.750f, 0.750f, 0.750f, 0.750f, 0.750f, 0.750f, 0.750f, 0.750f},  // salty_ice
  {0.638f, 0.636f, 0.280f, 0.407f, 0.350f, 0.180f, 0.522f, 0.512f, 0.252f},  // sulphur
  {0.727f, 0.694f, 0.646f, 0.440f, 0.387f, 0.319f, 0.651f, 0.616f, 0.566f},  // marble
  {0.806f, 0.789f, 0.732f, 0.655f, 0.594f, 0.507f, 0.802f, 0.755f, 0.678f},  // chalk
  {0.588f, 0.568f, 0.534f, 0.561f, 0.527f, 0.464f, 0.596f, 0.577f, 0.542f},  // salt
};
enum Stuff { humus, dust, ash, moon_dust, sulphur_crust, salt_crust, varnish, lava_glass, lichen_grey, lichen_dark, lichen_yellow, lichen_orange, leaf, needle, grass, dry_grass, litter, forest, moss };
inline constexpr float STUFF_COLOUR[][3] = {
  {0.072f, 0.057f, 0.042f},  // humus
  {0.514f, 0.379f, 0.254f},  // dust
  {0.144f, 0.121f, 0.100f},  // ash
  {0.135f, 0.132f, 0.124f},  // moon_dust
  {0.813f, 0.807f, 0.306f},  // sulphur_crust
  {0.623f, 0.609f, 0.571f},  // salt_crust
  {0.074f, 0.058f, 0.049f},  // varnish
  {0.045f, 0.045f, 0.045f},  // lava_glass
  {0.228f, 0.220f, 0.120f},  // lichen_grey
  {0.128f, 0.107f, 0.071f},  // lichen_dark
  {0.346f, 0.339f, 0.083f},  // lichen_yellow
  {0.270f, 0.076f, 0.001f},  // lichen_orange
  {0.068f, 0.090f, 0.047f},  // leaf
  {0.086f, 0.110f, 0.058f},  // needle
  {0.061f, 0.081f, 0.029f},  // grass
  {0.222f, 0.159f, 0.082f},  // dry_grass
  {0.175f, 0.106f, 0.055f},  // litter
  {0.032f, 0.029f, 0.017f},  // forest
  {0.073f, 0.085f, 0.033f},  // moss
};
// What 1% of fine iron oxide adds to k of a light powder, from 2% mixed into quartz.
inline constexpr float GOETHITE[3] = {0.0195f, 0.1166f, 0.3829f};
inline constexpr float HEMATITE[3] = {0.0526f, 0.4770f, 0.6193f};
// red = exp(a + b / T + c * T) cd/m2, green = red * (d + e * T / 1000 + f * (T / 1000)^2)
inline constexpr float HOT[6] = {24.92478214f, -22644.83247895f, 0.00018561f, -0.14642721f, 0.14560125f, 0.03207735f};
}  // namespace cw::material::detail
