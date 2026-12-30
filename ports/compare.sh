#!/bin/sh
# compare.sh OUT LANGUAGE...: the same picture from each OUT/LANGUAGE/engine: time, and how many bytes differ from the first and by how much.
set -eu
out=$1; shift; t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
python3 "$(dirname "$0")/camera.py" "$t/camera" 2.6
for lanes in 16 8; do
  for l; do
    printf '%s %s lanes ' "$l" $lanes
    CPUW_LANES=$lanes timeout 60 "$out/$l/engine" draw "$t/camera" "$t/$l" || { echo failed; continue; }
    [ -f "$t/first" ] || cp "$t/$l" "$t/first"
    python3 -c '
import sys
a, b = (open(f, "rb").read() for f in sys.argv[1:])
d = [abs(x - y) for x, y in zip(a, b) if x != y]
print(f"   {100 * len(d) / len(a):.4f}% of bytes differ, at most by {max(d, default=0)}" if len(a) == len(b) else "   wrong size")' "$t/first" "$t/$l"
  done
done
