# Aurelia

A small gas planet with rings: a mini-Neptune in size, a Jupiter in weather. Numbers marked "chosen" are ours. Everything else follows from them.

## The planet

| | Value | Why |
| --- | --- | --- |
| Radius | 16,000 km at 1 bar, 2.51 Earths | the live game |
| Mass | 1.72 × 10²⁵ kg, 2.9 Earths | the live game |
| Mean density | 1,000 kg/m³ | a core of rock and iron under several per cent of hydrogen and helium [1] |
| Gravity | 4.47 m/s² | G · mass / radius² |
| Escape speed | 12.0 km/s | it keeps its hydrogen, far from the sun |
| Day | 10.97 hours, spin Ω = 1.59 × 10⁻⁴ /s | the live game. It would fly apart at 3.3 hours |
| Flattening | about 6%, not drawn yet | Ω² R³ / GM = 0.091. Jupiter has 0.089 and is 6.5% flat |
| Tilt | 42°, turning backwards | the live game: seasons, and ring shadows that move over the winter side |
| Sunlight | 50 W/m² | chosen, as far out as Jupiter |
| Inner heat | 5.5 W/m² | chosen, as Jupiter. With 34% of the light sent back, the planet glows at 125 K |
| Air | 86% hydrogen, 13.6% helium, 0.50% water, 0.28% methane, 0.07% ammonia, 0.014% hydrogen sulphide, by number | the sun's mix with 6 times the heavy elements |
| Mean weight | 2.42 g/mol, gas constant 3,440 J/kg/K, heat capacity 11,450 J/kg/K | from the mix |

## Up and down

T = 165 K · p^0.30 below 0.5 bar, and nearly 105 K above. Height from dz = −(gas constant · T / gravity) · dln p. Zero is at 1 bar. Warm air cools by 0.39 K per km as it rises. Pressure falls by e every 127 km at 1 bar: clouds stand nine to fifteen times taller than on Earth, on a planet only 2.5 times larger. A storm tower is 2.6% of the radius high and can be seen on the edge of the globe.

| Height | Pressure | Temperature | What is there |
| --- | --- | --- | --- |
| +285 km | 0.05 bar | 105 K | thin haze made by sunlight; tops of the greatest storms |
| +169 km | 0.2 bar | 116 K | brown haze: ammonia and acetylene broken by sunlight [2, 3]. Usual anvil height |
| +132 to +50 km | 0.3 to 0.66 bar | 124 to 149 K | **white deck**, ammonia ice, base at 0.66 bar |
| 0 | 1 bar | 167 K | clear air, blue in thick layers |
| −87 to −151 km | 1.9 to 2.8 bar | 202 to 225 K | **brown deck**, ammonium hydrosulphide, base at 2.8 bar |
| −226 to −348 km | 4.1 to 7.4 bar | 252 to 301 K | **water deck**: snow, rain and lightning, base at 7.4 bar. At 5.4 bar it is 0 °C |
| −421 km | 10 bar | 329 K | hot, dark, clear. The deep air starts |

A cloud starts where the share of a gas times the pressure reaches its limit: ammonia ln p = 10.53 − 2161/T − 86596/T² [4], hydrosulphide log₁₀(p · p) = 14.82 − 4705/T [5], water after Buck.

**Colour.** Fresh ammonia ice is white. Sunlight slowly makes a brown film that swallows blue light [2, 3]. Where air sinks, the ice is gone and the brown deck shows. Holes through both decks look blue-grey. So colour tells the age and the height of the air.

## Storms

- Damp air is *heavier* than dry hydrogen. Above 1.1% water by weight, warm wet air cannot rise until the air above has cooled for a long time. Then it breaks out all at once [6]. Aurelia has 3.7%: calm for long, then violent.
- Heat of the water: 8.1 K. An updraft can reach √(2 · g · 105 km · 8.1/290) = 160 m/s.
- The wet layer lets waves run at c = 126 m/s. **Deformation radius** c / f = 510 km at 45°: the usual half width of a vortex. At the equator √(cR/2Ω) = 2,400 km. Jupiter has the same ratio of radius to deformation radius, about 30 to 40.
- An anvil spreads as thick, slow-turning air: a high. Highs live long, lows are pulled apart. Highs are cloudy and white, or brown when old.

## Bands

Turbulence on a turning globe grows until the change of spin with latitude stops it. Then it becomes jets. The **Rhines scale** L = 2π √(U / β), with β = 2Ω cos(latitude) / R [7]:

| Wind | Distance from one eastward jet to the next at 45° | Eastward jets from pole to pole, about |
| --- | --- | --- |
| 20 m/s | 7,100 km | 7 |
| 40 m/s | 10,100 km | 5 |
| 80 m/s | 14,300 km | 4 |

Jupiter, 4.5 times larger, has about 15. Aurelia must have fewer and relatively wider bands, or slower wind.

The jets reach thousands of kilometres down, as Juno found on Jupiter [8]. In a cloud layer alone, jets fade into a sea of vortices, because the deformation radius is small. Straight, lasting jets need the deep air [9]. So we simulate two layers.

## The simulation: `simulate/gas.cpp`

Two layers of air on the six faces of the cube:

- **Deep air** (`gas_deep.hpp`), thousands of km thick. Its surface cannot move, so only its spin ζ counts: ∂ζ/∂t + u·∇(ζ + f) = storms − drag, with u = k × ∇ψ and ∇²ψ = ζ. Cells of 98 km. Storms draw this air together and it turns faster, like a skater. As much sinks around a storm as rises in it.
- **Cloud layer** (`gas.cpp`): shallow water with c = 126 m/s, on top of the pressure of the deep air. ∂h/∂t + ∇·(h u) = storms − cooling, and ∂u/∂t + (u·∇)u + f k × u = −∇(c² h + deep pressure), with f = 2Ω sin(latitude). Finite volumes, fifth order. Air moved out of one cell arrives in the next.

On top of that:

- **Fuel** gathers in every cell from inner heat and drifts with the wind. A thick cold lid holds it back. The most charged places break out first, never more than the heat can pay for. An outbreak uses up the fuel around it, so the next one happens elsewhere. No dice.
- **Bright and brown bands**: friction above the clouds slows the winds there. Air then rises slowly where it turns against the planet, and sinks where it turns with it [14]. Cloud cover gained = lift · (−ζ/f). Rising air brings white ammonia ice, sinking air dries out and shows the brown deck. The strength, lift = 10, is chosen: it says that cloud particles live about 7 times longer than friction needs to stop the wind.
- **Ice** comes up in storms and settles toward its balance. **Haze** grows in sunlight, less where fresh air rises.
- Chance enters once: a disturbance of 0.1% of the fuel at the start.
- **Hurry**: a real planet needs centuries to gather its jets from weak storms. The deep air first runs with storms that stir it 9 times harder, then with 1 times. Eddies fade within weeks, jets stay: they only feel the drag, 5,000 rotations long.
- Coarse first, then twice as fine again and again. The state goes on, and finer threads grow out of it.

How much of the wind blows along bands, measured in the deep air:

| Run | Mean wind | Share in bands | Eastward jets faster than 2 m/s |
| --- | --- | --- | --- |
| 1,350 rotations, hurry 9, drag of 500 rotations | 12.9 m/s | 0.42, no longer growing | 2 |
| 375 more with a drag of 5,000 | 18.6 m/s | 0.62 | 3 |
| 60 more with hurry 1 | 18.8 m/s | 0.69 | 3, from -10 to +45 m/s |

Exact answers for comparison (`make gas_deep`): a wave of degree 5 is off by 0.6, 0.2 and 0.1% after one rotation, on 64, 128 and 256 cells.

## In the live game

The game draws the same simulated weather from orbit down into the cloud deck. The film holds six moments, 80 minutes of weather apart. Each moment records ice, haze, turning and height at 4,096 × 2,048 places, plus wind at 1,024 × 512. Weather runs 40 times faster than the clock. A moment passes in two minutes and the film repeats after twelve. Between moments the renderer carries both fields to the present with their winds and blends them.

**Threads.** Cells of 24.5 km hold little detail narrower than 100 km. In `live/aurelia_film.cpp` the wind carries ice for another six days on cells of 12 km. Shear draws the ice out, vortices wind it up. Features narrower than about 300 km join the ice of the film.

**Clouds in flight.** Eddies from the turbulence simulation bend the air on scales of 600 and 100 km. Smaller eddies lift ice and break up the cloud tops. Their positions follow the same wind at every distance. The lens sets which sizes a pixel can resolve. A narrow field of view samples a smaller window of sky at finer angular spacing. Along sloping rays the spacing of samples also limits the displacement of the large folds.

**Colour and height.** Fresh ice scatters the sunlight nearly evenly. Hazy, ice-poor air absorbs more blue and green, and clear gaps let the cooler colours through. The pressure profile, the light that penetrates each layer and the large oval still use the atmospheric model. The six moments alone no longer contain the original large storm. The small rising columns approximate convection between layers.

**Cities.** The cities float at fixed locations. Their positions relative to the weather map were chosen for clearance over the main deck. Thin ice and rising columns can still reach them.

Run [the approach and zoom check](../check/aurelia.py) with the live weather files to compare matching directions through a descent and across the full range of the binoculars.

Known limits: two layers only; storms are round when they are born; no flattening; like every model of this kind, the wind at the equator tends to blow west [10], on Jupiter it blows east.

## Clouds in depth: `simulate/gas_clouds.cpp`

A block of air 393 km wide on one tile of level 6 (cells of 1.5 km), from 392 km below to 261 km above 1 bar. The equations of motion in three dimensions without sound (anelastic), with vapour, cloud, snow, ammonia and sulphide carried along. It starts the moment before an outbreak: wet air under air that has cooled for decades and is 9.7 K colder than a rising bubble will be. Then:

- Damp air breaks through, freezes, drops its snow, gets lighter and shoots up. Strongest updraft in the first run: 175 m/s, against 160 m/s from the formula above.
- Falling snow dries, cools the air and drags it down. The cold air spreads below and lifts the next towers.
- Shape, size, spacing and life of the clouds are results. Nothing draws them.

**Finer blocks**: `gas_clouds finer` takes a quarter of a block and goes on with cells half as wide. The wide block gives the state at the start and the air at the rim all the time. Everything in between grows by itself.

**Eddies too small for the cells**: `simulate/eddies.cpp` simulates turbulence in a cube of 128³ and notes where each bit of air was one turn of the largest eddy earlier. Air moved 0.22 cube widths on average. `state/air.hpp` moves every sample of the clouds back along it, at sizes 12 times smaller each time. So cloud edges are folded by simulated stirring, not by painted noise. The cube is 12 cells wide at first, because the clouds hold no eddies smaller than about 6 cells. Shear switches it on, light air above heavy air switches it off.

**Where it starts**: at the place of the globe that is most ready for an outbreak. The lid is 10 K cold where the fuel of the globe is just enough, less where it is not, and the shear between the clouds and the deep air is the wind the towers lean in. First block from the globe: 21° south, cells of 3 km, 786 km wide. Storms of 100 to 200 km stand in rows with flat anvils and clear air between them. Strongest updraft 330 m/s after 50 minutes, twice as fast as in cells of 1.5 km (150 to 199 m/s): wide cells mix too little dry air into the towers.

## Rings

From 18,750 to 35,280 km from the centre, 1.17 to 2.20 radii, as in the live game. Ice with a density of 600 kg/m³ is pulled apart inside 2.9 radii (Roche: 2.456 R (1000/600)^⅓). The planet turns as fast as the ring at 33,440 km.

- **Origin**: an ice moon that came too close, 100 million years ago (chosen). Young, so still bright; the dust has browned the thin inner part most.
- **Blocks** from 1 cm to 8 m, numbers falling as size⁻³. Collisions break the big ones and glue the small ones.
- **Sheet**: 120 to 1,300 kg/m² of ice. Blocks bump at a few mm/s, so the sheet is only about 5 to 20 m thick, one million times wider than thick.
- **Clumps**: the sheet's own gravity gathers blocks into long wakes, λ = 4π² G σ / ω² apart: about 50 m apart in the middle of the dense ring, 20 m in the outer one. They trail by 15 to 28° and break up again every orbit of 4 to 11 hours [11, 12].

| Moon (chosen) | Orbit | Does |
| --- | --- | --- |
| 4 km, inside the rings | 32,790 km | clears a gap 98 km wide |
| 3 km, inside the rings | 33,950 km | clears a gap 52 km wide |
| 27 km | 38,150 km | nine ring turns for eight of the moon at 35,270 km: the end of the rings |
| 90 km | 46,460 km | two ring turns for one of the moon at 29,270 km: the dense ring ends there |

`simulate/rings.cpp` spreads the torn moon's ice for 100 million years: clumps and bumps push it outward and inward (stirring after Daisaka and others 2001), moons push back (Goldreich and Tremaine 1980). What comes out, not put in: a dense inner ring of up to 1,300 kg/m², a sharp edge at 29,276 km, a thin outer ring of 120 to 270 kg/m², two gaps, an end at 35,276 km. 26% of the ice fell into the planet.

It does not give the thin inner part and the wide dark division that players know, so these zones are set (`parts` in the same file) and the ice inside them is worked out:

- **Bands**: a dense sheet falls apart into dense and thin rings, because blocks that touch slide past each other more easily where they are crowded. The program lets that happen along the radius until the bands stop growing. No two are alike.
- **439 spiral waves** of the four moons, with sharp crests and wide troughs [13].
- **Bending waves**: the paths of the two outer moons are tilted, by 1.5° and 0.2° (chosen). Where blocks bob up and down in step with a moon, at r = a · ((m − 1)/(m + 1))^⅔, the sheet is lifted, and the lift runs inward in ever tighter waves [17]. Under a low sun their slopes are bright and dark.
- **Wavy edges**: ice that has passed a moon in its gap swings in and out, by 2.24 · (moon / planet) · a³ / x², once in 3π · x of its way, x being its distance from the moon's path [18]. So the edges of the two gaps run in waves some 300 m high and 460 km long, and the ice beside them is pressed into slanted streaks, until neighbouring paths cross.
- **Fine waves** 225 m apart with sharp crests in all dense parts: a crowded sheet pushes back harder and begins to swing [16]. The drawing adds them, the file is too coarse for them.
- **Colour**: dust from outside falls everywhere alike, so thin rings are brown and dense ones white: share of clean ice in the colour = sheet / (sheet + 500), in kg/m². The blocks send back 23 to 69% of the light, as those of Saturn do [19], not as much as fresh snow.
- **Powder** of a few thousandths of a millimetre, seen against the sun: more in thin parts and in the narrow ring at 34,739 km.

All of it weighs 1.8 × 10¹⁸ kg. The file has a row every 252 m.

**Single blocks**: `simulate/ring_blocks.cpp` follows every block of 0.5 to 4 m in a square piece 512 m wide for five orbits (the densest for three), with tides, their own pull and bumps that give back 40% of the speed. Measured with `check/ring_clumps.py`:

| Piece, three starts of each | Blocks | Clumps | They trail by | Sheet thickness | Open ground between, at 8 m |
| --- | --- | --- | --- | --- | --- |
| 21,500 km, 90 kg/m² | 4,631 | none | - | 10 m | 43% |
| 32,000 km, 330 kg/m² | 16,983 | faint, about 13 m apart; the formula for the fastest growing says 25 m | too faint to say | 19 m | 23% |
| 24,600 km, 620 kg/m² | 31,908 | faint, about 11 m apart, formula 21 m | too faint to say | 13 m | 11% |
| 25,500 km, 950 kg/m² | 48,892 | 27 m apart, formula 36 m | 21 to 25° | 15 m | 11% |
| 27,000 km, 1,400 kg/m² | 72,051 | 39 to 44 m apart, formula 63 m | 32 to 33° | 25 m | 27% |
| 24,600 km, 1,900 kg/m² | 97,784 | 41 to 44 m apart, formula 65 m | 24 to 26° | 19 m | 23% |

Each piece repeats after 480 m along the ring. Which of the three starts lies in a square, and how far it is shifted, is drawn anew for every square, so neighbours are not alike.

**What is drawn**: one state at all distances. Strips of ring 480 m wide, each turning at its own speed, are laid with the piece whose shade fits the row of the file; where the ring is thinner than the piece, some blocks are left out. Two finer crowds, 8 and 64 times smaller, follow the clumps. Dense rings hold little gravel, because it sticks to the blocks [15]. A block smaller than a pixel or two goes over into a cloud with the same map of density.

A resonance of moon and ring lies at r = a · ((m − 1)/m)^⅔. Each one starts a spiral wave with a spacing that shrinks as it runs away: λ(x) = 4π² G σ r / (3 (m − 1) ω² x) [13]. These waves are most of the fine lines of the outer rings.

## The 24 distances

Distance from the clouds, looking at them. "Now" says what the simulation really holds today. "In blocks" means only inside a block of clouds, not yet over the whole globe.

| Distance | What you see | What makes it | Now |
| --- | --- | --- | --- |
| 30,000 km | whole globe, bands, great vortices, rings with gaps | jets at the Rhines scale; resonances | yes: see the numbers above |
| 13,500 km | bands with wavy edges, festoons, ring shadow | waves on the jets | yes, from cells of 49 km |
| 6,000 km | single vortices, wakes behind them | shear and mergers | yes |
| 2,700 km | threads wound into spirals | stretching by the vortices | yes |
| 1,200 km | one vortex fills the view, storm anvils in the belts | deformation radius, 510 km | yes |
| 550 km | storm groups, thickness of the decks, long shadows | gust fronts set off new towers | in blocks |
| 245 km | towers 170 to 350 km high over the brown deck | heat of water, 160 m/s updrafts | in blocks |
| 110 km | anvils, overshooting tops, clear sinking rims | the cold lid at 0.1 bar | in blocks |
| 50 km | heads of single towers, rolls along the wind | convection cells as wide as deep | in blocks, too smooth |
| 22 km | knobs on the towers, holes between decks | mixing at the cloud edge | not yet |
| 10 km | wave clouds, curtains of falling snow | shear, falling ice | not yet |
| 4.5 km | billows on the edge of layers | Kelvin-Helmholtz waves | not yet |
| 2 km | cauliflower heads | rising bubbles | not yet |
| 900 m, 405 m, 180 m | smaller heads, hanging pouches, torn edges | the same turbulence, size⁵ᐟ³ in energy | not yet |
| 82 m, 37 m, 16 m | wisps that turn over in seconds to a minute | turbulence and drying | not yet |
| 7.4 m, 3.3 m, 1.5 m | fog with soft streaks; you see 50 to 500 m in cloud | light scattered by ice of 10 µm | not yet |
| 67 cm, 30 cm | even fog, snowflakes passing | single flakes | not yet |

## Sources

1. Lopez and Fortney 2014, [mass and radius of small gas planets](https://arxiv.org/abs/1311.0329)
2. Carlson and others 2016, [brown haze from ammonia and acetylene](https://openaccess.inaf.it/handle/20.500.12386/24721)
3. Sromovsky and others 2017, [one haze for all colours of Jupiter](https://arxiv.org/abs/1706.02779)
4. Ackerman and Marley 2001, Precipitating condensation clouds in substellar atmospheres
5. Lewis 1969, The clouds of Jupiter and the NH3-H2O and NH3-H2S systems
6. Li and Ingersoll 2015, [giant storms of Saturn](https://www.nature.com/articles/ngeo2405)
7. Rhines 1975, Waves and turbulence on a beta-plane
8. Kaspi and others 2018, Jupiter's atmospheric jet streams extend thousands of kilometres deep
9. Thomson and McIntyre 2016, [Jupiter's unearthly jets](https://arxiv.org/abs/1412.4684)
10. Showman 2007, [shallow water with storms on Jupiter and Saturn](https://ui.adsabs.harvard.edu/abs/2007JAtS...64.3132S/abstract)
11. Hedman and others 2007, [clumps in Saturn's A ring](https://www.usgs.gov/publications/self-gravity-wake-structures-saturns-a-ring-revealed-cassini-vims)
12. Michikoshi and others 2015, [slant of the clumps](https://arxiv.org/abs/1509.03933)
13. Shu 1984, Waves in planetary rings
14. Gierasch, Conrath and Magalhaes 1986, Zonal mean properties of Jupiter's upper troposphere
15. French and Nicholson 2000, Saturn's rings II: particle sizes from stars seen through them
16. Schmidt and others 2001, Viscous overstability in Saturn's B ring; Thomson and others 2007, periodic waves of 150 to 250 m seen by Cassini
17. Shu, Cuzzi and Lissauer 1983, Bending waves in Saturn's rings
18. Cuzzi and Scargle 1985, Wavy edges suggest a moonlet in Encke's gap; Showalter and others 1986, Satellite wakes
19. Porco and others 2008, light scattering and dynamics of Saturn's rings

Sources 4, 5, 7, 8, 13, 14, 15, 16, 17, 18 and 19 are quoted from memory and were not opened again.
