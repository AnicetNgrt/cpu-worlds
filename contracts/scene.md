# Scene, version 1

Owner: engine. Everything that is not planet: cities, bridges, ships, trains, people, lamps.

## Objects

One glTF 2.0 binary (`.glb`) per object. Metres, Y up, origin at its own centre, at most 20 km from it.

- **Triangles only**, indexed, with normals. Counter-clockwise seen from outside.
- **Repeated parts are nodes that share one mesh**, never copies. This is what keeps a city small.
- **Materials:** `baseColorFactor` (linear, 0 to 1), `roughnessFactor`, `metallicFactor`, `doubleSided`. Fine patterns are geometry or their own material, not painted light or shadow. No textures in version 1.
- **Bricks, slabs, boards, plates** (proposed by platform, optional): a material may carry `"extras": {"courses": {"size": [0.25, 0.077], "uneven": 0.035, "shift": 0.5, "joint": 0.011, "depth": 0.004, "vary": 0.4, "joint_shade": 1.25}}`. Its corners then have `TEXCOORD_0` in metres along the surface: x along a row, y across the rows. A reader that skips it still sees the right mean colour.
  - `size`: length and height of one stone. `uneven`: 0 machine-made to 0.5 rubble. `shift`: how far each row moves on, in stones. `joint`: width, `depth`: how far it lies back, both metres. `vary`: stones are up to half of this brighter or darker. `joint_shade`: brightness of the joint against the stone.
- **Surfaces that shine** (windows, signs): `emissiveFactor` × `KHR_materials_emissive_strength`, in cd/m². They light their surroundings like lamps do.
- **Lamps:** `KHR_lights_punctual`, `point` or `spot`, intensity in candela. A point lamp of L lumens has L / 12.57 candela. A lamp node sits just outside its housing.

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
