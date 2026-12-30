# Odin

Build `dev-2026-12a` of 24 December 2026 from [Odin's releases](https://github.com/odin-lang/Odin/releases/download/dev-2026-12a/odin-linux-amd64-dev-2026-12a-christmas.tar.gz), sha256 `891edd28dd430925b1d22de0d73e731eb9a74d049bf16ee50244e970b94c00c3`. It is one archive without an installer. It links with the system's Clang.

**Speed:** as C++, within 6% with 8 and with 16 lanes.

**Limits and traps**

- `#simd[N]f32` takes N as a parameter, so one source gives 8 and 16 lanes. The features of the processor go on the procedure: `@(enable_target_feature = ...)`. Everything it calls must be `#force_inline` or have the same line, or wide values are passed through memory.
- Fused multiply-add is never automatic. Write `simd.fma`.
- Wake-ups in `core:sync` stay inside one process. Across processes they are lost without an error, which cost 100 ms per picture. Use `linux.futex` with no flags.
- A conversion to a vector type needs brackets: `(#simd[N]f32)(x)`.
- `#assert(size_of(...))` on every struct of `frame.h` found a wrong size at once. Keep them.
