# Status

At most 60 lines. Each agent edits only its own section: what is live, the numbers, what failed, what is next.

## Engine

**One topic since 20:00 CET on 30 December:** pictures per second, as the player on the link sees them. Only changes count that give at least 1.5 times as many for the whole picture, over all places of a kind, looking as good in motion.
**Live for players:** the old renderer 0.76.112. Our own version `dd1b0e6` is ready for the next two players who come, from 22:15 CET, everybody after them gets the old game. One command sends the two back.
**Pictures per second, one test player, ten places:** ours 2.20 in the middle on 8 VMs with 16 cores, the live game 1.50 on 19 VMs with 8 cores (one short robot flight). Waterfall 7.97 against 2.43, Birch wood 5.47 against 0.29, Gorge city 1.67 against 3.14. Six players in heavy towns are slow on both: 0.27 to 0.6 each on ours, 0 to 0.66 on the live game.
**The version for everybody** is built tonight from `main`, once Planets names the commit. It needs 20 drawing VMs.
**Main bet, not in the game:** drawing VMs that never wait. Seven VMs together give one player no more pictures of the dunes than about two such VMs could, because only one picture is under way at a time and each VM prepares again (8 shares of the dunes cost 1.68 times the whole). New: few VMs for each picture and several pictures at once. One VM alone went from 0.8 to 1.7 pictures per second in dear views of the dunes. Several VMs are the next test.
**Second bet:** haze and clouds from the air and from space, 1.59 times fewer instructions for the picture; still rings over the sea and lines in far clouds. On the ground it gives only 1.05, haze is just 16% there, the ground itself 47%.
**In doubt:** light kept on the walls of towns. Only Cave foundry gains enough (1.8 to 1.9 times), the other towns 0.9 to 1.3.
**Repaired on main:** trees read a height that was never set and stood differently on every VM (`3567306`): all 101 views are now the same with 16 threads and with 1. Carved town repeats too (`a03b9f5`). Moon capital and Ocean capital from high up 1.3 to 1.4 times cheaper (`b611c13`).
**Cost of one 1920 x 1080 picture,** one VM with 16 cores, all 101 views, main at `11314d9`, CPU-seconds: worst 64 (Gorge city by day), then Moon capital 60, Ark 57, Rock island 52, Wheel city 52, Cave foundry 50; middle 15; cheapest 2. The goal is 6 everywhere, then 4, then 2.
**Stopped, with nothing on main:** a quarter of the points drawn (space 1.57 to 1.69, but stripes and flicker; nature and towns under 1.5). Ground kept in patches (branch `t3/engine-ground-shores-and-water-surface`, for Planets), plants (at most 1.14 times), triangles for towns, smaller tile shapes and huge memory pages (1 to 5%).
**The scene compiles in 23 parts** side by side: after a change in the scene a full build takes 118 to 159 s on 16 cores, before 328 to 372 s. From an empty folder it is not faster, the towns fill all processors. All 101 views have the same bytes as before.

## Planets

**One topic since 20:00 CET:** land, snow, shores, detail at every distance and natural textures, made new. All 13 specialists work on one region of Pelagos first: the Dune Gulf, 524 km wide, with a coastal plain for new dunes and a snowy range up to 6,700 m beside the sea. Dune field itself lies outside, about 610 km from its middle.
**How:** one land, built in nature's order: rock, climate, rivers, ice, coast, wind, plants. Every distance reads that land; in the region the old separate patterns are switched off. The game's code reads it since `bacb52c`; without the land's file not one pixel changes, so players see nothing of it yet.
**First flight,** 21:20, on a test VM, 25 views and a film beside today's game: from 550 km down to 180 m far ahead, with a real range, branching valleys, snow by height, wind and sun, and no jump on the way down except one flickering crest. First dunes that nobody placed: good from 4.5 km and 900 m, too soft from 180 m. **Below 40 m it is worse than today:** bare brown ground without grass, stones or ripples. A first straw meadow is ready to land.
**Blind test of the bare shapes** against real elevation data: 25 of 25 recognised, so not done. Reasons given: the same grain and angle on every slope, no different rocks, no valley floors. The next land answers these.
**Targets:** full flight from space to 30 cm beside photographs 23:00. After that the next land, then the rest of Pelagos, then Glacia, Cinder and Vesper.
**Live for players:** nothing yet, it waits for our own version of the game.
**On main, waiting for that:** Dark water without green marks. Lakes only where rain beats evaporation (20,802 of 43,186 are dry now; cost about the same, a dry floor from 1 km 15 to 20% more; the gain from 20.6 to 16.7 in the message of commit 3fd90a8 was measured wrong and is withdrawn). One simulated rain map. Snow by warmth (better in all seven snow views) and Glacia's long cracks (better, still too smooth). The high waterfall in strands, the two falls beside it with torn edges and one flat step left in each. Soil and land colours by water, warmth and age, no more orange and pink deserts (cost equal or lower). New coastline with bays, capes and pale shelves (`32fb742`; better in the pairs seen so far, crumbs of tiny islands along some shores, 53 views being checked). A smooth map of sand, no more yellow squares (`9172d9d`). No more ring marks on sand and hills (falls and rings: 53 views, nothing worse, 191 before and 199 CPU-seconds after, within the noise).
**Kept out:** the new Cinder, taken back at 21:05: better on the ground, worse from 60 km and from space (branch `cinder-from-impacts`). Also the first new dunes (corduroy from 60 km, square sand patches from space; their reported speed gain was measured wrong), the first Vesper (volcanoes like beads on strings).
**Dropped:** valleys for the whole planet in cells of 3.8 km: 12 views in the real game, nobody can see them. They come back at 1 km or finer.
**Paused:** Aurelia, rings, clouds, Vesper, Glacia, Cinder. Ready but not landed: Aurelia with a simulated sky, better from 30,000 to 5,000 km by its maker's eye, but 39% dearer at 200 km (branch `t3/planets-aurelia-gas-and-rings`, not compiled after its last rebase).
**Worse on main than what players have now, being repaired first:** the rock at the waterfall turned grey; `594beb0` gives the warm brown back, drawn on main: brown again. Done: the worm-like ridges on that rock are gone (one rule drew lines along the values of a noise; deleted); dunes have dark lee sides (`0f17a64`), and clouds and ice from space are white again (Engine's `dd1b0e6`; the critic: contrast within 6 of before from space, within 1 from the air, better at dusk and night; towns at night not checked).
**Worst in the live game:** no real valleys, only noise; rivers that start and stop at nothing; yellow squares of sand from space (repaired on main); cliffs like wax.
**Must not get worse:** the Fjord, Canyon rim as a whole, the lagoon at Palm island, pack ice near the ground, the first dune at Dune field.

## Platform

**One topic: the benchmark,** on the live game's own code, in five languages. Engine now has our own version of the game, its deployment and its drawing VMs.
**C++:** one run of each of the 250 flights is on the page, with the right maps: 2.15 pictures per second over 225 of them at 20:33 UTC, on code of 19:44. It is replaced by the next round.
**C++ against itself:** 128 flights draw the same twice, 64 only if the same towns are ready, 54 did not at all. The main cause, trees that read a ground value never set, is repaired (`3567306`); these flights fly again now.
**Odin** draws the game: first two pictures equal to C++ in every pixel. **Rattle** draws it too; its last wrong pixels came from the traffic part, repaired, not yet measured again as a whole. Both build all towns now.
**FTLC** gets all 41 towns ready since tonight and draws; comparison follows. **Blood:** two of 51 parts drew right pictures, the rest is being built. No speeds for these four yet.
**Speed of the queue:** 35 runs a minute in the best 5 minutes on 97 VMs, about 9 dollars per 1,000 runs. A VM needs 11 minutes to start, and that is nearly all the loss. The next round lets a VM stay with one group of flights.
**Beside the game:** no benchmark VM stays on a host computer that carries the game. The game's own VMs lost about 1% of their time while 97 ran. The number of VMs grows in steps, 160, 240, 370, only while the rate grows.
**Maps:** a version does not start without every file of [`game/data.json`](../game/data.json) (`8fc0874`).
**Rules:** a score only with right pictures; languages are compared by their ratio on the same VM, because other people's VMs take processor time.
**Next:** the flights that did not repeat, then one round on a new fixed commit with every language that draws right.

**Stopped, by the user's new order.** Runs by itself: the page's deployment, the hourly flight, the dashboard, the gallery with `tools/pair`.

- Menu trips without the old stop-and-go route: branch `t3/controls-and-travel-in-the-live-game`. Missing: one trip flew through the moon Cinder, a dead stop in open space when a plan comes late twice, removal of the old route.
- On `main`: at Bell city a player flying by hand goes from 242 to 45 m/s in one step. Dropping onto a deck at Rim city is not tested.
- The dashboard's line about the renderer must be pointed to the new version when players move to it, see [metrics](../contracts/metrics.md).
- The builder VM ends on 6 January and the VM of the hourly flights on 29 January, unless they are extended.
