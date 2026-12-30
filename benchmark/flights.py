#!/usr/bin/env python3
"""The benchmark's flights, as routes in the format of platform/play/flights.

flights.py                          lists them
flights.py hide SECRET COUNT FILE   makes others of the same kinds, for a list that stays out of the repository

A kind is a movement that someone would really make. Every kind flies at many spots, chosen by the flight's name alone.
"""
import json, math, os, random, struct, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor

TOP = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RATE = 24
RECORD = 128
PLANETS = {p['name']: p for p in json.load(open(f'{TOP}/platform/play/planets.json'))['planets']}


class Spot:
    """A place on a planet and a way to go. ahead(metres) is the point that far along the great circle."""
    def __init__(self, planet, lat, lon, way):
        self.planet, self.radius, self.lat, self.lon, self.way = planet, PLANETS[planet]['radius_m'], lat, lon, way

    def ahead(self, metres, turn=0):
        a, w, lat = metres / self.radius, math.radians(self.way + turn), math.radians(self.lat)
        s = math.sin(lat) * math.cos(a) + math.cos(lat) * math.sin(a) * math.cos(w)
        lon = math.atan2(math.sin(w) * math.sin(a) * math.cos(lat), math.cos(a) - math.sin(lat) * s)
        # The course at that point: the great circle leaves it in this direction.
        way = math.atan2(math.sin(w) * math.cos(lat), math.cos(lat) * math.cos(a) * math.cos(w) - math.sin(lat) * math.sin(a))
        return {'lat': round(math.degrees(math.asin(s)), 7), 'lon': round(self.lon + math.degrees(lon), 7), 'way': math.degrees(way)}

    def key(self, t, metres, height, turn=0, pitch=0, at=None, zoom=1, side=0):
        """At `metres` along the way and `side` metres to its right. Looks along the way plus `turn`, or at something."""
        p = self.ahead(math.hypot(metres, side), math.degrees(math.atan2(side, metres))) if side else self.ahead(metres)
        k = {'t': t, 'lat': p['lat'], 'lon': p['lon'], 'height': height}
        if at:
            k['at'] = at
        else:
            k['heading'], k['pitch'] = round((self.way if side else p['way']) + turn, 3), pitch
        if zoom != 1:
            k['zoom'] = zoom
        return k

    def here(self, height=0):
        return {'lat': self.lat, 'lon': self.lon, 'height': height}


# Movements over open land. s: where, r: random numbers of this flight, gas: there is no ground to come near.
def dive(s, r, gas):
    far, low = s.radius * r.uniform(1, 2.2), 9e4 if gas else r.choice([3, 40, 250])
    return [s.key(0, -far * .8, far, at=s.here()), s.key(7, -far * .3, far * .3, at=s.here()), s.key(14, -4e5, 2.5e5, 0, -28),
            s.key(20, -9e4, 1.5e5 if gas else 3e4, 5, -20), s.key(24, -9e3, 1.1e5 if gas else 2.5e3, 10, -13),
            s.key(27.5, -700, 1e5 if gas else low + 180, 18, -9), s.key(30, 0, low, 25, -4)]

def climb(s, r, gas):
    far = s.radius * r.uniform(.8, 1.6)
    return [s.key(0, 0, 9e4 if gas else 2, 0, 3), s.key(5, 700, 9.5e4 if gas else 120, 8, 6), s.key(11, 2e4, 1.2e5 if gas else 8e3, 15, 4),
            s.key(18, 2e5, 2e5, 10, -12), s.key(24, 1.5e6, 1.6e6, 0, -45), s.key(30, 3e6, far, 0, -62)]

def orbit(s, r, gas):
    h, step = s.radius * r.uniform(.03, .09), s.radius * r.uniform(.25, .4)
    return [s.key(0, 0, h, 0, -14), s.key(8, step, h * .9, 25, -30), s.key(15, 2 * step, h * .8, 60, -50), s.key(22, 3 * step, h * .8, 20, -25), s.key(30, 4 * step, h, 0, -8)]

def cruise(s, r, gas):
    h, v = 1.3e5 if gas else r.uniform(5e3, 1.1e4), 2500 if gas else 900
    return [s.key(0, 0, h, 0, -6), s.key(9, 9 * v, h * .8, 35, -14), s.key(17, 17 * v, h * (.75 if gas else .3), 10, -10), s.key(24, 24 * v, h * (.72 if gas else .2), -30, -8), s.key(30, 30 * v, h * (.8 if gas else .35), -60, -4)]

def low(s, r, gas):
    h, v = r.uniform(60, 300), r.uniform(150, 350)
    return [s.key(0, 0, h, 0, -8), s.key(8, 8 * v, h * .6, 20, -12), s.key(15, 15 * v, h * .4, 0, -5, side=2 * v), s.key(22, 22 * v, h * .7, -35, -10, side=v), s.key(30, 30 * v, h * 1.5, 0, -6)]

def skim(s, r, gas):
    v = r.uniform(25, 60)
    return [s.key(0, 0, 12, 0, -10), s.key(8, 8 * v, 5, 8, -7), s.key(15, 15 * v, 4, -10, -4, side=v), s.key(22, 22 * v, 7, 5, -8, side=v / 2), s.key(30, 30 * v, 18, 0, -3)]

def zoom(s, r, gas):
    h, far, much, at = r.uniform(3e3, 9e3), r.uniform(2e4, 6e4), r.choice([30, 80, 200]), s.here(20)
    return [s.key(0, -far, h, -40, -6), s.key(6, -far + 900, h, at=at), s.key(12, -far + 1500, h, at=at, zoom=much), s.key(19, -far + 2200, h, at=at, zoom=much), s.key(25, -far + 3000, h, at=at), s.key(30, -far + 4500, h * .9, 50, -8)]

def walk(s, r, gas):
    return [s.key(0, 0, 1.7, 0, -3), s.key(7, 9, 1.7, 15, -14), s.key(11, 12, 1.2, 25, -40), s.key(15, 12.5, .4, 30, -52), s.key(20, 12.8, 1.7, 60, -4), s.key(25, 18, 1.7, 130, 5), s.key(30, 25, 1.7, 175, 1)]

def moon(s, r, gas):
    at, much = {'planet': 'Pelagos' if s.planet == 'Cinder' else 'Cinder'}, r.choice([20, 90, 300])
    return [s.key(0, 0, 2.5, 0, 3), s.key(8, 5, 2, at=at), s.key(14, 7, 2, at=at, zoom=much), s.key(20, 8, 2, at=at, zoom=much), s.key(25, 9, 2, at=at), s.key(30, 15, 1.7, 140, 0)]

def journey(s, r, gas):
    """Five minutes: down from space, over the land, a landing and a walk, low through the country and out again."""
    if gas:
        return [s.key(0, -2e7, 4e7, at=s.here()), s.key(40, -8e6, 8e6, at=s.here()), s.key(80, -1e6, 7e5, 0, -24), s.key(120, 0, 1.2e5, 20, -8), s.key(180, 2e5, 1e5, 60, -4),
                s.key(220, 3.5e5, 1.4e5, -20, -14), s.key(260, 2e6, 1e6, 0, -30), s.key(300, 6e6, 1.5e7, 0, -65)]
    return [s.key(0, -9e6 * s.radius / 1e7, s.radius * 1.4, at=s.here()), s.key(25, -2e6, 1e6, at=s.here()), s.key(50, -1.5e5, 6e4, 0, -20), s.key(80, -2.5e4, 5e3, 15, -12), s.key(110, -3e3, 300, -10, -8),
            s.key(130, 0, 2, 0, -3), s.key(145, 15, 1.7, 40, -12), s.key(155, 18, .5, 45, -48), s.key(165, 20, 1.7, 90, 3), s.key(180, 60, 25, 20, -5), s.key(210, 5e3, 90, -20, -7),
            s.key(240, 1.4e4, 160, 25, -9), s.key(265, 4e4, 8e3, 0, -14), s.key(285, 4e5, 3e5, 0, -28), s.key(300, 2.5e6, s.radius * .5, 0, -45)]


# Movements around something built, at height h.
def approach(s, r, h):
    return [s.key(0, -2.2e6, 1.5e6 + h, at=s.here(h)), s.key(8, -3e5, 2.2e5 + h, at=s.here(h)), s.key(15, -4e4, 2.2e4 + h, at=s.here(h)), s.key(22, -5e3, 2.2e3 + h, at=s.here(h)), s.key(30, -900, 260 + h, at=s.here(h + 60))]

def around(s, r, h):
    way, turn, far = s.way, r.choice([-1, 1]), r.uniform(1200, 2600)
    out = []
    for i in range(7):  # most of a circle, closer and lower all the time
        s.way, d = way + turn * 45 * i, far * (1 - .1 * i)
        out.append(s.key(5 * i, d, d * .45 + h, at=s.here(h + 80)))
    return out

def street(s, r, h):
    return [s.key(0, -1500, 420 + h, 0, -14), s.key(7, -700, 120 + h, 5, -9), s.key(13, -250, 35 + h, 15, -3), s.key(19, 0, 22 + h, -35, 4), s.key(24, 220, 28 + h, 30, 6), s.key(30, 700, 180 + h, 0, -5)]

def far_zoom(s, r, h):
    much, high = r.choice([60, 200, 600]), r.uniform(2.5e5, 5e5)
    return [s.key(0, -9e5, high + h, 0, -22), s.key(6, -8e5, high + h, at=s.here(h + 50)), s.key(13, -7e5, high + h, at=s.here(h + 50), zoom=much), s.key(20, -6e5, high + h, at=s.here(h + 50), zoom=much),
            s.key(25, -5.4e5, high + h, at=s.here(h + 50), zoom=4), s.key(30, -4.5e5, high * .9 + h, at=s.here(h + 50))]

def leave(s, r, h):
    return [s.key(0, -120, 30 + h, 10, 5), s.key(6, -320, 60 + h, at=s.here(h + 60)), s.key(13, -2e3, 700 + h, at=s.here(h + 60)), s.key(20, -2.5e4, 1.4e4 + h, at=s.here(h)), s.key(30, -9e5, 7e5 + h, at=s.here(h))]


LAND = {dive: 3, climb: 2, orbit: 2, cruise: 2, low: 4, skim: 2, zoom: 2, walk: 2, journey: 1}
GAS = {dive: 3, climb: 2, orbit: 3, cruise: 3, journey: 1}
BUILT = [approach, around, street, far_zoom, leave]


def route(name, planet, kind, spot=None, built=None):
    r = random.Random(name)
    day = r.random()
    hour = r.uniform(8.5, 15.5) if day < .86 else r.choice([6.4, 17.7]) if day < .94 else 22.5
    s = Spot(planet, *(spot or (math.degrees(math.asin(r.uniform(-.85, .85))), r.uniform(-180, 180))), r.uniform(0, 360))
    s.lat, s.lon = round(s.lat, 6), round(s.lon, 6)
    keys = kind(s, r, built if built is not None else planet == 'Aurelia')
    for a, b in zip(keys, keys[1:]):  # the short way round, so that nothing spins
        for k in ('lon', 'heading'):
            if k in a and k in b:
                b[k] = round(a[k] + math.remainder(b[k] - a[k], 360), 7)
    # The hour is meant for the lowest point. The format wants it for the first one.
    hour = (hour + (keys[0]['lon'] - min(keys, key=lambda k: k['height'])['lon']) / 15) % 24
    return {'id': name, 'name': name.replace('-', ' ').capitalize(), 'planet': planet, 'hour': round(hour, 2), 'keys': keys}


def everything(tag=''):
    for planet in PLANETS:
        for kind, n in (GAS if planet == 'Aurelia' else LAND).items():
            for i in range(n):
                yield route(f'{planet.lower()}-{kind.__name__}{tag}-{i + 1}', planet, kind)
    for planet in ('Pelagos', 'Cinder'):
        yield route(f'{planet.lower()}-moon{tag}-1', planet, moon)
    # Places without a position yet are spread over their planet, so their flights already fly.
    for i, p in enumerate(json.load(open(f'{TOP}/content/places.json'))):
        spot = (p['lat'], p['lon']) if 'lat' in p else (math.degrees(math.asin(.8 * math.sin(i * 2.4))), i * 137.508 % 360 - 180)
        for j in (0, 1, 3):
            kind = BUILT[(i + j) % len(BUILT)]
            yield route(f'{p["id"]}-{kind.__name__.replace("_", "-")}{tag}', p['planet'], kind, spot, p.get('height', 9e4 if p['planet'] == 'Aurelia' else 0))


def routes(more=()):
    """Play's own fixed flights, these, and any in the files of `more`."""
    fixed = f'{TOP}/platform/play/flights'
    yield from (json.load(open(f'{fixed}/{f}')) for f in sorted(os.listdir(fixed)) if f.endswith('.json'))
    yield from everything()
    for path in more:
        yield from json.load(open(path))


def tracks(program, ids=None, more=()):
    """(id, one CpuwCamera without movers per picture), worked out by Play's own `flight` program."""
    with tempfile.TemporaryDirectory() as out, ThreadPoolExecutor() as pool:
        os.mkdir(f'{out}/routes')
        os.symlink(f'{TOP}/platform/play/planets.json', f'{out}/planets.json')

        def fly(r):
            path = f'{out}/routes/{r["id"]}.json'
            json.dump(r, open(path, 'w'))
            text = subprocess.run([program, path, str(RATE)], check=True, capture_output=True, text=True).stdout
            data = b''
            for line in text.splitlines():
                number, time, planet, *rest = line.split()
                data += struct.pack('<4IQQd8d6I', 0x43505557, 1, 0, int(planet), 0, 0, float(time), *map(float, rest), 0, 0, 1, 1, 0, 0)
            return r['id'], data
        yield from pool.map(fly, [r for r in routes(more) if ids is None or r['id'] in ids])


if __name__ == '__main__':
    do, *rest = sys.argv[1:] or ['']
    if do == 'hide':
        some = random.Random(rest[0]).sample(list(everything('-' + rest[0])), int(rest[1]))
        json.dump([{**r, 'id': f'hidden-{i + 1:02}', 'name': 'Hidden'} for i, r in enumerate(some)], open(rest[2], 'w'))
    else:
        for r in routes():
            print(r['id'], f"{r['keys'][-1]['t']} s")
