# Rattle

Commit [`3237c14`](https://github.com/anthropics/rattle/tree/3237c1496bb7566637d2bacf51c67d8c984d4e56) of Rattle, a research preview, Apache-2.0. It has no releases: `bootstrap.sh` in its folder `rattle` builds the compiler in 4 to 6 hours on 12 cores. `install.sh` checks the result against [`toolchain.sha256`](toolchain.sha256) and puts it into `/opt/cpuw/rattle`.

`build.sh OUT` makes the player: [`translate/`](../translate/README.md) turns the C++ into streams, `write.py` turns those into Rattle source, `build.py` compiles and links. `build.py OUT cable traffic` takes only these units in Rattle and the rest from C++, to find what draws something wrong.

| File | What |
| --- | --- |
| `write.py` | Real loops and blocks instead of jumps, vectors stay vectors. A unit becomes parts of about 12,000 operations, each a crate with its own table of addresses, and a small crate `PART_d` that declares what other parts call. Functions that are the same in several towns are written once and get their unit's number as an argument, for its row of the table: 38.0 million operations become 15.8 |
| `px.rt` | What the generated code calls: memory, lanes, conversions, rounding |
| `start.cpp` | Fills each part's table of addresses before any other code runs |
| `build.py` | Compiles all parts at the same time and keeps what did not change, until no build used it for two days |
| `share.py` | Which share of the processor's time runs in Rattle code, from a `perf` recording |

The part of the game that is written in Rattle, `game/core`, is used as it is, not translated.

**State:** all units and towns run in Rattle. On 13 kinds of flights with all towns ready, all pictures are equal to C++ in every pixel. Still wrong are a few pixels in birch woods and caves, the same ones as in Odin: g++ and clang build something in the scene differently. On the flight arrival-aqueduct 93.5% of the processor's time is Rattle code, see `share.py`, and 1.1% C++ code of the program. The rest is C++ that sets up threads, files and the encoder, the bridge's own functions, the C library and the kernel.

**Time to build**, on 16 cores: 24 minutes from nothing, of which the translator takes 4, writing 1, compiling 18 and linking 1. What did not change is kept. Between two versions of the game that players had one after the other, 218 of 1,508 parts had to be compiled again, and the whole build takes about 9 minutes: 3 for the translator, 1 for writing, 4 for compiling and 1 for linking. The scene stands last in the list of units: what several units share is in the first of them, and with the scene there it was 667 parts, since the scene changes most. That only works because nothing in a part comes from a running number: functions are named after their C++ names, the names decide where a part ends, and the addresses are in tables that `start.cpp` fills. The linker refuses a part if a crate below it changed what it declares, so each part has a declaring crate of its own and not one for the whole unit.

Parts written by hand are in `by-hand/`, see [SPEED.md](../SPEED.md): the sand of dune fields, the pages of shadows and the craters. `write.py` puts a call of them in place of the translated function. Each does the sums of C++ in the same order, and a `mul_add` only where C++ has one. The first versions did not, were hardly faster, and put pictures over the limits.

Numbers between types take the shorter exact way in the source, not the processor's own operation: Rattle gives that only to loops of 16 turns and more over memory, and the way there and back costs what it saves. `px.rt` turns 32 bits into a float with 6 operations and back with 8, or with 2 each where `ranges` in `write.py` knows that the number has at most 22 bits and a sign. An `asm fn` cannot help, see the first limit below.

All frames of a function share one room on the stack, and an address at a fixed distance from another is written as that distance where it is used, see `addresses` in `write.py`. The compiler aligns each buffer of its own at run time, with 3 instructions, and keeps its address in a register or on the stack. The room itself is aligned to 64 only where a frame asks for more than the 16 the stack has anyway: that alignment too is made at run time.

What the time goes into, on the flight arrival-aqueduct: half of what the processor could issue stays empty because no instructions arrive, in C++ 30%. Waiting for memory and for sums is the same in both. Two halves of 8 lanes need twice the instructions of 16. For each instruction, Rattle's code misses the caches of code only 8% more often than C++. So fewer instructions help; another order of the functions was not tried. Jumps guessed wrong are 1% of the difference, so selections without jumps are not worth writing. On breadth-dune-field most of the surplus is traffic with the stack and other reading and writing: 34 of 90 G instructions a picture, in C++ 12 of 44.

A read that covers two writes just before it waits until both have reached the memory, about 14 cycles. The compiler takes 16 bytes at once where it copies 24, and points are mostly written number by number. So `write.py` writes copies of 16, 24, 40, 48, 56 and 72 bytes number by number too. Other copies and fills of a fixed size up to 255 bytes go as one value, `copy_all` and `fill_all` in `px.rt`: the library's fill takes a loop from 9 bytes on, its copy from 129 on. A function in `px.rt` that writes to memory has to stand in `WRITES` in `write.py`, or loads slip past it. The sine and the cosine of the same number come from one call. In the C library here it gives the same bits as two: for every number of 32 bits, and for 720 million of 64.

Tried and left out, because the time did not fall: arguments by reference, the footprint of waves by hand, conversions in loops of 64, loops written out by clang, more inlining by clang, joining products and sums in the whole program, constants read from memory at each use, another order of lines inside a block, and the crests of ridges by hand.

## Limits and traps

- **8 lanes, not 16.** The compiler makes x86-64-v3 code, so `write.py` keeps 16 lanes as two halves of 8 and joins them only where something needs all lanes at once. AVX-512 exists only inside an `asm fn`, and only in a proved program: its `logic/assembly/README.md` says "if just one does, or the program has foreign code, there is no verdict", and without a verdict the plain function runs instead. A program that calls C++ cannot be proved.
- A call from C++ into Rattle costs about 50 cycles, since it changes to Rattle's own stack. A call out to C costs about 30. So only what C++ calls gets a C name.
- Foreign data has no name in Rattle. Its addresses come from a table, and so do the bridge's functions. Declaring those by name in every part cost 4 s of compiling for each.
- C++'s variables for each thread have no name either, and a call to C++ for each address took 10% of the time. Now each thread asks C++ once for its thread pointer, and the table has the distances from there. Rattle's own thread variables stand in another block, at no fixed distance.
- The front end works on one thread and takes 1 s for about 2,000 lines. Parts of one unit call each other through `extern "Rattle"` and `#[unsafe(defines(...))]`, as fast as inside one crate but without inlining.
- A function with `defines` cannot be called by its own name.
- Casts of whole vectors between numbers with and without a point go lane by lane with a test of the range. `px.rt` computes on the bits instead, from whole numbers of 32 and 64 bits to f64 too: they are put into the lowest bits of a large f64, and that one is subtracted. `to_int_unchecked` tests the range too, and the cast without a test belongs to the library alone. From f64 to f32 the compiler has a packed form, but only its pass for loops uses it, so outside of them each lane goes alone.
- `select` is one operation only if the comparison stands in the same block, less than 24 lines before in the compiler's own code. Otherwise it is three, and if that holds for one half of 8 lanes but not for the other, all sums that hang on it fall apart into 128 bits. So `blend` in `px.rt` tests the mask once more. A choice between the two that were compared stays a `select`: it becomes one `vminps` or `vmaxps`.
- Outside of loops, a vector of 256 bits is read in two halves and joined, on purpose: the caller may just have stored it in halves.
- A mutable vector that is indexed lives on the stack. Use `to_array()[i]`.
- `unsafe { f() } & 1` at the start of a block is read as two statements. Put it in brackets.
- The library's atomics have no `from_ptr`.
- A variable declared without a value makes the front end follow it through all branches. The largest function took 190 s that way and takes 15 s with a value.
- What is declared in a block ends with it, also a buffer whose address went elsewhere. All frames stand at the top of their function.
- `as u64` gives 0 for a negative number. C++ promises nothing there, but pictures show it. The stream says what the C++ program does, see `fptoui` in the translator's README, and the `top_` functions in `px.rt` do it.
- To set one lane, `to_array()` and back goes through memory and stalls. `write.py` makes one `shuffle` or `from_array` from a chain of them. A lane whose number is known only at run time is set by a `select` that compares all lane numbers with it.
- The library's gathers, casts and permutes with a changing index go lane by lane. Only bytes have a real look-up, `swizzle_dyn_within::<16>`, and `choose16` and `choose32` in `px.rt` are made of it.
