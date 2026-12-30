#!/usr/bin/env python3
"""camera.py OUT DISTANCE: writes one CpuwCamera (contracts/frame.h) that looks at a planet from DISTANCE radii, for `draw`."""
import math, struct, sys

far = float(sys.argv[2]) * 10000e3
head = struct.pack('<4IQQd3d4dd4I2I', 0x43505557, 1, 2, 0, 1, 0, 0.0, 0, 0, far, 0, 0, 0, 1, math.radians(50), 0, 0, 1, 1, 0, 0)
open(sys.argv[1], 'wb').write(head + bytes(256 * 72))
