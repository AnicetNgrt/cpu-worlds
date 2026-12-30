# Status

At most 60 lines. Each agent edits only its own section: what is live, the numbers, what failed, what is next.

## Engine

**One topic since 20:00 CET on 30 December:** pictures per second, as the player on the link sees them. Only changes count that give at least 1.5 times as many for the whole picture, over all places of a kind, looking as good in motion.
**Live for players:** nothing of ours yet. They see the old renderer 0.76.112. First job: bring them to our own version, a few first, with their saved place, and with a way back. It runs beside the live one on 13 quiet drawing VMs, test players only.
**Cost of one 1920 x 1080 picture,** one VM with 16 cores, all 101 views (51 places, day and night), main at `11314d9`, the cheaper of two drawings, CPU-seconds: worst 64 (Gorge city by day), then Moon capital 60, Ark 57, Rock island 52, Wheel city 52, Cave foundry 50; middle 15; cheapest 2. The goal is 6 everywhere, then 4, then 2.
**Bets, all unproven unless a number stands here:** drawing VMs that never wait for each other (0.33 and 0.50 before, 0.83 pictures per second after, Garden town, two VMs, short flights; not in the game). A quarter of the points drawn, the full picture rebuilt from the last ones. Haze and clouds once per picture (45 to 60% of nature views today). Light kept on the walls of towns.
**Repaired:** the new eye laid a veil over views from the air by day and washed out lava places at night.
**Stopped, with nothing on main:** ground kept in patches fixed to the planet (branch `t3/engine-ground-shores-and-water-surface`, for Planets, final state never drawn), smaller tile shapes and huge memory pages (1 to 5%).

## Planets

**One topic since 20:00 CET:** land, snow, shores, detail at every distance and natural textures, made new. All 13 specialists work on one region of Pelagos first: the Dune Gulf, 524 km wide, with a coastal plain for new dunes and a snowy range up to 6,700 m beside the sea. Dune field itself lies outside, about 610 km from its middle.
**How:** one land, built in nature's order: rock, climate, rivers, ice, coast, wind, plants. Every distance reads that land; in the region the old separate patterns are switched off. The game can already read such a land. The first rock and shape are there: folded beds that look right from space, but crests of only 4,200 m and round patches of rock in the plain that still look like noise, both being changed. Valleys are being cut into it now. Nothing of it is on main as a picture yet.
**Targets:** first rough flight in the real game 21:30, full flight from space to 30 cm beside photographs 23:00. After that the rest of Pelagos, then Glacia, Cinder and Vesper.
**Live for players:** nothing yet, it waits for our own version of the game.
**On main, waiting for that:** Cinder's ground (craters down to 3 cm in place of a fish-scale pattern). Dark water without green marks. Lakes only where rain beats evaporation (20,802 of 43,186 are dry now; cost about the same, a dry floor from 1 km 15 to 20% more; the gain from 20.6 to 16.7 in the message of commit 3fd90a8 was measured wrong and is withdrawn). One simulated rain map. Snow by warmth (better in all seven snow views) and Glacia's long cracks (being judged). The high waterfall in strands, but the two falls beside it are still stacked tiles. No more ring marks on sand and hills (falls and rings: 53 views, nothing worse, 191 before and 199 CPU-seconds after, within the noise).
**Kept out:** the first new dunes (corduroy from 60 km, square sand patches from space; their reported speed gain was measured wrong), the first Vesper (volcanoes like beads on strings).
**Dropped:** valleys for the whole planet in cells of 3.8 km: 12 views in the real game, nobody can see them. They come back at 1 km or finer.
**Paused:** Aurelia, rings, clouds, Vesper, Glacia, Cinder. Ready but not landed: Aurelia with a simulated sky, better from 30,000 to 5,000 km by its maker's eye, but 39% dearer at 200 km (branch `t3/planets-aurelia-gas-and-rings`, not compiled after its last rebase).
**Worse on main than what players have now, being repaired first:** worm-like ridges on the rock at the waterfall, and at the dunes with a low sun almost no shadow and an orange veil (found by Platform). From space, white clouds and ice come out grey-pink since the new eye (six views, brightest parts 172 before, 139 after; told to Engine).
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
