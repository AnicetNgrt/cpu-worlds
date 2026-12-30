# Ports

The renderer in other languages. Each folder holds one: `install.sh` puts one exact version of its compiler into `/opt/cpuw` on a VM, `build.sh OUT` builds the [benchmark](../benchmark/README.md)'s player with it. A language joins the benchmark when it has a `build.sh`.

Pictures must match those of C++. Up to 2% slightly different, scattered pixels are fine.

C++ and FTLC read the same source. Odin, Rattle and Blood compile what [`translate/`](translate/README.md) makes from it.

How each language gets as fast as it can be: [SPEED.md](SPEED.md).
