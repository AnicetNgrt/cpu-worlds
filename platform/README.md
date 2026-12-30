# Platform

Everything between the engine's finished picture and the player, and everything that gets a change live.

- `play/`: game state, controls, collisions, several players.
- `stream/`: video, one normal stream per player.
- `web/`: the page.
- `deploy/`: one command, under 5 minutes, goes back by itself on failure.
- `watch/`: hourly test flights, dashboard.
- `gallery/`: posting pictures to the gallery.
- In: [frame](../contracts/frame.md). Records: [metrics](../contracts/metrics.md).
