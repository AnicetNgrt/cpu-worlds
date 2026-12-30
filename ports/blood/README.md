# Blood

Blood 0.0.28 from [its releases](https://github.com/anomalyco/blood/releases/download/v0.0.28/blood-0.0.28-linux-x86_64.tar.gz), sha256 `6722f48ec0407017595c0539682077132385607710f1657e3766884a6483365b`. 0.0.25, used before, can still be downloaded.

The installer at https://blood-lang.org/install.sh, read in full: it downloads the archive and a list of sums, compares, refuses archives with paths that lead outside, unpacks into `~/.blood/toolchains`, links it in `~/.blood/bin` and runs `--version` once. No sudo. `install.sh` here does the same into `/opt/cpuw/blood`.

**Speed:** as C++ with 8 lanes. There are no 16.

**Limits and traps**

- Vectors have 8 lanes of `f32` at most, so AVX-512 is out of reach. The best C++ is 1.8 times as fast for that reason alone.
- `f32x8.to_i32` goes lane by lane. Add 1.5 × 2²³ and read the low bits instead, see `as_bits`. `sqrt` is fine.
- A shared mapping can only be written one word at a time. Pictures go into it with `pwrite` on its file, which is one copy more.
- No clock for the processor time of the process. The benchmark measures from outside.
- `Fs.exists` can fail and needs `?`. No short names for types, and local names start with a small letter.
