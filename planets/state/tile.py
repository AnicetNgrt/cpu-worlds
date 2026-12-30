"""Reads planet tiles. `python3 tile.py file` prints every layer. Needs numpy. Format: contracts/planet-state.md."""
import pathlib, re, struct, sys
import numpy as np

CELLS, BORDER, SIDE = 256, 8, 272
TYPES = [np.dtype(t) for t in ('<f4', 'u1', 'i1', '<u2', '<i2')]
PLANETS = {'pelagos': 10_000_000, 'aurelia': 16_000_000, 'cinder': 1_420_000, 'vesper': 14_000_000, 'glacia': 11_000_000,
           'earth': 6_371_000, 'moon': 1_737_400, 'mars': 3_389_500}
_line = re.compile(r'^LAYER\((\d+), (\w+), (\w+), ([^,]+), ([^,]+), ([^,]+), (.*)\)$')
LAYERS = {int(m[1]): {'name': m[2], 'unit': m[6], 'meaning': m[7]}
          for m in map(_line.match, (pathlib.Path(__file__).parent / 'layers.def').read_text().splitlines()) if m}


class Tile:
    """tile['ground'] is a 272 x 272 float array [y, x] in the layer's unit; tile.inside('ground') is without the border."""

    def __init__(self, path):
        raw = pathlib.Path(path).read_bytes()
        magic, planet, self.face, self.level, _, self.x, self.y, cells, border, self.base, count, _ = struct.unpack_from('<8s4BIIHHdII', raw)
        if magic != b'CWTILE01' or cells != CELLS or border != BORDER:
            raise ValueError(f'{path}: not a version 1 tile')
        self.planet = list(PLANETS)[planet]
        self.cell_size = PLANETS[self.planet] * np.pi / 2 / (CELLS << self.level)
        self.raw, self.scale = {}, {}
        for i in range(count):
            number, kind, scale, offset, start = struct.unpack_from('<HB5xddQ', raw, 40 + 32 * i)
            if number in LAYERS:
                name = LAYERS[number]['name']
                self.raw[name] = np.frombuffer(raw, TYPES[kind], SIDE * SIDE, start).reshape(SIDE, SIDE)
                self.scale[name] = scale, offset

    def __contains__(self, name):
        return name in self.raw

    def __getitem__(self, name):
        if name not in self.raw:
            return np.zeros((SIDE, SIDE))
        scale, offset = self.scale[name]
        return self.raw[name].astype(float) * scale + offset

    def inside(self, name):
        return self[name][BORDER:-BORDER, BORDER:-BORDER]


if __name__ == '__main__':
    t = Tile(sys.argv[1])
    print(f'{t.planet} face {t.face} level {t.level} x {t.x} y {t.y}, base {t.base:.1f} m, cells of {t.cell_size:.3g} m')
    for n, l in LAYERS.items():
        if l['name'] in t:
            v = t.inside(l['name'])
            print(f"{l['name']:>16} {v.min():12.4g} {v.mean():12.4g} {v.max():12.4g}  {l['unit']}")
