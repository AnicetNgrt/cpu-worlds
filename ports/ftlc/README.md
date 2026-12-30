# FTLC

FTLC 0.5.7 from [rysana.com](https://rysana.com/ftlc/releases/0.5.7/ftlc-x64-linux), sha256 `b8077dbda8b938508c9f225ef264512b1f9ce184f72baf5b6abd67557f0de793`. It is one program and compiles C and C++, so `build.sh` takes the source in [`../cpp`](../cpp).

The installer at https://ftlc.sh, read in full: it asks for the newest version, downloads that one file and a list of sums, compares, and puts it in `~/.ftlc/bin`. No sudo, no change to the shell's settings. It cannot be told a version, so `install.sh` here fetches the file itself. 0.4.28, used before, can still be downloaded.

**Speed:** 1.9 times the cycles of Clang with 16 lanes, 1.5 times with 8.

**Limits and traps**

- No `__builtin_elementwise_sqrt` and no `__builtin_reduce_or`. Use the Intel intrinsics, which it has.
- It optimises across files. Two files that define the same name for 8 and for 16 lanes fail when linking, with `cannot convert vector(16) to vector(8)`. That is a mistake in the C++, and Clang does not report it.
- It stops inlining into a function whose locals pass 64 KB, and no option changes that. `__attribute__((always_inline))` does. In the scene 90,387 calls were left standing for this reason, sums of 16 lanes among them; `adapt.py` marks the small vector functions, 12,204 are left.
- A mask, or a GNU vector comparison, goes from the mask register to a normal one and back: `a<b?a:b` of 16 lanes is 21 instructions, with `_mm512_cmp_ps_mask` and `_mm512_mask_blend_ps` 8.
- A negative float cast to an unsigned number wraps round. g++ and Clang give the largest number there on a processor with AVX-512.
- `--facts=FILE` at the link says which calls it did not inline and why, and how large each function and its frame are. The link of the player takes up to 25 GB of memory.
- Two units with an inline function of the same name and other contents: it takes the one from the first unit for both, also where it inlines, and says nothing. The controls' `screen::by` then answered for the scene, and trees, clouds and waves were drawn the old way. `build.py` gives such names an ending of their own. `--facts` shows it: a function of the scene with calls that stand in another unit's file.
