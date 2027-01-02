# From the game's C++ to other languages

```sh
ports/translate/translate.py              # every unit
ports/translate/translate.py cable        # one. --list names them all
```

Runs on an Ubuntu 24.04 VM with clang 18, llvm-18-dev, g++ 13, libzstd-dev, libyuv-dev, libssl-dev, libjpeg-dev and libx264-dev, and for the core `rustup toolchain install nightly-2024-07-28 --profile minimal`. Units, files and flags are those of [`game/build.py`](../../game/build.py), plus the benchmark's `player` in place of the worker's way in. Only what changed is translated again.

Every unit becomes two things: a **stream**, all its functions in a form that is easy to turn into source of another language, and a **bridge**, an object with what is left. A language compiles the streams of all units, links them with all bridges, and has the player.

## What lies where

`~/cpuw-translate/units/NAME/` (or `$CPUW_TRANSLATE`), for `traffic`, `cable`, `scene`, `player`, `core`, every place and four small `places-...`:

| File | What |
| --- | --- |
| `functions.jsonl.zst` | The stream: one function a line, as JSON |
| `parts.tsv` | Pieces of the stream that can be unpacked alone, for work in parallel: first function, count, offset and length in the file, about how long it is unpacked, `base` and `cpu` |
| `signatures.jsonl` | Every function of the stream: `name`, `args`, `rets`, `export`, `ops` (how long it is) |
| `imports.jsonl` | Every function of the bridge that the stream calls: `name`, `args`, `ret`, and `symbol` if it only hands on to a plain C function that can be called from outside |
| `globals.jsonl` | The unit's data, by `base` and `index`, with its C++ `name` and `mark`, a hash of what it starts with |
| `bridge.o` | Data, C++ calling conventions, calls into the system. Has the unit's public C++ names. Calls the functions with `"export": true` |
| `input*.bc` | The LLVM code that all this was made from, one for each C++ file of the unit |
| `coverage.tsv`, `services.tsv` | Each function's C++ name and size. What each bridge function does, and how many places in the code call it |

Names: `pxf` functions, `pxe` a way in from C++ for a `pxf` whose own signature C++ cannot call, `pxc` bridge functions, `pxd` data, `pxv` distances of a thread's own data. After it comes the base, two or three digits for each C++ file, and a five-digit number. All names are different, so all units link into one program.

## A function

```json
{"name":"pxf2000007","export":false,"original":"_ZN...","rets":["i32"],"nargs":2,"types":["p","v16f32","v16i1","i32"],
 "blocks":[{"id":0,"ops":[{"op":"fcmp.olt","dst":2,"args":[["r",1],["k","v16f32","0"]]},{"op":"zext","dst":3,"args":[["r",2]]}],
            "term":{"op":"ret","args":[["r",3]]}}]}
```

`types` are the types of its registers. The first `nargs` are its arguments. Every register is written by one op, or on the edges into one block. `noinline` and `cold` are hints. `avx512`: C++ compiles this function for AVX-512, also in a unit whose `cpu` is less. Without that its lanes take twice the instructions.

**Types:** `p` address, `i1 i8 i16 i32 i64` whole numbers without a sign of their own, `f32 f64`, and 2, 4, 8, 16, 32 or 64 lanes of any of them, `v16f32`. An `i1` argument or result of a C call is a byte, 0 or 1.

**Values:** `["r",3]` a register. `["k","f32","1065353216"]` a constant by its bits, as a decimal number. For lanes either one number for all of them or a list. `["g",12]` the address of global 12 of this base: the symbol in `globals.jsonl`, or if that is empty, entry 12 of the table of addresses that the bridge function `pxa`BASE returns. The table has all globals, so a language that cannot name foreign data reads only the table.

**Ends of blocks:** `ret`, `br` with `edge`, `cbr` with `cond`, `yes`, `no`, `switch` with `cond`, `cases` `[[value, edge]...]` and `default`, `unreachable`. An edge has `to` and `copies` `[[register, value]...]`. All copies happen at once: read all values, then write.

A unit can have several source files, and two of them can hold different functions of one name: one weak, from a header, and one strong, usually a faster one. The linker takes the strong one for the whole unit, so the stream has only that one, and the other file calls it through the bridge.

## Ops

Lane by lane if the types have lanes. No contraction, no fast math, denormals stay. Where C++ has no defined result (a shift too far), any result is right, except in `fptoui` and `fptosi`.

| Op | What |
| --- | --- |
| `add sub mul and or xor shl lshr ashr udiv urem sdiv srem` | Whole numbers, wrapping. `lshr` brings in zeros, `ashr` the sign. In a `udiv` the divisor may be 0 only where the result is not used, but it must not trap: overflow checks |
| `fadd fsub fmul fdiv frem fneg fabs sqrt fma floor ceil ftrunc rint round copysign minnum maxnum` | `rint` to even, `round` away from zero. `minnum`, `maxnum` give the other one if one is no number |
| `smin smax umin umax uadd.sat usub.sat sadd.sat ssub.sat ctlz cttz ctpop bswap bitreverse fshl fshr` | `ctlz`, `cttz` of 0 is the width |
| `icmp.eq ne ult ule ugt uge slt sle sgt sge`, `fcmp.oeq ogt oge olt ole one ord ueq ugt uge ult ule une uno` | Gives `i1`. `o`: false if one is no number, `u`: true |
| `select` cond, a, b | cond is one `i1` for all, or lanes |
| `trunc zext sext fptrunc fpext uitofp sitofp fptoui fptosi ptrtoint inttoptr bitcast copy` | `bitcast` keeps the bits, also between `v16i1` and `i16`: lane 0 is the lowest bit |
| `fptoui` | What does not fit, as a negative number, becomes the largest number. That is what the processor's AVX-512 instruction gives. C++ promises nothing there, but pictures show it. Where the C++ program has no AVX-512, the stream spells out in other ops what it does instead |
| `fptosi fptosi.x86` | To `i32` or `i64` towards zero, and what does not fit becomes the smallest number. C++ promises that only for the second one, but pictures show both. A compiler that sees a `fptosi` and the way back may make a `ftrunc` of the two: that is wrong here |
| `fptosi.sat fptoui.sat` | Towards zero, and what does not fit becomes the nearest number there is. No number becomes 0 |
| `mask` | `v2i1`, `v4i1` or `v8i1` to the lowest bits of a wider whole number, the rest 0 |
| `splat` x, `extract` v, i, `insert` v, x, i | i is an `i64` |
| `shuffle` a, b, with `mask` | Lane k is lane `mask[k]` of a followed by b, -1 any. The result can have another number of lanes |
| `permute` v, idx and `permute2` a, b, idx | Lanes picked at run time, idx modulo the lanes there are |
| `permute.bytes` v, idx | In each 16 bytes for itself: byte `idx & 15`, or 0 if the highest bit of idx is set |
| `compress expand` x, mask, other | The lanes of the mask move together to lane 0, 1, ..., or from there to their places. `other` fills the rest |
| `mload.expand` p, mask, other; `mstore.compress` p, mask, x | The same from and to memory. Only as many lanes as the mask has touch it |
| `scalef` x, y | x times 2 to the power of floor(y) |
| `reduce.add mul and or xor smin smax umin umax minnum maxnum`, `reduce.fadd fmul` start, v | All lanes to one value. The last two in order, from lane 0. A sum that C++ leaves open, as `_mm512_reduce_add_ps`, does not come as one op: it is spelled out in halves, 8 lanes and 8, then 4 and 4, as g++ and clang do it |
| `ptradd` p, i64 | Bytes further. Also lanes of both |
| `frame` | `bytes` of room on the stack until the function returns, `align`. All stand at the start |
| `load` p, `store` p, x | `align` in bytes, often less than the type's. `i1` is a byte, and lanes of `i1` are a byte each |
| `mload` p, mask, other; `mstore` p, mask, x | Only the lanes of the mask touch memory, `other` fills the rest |
| `gather` ps, mask, other; `scatter` ps, mask, x | The same with an address for each lane |
| `memcpy memmove` to, from, n; `memset` to, byte, n | |
| `atomic.load store add sub and or xor xchg cmpxchg`, `fence` | `order`. `cmpxchg` p, old, new gives what was there |
| `call` | `name` of a function here or in the bridge. Several results go to `dsts`. If `imports.jsonl` has a `symbol` for that name, this plain C function can be called instead, with the same arguments. With `thread`, the call only asks where a variable of this thread lies. That is the thread's address (`%fs:0`) plus the signed 32-bit number at the symbol `thread`, which is much cheaper than the call |
| `calli` | Calls the C function whose address is the last argument. Or call the bridge function `name` with all arguments |
| `trap` | Ends the program |

`dst` is -1 where there is no result. Calls into the bridge and into exported functions follow the C calling convention of Linux and have no lanes: those go through memory, which the stream shows. A function with `"export": false` is only called from the same unit, in whatever way the language likes. If a function is split off into another object, it needs a name there.

The scene has the stars and part of the sky twice, as assembly and as C++. The stream has the C++, so that no language gets this work for nothing.

A function that names what it catches, as `catch (const std::bad_alloc&)`, does so here too: a store finds out by a throw that its page is full. Each call from it to C++ then goes through a bridge function that says what was thrown, and the destructors and the catch are plain code of the stream. Small functions that it calls are put into it for this, see `Catches` in [`stream.cpp`](stream.cpp). All other C++ exceptions end the program where they are thrown, also those that only a `catch (...)` would hold, because no language runs the destructors on their way.

Vectors are the source's own: clang's vectorizer and unroller are off, that is the language's work.

g++ builds the scene of the C++ player, and clang makes the stream. Where C++ leaves the result open, the two differ. `translate.py` prints a `WARNING` with file and line where two arguments of one call throw the same dice, see [`dice.py`](dice.py). The repair belongs in the game: give each throw a name before the call, the rightmost first, as g++ does it.

## What the bridge may do

Convert calls and reach the operating system and the C and C++ libraries. `services.tsv` shows what goes there. If something that draws shows up, add it to `stream.cpp` as an op.

## The part written in Rattle

`game/core` is Rattle's Rust dialect with Rust's lane types. A Rust compiler with the same LLVM reads it after four words are changed, see [`core.py`](core.py), so it becomes a unit like all others, `core`, with the names of [`entry.h`](../../game/core/entry.h). Languages other than Rattle compile this stream and do that work themselves. Its bridge brings Rust's own library for files, memory, locks and threads.
