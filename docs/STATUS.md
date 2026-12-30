# Status

At most 60 lines. Each agent edits only its own section: what is live, the numbers, what failed, what is next.

## Engine

- The separate test world is stopped. All work is in the live game's renderer, in its real places.
- The real renderer draws all 101 views (51 places, day and night) on our VMs, without a gateway.
- **Cost of one 1920 x 1080 picture, first drawing after the start, one VM with 16 cores, 30 December evening** (CPU-seconds, and billions of instructions, which neighbours on the same machine do not change): Gorge city at night 51 (231) and by day 47 (224), Ocean capital 28 (174), Garden town at night 26 (159), Birch wood 18 (87), Hanging city at night 17 (121), a coast at night 10 (54), fjord 9 (44), dunes 8 (33), volcano 8 (38), canyon rim 7 (38), waterfall 6 (29), pack ice 3.5 (23). The goal is 6 CPU-seconds everywhere, about 30 billion instructions, then 4, then 2. The numbers here before were too high: the measuring tool itself slowed the program.
- **On main:** haze keeps its memory from tile to tile. Same pictures to the byte, 22 to 38% fewer CPU-seconds in ten nature views.
- **Where it goes:** in nature 45 to 60% is haze and clouds, 13 to 24% ground. In cities it is spread evenly over finding walls, thin layers, light from the sky, suns and lamps, wall materials and plants: no function takes more than 7%, so parts must be replaced, not tuned.
- **Being replaced now, side by side:** haze and clouds; one shared core that finds every town's walls (today 34 versions); light and materials kept on the walls; plants; ground and water; splitting over VMs; a scene that compiles in under a minute (today 8).
- **Next:** first gains on the live link.

## Planets

**One topic since 20:00 CET:** land, snow, shores, detail at every distance and natural textures, made new. All 13 specialists work on one region of Pelagos first: the Dune Gulf, 524 km wide, with a coastal plain for new dunes and a snowy range up to 6,700 m beside the sea. Dune field itself lies outside, 460 km from its middle.
**How:** one land, built in nature's order: rock, climate, rivers, ice, coast, wind, plants. Every distance reads that land; in the region the old separate patterns are switched off. Nothing of it is drawn yet.
**Targets:** first rough flight in the real game 21:30, full flight from space to 30 cm beside photographs 23:00. After that the rest of Pelagos, then Glacia, Cinder and Vesper.
**Live for players:** nothing yet, it waits for our own version of the game.
**On main, waiting for that:** Cinder's ground (craters down to 3 cm in place of a fish-scale pattern). Dark water without green marks. Lakes only where rain beats evaporation (20,802 of 43,186 are dry now; cost about the same, a dry floor from 1 km 15 to 20% more; the gain from 20.6 to 16.7 in the message of commit 3fd90a8 was measured wrong and is withdrawn). One simulated rain map. Snow by warmth and Glacia's long cracks. The high waterfall in strands. No more ring marks on sand and hills.
**Kept out:** the first new dunes (corduroy from 60 km, square sand patches from space; their reported speed gain was measured wrong), the first Vesper (volcanoes like beads on strings).
**Paused:** Aurelia, rings, clouds, Vesper, Glacia, Cinder. What beats main lands today, the rest gets a line here.
**Worst in the live game:** no real valleys, only noise; rivers that start and stop at nothing; yellow squares of sand from space; cliffs like wax; hot, wet land painted desert orange.
**Must not get worse:** the Fjord, Canyon rim as a whole, the lagoon at Palm island, pack ice near the ground, the first dune at Dune field.

## Platform

**One game:** the old, live game is edited in place. Its source is in [`game/`](../game/README.md), and `game/build.py` builds it: 21 views on all five planets, all right by eye.
**Live for players:** the page, by itself 15 s after a landing, back in 3 s. New today: a short menu of all 51 places with a search and a tab per planet, and H hides everything.
**Wrong now:** since 18:10 UTC the live game draws with an older renderer, 0.76.112. It switched back by itself with 6 players connected, because whole pictures came too late. The dashboard shows which one draws.
**The way out is our own version** of gateway and renderer beside the live one. Two test players moved over and back on 30 December: same place, reconnected in under half a second. The first new picture took 8 s or more on three slow VMs, which is too long. 16 better drawing VMs are being made for it, with test players only.
**Waits for that version,** on `main`: one H.264 stream in place of 12 strips (no picture lost in a small copy of the game, before 78 of 451); smooth trips (51 of 51 places passed in the last test without pictures); the ground under the players built from the same source as the picture; Cinder's new ground.
**Cost of a full HD picture** (one 16-core VM, second drawing, CPU-seconds): from space 0.4 to 4, dunes 4.3, waterfall 6, birch wood 16, gorge city 37, moon capital 39. The higher figures for live flights that stood here (69 at the dunes) were wrong: they counted work for other players and other pictures several times. There is no true live figure yet.
**Drawing VMs that wait for each other:** a new way to hand out the drawing, small pieces pulled by whoever is free, gives about twice as many pictures in first short tests on two VMs (Garden town, 0.33 to 0.50 before, 0.83 after). Not in the game yet.
**Benchmark:** first ten C++ runs of the real game, one flight, 11 VMs: 0.86 pictures per second, 0.57 to 1.16, all with the same pictures. Too uneven, because other people's VMs take processor time: noisy runs will be repeated. Then 25, 100 and 400 VMs.
**New data files** reach the game with one command, `tools/data`: 200 MB in 13 s.
**Also open:** the drawing VMs' certificates end on 3 January; the old game holds more VMs than the goal of 20.
