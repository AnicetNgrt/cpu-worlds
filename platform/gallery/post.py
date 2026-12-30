"""Runs on the gallery VM, started by tools/show. Prepares pictures and films, then tells the gallery server.
usage: post.py FOLDER   or   post.py --check
FOLDER holds "note", "kind" (each or pair), the files, named 1-name, 2-name, ..., and for a pair maybe "group", "labels" (two lines) and "game"."""
import fcntl, hashlib, json, os, shutil, subprocess, sys, urllib.request
from fractions import Fraction
from PIL import Image, ImageChops

ROOT = os.path.expanduser(os.environ.get('GALLERY_ROOT') or '~/gallery')
BASE = 'http://127.0.0.1:' + (os.environ.get('GALLERY_PORT') or '8080')
PICTURES = {'png', 'jpg', 'jpeg', 'webp', 'ppm', 'bmp'}
FILMS = {'mp4', 'webm', 'mov', 'mkv'}
LONGEST = 300  # seconds
FF = ['nice', 'ffmpeg', '-nostdin', '-v', 'error', '-y']


def call(path, body=None):
    key = open(ROOT + '/key').read().strip()
    r = urllib.request.Request(BASE + path, data=body, headers={'X-Upload-Key': key})
    return urllib.request.urlopen(r, timeout=30).read()


def run(*a):
    p = subprocess.run(a, capture_output=True, text=True)
    if p.returncode:
        sys.exit('ffmpeg failed: ' + (p.stderr.strip().splitlines() or ['no reason given'])[-1])
    return p.stdout


class Source:
    """One file as it came: its size, a picture of it, and for films how it is coded."""

    def __init__(self, path):
        self.path, self.name = path, os.path.basename(path).split('-', 1)[1]
        ext = self.name.rsplit('.', 1)[-1].lower()
        self.film = ext in FILMS
        if not self.film and ext not in PICTURES:
            sys.exit(f'{self.name}: not a picture ({", ".join(sorted(PICTURES))}) or film ({", ".join(sorted(FILMS))})')
        if self.film:
            self.probe()
            still = path + '.png'
            run(*FF, '-ss', str(self.seconds / 2), '-i', path, '-frames:v', '1', still)
            path = still
        try:
            im = Image.open(path)
            im.load()
        except Exception as e:
            sys.exit(f'{self.name}: cannot be read ({e})')
        if im.mode != 'RGB':
            im = im.convert('RGBA')
            flat = Image.new('RGB', im.size, (40, 40, 40))
            flat.paste(im, mask=im.getchannel('A'))
            im = flat
        self.picture = im
        self.size = im.size

    def probe(self):
        p = subprocess.run(['ffprobe', '-v', 'error', '-select_streams', 'v:0', '-show_entries',
                            'stream=codec_name,pix_fmt,width,avg_frame_rate:format=duration,bit_rate', '-of', 'json', self.path],
                           capture_output=True, text=True)
        try:
            d = json.loads(p.stdout)
            s, f = d['streams'][0], d['format']
            self.seconds = float(f['duration'])
            self.rate = Fraction(s['avg_frame_rate'])
        except (ValueError, KeyError, IndexError, ZeroDivisionError):
            sys.exit(f'{self.name}: not a complete film')
        if self.seconds > LONGEST:
            sys.exit(f'{self.name}: {self.seconds:.0f} seconds long, at most {LONGEST}')
        self.ready = (s['codec_name'] == 'h264' and s['pix_fmt'] == 'yuv420p' and s['width'] <= 1920
                      and int(f.get('bit_rate', 1 << 30)) < 25_000_000)


def difference(a, b):
    """Percent of the picture that visibly differs. Shrinking 4 times first leaves out single noisy pixels."""
    d = ImageChops.difference(a.reduce(4), b.reduce(4)).split()
    h = ImageChops.lighter(ImageChops.lighter(d[0], d[1]), d[2]).histogram()
    return 100 * sum(h[8:]) / sum(h)


def small(pictures, dst):
    gap = 8 if len(pictures) > 1 else 0
    small = [p.resize((640, max(1, round(640 * p.height / p.width))), Image.LANCZOS) for p in pictures]
    out = Image.new('RGB', (640 * len(small) + gap * (len(small) - 1), small[0].height), (255, 255, 255))
    for i, p in enumerate(small):
        out.paste(p, (i * (640 + gap), 0))
    out.save(dst, 'WEBP', quality=75, method=2)


def encode(sources, dst):
    """One film. A pair becomes one file with the two halves next to each other, so they cannot drift apart."""
    even = "scale='min(1920,iw)':-2,crop=trunc(iw/2)*2:trunc(ih/2)*2,setsar=1,format=yuv420p"
    end = ['-map_metadata', '-1', '-map_chapters', '-1', '-movflags', '+faststart']
    h264 = ['-c:v', 'libx264', '-preset', 'veryfast', '-crf', '19', '-maxrate', '20M', '-bufsize', '40M']
    with open('/var/tmp/show-film.lock', 'w') as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)  # one at a time, so pictures stay quick
        if len(sources) == 2:
            graph = f'[0:v]setpts=PTS-STARTPTS,{even}[a];[1:v]setpts=PTS-STARTPTS,{even}[b];[a][b]hstack[v]'
            run(*FF, '-i', sources[0].path, '-i', sources[1].path, '-filter_complex', graph, '-map', '[v]',
                '-r', str(min(60, max(s.rate for s in sources))), *h264,
                *end, dst)
        elif sources[0].ready:
            run(*FF, '-i', sources[0].path, '-map', '0:v:0', '-map', '0:a:0?', '-c:v', 'copy', '-c:a', 'aac',
                *end, dst)
        else:
            run(*FF, '-i', sources[0].path, '-map', '0:v:0', '-map', '0:a:0?', '-vf', even, *h264, '-c:a', 'aac',
                *end, dst)


def post(folder, note, sources, more={}):
    pair, film = len(sources) == 2, sources[0].film
    h = hashlib.sha256(json.dumps(['cpu-worlds', note, pair, more] if more else ['cpu-worlds', note, pair]).encode())
    for s in sources:
        h.update(open(s.path, 'rb').read())
    pid = h.hexdigest()[:16]
    out = {}  # ending -> finished file
    if film:
        out['mp4'] = f'{folder}/{pid}.mp4'
        encode(sources, out['mp4'])
    else:
        for s, end in zip(sources, ('a.webp', 'b.webp') if pair else ('webp',)):
            out[end] = f'{folder}/{pid}.{end}'
            if pair:
                s.picture.save(out[end], 'WEBP', lossless=True, quality=20, method=1)
            else:
                s.picture.save(out[end], 'WEBP', quality=93, method=2)
    out['t.webp'] = f'{folder}/{pid}.t.webp'
    small([s.picture for s in sources], out['t.webp'])
    for end, f in out.items():
        # Copied under another name first, so nobody loads half a file. Linking never replaces a file.
        part = f'{ROOT}/m/.{pid}.{end}.{os.getpid()}'
        try:
            shutil.copyfile(f, part)
            os.link(part, f'{ROOT}/m/{pid}.{end}')
        except FileExistsError:
            pass
        finally:
            os.unlink(part)
    kind = ('films' if pair else 'mp4') if film else ('pair' if pair else 'webp')
    w, h = sources[0].size
    call('/publish', json.dumps({**more, 'id': pid, 'k': kind, 'w': w, 'h': h, 'n': note,
                                 'p': 'cpu-worlds/' + ' | '.join(s.name for s in sources)}).encode())
    print('in the gallery:', ' | '.join(s.name for s in sources))


def main():
    if sys.argv[1] == '--check':
        print('gallery answers, %d pairs from the game, %d trials and %d older items' % tuple(json.loads(call('/api?s=' + s))['total'] for s in ('game', 'trials', 'old')))
        return
    folder = sys.argv[1]
    if shutil.disk_usage(ROOT).free < 3 << 30:
        sys.exit('the gallery VM has less than 3 GB free, tell the platform agent')
    note = open(folder + '/note', encoding='utf-8').read().strip()
    files = sorted((f for f in os.listdir(folder) if f[0].isdigit()), key=lambda f: int(f.split('-')[0]))
    sources = [Source(f'{folder}/{f}') for f in files]
    if open(folder + '/kind').read().strip() != 'pair':
        for s in sources:
            post(folder, note, [s])
        return
    a, b = sources
    if a.film != b.film:
        sys.exit('refused: a pair is two pictures or two films, not one of each')
    if a.size != b.size:
        sys.exit('refused: the sizes differ, %d x %d and %d x %d' % (*a.size, *b.size))
    if a.film and abs(a.seconds - b.seconds) > .2:
        print(f'WARNING: the films last {a.seconds:.1f} and {b.seconds:.1f} seconds. The shorter one holds its last picture.')
    d = difference(a.picture, b.picture)
    read = lambda name: open(f'{folder}/{name}', encoding='utf-8').read().strip() if os.path.exists(f'{folder}/{name}') else ''
    more = {'g': read('group'), 'l': read('labels').split('\n') if read('labels') else None, 'game': os.path.exists(folder + '/game')}
    post(folder, note, sources, {k: v for k, v in more.items() if v})
    print(f'{d:.1f}% of the picture visibly differs' + (' (middle of the films)' if a.film else ''))
    if d < 5:
        print('WARNING: these two look nearly the same. The user cannot tell such pairs apart. Show a bolder change or a closer view.')


main()
