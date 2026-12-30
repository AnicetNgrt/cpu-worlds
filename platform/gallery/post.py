"""Runs on the gallery VM. Hands one picture or film with a note to the gallery server.
usage: post.py NOTE_FILE PICTURE   or   post.py --check"""
import hashlib, json, os, sys, time, urllib.error, urllib.request

BASE = os.environ.get('GALLERY', 'http://127.0.0.1:8080')
KEY = open(os.path.expanduser('~/gallery/key')).read().strip()


def call(path, body=None):
    r = urllib.request.Request(BASE + path, data=body, headers={'X-Upload-Key': KEY})
    return urllib.request.urlopen(r, timeout=60).read()


if sys.argv[1:] == ['--check']:
    print('gallery answers,', json.loads(call('/api'))['total'], 'items')
    sys.exit()
note, path = open(sys.argv[1], encoding='utf-8').read(), sys.argv[2]
ext = path.rsplit('.', 1)[-1].lower()
data = open(path, 'rb').read()
name = os.path.basename(path)
pid = hashlib.sha256(data).hexdigest()[:16]
for off in range(0, len(data), 8 << 20):
    call(f'/raw/{pid}.{ext}?off={off}', data[off:off + (8 << 20)])
call('/add', json.dumps({'id': pid, 'ext': ext, 't': time.time(), 'p': 'log/' + name}).encode())
call('/show', json.dumps({'id': pid, 'at': int(time.time()), 'by': 'CPU Worlds', 'n': note}).encode())
for _ in range(120):  # films take a while to convert
    for kind in ('webp', 'mp4', 'gif'):
        try:
            urllib.request.urlopen(urllib.request.Request(f'{BASE}/m/{pid}.{kind}', method='HEAD'), timeout=10)
            print('in the gallery:', name)
            sys.exit()
        except urllib.error.HTTPError:
            pass
    time.sleep(1)
sys.exit('sent, but the gallery has not shown it yet: ' + name)
