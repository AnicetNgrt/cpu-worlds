# Frame, version 1

Owner: engine. Accepted 30 December 2026 with the memory layout platform proposed.

## In

Picture number, game time, 64-bit camera position, rotation, field of view, list of moving things, version of the world. Nothing else may change the picture. Same input, same picture, on any VM.

## Out

One finished 1920 × 1080 picture in shared memory on one VM, as YUV 4:2:0, with its picture number. The engine splits the work between VMs and joins the parts. The platform turns it into video and sends it.

The engine also answers `distance and direction to the nearest surface at this point`, so players can walk, land and collide.

Byte layout of both sides: [`frame.h`](frame.h). A stand-in engine that follows it is `platform/stream/standin`.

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

## Check

`cd engine && make check` on a VM. The test flights are in [`engine/test/flights.hpp`](../engine/test/flights.hpp).
