"""Build the rotor test once per distinct craft implementation."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

game = Path(__file__).resolve().parents[1]
places = game/'places'
source = 'traffic/lines-1/rotor-guard.hpp'
tested = set()


def check(label, mapping, includes):
    print(label, flush=True)
    with tempfile.TemporaryDirectory() as temp:
        root = Path(temp)
        for name, file in mapping.items():
            if name.endswith(('.hpp', '.h', '.inc')):
                target = root/name
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(game/file, target)
        flags = ['-std=c++17', '-O2', '-pthread', '-march=native', '-ffp-contract=off']
        flags += ['-I'+folder for folder in includes]
        if os.getenv('SAN'):
            flags += ['-fsanitize=address,undefined', '-fno-omit-frame-pointer']
        subprocess.run([os.environ.get('CXX', 'c++'), *flags, game/'test/city-rotor.cpp',
                        '-o', 'rotor-check'], cwd=root, check=True)
        subprocess.run([str(root/'rotor-check')], cwd=root, check=True)


for kit in json.loads((places/'places.json').read_text())['places']:
    mapping = json.loads((places/kit['folder']/'files.json').read_text())
    for name, file in mapping.items():
        if not name.endswith('/craft.hpp'):
            continue
        if '#include "rotor-guard.hpp"' not in (game/file).read_text():
            continue
        directory = Path(name).parent
        assert mapping[str(directory/'rotor-guard.hpp')] == source
        if file not in tested:
            if 'paired' in kit:
                if directory.parts[1] != str(kit['slot']):
                    continue
                folders = kit['paired']['halves'][directory.parts[2]]
            else:
                folders = kit['includes']
            check(file, mapping, [str(directory), *folders])
            tested.add(file)

headers = {str(f.relative_to(game/'traffic')): str(f.relative_to(game))
           for f in (game/'traffic').rglob('*.hpp')}
headers.update({'core.h': 'scene/core.h',
                'lines-1/cylinder-projection.hpp': 'scene/render/cylinder-projection.hpp'})
check('traffic', headers, ['lines-1', 'structure'])
