# Stream

`front` turns the engine's finished pictures into one H.264 stream per player and carries input back.

| File | What |
| --- | --- |
| `front.cpp` | Game loop, one player's camera, pictures and stream |
| `video.cpp` | x264: 1080p, High profile, 4:2:0, BT.709, no delay pictures, constant quality |
| `http.cpp` | Small web server with WebSockets on 127.0.0.1 |
| `shm.h` | Shared memory of [frame.h](../../contracts/frame.h) |
| `standin.cpp` | Stand-in engine: `standin [pictures per second] [threads]`. Its bar code proves which pictures were shown |
| `measure.mjs` | Plays in Chrome or WebKit and measures what reached the screen |

`front` reads `CPUW_PORT` (8080), `CPUW_SHM` (`/dev/shm/cpuw`) and `CPUW_VERSION` (otherwise a mark of its own files). It serves `web/` from beside itself.

- Every finished picture is encoded and sent, in order. Nothing is dropped, and quality never changes.
- The page confirms each picture it shows. If one is confirmed more than 80 ms later than the network's best, the front asks the engine for fewer pictures until the page has caught up.
- On `SIGTERM` the front tells its pages to move, and waits up to 15 seconds for them. A page opens the new connection, shows its first picture, and only then leaves the old one.
