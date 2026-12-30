#!/bin/sh
# Clang from LLVM's own release: download, compare the sha256, unpack what a C++ build needs into /opt/cpuw/llvm.
set -eu
v=23.1.8 sum=086f7f95f2273575072ad9adaabb5336eaa81ea3a9636543c08ef956de4e3d9e
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
curl -fsSL -o "$t/a" "https://github.com/llvm/llvm-project/releases/download/llvmorg-$v/LLVM-$v-Linux-X64.tar.xz"
echo "$sum  $t/a" | sha256sum -c --quiet
sudo rm -rf /opt/cpuw/llvm; sudo mkdir -p /opt/cpuw/llvm
xz -dc -T0 "$t/a" | sudo tar x -C /opt/cpuw/llvm --strip-components=1 --wildcards \
  '*/bin/clang*' '*/bin/lld' '*/bin/ld.lld' '*/bin/llvm-ar' '*/bin/llvm-ranlib' '*/bin/llvm-profdata' '*/bin/llvm-objdump' '*/lib/clang/*'
/opt/cpuw/llvm/bin/clang++ --version | head -1
