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


# Iron in nature is a skin of very fine rust on the grains. It colours many times more than the same mass of coarse rust. What 1% adds to k:
SKIN = {n: np.clip(to_k(lib.mean(p)) - to_k(lib.mean('Quartz_GDS31')), 0, None) / 2 for n, p in (('goethite', r'Goethite0\.02'), ('hematite', r'Hematite\.02'))}


def mix(across=1., goethite=0., hematite=0., **shares):
    """across: how much of the light passes from grain to grain. 1 fine rock or powder, 0 large flat crystals. goethite, hematite: percent as skins."""
    total = sum(shares.values())
    k = sum(s * to_k(spectrum[n]) for n, s in shares.items()) / total + goethite * SKIN['goethite'] + hematite * SKIN['hematite']
    area = sum(s * spectrum[n] for n, s in shares.items()) / total
    return across * to_r(k) + (1 - across) * area


# rock: (fresh, weathered rind, its sand at 0.25 mm). Layered rocks get the iron of their own layer later, see IRON in material.hpp.
quartz_sand = dict(quartz=74, white=8, basalt=10, earth=6, iron=2)  # river and beach sand always holds some dark grains
ROCKS = {
    'unknown': (mix(.5, quartz=25, white=35, grey=15, mica=15, horn=10), mix(quartz=30, white=36, mica=14, horn=12, soot=.5, goethite=3), mix(**quartz_sand)),
    'granite': (mix(.5, quartz=28, pink=20, white=30, mica=14, horn=8), mix(.8, quartz=28, pink=22, white=28, mica=14, horn=8, soot=.4, goethite=1.5, hematite=.2), mix(quartz=52, pink=20, white=12, mica=10, horn=4, iron=2)),
    'basalt': (mix(basalt=45, iron=55, goethite=1), mix(old_basalt=60, iron=40, goethite=2), mix(basalt=70, olivine=8, augite=12, iron=10)),
    'gneiss': (mix(.4, quartz=26, white=32, grey=10, mica=22, horn=10), mix(.7, quartz=28, white=30, grey=10, mica=20, horn=11, soot=.4, goethite=2), mix(quartz=52, white=24, mica=14, horn=8, iron=2)),
    'schist': (mix(.8, quartz=20, silver=26, mica=34, chlorite=20, soot=2), mix(.9, quartz=20, silver=22, mica=34, chlorite=20, soot=4, goethite=3), mix(quartz=54, silver=24, mica=18, iron=2)),
    'slate': (mix(clay=42, quartz=16, chlorite=18, iron=12, soot=14), mix(clay=44, quartz=16, chlorite=10, iron=16, soot=14, goethite=.5), mix(earth=50, quartz=30, chlorite=12, soot=3)),
    'sandstone': (mix(quartz=84, white=8, basalt=4, earth=4), mix(quartz=80, white=8, basalt=5, earth=5, soot=.8), mix(**quartz_sand)),
    'shale': (mix(clay=66, quartz=22, iron=5, soot=7), mix(earth=66, quartz=22, soot=3, iron=2), mix(earth=60, quartz=30, soot=2)),
    'limestone': (.5 * mix(limestone=1) + .5 * mix(calcite=94, clay=5, soot=1), mix(calcite=84, earth=10, soot=3, goethite=.4), mix(calcite=80, earth=12, basalt=5, goethite=.4)),
    'conglomerate': (mix(.6, quartz=52, white=15, basalt=16, clay=15), mix(.8, quartz=50, white=14, basalt=18, earth=15, soot=.6), mix(quartz=66, white=12, basalt=14, earth=6, iron=2)),
    'quartzite': (mix(quartz=96, silver=2, iron=.5), mix(quartz=92, mica=5, soot=.4, goethite=1.5, hematite=.3), mix(quartz=90, mica=6, iron=1, goethite=.5)),
    'andesite': (mix(.8, grey=56, horn=20, augite=17, iron=7), mix(grey=54, horn=19, augite=17, iron=6, goethite=2), mix(grey=60, augite=17, horn=15, iron=5)),
    'gabbro': (mix(.5, grey=46, augite=36, olivine=8, iron=8), mix(.7, grey=46, augite=34, olivine=6, iron=8, goethite=2.5), mix(grey=48, augite=32, olivine=12, iron=7)),
    'peridotite': (mix(.7, olivine=65, bronzite=20, serpentine=10, iron=3), mix(olivine=40, bronzite=20, serpentine=15, iron=2, goethite=9, hematite=1), mix(olivine=78, bronzite=16, iron=2)),
    'tuff': (mix(tuff=80, opal=20), mix(tuff=88, soot=.8, goethite=1.5), mix(tuff=80, opal=15, basalt=8)),
    'obsidian': (np.full(36, .045), mix(tuff=20, basalt=70, iron=10), mix(tuff=30, basalt=60, iron=10)),
    'anorthosite': (mix(.5, pale=90, augite=8, iron=1), mix(.7, pale=86, augite=10, iron=3), mix(pale=90, augite=8, iron=1)),
    'impact_breccia': (mix(.6, pale=48, grey=20, augite=20, iron=5), mix(pale=40, grey=18, augite=24, iron=12), mix(pale=42, grey=18, augite=24, iron=11)),
    'water_ice': (None, None, None), 'salty_ice': (None, None, None),
    'sulphur': (mix(sulfur=98, basalt=2), mix(sulfur=84, basalt=10, goethite=1), mix(sulfur=95, basalt=5)),
    'marble': (mix(calcite=97, limestone=3), mix(calcite=86, earth=6, soot=2, goethite=.6), mix(calcite=94, limestone=6)),
    'chalk': (mix(calcite=98, clay=2), mix(calcite=93, earth=5, soot=.4, goethite=.2), mix(calcite=96, earth=4)),
    'salt': (mix(halite=90, gypsum=10), mix(halite=80, gypsum=8, earth=10), mix(halite=85, gypsum=15))}
OTHER = {
    'humus': to_r(.3 * to_k(spectrum['soot']) + .7 * to_k(lib.mean('(Willow_Dead|wrack_DWV3)'))), 'dust': mix(mud=75, white_clay=10, quartz=15), 'ash': mix(tuff=35, basalt=65), 'moon_dust': mix(pale=30, grey=18, augite=25, iron=27),
    'sulphur_crust': mix(sulfur=97, gypsum=3), 'salt_crust': mix(halite=60, gypsum=38, clay=2), 'varnish': lib.mean('Desert_Varnish'), 'lava_glass': np.full(36, .045),
    'lichen_grey': lib.mean('Lichen_Xanthoparmelia'), 'lichen_dark': lib.mean('Lichen_Licedea'), 'lichen_yellow': lib.mean('Lichen_Acarospora'), 'lichen_orange': lib.mean('Lichen_Xanthoria'),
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
