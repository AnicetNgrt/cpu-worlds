#!/usr/bin/env python3
"""The benchmark's flights, as routes in the format of platform/play: latitude, longitude, height, heading, pitch, zoom.

flights.py [ID...]   lists them
tracks(ids)          gives (id, one CpuwCamera without movers per picture) for the player
"""
import json, math, os, struct, sys

TOP = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RATE = 24
RECORD = 128
PLANETS = json.load(open(f'{TOP}/platform/play/planets.json'))['planets']


def key(t, lat, lon, height, heading, pitch, zoom=1):
    return {'t': t, 'lat': lat, 'lon': lon, 'height': height, 'heading': heading, 'pitch': pitch, 'zoom': zoom}


def everywhere():
    """Dives, low passes and climbs at spots spread over every planet."""
    for planet, p in enumerate(PLANETS):
        far = p['radius_m']
        for i in range(8):
            lat, lon, way = math.degrees(math.asin(-0.8 + 0.2 * i)), i * 137.508 % 360 - 180, i * 77 % 360
            name = p['name'].lower()
            ahead = lambda d: (lat + math.degrees(d / far) * math.cos(math.radians(way)), lon + math.degrees(d / far) * math.sin(math.radians(way)) / math.cos(math.radians(lat)))
            if i % 2:
                yield {'id': f'dive-{name}-{i}', 'planet': planet, 'keys': [
                    key(0, *ahead(-1.2 * far), 1.8 * far, way, -50), key(12, *ahead(-0.2 * far), 0.12 * far, way, -35),
                    key(22, *ahead(-9e3), 8e3, way, -12), key(30, *ahead(0), 60, way, -3)]}
            else:
                yield {'id': f'pass-{name}-{i}', 'planet': planet, 'keys': [
                    key(0, *ahead(-0.8 * far), 0.6 * far, way, -40), key(15, *ahead(0), 2e4, way + 25, -10), key(30, *ahead(0.5 * far), 0.3 * far, way + 60, -30)]}


def camera(route, t):
    keys = route['keys']
    i = max(j for j in range(len(keys) - 1) if keys[j]['t'] <= t)
    a, b = keys[i], keys[i + 1]
    s = (t - a['t']) / (b['t'] - a['t'])
    s = s * s * (3 - 2 * s)
    line = {k: a[k] + (b[k] - a[k]) * s for k in ('lat', 'lon', 'heading', 'pitch')}
    height, zoom = (a[k] * (b[k] / a[k]) ** s for k in ('height', 'zoom'))
    lat, lon, way, tilt = (math.radians(line[k]) for k in ('lat', 'lon', 'heading', 'pitch'))
    up = (math.cos(lat) * math.cos(lon), math.cos(lat) * math.sin(lon), math.sin(lat))
    east = (-math.sin(lon), math.cos(lon), 0)
    north = (-math.sin(lat) * math.cos(lon), -math.sin(lat) * math.sin(lon), math.cos(lat))
    level = [n * math.cos(way) + e * math.sin(way) for n, e in zip(north, east)]
    ahead = [l * math.cos(tilt) + u * math.sin(tilt) for l, u in zip(level, up)]
    right = [e * math.cos(way) - n * math.sin(way) for n, e in zip(north, east)]
    top = [right[1] * ahead[2] - right[2] * ahead[1], right[2] * ahead[0] - right[0] * ahead[2], right[0] * ahead[1] - right[1] * ahead[0]]
    back = [-x for x in ahead]
    m = list(zip(right, top, back))
    w = math.sqrt(max(0, 1 + m[0][0] + m[1][1] + m[2][2])) / 2
    x, y, z = (math.copysign(math.sqrt(max(0, 1 + a - b - c)) / 2, d) for a, b, c, d in (
        (m[0][0], m[1][1], m[2][2], m[2][1] - m[1][2]), (m[1][1], m[0][0], m[2][2], m[0][2] - m[2][0]), (m[2][2], m[0][0], m[1][1], m[1][0] - m[0][1])))
    far = PLANETS[route['planet']]['radius_m'] + height
    return struct.pack('<4IQQd3d4dd6I', 0x43505557, 1, 0, route['planet'], 0, 0, route.get('start', 0) + t, *(u * far for u in up), x, y, z, w, 2 * math.atan(math.tan(math.radians(25)) / zoom), 0, 0, 1, 1, 0, 0)


def tracks(ids=None):
    for route in everywhere():
        if ids is None or route['id'] in ids:
            yield route['id'], b''.join(camera(route, i / RATE) for i in range(round(route['keys'][-1]['t'] * RATE)))


if __name__ == '__main__':
    for route in everywhere():
        if len(sys.argv) == 1 or route['id'] in sys.argv[1:]:
            print(route['id'], f"{route['keys'][-1]['t']} s")
