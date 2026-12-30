# Check

Judges the land. One path for all: simulated planets, and Earth, the Moon and Mars as measured, in the same tiles, drawn by the same renderer and put through the same laws. Runs on a VM.

| Tool | What it does |
| --- | --- |
| `build/draw` | Draws a spot from the 24 distances, straight down and at a slant, in grey and in colour. 1 to 3 s a picture on 16 cores |
| `sheet.py` | Puts pictures side by side |
| `real.py` | Turns measured land into our tiles. The places are in [`places.json`](places.json) |
| `globe.py`, `shade.py` | Quick grey looks at a World field or a single tile |
| `tiles.cpp` | `make check`: promises of the format |

```sh
cd planets && make build/draw sample
build/draw pelagos - 0 build/tiles out 21.875 4.486 colour=1         # stored tiles alone
build/draw pelagos ~/data 4 - out 10 20 at=16,20,24                  # a World alone, refined on demand
python3 check/real.py world earth 4 ~/data && python3 check/real.py tiles alps ~/tiles/alps
build/draw earth ~/data 4 ~/tiles/alps real 46.02 7.75
python3 check/sheet.py sheet.jpg 2 out real
```

Real data stops at 1 m (laser scans) or 30 m (all of Earth). Closer than that it looks smooth, so compare with photos there.
