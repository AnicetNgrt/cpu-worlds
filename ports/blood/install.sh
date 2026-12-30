#!/bin/sh
# Blood's release archive: download, compare the sha256, unpack into /opt/cpuw/blood.
# https://blood-lang.org/install.sh does the same into ~/.blood and adds links there.
set -eu
v=0.0.28 sum=6722f48ec0407017595c0539682077132385607710f1657e3766884a6483365b
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
curl -fsSL -o "$t/a" "https://github.com/anomalyco/blood/releases/download/v$v/blood-$v-linux-x86_64.tar.gz"
echo "$sum  $t/a" | sha256sum -c --quiet
sudo rm -rf /opt/cpuw/blood; sudo mkdir -p /opt/cpuw/blood
sudo tar xzf "$t/a" -C /opt/cpuw/blood
BLOOD_TOOLCHAIN=local /opt/cpuw/blood/blood --version
