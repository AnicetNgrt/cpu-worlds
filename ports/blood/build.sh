#!/bin/sh
# ports/blood/build.sh OUT: builds the program into the folder OUT.
set -eu
here=$(cd "$(dirname "$0")" && pwd); mkdir -p "$1"; out=$(cd "$1" && pwd)
export BLOOD_TOOLCHAIN=local BLOOD_CC=/opt/cpuw/llvm/bin/clang BLOOD_CPU=x86-64-v3
cd "$here" && /opt/cpuw/blood/blood build --opt 3 -o "$out/engine"
