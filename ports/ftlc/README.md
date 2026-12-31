# FTLC

FTLC 0.5.7 from [rysana.com](https://rysana.com/ftlc/releases/0.5.7/ftlc-x64-linux), sha256 `b8077dbda8b938508c9f225ef264512b1f9ce184f72baf5b6abd67557f0de793`. It is one program and compiles C and C++, so `build.sh` takes the source in [`../cpp`](../cpp).

The installer at https://ftlc.sh, read in full: it asks for the newest version, downloads that one file and a list of sums, compares, and puts it in `~/.ftlc/bin`. No sudo, no change to the shell's settings. It cannot be told a version, so `install.sh` here fetches the file itself. 0.4.28, used before, can still be downloaded.

**Speed:** 1.09 to 1.21 times the cycles of the C++ that players get, on three flights; 1.42 on one along an aqueduct.

**Limits and traps**

- No `__builtin_elementwise_sqrt` and no `__builtin_reduce_or`. Use the Intel intrinsics, which it has.
- It optimises across files. Two files that define the same name for 8 and for 16 lanes fail when linking, with `cannot convert vector(16) to vector(8)`. That is a mistake in the C++, and Clang does not report it.
- It stops inlining into a function whose locals pass 64 KB, and no option changes that. `__attribute__((always_inline))` does. In the scene 90,387 calls were left standing for this reason, sums of 16 lanes among them; `adapt.py` marks the small vector functions, 12,204 are left.
- It inlines nothing more into a function of 4000 instructions of its own, however small the other is. A third of the time went to functions of at most 400 instructions. `small.py` marks each function and lambda whose body has at most 400 characters, 15,000 of them: 1 to 5% fewer cycles.
- A struct of more than 64 bytes is copied in halves of 32 bytes, also when its parts are read as 64 bytes right after. The processor then waits for the store to end. `V`, three vectors of 16 lanes, therefore copies its three parts itself: `planetSurface` takes 10 to 30% less time, whole flights 2 to 4% fewer cycles. `-mprefer-vector-width=512` does not change this.
- A mask, or a GNU vector comparison, goes from the mask register to a normal one and back: `a<b?a:b` of 16 lanes is 21 instructions, with `_mm512_cmp_ps_mask` and `_mm512_mask_blend_ps` 8.
- A negative float cast to an unsigned number wraps round. g++ and Clang give the largest number there on a processor with AVX-512.
- `--facts=FILE` at the link says which calls it did not inline and why, and how large each function and its frame are. The link of the player takes up to 25 GB of memory.
- Two units with an inline function of the same name and other contents: it takes the one from the first unit for both, also where it inlines, and says nothing. The controls' `screen::by` then answered for the scene, and trees, clouds and waves were drawn the old way. `build.py` gives such names an ending of their own, and `twins.py` stops the build when it finds another pair. It compares functions, not data, macros or templates of the standard library.
- `__m512` and a GNU vector of 16 floats are two types here, one type in g++ and Clang. `adapt.py` gives `F` a value that turns into either, so new code of the game may mix them.
- A variable declared without a value and set in two branches, where the source ensures that one of them is always taken: at `-O3` FTLC can take its value from an earlier turn of the loop. `-O0` is right, no other option helps. The snow under a town was 6 cm off. `adapt.py` lets every `F` begin at 0. `delta` in `planetSurface<false,4>` of `fields.hpp` shows it.
