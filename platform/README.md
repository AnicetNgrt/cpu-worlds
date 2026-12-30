# Platform

How the [live game](../game/README.md) gets from `main` to its players, and how its speed is measured.

```text
player's browser ── private link ── router (link VM) ─┬─ page server          game/page
                                                      └─ gateway (backend VM)  game/server ── workers on many VMs  game/worker, game/scene
```

| Folder | What |
| --- | --- |
| [`deploy/`](deploy/README.md) | A landing on `main` goes to the user's link by itself, and back by itself if something is wrong |
| [`watch/`](watch/README.md) | Ten test flights every hour, dashboard |
| [`gallery/`](gallery/README.md) | Before and after pairs from the real game |
| [`pairs/`](pairs/README.md) | One view of the real game at two commits, side by side |
| `stream/`, `web/` | One H.264 stream instead of 12 strips. Moving into `game/`, then these folders go |
| `play/` | Test routes and planet table that some tools still read. Goes too |

Records: [metrics](../contracts/metrics.md). Going live: [release](../contracts/release.md).
