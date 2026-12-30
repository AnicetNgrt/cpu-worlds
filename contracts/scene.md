# Scene, version 1

Owner: engine. Everything that is not planet: cities, bridges, ships, trains, people, lamps.

## Objects

One glTF 2.0 binary (`.glb`) per object. Metres, Y up, origin at its own centre, at most 20 km from it.

- **Triangles only**, indexed, with normals. Counter-clockwise seen from outside.
- **Repeated parts are nodes that share one mesh**, never copies. This is what keeps a city small.
- **Materials:** `baseColorFactor` (linear, 0 to 1), `roughnessFactor`, `metallicFactor`, `doubleSided`. Fine patterns are geometry or their own material, not painted light or shadow. No textures in version 1.
- **Patterns** (proposed by platform): bricks, stones, slabs, boards, plates, corrugated sheet, wood and plaster are numbers in a material's `extras.pattern`, worked out per pixel by [`pattern.hpp`](pattern.hpp). Its corners then have `TEXCOORD_0` in metres along the surface: x along a row, y across the rows. `baseColorFactor` stays the exact mean, so coarse levels and readers that skip it are right.
  - Stones: `size` [length, height], `uneven` 0 machine-made to 0.5 rubble, `shift` of each row in stones, `joint` width, `depth`, `round` edge and `wobble` in metres, `joint_colour`, `vary` brightness, `warm` hue, `odd` [share, brightness], `tilt` slope, `seed`.
  - `layers`: up to 6 of [length, height, octaves, colour, relief]: grain, stains and rough-hewn faces. `wave` [pitch, depth]: corrugated.
- **Copies in other colours** (proposed by platform): a node's `extras.materials` lists one material for each primitive of its mesh, instead of the mesh's own. Houses of one shape can each have their own paint.
- **Surfaces that shine** (windows, signs): `emissiveFactor` × `KHR_materials_emissive_strength`, in cd/m². They light their surroundings like lamps do.
- **Lamps:** `KHR_lights_punctual`, `point` or `spot`, intensity in candela. A point lamp of L lumens has L / 12.57 candela. A lamp node sits just outside its housing.

## Windows and rooms

Proposed by platform. Code: [`room.hpp`](room.hpp).

- A pane is a node with `extras.window`: its number in the list of windows of that `.glb`. The list is a buffer view of 108-byte records, named in the file's `extras.windows` {`bufferView`, `count`}. The pane's own material is what one sees from afar: mean colour, and mean light in the evening.
- Up close the glass reflects by `mirror()` and lets the rest through. A ray goes on in the room's own axes: x across, y up, z inwards from the glass. So the house stays closed, and rooms never collide with walls.
- `"rooms": "NAME-rooms.glb"` in `places.json` holds the rooms. Room i is mesh i. Its `extras.rooms[i]` has `size` [width, height, depth] and `lamps`, one [group, radius of the shining body] for each lamp of that room, in the order of the file.
- The window record says which room, where in it, whether mirrored, how far curtains cover it, and when lamps burn and blinds come down. Without this part a pane is a dark or shining plate, as before.

## Placement list

`places.json`, beside the `.glb` files:

```json
{"version": 1, "places": [{"id": "block-0", "object": "block.glb", "planet": "pelagos",
  "position": [9999990.4, 620, -260], "rotation": [0.7071067811865476, 0.7071067811865476, 0, 0], "lamps_on": [18, 6]}]}
```

- `position`: 64-bit metres from the planet's centre. `rotation`: x y z w, from object axes to planet axes.
- `lamps_on`: local hour on, local hour off. Surfaces that shine follow it too.
- Things that move are `movers` in [`frame.h`](frame.h).

## Import

```sh
cd engine && make && build/import FOLDER/places.json   # checks and prints triangles, parts, lamps, lumens, size
python3 test/plainblock.py FOLDER                       # writes a small sample: one dense block with lamps
```

The engine builds all coarser levels from this by itself. A coarser level keeps the total light and the average colour of what it replaces.
