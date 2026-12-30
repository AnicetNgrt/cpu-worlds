# Rattle

Commit [`3237c14`](https://github.com/anthropics/rattle/tree/3237c1496bb7566637d2bacf51c67d8c984d4e56) of Rattle, a research preview, Apache-2.0. It has no releases: `bootstrap.sh` in its folder `rattle` builds the compiler in 4 to 6 hours on 12 cores. `install.sh` checks the result against [`toolchain.sha256`](toolchain.sha256) and puts it into `/opt/cpuw/rattle`.

`build.sh OUT` makes the player: [`translate/`](../translate/README.md) turns the C++ into streams, `write.py` turns those into Rattle source, `build.py` compiles and links. `build.py OUT cable traffic` takes only these units in Rattle and the rest from C++, to find what draws something wrong.

| File | What |
| --- | --- |
| `write.py` | Real loops and blocks instead of jumps, vectors stay vectors. A unit becomes a crate `UNIT_d` with what its parts share, and parts of about 12,000 operations. Functions that are the same in several towns are written once and get a table of their unit's addresses as an argument: 38.0 million operations become 15.8 |
| `px.rt` | What the generated code calls: memory, lanes, conversions, rounding |
| `start.cpp` | Fills each unit's tables of addresses before any other code runs |
| `build.py` | Compiles all parts at the same time and keeps what did not change |
| `share.py` | Which share of the processor's time runs in Rattle code, from a `perf` recording |

The part of the game that is written in Rattle, `game/core`, is used as it is, not translated.

**State:** all units and towns run in Rattle. `build.sh` takes about 20 minutes on 16 cores and 9 GB of memory. The flight arrival-aqueduct has all 30 pictures equal to C++ in every pixel when only its own town is ready. With the town `gorge` three are wrong, in Odin the same pixels with the same values, so the fault lies in the shared translation. On that flight 93.5% of the processor's time is Rattle code, see `share.py`, and 1.1% C++ code of the program. The rest is C++ that sets up threads, files and the encoder, the bridge's own functions, the C library and the kernel.

Parts written by hand are in `by-hand/`, see [SPEED.md](../SPEED.md): the sand of dune fields, the pages of shadows and the craters. `write.py` puts a call of them in place of the translated function. Each does the sums of C++ in the same order, and a `mul_add` only where C++ has one. The first versions did not, were hardly faster, and put pictures over the limits.

Tried and left out, because the time did not fall: loops written out by clang, more inlining by clang, joining products and sums in the whole program, constants read from memory at each use, another order of lines inside a block, and the crests of ridges by hand.

## Limits and traps

- **8 lanes, not 16.** The compiler makes x86-64-v3 code, so `write.py` keeps 16 lanes as two halves of 8 and joins them only where something needs all lanes at once. AVX-512 exists only inside an `asm fn`, and only in a proved program: its `logic/assembly/README.md` says "if just one does, or the program has foreign code, there is no verdict", and without a verdict the plain function runs instead. A program that calls C++ cannot be proved.
- A call from C++ into Rattle costs about 50 cycles, since it changes to Rattle's own stack. A call out to C costs about 30. So only what C++ calls gets a C name.
- Foreign data has no name in Rattle. Its addresses come from a table.
- C++'s variables for each thread have no name either, and a call to C++ for each address took 10% of the time. Now each thread asks C++ once for its thread pointer, and the table has the distances from there. Rattle's own thread variables stand in another block, at no fixed distance.
- The front end works on one thread and takes 1 s for about 2,000 lines. Parts of one unit call each other through `extern "Rattle"` and `#[unsafe(defines(...))]`, as fast as inside one crate but without inlining.
- A function with `defines` cannot be called by its own name.
- Casts of whole vectors between numbers with and without a point go lane by lane with a test of the range. `px.rt` computes on the bits instead.
- A mutable vector that is indexed lives on the stack. Use `to_array()[i]`.
- `unsafe { f() } & 1` at the start of a block is read as two statements. Put it in brackets.
- The library's atomics have no `from_ptr`.
- A variable declared without a value makes the front end follow it through all branches. The largest function took 190 s that way and takes 15 s with a value.
- What is declared in a block ends with it, also a buffer whose address went elsewhere. All frames stand at the top of their function.
- `as u64` gives 0 for a negative number. C++ promises nothing there, but pictures show it. The stream says what the C++ program does, see `fptoui` in the translator's README, and the `top_` functions in `px.rt` do it.
- To set one lane, `to_array()` and back goes through memory and stalls. `write.py` makes one `shuffle` or `from_array` from a chain of them.
- The library's gathers, casts and permutes with a changing index go lane by lane.
