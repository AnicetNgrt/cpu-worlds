#!/usr/bin/env python3
"""Writes a plain dense city block (block.glb, places.json) in the format of contracts/scene.md: the stand-in until real cities land.
Usage: plainblock.py FOLDER"""
import json, math, os, random, struct, sys
out = sys.argv[1]; os.makedirs(out, exist_ok=True)
rnd = random.Random(7)
blob = bytearray(); views, accessors, meshes, nodes, lights = [], [], [], [], []
materials = []
def material(base, rough, metal=0, emit=None, nits=0):
    m = {'pbrMetallicRoughness': {'baseColorFactor': [*base, 1], 'roughnessFactor': rough, 'metallicFactor': metal}}
    if emit: m |= {'emissiveFactor': emit, 'extensions': {'KHR_materials_emissive_strength': {'emissiveStrength': nits}}}
    materials.append(m); return len(materials) - 1
def accessor(rows, kind, code, size):
    while len(blob) % 4: blob.append(0)
    start = len(blob); flat = [v for r in rows for v in (r if isinstance(r, tuple) else (r,))]
    blob.extend(struct.pack(f'<{len(flat)}{code}', *flat)); views.append({'buffer': 0, 'byteOffset': start, 'byteLength': len(blob) - start})
    a = {'bufferView': len(views) - 1, 'componentType': size, 'count': len(rows), 'type': kind}
    if kind == 'VEC3': a |= {'min': [min(r[i] for r in rows) for i in range(3)], 'max': [max(r[i] for r in rows) for i in range(3)]}
    accessors.append(a); return len(accessors) - 1
def mesh(boxes):
    """boxes: (x0, y0, z0, x1, y1, z1, material). Y is up."""
    by = {}
    for x0, y0, z0, x1, y1, z1, m in boxes:
        at, no, ix = by.setdefault(m, ([], [], []))
        for n, c in (((1,0,0), ((x1,y0,z1),(x1,y0,z0),(x1,y1,z0),(x1,y1,z1))), ((-1,0,0), ((x0,y0,z0),(x0,y0,z1),(x0,y1,z1),(x0,y1,z0))),
                     ((0,1,0), ((x0,y1,z1),(x1,y1,z1),(x1,y1,z0),(x0,y1,z0))), ((0,-1,0), ((x0,y0,z0),(x1,y0,z0),(x1,y0,z1),(x0,y0,z1))),
                     ((0,0,1), ((x0,y0,z1),(x1,y0,z1),(x1,y1,z1),(x0,y1,z1))), ((0,0,-1), ((x1,y0,z0),(x0,y0,z0),(x0,y1,z0),(x1,y1,z0)))):
            i = len(at); at += c; no += [n] * 4; ix += [i, i + 1, i + 2, i, i + 2, i + 3]
    meshes.append({'primitives': [{'attributes': {'POSITION': accessor(a, 'VEC3', 'f', 5126), 'NORMAL': accessor(n, 'VEC3', 'f', 5126)},
                                   'indices': accessor(i, 'SCALAR', 'I', 5125), 'material': m} for m, (a, n, i) in by.items()]})
    return len(meshes) - 1
def put(m, x, y, z, turn=0, scale=None):
    n = {'mesh': m, 'translation': [x, y, z]}
    if turn: n['rotation'] = [0, math.sin(turn / 2), 0, math.cos(turn / 2)]
    if scale: n['scale'] = list(scale)
    nodes.append(n)
walls = [material(c, 0.85) for c in ((.55,.47,.38), (.36,.20,.15), (.62,.60,.56), (.42,.44,.42), (.66,.52,.36))]
frame, asphalt, pave, steel = material((.10,.10,.11), .5), material((.055,.055,.06), .9), material((.33,.32,.30), .85), material((.55,.55,.57), .35, 1)
dark = material((.03,.04,.05), .08)
lit = [material((.5,.45,.4), .5, 0, c, n) for c, n in (([1,.72,.42], 180), ([1,.80,.56], 320), ([.85,.92,1], 260))]
bulb, sign = material((.8,.8,.8), .4, 0, [1,.78,.5], 9000), [material((.2,.2,.2), .4, 0, c, 600) for c in ([1,.12,.2], [.1,.7,1], [.2,1,.45])]
W, H, D = 3.0, 3.2, .35     # one window bay
def bay(wall, pane):       # outside is +Z, wall surface at z = 0
    return mesh([(0,0,-D,.6,H,0,wall), (W-.6,0,-D,W,H,0,wall), (.6,0,-D,W-.6,.8,0,wall), (.6,H-.5,-D,W-.6,H,0,wall), (.45,.68,0,W-.45,.8,.14,wall),
                 (.6,.8,-D,W-.6,H-.5,-D+.04,pane), (.6,.8,-D+.04,.66,H-.5,-D+.1,frame), (W-.66,.8,-D+.04,W-.6,H-.5,-D+.1,frame), (W/2-.03,.8,-D+.04,W/2+.03,H-.5,-D+.1,frame),
                 (.66,1.9,-D+.04,W-.66,1.96,-D+.1,frame)])
bays = [[bay(w, p) for p in (dark, *lit)] for w in walls]
core = [mesh([(0,0,0,1,1,1,w)]) for w in walls]
slab, road, post = mesh([(-.5,0,-.5,.5,1,.5,pave)]), mesh([(-.5,0,-.5,.5,1,.5,asphalt)]), mesh([(-.06,0,-.06,.06,6,.06,steel), (-.05,5.9,-.05,1.3,6,.05,steel), (.9,5.78,-.12,1.35,5.9,.12,bulb)])
tank, unit = mesh([(-1.2,1,-1.2,1.2,3.4,1.2,steel), (-1.1,0,-1.1,-1,1,-1,steel), (1,0,-1.1,1.1,1,-1,steel), (-1.1,0,1,-1,1,1.1,steel), (1,0,1,1.1,1,1.1,steel)]), mesh([(-.8,0,-.5,.8,1.1,.5,steel), (-.6,1.1,-.3,.6,1.2,.3,frame)])
signs = [mesh([(0,0,0,.15,3.2,.9,s)]) for s in sign]
lights.append({'type': 'spot', 'color': [1,.78,.5], 'intensity': 1300, 'spot': {'innerConeAngle': .5, 'outerConeAngle': 1.25}})
def building(cx, cz, nx, nz, floors, w):
    lx, lz, h = nx * W, nz * W, floors * H
    for side, n, turn in ((0, nx, 0), (1, nz, math.pi / 2), (2, nx, math.pi), (3, nz, -math.pi / 2)):
        for f in range(floors):
            for i in range(n):
                p = i * W; x, z = ((p - lx/2, lz/2), (lx/2, lz/2 - p), (lx/2 - p, -lz/2), (-lx/2, p - lz/2))[side]
                put(bays[w][rnd.choices(range(4), (56, 22, 14, 8))[0]], cx + x, .15 + f * H, cz + z, turn)
    put(core[w], cx - lx/2 + D, .15, cz - lz/2 + D, 0, (lx - 2*D, h, lz - 2*D)); put(core[w], cx - lx/2 - .2, .15 + h, cz - lz/2 - .2, 0, (lx + .4, .5, lz + .4))
    if nx > 3: put(tank, cx + rnd.uniform(-.25, .25) * lx, h + .65, cz + rnd.uniform(-.2, .2) * lz)
    for _ in range(nx): put(unit, cx + rnd.uniform(-.4, .4) * lx, h + .65, cz + rnd.uniform(-.4, .4) * lz, rnd.choice((0, math.pi / 2)))
    if rnd.random() < .7: put(rnd.choice(signs), cx - lx/2 + rnd.randint(1, nx) * W, 4, cz + lz/2 + .02)
cell, count = 34, 6
put(road, 0, -.5, 0, 0, (cell * count + 12, .5, cell * count + 12))
for a in range(count):
    for b in range(count):
        cx, cz = (a - count/2 + .5) * cell, (b - count/2 + .5) * cell; put(slab, cx, 0, cz, 0, (25, .15, 25))
        far = math.hypot(cx, cz) / (cell * count / 2)
        building(cx, cz, rnd.randint(5, 7), rnd.randint(5, 7), max(3, round((1.15 - .6 * far) * rnd.uniform(8, 20))), rnd.randrange(len(walls)))
        for dx, dz, turn in ((-12, -12, -math.pi*3/4), (12, -12, math.pi*3/4), (12, 12, math.pi/4), (-12, 12, -math.pi/4)):
            put(post, cx + dx, .15, cz + dz, -turn + math.pi / 2)
            nodes.append({'translation': [cx + dx + math.cos(turn - math.pi/2) * 1.1, 5.9, cz + dz + math.sin(turn - math.pi/2) * 1.1], 'rotation': [-math.sqrt(.5), 0, 0, math.sqrt(.5)], 'extensions': {'KHR_lights_punctual': {'light': 0}}})
while len(blob) % 4: blob.append(0)
g = {'asset': {'version': '2.0', 'generator': 'cpu-worlds plainblock'}, 'scene': 0, 'scenes': [{'nodes': list(range(len(nodes)))}], 'nodes': nodes, 'meshes': meshes, 'materials': materials,
     'accessors': accessors, 'bufferViews': views, 'buffers': [{'byteLength': len(blob)}], 'extensionsUsed': ['KHR_lights_punctual', 'KHR_materials_emissive_strength'], 'extensions': {'KHR_lights_punctual': {'lights': lights}}}
text = json.dumps(g, separators=(',', ':')).encode(); text += b' ' * (-len(text) % 4)
with open(f'{out}/block.glb', 'wb') as f:
    f.write(struct.pack('<4sII', b'glTF', 2, 28 + len(text) + len(blob)) + struct.pack('<I4s', len(text), b'JSON') + text + struct.pack('<I4s', len(blob), b'BIN\0') + blob)
# Site: middle of face 0 (+X). Up is +X, east +Y, north +Z. The object's Y (up) goes to +X, its X (east) to +Y, its Z (south) to -Z.
R, places = 10_000_000, []
for i, (e, n) in enumerate(((620, -260), (836, -260), (620, -476), (836, -476))):
    x = math.sqrt(R*R - e*e - n*n) + 14
    places.append({'id': f'block-{i}', 'object': 'block.glb', 'planet': 'pelagos', 'position': [x, e, n], 'rotation': [math.sqrt(.5), math.sqrt(.5), 0, 0], 'lamps_on': [18, 6]})
json.dump({'version': 1, 'places': places}, open(f'{out}/places.json', 'w'), indent=1)
