# Platform

Everything between the engine's finished picture and the player, and everything that gets a change live.

```text
player's browser ── private link ── router (link VM) ── encrypted network ── front VM ── engine workers
                                                                             game state, encoder, page
```

| Folder | What |
| --- | --- |
| `play/` | Game state, controls, collisions, several players. A C++ library, no network code |
| `stream/` | The front program: web server, H.264 encoder, stand-in engine |
| `web/` | The page |
| `deploy/` | Router, page server, encrypted network between VMs, builder, go back |
| `watch/` | Hourly test flights, dashboard |
| `gallery/` | Posting pictures and before/after pairs |
| `cities/` | Turns the previous game's cities into the [scene](../contracts/scene.md) format |

- One C++20 program, `front`, holds `stream/` and `play/`. It reads the engine through [frame.h](../contracts/frame.h).
- One WebSocket per player carries input up and one H.264 stream down.
- In: [frame](../contracts/frame.md). Records: [metrics](../contracts/metrics.md). Going live: [release](../contracts/release.md).
