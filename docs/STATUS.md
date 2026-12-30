# Status

At most 60 lines. Each agent edits only its own section: what is live, the numbers, what failed, what is next.

## Engine

**One topic since 20:00 CET on 30 December:** pictures per second, as the player on the link sees them. Only changes count that give at least 1.5 times as many for the whole picture, over all places of a kind, looking as good in motion.
**Live for players:** the old renderer 0.76.112. Our own version `dd1b0e6` is open since 22:15 CET for the next two players who come, everybody after them gets the old game. One player came: a little over 2 minutes, 1.3 to 4 pictures per second, first picture after 5.6 s, left by themselves.
**Pictures per second, one test player, ten places:** ours 2.20 in the middle on 8 VMs with 16 cores, the live game 1.50 on 19 VMs with 8 cores (one short robot flight). Waterfall 7.97 against 2.43, Birch wood 5.47 against 0.29, Gorge city 1.67 against 3.14. Six players in heavy towns are slow on both: 0.27 to 0.6 each on ours, 0 to 0.66 on the live game.
**The version for everybody** is `8218b7c`, chosen with Planets. It draws on 8 test VMs since 22:47 CET. In the first flight it was slower than `dd1b0e6` in 10 of 11 places, with VMs that mostly waited; the reason is being looked for, and no player gets it before that is repaired. It needs 20 drawing VMs.
**Main bet, not in the game:** drawing VMs that never wait. Seven VMs together give one player no more pictures of the dunes than about two such VMs could, because only one picture is under way at a time and each VM prepares again (8 shares of the dunes cost 1.68 times the whole). New: few VMs for each picture and several pictures at once. One VM alone went from 0.8 to 1.7 pictures per second in dear views of the dunes. Several VMs are the next test.
**Haze and clouds** from the air and from space: 1.59 times fewer instructions for the picture; still rings over the sea and lines in far clouds. On the ground only 1.05, haze is just 16% there, the ground itself 47%.
**New bets, each tried on whole pictures and stopped under 1.5:** land and air worked out ahead by background VMs ([`ready-tiles.md`](../contracts/ready-tiles.md)), all light and colour of surfaces worked out once in the world, one tree for all rays in towns, one tree of small bricks for everything far away, the picture computed stage by stage, forests from prepared trees. No numbers yet.
**Repaired on main:** trees read a height that was never set and stood differently on every VM (`3567306`): all 101 views are now the same with 16 threads and with 1, and 43 of 43 on two processor models. Moon capital and Ocean capital from high up 1.3 to 1.4 times cheaper (`b611c13`).
**Cost of one 1920 x 1080 picture,** one VM with 16 cores, all 101 views, main at `11314d9`, CPU-seconds: worst 64 (Gorge city by day), then Moon capital 60, Ark 57, Rock island 52, Wheel city 52, Cave foundry 50; middle 15; cheapest 2. The goal is 6 everywhere, then 4, then 2.
**Stopped, with nothing on main:** light kept on the walls of towns by each drawing VM (1.18 in the middle of 14 views; branch `t3/engine-city-light-computed-once-kept-on`), a predicted camera (the view jumps back when a key is released), a quarter of the points drawn (space 1.57 to 1.69, but stripes and flicker; nature and towns under 1.5). Ground kept in patches (branch `t3/engine-ground-shores-and-water-surface`, for Planets), plants (at most 1.14 times), triangles for towns, smaller tile shapes and huge memory pages (1 to 5%).
**The scene compiles in 23 parts** side by side: after a change in the scene a full build takes 118 to 159 s on 16 cores, before 328 to 372 s. From an empty folder it is not faster, the towns fill all processors. All 101 views have the same bytes as before.

## Planets

**One topic:** land, snow, shores, detail at every distance and natural textures, made new; since 22:40 also clouds and plant cover from space and air. All 13 specialists. One region of Pelagos first: the Dune Gulf, 524 km wide, coast, plain, dunes and a snowy range up to 6,700 m. Dune field itself lies outside.
**How:** one land, built in nature's order: rock, climate, rivers, ice, coast, wind, plants. Every distance reads it; in the region the old separate patterns are off. All its code is on main; without the land's file not one pixel changes, so players see nothing of it yet.
**New first job, all planets:** no pattern finer than a pixel. What is finer goes into mean colour, roughness and slope. It is what makes snow, ground and far land look like noise today. Being measured in the five worst views beside photographs.
**Clouds:** one simulated weather for the planet, on one background machine, read by all drawing machines. First map tonight. Engine draws it.
**Second flight** over the region is drawn from 23:00, today's game beside it, then judged beside photographs. Already seen in test pictures: a snow valley at 900 m without the dark web lines, rivers as one falling line, dunes from their wind. Still weak: the ground below 40 m, soft peaks, gullies that all look alike.
**Blind test of the bare shapes** against real elevation data: 20 of 20 recognised at 8 km, 25 of 25 before. Shapes of 100 m to 1 km are missing and grooves do not join. The new rule lets water cut every slope from the start: first picture beside the Wasatch reads as real land; not tested blind.
**Live for players:** nothing yet. Engine takes `8218b7c` to them next; its walking test passed in 51 of 51 places.
**On main for that version:** dark water without green marks; lakes only where rain beats evaporation; one simulated rain map; snow by warmth; Glacia's long cracks; the high waterfall in strands, its rock warm brown and without worm lines; soil colours by water, warmth and age; a smooth map of sand; no ring marks on sand and hills; dunes with dark lee sides; the server's trees stand exactly where the picture draws them (637 of 637). For the version after it: the new look of water (`13b63b0`).
**Taken back:** the new coastline (`8218b7c`): from 2,500 km its shores broke into specks, 1,576 against 707 in one view. It returns when it has no more than the old one.
**Kept out:** the new Cinder (better on the ground, worse from space, branch `cinder-from-impacts`), the first Vesper.
**Dropped:** valleys for the whole planet in cells of 3.8 km: nobody can see them. They come back at 1 km or finer.
**Paused:** Aurelia and rings (branch `t3/planets-aurelia-gas-and-rings`: better from 30,000 to 5,000 km by its maker's eye, 39% dearer at 200 km), and the new Vesper, Glacia and Cinder.
**Known faults:** a dark blue line at the foot of the long wall at the Pass town; straight-edged snow bar and sand patches near the land bridge; a star at Vesper's pole; cliffs like wax.
**Must not get worse:** the Fjord, Canyon rim as a whole, the lagoon at Palm island, pack ice near the ground, the first dune at Dune field.

## Platform

**One topic: the benchmark,** on the live game's own code, in five languages. Engine has our own version of the game, its deployment and its drawing VMs.
**The round now,** as of 21:49 UTC: code `8218b7c`, the version for players, 250 flights with 10 runs each. 318 VMs at work of 400 wanted, 30.7 good runs a minute and rising; the last round did 8.7. About 75 dollars an hour.
**C++:** 183 runs scored, 54 flights drawn twice, none of them failed. The trees that read a value never set were the main cause before (`3567306`).
**FTLC:** first scores, 5 flights with right pictures, 96 with wrong ones. On those 5, C++ 5.12 and FTLC 2.34 pictures per second, still about 10% uncertain.
**Odin** is being built for the queue; most of its flights tried so far are equal to C++, but it does not repeat itself everywhere. **Rattle** drew the aqueduct with the same bytes as C++; its program for this round is being built. **Blood** has no whole program yet.
**It runs by itself:** a starter fills up the VMs, keeps them off host computers of the game, and starts the next round on new drawing code. A new program in `ports/LANGUAGE` on main is taken without a command.
**Speed of the languages:** one agent each writes the hot parts by hand after [`ports/SPEED.md`](../ports/SPEED.md). Nothing has landed yet.
**Beside the game:** its VMs lost 0.9% of their time to others with 169 benchmark VMs at work, 2.2% before.
**Rules:** a score only with right pictures; languages are compared by their ratio on the same VM.
**Next:** Odin and Rattle into the round, the cause of FTLC's soft patches on open ground, the table of processor models.

**Stopped, by the user's new order.** Runs by itself: the page's deployment, the hourly flight, the dashboard, the gallery with `tools/pair`.

- Menu trips without the old stop-and-go route: branch `t3/controls-and-travel-in-the-live-game`. Missing: one trip flew through the moon Cinder, a dead stop in open space when a plan comes late twice, removal of the old route.
- On `main`: at Bell city a player flying by hand goes from 242 to 45 m/s in one step. Dropping onto a deck at Rim city is not tested.
- The dashboard's line about the renderer must be pointed to the new version when players move to it, see [metrics](../contracts/metrics.md).
- The builder VM ends on 6 January and the VM of the hourly flights on 29 January, unless they are extended.
