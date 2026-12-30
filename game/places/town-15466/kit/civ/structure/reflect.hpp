#pragma once
// THE ONE PLACE for how much light everything built gives back: linear reflectance, red green blue. Y = .2126 r + .7152 g + .0722 b.
// wall.hpp, way.hpp, wood.hpp, civ/structure/skin.hpp and the local rock in civ-city.cpp read it. No includes, so every file can. A value here is the clean, dry material;
// joints, soot, moss, wear and rain are taken off by the files that draw it. "drawn": mean over a whole front with all of that, measured by reflect-check.cpp.
//
// Published values. Y from L* of a spectrophotometer: ((L+16)/116)^3. "solar" is the whole sun spectrum: about the same as visible for grey things, clearly higher for red and brown ones.
// limestone            L* 64-72 = .33-.44 cleaned, about 81 = .58 washed by rain        Fort et al. 2000, Color Res. Appl.
// granite              light reflectance .20-.25                                        Engineering Toolbox (read only as a search extract)
// basalt               aggregate .17-.19 solar. Visible value NOT found, .13 is assumed   Levinson & Akbari, LBNL
// sandstone            NOT found as a number; the rock of the place is used instead
// brick                walls with grey joints .28-.38, buff .51, all solar. Visible is lower, how much is assumed   Reagan & Acklam 1979 in LBL-31721
// lime plaster         whitewash .50-.90, painted stucco .65, white coats weathered .60-.70, solar   LBL-32467, LBL-31721
// coloured plaster     coral .34, desert sand .42, palo verde .33, adobe red .21-.32, solar   LBL-31721 table 9
// concrete             new .33-.40, old .22-.30; soot -.05, weather -.06, abrasion -.19   LBL-31721, Levinson & Akbari
// rammed earth         L* 50 = .19 (Fujian); burnt adobe .34-.36, desert soil .29 solar    J. Asian Archit. Build. Eng. 2024, LBL-31721
// wood                 new pine .56 beech .36 oak .31 iroko .19; after 9 months .30 .28 .23 .30   Ulay 2023, BioResources 18(3)
// bronze outdoors      L* 12-17 = .015-.024                                             preprint, Research Square rs-4104136: metal.hpp
// steel                galvanised .35, corrugated and rusty .10-.16, solar               LBL-32467
// paving               grey concrete slab .36 solar; wet concrete about half of dry       LBL-31721, Levinson & Akbari
// The engine's own land around the city, read out of the renderer on 22 Dec 2026: rock .216 .154 .101 (Y .164), soil .179 .106 .045 (Y .117).
namespace civ::reflect {
struct C {double x,y,z;template<class V> operator V()const{return V{x,y,z};}constexpr double lum()const{return .2126*x+.7152*y+.0722*z;}};
// ---- rock of the place
inline constexpr C cliff{.216,.154,.101};                         // the engine's weathered rock around the city
inline constexpr C stone{.430,.335,.235};                         // the same rock cut and dressed: same hue, about twice as light without its dark skin. Weather::stone everywhere
inline constexpr C granite{.245,.243,.232};
inline constexpr C basalt{.135,.132,.130};
// ---- mortar, brick
inline constexpr C mortar{.345,.322,.280},mortarNew{.44,.42,.375};
inline constexpr C brickA{.345,.145,.085},brickB{.275,.115,.076},brickBurnt{.115,.062,.055},brickPale{.43,.24,.145};      // drawn .185
// ---- plaster and wash
inline constexpr C white{.78,.755,.69},pale{.70,.66,.56},ochre{.57,.40,.195},rose{.51,.29,.21},sage{.37,.41,.31},blueLime{.36,.46,.56};            // drawn .65 .58 .39 .32 .37
inline constexpr C wash{.70,.665,.585};                           // limewash on cut stone
// ---- concrete, earth
inline constexpr C concrete{.385,.38,.36},limeCast{.64,.61,.54},giant{.375,.347,.300},sinter{.31,.205,.14};                 // new; age takes up to a quarter. drawn .32 .45 .29 .21
inline constexpr C earth{.445,.300,.170},clay{.40,.215,.130},bone{.575,.50,.385},tuff{.375,.335,.27};
// ---- wood: new, and what sun and rain turn every kind into
inline constexpr C timber{.43,.28,.155},bark{.235,.14,.082},beamPale{.50,.345,.195},beam{.375,.235,.125},beamDark{.245,.135,.072},beamBark{.185,.12,.072},woodGrey{.295,.28,.255};
// ---- paving
inline constexpr C paving{.375,.365,.340},pavingNew{.50,.485,.44};       // mixed into the local stone. drawn: path .35, side .27, wet .16
// ---- dirt
inline constexpr C soot{.115,.108,.095};
}
