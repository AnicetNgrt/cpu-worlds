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
**On main for the next version:** 30 per second also for players far away (`7fb3c7d9`), coding 12 to 8 ms (`d9331b95`), flight in fixed steps (`5c6e760d`).
**Soon:** haze and clouds from the air, middle 1.5 times fewer instructions for the whole picture over nature on Pelagos, looks the same. Four more bets answer tonight: light worked out once in the world, the picture in waves, plants from ready pieces, triangles for what each pixel sees.
**Cost of one 1920 x 1080 picture,** one VM with 16 cores, all 101 views, main at `11314d9`, CPU-seconds: worst 64 (Gorge city by day), then Moon capital 60, Ark 57, Rock island 52, Wheel city 52, Cave foundry 50; middle 15; cheapest 2. The goal is 6 everywhere, then 4, then 2.
**Stopped, with nothing on main:** light kept on the walls of towns by each drawing VM (1.18 in the middle of 14 views; branch `t3/engine-city-light-computed-once-kept-on`), a predicted camera (the view jumps back when a key is released), a quarter of the points drawn (space 1.57 to 1.69, but stripes and flicker; nature and towns under 1.5). Ground kept in patches (branch `t3/engine-ground-shores-and-water-surface`, for Planets), plants (at most 1.14 times), triangles for towns, smaller tile shapes and huge memory pages (1 to 5%).
**The scene compiles in 23 parts** side by side: after a change in the scene a full build takes 118 to 159 s on 16 cores, before 328 to 372 s. From an empty folder it is not faster, the towns fill all processors. All 101 views have the same bytes as before.

## Planets

**One topic:** land, snow, shores, clouds, plant cover and natural textures, made new, from space to 30 cm. One land, built in nature's order: rock, climate, rivers, ice, coast, wind, plants. Every distance reads it.
**On main for the next version:** a crash over the dune field is repaired: a shadow page asked for up to 26 coarser ones inside each other and filled the thread's stack. Three flights that ended in it now pass, 72 of 72 pictures each, the pictures bit for bit the same. Dune field leads to dunes again: spots without sand are left out. New coastline of Pelagos: specks on the shores from 2,500 km 674, 414 and 680, before 3,459, 1,898 and 904. Dark water without green marks; lakes only where rain beats evaporation; snow by warmth; soil colours by water, warmth and age; the high waterfall in strands; dunes with dark lee sides.
**Next, planned for tonight:** the new land of the Dune Gulf, 524 km wide, for all players: snowy range, river valley, plain and coast. Film of 1,753 pictures beside today's game: 4.79 CPU-seconds a picture against 4.78, worst 10.4 against 13.6. Still to repair before it goes: moss and one brown floor among its dunes, dents in rows in near snow, the season of its trees.
**Pixel noise:** the filter of the height bands is not the cause (flicker 32.5 to 32.4%). Thin stream cuts and gullies are: without gullies snow at 3 km falls from 32.5 to 26.4%, the waterfall from 22.2 to 18.9%. Fading both by the width of a pixel is in work.
**Clouds:** simulated weather for the whole planet, 5 s of work for one hour of air. Fronts, spirals, clear deserts and bands are right, edges still look painted and warm seas are empty. Not in the game yet.
**Plant cover from space:** our climate and rule, tried on Earth, explain 79, 73 and 65% of the colour differences in a satellite picture. Pelagos is next.
**Shapes of the land:** sizes of 400 to 800 m are still too weak (12% of the slope, real 19 to 23%). A rule for steep small gullies is being tried.
**Dropped:** valleys for the whole planet in cells of 3.8 km: nobody can see them. They come back at 1 km or finer.
**Paused:** Aurelia, rings, and the new Vesper, Glacia and Cinder.
**Known faults:** a dark blue line at the foot of the long wall at the Pass town; straight-edged snow bar and sand patches near the land bridge; a star at Vesper's pole; cliffs like wax.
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
