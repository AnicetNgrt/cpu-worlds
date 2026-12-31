"""Runs the plant rule on Earth's climate and compares it with mapped biomes. Needs numpy, gdal and pillow.
earth.py <folder with WorldClim 2.1 10-minute bio and srad files and Ecoregions2017.shp> <build folder> out.png"""
import pathlib, subprocess, sys
import numpy as np
from osgeo import gdal, ogr
from PIL import Image

data, build, out = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]), sys.argv[3]
gdal.UseExceptions()
read = lambda n: gdal.Open(str(data / n)).ReadAsArray().astype(np.float32)
bio = lambda n: read(f'wc2.1_10m_bio_{n}.tif')
warm, rain = bio(1), bio(12)
height = read('wc2.1_10m_elev.tif'); land = (warm > -90) & (rain >= 0) & (height > -500)
sun = sum(read(f'wc2.1_10m_srad_{m:02}.tif') for m in range(1, 13)) / 12 * 1000 / 86400  # kJ/m2/day to W/m2
rows, cols = warm.shape
truth = data / 'biome.tif'
if not truth.exists():
    src = ogr.Open(str(data / 'Ecoregions2017.shp')); t = gdal.GetDriverByName('GTiff').Create(str(truth), cols, rows, 1, gdal.GDT_Byte)
    t.SetGeoTransform((-180, 360 / cols, 0, 90, 0, -180 / rows)); gdal.RasterizeLayer(t, [1], src.GetLayer(), options=['ATTRIBUTE=BIOME_NUM']); t = None
biome = read('biome.tif').astype(int); land &= (biome > 0) & np.isfinite(sun) & (sun > 0)
lat = np.radians(90 - (np.arange(rows) + 0.5) * 180 / rows)[:, None] * np.ones(cols)
zero = np.zeros_like(warm)
season = np.sign(bio(18) - bio(19)) * np.clip(bio(15) / 70.7, 0, 1)  # spread over the year, and whether the warm or the cold quarter is wetter
place = np.stack([warm + 273.15, (bio(10) - bio(11)) * 0.52, rain, sun, lat, zero + 1, zero, zero, zero, season, zero + 1e9], -1)[land].astype('<f4')
np.save(build / 'height.npy', np.where(land, height, -9999)); place.tofile(build / 'earth.in'); subprocess.run([build / 'earth', build / 'earth.in', build / 'earth.out'], check=True)
res = np.fromfile(build / 'earth.out', '<f4').reshape(len(place), -1); ours = res[:, 0].astype(int)

# One list of eight zones for both maps.
ZONES = ['tropical forest', 'temperate forest', 'boreal forest', 'savanna', 'grassland, steppe', 'tundra, alpine', 'dry shrub', 'desert']
MAPPED = {1: 0, 2: 0, 3: 0, 4: 1, 5: 1, 6: 2, 7: 3, 8: 4, 10: 5, 11: 5, 12: 6, 13: 7}
NAMES = ['bare', 'tundra', 'needle_forest', 'broadleaf_forest', 'birch_wood', 'grassland', 'steppe', 'savanna', 'rainforest', 'dry_shrub', 'desert_plants', 'marsh', 'alpine_meadow', 'mangrove', 'dune_grass', 'moss_heath']
OURS = np.array([7, 5, 2, 1, 2, 4, 4, 3, 0, 6, 7, -1, 5, -1, -1, 5]); zone = OURS[ours]
zone[(ours == 0) & (res[:, 2] < 200)] = 5
zone[np.isin(ours, [2, 4]) & (res[:, 2] > 1150)] = 1  # needle and birch woods with long summers count as temperate
true = np.array([MAPPED.get(b, -1) for b in range(256)])[biome[land]]; w = np.cos(lat[land]) * ((true >= 0) & (zone >= 0) & (bio(10)[land] > 0))  # where even the warmest quarter freezes there is nothing to test
table = np.zeros((8, 8)); np.add.at(table, (np.maximum(true, 0), np.maximum(zone, 0)), w); table /= table.sum()
same = np.trace(table); luck = table.sum(0) @ table.sum(1)
print(f'{(w > 0).sum()} places. Same zone on {100 * same:.0f}% of the land. Kappa {(same - luck) / (1 - luck):.2f} (0 luck, 1 perfect)')
print('mapped zone         share  found   mistaken for')
for i, n in enumerate(ZONES):
    r = table[i] / table[i].sum(); wrong = sorted(((r[j], ZONES[j]) for j in range(8) if j != i), reverse=True)[:3]
    print(f'{n:18} {100 * table[i].sum():5.0f}% {100 * r[i]:5.0f}%   ' + ', '.join(f'{100 * a:.0f}% {b}' for a, b in wrong) + f'   (we have {100 * table[:, i].sum():.0f}%)')
COLOUR = np.array([(20, 90, 40), (90, 150, 60), (40, 100, 100), (190, 180, 70), (215, 205, 130), (170, 180, 190), (170, 110, 70), (235, 215, 175), (0, 0, 0)], np.uint8)
def paint(z): im = np.full((rows, cols, 3), 255, np.uint8); im[land] = COLOUR[z]; return im[:int(rows * 0.84)]
Image.fromarray(np.vstack([paint(true), paint(zone)])).save(out)
