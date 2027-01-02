# Blood

Blood 0.0.28 from [its releases](https://github.com/anomalyco/blood/releases/download/v0.0.28/blood-0.0.28-linux-x86_64.tar.gz), sha256 `6722f48ec0407017595c0539682077132385607710f1657e3766884a6483365b`. 0.0.25, used before, compiles the same code as fast, with a little more memory.

The installer at https://blood-lang.org/install.sh, read in full: it downloads the archive and a list of sums, compares, refuses archives with paths that lead outside, unpacks into `~/.blood/toolchains`, links it in `~/.blood/bin` and runs `--version` once. No sudo. `install.sh` here does the same into `/opt/cpuw/blood`.

```sh
ports/blood/build.py --units traffic,cable    # these units as objects, in ~/cpuw-blood/units
ports/blood/build.py OUT                      # translate everything, compile it, link OUT/player
ports/blood/ops.py                            # every kind of op in the streams against LLVM and g++, on random numbers
ports/blood/copies.py                         # copies of lanes are copies, see the traps below
ports/blood/share.py PERF_DATA                # which share of the processor's time was Blood code
```

**State:** the whole player is Blood. On 23 kinds of flights, 30 pictures each, no picture was wrong against C++ of the same commit: four flights had single pixels off by 1, the others none. It needs 1.03 times the processor cycles of C++ (`3368ee7`, 20 flights, each three times and in turn with C++: 0.91 to 1.23 by flight, 1.02 to 1.03 in each round) and 1.05 times its instructions. The three flights to towns on the Moon are 6 to 17% behind, in the middle of their rounds. Of the time while it draws, 79% is Blood code, 10% glibc's mathematics, 6% the kernel, 3% the bridge, and the rest OpenMP and copies of memory ([`share.py`](share.py), five flights, `8218b7c`). `build.sh` gives it to the benchmark.

A whole build takes 45 minutes on 16 cores and 15 GB of memory, the translation included. Objects of the last two days are kept in `~/cpuw-blood`, so the next one is shorter.

## From the stream to objects

1. [`emit.py`](emit.py) writes the functions of [`../translate`](../translate/README.md) as Blood packages of about 9,000 ops. A function with a single caller is in the package of that one, and what only its own package calls has no name outside, so LLVM puts functions into each other as in C++. All arithmetic, loops, loads and stores are Blood source.
2. `blood build --emit ir` compiles a package to LLVM code. A library with `@export` would put a wrapper with `setjmp` around every call.
3. [`build.py`](build.py) puts the package's pieces together, gives the functions their plain names, and lets Blood's own C compiler and flags make the object.

Step 3 also changes what Blood cannot say:

- Every read and write through an address checks for null. The check becomes a promise to LLVM that it is not null, as in C++.
- The address of a local variable, of the game's data, of a thread's own data, and atomics on an address are small functions in LLVM code.
- What C++ calls unreachable is unreachable, not a check.
- `sin` and its like only give back a number. So LLVM makes one `sincos` of the two for one angle, as in C++.
- A function with `avx512` in the stream is compiled for that, also in the towns, which are for AVX2. Its lanes are then one register, not two.
- Blood hands lanes from function to function through memory. `handed` makes them arguments and results in registers, as in C++.
- Blood hands an address on as a number, and adds to it as to a number. Then LLVM must take every place on the stack whose address was lent to a function for the memory behind any other address. `handed` and `blood_move` make pointers of them.
- Blood's functions keep a frame pointer and feel their way down the stack page by page. C++'s do not, so here they do not either.
- A local variable whose address is taken stays in use until its function returns.
- Gathers, permutes, masked loads, rounding of lanes and conversions are written lane by lane in `emit.py`, and [`lanes.py`](lanes.py) has the one instruction that each of them is. `ops.py --long` checks that both do the same.
- A lookup in one table stays the table and a short number for each lane. Written out as 16 addresses it no longer fits in one register, and LLVM made two lookups of one.
- The larger of two floats is the processor's instruction. As a comparison and a choice, LLVM 18 makes a single one of `max(max(0, x), 0)`, which is wrong where `x` is not a number: single pixels of a town on Glacia then differed from C++.

Objects are kept by a hash of their source and of everything that makes objects from it.

## Limits and traps

- `simd<f32, 16>` and wider work, with `+ - * / < &`, `read` and `write`, and become AVX-512. Only the library's functions (`select`, `splat`, `lane`) stop at 8 lanes of `f32` and 4 of `f64`. `emit.py` writes the missing ones.
- `f32x8.to_i32` goes lane by lane. `sqrt` is fine.
- At most 512 levels of nesting, and each variable in sight counts as one. `emit.py` moves registers into a struct where that is not enough.
- `let a = b` gives lanes (`simd`) a second name, not a copy. A later write to `a` is then in `b` too, so a loop started its second round with the values that the first had left. `a = b` copies. `emit.py` writes `let a = 0`, then `a = b`. Whole numbers and floats are copied by `let` as well.
- An argument of 16 lanes goes to a function by address. If it is a field of a struct, LLVM keeps the whole struct in memory: a large function then took 144 s to compile instead of 32. `emit.py` copies such a field out first.
- `memcpy` declared as a C function with addresses as whole numbers is a real call, even for 24 bytes, because LLVM does not know it by that form. That took 12% of the time. `blood_memcpy` and its like in `build.py` are LLVM's own operations.
- A `defer` costs work after every call, for when the program fails. `emit.py` writes none.
- C++ does not say what becomes of a float that does not fit into a whole number, and the game has such numbers: a negative time as an unsigned one. Blood gives the nearest number, the processor something else, and not the same with AVX-512 as without. `emit.py` writes what g++ makes for the unit's processor.
- A shared mapping can only be written one word at a time. Pictures go into it with `pwrite` on its file, which is one copy more.
- No clock for the processor time of the process. The benchmark measures from outside.
- `Fs.exists` can fail and needs `?`. No short names for types, and local names start with a small letter. No labels on loops.
