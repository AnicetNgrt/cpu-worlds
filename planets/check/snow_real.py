"""Lays our snow on real mountains and compares it with satellite pictures of the same days. Needs numpy, pillow, gdal and `make snow`.
snow_real.py <folder for data and pictures>
Ground: swissALTI3D 2 m, 8 x 8 km round the Eiger; Copernicus DEM 30 m, 61 x 61 km. Snow in the pictures: Sentinel-2, (B03 - B11) / (B03 + B11) > 0.4."""
import json, os, pathlib, subprocess, sys, urllib.request
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from osgeo import gdal, osr
from PIL import Image

gdal.UseExceptions(); osr.UseExceptions()
os.environ['GDAL_DISABLE_READDIR_ON_OPEN'] = 'EMPTY_DIR'
OUT = pathlib.Path(sys.argv[1]); OUT.mkdir(parents=True, exist_ok=True)
CHECK = pathlib.Path(__file__).parents[1] / 'build/snow-check'
S2 = '/vsicurl/https://sentinel-cogs.s3.us-west-2.amazonaws.com/sentinel-s2-l2a-cogs/32/T/MS/'
DAYS = {'25 April 2026': (0.342, '2026/4/S2B_32TMS_20260425_0_L2A'), '30 May 2025': (0.438, '2025/5/S2A_32TMS_20250530_1_L2A'), '22 June 2025': (0.501, '2025/6/S2B_32TMS_20250622_0_L2A')}
# name: projection, bounds, cells of the ground, metres, coarser levels, level compared with the pictures
AREAS = {'eiger': ('EPSG:2056', (2640000, 1155000, 2648000, 1163000), 4000, 2, 5, 3), 'alps': ('EPSG:32632', (400000, 5130000, 461440, 5191440), 2048, 30, 5, 0)}


def swiss():
    ch, w = osr.SpatialReference(), osr.SpatialReference(); ch.ImportFromEPSG(2056); w.ImportFromEPSG(4326)
    for r in (ch, w): r.SetAxisMappingStrategy(osr.OAMS_TRADITIONAL_GIS_ORDER)
    t = osr.CoordinateTransformation(ch, w); a, b = t.TransformPoint(2640100, 1155100), t.TransformPoint(2647900, 1162900)
    url, best = f'https://data.geo.admin.ch/api/stac/v0.9/collections/ch.swisstopo.swissalti3d/items?limit=100&bbox={a[0]},{a[1]},{b[0]},{b[1]}', {}
    while url:
        page = json.load(urllib.request.urlopen(url, timeout=60))
        for f in page['features']:
            year, square = f['id'].split('_')[-2:]
            for x in f['assets'].values():
                if '_2_2056' in x['href'] and x['href'].endswith('.tif'): best[square] = max(best.get(square, ('', '')), (year, x['href']))
        url = next((l['href'] for l in page['links'] if l['rel'] == 'next'), None)
    return ['/vsicurl/' + v[1] for v in best.values()]


def grid(sources, area, cell, how, name):
    path = OUT / f'{name}.npy'
    if not path.exists():
        proj, box, *_ = AREAS[area]
        np.save(path, gdal.Warp('', sources, format='MEM', dstSRS=proj, outputBounds=box, xRes=cell, yRes=cell, resampleAlg=how, multithread=True).ReadAsArray()[..., ::-1, :])
    return np.load(path)


def picture(z, snow, cell):
    def light(q):
        gy, gx = np.gradient(q, cell); s = np.array([0.45, -0.55, 1]) / 1.23
        return np.clip((-gx * s[0] - gy * s[1] + s[2]) / np.sqrt(1 + gx * gx + gy * gy), 0, 1)[..., None], np.hypot(gx, gy)
    sun, slope = light(z); rock = np.maximum(np.clip((z - 2000) / 300, 0, 1), np.clip((slope - 0.8) / 0.3, 0, 1))[..., None]
    ground = (np.array([0.045, 0.08, 0.03]) * (1 - rock) + np.array([0.2, 0.18, 0.16]) * rock) * (0.25 + 1.1 * sun)
    white = np.clip(snow / 0.08, 0, 1)[..., None]
    return np.uint8(255 * np.clip(ground * (1 - white) + np.array([0.93, 0.95, 1]) * (0.3 + 0.9 * light(z + snow)[0]) * white, 0, 1) ** (1 / 1.8))


def one(area, day):
    _, _, n, cell, top, level = AREAS[area]; date, scene = DAYS[day]; tag = f'{area}-{date}'; k = 2 ** level; m = n // k
    subprocess.run([CHECK, OUT / f'{area}.f32', str(n), str(cell), str(top), '46.6', str(date), OUT / tag], check=True)
    z = grid([], area, cell, '', area).reshape(m, k, m, k).mean((1, 3)); mine = np.fromfile(OUT / f'{tag}-{level}.f32', '<f4').reshape(m, m)
    green, infra = (grid([f'{S2}{scene}/{b}.tif'], area, cell * k, 'average', f'{tag}-{b}').astype(float) for b in ('B03', 'B11'))
    ok = (green > 0) & (infra > 0) & (z > 600); real = ((green - infra) / (green + infra + 1e-9) > 0.4) & (green > 900); white = mine > 0.06
    # Height alone explains much of any snow cover. The pattern score removes it: correlation inside bands of 100 m.
    a, b = real - 0.0, white - 0.0
    for h in range(600, 4300, 100):
        w = ok & (z >= h) & (z < h + 100)
        if w.any(): a[w] -= a[w].mean(); b[w] -= b[w].mean()
    pattern = (a * b)[ok].sum() / np.sqrt((a[ok] ** 2).sum() * (b[ok] ** 2).sum())
    photo = grid([f'{S2}{scene}/TCI.tif'], area, cell * k, 'average', f'{tag}-photo')[:3].transpose(1, 2, 0)
    Image.fromarray(np.hstack([photo, picture(z, mine, cell * k)])[::-1]).save(OUT / f'{tag}.jpg', quality=90)
    return f'{area:6} {day:14} covered: real {100 * real[ok].mean():4.1f}%, ours {100 * white[ok].mean():4.1f}%   same cells {100 * (real == white)[ok].mean():4.1f}%   pattern {pattern:.2f}'


cop = [f'/vsicurl/https://copernicus-dem-30m.s3.amazonaws.com/Copernicus_DSM_COG_10_N46_00_E00{e}_00_DEM/Copernicus_DSM_COG_10_N46_00_E00{e}_00_DEM.tif' for e in (7, 8)]
grid(swiss() if not (OUT / 'eiger.npy').exists() else [], 'eiger', 2, 'near', 'eiger').astype('<f4').tofile(OUT / 'eiger.f32'); grid(cop, 'alps', 30, 'bilinear', 'alps').astype('<f4').tofile(OUT / 'alps.f32')
with ThreadPoolExecutor(6) as pool:
    print(*pool.map(lambda x: one(*x), [(a, d) for a in AREAS for d in DAYS]), sep='\n')
