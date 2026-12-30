# Frame, version 2

Owner: engine. Accepted 30 December 2026 with the memory layout platform proposed.

## In

Picture number, game time, 64-bit camera position, rotation, field of view, list of moving things, version of the world. Nothing else may change the picture. Same input, same picture, on any VM.

## Out

One finished 1920 × 1080 picture in shared memory on one VM, as YUV 4:2:0, with its picture number. The engine splits the work between VMs and joins the parts. The platform turns it into video and sends it.

The engine also answers `distance and direction to the nearest surface at this point`, how fast that surface moves, and how deep the ground lies under water, so players can walk, ride, land, collide and dive. Water is a surface only from above. Movers with the flag `CPUW_NOT_SOLID` are never in an answer.

Version 2, proposed by platform on 30 December 2026: `velocity` and `bed` in the answer, `CPUW_NOT_SOLID` in this file. The camera and the picture did not change.

Byte layout of both sides: [`frame.h`](frame.h). A stand-in engine that follows it is `platform/stream/standin`.

Rules both sides follow:

- Both sides take `magic` and `version` from `frame.h`. `magic` is written last, so 0 means not ready yet.
- A side that finds another magic, version or size writes one line with the word `layout` to its error output at once. The deployment looks for it every second and refuses the release with that line.
- Platform makes the player's folder and `camera`. The engine makes `frame` beside it. When the player leaves, platform deletes the folder and the engine lets go.
- One camera, at most one picture. No new camera, no new picture. This is how platform asks for fewer pictures when a player's network is slow.
- Every player gets pictures, however many players there are. With more players than VMs, VMs are shared and all get fewer pictures. Nobody waits more than 1 second for the first picture, and a player who joins causes no gap over 250 ms for the others. (Proposed by platform. Measured 30 December with 2 workers and 5 players: two had 29 and 13 pictures per second, three never got one, because `share_out` in `cluster/serve.cpp` gives each VM to one player. Someone joining cost another player 436 ms once.)

## Cost of the worst picture, in CPU-seconds

| Stage | Limit |
| --- | --- |
| Finding what is visible | 0.4 |
| Refining planet tiles and plants | 0.3 |
| Surface materials | 0.4 |
| Light and shadow | 0.4 |
| Air, clouds and water | 0.3 |
| Final image, joining, everything else | 0.2 |
| **Total** | **2.0** |

Each picture reports these six numbers, summed over all VMs. The engine may move limits between stages, never raise the total.

## Moving pictures between VMs

An uncompressed 1080p picture in YUV 4:2:0 is 3.1 MB. That is 0.6 Gbit/s at 24 pictures per second and 1.5 Gbit/s at 60, all arriving at the joining VM. Measure the real network between VMs before choosing a method.

Measured 30 December on 8 VMs: 0.5 to 1 ms round trip inside one region, 6 to 30 ms between regions. Boat chooses the region, so make more VMs than needed, measure, and keep those within 2 ms of the joining VM. All 8 had AMD Zen 5 cores with 512-bit vectors, at 3.2 to 4.3 GHz.

Throughput, same day, 3 VMs with 16 cores in one data centre: one VM sends at most 1.2 Gbit/s and receives at most 1.2 Gbit/s in total, however many VMs it talks to. Its network card has one queue and no offload, so more cores or connections do not help. Through our [encrypted network](../platform/deploy/README.md) one pair reached 0.88 Gbit/s, two pairs 1.15 together, and a round trip took 1.3 ms instead of 0.4.

So uncompressed pictures fit at 24 per second and not at 60. Before 60, compress each part at least 3 to 1 on the VM that draws it, or let that VM encode its part of the video.

## Check

`cd engine && make check` on a VM. The test flights are in [`engine/test/flights.hpp`](../engine/test/flights.hpp).
