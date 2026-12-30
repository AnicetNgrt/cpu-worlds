// Made by make_table.py from USGS Spectral Library 7. Reflectance, linear Rec.709 under daylight, dry.
#pragma once
namespace cw::material::detail {
// fresh r, g, b, weathered r, g, b, its sand of 0.25 mm r, g, b. In the order of rocks.def. Ice has its own rule: see material.hpp.
inline constexpr float ROCK_COLOUR[][9] = {
  {0.347f, 0.326f, 0.287f, 0.258f, 0.216f, 0.158f, 0.446f, 0.377f, 0.284f},  // unknown
  {0.424f, 0.384f, 0.329f, 0.379f, 0.327f, 0.261f, 0.466f, 0.393f, 0.308f},  // granite
  {0.108f, 0.091f, 0.076f, 0.147f, 0.127f, 0.102f, 0.133f, 0.114f, 0.092f},  // basalt
  {0.342f, 0.320f, 0.279f, 0.296f, 0.267f, 0.221f, 0.335f, 0.298f, 0.238f},  // gneiss
  {0.322f, 0.304f, 0.251f, 0.305f, 0.264f, 0.195f, 0.392f, 0.335f, 0.253f},  // schist
  {0.233f, 0.236f, 0.198f, 0.332f, 0.269f, 0.177f, 0.384f, 0.317f, 0.211f},  // slate
  {0.467f, 0.383f, 0.291f, 0.398f, 0.303f, 0.212f, 0.468f, 0.396f, 0.313f},  // sandstone
  {0.233f, 0.230f, 0.194f, 0.424f, 0.313f, 0.189f, 0.435f, 0.338f, 0.219f},  // shale
  {0.391f, 0.361f, 0.312f, 0.430f, 0.387f, 0.329f, 0.756f, 0.643f, 0.502f},  // limestone
  {0.381f, 0.337f, 0.272f, 0.344f, 0.267f, 0.185f, 0.370f, 0.309f, 0.239f},  // conglomerate
  {0.487f, 0.428f, 0.354f, 0.464f, 0.375f, 0.279f, 0.486f, 0.425f, 0.349f},  // quartzite
  {0.144f, 0.135f, 0.125f, 0.140f, 0.124f, 0.104f, 0.163f, 0.148f, 0.130f},  // andesite
  {0.211f, 0.201f, 0.171f, 0.209f, 0.184f, 0.143f, 0.206f, 0.196f, 0.171f},  // gabbro
  {0.308f, 0.294f, 0.194f, 0.266f, 0.192f, 0.099f, 0.348f, 0.324f, 0.205f},  // peridotite
  {0.454f, 0.398f, 0.308f, 0.361f, 0.284f, 0.190f, 0.454f, 0.398f, 0.308f},  // tuff
  {0.045f, 0.045f, 0.045f, 0.137f, 0.116f, 0.096f, 0.151f, 0.127f, 0.105f},  // obsidian
  {0.519f, 0.514f, 0.454f, 0.439f, 0.434f, 0.387f, 0.477f, 0.473f, 0.414f},  // anorthosite
  {0.315f, 0.308f, 0.273f, 0.194f, 0.189f, 0.173f, 0.202f, 0.197f, 0.179f},  // impact_breccia
  {0.750f, 0.750f, 0.750f, 0.750f, 0.750f, 0.750f, 0.750f, 0.750f, 0.750f},  // water_ice
  {0.750f, 0.750f, 0.750f, 0.750f, 0.750f, 0.750f, 0.750f, 0.750f, 0.750f},  // salty_ice
  {0.638f, 0.636f, 0.280f, 0.410f, 0.360f, 0.188f, 0.522f, 0.512f, 0.252f},  // sulphur
  {0.727f, 0.694f, 0.646f, 0.588f, 0.541f, 0.476f, 0.698f, 0.664f, 0.615f},  // marble
  {0.806f, 0.789f, 0.732f, 0.655f, 0.596f, 0.510f, 0.802f, 0.755f, 0.678f},  // chalk
  {0.588f, 0.568f, 0.534f, 0.559f, 0.496f, 0.401f, 0.596f, 0.577f, 0.542f},  // salt
};
enum Stuff { humus, dust, ash, moon_dust, sulphur_crust, salt_crust, varnish, lava_glass, lichen_grey, lichen_dark, lichen_orange, leaf, needle, grass, dry_grass, litter, forest, moss };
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
  {0.270f, 0.076f, 0.001f},  // lichen_orange
  {0.068f, 0.090f, 0.047f},  // leaf
  {0.086f, 0.110f, 0.058f},  // needle
  {0.061f, 0.081f, 0.029f},  // grass
  {0.172f, 0.122f, 0.067f},  // dry_grass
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
