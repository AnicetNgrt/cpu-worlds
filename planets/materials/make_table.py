"""Measured spectra -> table.hpp. Run on a VM: make_table.py <USGS library folder> > table.hpp
Light in a powder or a rock: R = 1 + k - sqrt(k^2 + 2k), k = absorption / scattering (Kubelka and Munk). k of a mix is the mean of the k's.
Recipes are volume shares of minerals, typical modes from petrology textbooks. Grain sizes: Hunt-Salisbury .3B 74-250 um, .4B 250-1200 um, .6 a solid piece."""
import sys
import numpy as np
from spectra import Library, rgb

lib = Library(sys.argv[1])
to_k = lambda r: (1 - r) ** 2 / (2 * r)
to_r = lambda k: 1 + k - np.sqrt(k * k + 2 * k)
MINERAL = {
    'quartz': 'Quartz_GDS74', 'pink': r'Microcline_HS151\.[46]', 'white': r'(Microcline_HS103|Albite_HS66)\.[46]', 'grey': r'Labradorite_HS17\.[34]',
    'pale': r'Anorthite_HS349\.[34]', 'mica': r'Biotite_(HS28|WS660)', 'horn': r'Hornblende_HS177\.[34]', 'augite': 'Augite_WS5', 'olivine': r'Olivine_GDS70\.[ab]',
    'bronzite': r'Bronzite_HS9\.4B_ASD', 'iron': r'Magnetite_HS(78|195)\.3B', 'silver': 'Muscovite_GDS(111|116)', 'chlorite': r'Chlorite_SMR-13\.[ab]', 'clay': 'Illite_IMt-1.a',
    'white_clay': 'Kaolinite_CM9', 'calcite': 'Calcite_HS48', 'limestone': 'Limestone_CU02', 'rust': r'Goethite_WS(219|220)', 'red': r'Hematite_GDS69\.g', 'soot': 'BurnArea_Top',
    'phyllite': 'Chlorite_Phyllite', 'tuff': 'Hydrated_Volc_Tuff', 'opal': 'Opalized_Tuff', 'serpentine': r'Serpentine_HS8\.4B', 'halite': r'Halite_HS433\.[46]', 'sulfur': 'Sulfur_GDS94',
    'basalt': 'Basalt_fresh', 'old_basalt': 'Basalt_weathered', 'pyroxene_basalt': 'Pyroxene_Basalt', 'gypsum': r'Gypsum_HS333\.4B', 'mud': 'Stonewall_Playa_Dry', 'ice': 'H2O-Ice'}
spectrum = {n: lib.mean(p) for n, p in MINERAL.items()}
spectrum['earth'] = to_r(.35 * to_k(spectrum['clay']) + .65 * to_k(spectrum['mud']))  # clay as it is found outside, with some iron


def mix(across=1., **shares):
    """across: how much of the light passes from grain to grain. 1 fine rock or powder, 0 large flat crystals."""
    total = sum(shares.values())
    k = sum(s * to_k(spectrum[n]) for n, s in shares.items()) / total
    area = sum(s * spectrum[n] for n, s in shares.items()) / total
    return across * to_r(k) + (1 - across) * area


# rock: (fresh, weathered rind, its sand at 0.25 mm)
quartz_sand = dict(quartz=94, rust=1.2, red=.3, earth=5)
ROCKS = {
    'unknown': (mix(.5, quartz=25, white=40, grey=15, mica=12, horn=8), mix(quartz=30, white=40, mica=10, horn=8, rust=5), mix(quartz=60, white=30, mica=5, rust=2)),
    'granite': (mix(.5, quartz=28, pink=22, white=36, mica=10, horn=4), mix(.7, quartz=28, pink=22, white=34, mica=10, horn=4, rust=3), mix(quartz=60, pink=20, white=15, mica=3, rust=1.2)),
    'basalt': (mix(basalt=1), mix(old_basalt=1), mix(basalt=70, olivine=12, augite=18)),
    'gneiss': (mix(.5, quartz=28, white=38, grey=10, mica=16, horn=8), mix(.7, quartz=28, white=36, grey=10, mica=15, horn=8, rust=3), mix(quartz=58, white=28, mica=9, horn=3, rust=1.2)),
    'schist': (mix(.5, quartz=28, silver=34, mica=22, chlorite=16), mix(.7, quartz=28, silver=32, mica=20, chlorite=14, rust=6), mix(quartz=60, silver=28, mica=8, rust=2)),
    'slate': (mix(clay=52, quartz=25, chlorite=18, iron=3, soot=2), mix(earth=54, quartz=25, chlorite=14, iron=2, rust=5), mix(earth=55, quartz=30, chlorite=12, rust=3)),
    'sandstone': (mix(quartz=88, white=6, rust=2.2, red=.5), mix(quartz=80, white=6, rust=5, red=1.2, soot=.5), mix(**quartz_sand)),
    'shale': (mix(clay=68, quartz=26, iron=3, soot=3), mix(earth=70, quartz=24, rust=5), mix(earth=62, quartz=34, rust=3)),
    'limestone': (.5 * mix(limestone=1) + .5 * mix(calcite=94, clay=5, rust=.5, soot=.8), mix(calcite=88, earth=8, rust=1, soot=2.2), mix(calcite=90, earth=6, rust=1)),
    'conglomerate': (mix(.6, quartz=55, white=15, basalt=10, clay=15, rust=2.5), mix(quartz=52, white=15, basalt=10, earth=15, rust=5), mix(quartz=70, white=12, basalt=8, earth=5, rust=2)),
    'quartzite': (mix(quartz=97, silver=2, rust=.5), mix(quartz=94, rust=2.6, red=.4), mix(quartz=98, rust=.6)),
    'andesite': (mix(.8, grey=60, horn=18, augite=15, iron=4), mix(grey=56, horn=17, augite=15, iron=4, rust=5), mix(grey=65, augite=15, horn=12, rust=2)),
    'gabbro': (mix(.5, grey=52, augite=32, olivine=8, iron=6), mix(.7, grey=50, augite=30, olivine=6, iron=5, rust=6), mix(grey=52, augite=30, olivine=12, iron=4)),
    'peridotite': (mix(.7, olivine=65, bronzite=20, serpentine=10, iron=3), mix(olivine=40, bronzite=20, serpentine=15, iron=2, rust=16), mix(olivine=78, bronzite=16, iron=2)),
    'tuff': (mix(tuff=70, opal=30), mix(tuff=90, rust=4, soot=.6), mix(tuff=70, opal=30)),
    'obsidian': (np.full(36, .045), mix(tuff=30, basalt=70), mix(tuff=40, basalt=60)),
    'anorthosite': (mix(.5, pale=92, augite=6, iron=1), mix(.7, pale=88, augite=8, iron=3), mix(pale=92, augite=6, iron=1)),
    'impact_breccia': (mix(.6, pale=48, grey=20, augite=20, iron=5), mix(pale=40, grey=18, augite=24, iron=12), mix(pale=42, grey=18, augite=24, iron=11)),
    'water_ice': (None, None, None), 'salty_ice': (None, None, None),
    'sulphur': (mix(sulfur=98, basalt=2), mix(sulfur=84, basalt=10, rust=2), mix(sulfur=95, basalt=5)),
    'marble': (mix(calcite=97, limestone=3), mix(calcite=94, earth=3, rust=.5, soot=.8), mix(calcite=96, limestone=4)),
    'chalk': (mix(calcite=98, clay=2), mix(calcite=93, earth=5, rust=.5, soot=.4), mix(calcite=96, earth=4)),
    'salt': (mix(halite=90, gypsum=10), mix(halite=80, gypsum=8, earth=10, rust=1), mix(halite=85, gypsum=15))}
OTHER = {
    'humus': to_r(.3 * to_k(spectrum['soot']) + .7 * to_k(lib.mean('(Willow_Dead|wrack_DWV3)'))), 'dust': mix(mud=75, white_clay=10, quartz=15), 'ash': mix(tuff=35, basalt=65), 'moon_dust': mix(pale=30, grey=18, augite=25, iron=27),
    'sulphur_crust': mix(sulfur=97, gypsum=3), 'salt_crust': mix(halite=60, gypsum=38, clay=2), 'varnish': lib.mean('Desert_Varnish'), 'lava_glass': np.full(36, .045),
    'lichen_grey': lib.mean('Lichen_Xanthoparmelia'), 'lichen_dark': lib.mean('Lichen_Licedea'), 'lichen_orange': lib.mean('Lichen_Xanthoria'),
    'leaf': lib.mean('(Aspen_Leaf|Maple_Leaves|Oak-Leaf-1)'), 'needle': lib.mean('(Blue_Spruce|ES-Needls|LP-Needles-3)'), 'grass': lib.mean('Lawn_Grass_GDS91_green'), 'dry_grass': lib.mean('(Grass_Golden|Grass_AETR)'),
    'litter': lib.mean('(Willow_Dead|wrack_DWV3|LP-Needles-2)'), 'forest': lib.mean('(YNP-LP|YNP-DF|YNP-SF|YNP-AS)')}
OTHER['moss'] = to_r(.75 * to_k(OTHER['grass']) + .25 * to_k(OTHER['litter']))

row = lambda v, digits=3: '{' + ', '.join(f'{x:.{digits}f}f' for x in v) + '}'
print('// Made by make_table.py from USGS Spectral Library 7. Reflectance, linear Rec.709 under daylight, dry.')
print('#pragma once\nnamespace cw::material::detail {')
print('// fresh r, g, b, weathered r, g, b, its sand of 0.25 mm r, g, b. In the order of rocks.def. Ice has its own rule: see material.hpp.')
print('inline constexpr float ROCK_COLOUR[][9] = {')
for name, three in ROCKS.items():
    print('  ' + row(np.full(9, .75) if three[0] is None else np.concatenate([rgb(s) for s in three])) + ',  // ' + name)
print('};\nenum Stuff { ' + ', '.join(OTHER) + ' };\ninline constexpr float STUFF_COLOUR[][3] = {')
for name, s in OTHER.items():
    print('  ' + row(rgb(s)) + ',  // ' + name)
print('};\n// What 1% of fine iron oxide adds to k of a light powder, from 2% mixed into quartz.')
clean = to_k(rgb(lib.mean('Quartz_GDS31')))
for name, pattern in (('GOETHITE', r'Goethite0\.02'), ('HEMATITE', r'Hematite\.02')):
    print(f'inline constexpr float {name}[3] = ' + row((to_k(rgb(lib.mean(pattern))) - clean) / 2, 4) + ';')

# Glow of a hot body (Planck), linear Rec.709 in cd/m2, 750 to 1900 K. These colours have no blue in Rec.709.
from spectra import REC709, eye
lam = np.arange(380, 781, 2.)
T = np.arange(750, 1901, 25.)
planck = 1.191043e-16 / (lam * 1e-9) ** 5 / (np.exp(1.438777e-2 / (lam * 1e-9) / T[:, None]) - 1)  # W / m2 / sr / m
glow = 683 * 2e-9 * planck @ eye(lam).T @ REC709.T
fit = np.linalg.lstsq(np.stack([T * 0 + 1, 1 / T, T], 1), np.log(glow[:, 0]), rcond=None)[0]
ratio = np.polyfit(T / 1000, glow[:, 1] / glow[:, 0], 2)[::-1]
print(f'glow: worst error red {np.abs(np.exp(np.stack([T * 0 + 1, 1 / T, T], 1) @ fit) / glow[:, 0] - 1).max():.1%}, green {np.abs(np.polyval(ratio[::-1], T / 1000) - glow[:, 1] / glow[:, 0]).max():.4f} of red', file=sys.stderr)
print('// red = exp(a + b / T + c * T) cd/m2, green = red * (d + e * T / 1000 + f * (T / 1000)^2)')
print('inline constexpr float HOT[6] = ' + row((*fit, *ratio), 8) + ';\n}  // namespace cw::material::detail')
