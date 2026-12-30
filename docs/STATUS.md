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

**One topic, widened by the user on 31 December: every kind of land, on every world, by one set of laws, and towns that follow their land.** The work list with the state of each kind: [`KINDS.md`](../planets/KINDS.md). Points chosen by chance judge it from now on, not chosen views.
**For all players from 00:00 UTC:** the first land made in nature's order, 524 km wide, with two places in the menu, Snow range and Long beach. It was the proof. No more work that helps only there.
**On main for 01:00 UTC:** snow slopes without rows of dark dashes; streams narrower than a pixel give only their share of colour; river stones lie as a river lays them; borders between rocks wind and mix; waves break with the energy of the open sea; lakes and trees of the new land are there for the feet too.
**Cost:** the new land is 58% dearer over 24 views, because forest and beach stand where bare hills and open sea were. 160 views from points chosen by chance drew without a crash.
**Pelagos, targets in UTC:** all of it at 1.9 km through all laws at 04:00, at 960 m at 09:00, all land at 240 m in the evening, live continent by continent, because only the sea hides a border. Before that, steps that act on the whole globe at once: plant cover, rock and soil colours, snow, sand, beaches.
**Other worlds, not paused any more:** Vesper's lava flows, Aurelia's bands and storms, Glacia's ice between the cracks, Cinder's craters. Each comes when it is better at points chosen by chance, first ones from 02:00.
**Size:** with a version only a coarse globe, all worlds under 2 GB. Finer land comes as tiles from a shared store, see [ready tiles](../contracts/ready-tiles.md).
**Towns:** one rule seats all 51. First Rim city, Tropic harbour town, Sledge town.
**Clouds:** weather simulated for the whole planet and single heaps in cells of 120 m look right from 4 km up; from near the large ones are still like clay, and the picture costs 20% more. Not in the game yet.
**Known faults:** far woods are grey smudges on snow; sand ends in a white saw edge; grass near the eye differs from grass far away; far cliffs like wax; a dark blue line at the foot of the long wall at the Pass town.
**Must not get worse:** the Fjord, Canyon rim as a whole, the lagoon at Palm island, pack ice near the ground, the first dune at Dune field.

## Platform

**One topic: the benchmark,** on the live game's own code, in five languages. Engine has our own version of the game, its deployment and its drawing VMs.
**New rule since 22:10 UTC:** every version flies all 250 flights before players get it, and the round follows the version that players have, see [release](../contracts/release.md). First version checked: `ffe2c77`, 250 of 250 without a crash at 22:57 UTC. The check took 45 minutes, the goal is 10; it has not run without a hand yet.
**Found by it:** `8218b7c` ended itself over the dunes in three flights, the drawing threads had too little stack. Repaired in `3a8738f`, in place before any player got that version.
**Last full comparison,** code `8218b7c`, 22:25 UTC: right pictures in 246 flights for C++, 158 for Odin, 43 for FTLC. On the 42 flights they share: C++ 3.36, Odin 3.11, FTLC 1.49 pictures per second.
**The round now,** `dd1b0e6`, C++ only: about 30 flights do not repeat, it lacks the repair of the trees. `ffe2c77` has it and is next.
**FTLC:** 13 to 22% less processor time on two flights (`bfe3222`), and the main cause of its wrong pictures repaired (`52c53a8`). It does not build on `ffe2c77` yet. **Rattle** is on main for all towns, without a score. **Blood** has no whole program.
**g++ and clang draw different grass** from the same line of the game, so part of the wrong pictures is no fault of Odin or Rattle. The line is being searched.
**Speed of the queue:** 130 to 155 good runs a minute with 390 VMs, about 78 dollars an hour. New VMs need 6 to 9 minutes to load their disk, so VMs now stay from one version to the next. Many VMs vanish, 322 in two hours, reason not known.
**Beside the game:** its VMs lost 0.9% of their time to others at 22:01 UTC, 2.2% before the benchmark grew.
**Weak point:** the program that starts the VMs runs on a laptop. If it sleeps, checks and rounds stop.
**Next:** a check without a hand in 10 minutes, then all languages on `ffe2c77`.

**Stopped, by the user's new order.** Runs by itself: the page's deployment, the hourly flight, the dashboard, the gallery. `tools/pair` is off until it has a VM of its own.

- Menu trips without the old stop-and-go route: branch `t3/controls-and-travel-in-the-live-game`. Missing: one trip flew through the moon Cinder, a dead stop in open space when a plan comes late twice, removal of the old route.
- On `main`: at Bell city a player flying by hand goes from 242 to 45 m/s in one step. Dropping onto a deck at Rim city is not tested.
- The dashboard's line about the renderer must be pointed to the new version when players move to it, see [metrics](../contracts/metrics.md).
- The builder VM ends on 6 January and the VM of the hourly flights on 29 January, unless they are extended.
