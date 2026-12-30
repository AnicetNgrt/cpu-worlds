# C++

Clang 23.1.8 from [LLVM's release](https://github.com/llvm/llvm-project/releases/download/llvmorg-23.1.8/LLVM-23.1.8-Linux-X64.tar.xz), sha256 `086f7f95f2273575072ad9adaabb5336eaa81ea3a9636543c08ef956de4e3d9e`. `install.sh` checks that and unpacks the compiler, the linker and their headers. The C++ library is Ubuntu's.

`warmup.cpp` is the reference that the others are compared with. It is compiled twice, for 8 and for 16 lanes, and picks at the start. `CPUW_LANES=8` forces 8. Both draw the same bytes.

- The two builds must not share a name with different meaning. Everything that depends on the number of lanes is in a namespace without a name.
- `-ffp-contract=fast` allows fused multiply-add. All languages must use it at the same places, or edges differ.
