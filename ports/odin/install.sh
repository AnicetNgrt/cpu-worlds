#!/bin/sh
# Odin's monthly build: download, compare the sha256, unpack into /opt/cpuw/odin. It links with the system's clang.
set -eu
v=dev-2026-12a sum=891edd28dd430925b1d22de0d73e731eb9a74d049bf16ee50244e970b94c00c3
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
curl -fsSL -o "$t/a" "https://github.com/odin-lang/Odin/releases/download/$v/odin-linux-amd64-$v-christmas.tar.gz"
echo "$sum  $t/a" | sha256sum -c --quiet
sudo rm -rf /opt/cpuw/odin; sudo mkdir -p /opt/cpuw/odin
sudo tar xzf "$t/a" -C /opt/cpuw/odin --strip-components=1
/opt/cpuw/odin/odin version
