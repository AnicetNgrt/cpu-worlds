# Stream

`front` turns the engine's finished pictures into one H.264 stream per player and carries input back.

| File | What |
| --- | --- |
| `front.cpp` | Runs the [game](../play/game.h); one player's camera, pictures and stream |
| `video.cpp` | x264: 1080p, High profile, 4:2:0, BT.709, no delay pictures, constant quality |
| `http.cpp` | Small web server with WebSockets on 127.0.0.1 |
| `shm.h` | Shared memory of [frame.h](../../contracts/frame.h) |
| `standin.cpp` | Stand-in engine: `standin [pictures per second] [threads]`. Its bar code proves which pictures were shown |
| `measure.mjs` | Plays in Chrome or WebKit and measures what reached the screen |

`front` reads `CPUW_PORT` (8080), `CPUW_SHM` (`/dev/shm/cpuw`) and `CPUW_VERSION` (otherwise a mark of its own files). It serves `web/` from beside itself.

- Every finished picture is encoded and sent, in order. Nothing is dropped, and quality never changes.
- The page confirms each picture it shows. The front keeps only as many under way as the network delivers in its shortest delay, plus three. Beyond that it asks the engine for fewer pictures, so a slow network gives fewer pictures per second and not a growing delay.
- On `SIGTERM` the front tells its pages to move, and waits up to 15 seconds for them. A page opens the new connection, shows its first picture, and only then leaves the old one.

## What a page sends

- First a line with its identity, then a line with the place it was at. That place comes from the server several times a second, so a player goes on in the same spot after a new release or a crash.
- `CpuwIntent` of [game.h](../play/game.h) for each input, and 16 bytes for each picture shown.
- Words: `place ID` from [places.json](../play/places.json), `flight ID` from [flights](../play/flights), `go PLANET HEIGHT`, `heatmap 0|1`, `vms MIN MAX`, `rate 30` for at most that many pictures per second, `key` for a new key picture.

Tests use `window.cpuw`: `stats()`, `samples(since)` with one entry per picture shown, and `send(words)`.
