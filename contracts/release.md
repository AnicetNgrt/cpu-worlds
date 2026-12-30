# Release, draft 1

Owner: platform. Whatever is on `main` goes live by itself. This is what each area provides for that.

- `<area>/build.sh OUT` builds on Linux x86-64 and puts everything the live game needs in the folder `OUT`. It must finish in 2 minutes with a warm cache. An area without `build.sh` is skipped.
- The builder has clang, cmake, ninja, ccache, `libx264-dev` and the CPU features `x86-64-v3`. Choose wider code at run time.
- No network use during the build. Large data is not built: list it in `<area>/data.txt`, one `name sha256` per line, and hand the file to platform's store with `platform/deploy/data put`.

The engine's `OUT` holds one program, `engine`:

| Command | Does |
| --- | --- |
| `engine serve --workers FILE` | On the joining VM. Watches `/dev/shm/cpuw/*/camera`, writes `frame`, answers `surface`. `FILE` has one address per line and may change at any time |
| `engine work --listen ADDRESS` | On each other VM |
| `engine draw CAMERA.json PICTURE.png` | One picture, no network. Used for the benchmark |

- Addresses are on the private encrypted network that platform sets up between VMs. Two releases run beside each other for a minute, so take the port and the `/dev/shm` folder from `CPUW_PORT` and `CPUW_SHM`.
- What the engine prepares once per machine goes into the folder `CPUW_CACHE`. The builder runs `engine draw` once after each build and gives that folder to every front and worker, so no machine prepares it while players wait. File names must change when their contents would. Files older than 2 days are deleted and made again.
- The platform's `OUT` holds `front` and `web/`. The page gives the test browser `window.cpuw`: `stats()`, `samples()` and `send()`.
- The builder plays every release in Chrome before players get it. It takes five test pictures through the whole chain: `go` to 20,000 km, 8 km and 300 m above Pelagos, 40,000 km above Aurelia and 2 km above Glacia.
- A page that is open must be able to follow to the next release by itself. So the new front still answers what the running release's page asks for: the same first address, the same way to load the program.
- A release does not go live if a test picture is empty where the running release shows something, no picture reaches the browser, an open page cannot follow, a program crashes, or pictures per second fall by more than 20% against the running release at the same moment. All this is tried on a front without players.
- A landing that builds exactly the same files switches nothing. So a build must give the same files for the same source.
- How it works, and where the record of every deployment is: [`platform/deploy`](../platform/deploy/README.md).
