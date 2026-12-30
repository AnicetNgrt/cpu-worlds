"""The gallery, runs on its own VM. Reads are gated by the private link, writes also need the key in the file "key".
Three sections: "game", pairs drawn by the live game's own program; "trials", all else sent by tools/show; "old", the 134,000 from before."""
import bisect, http.server, json, os, re, threading, time, mimetypes, hmac
from urllib.parse import urlsplit, parse_qs
ROOT = os.path.expanduser(os.environ.get('GALLERY_ROOT') or '~/gallery'); M = ROOT + '/m'; DB = ROOT + '/index.jsonl'
os.makedirs(M, exist_ok=True)
KEY = open(ROOT + '/key').read().strip()
lock = threading.Lock(); items = {}
if os.path.exists(DB):
    for l in open(DB, encoding='utf-8'):
        try: i = json.loads(l); items[i['id']] = i
        except ValueError: pass
def newest(i): return -i['t'], i['id']
def is_new(i): return i['p'].startswith('cpu-worlds/')
def section(i): return 'old' if not is_new(i) else 'game' if i.get('game') else 'trials'
order = {'game': [], 'trials': [], 'old': []}
for i in sorted(items.values(), key=newest): order[section(i)].append(i)
TRAILER = re.compile(r'trailer_[0-9]{3,9}\.mp4')
cuts = {}
def index_cut(item):
    if item.get('k') != 'mp4' or not isinstance(item.get('p'), str) or is_new(item): return
    name = os.path.basename(item['p'])
    if TRAILER.fullmatch(name):
        item['trailer'] = name
        cuts[name] = item
for item in reversed(order['old']): index_cut(item)
shows = {}; SDB = ROOT + '/shows.jsonl'
def addshow(x):
    o = shows.get(x['id'])
    if not o or o['at'] < x['at']: shows[x['id']] = x
if os.path.exists(SDB):
    for l in open(SDB, encoding='utf-8'):
        try: addshow(json.loads(l))
        except ValueError: pass
RAW = ROOT + '/raw'; os.makedirs(RAW, exist_ok=True); BAD = ROOT + '/bad.txt'
known = set(items) | (set(open(BAD).read().split()) if os.path.exists(BAD) else set())
import heapq, io, subprocess
from PIL import Image
Image.MAX_IMAGE_PIXELS = 400_000_000
cv = threading.Condition(); jobs = {0: [], 1: []}
VID = {'mp4', 'webm', 'mov', 'mkv', 'avi'}
def queue(j):
    known.add(j['id'])
    with cv: heapq.heappush(jobs[int(j['ext'] in VID)], (-j['t'], j['id'], j)); cv.notify_all()
for f in os.listdir(RAW):
    if f.endswith('.json'):
        try: queue(json.load(open(RAW + '/' + f)))
        except ValueError: pass
def publish(i):
    with lock:
        with open(DB, 'a', encoding='utf-8') as f: f.write(json.dumps(i) + '\n')
        index_cut(i)
        s = section(i)
        l = [o for o in order[s] if o['id'] != i['id']]
        bisect.insort(l, i, key=newest)
        items[i['id']] = i; order[s] = l
def webp(im, w, q, dst):
    im = im.copy(); im.thumbnail((w, w * 2)); im.save(dst, 'WEBP', quality=q, method=2)
def validate_cut(path, ff):
    # The uploader supplies closed, faststart MP4s. A missing tail must not
    # become a playable-looking entry. Check box boundaries and decode to EOF.
    with open(path, 'rb') as f:
        end = os.fstat(f.fileno()).st_size
        moov = mdat = False
        while f.tell() < end:
            start = f.tell()
            size, kind = int.from_bytes(f.read(4), 'big'), f.read(4)
            if size == 1: size = int.from_bytes(f.read(8), 'big')
            if size < f.tell() - start or size < 8 or start + size > end:
                raise ValueError('incomplete MP4')
            if kind == b'moov': moov = True
            if kind == b'mdat':
                if not moov: raise ValueError('faststart required')
                mdat = True
            f.seek(start + size)
    if not mdat: raise ValueError('missing media')
    subprocess.run(ff + ['-xerror', '-threads', '1', '-i', path, '-map', '0:v:0', '-map', '0:a:0?', '-f', 'null', '-'],
                   check=True, timeout=3600, capture_output=True)
def process(j):
    i, e = j['id'], j['ext']; p = RAW + '/' + i + '.' + e; o = M + '/' + i; k = 'webp'
    name = os.path.basename(j['p'])
    cut = e == 'mp4' and TRAILER.fullmatch(name)
    if e in VID:
        k = 'mp4'; ff = ['nice', 'ffmpeg', '-nostdin', '-v', 'error', '-y']
        if cut:
            if name in cuts and cuts[name]['id'] != i: raise FileExistsError(name)
            validate_cut(p, ff)
        else:
            subprocess.run(ff + ['-i', p, '-map', '0:v:0', '-map', '0:a:0?', '-vf', "scale='trunc(min(1280,iw)/2)*2':-2", '-c:v', 'libx264', '-preset', 'veryfast', '-crf', '25', '-maxrate', '5M', '-bufsize', '10M', '-pix_fmt', 'yuv420p', '-c:a', 'aac', '-movflags', '+faststart', o + '.mp4'], check=True, timeout=3600, capture_output=True)
        vf = 'scale=400:-2,thumbnail=30' if cut else 'thumbnail=30'
        png = subprocess.run(ff + ['-i', p if cut else o + '.mp4', '-vf', vf, '-frames:v', '1', '-f', 'image2pipe', '-c:v', 'png', '-'], check=True, timeout=600, capture_output=True).stdout
        im = Image.open(io.BytesIO(png)).convert('RGB')
    else:
        im = Image.open(p)
        if e == 'gif' and getattr(im, 'is_animated', False): k = 'gif'
        im.load(); im = im.convert('RGBA' if im.mode in ('RGBA', 'LA', 'P') else 'RGB')
        if im.mode == 'RGBA':
            bg = Image.new('RGB', im.size, (40, 40, 40)); bg.paste(im, mask=im.getchannel('A')); im = bg
        if k == 'webp': webp(im, 2560, 85, o + '.webp')
    webp(im, 400, 70, o + '.t.webp')
    if k == 'gif': os.replace(p, o + '.gif')
    if cut:
        # Same filesystem. No extra storage for a long cut and no overwrite.
        # Keep the raw side until the index write finishes for crash recovery.
        try: os.link(p, o + '.mp4')
        except FileExistsError:
            if not os.path.samefile(p, o + '.mp4'): raise
    publish({'id': i, 't': j['t'], 'k': k, 'p': name if cut else j['p']})
def work(kind):
    while 1:
        with cv:
            while not jobs[kind]: cv.wait()
            j = heapq.heappop(jobs[kind])[2]
        try:
            if j['id'] not in items: process(j)
        except Exception as e:
            print('bad', j, repr(e)[:300], flush=True)
            with open(BAD, 'a') as f: f.write(j['id'] + '\n')
        for x in (j['ext'], 'json'):
            try: os.remove(RAW + '/' + j['id'] + '.' + x)
            except OSError: pass
NAME = re.compile(r'^[a-f0-9]{16}\.((t|a|b)\.webp|webp|mp4|gif)$')
FILES = {'webp': ('webp',), 'pair': ('a.webp', 'b.webp'), 'mp4': ('mp4',), 'films': ('mp4',)}  # kind -> endings
PAIRS = {'pair', 'films'}; MOVES = {'mp4', 'films'}
PAGE = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'page.html'), encoding='utf-8').read()
def listing(q):
    '''One page of 60 items, newest first. s: section, v: films, pr: pairs, f: shown to the user, tr: trailers, q: words'''
    w = q.get('q', '').lower().split(); v = q.get('v') == '1'; pr = q.get('pr') == '1'
    with lock:
        if q.get('s') in ('game', 'trials'): o = order[q['s']]
        elif q.get('tr') == '1': o = sorted(cuts.values(), key=newest)
        elif q.get('f') == '1': o = sorted(({**items[i], 't': x['at'], 'n': x['n'], 'by': x['by']} for i, x in shows.items() if i in items), key=newest)
        else: o = order['old']
    if w or v or pr:
        o = [i for i in o if (not v or i['k'] in MOVES) and (not pr or i['k'] in PAIRS) and all(x in (i['p'] + ' ' + i.get('n', '') + ' ' + i.get('g', '')).lower() for x in w)]
    a = bisect.bisect_right(o, (-float(q['before']), q.get('bid', '')), key=newest) if 'before' in q else 0
    return {'total': len(o), 'items': o[a:a + 60]}

class H(http.server.BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    def log_message(self, *a): pass
    def out(self, code, body=b'', ct='text/plain', **h):
        self.send_response(code); self.send_header('Content-Type', ct); self.send_header('Content-Length', str(len(body)))
        for k, v in h.items(): self.send_header(k.replace('_', '-'), v)
        self.end_headers(); self.wfile.write(body)
    def do_GET(self):
        s = urlsplit(self.path); q = {k: v[0] for k, v in parse_qs(s.query).items()}
        if s.path == '/':
            # The first pictures come with the page, which saves a trip.
            start = next(s for s in order if order[s])
            first = json.dumps({'s': start, **listing({'s': start})}).replace('<', '\\u003c')
            return self.out(200, PAGE.replace('/*FIRST*/null', first).encode(), 'text/html; charset=utf-8', Cache_Control='no-store', Referrer_Policy='no-referrer')
        if s.path == '/api': return self.out(200, json.dumps(listing(q)).encode(), 'application/json', Cache_Control='no-store')
        if s.path == '/ids':
            b = json.dumps(list(known)).encode()
            return self.out(200, b, 'application/json', Cache_Control='no-store')
        n = s.path[3:]
        filename = None
        if s.path.startswith('/m/') and TRAILER.fullmatch(n):
            with lock: movie = cuts.get(n)
            if not movie: return self.out(404)
            filename, n = n, movie['id'] + '.mp4'
        if s.path.startswith('/m/') and NAME.match(n) and os.path.exists(M + '/' + n):
            size = os.path.getsize(M + '/' + n); a, z, code = 0, size - 1, 200
            m = re.match(r'bytes=(\d*)-(\d*)$', self.headers.get('Range', ''))
            if m and (m[1] or m[2]):
                if m[1]: a = int(m[1]); z = min(int(m[2] or z), z)
                else: a = max(0, size - int(m[2]))
                if a > z: return self.out(416, Content_Range='bytes */%d' % size)
                code = 206
            self.send_response(code); self.send_header('Content-Type', mimetypes.guess_type(n)[0] or 'image/webp'); self.send_header('Accept-Ranges', 'bytes')
            if filename: self.send_header('Content-Disposition', 'inline; filename="' + filename + '"')
            self.send_header('Content-Length', str(z - a + 1)); self.send_header('Cache-Control', 'private, max-age=31536000, immutable')
            if code == 206: self.send_header('Content-Range', 'bytes %d-%d/%d' % (a, z, size))
            self.end_headers()
            if self.command == 'HEAD': return
            with open(M + '/' + n, 'rb') as f:
                f.seek(a); left = z - a + 1
                while left > 0:
                    d = f.read(min(left, 1 << 18))
                    if not d: break
                    self.wfile.write(d); left -= len(d)
            return
        self.out(404)
    def do_HEAD(self):
        if self.path.startswith('/m/'): return self.do_GET()
        self.out(405)
    def do_POST(self):
        body = self.rfile.read(int(self.headers.get('Content-Length', 0)))
        if not hmac.compare_digest(self.headers.get('X-Upload-Key', ''), KEY): return self.out(403)
        s = urlsplit(self.path)
        if s.path == '/publish':  # post.py has already put the finished files in m
            j = json.loads(body); i = {k: j[k] for k in ('id', 'k', 'w', 'h', 'n', 'p')} | {k: j[k] for k in ('g', 'l', 'game') if j.get(k)}  # group, two labels, from the game itself
            if not re.fullmatch(r'[a-f0-9]{16}', i['id']) or not is_new(i) or i['k'] not in FILES: return self.out(400)
            if not all(os.path.exists(f"{M}/{i['id']}.{e}") for e in FILES[i['k']] + ('t.webp',)): return self.out(409)
            if i['id'] not in items: publish({**i, 't': time.time(), 'by': 'CPU Worlds'})
            return self.out(200, b'ok')
        if s.path == '/show':
            x = json.loads(body)
            with lock:
                addshow(x)
                with open(SDB, 'a', encoding='utf-8') as f: f.write(json.dumps(x) + '\n')
            return self.out(200, b'ok')
        if s.path == '/add':
            j = json.loads(body)
            if not re.fullmatch(r'[a-f0-9]{16}', j['id']) or not re.fullmatch(r'[a-z0-9]{3,4}', j['ext']): return self.out(400)
            with open(RAW + '/' + j['id'] + '.json', 'w') as f: json.dump(j, f)
            queue(j); return self.out(200, b'ok')
        m = re.fullmatch(r'/raw/([a-f0-9]{16}\.[a-z0-9]{3,4})', s.path)
        if m:
            off = int(parse_qs(s.query).get('off', ['0'])[0]); n = RAW + '/' + m[1]
            with open(n, 'r+b' if off else 'wb') as f: f.seek(off); f.write(body); f.truncate()
            return self.out(200, b'ok')
        self.out(404)
for k in (0, 0, 1): threading.Thread(target=work, args=(k,), daemon=True).start()
http.server.ThreadingHTTPServer(('0.0.0.0', int(os.environ.get('GALLERY_PORT') or 8080)), H).serve_forever()
