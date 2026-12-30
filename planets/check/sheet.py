"""Pictures of draw side by side. Needs pillow.
sheet.py out.jpg <columns> <picture or folder> ...    a folder stands for all its pictures, nearest first"""
import pathlib, sys
from PIL import Image, ImageDraw

NAMES = '30 cm,67 cm,1.5 m,3.3 m,7.4 m,16 m,37 m,82 m,180 m,405 m,900 m,2 km,4.5 km,10 km,22 km,50 km,110 km,245 km,550 km,1200 km,2700 km,6000 km,13500 km,30000 km'.split(',')
if __name__ == '__main__':
    out, columns, *rest = sys.argv[1:]
    files = [f for p in map(pathlib.Path, rest) for f in (sorted(q for q in p.iterdir() if q.suffix in ('.ppm', '.jpg')) if p.is_dir() else [p])]
    pics = [Image.open(f).convert('RGB') for f in files]
    w, h = pics[0].size; n = min(int(columns), len(pics)); sheet = Image.new('RGB', (n * (w + 6), -(-len(pics) // n) * (h + 6)))
    for i, (f, p) in enumerate(zip(files, pics)):
        ImageDraw.Draw(p).text((8, 6), f"{f.parent.name}  {NAMES[int(f.name[:2]) - 1]}", fill=(255, 220, 0), stroke_width=2, stroke_fill=(0, 0, 0), font_size=18)
        sheet.paste(p, (i % n * (w + 6), i // n * (h + 6)))
    sheet.save(out, quality=88)
