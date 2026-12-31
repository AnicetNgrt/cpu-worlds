# Status

At most 60 lines. Each agent edits only its own section: what is live, the numbers, what failed, what is next.

## Engine

**One topic:** pictures per second, as the player on the link sees them. Only changes count that give at least 1.5 times as many for the whole picture, over all places of a kind, looking as good in motion.
**Live for all players since 23:00 UTC on 30 December:** our own version, now `ffe2c77`, on 16 drawing VMs with 16 cores near the gateway. The version before stands ready, going back works by itself or with one command, the old game is still there.
**One version every hour** from main: build at the half hour, players get it at about the full hour. Four checks: maps and program in place, 250 flights without a crash, ten places against the version before on the same VMs, a player keeps the place through the move.
**Pictures per second,** one test player, version before (`dd1b0e6`) and `ffe2c77` on the same 8 VMs: ten places together 37.5 and 43.4. Cloud ring 9.2 and 12.9, Waterfall 5.8 and 7.0, Birch wood 1.5 and 3.6, Moon capital 1.8 and 3.2, Wheel city 1.3 and 2.2. With 10 to 15 VMs and a free line: Dune field 9.7, Garden town 5.1, Birch wood 4.0, Gorge city 2.2. Real players had 2 to 5.6 before that.
**Repaired:** drawing threads had 3 MB of stack left, now 64 (`3a8738f`). The gateway sent the same weather to 49 VMs, 105 of its 128 MB/s; another VM hands it on now, 7 MB/s are left.
**Yes, being built: ground from ready tiles** ([`ready-tiles.md`](../contracts/ready-tiles.md)). The land is drawn as a grid, the sun swept over each tile once. Whole picture 2.25 times cheaper on dunes and canyon rim, 2.0 at the waterfall, 1.4 in the birch wood, in cycles, tiles already made. Missing: walls and water edges look worse, tiles must be made ahead on background VMs.
**Yes, being built: towns from small bricks.** Whole picture in seconds: Rim city 7.0 times faster, Moon capital 6.0, Gorge city 2.9, Ocean capital 2.3, nearly the same picture. These numbers are kinder than the final ones: sun in one position, moving things frozen, only what a few pictures saw. Missing: whole towns and their size, night, Wheel city.
**In test: several pictures at once,** each by a group of VMs: 13 and 17 pictures per second over dunes with 10 VMs, against 8 and 9 with all on one picture. The comparison with today's way is running. The way from the gateway to the page carries 30 per second for six players.
**On main for the next version:** 29 to 30 per second also at 150 ms each way, 21 before, with recorded pictures (`4518694e`), 14 to 22% fewer bytes at the same quality (`29cfa6fa`), coding 12 to 8 ms (`d9331b95`), flight in fixed steps (`5c6e760d`).
**Soon:** haze and clouds from the air, middle 1.5 times fewer instructions for the whole picture over nature on Pelagos, looks the same. Four more bets answer tonight: light worked out once in the world, the picture in waves, plants from ready pieces, triangles for what each pixel sees.
**Cost of one 1920 x 1080 picture,** one VM with 16 cores, all 101 views, main at `11314d9`, CPU-seconds: worst 64 (Gorge city by day), then Moon capital 60, Ark 57, Rock island 52, Wheel city 52, Cave foundry 50; middle 15; cheapest 2. The goal is 6 everywhere, then 4, then 2.
**Stopped, with nothing on main:** light kept on the walls of towns by each drawing VM (1.18 in the middle of 14 views; branch `t3/engine-city-light-computed-once-kept-on`), a predicted camera (the view jumps back when a key is released), a quarter of the points drawn (space 1.57 to 1.69, but stripes and flicker; nature and towns under 1.5). Ground kept in patches (branch `t3/engine-ground-shores-and-water-surface`, for Planets), plants (at most 1.14 times), triangles for towns, smaller tile shapes and huge memory pages (1 to 5%).
**Left out: an even step on thin lines** (branch `t3/thin-line-even-step`): 60 to 100 ms less delay at 30 and 60 Mbit/s, but 1 to 3 pictures per second fewer.
**The scene compiles in 23 parts** side by side: after a change in the scene a full build takes 118 to 159 s on 16 cores, before 328 to 372 s. From an empty folder it is not faster, the towns fill all processors. All 101 views have the same bytes as before.

## Planets

**One topic, widened by the user on 31 December: every kind of land, on every world, by one set of laws, and towns that follow their land.** The work list with the state of each kind: [`KINDS.md`](../planets/KINDS.md). Points chosen by chance judge it, not chosen views.
**The number:** of 200 random points over five worlds 13.5 look natural (7%), counted blind on the version of 23:00 UTC; judges recognised 30 of 30 photographs. Most common faults: clouds like smoke, drawn lines, smears, repeats. Next count: the 02:00 version.
**For all players since 00:33 UTC:** the first land made in nature's order, 524 km wide, with Snow range and Long beach in the menu, and wind ripples on its sand.
**On main for the next versions:** new coasts and islands for all of Pelagos; snow with ribs and patches and no square blocks; no white rim where sand ends; feet and picture agree at the border of old and new land; trees stop walkers; the haze no longer stops the drawing. 54 random views and 8 fixed ones drew without a crash.
**Pelagos, targets in UTC:** all of it at 1.9 km through all laws at 04:00, at 960 m at 09:00, all land at 240 m in the evening, live continent by continent. Rivers run over the whole globe at 7.7 km in one go: 99% of the water reaches the sea. Two VMs give the same bytes.
**Other worlds:** Vesper's lava flows, Aurelia's bands, Glacia's ice, Cinder's craters: first ones from 02:00, each when better at random points.
**Size:** with a version only a coarse globe, all worlds under 2 GB. Finer land comes as tiles from a shared store, see [ready tiles](../contracts/ready-tiles.md).
**Towns:** a check walks through all 51: everybody arrives, nobody falls through, 6 of 1,020 stretches are stuck. Worst: people and floors of Rim city and Walk town stand 59 to 122 m from their buildings; repair is running. Then nights on Vesper, Aurelia and Glacia, which are too bright.
**Clouds:** a globe of weather in cells of 15 km for the view from space is made and goes to Engine; seen from near the large ones are still like clay. Not in the game yet.
**Known faults:** far woods are grey smudges on snow; even stripes over whole snow slopes; valleys in straight legs on plateaus; far cliffs like wax; Lava bridge has no lava lake.
**Must not get worse:** the Fjord, Canyon rim as a whole, the lagoon at Palm island, pack ice near the ground, Dune field, Snow range from afar.

## Platform

**One topic: the benchmark,** on the live game's own code, in five languages. Engine has our own version of the game, its deployment and its drawing VMs.
**Every version flies all 250 flights before players get it,** and the round follows the version that players have, see [release](../contracts/release.md). A no: the same flight dies on two VMs, or two flights crash.
**It works:** `70fe53b` got a no at 23:57 UTC, two crashes in 241 flights, from the new haze. `317aedf`, the same without that haze, passed 250 of 250 without a hand, in 18 minutes; the goal is 10, building alone takes 5.6. `a9a0bfd`, with the haze repaired, is being flown since 00:02 UTC, with 50 more flights of each of the two that crashed.
**The round on the live version,** `ffe2c77`, at 00:01 UTC, 31 December: C++ has a score in 188 of 250 flights, Odin in 119. In the 116 that both have on this version, Odin reaches 0.96 of the pictures per second of C++ (middle).
**C++ does not always draw the same:** 129 of 3,844 runs on `ffe2c77` (3.4%), in 109 of 250 flights, differ at least in the last bit from the pictures that most runs agree on. The 1.6% said before was wrong, the comparison missed half of them. No processor model is the cause. A fault of the game, being searched. Until now one such run took the score away; soon 9 right runs of 10 are enough, for every language, and a wrong run never counts for speed.
**`317aedf` is cheaper than `ffe2c77`:** 10% fewer processor cycles over all 250 flights in C++, one flight each against the middle of the round.
**FTLC** has old scores only, 32 flights. It does not build on `317aedf`: one file is read under two paths. On its own VM 5 of 6 tested flights are equal to C++ in every bit, at 1.16 to 1.72 times the processor time.
**Rattle** builds for all towns, 2.2 to 2.4 times the processor time of C++, no score yet. **Blood** compiles and links the whole game, first picture next.
**By hand for one language, good for all:** rock and ropes written for Blood draw Rock island in 1.05 instead of 2.12 s a picture, with right pictures. The same in C++ is being compared over 250 flights.
**Speed of the queue:** up to 394 VMs and 150 runs a minute, 68 to 80 dollars an hour; the round on `ffe2c77` has cost 76 dollars.
**Weak point:** the program that starts the VMs runs on a laptop. If it sleeps, checks and rounds stop.
**Next:** scores for all five languages on the next version, then a check in 10 minutes.

**Stopped, by the user's new order.** Runs by itself: the page's deployment, the hourly flight, the dashboard, the gallery. `tools/pair` is off until it has a VM of its own.

- Menu trips without the old stop-and-go route: branch `t3/controls-and-travel-in-the-live-game`. Missing: one trip flew through the moon Cinder, a dead stop in open space when a plan comes late twice, removal of the old route.
- On `main`: at Bell city a player flying by hand goes from 242 to 45 m/s in one step. Dropping onto a deck at Rim city is not tested.
- The dashboard's line about the renderer must be pointed to the new version when players move to it, see [metrics](../contracts/metrics.md).
- The builder VM ends on 6 January and the VM of the hourly flights on 29 January, unless they are extended.
