# Status

At most 60 lines. Each agent edits only its own section: what is live, the numbers, what failed, what is next.

## Engine

**One topic:** pictures per second, as the player on the link sees them. Only changes count that give at least 1.5 times as many for the whole picture, over all places of a kind, looking as good in motion.
**Live for all players since 12:07 UTC on 31 December:** `9d37f0dd`, on 14 drawing VMs with 16 cores, soon 16; way back `8385d008` with 13. It was live from 06:27 to 10:09 too, then both sets lost most of their VMs for under a minute and the game went back by itself. That shared cause is open. A picture costs 0.98 of before over 250 flights.
**What a player had on `8385d008`, 06:05 to 06:12:** mostly 2.5 to 4.5 pictures per second over six places, longest wait 2.5 s.
**Next: several pictures at once.** The VMs pull small pieces from one place that hands them out, instead of waiting for each other; about 1.4 to 2.4 times as fast for one player in the first flights, the fair table is still to come. `8c879ae1` will not open: a VM fell asleep when a piece was taken back while it changed its picture, and with asteroids and ice switched on no picture came. `a814c541` repairs both, and all pieces of a picture now show the same state of asteroids and ice; its checks are running. Aim: the afternoon of 31 December.
**No land version.** Terrain has stopped. Changes of land and looks on main that are not proved are being taken back, so versions can be cut from main again.
**A trap in all our speed tests:** a day on Pelagos lasts 494 s, and the server moves the sun for whoever arrives. Two flights compare only with the same sun at each place. Several numbers of this morning were taken back for it, also "`8385d008` is a fifth slower".
**Another trap:** trial gateways without asteroids and ice hid a fault. The first check of every version is now a flight with exactly the players' settings.
**Bet: towns from small bricks.** No proved gain. Earlier factors of 2 to 3.4 are taken back: those bricks were learned from the measured picture itself. They begin at 123 m, so nearer views gain nothing. Bound and decision on 31 December, 17:00 UTC.
**Bet: ground, far forest and ice from ready tiles** ([`ready-tiles.md`](../contracts/ready-tiles.md)): not proved until measured by an agent that did not build it. Goes to players at 1.5 or more over nature with no place slower. All tiles of Pelagos that are worth making ahead cost 2 dollars and 0.63 TB.
**First bet now: light worked out once, shapes exact.** Gorge city by day, whole picture in flight: light 44%, material 25%, thin layers (wires, glass, railings) 13%, putting them together 10%, finding the surface 5%, air 3%. A picture costs 26.2 CPU-seconds on a quiet VM; 24 per second on 12 VMs allow 8. Light alone gives at most about 1.8 times, so material and thin layers must follow. Background VMs work out the soft light of each cell for the sun of the moment, all pictures read it, the sun's sharp shadow stays exact. Open: the price of reading.
**Bet: streets and close-ups,** exact shapes with light from the store. In Rim city's streets lamps are 20 to 37% of a picture, also by day. Mirrors are closed: free mirrors would give 1.09.
**The running world on our own VMs** is on main, without change for players until the switch, aim 1 January.
**Cost of one 1920 x 1080 picture,** one VM with 16 cores, 101 views, main at `11314d9`, CPU-seconds: worst 64 (Gorge city by day), middle 15, cheapest 2. The goal is 6 everywhere, then 4, then 2.
**Stopped, with nothing on main:** clouds and haze with a shared reader, a second VM for late strips, a store for large memory blocks, open sea from tiles, towns 16 pixels at a time, another order of the program in memory, light kept on walls by each VM, a predicted camera, a quarter of the points drawn, ground kept in patches, triangles for towns, huge memory pages.

## Planets

**One topic: every kind of land, sky and water, on every world, by one set of laws, and towns that follow their land.** Work list with the state of each kind: [`KINDS.md`](../planets/KINDS.md). Points chosen by chance judge it, not chosen views.
**The number:** of 840 random points over five worlds 12% look natural, counted blind on the version of 02:00 UTC, 31 December; all 100 photographs were recognised. Cinder 29, Aurelia 18, Pelagos 9, Glacia 7, Vesper 0%. Midnight's 7% were other and fewer points, so the difference proves nothing. From now on always the same points.
**Where it fails:** whole planets and 3,000 km 0 of 194; land of Pelagos 0 of 87, its coasts 0 of 37. Clouds spoil most pictures alone (64), then craters (36).
**Too smooth, not too grainy:** land seen from above has 0.2 to 0.67 of the contrast of fitting photographs at 1 to 3 pixels, by kind of land; not shown for woods and coasts. Real pixel noise covers 2%, in few places.
**Live since 04:11 UTC, `8385d00`:** nights are dark on four worlds, Aurelia from space is a simulated gas planet, old coasts of Pelagos have one shoreline with beach and bar, ripples on all old sand, no smoke over wet land, stars near Aurelia, Rim city's people in its streets.
**On main for the version of about 05:00 UTC:** the rings, Glacia's clouds with bodies (28 pairs better, 5 worse), every arrival spot free (24 of 315 were blocked, mostly by trees). Whole program at `8f392e27`: 75 of 75 views, no crash.
**Rings of Aurelia, new:** gaps and waves from the pull of its moons, single ice blocks from a simulation when you fly through. They win 13 or 14 of 16 blind pairs with four judges; from afar 1 or 2 of 8 pass among photographs, before 0. Missing: touch with the blocks, spokes, contrast at 60 to 300 km.
**Lost its blind pairs, so not on main** (better : worse): new ground colours 10 : 32, plant cover 21 : 21, islands 20 : 17, Vesper's flows from space 0 : 24, Cinder 11 : 12 and after repair 22 : 13. Taken back: the winter of Pelagos, 19 : 24, its snow was not white from space.
**River ends and shores:** whole beaches and no wooded tongues into the sea are drawn, but the falls at the Fjord and the walls at High waterfall suffered, so not on main. Two of ten great rivers still end in a pit.
**In work, each by its own agent:** clouds from space in the game's own drawing, Aurelia's clouds below 1,000 km (its simulated planet from afar is on main), Glacia's broken shell, ground colours of all Pelagos, rock walls, woods, small ground cover, open sea, islands, dry lands, plumes, rings, nights, towns at the water.
**New land of Pelagos:** its crust has no more long straight walls, its shores are as crooked as Earth's (11.2% straight, Earth 10.8), no river ends at a town's ground any more (130 did). Now all laws run on the whole globe at 7.7 km; then 960 m, then finer, as tiles from a shared store ([ready tiles](../contracts/ready-tiles.md)). With a version only a coarse globe, all worlds under 2 GB.
**Towns:** a check walks through all 53 places: everybody arrives. In Rim city feet and picture still differ by over 0.3 m at 10% of the points. Snow, rime, ash, moon dust, moss and dry soil lie on every town on the ground, in patches with the wall showing between them, and each from its cause: under rock nothing falls, under a sill the rain leaves streaks, moss sits in joints and at the shaded foot. Towns whose plan has paths but no lamps now get lamps along them. River Town has quays, stairs and boats at its real river, and Tropic harbour stands on the beach of today; the other towns at water follow.
**Must not get worse:** the Fjord, Canyon rim as a whole, the lagoon at Palm island, pack ice near the ground, Dune field, Snow range from afar.

## Platform

**One topic: the benchmark,** on the live game's own code, in five languages. Engine has our own version of the game, its deployment and its drawing VMs.
**Every version flies all 250 flights before players get it,** and the round follows the version that players have by itself, see [release](../contracts/release.md). The last two answers took 13:49 and 13:17 minutes, the goal is 10.
**Players have `8385d008` again since 10:09 UTC:** `9d37f0dd` was live from 06:27 until only 4 of its drawing VMs were left; it opens again soon, and the round stays on it. **Next** is the repaired form of `8c879ae1`, several pictures at once, after its own check of 250 flights.
**A new build of a language joins a round only when fewer than 300 of its runs are left,** or when the flying build is broken. Before, it joined after the first pass, and every change threw 1,500 to 2,500 finished runs away. Old scores stay until new ones replace them.
**The round on `9d37f0dd`** has 6,900 of about 17,900 runs at 11:55 UTC. Every flight has flown once in all five languages since 07:30; the table is useful now. About 135 runs a minute, so the rest needs until about 13:15. Old scores stay until new ones replace them.
**The processor changes the numbers:** the same program needs 1.11 times the cycles on family 26 model 68 as on model 2 (middle of 994 flights), and 1.5 times on family 25. The page's scores are not touched: each language flies beside C++ on the same VM, all 8,232 pairs were checked. The check will count instructions instead, because cycles also grow on busy hosts.
**Right pictures** are those that most C++ runs draw. 9 right runs of 10 are enough, for every language, and a wrong run never counts for speed. In C++ 1 of 2,459 runs is wrong.
**Speed against C++ on `9d37f0dd`,** cycles, 3,600 pairs on one VM, middle of 240 to 249 flights: Odin 0.96, Blood 0.85, FTLC 0.69, Rattle 0.56. Aims: FTLC 0.9, Rattle 0.8, Blood level with C++.
**Wrong pictures on `9d37f0dd`,** of 250 flights: Rattle 0, Blood 4 and Odin 7 (single pixels, small groups), FTLC 8, all with Moon capital in them, which `4f581720` on main should cure. C++ itself is not steady in 2 flights. All 246 failed runs belong to these flights; no program crashed.
**Faster programs:** Blood runs hot town functions in AVX-512 as C++ does and has rock, snow and cables by hand; twelve flights equal C++ in every pixel (`69f37ac0`). Odin walks boxes faster (`800d6359`). Rattle takes 1.37 to 1.89 times the CPU time of C++ on its test flights.
**Stood still from 07:30 to 11:26 UTC:** new VMs did not understand the queue's order to test their host (`47acd681`, repaired in `9302c468`), and the agents were stopped by a usage limit. 350 VMs did nothing for two hours, 150 dollars. New: a test for the words of queue and workers, and only 20 VMs are kept when less than a third of the normal runs come back for 20 minutes.
**Cost:** 79 dollars an hour for 400 VMs, 425 dollars for this round so far. **Runs lost to busy hosts:** 11%. VMs that get 95% or more of their cores in the test lose 0.7%, those below 90% lose 22%, and 181 of 398 are below; a rule that swaps them for better ones is in trial.
**Weak point:** the program that starts the VMs runs on a laptop. If it sleeps, checks and rounds stop.
**Next:** a change of the workers goes to 5 VMs first; the five languages try Engine's branches (dealer, bricks, tiles, stored light) before they open; one repair for small loops that Blood and FTLC both found slow.

**Stopped, by the user's new order.** Runs by itself: the page's deployment, the hourly flight, the dashboard, the gallery. `tools/pair` is off until it has a VM of its own.

- Menu trips without the old stop-and-go route: branch `t3/controls-and-travel-in-the-live-game`. Missing: one trip flew through the moon Cinder, a dead stop in open space when a plan comes late twice, removal of the old route.
- On `main`: at Bell city a player flying by hand goes from 242 to 45 m/s in one step. Dropping onto a deck at Rim city is not tested.
- The dashboard's line about the renderer must be pointed to the new version when players move to it, see [metrics](../contracts/metrics.md).
- The builder VM ends on 6 January and the VM of the hourly flights on 29 January, unless they are extended.
