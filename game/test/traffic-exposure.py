"""Use the production traffic include map and compiler flags in a temporary directory."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

game=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(game))
import build

files,flags,_=build.steps()['traffic']
with tempfile.TemporaryDirectory() as temp:
    root=Path(temp)
    for target,source in files.items():
        path=root/target
        path.parent.mkdir(parents=True,exist_ok=True)
        shutil.copyfile(game/source,path)
    source=game/'test'/'traffic-exposure.cpp'
    args=[*flags[:flags.index('-c')],'-Irender',str(source),'-o','detector']
    subprocess.run(args,cwd=root,check=True)
    subprocess.run([str(root/'detector')],cwd=root,check=True)
