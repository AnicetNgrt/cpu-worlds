"""Verify the assembled city programs and their shared physical source index."""
import json, os, re, shutil, subprocess, tempfile
from pathlib import Path
game=Path(__file__).resolve().parents[1]
places=game/'places'
doc=json.loads((places/'places.json').read_text())
table=(places/'controls/places-table.cpp').read_text()
rows={name:(int(ver),row.split(',')) for name,ver,row in
      re.findall(r'\{"([^"]+)",(\d+),\{([^{}]+)\}\}',table,re.M)}
assert len(doc['places'])==len(rows)
tested=0
for item in doc['places']:
    version,row=rows[item['name']]
    if version not in (9,11):continue
    for i,method in enumerate(('emitterBounds','traceEmission'),20):
        symbol=f'civ{item["slot"]}_{method}'
        assert row[i]=='(void*)'+symbol and method in item['exports'],item['name']
        if 'paired' in item:
            pair=item['paired']
            assert symbol in pair['keep']
            assert any(n==symbol and m in pair['public'] for m,n in pair['rename'])
    tested+=1
print(tested,'physical programs have geometry and direct visibility hooks')
# Use a complete instance of the real building kit, including its BVH.
for model in ('shipstreet','walk-town'):
    kit=next(x for x in doc['places'] if x['name']==model)
    with tempfile.TemporaryDirectory() as temp:
        root=Path(temp)
        for name,source in json.loads((places/kit['folder']/'files.json').read_text()).items():
            if not name.endswith(('.hpp','.h','.inc')):continue
            dest=root/name
            dest.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(game/source,dest)
        flags=['-std=c++17','-O2','-pthread','-ffp-contract=off',*['-I'+k for k in kit['includes']]]
        if model=='walk-town':flags+=['-DVERIFY_OWNER']
        if os.getenv('SAN'):flags+=['-fsanitize=address,undefined','-fno-omit-frame-pointer']
        subprocess.run([os.environ.get('CXX','c++'),*flags,game/'test/city-fixture.cpp','-o','fixture'],cwd=root,check=True)
        subprocess.run([str(root/'fixture')],cwd=root,check=True)
