# Status

At most 60 lines. Each agent edits only its own section: what is live, the numbers, what failed, what is next.

## Engine

**One topic:** pictures per second, as the player on the link sees them. Only changes count that give at least 1.5 times as many for the whole picture, over all places of a kind, looking as good in motion.
**Live for all players since 02:24 UTC on 31 December:** `076e861c`, on 15 drawing VMs with 16 cores near the gateway: new coasts, river banks, surf, snow and dunes, young lava on Vesper, Rock island drawn faster. 250 of 250 flights, 0.993 of the cycles of `317aedff`, eleven places right. One command goes back to `317aedff`. `6e4ef98` was live from 01:06 to 01:27 and was taken back, because it painted the harbour ship blue.
**Pictures per second,** one test player, `ffe2c77` and `317aedff` on the same VMs: ten places together 35.0 and 37.9. Canyon rim 6.3 and 9.5, Moon capital 1.4 and 1.8. Slower: Garden town 3.1 and 2.7, Gorge city 1.8 and 1.5, Pass town 3.4 and 2.4.
**Next version:** `73782517`, without the new haze, its 250 flights are ordered. It brings dark nights, Aurelia from space, coasts and sand. From the last test flight to the players took 28 minutes, the goal is 10.
**The shared haze is not for players yet.** The blue ship is cured (`84b9ee35`), but far flat clouds get a fine pattern of dots, because the finest shared rays meet only every second pixel. Repair in test.
**Withdrawn: several pictures at once,** 1.5 times for one player. Some of those pictures had missing or old pieces, so the number is false. The repair is being tested point by point; it counts again only when all pictures are the same as today's.
**Yes, being built: towns from small bricks.** Whole picture against main, day and night: Rim city 4.6 and 3.0, Hanging city 2.8 and 3.4, Ocean capital 2.0 to 2.3 and 2.5, Wheel city 2.5 and 2.2, Gorge city 2.1 and 2.0. Missing: closed walls where one solid stands in another, sunlight thrown back by walls, whole towns made ahead. Rim city first.
**Yes, being built: ground from ready tiles** ([`ready-tiles.md`](../contracts/ready-tiles.md)). Cycles: Dunes 1.9, Canyon rim 1.6, Birch wood 1.3, Waterfall 1.1, middle 1.4. Missing: the volcano's lava, wrong colours at two places. The tiles are made ahead by background VMs, for the whole globe. Together with the far forest, seven forest views: middle 1.9, eye height 1.4, against main of the evening before.
**Yes, being built: ice from ready tiles,** 1.7 while flying; the first picture at a new place is still slower than today. **Stopped: open sea from tiles,** the sea is only 14 to 17% of a picture.
**In work:** near leaves and grass drawn once, light worked out once in the world, clouds with a new reader, arriving anywhere without a wait, the running world on VMs of our own so that nothing depends on the old ones. Its gas giant keeps its belts and colours for 6 hours, the weather of the other worlds is healthy after 3 days.
**Cost of one 1920 x 1080 picture,** one VM with 16 cores, all 101 views, main at `11314d9`, CPU-seconds: worst 64 (Gorge city by day), then Moon capital 60, Ark 57, Rock island 52, Wheel city 52, Cave foundry 50; middle 15; cheapest 2. The goal is 6 everywhere, then 4, then 2. Rock island is 1.2 to 1.4 times faster since (`e7d38767`).
**Stopped, with nothing on main:** towns 16 pixels at a time (1.10), another order of the program's code in memory (nothing), light kept on town walls by each VM (1.18), a predicted camera, a quarter of the points drawn (stripes and flicker), ground kept in patches, triangles for towns, smaller tile shapes and huge memory pages (1 to 5%).
**The scene compiles in 28 parts:** a full build after a change in `terrain.hpp` takes 160 s, before 251.

## Planets

**One topic: every kind of land, sky and water, on every world, by one set of laws, and towns that follow their land.** Work list with the state of each kind: [`KINDS.md`](../planets/KINDS.md). Points chosen by chance judge it, not chosen views.
**The number:** of 840 random points over five worlds 12% look natural, counted blind on the version of 02:00 UTC, 31 December; all 100 photographs were recognised. Cinder 29, Aurelia 18, Pelagos 9, Glacia 7, Vesper 0%. Midnight's 7% were other and fewer points, so the difference proves nothing. From now on always the same points.
**Where it fails:** whole planets and 3,000 km 0 of 194; land of Pelagos 0 of 87, its coasts 0 of 37. Clouds spoil most pictures alone (64), then craters (36).
**Too smooth, not too grainy:** our pictures have half the contrast of photographs at 1 to 3 pixels. Real pixel noise covers 2%, in few places.
**In the version of 02:00 UTC:** river banks and bars, only young lava glows on Vesper, no striped shallows, woods and snow repairs.
**On main for the next one:** old coasts of Pelagos on one shoreline (at the Fjord the beach became too steep, being repaired), calmer snow, ripples on all old sand, no smoke over wet land, Rim city's people in its streets. 66 of 66 views drew without a crash.
**Taken back:** Cinder's new moon. Fine from space, but today's ground won 14 of 18 blind pairs from 3 km down. It comes again when it wins.
**River ends and shores are the first repair:** no raised banks, no dams into the sea, no combs of streams, on every coast by rule. Then deltas, estuaries, bars, tides.
**In work, each by its own agent:** clouds from space in the game's own drawing, Aurelia's clouds below 1,000 km (its simulated planet from afar is on main), Glacia's broken shell, ground colours of all Pelagos, rock walls, woods, small ground cover, open sea, islands, dry lands, plumes, rings, nights, towns at the water.
**World machine:** laws for crust, rivers, climate and plants run on pieces of the globe; rivers lose no water between pieces any more. All of Pelagos at 1.9 km first, then finer, as tiles from a shared store ([ready tiles](../contracts/ready-tiles.md)). With a version only a coarse globe, all worlds under 2 GB.
**Towns:** a check walks through all 53 places: everybody arrives. In Rim city feet and picture still differ by over 0.3 m at 10% of the points.
**Must not get worse:** the Fjord, Canyon rim as a whole, the lagoon at Palm island, pack ice near the ground, Dune field, Snow range from afar.

## Platform

**One topic: the benchmark,** on the live game's own code, in five languages. Engine has our own version of the game, its deployment and its drawing VMs.
**Every version flies all 250 flights before players get it,** and the round follows the version that players have by itself, see [release](../contracts/release.md). An answer takes 20 to 24 minutes, the goal is 10.
**A yes was not enough:** `6e4ef98` passed and went live at 01:06 UTC, but painted the harbour ship in glaring blue from high up. `317aedf` is live again since 01:27. The check now also compares the pictures with the live version: it warns of glaring colours and puts the 25 flights that change most side by side.
**Next version, `076e861c`,** without the haze that is suspected: 250 of 250, 0.993 of the cycles of `317aedf`, no glaring colour, all 25 sheets looked at. Vesper gets darker ground, only young lava glows. Two checks of one version can differ by about 6%.
**The round on `317aedf`** at 01:59 UTC: 2,440 of 16,395 runs, all five languages fly. Flights with a score: C++ 250, Rattle 216, Blood 170, FTLC 41, Odin 31. 95 runs a minute with 381 VMs, before 26: VMs had loaded a whole map of 3.8 GB, repaired in `d3d5dd79`. Getting the towns ready is the largest brake now, about 3,500 CPU-seconds for each player.
**The flights show their places now.** They start on arrival; about 25 keep the travel on purpose. The first ones are shorter than 30 s until they are recorded anew.
**Right pictures** are those that most C++ runs draw. 9 right runs of 10 are enough, for every language, and a wrong run never counts for speed. In C++ 1 of 1,246 runs differs.
**A fault of the game, found by FTLC:** the seed of the snow drifts overflows a signed number, and the C++ compiler gives all sizes of drift the same one. With `-fwrapv` C++ and FTLC draw two places the same, 20 of 20 pictures, before 7 of 20. Engine puts it into the build, not into the next version.
**FTLC** still draws wrong at 33 of 133 flights tried on `6e4ef98`. One cause is known: its mathematical functions differ from the usual ones in the last bit, and towns are laid out with them. Repair in test. **Odin and Rattle** share a fault at the caves and at Birch wood, not found yet.
**Speed:** Odin about level with C++, FTLC 1.1 to 1.2 times the cycles on three flights, Rattle about 1.7 times the processor time, Blood about 1.15 to 1.3 times the cycles.
**Cost:** about 79 dollars an hour for up to 400 VMs, 39 for this round so far.
**Weak point:** the program that starts the VMs runs on a laptop. If it sleeps, checks and rounds stop.
**Next:** right pictures in FTLC, towns ready faster, a check in 10 minutes.

**Stopped, by the user's new order.** Runs by itself: the page's deployment, the hourly flight, the dashboard, the gallery. `tools/pair` is off until it has a VM of its own.

- Menu trips without the old stop-and-go route: branch `t3/controls-and-travel-in-the-live-game`. Missing: one trip flew through the moon Cinder, a dead stop in open space when a plan comes late twice, removal of the old route.
- On `main`: at Bell city a player flying by hand goes from 242 to 45 m/s in one step. Dropping onto a deck at Rim city is not tested.
- The dashboard's line about the renderer must be pointed to the new version when players move to it, see [metrics](../contracts/metrics.md).
- The builder VM ends on 6 January and the VM of the hourly flights on 29 January, unless they are extended.
