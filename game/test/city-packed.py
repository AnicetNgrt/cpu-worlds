"""Trace through every native program that seals its source with civ::pack."""
from pathlib import Path
import sys,os,json,shutil,subprocess,tempfile
game=Path(__file__).resolve().parents[1]
places=game/'places'
doc=json.loads((places/'places.json').read_text())
tested=0
for item in doc['places']:
    path=places/item['folder']/'files.json'
    if not path.is_file():continue
    files=json.loads(path.read_text())
    name=files.get(item['unit'])
    if not name:continue
    source=(game/name).read_text()
    if 'civ::pack(' not in source or 'fixtures.compile(' not in source:continue
    print(item['name'],flush=True)
    tested+=1
    with tempfile.TemporaryDirectory() as temp:
        root=Path(temp)
        for key,src in files.items():
            if not key.endswith(('.hpp','.h','.inc')):continue
            dst=root/key
            dst.parent.mkdir(exist_ok=True,parents=True)
            shutil.copyfile(game/src,dst)
        flags=['-std=c++17','-pthread','-O1','-ffp-contract=off',*['-I'+k for k in item['includes']]]
        if sys.platform=="darwin":
            # malloc_trim releases unused heap pages on Linux. No Darwin equivalent.
            (root/'malloc.h').write_text('#pragma once\ninline int malloc_trim(unsigned long){return 0;}\n')
            flags.append('-I.')
        if os.getenv('SAN'):flags+=['-fsanitize=address,undefined','-fno-omit-frame-pointer']
        subprocess.run([os.environ.get('CXX','c++'),*flags,game/'test/city-packed.cpp','-o','packed'],cwd=root,check=True)
        subprocess.run([str(root/'packed')],cwd=root,env={**os.environ,'PERI_CIV_LEAN':'1'},check=True)
assert tested
