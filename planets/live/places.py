"""Every spot of the live Pelagos that must keep its ground, one line each: x y z in metres, and how far around it, m. places.py <game folder>"""
import json, math, re, sys
from pathlib import Path
REGIONS = [(-25.3, 17.5, 3.75e5)]  # latitude, longitude: land that is made anew as a whole, by all steps together; it starts from the land of today
game = Path(sys.argv[1]); text = (game / "server/sites.mjs").read_text()
rows = json.JSONDecoder().raw_decode(text[text.index('[{"id":"gorge"'):])[0] + json.loads((game / "server/more-places.json").read_text())
for r in rows:  # where a player can be sent
    if r.get("body") == 0:
        for eye in [r["eye"]] + [m[0] for m in r.get("more", []) + r.get("far", [])]: print(*eye, 5000)
for name in ("places-keep.hpp", "shore-keep.hpp"):  # where something is built
    for m in re.findall(r"^\s*\{(-?\d+),(-?\d+),(-?\d+),\d+\},", (game / "scene/render" / name).read_text(), re.M): print(*m, 5000)
for a, b, wide in REGIONS: a, b = math.radians(a), math.radians(b); print(1e7 * math.cos(a) * math.cos(b), 1e7 * math.sin(a), 1e7 * math.cos(a) * math.sin(b), wide)
