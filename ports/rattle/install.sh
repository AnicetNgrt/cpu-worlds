#!/bin/sh
# install.sh FOLDER   checks a built Rattle against toolchain.sha256 and puts it into /opt/cpuw/rattle.
# Rattle has no releases. README.md says how the folder is made.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
cd "$1"
sha256sum -c --quiet "$here/toolchain.sha256"
sudo rm -rf /opt/cpuw/rattle; sudo mkdir -p /opt/cpuw/rattle
sudo cp --parents $(cut -c67- "$here/toolchain.sha256") /opt/cpuw/rattle
