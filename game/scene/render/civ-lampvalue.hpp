#pragma once
// Light agent a70b2d80e634ea75e: real light of man-made sources -> linear picture value (before the film; `color` in the renderer holds its square root).
// ONE factor for everything people light: lamps, lit rooms, signs, holograms. Never for sunlight (mirrored neither), sky, planets, lava.
// The factor is PROVISIONAL (Codex decides). PERI_CIV_LAMPGAIN unset = today's 426, that is 250 lux on white = 1. Nobody else writes 250, 426 or a factor of his own.
// It depends on neither hour nor place: the exposure (Codex's iris) does the adapting.
#include <cstdlib>
namespace peri::civ::lampvalue {
inline float gain(){static const float g=[]{const char* q=std::getenv("PERI_CIV_LAMPGAIN");const double v=q?std::atof(q):0;return v>0?float(v/426.):1.f;}();return g;}
constexpr float pi_=3.14159265f;
// Values for the city's own lists (LampSpot::power, Hits::glow, Spot::power): WITHOUT the factor, civ-city-draw.hpp puts it on once for all of them.
constexpr float listCandela(float cd){return cd/250;}                       // LampSpot::power
constexpr float listGlow(float cdPerM2){return cdPerM2*pi_/250;}            // Hits::glow
// Values for whoever draws by himself: WITH the factor.
inline float lit(float lux){return lux/250*gain();}                         // times the surface's reflectance = what it shows
inline float glow(float cdPerM2){return cdPerM2*pi_/250*gain();}            // a surface that shines by itself
inline float power(float cd){return cd/250*gain();}                         // over distance^2 in m, times the cosine = lit()
// From lumens to candela and to the brightness of the lamp's body.
constexpr float roundCandela(float lumen){return lumen/(4*pi_);}            // shines alike all round
constexpr float flatCandela(float lumen){return lumen/pi_;}                 // flat matt face, straight ahead; times the cosine to the side
constexpr float ballBrightness(float lumen,float radius){return lumen/(4*pi_*pi_*radius*radius);}      // cd/m2 of a ball
constexpr float tubeCandela(float lumen){return lumen/(pi_*pi_);}           // bare tube, straight across; times the cosine towards its ends
constexpr float tubeBrightness(float lumen,float radius,float length){return lumen/(2*pi_*pi_*radius*length);}      // cd/m2 of a bare tube
constexpr float workTube=2500;                                              // lumens of a bare work lamp tube 1.2 m long; other lengths in proportion
constexpr float faceBrightness(float lumen,float area){return lumen/(pi_*area);}                       // cd/m2 of a flat face
}
