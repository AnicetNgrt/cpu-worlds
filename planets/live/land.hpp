// The big shapes of the live Pelagos: its ground as the game's layers and its crust map (PERI_CRUST) make it.
// Include after core.h and terrain.hpp of the game. Points are unit vectors in the game's axes, heights are metres over the sea.
#pragma once
namespace peri::geo {
struct Ground { double whole, ridge; };  // the game builds: whole + h + (r - 1) * ridge, with h and r from the crust map
inline double band_mean(int k) { return k >= 2 && k <= 8 ? continentalMean[k - 2] : spectra[0][k].mean; }
// The layers at a point. Layers finer than `last` stand at their mean.
inline Ground layers_at(double x, double y, double z, int last) {
    constexpr double r = planets[0][0] * 1.e6;
    lithosphere::Location crust; if (last >= 2) crust.init(r * x, r * y, r * z, 0.);
    double h = planets[0][1] - planets[0][2], plate = 0, previous = 0, ridge = 0; Vec lean{};  // a layer lies on the slopes of the one before
    for (int k = 0; k < octaves; k++) {
        double value = band_mean(k);
        if (k <= last) { Stratum field; value = previous = field.setup<true>(0, k, r * x, r * y, r * z, previous, lean, last >= 2 ? &crust : nullptr); lean = {field.gradient.x / field.amp, field.gradient.y / field.amp, field.gradient.z / field.amp}; }
        h += amplitude(0, k) * value;
        if (k < 4) plate += value * basinWeight[k];
        if (k >= 3 && k <= 8) ridge += amplitude(0, k) * value;
    }
    double b = std::clamp((plate - basinEdge) / basinRange, 0., 1.);
    return {h + basinDepth * (b * b * (3. - 2. * b) - 1.) + terrane::height(r * x, r * y, r * z, plate), ridge};
}
// Shapes over some 100 km only: the average height of the land around a point.
inline double elevation(double x, double y, double z) {
    constexpr double r = planets[0][0] * 1.e6; const Ground g = layers_at(x, y, z, 1);
    return g.whole + lithosphere::adjust(r * x, r * y, r * z, g.ridge);
}
}
