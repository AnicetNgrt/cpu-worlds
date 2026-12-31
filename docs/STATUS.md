# Status

At most 60 lines. Each agent edits only its own section: what is live, the numbers, what failed, what is next.

## Engine

**One topic:** pictures per second, as the player on the link sees them. Only changes count that give at least 1.5 times as many for the whole picture, over all places of a kind, looking as good in motion.
**Live for all players since 00:33 UTC on 31 December:** `317aedff`, on 13 drawing VMs with 16 cores near the gateway. New for players: the first new land of Pelagos with Snow range and Long beach. The version before stands ready, one command goes back.
**Pictures per second,** one test player, version before (`ffe2c77`) and `317aedff` on the same VMs: ten places together 35.0 and 37.9. Canyon rim 6.3 and 9.5, Cloud ring 10.5 and 11.8, Moon capital 1.4 and 1.8. Slower: Garden town 3.1 and 2.7, Gorge city 1.8 and 1.5, Pass town 3.4 and 2.4, the last being looked into. On the live link Snow range 12.4, Long beach 14.4.
**One version every hour** from main, by itself after four checks. The last took 40 minutes from the last test flight to the players; the checks now run side by side, the goal is 10.
**Repaired:** a program crash in haze, reading one row before its table (`a9a0bfd0`); a false alarm that moved one player for 39 s (`82361b97`). Players 150 ms away get 29 pictures per second on a free line, before 21 (`4518694e`); an earlier note here said 30.
**Yes, being built: towns from small bricks.** Whole picture in seconds against main, day and night: Moon capital 4.7 and 4.3, Rim city 4.4 and 2.7, Wheel city 2.7 and 1.7, Hanging city 2.9 and 3.4, Ocean capital 2.3 and 2.3, Gorge city 2.2 and 2.1. The water rule still to come may lower them. Missing: shade at small parts, the Moon capital's dome, whole towns made ahead. Rim city first.
**Yes, being built: ground from ready tiles** ([`ready-tiles.md`](../contracts/ready-tiles.md)). Dunes 2.0, Canyon rim 1.7, Birch wood 1.3, Waterfall 1.1 with the looks repaired. Missing: stones on slopes look like wax. The tiles are made ahead by background VMs, for the whole globe.
**In test: several pictures at once,** each by a group of VMs: one player 1.5 times in the middle, three players 1.05 to 1.16, longest gap 0.7 s where it was 2.9. The last test is on 16 VMs.
**In work, answers tonight:** plants from ready pieces (1.25 to 1.49 in cycles so far), sea and ice from ready tiles, light worked out once in the world, clouds with a new reader (1.2 to 1.5 so far), arriving anywhere without a wait, the running world on VMs of our own so that nothing depends on the old ones.
**Cost of one 1920 x 1080 picture,** one VM with 16 cores, all 101 views, main at `11314d9`, CPU-seconds: worst 64 (Gorge city by day), then Moon capital 60, Ark 57, Rock island 52, Wheel city 52, Cave foundry 50; middle 15; cheapest 2. The goal is 6 everywhere, then 4, then 2.
**Stopped, with nothing on main:** towns 16 pixels at a time (1.10), another order of the program's code in memory (nothing), light kept on town walls by each VM (1.18; branch `t3/engine-city-light-computed-once-kept-on`), a predicted camera, a quarter of the points drawn (stripes and flicker), ground kept in patches (branch `t3/engine-ground-shores-and-water-surface`), triangles for towns, smaller tile shapes and huge memory pages (1 to 5%).
**The scene compiles in 28 parts** side by side, 23 before: the slowest takes 80 CPU-seconds, before 153, the middle one 49. On one VM with 16 cores: the scene alone 137 s, before 206; a full build after a change in `terrain.hpp` 160 s, before 251; from an empty folder, without compiling the core, 542 s, before 625. 99 of 101 views have the same bytes, the two of the Harbour ship differ from run to run with the old program too. Instructions over ten views are the same, Birch wood at night needs 0.7% more.

## Planets

**One topic, widened by the user on 31 December: every kind of land, on every world, by one set of laws, and towns that follow their land.** The work list with the state of each kind: [`KINDS.md`](../planets/KINDS.md). Points chosen by chance judge it, not chosen views.
**The number:** of 200 random points over five worlds 13.5 look natural (7%), counted blind on the version of 23:00 UTC; judges recognised 30 of 30 photographs. Most common faults: clouds like smoke, drawn lines, smears, repeats. Next count: the 02:00 version.
**For all players since 00:33 UTC:** the first land made in nature's order, 524 km wide, with Snow range and Long beach in the menu, and wind ripples on its sand.
**On main for the next versions:** new coasts and islands for all of Pelagos; snow with ribs and patches and no square blocks; no white rim where sand ends; feet and picture agree at the border of old and new land; trees stop walkers; the haze no longer stops the drawing. 54 random views and 8 fixed ones drew without a crash.
**Pelagos, targets in UTC:** all of it at 1.9 km through all laws at 04:00, at 960 m at 09:00, all land at 240 m in the evening, live continent by continent. Rivers run over the whole globe at 7.7 km in one go: 99% of the water reaches the sea. Two VMs give the same bytes.
**Other worlds:** Vesper's lava flows, Aurelia's bands, Glacia's ice, Cinder's craters: first ones from 02:00, each when better at random points.
**Size:** with a version only a coarse globe, all worlds under 2 GB. Finer land comes as tiles from a shared store, see [ready tiles](../contracts/ready-tiles.md).
**Towns:** a check walks through all 51: everybody arrives, nobody falls through, 6 of 1,020 stretches are stuck. People, floors and walls of Rim city and Walk town, until now 50 to 120 m from their buildings, are made again from the land of today: 5 of 2,803 people are off their floor, before all. Next: streets, stairs and foundations that follow the land, first in these two, Tropic harbour town and Sledge town. Then nights on Vesper, Aurelia and Glacia, which are too bright.
**Clouds:** a globe of weather in cells of 15 km for the view from space is made and goes to Engine; seen from near the large ones are still like clay. Not in the game yet.
**Known faults:** far woods are grey smudges on snow; even stripes over whole snow slopes; valleys in straight legs on plateaus; far cliffs like wax; Lava bridge has no lava lake.
**Must not get worse:** the Fjord, Canyon rim as a whole, the lagoon at Palm island, pack ice near the ground, Dune field, Snow range from afar.

## Platform

**One topic: the benchmark,** on the live game's own code, in five languages. Engine has our own version of the game, its deployment and its drawing VMs.
**Every version flies all 250 flights before players get it,** and the round follows the version that players have by itself, see [release](../contracts/release.md). `70fe53b` got a no (its haze crashed). `317aedf`, live since 00:33 UTC on 31 December, `a9a0bfd` and `6e4ef98` passed 250 of 250. An answer takes 18 to 20 minutes, the goal is 10.
**The answer also says what a version costs** against the live one. `6e4ef98` takes 5% more processor cycles than `317aedf`, over 250 flights in C++. Two checks of one version can differ by about 6%.
**The round on `317aedf`** at 01:01 UTC: 683 of 10,000 runs, scores in 122 flights in C++, 11 in Odin, 9 in Rattle, none yet in FTLC and Blood. **Much too slow:** 26 runs a minute with 357 VMs, 150 are possible. More than half of the VMs load one map of 3.8 GB whole, though a patch brings it in 25 s. Being repaired.
**The flights show their places now.** All 250 began at the same street and travelled, so about 12 of 30 timed pictures were not of the place. They start on arrival now; about 25 keep the travel on purpose. The first ones are shorter than 30 s until they are recorded anew.
**Why C++ did not always draw the same:** 3.4% of the runs on `ffe2c77` differed. The smoothing of Vesper's clouds took a weather state that came twice for a new one. Repaired in `d38ad3e6`: 62 of 62 forced runs wrong before, 61 of 61 right after. The round avoids the cause: 1 of 412 runs differs, by 8 pixels, from something else.
**Right pictures** are those that most C++ runs draw. 9 right runs of 10 are enough, for every language, and a wrong run never counts for speed.
**Odin** is about level with C++ (0.96 of its pictures per second on `ffe2c77`). **FTLC** takes 1.1 to 1.2 times the cycles of C++ on three flights, two places still wrong. **Rattle** 1.4 to 2.3 times the processor time, its build takes 30 minutes. **Blood** draws 13 kinds of places right, 78 of 78 pictures, at 1.3 times the cycles, and joins next. Odin and Rattle draw the same wrong pixels at the caves and at Birch wood: one fault in what they share.
**By hand for one language, good for all:** rock as written for Blood is in C++ too (`e7d38767`): 250 of 250 flights equal in every bit, 23 to 27% fewer cycles at Rock island.
**Cost:** 60 to 76 dollars an hour for up to 400 VMs. The round on `ffe2c77` cost 91.
**Weak point:** the program that starts the VMs runs on a laptop. If it sleeps, checks and rounds stop.
**Next:** the full pace again, scores for all five languages, a check in 10 minutes.

**Stopped, by the user's new order.** Runs by itself: the page's deployment, the hourly flight, the dashboard, the gallery. `tools/pair` is off until it has a VM of its own.

- Menu trips without the old stop-and-go route: branch `t3/controls-and-travel-in-the-live-game`. Missing: one trip flew through the moon Cinder, a dead stop in open space when a plan comes late twice, removal of the old route.
- On `main`: at Bell city a player flying by hand goes from 242 to 45 m/s in one step. Dropping onto a deck at Rim city is not tested.
- The dashboard's line about the renderer must be pointed to the new version when players move to it, see [metrics](../contracts/metrics.md).
- The builder VM ends on 6 January and the VM of the hourly flights on 29 January, unless they are extended.
