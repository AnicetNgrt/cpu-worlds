#!/usr/bin/env python3
"""Exercise the actual camera exporter and offline settlement manifest filter."""
import json
import math
import os
from pathlib import Path
import subprocess
import sys
import tempfile

game = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(game / 'draw'))
import draw

with tempfile.TemporaryDirectory() as name:
    root = Path(name)
    eye = dict(body=0, t=72411, pos=[-17, -10, 48], eye=[0, 0, 12], tanHalf=.001,
               forward=[0, 0, -1], right=[1, 0, 0], up=[0, 1, 0])
    (root / 'pose').write_text(json.dumps(eye))
    (root / 'views').write_text('orbit camera pose\n')
    subprocess.run(['node', game / 'draw/views.mjs', 'cameras', '0', 'views', 'charts.json'],
                   cwd=root, env={**os.environ, 'PERI_COMPACT': '1', 'PERI_TRAVEL': '1',
                                  'GAME_SERVER': str(game / 'server')}, check=True)
    records = json.loads((root / 'charts.json').read_text())
    here = records[0][0]
    assert here[0] == [0, 0, 12e6] and here[1] == [0, 0, -1]
    # The moon shares its parent chart. Other worlds have their own rotation.
    assert records[0][2][0] == [-12e6, -13e6, 24e6]
    assert math.isclose(math.hypot(*records[0][4][1]), 1.)
    assert records[0][4][1] != here[1]
    rows = []
    def place(label, x, z, half):
        dest = root / label
        dest.mkdir()
        (dest / 'place.txt').write_text(f'origin {x} 0 {z} 0\n')
        (dest / 'settings.txt').write_text('' if half is None else f'PERI_PLACE_HALF={half}\n')
        rows.append(f'place {label} {label}\n')
    place('focused', 0, 10e6, 10)        # 2,000 km away
    place('occluded', 0, -10e6, 1000)
    place('unknown', 0, -10e6, None)
    place('large', 80000, 10e6, 90000)   # near edge is visible
    place('small', 80000, 10e6, 270)     # the same centre, outside
    (root / 'index').write_text(''.join(rows))
    file = draw.visible(root / 'cameras', root / 'index', root)
    assert [s.split()[1] for s in Path(file).read_text().splitlines()] == ['focused', 'unknown', 'large']
    # Uncertain camera frames must admit candidates.
    assert draw.seen((root / 'cameras').read_bytes()[64:], None, [0, 0, -10e6], 1)
print('Orbital zoom, world transforms, bounds, occlusion and unknown extents verified.')
