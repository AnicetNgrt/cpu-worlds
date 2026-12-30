#!/bin/sh
# build.sh OUT   the same source as C++, compiled and linked by FTLC
exec python3 "$(dirname "$0")/build.py" "$1"
