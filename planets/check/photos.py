"""Real photos looking straight down, with the same width of ground as `draw size=960x540 view=down`. Needs pillow, numpy, GDAL and curl. Runs on a VM.
photos.py <place of places.json> <folder>       writes NN-photo.jpg for the distances that have one, and credits.txt
Near: scans of Poly Haven for this kind of ground (CC0), at their true size. Middle: NAIP air photos, United States only (public domain).
Far: Sentinel-2, 10 m (free with credit). Farther: NASA Blue Marble (public domain)."""
import io, json, math, os, pathlib, subprocess, sys
import numpy as np
from PIL import Image
from osgeo import gdal
HERE = pathlib.Path(__file__).parent
sys.path[:0] = [str(HERE), str(HERE.parent / 'state')]
from pairs import METRES
from real import opened, raster
W, H = 960, 540
GROUND = {'young mountains': ['lichen_rock', 'rocks_ground_08', 'aerial_rocks_02', 'rocky_terrain_02'], 'dry mountains': ['dry_ground_rocks', 'rocks_ground_05', 'aerial_rocks_01', 'rocky_terrain_03'], 'dunes': ['sand_01', 'sand_03', 'aerial_sand', 'coast_sand_05'],
          'sandy coast': ['damp_sand', 'shell_floor_01', 'aerial_beach_01', 'coast_sand_01'], 'rocky coast': ['seaside_rock', 'low_tide_rocks', 'coast_land_rocks_01', 'coast_sand_rocks_02'], 'glaciers': ['snow_02', 'snow_04', 'snow_field_aerial'],
          'hills': ['forest_ground_04', 'forest_leaves_02', 'aerial_grass_rock', 'grass_path_2'], 'lowland river': ['ganges_river_pebbles', 'river_small_rocks', 'aerial_mud_1'], 'shield volcano': ['dark_rock', 'dark_rock_02', 'aerial_ground_rock'],
          'canyon': ['red_sand', 'sandstone_cracks', 'dry_ground_01', 'rocky_terrain'], 'old cratered land': ['moon_01', 'moon_03', 'moon_dusted_04', 'moon_flat_macro_01'], 'soft hills': ['dry_mud_field_001', 'brown_mud_dry', 'dirt_aerial_02']}
SAME = {'old mountains': 'hills', 'old folded mountains': 'hills', 'folded mountains': 'dry mountains', 'high plateau edge': 'dry mountains', 'fjords': 'young mountains', 'steep coast': 'rocky coast', 'plain': 'lowland river', 'lava plain': 'old cratered land', 'young large crater': 'old cratered land'}


def get(url, *more):
    return subprocess.run(['curl', '-sfL', '-m', '60', '--retry', '2', '-A', 'terrain-reference/1.0', *more, url], capture_output=True).stdout


def ground(kind, tall):
    """The scan whose size fits best, cut to `tall` metres."""
    sizes = json.loads(get('https://api.polyhaven.com/assets?t=textures')); best = None
    for n in GROUND[SAME.get(kind, kind)]:
        size = max(sizes[n]['dimensions']) / 1000
        if size * 0.57 >= tall and (best is None or size < best[1]): best = n, size
    if best is None or tall * 8192 / best[1] < 250: return None
    files = json.loads(get(f'https://api.polyhaven.com/files/{best[0]}'))['Diffuse']; res = next(r for r in ('2k', '4k', '8k') if r == '8k' or int(r[0]) * 1024 * tall / best[1] > 540)
    p = Image.open(io.BytesIO(get(files[res if res in files else max(files)]['jpg']['url']))).convert('RGB'); k = p.width / best[1]; w, h = tall * W / H * k, tall * k
    box = ((p.width - w) / 2, (p.height - h) / 2, (p.width + w) / 2, (p.height + h) / 2)
    return p.resize((W, H), Image.LANCZOS, box) if w <= p.width else p.resize((H, H), Image.LANCZOS, ((p.width - h) / 2, box[1], (p.width + h) / 2, box[3])), f'{best[0]}, {best[1]} m wide, Poly Haven, CC0'


def air(lat, lon, tall):
    a, b = tall / 2 / 111320, tall * W / H / 2 / 111320 / math.cos(math.radians(lat))
    raw = get(f'https://imagery.nationalmap.gov/arcgis/rest/services/USGSNAIPPlus/ImageServer/exportImage?bbox={lon - b},{lat - a},{lon + b},{lat + a}&bboxSR=4326&imageSR=4326&size={W},{H}&format=jpg&f=image')
    return (Image.open(io.BytesIO(raw)).convert('RGB'), 'NAIP, USDA and USGS, public domain') if raw[:2] == b'\xff\xd8' else None


def grid(lat, lon, tall):
    y = lat + (0.5 - (np.arange(H) + 0.5) / H) * tall / 111320; x = lon + ((np.arange(W) + 0.5) / W - 0.5) * tall * W / H / 111320 / math.cos(math.radians(lat))
    return np.meshgrid(x, y)


def space(lat, lon, tall):
    """The clearest scenes, laid one under the other until the ground is full."""
    x, y = grid(lat, lon, tall); out = np.full((H, W, 3), np.nan)
    q = {'collections': ['sentinel-2-c1-l2a'], 'bbox': [x.min(), y.min(), x.max(), y.max()], 'limit': 60, 'query': {'eo:cloud_cover': {'lt': 4}}, 'sortby': [{'field': 'properties.s2:nodata_pixel_percentage', 'direction': 'asc'}]}
    seen = set()
    for f in json.loads(get('https://earth-search.aws.element84.com/v1/search', '-H', 'content-type: application/json', '-d', json.dumps(q)) or '{}').get('features', []):
        square = f['properties'].get('grid:code')
        if square in seen or 'visual' not in f['assets']: continue
        seen.add(square)
        for band in (1, 2, 3):
            gdal.Translate(f'/vsimem/b{band}.vrt', '/vsicurl/' + f['assets']['visual']['href'], bandList=[band], format='VRT', noData=0); v = raster(f'/vsimem/b{band}.vrt', x, y, tall / H); out[..., band - 1] = np.where(np.isnan(out[..., band - 1]), v, out[..., band - 1])
            opened.cache_clear()
        if np.isnan(out).mean() < 0.005: return Image.fromarray(np.uint8(np.nan_to_num(out).clip(0, 255))), 'contains modified Copernicus Sentinel data'


def marble(lat, lon, tall):
    a, b = tall / 2 / 111320, tall * W / H / 2 / 111320 / math.cos(math.radians(lat))
    if lat + a > 90 or lat - a < -90 or b > 90: return None
    raw = get(f'https://gibs.earthdata.nasa.gov/wms/epsg4326/best/wms.cgi?service=WMS&request=GetMap&version=1.1.1&layers=BlueMarble_NextGeneration&srs=EPSG:4326&bbox={lon - b},{lat - a},{lon + b},{lat + a}&width={W}&height={H}&format=image/jpeg&styles=')
    return (Image.open(io.BytesIO(raw)).convert('RGB'), 'NASA Blue Marble, public domain') if raw[:2] == b'\xff\xd8' else None


if __name__ == '__main__':
    if len(sys.argv) != 3: sys.exit(__doc__)
    place = json.loads((HERE / 'places.json').read_text())[sys.argv[1]]; out = pathlib.Path(sys.argv[2]); out.mkdir(parents=True, exist_ok=True); lat, lon = place['at']; earth = place['planet'] == 'earth'; credits = []
    for i, d in enumerate(METRES, 1):
        tall = 2 * d * math.tan(math.radians(22.5)); found = None
        if d < 90: found = ground(place['kind'], tall)
        elif earth and d < 1.2e5: found = (d > 170 and 'usgs' in place and d < 5e4 and air(lat, lon, tall)) or (d > 4000 and space(lat, lon, tall)) or None
        elif earth and 2e5 < d < 3e6: found = marble(lat, lon, tall)
        if found: found[0].save(out / f'{i:02d}-photo.jpg', quality=93); credits.append(f'{i:02d}-photo.jpg: {found[1]}')
    (out / 'credits.txt').write_text('\n'.join(credits) + '\n'); print(f'{sys.argv[1]}: {len(credits)} photos')
