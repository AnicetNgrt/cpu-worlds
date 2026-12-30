"""The "why" page: click a spot on a picture and read its rock, age, flows and what made it, at every level. Needs pillow, `make build/draw build/why`.
why.py <planet> <data or -> <level> <tiles or -> <latitude> <longitude> <out.html> [at=...]    draws the spot and writes one page that opens anywhere"""
import base64, gzip, io, json, pathlib, re, subprocess, sys, tempfile
from PIL import Image
HERE = pathlib.Path(__file__).parent
sys.path[:0] = [str(HERE.parent / 'state'), str(HERE)]
from sheet import NAMES
from tile import LAYERS, PLANETS

PAGE = """<!doctype html><meta charset="utf-8"><title>Why: TITLE</title>
<style>body{margin:0;background:#16181b;color:#e8e6e1;font:15px/1.45 system-ui;display:flex;height:100vh}#left{flex:1;overflow:auto;padding:10px}#right{width:520px;overflow:auto;padding:14px;background:#1f2226}
#box{position:relative;display:inline-block}#mark{position:absolute;width:14px;height:14px;margin:-9px;border:2px solid #ffd23f;border-radius:50%;pointer-events:none;display:none}canvas{max-width:100%;cursor:crosshair}
button{background:#2c3036;color:inherit;border:0;padding:4px 8px;margin:2px;border-radius:4px}button.on{background:#ffd23f;color:#111}table{border-collapse:collapse;width:100%}td,th{padding:3px 8px 3px 0;text-align:left;vertical-align:top;border-bottom:1px solid #333}h2{margin:12px 0 4px;font-size:17px}.dim{color:#9a978f}</style>
<div id="left"><div id="tabs"></div><div id="box"><canvas id="pic"></canvas><div id="mark"></div></div></div><div id="right">Click a spot.</div>
<script>
const D=DATA, NOW={i:0,level:-1,p:-1}, $=q=>document.querySelector(q);
const bytes=s=>new Response(new Blob([Uint8Array.from(atob(s),c=>c.charCodeAt(0))]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer();
async function open_(i){NOW.i=i;NOW.p=-1;const v=D.views[i];if(!v.s){const b=await bytes(v.state),h=new Uint32Array(b,0,3);let o=12+h[1]*4;v.ids=[...new Uint32Array(b,12,h[1])];v.s=[];for(let k=0;k<h[2];k++){const q=new Uint32Array(b,o,2);o+=8;const cell=new Int32Array(b,o,h[0]);o+=h[0]*4;const val=new Float32Array(b,o,q[1]*h[1]);o+=q[1]*h[1]*4;v.s.push({level:q[0],cell,val})}}
const im=new Image;im.onload=()=>{const c=$('#pic');c.width=im.width;c.height=im.height;c.getContext('2d').drawImage(im,0,0)};im.src=v.pic;$('#mark').style.display='none';[...$('#tabs').children].forEach((b,k)=>b.className=k==i?'on':'')}
const two=v=>Math.abs(v)>=1e5||v&&Math.abs(v)<1e-3?v.toExponential(2):+v.toPrecision(3)+'';
function show(name,unit,v){if(D.names[name])return D.names[name][Math.round(v)]||v;const m=unit.match(/^log2 (.*)/);return m?two(2**v)+' '+m[1]:two(v)+(unit=='1'||unit=='0-1'||unit=='id'?'':' '+unit)}
function tell(){const v=D.views[NOW.i],all=v.s.filter(s=>s.cell[NOW.p]>=0);if(!all.length){$('#right').textContent='Sky.';return}
const at=(s,n)=>{const k=v.ids.findIndex(i=>D.layers[i]&&D.layers[i].name==n);return s.val[s.cell[NOW.p]*v.ids.length+k]},cell=s=>D.radius*Math.PI/2/256/2**s.level;
if(NOW.level<0||NOW.level>=all.length)NOW.level=all.length-1;const s=all[NOW.level],has=n=>!isNaN(at(s,n));let t='<h2>What made it</h2>';
const c=has('cause')?D.names.cause[at(s,'cause')]:null;if(!c||at(s,'cause')==0)t+='<p><b>Nobody knows.</b> No process is recorded here. That is a bug.</p>';else{t+=`<p>Mostly: <b>${c}</b>${has('cause_share')?' ('+Math.round(100*at(s,'cause_share'))+'%)':''}.`;if(has('cause2')&&at(s,'cause2'))t+=` Then: ${D.names.cause[at(s,'cause2')]}.`;t+='</p>'}
t+='<h2>At every level</h2><table><tr><th>cell<th>height<th>rock<th>cause';all.forEach((q,k)=>{const o=(n,u)=>isNaN(at(q,n))?'<span class=dim>?</span>':show(n,u,at(q,n));t+=`<tr style="cursor:pointer;${k==NOW.level?'color:#ffd23f':''}" onclick="NOW.level=${k};tell()"><td>${two(cell(q))} m<td>${o('ground','m')}<td>${o('rock','id')}<td>${o('cause','id')}`});
t+=`</table><h2>Everything here, cell of ${two(cell(s))} m</h2><table>`;v.ids.forEach((id,k)=>{const l=D.layers[id],x=s.val[s.cell[NOW.p]*v.ids.length+k];if(l&&!isNaN(x))t+=`<tr><td>${l.name}<td>${show(l.name,l.unit,x)}<td class=dim>${l.meaning}`});$('#right').innerHTML=t+'</table>'}
$('#pic').onclick=e=>{const c=e.target,b=c.getBoundingClientRect(),x=(e.clientX-b.left)/b.width,y=(e.clientY-b.top)/b.height,w=c.width>>3,h=c.height>>3;NOW.p=Math.min(h-1,y*h|0)*w+Math.min(w-1,x*w|0);NOW.level=-1;const m=$('#mark');m.style.display='block';m.style.left=100*x+'%';m.style.top=100*y+'%';tell()};
D.views.forEach((v,i)=>{const b=document.createElement('button');b.textContent=v.name;b.onclick=()=>open_(i);$('#tabs').append(b)});open_(0);
</script>"""


def names(file):
    return {int(m[1]): m[2].strip().replace('_', ' ') for m in re.finditer(r'^[A-Z]+\((\d+), (.*?)\)$', (HERE.parent / 'state' / file).read_text(), re.M)}


def main(planet, data, level, tiles, lat, lon, out, *rest):
    build = HERE.parent / 'build'; views = []
    with tempfile.TemporaryDirectory() as t:
        subprocess.run([build / 'draw', planet, data, level, tiles, t + '/p', lat, lon, 'colour=1', 'size=1120x640', *rest], check=True, stdout=subprocess.DEVNULL)
        subprocess.run([build / 'why', planet, data, level, tiles, t + '/p', t + '/s'], check=True)
        for f in sorted(pathlib.Path(t, 's').glob('*.state')):
            b = io.BytesIO(); Image.open(f'{t}/p/{f.stem}-colour.ppm').save(b, 'JPEG', quality=85); at, view = f.stem.split('-')
            views.append(dict(name=f"{NAMES[int(at) - 1]} {view}", pic='data:image/jpeg;base64,' + base64.b64encode(b.getvalue()).decode(), state=base64.b64encode(gzip.compress(f.read_bytes(), 6)).decode()))
    causes = {k: v.split(', ', 1)[-1] for k, v in names('causes.def').items()}; short = lambda f: {k: v.split(',')[0] for k, v in names(f).items()}
    d = dict(views=views, layers=LAYERS, radius=PLANETS[planet], names=dict(cause=causes, cause2=causes, rock=short('rocks.def'), plant=short('plants.def')))
    pathlib.Path(out).write_text(PAGE.replace('TITLE', f'{planet} {lat} {lon}').replace('DATA', json.dumps(d).replace('</', '<\\/'), 1))
    print(f'{out}: {len(views)} pictures, {pathlib.Path(out).stat().st_size / 1e6:.1f} MB')


if __name__ == '__main__':
    if len(sys.argv) < 8:
        sys.exit(__doc__)
    main(*sys.argv[1:])
