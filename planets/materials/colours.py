"""Compares the mean colour of our grounds at 30 cm per pixel with measured ones: colours.py <build/patch>. Delta E is CIEDE2000 under daylight; 2 can just be seen, 10 is another shade, 25 another material.
usgs: Spectral Library 7, measured, so the lightness is true. scan: mean of a Poly Haven scan, where lightness depends on the exposure, so look at `hue`:
the same Delta E after both are given equal lightness."""
import subprocess, sys
import numpy as np

REAL = {  # ground: (source, linear Rec.709)
    'basalt': ('scan dark_rock_02', .043, .034, .026), 'granite': ('scan gray_rocks', .195, .171, .135), 'pale_sandstone': ('scan sandstone_cracks', .641, .358, .176),
    'yellow_sandstone': ('scan old_sandstone_02', .251, .141, .049), 'orange_sandstone': ('scan cliff_side', .212, .091, .034), 'red_sandstone': ('scan tiger_rock', .172, .092, .056), 'slate': ('scan slate_driveway', .086, .077, .071),
    'schist': ('usgs Chlorite_Phyllite', .161, .122, .091), 'marble': ('scan marble_rock_01', .330, .272, .207), 'farm_soil': ('scan farm_soil', .098, .051, .021),
    'forest_soil': ('scan dirt', .126, .086, .049), 'laterite': ('scan red_laterite_soil_stones', .131, .049, .028), 'red_sand': ('scan red_sand', .219, .101, .061),
    'beach_sand': ('usgs Sand_DEL2ar1 dry', .263, .213, .150), 'wet_sand': ('usgs Sand_DEL2ar2 wet', .133, .113, .088), 'gravelly_sand': ('scan gravelly_sand', .289, .159, .074),
    'mud': ('scan mud_cracked_dry_riverbed', .275, .187, .120), 'mossy_rock': ('scan mossy_rock', .161, .154, .100), 'old_snow': ('usgs Melting_snow_04', .665, .668, .664)}


def lab(rgb):
    xyz = np.array([[.4124564, .3575761, .1804375], [.2126729, .7151522, .0721750], [.0193339, .1191920, .9503041]]) @ rgb / [.95047, 1, 1.08883]
    f = np.where(xyz > .008856, np.cbrt(xyz), 7.787 * xyz + 16 / 116); return np.array([116 * f[1] - 16, 500 * (f[0] - f[1]), 200 * (f[1] - f[2])])


def delta(p, q):  # Sharma, Wu and Dalal 2005
    (l1, a1, b1), (l2, a2, b2) = p, q; c = (np.hypot(a1, b1) + np.hypot(a2, b2)) / 2; g = .5 * (1 - np.sqrt(c ** 7 / (c ** 7 + 25. ** 7)))
    a1, a2 = a1 * (1 + g), a2 * (1 + g); c1, c2 = np.hypot(a1, b1), np.hypot(a2, b2); h1, h2 = np.arctan2(b1, a1) % (2 * np.pi), np.arctan2(b2, a2) % (2 * np.pi)
    dh = (h2 - h1 + np.pi) % (2 * np.pi) - np.pi; h = (h1 + dh / 2) % (2 * np.pi); cm, lm = (c1 + c2) / 2, (l1 + l2) / 2
    t = 1 - .17 * np.cos(h - np.pi / 6) + .24 * np.cos(2 * h) + .32 * np.cos(3 * h + np.radians(6)) - .2 * np.cos(4 * h - np.radians(63))
    sl, sc, sh = 1 + .015 * (lm - 50) ** 2 / np.sqrt(20 + (lm - 50) ** 2), 1 + .045 * cm, 1 + .015 * cm * t
    turn = -2 * np.sqrt(cm ** 7 / (cm ** 7 + 25. ** 7)) * np.sin(np.radians(60) * np.exp(-((np.degrees(h) - 275) / 25) ** 2)); x, y, z = (l2 - l1) / sl, (c2 - c1) / sc, 2 * np.sqrt(c1 * c2) * np.sin(dh / 2) / sh
    return np.sqrt(x * x + y * y + z * z + turn * y * z)


if __name__ == '__main__':
    sums = np.zeros(2); print(f'{"":18s}{"ours":>20s}{"measured":>22s}   Delta E   hue')
    for name, (source, *real) in REAL.items():
        words = subprocess.run([sys.argv[1], name, '0.3', '64', '/dev/null'], capture_output=True, text=True, check=True).stdout.split(); i = words.index('colour'); ours = np.array(words[i + 1:i + 4], float); real = np.array(real)
        light = [.2126, .7152, .0722]; e = delta(lab(ours), lab(real)), delta(lab(ours * (light @ real) / (light @ ours)), lab(real)); sums += e
        print(f'{name:18s}', *(f'{v:6.3f}' for v in ours), ' ', *(f'{v:6.3f}' for v in real), f'{e[0]:8.1f}{e[1]:8.1f}   {source}')
    print(f'mean of {len(REAL)}: Delta E {sums[0] / len(REAL):.1f}, hue {sums[1] / len(REAL):.1f}')
