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
| `engine draw CAMERA.json PICTURE.png` | One picture, no network. Used for the five test pictures and the benchmark |

- Addresses are on the private encrypted network that platform sets up between VMs. Two releases run beside each other for a minute, so take the port and the `/dev/shm` folder from `CPUW_PORT` and `CPUW_SHM`.
- A release goes back by itself if a test picture fails or is empty, if no picture reaches the test browser, or if pictures per second fall by more than 20%.
