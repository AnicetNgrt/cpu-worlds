# Rattle

Commit [`3237c14`](https://github.com/anthropics/rattle/tree/3237c1496bb7566637d2bacf51c67d8c984d4e56) of Rattle, a research preview, Apache-2.0. It has no releases: `bootstrap.sh` in its folder `rattle` builds the compiler in 4 to 6 hours on 12 cores. `install.sh` checks the result against [`toolchain.sha256`](toolchain.sha256) and puts it into `/opt/cpuw/rattle`.

`build.py OUT` makes the player: [`translate/`](../translate/README.md) turns the C++ into streams, `write.py` turns those into Rattle source, `build.py` compiles and links. `build.py OUT cable traffic` takes only these units in Rattle and the rest from C++, to find what draws something wrong.

| File | What |
| --- | --- |
| `write.py` | Real loops and blocks instead of jumps, vectors stay vectors. A unit becomes a crate `UNIT_d` with what its parts share, and parts of about 12,000 operations |
| `px.rt` | What the generated code calls: memory, lanes, conversions, rounding |
| `start.cpp` | Hands each unit the addresses of its data before any other code runs |
| `build.py` | Compiles all parts at the same time and keeps what did not change |
| `share.py` | Which share of the processor's time runs in Rattle code, from a `perf` recording |

The part of the game that is written in Rattle, `game/core`, is used as it is, not translated.

**State:** `scene`, `player`, `cable`, `traffic`, the town of the aqueduct and four sets of places run in Rattle, linked with C++ for the other towns. `traffic` alone in Rattle draws four pictures of one flight equal to C++ in every pixel. All towns are not built yet, so there is no `build.sh` and Rattle is not in the benchmark.

## Limits and traps

- **8 lanes, not 16.** The compiler makes x86-64-v3 code, so `f32x16` becomes two 8-lane registers. AVX-512 exists only inside an `asm fn`, and only in a proved program: its `logic/assembly/README.md` says "if just one does, or the program has foreign code, there is no verdict", and without a verdict the plain function runs instead. A program that calls C++ cannot be proved.
- A call from C++ into Rattle costs about 50 cycles, since it changes to Rattle's own stack. A call out to C costs about 30. So only what C++ calls gets a C name.
- Foreign data has no name in Rattle. Its addresses come from a table.
- The front end works on one thread and takes 1 s for about 2,000 lines. Parts of one unit call each other through `extern "Rattle"` and `#[unsafe(defines(...))]`, as fast as inside one crate but without inlining.
- A function with `defines` cannot be called by its own name.
- Casts of whole vectors between numbers with and without a point go lane by lane with a test of the range. `px.rt` computes on the bits instead.
- A mutable vector that is indexed lives on the stack. Use `to_array()[i]`.
- `unsafe { f() } & 1` at the start of a block is read as two statements. Put it in brackets.
- The library's atomics have no `from_ptr`.
- A variable declared without a value makes the front end follow it through all branches. The largest function took 190 s that way and takes 15 s with a value.
- What is declared in a block ends with it, also a buffer whose address went elsewhere. All frames stand at the top of their function.
- `traffic` turns negative numbers into unsigned 64-bit ones. C++ does not define that and its x86-64-v3 code wraps them. Rattle's `as u64` gives 0, which moved up to 28 pixels per picture. `wrap64` in `px.rt` does what the processor does.
