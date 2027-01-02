"""Build the same craft includes the active city renderer uses."""
import json, os, shutil, subprocess, tempfile
from pathlib import Path
game=Path(__file__).resolve().parents[1]
places=game/'places'
doc=json.loads((places/'places.json').read_text())
for model in ('ark','breakers-wreck'):
    kit=next(x for x in doc['places'] if x['name']==model)
    with tempfile.TemporaryDirectory() as temp:
        root=Path(temp)
        for name,source in json.loads((places/kit['folder']/'files.json').read_text()).items():
            if not name.endswith(('.hpp','.h','.inc')):continue
            dest=root/name
            dest.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(game/source,dest)
        flags=['-std=c++17','-O2','-pthread','-march=native','-ffp-contract=off',*['-I'+k for k in kit['includes']]]
        if os.getenv('SAN'):flags+=['-fsanitize=address,undefined','-fno-omit-frame-pointer']
        subprocess.run([os.environ.get('CXX','c++'),*flags,game/'test/city-craft.cpp','-o','craft-check'],cwd=root,check=True)
        subprocess.run([str(root/'craft-check')],cwd=root,check=True)
