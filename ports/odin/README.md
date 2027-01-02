# Odin

Build `dev-2026-12a` of 24 December 2026 from [Odin's releases](https://github.com/odin-lang/Odin/releases/download/dev-2026-12a/odin-linux-amd64-dev-2026-12a-christmas.tar.gz), sha256 `891edd28dd430925b1d22de0d73e731eb9a74d049bf16ee50244e970b94c00c3`. It is one archive without an installer. It links with the system's Clang.

```
ports/odin/build.sh OUT        # OUT/player and OUT/worker.json, run like the C++ player
```

| File | What |
| --- | --- |
| `install.sh` | The compiler, with its checksum |
| `build.py` | Runs [`../translate`](../translate/README.md), writes Odin, compiles about 1,600 files at once and links them. Only what changed is compiled again |
| `emit.py` | One function of the stream as one Odin procedure: registers are variables, lanes are `#simd`, jumps are labelled blocks and loops |
| `by-hand/` | Parts written by hand in Odin, see below |
| `stack.c` | 32 MB of stack for each thread, as in the C++ program |

The whole renderer runs in Odin, also the part that is written in Rattle for the live game. The bridges beside it, in C++, only reach the operating system and the C and C++ libraries.

**Parts by hand.** `by-hand/` is one package. `parts.tsv` names for each part the unit, the C++ function and the hash of the code it was written for, see [`by_hand.py`](../translate/by_hand.py). `build.py` leaves that function out of the translation and links the part in its place; if the game's code has changed, it says STALE and takes the translated function again. A line `// uses ALIAS UNIT C++NAME` gives a part a function or a table of the game under the name ALIAS.

**Limits and traps**

- `#simd[N]f32` takes N as a parameter, so one source gives 8 and 16 lanes. The features of the processor go on the procedure: `@(enable_target_feature = ...)`. Everything it calls must be `#force_inline` or have the same line, or wide values are passed through memory.
- Fused multiply-add is never automatic. Write `simd.fma`.
- Wake-ups in `core:sync` stay inside one process. Across processes they are lost without an error, which cost 100 ms per picture. Use `linux.futex` with no flags.
- A conversion to a vector type needs brackets: `(#simd[N]f32)(x)`.
- `#assert(size_of(...))` on every struct of `frame.h` found a wrong size at once. Keep them.
- The parser ends at 100 levels. A labelled block takes 2, a labelled loop 3. The game has jumps that nest up to 82 blocks deep, so `emit.py` lets half of them meet in one `switch`. One `switch` for the whole function would also work, but LLVM then takes minutes.
- `transmute` gives no constant. Write `f32(0h3f800000)`.
- LLVM's own functions can be called with `@(link_name="llvm.sqrt.v16f32")` in a `foreign` block with the calling convention `none`.
- LLVM 20 vectorizes loops wrongly whose index wraps within a few bits, as `row[(x + 1) & 127]`: it reads several numbers from there at once, also past the end. `emit.py` puts a call into such loops that keeps the vectorizer away and makes no machine code.
- `"contextless"` and `"odin"` pass `#simd[16]` numbers through memory, `"fast"` and `"c"` in registers. For the whole renderer it makes no difference in cycles.
- A comparison with a choice of the same two values is written as the processor's own `max` or `min`. LLVM makes one of `max(max(0, x), 0)` otherwise and forgets that the second one turns no number into 0: single wrong pixels at Rock island.
- `min` and `max` of the game are comparisons with a choice. Written as `simd_select(simd_lanes_gt(a, b), a, b)` they become one instruction, as chains of `? :` on single numbers they become masks and moves.
- In the walk through a tree the choice of the next box stays a branch. Chosen by masks it takes fewer instructions but more cycles, for the processor cannot fetch the next box before the comparison is finished.
- `-microarch:x86-64-v4` alone copies a struct in halves of 32 bytes. Whoever reads 64 bytes of it right after waits for the store to end. With `-target-features:-prefer-256-bit` it copies 64 bytes at a time: `material` has 2 such halves instead of 716. `znver4` does the same, but may use instructions that some machines of the benchmark do not have.
