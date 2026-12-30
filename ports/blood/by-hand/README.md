# Parts written by hand in Blood

What stands in place of translated functions, because the same picture can be had with less work. The rules are in [`../../SPEED.md`](../../SPEED.md).

| File | In place of | What it does another way |
| --- | --- | --- |
| [`settled.blood`](settled.blood) | `turf::settled` | Eight towns at once against the box around 16 rays. Only towns in reach are worked out |
| [`ropes.blood`](ropes.blood) | `RopeForm::veils` of the rock towns | Eight ropes at once as flat triangles, seen along the ray. The nearest place of the few that are left by a slope, not by 70 tries |
| [`crag.blood`](crag.blood) | `Crag::trace`, `Crag::blocks` | The tree of heights 16 boxes at a time. Points of several squares wait until there are 16, then all noise is worked out for them together |
| [`cords.blood`](cords.blood) | `CordForm::veils`, `blocks` and the search in `trace` | Two nodes of the tree at a time in the order they were found, so that the processor works on several at once. Rope pieces wait until there are eight |
| [`snow.blood`](snow.blood) | `SnowCover::trace` of the cold towns, after its `ready()` | Two nodes of the tree at a time. A ray keeps the corners of its square as long as its steps stay in it. The same steps, because where the last one ends is seen |
| [`noise.blood`](noise.blood) | `noise3` of the rock towns | The eight corners of a cube side by side. The same number to the last bit |

A part has the arguments of the C++ function, so that it can be linked in its place. What it needs beside them comes last.

`build.py OUT.o` compiles all of them to one object in a few seconds. Its head says which short forms the files may use.

## The same picture

Nearly right is not enough: a surface that moves by a hair turns the colour of a few per cent of the pixels by one, and that many may not differ. What has worked: search in lanes of floats, then ask again in doubles, by the formulas of C++, wherever the answer is near its border. Search by the same steps as C++, because the place where the last step ends is the one that is seen.

Test a part with rays of the game, not made-up ones: a copy of the C++ game that asks both and writes down where they differ finds in one flight what a hundred thousand made-up rays do not.

## What makes Blood fast here

- `simd<T, N>` with `+ - * / < &` is AVX-512 up to 16 floats. Everything else on lanes is an op of `build.py`: one instruction each.
- An index into an array is checked. `& 63u64` with an array of 64 takes the check away.
- `room(512)` is memory on the stack with an address, for lanes that are written behind each other with `compress`.
- `sin` and `cos` of Blood's library bring large tables. `Native.cos` is the C library's.
- Gathers are slow on Zen 5. Four floats in a row for each lane and a transpose cost less.
- A search that takes the last thing it found waits for each answer before it can ask on. One that takes the first does not.
