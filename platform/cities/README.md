# Old cities

Turns the cities of the old game into `.glb` objects and a placement list, as [`contracts/scene.md`](../../contracts/scene.md) asks. One way for every city; only the city's own old data differs. Runs on a VM that has a copy of the old source tree. Exported files stay on VMs.

| File | What |
| --- | --- |
| `export` | One command from an old city to objects, placement list, check and numbers |
| `cities.json` | The cities, their names and numbers in the old tree, their planets |
| `dump.cpp` | Loads the city as the old game did and writes its solids, copies, windows and lamps to one raw file, with the colour of each as the old game showed it by day, in the evening and late at night |
| `mesh.cpp` | Raw file to `.glb` and `places.json`. Prints the numbers as JSON |
| `check.cpp` | Reads the result with the engine's reader. Fails on an open edge, a body turned inside out, a normal on the wrong side of its triangle or a mirrored part |
| `look.cpp` | Draws the result with a small ray caster, for comparing with the old game |

```
export garden-town --old OLD_TREE --places OLD_INDEX --work FOLDER                          # one city, into FOLDER/out/garden-town
export garden-town --corners -128 -128 0 0 --old OLD_TREE --places OLD_INDEX --work FOLDER  # only a part of it, corners in metres
export all --old OLD_TREE --places OLD_INDEX --work FOLDER --jobs 3                         # every city; steps already done are skipped
FOLDER/bin/check FOLDER/out/garden-town/places.json
FOLDER/bin/look FOLDER/out/garden-town/places.json view.png 0 1.5 35  -10 1 0  .5  -.04 .69 .72  day
```

## How it works

- The old cities are not free distance fields. They are ten kinds of exact solids: box, cylinder, oval, loft, curve, arch, groin, shell, flare, tube. Each becomes a closed mesh of its own. Flat faces are exact. Round ones get as many sides as needed to stay within 1% of the radius, at least 1 mm and at most 4 mm, for the outline.
- The printed `largest_error_mm` is the distance of corners, edge middles and triangle middles from the solid's own formula. The middle of a triangle on a ball can be about twice as far off as its edges. Boxes, lofts and tubes print 0: for the first two this is exact, for tubes it is not measured.
- A city is cut into squares of 256 m, each an object `NAME-+1-2`. A part used many times is stored once per object and placed by nodes; round shapes that differ only in size are stored once and stretched. What stands only once is grouped in squares of 32 m.
- Colours are measured with rays on each solid in the old engine, then alike ones are joined. A solid no ray met gets the mean colour of its stuff.
- Windows are boxes that shine in cd/m². Those that go dark before morning are three objects of their own, `NAME-evening-1` to `-3`, because hours belong to a placement. Which windows are lit is as in the old game; the hour each goes dark is new.
- `look.cpp` draws the result with a small ray caster, by day, by night, or with every triangle in its own colour. A back side seen from outside shows bright pink. This is for comparing with the old game's own picture from the same camera: only that shows a city that is mirrored or has a part missing.
- Bricks, blocks, slabs, boards and plates are numbers on the material (`courses`, see [`contracts/scene.md`](../../contracts/scene.md)) with the sizes the old game used, and lie along each wall in metres.
- Lamps are glTF lights in candela. The body of a lamp shines too: its material has `"extras": {"light_in_lamps": true}`, so that its light is not counted twice.

## The raw file

Little endian, no gaps. Lengths in metres, y up, right-handed as drawn, so the same axes as glTF. The old game calls x east and z north, but it draws east on the left of north.

- `CITYRAW2`, then place on the old planet: origin, east, up, north (3 f64 each).
- Number of shapes (u32). Each: part (i32), solids (u32), children (u32), uses (f64). Shape 0 is the city itself.
  - Solid: kind (i32), stuff (i32), middle, three directions, half sizes (15 f64), eight numbers of its kind (f64), look.
  - Child: shape (i32), place and three scaled directions (12 f64).
  - Look: colour (3 f32), roughness, metalness (f32), light in the evening and late (3 f32 each, cd/m²), rays that met it (i32).
- Number of windows (u32). Each: middle, three scaled directions (12 f64), look.
- Number of lamps (u32). Each: place (3 f32), power (3 f32, times 250 is candela), size, aim (3 f32), cosines where the cone ends and where it is full (f32).

## Not exported yet

Stalls, signs, people, ships and other free forms, planting beds, and the ground under a city. The rooms behind windows are flat light.
