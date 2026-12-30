// Two ways to show the same stream. Both show every picture, one per refresh of the screen.
const fill = 'position:fixed;inset:0;width:100%;height:100%;object-fit:contain;background:#000;touch-action:none;outline:none';

export function webcodecs({codec, description}, on) {
  if (!('VideoDecoder' in window)) return;
  const element = document.createElement('canvas');
  element.width = 1920;
  element.height = 1080;
  element.style.cssText = fill;
  const draw = element.getContext('2d', {alpha: false, desynchronized: false});
  const inside = new Map(), ready = []; // pictures in the decoder, pictures waiting for the screen
  let ended = false, frame = 0, needKey = true, decoder;
  const paint = () => {
    frame = 0;
    const next = ready.shift();
    if (!next) return;
    draw.drawImage(next.image, 0, 0, 1920, 1080);
    next.image.close();
    if (!element.isConnected) document.body.prepend(element);
    if (ready.length) frame = requestAnimationFrame(paint);
    on.display(next.picture, ready.length);
  };
  const open = () => {
    decoder = new VideoDecoder({
      output(image) {
        const picture = inside.get(image.timestamp);
        inside.delete(image.timestamp);
        if (ended || !picture) return image.close();
        on.decoded();
        picture.decoded = performance.now();
        ready.push({image, picture});
        frame ||= requestAnimationFrame(paint);
      },
      error() { // start again from a new key picture
        if (ended) return;
        on.dropped(inside.size);
        inside.clear();
        needKey = true;
        open();
        on.send('key');
      },
    });
    decoder.configure({codec, description, codedWidth: 1920, codedHeight: 1080, optimizeForLatency: true});
  };
  open();
  return {
    name: 'webcodecs',
    element,
    add(p) {
      if (needKey && !p.key) return on.dropped(1);
      needKey = false;
      const timestamp = p.number * 1000;
      inside.set(timestamp, p);
      decoder.decode(new EncodedVideoChunk({type: p.key ? 'key' : 'delta', timestamp, data: p.data}));
    },
    stop() {
      ended = true;
      cancelAnimationFrame(frame);
      for (const r of ready) r.image.close();
      if (decoder.state !== 'closed') decoder.close();
      element.remove();
    },
  };
}

// Fragmented MP4 for browsers without WebCodecs: one fragment per picture.
const bytes = (...parts) => {
  const all = parts.map(p => typeof p === 'number' ? [p >>> 24, p >>> 16 & 255, p >>> 8 & 255, p & 255] : typeof p === 'string' ? [...p].map(c => c.charCodeAt(0)) : p);
  const out = new Uint8Array(all.reduce((n, p) => n + p.length, 0));
  all.reduce((at, p) => (out.set(p, at), at + p.length), 0);
  return out;
};
const box = (type, ...parts) => { const body = bytes(...parts); return bytes(body.length + 8, type, body); };
const zeros = n => new Uint8Array(n);
const matrix = bytes(0x10000, 0, 0, 0, 0x10000, 0, 0, 0, 0x40000000);
const SCALE = 90000;
const header = avcc => bytes(
  box('ftyp', 'isom', 512, 'isomiso6avc1mp41'),
  box('moov',
    box('mvhd', 0, 0, 0, SCALE, 0, 0x10000, 0x01000000, zeros(8), matrix, zeros(24), 2),
    box('trak',
      box('tkhd', 3, 0, 0, 1, 0, 0, zeros(8), 0, 0, matrix, 1920 << 16, 1080 << 16),
      box('mdia',
        box('mdhd', 0, 0, 0, SCALE, 0, 0x55c40000),
        box('hdlr', 0, 0, 'vide', zeros(12), [0]),
        box('minf',
          box('vmhd', 1, zeros(8)),
          box('dinf', box('dref', 0, 1, box('url ', 1))),
          box('stbl',
            box('stsd', 0, 1, box('avc1', zeros(6), [0, 1], zeros(16), [1920 >> 8, 1920 & 255, 1080 >> 8, 1080 & 255], 0x480000, 0x480000, 0, [0, 1], zeros(32), [0, 24, 255, 255],
              box('avcC', avcc), box('colr', 'nclx', [0, 1, 0, 1, 0, 1, 0]))),
            box('stts', 0, 0), box('stsc', 0, 0), box('stsz', 0, 0, 0), box('stco', 0, 0))))),
    box('mvex', box('trex', 0, 1, 1, 0, 0, 0))));
const fragment = (sequence, time, duration, p) => {
  const moof = offset => box('moof', box('mfhd', 0, sequence),
    box('traf', box('tfhd', 0x20000, 1), box('tfdt', 0x01000000, Math.floor(time / 2 ** 32), time >>> 0),
      box('trun', 0x000701, 1, offset, duration, p.data.length, p.key ? 0x02000000 : 0x01010000)));
  return bytes(moof(moof(0).length + 8), p.data.length + 8, 'mdat', p.data);
};

const REFRESH = 1000 / 30; // a video element skips pictures that last less than two refreshes of the screen

export function media({codec, description}, on) {
  const Source = window.ManagedMediaSource ?? window.MediaSource;
  if (!Source?.isTypeSupported(`video/mp4; codecs="${codec}"`)) return;
  const element = document.createElement('video');
  element.muted = element.playsInline = element.disableRemotePlayback = true;
  element.style.cssText = fill;
  const source = new Source(), queue = [header(description)], under = []; // under way to the screen
  let buffer, time = 0, sequence = 0, needKey = true, lastKey = 0, ended = false, before = 0, each = REFRESH; // each: ms per picture, smoothed
  const feed = () => {
    if (ended || !buffer || buffer.updating) return;
    try {
      if (queue.length) buffer.appendBuffer(queue.shift());
      else if (buffer.buffered.length && element.currentTime - buffer.buffered.start(0) > 20) buffer.remove(0, element.currentTime - 10);
    } catch { on.failed(); }
  };
  source.addEventListener('sourceopen', () => {
    buffer = source.addSourceBuffer(`video/mp4; codecs="${codec}"`);
    buffer.mode = 'segments';
    buffer.addEventListener('updateend', () => {
      feed();
      const b = element.buffered;
      if (!b.length) return;
      if (element.paused) element.play().catch(() => {});
    });
    feed();
  }, {once: true});
  element.src = URL.createObjectURL(source);
  element.addEventListener('error', () => { if (!ended) on.failed(); });
  const presented = (_, meta) => {
    if (ended) return;
    element.requestVideoFrameCallback(presented);
    const until = Math.round(meta.mediaTime * SCALE), n = under.filter(u => u.time <= until + 50).length;
    for (const u of under.splice(0, n).slice(-1)) {
      on.dropped(n - 1);
      on.decoded();
      const ahead = (time / SCALE - meta.mediaTime) * 1000 / each; // pictures in the buffer. The front makes fewer while there are more than three
      on.display(u.picture, Math.max(0, Math.floor(ahead) - 3));
    }
  };
  element.requestVideoFrameCallback(presented);
  document.body.prepend(element);
  on.send('rate 30');
  return {
    name: Source === window.MediaSource ? 'mediasource' : 'managedmediasource',
    element,
    add(p) {
      if (needKey && !p.key) return on.dropped(1);
      needKey = false;
      if (p.key) lastKey = p.received;
      else if (p.received - lastKey > 5000) { lastKey = p.received; on.send('key'); } // old pictures can only be forgotten up to a key picture
      if (before) each += (Math.min(p.received - before, 250) - each) * .05;
      before = p.received;
      each = Math.max(each, REFRESH);
      const duration = Math.round(each * SCALE / 1000);
      under.push({time, picture: p});
      queue.push(fragment(++sequence, time, duration, p));
      time += duration;
      feed();
    },
    stop() {
      ended = true;
      element.pause();
      URL.revokeObjectURL(element.src);
      element.removeAttribute('src');
      element.remove();
    },
  };
}
