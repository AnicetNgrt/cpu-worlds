# Ports

The engine core in five languages. Each folder holds one language: `install.sh` puts one exact version of its compiler into `/opt/cpuw` on a VM, `build.sh OUT` builds one program, `OUT/engine`, that takes the same input as the C++ core and draws the same picture. Up to 2% slightly different, scattered pixels are fine.

FTLC compiles C and C++, so it starts from the C++ core. The other three are real ports. Start porting only when the engine is chosen and stable.

Until then every folder holds a **warm-up**: one planet with a noisy surface and a thin air, 1920 × 1080, on all cores. It proves what a port needs: threads, wide vectors, the shared memory of [`frame.h`](../contracts/frame.h), files. It says nothing about the engine's speed.

```
engine draw CAMERA PICTURE       # one CpuwCamera in, one I420 picture out, prints the time
engine serve --workers FILE      # as the live game runs it
ports/compare.sh OUT cpp odin    # speed and differing bytes of OUT/<language>/engine
```

| Warm-up, 120 pictures, 30 December 2026 | 16 lanes, AVX-512 | 8 lanes, AVX2 | Bytes unlike C++ |
| --- | --- | --- | --- |
| C++ | 50 pictures/s | 29 | 0 between its own two |
| FTLC | 27 | 20 | 0.0015%, by 3 at most |
| Odin | 52 | 27 | 0.0039%, by 3 at most |
| Blood | no 16 lanes | 28 | 0.0038%, by 3 at most |
| Rattle | not yet | | |

Speed as in the [benchmark](../benchmark/README.md#speed-on-shared-hosts), on one VM. Two rounds agreed within 2%.
