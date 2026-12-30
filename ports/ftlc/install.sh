#!/bin/sh
# clang's own libraries, for order.cpp. And FTLC, which is one program. https://ftlc.sh always takes the newest, so this fetches one release from the same place.
set -eu
sudo NEEDRESTART_SUSPEND=1 DEBIAN_FRONTEND=noninteractive apt-get install -y -q libclang-18-dev llvm-18-dev clang-18
v=0.5.7 sum=b8077dbda8b938508c9f225ef264512b1f9ce184f72baf5b6abd67557f0de793
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
curl -fsSL -o "$t/ftlc" "https://rysana.com/ftlc/releases/$v/ftlc-x64-linux"
echo "$sum  $t/ftlc" | sha256sum -c --quiet
sudo install -D -m 755 "$t/ftlc" /opt/cpuw/ftlc/ftlc
/opt/cpuw/ftlc/ftlc --version | head -1
