# Goals, in order

There is one game: the live one, with all its places. We edit it. A change goes live when it is faster or looks better in the real game, and is worse nowhere. No second game, no separate test world.

1. **Speed.** At least 24 pictures per second everywhere, in motion, while zooming and next to huge structures. Then 60. No freezes. At most 20 VMs per player, and more VMs must give more speed.
2. **Planets that feel real** from outer space to 30 cm away, because real rules made them.
3. **One light system for everything.** City light falls on land and grass. Nights are dark. Shadows are crisp.
4. **Every change live in under 5 minutes**, at least hourly.
5. **A full benchmark in under 1 hour**: C++, Odin, FTLC, Rattle and Blood.

No new places or features before 1 to 3 are done.

## Done when

- Ten test flights hold 24 pictures per second with at most 20 VMs and no gap over 250 ms, ten hourly runs in a row.
- All five planets hold up at 24 distances, and any spot can explain why it looks the way it does.
- A full benchmark finishes in under an hour.

## Full resolution by default

Players can explicitly choose a lower native resolution for pixel art. Flight checks and comparisons of engine speed always use 1080p.

Never use reprojection, reused old tiles, missing areas, upscaling, lower resolution, stronger compression, camera smoothing or invented pictures to meet a speed target.

## The numbers to beat

The live game, measured 30 December 2026 at 1080p with one player.

| | Now | Goal |
| --- | --- | --- |
| Pictures per second in nine places | 0 to 3.6 | 24, then 60 |
| Longest gap | 0.8 to 14 s | 0.25 s |
| CPU-seconds per picture, typical view of 28 | 14.7 | under 1 |
| CPU-seconds per picture, worst view of 28 | 77.9 | 2 |

What was good and must not get worse: the look of the cities, and little popping while zooming.

## Why 2 CPU-seconds

20 VMs with 8 cores give 160 CPU-seconds each second. At 60 pictures per second that is 2.67 per picture. If 75% of it is useful, 2 remain. A 1080p picture has 2.07 million pixels, so everything together may cost about 1 microsecond per pixel.
