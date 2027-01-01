"""Identify the source of a prepared world field, including its local includes.

Run from the data producer as well as the game build. Hash names relative to the
scene, never the build directory or a machine's file dates. Source changes can
invalidate a saved field even if the storage format and the inputs still fit.
"""
import hashlib
from pathlib import Path
import re


_INCLUDE = re.compile(rb'^\s*#\s*include\s*"([^"]+)"', re.M)


def identity(scene, root):
    digest = hashlib.sha256()
    todo = [scene / root]
    seen = set()
    while todo:
        path = todo.pop().resolve()
        if path in seen:
            continue
        seen.add(path)
        data = path.read_bytes()
        digest.update(path.relative_to(scene).as_posix().encode() + b'\0')
        digest.update(hashlib.sha256(data).digest())
        for name in _INCLUDE.findall(data):
            for folder in (path.parent, scene, scene / 'render', scene / 'parts', scene / 'kit'):
                child = folder / name.decode()
                if child.is_file():
                    todo.append(child)
                    break
            else:
                raise ValueError(f'Cannot resolve {name!r} in {path.name}')
    return digest.hexdigest()


def flags(scene=Path(__file__).resolve().parent):
    scene = Path(scene).resolve()
    sky = identity(scene, 'render/maps.hpp')
    rivers = identity(scene, 'render/watershed.hpp')
    # Preserve the archive shipped before automatic source tracking only for
    # the exact solver tree that wrote it. The loader also validates the
    # physical input headers, recharge and projection against the live world.
    if rivers == '22c6818656d5009a9214a22e0791145f47b98fc0e11e3bd334d39eede4c02d27':
        rivers = '4718b3e77effa0fd'
    return [f'-DPERI_SKY_REV=0x{sky[:16]}ULL', f'-DPERI_WATERSHED_REV=0x{rivers[:16]}ULL']


if __name__ == '__main__':
    print(*flags())
