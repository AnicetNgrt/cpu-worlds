# Status

At most 60 lines. Each agent edits only its own section: what is live, the numbers, what failed, what is next.

## Engine

**One topic:** pictures per second, as the player on the link sees them. Only changes count that give at least 1.5 times as many for the whole picture, over all places of a kind, looking as good in motion.
**Live for all players since 04:11 UTC on 31 December:** `8385d008`, on 12 drawing VMs with 16 cores near the gateway: brighter nights on Vesper, stars, old ground of Glacia. 1.00 of the cycles of `076e861c`, the way back, with 13 VMs.
**Bad visit, 04:05 to 04:11:** a player got 0.2 to 1.7 pictures per second and waited up to 10.7 s. After 100 quiet minutes the VMs read the towns from their disks, and three VMs were moved away meanwhile. Now in work, before any new version opens: memory settings that keep the towns in memory (20 minutes with three players, nothing written to disk), a test player that keeps the VMs warm, and never fewer than 12 VMs on the way back.
**Several players at once** get too little: with three, 38% of the time of all VMs is a VM waiting inside a strip for pieces of another one. A second VM for the last missing strip makes arrivals of one player 3 to 5 times faster (Canyon rim 0.9 to 2.4, then 6.3 to 7.9), but with three it is not proven better yet.
**Next version, about 05:00 UTC:** Gorge's first picture without 480 ms in which one thread worked alone, towns stay in memory, ropes and ships drawn faster. It opens only when a visit after quiet hours is good.
**Shared haze: not for players, it comes off main.** It saves 21 to 28% at 10 and 200 km, but clouds seen from 12 km get fine stripes. It returns when they are as smooth as before.
**In test: several pictures at once.** 27,067 pictures in a row are right, with VMs frozen on purpose. Still to cure: players who stay wait up to 1.9 s when another one lands.
**Yes, being built: towns from small bricks.** Whole picture against main, day and night: Rim city 4.6 and 3.0, Hanging city 2.8 and 3.4, Ocean capital 2.0 to 2.3 and 2.5, Wheel city 2.5 and 2.2, Gorge city 2.1 and 2.0. Missing: closed walls where one solid stands in another, sunlight thrown back by walls, whole towns made ahead. Hanging city first, because its ground stands still.
**Yes, being built: ground from ready tiles** ([`ready-tiles.md`](../contracts/ready-tiles.md)). Cycles: Dunes 1.9, Canyon rim 1.6, Birch wood 1.3, Waterfall 1.1, middle 1.4. Missing: the volcano's lava, wrong colours at two places. The tiles are made ahead by background VMs, for the whole globe. Together with the far forest, seven views in flight: middle 1.7, lowest 1.45; near leaves another 1.2 at eye height. The snow valley still has the wrong colours.
**Yes, being built: ice from ready tiles,** 1.7 while flying; the first picture at a new place is still slower than today. **Stopped: open sea from tiles,** the sea is only 14 to 17% of a picture.
**In work:** people in towns for a fifth of the cost, light worked out once in the world, clouds with a new reader, arriving anywhere without a wait, the running world on VMs of our own so that nothing depends on the old ones. Its gas giant keeps its belts and colours for 6 hours, the weather of the other worlds is healthy after 3 days.
**Cost of one 1920 x 1080 picture,** one VM with 16 cores, all 101 views, main at `11314d9`, CPU-seconds: worst 64 (Gorge city by day), then Moon capital 60, Ark 57, Rock island 52, Wheel city 52, Cave foundry 50; middle 15; cheapest 2. The goal is 6 everywhere, then 4, then 2. Rock island is 1.2 to 1.4 times faster since (`e7d38767`).
**Stopped, with nothing on main:** towns 16 pixels at a time (1.10), another order of the program's code in memory (nothing), light kept on town walls by each VM (1.18), a predicted camera, a quarter of the points drawn (stripes and flicker), ground kept in patches, triangles for towns, smaller tile shapes and huge memory pages (1 to 5%).
**The same picture in every language:** C++ no longer guesses at numbers that grow too large, and no compiler works out a sine by itself. 180 of 180 pictures equal Odin's, before 32 of 90; the Gulf's snow lies a little differently. It costs nothing.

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
**Every version flies all 250 flights before players get it,** and the round follows the version that players have by itself, see [release](../contracts/release.md). An answer takes 20 to 24 minutes, the goal is 10.
**Live since 04:11 UTC, `8385d008`:** 250 of 250, no crash. **Next, `9d37f0dd`, about 06:05 UTC:** 250 of 250, no crash, cost 0.98. The most changed picture of every flight was looked at: rings, Glacia's air, waterfalls and the harbours are as wanted, the black squares in Pass town are gone. Worse in two towns, Cave foundry (brown film) and Ocean capital (flat white); a repair is in test. Aurelia costs 1.6 on two flights, being measured again on one VM.
**The check of `9d37f0dd` took 23 minutes,** the goal is 10. The one before stood still for 20: C++ compiled from nothing, then the queue failed at flights without a town (`1bb28599`).
**The round is on `8385d008`** with 250 new flights since 04:14 UTC: 3,043 runs done, 14,190 wait. It starts again when `9d37f0dd` opens; all its languages are built.
**The processor changes the numbers:** the same program needs 1.11 times the cycles on family 26 model 68 as on model 2 (middle of 994 flights), and 1.5 times on family 25. The page's scores are not touched: each language flies beside C++ on the same VM, all 8,232 pairs were checked. The check will count instructions instead, because cycles also grow on busy hosts.
**Right pictures** are those that most C++ runs draw. 9 right runs of 10 are enough, for every language, and a wrong run never counts for speed. In C++ 1 of 2,459 runs is wrong.
**Speed against C++,** pairs on one VM, all rounds kept: Odin 0.95, Blood 0.81, FTLC 0.62, Rattle 0.51.
**Wrong pictures, causes found:** two in the C++ build (`34f9d6a7`), one in Odin (`e20bb691`, 150 test pictures equal), three in FTLC (`b5e6d823`, `8ec90489`). Still wrong in FTLC: Moon capital, Hamlet. C++ itself is unsteady at seven flights, mostly shores with trees; `97568c16` in the next version should cure most.
**Rattle** runs 1.93 times the instructions of C++ for the same picture; fewer of them is the way, not another order of the code.
**Pace:** 140 runs a minute at 04:00 UTC, 37 at 05:15, 57 at 05:27. A search for VMs by another area took the hosts away, and a new rule of ours sent too many VMs back (`933ec42c`). 537 runs since 05:00 have to fly again.
**Cost:** 80 dollars an hour for 400 VMs; 101 so far for this round, 141 for the one on `076e861c`. 54 dead VMs were deleted at 05:27 UTC; the starter did not see them, repair in work.
**Weak point:** the program that starts the VMs runs on a laptop. If it sleeps, checks and rounds stop.
**Next:** FTLC's pictures; towns ready faster; ground from ready tiles in the benchmark, tested: 3 times fewer cycles on one flight, the same pictures.

**Stopped, by the user's new order.** Runs by itself: the page's deployment, the hourly flight, the dashboard, the gallery. `tools/pair` is off until it has a VM of its own.

- Menu trips without the old stop-and-go route: branch `t3/controls-and-travel-in-the-live-game`. Missing: one trip flew through the moon Cinder, a dead stop in open space when a plan comes late twice, removal of the old route.
- On `main`: at Bell city a player flying by hand goes from 242 to 45 m/s in one step. Dropping onto a deck at Rim city is not tested.
- The dashboard's line about the renderer must be pointed to the new version when players move to it, see [metrics](../contracts/metrics.md).
- The builder VM ends on 6 January and the VM of the hourly flights on 29 January, unless they are extended.
