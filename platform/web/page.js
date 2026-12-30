// One player's page: one connection, one H.264 stream, every picture shown once and in order.
import {capture} from './input.js';
import {screen} from './screen.js';
import {webcodecs, media} from './video.js';

const HEADER = 48;
const MINE = new URL(import.meta.url).pathname.split('/').at(-2); // the release this program came with

// Resolves once the first picture is on screen, rejects if there is none.
export function start(keep, again) {
  return new Promise((resolve, reject) => {
    const socket = new WebSocket(new URL('play', location.href).href.replace(/^http/, 'ws'));
    socket.binaryType = 'arraybuffer';
    const send = data => { if (socket.readyState === 1) socket.send(data); };
    const status = {};
    let video, version, live = false, ended = false, lastNumber = 0, lastInput = 0, input, ui;

    const stop = () => {
      ended = true;
      clearTimeout(patience);
      clearInterval(here);
      socket.close();
      input?.stop();
      ui?.stop();
      video?.stop();
    };
    const lost = () => {
      if (ended) return;
      if (live) { ended = true; clearInterval(here); again(); } // the last picture stays until the next start shows one
      else { stop(); reject(new Error('no picture')); }
    };
    const patience = setTimeout(lost, 15000);

    const tell = new DataView(new ArrayBuffer(16));
    const shown = (number, waiting) => {
      tell.setUint32(0, 2, true);
      tell.setUint32(4, waiting, true);
      tell.setFloat64(8, number, true);
      send(tell.buffer);
    };
    const here = setInterval(() => shown(0, 0), 20000);

    // Called by the decoder when picture `p` goes on screen, `waiting` more are decoded already
    const display = (p, waiting) => {
      const at = performance.now();
      shown(p.number, waiting);
      if (lastNumber && p.number > lastNumber + 1) keep.gaps += p.number - lastNumber - 1;
      lastNumber = p.number;
      keep.displayed++;
      let delay;
      if (p.inputAt > lastInput) { lastInput = p.inputAt; keep.delay = delay = at - p.inputAt; }
      keep.shown.push({at, number: p.number, received: p.received, decoded: p.decoded, bytes: p.bytes, inputToPicture: delay, draw: p.draw, wait: p.wait, encode: p.encode, cpu: p.cpu, vms: p.vms, waiting});
      if (keep.shown.length > 40000) keep.shown.splice(0, 10000);
      if (live) return;
      live = true;
      clearTimeout(patience);
      ui = screen(keep, status, send, video.element);
      input = capture(keep, send, ui, video.element);
      window.cpuw = {
        stats: () => ({displayed: keep.displayed, decoded: keep.decoded, received: keep.received, dropped: keep.dropped, gaps: keep.gaps, inputToPictureMs: keep.delay,
          version, players: status.players, vms: p.vms, made: status.made, missed: status.missed, decoder: video.name, width: 1920, height: 1080, status: {...status}}),
        samples: (since = 0) => keep.shown.filter(s => s.at >= since),
        send,
      };
      resolve({stop});
    };

    socket.onopen = () => send(`${keep.identity}\n${keep.place}`);
    socket.onclose = socket.onerror = lost;
    socket.onmessage = async ({data}) => {
      if (typeof data === 'string') {
        const m = JSON.parse(data);
        if (m.hello) {
          version = m.hello;
          if (version !== MINE) return lost(); // the release changed in between: load the new program first
          const config = {codec: m.codec, description: Uint8Array.from(m.avcc.match(/../g), h => parseInt(h, 16))};
          const events = {display, decoded: () => keep.decoded++, dropped: n => keep.dropped += n, key: () => send('key'), failed: lost};
          video = webcodecs(config, events) ?? media(config, events);
          if (!video) lost();
        } else if (m.move) again();
        else {
          keep.place = m.place;
          Object.assign(status, m);
          ui?.update();
        }
        return;
      }
      keep.received++;
      const v = new DataView(data);
      video?.add({key: v.getUint32(0, true) === 1, vms: v.getUint32(4, true), number: v.getFloat64(8, true), inputAt: v.getFloat64(24, true) * 1000,
        draw: v.getFloat32(32, true), wait: v.getFloat32(36, true), encode: v.getFloat32(40, true), cpu: v.getFloat32(44, true),
        received: performance.now(), bytes: data.byteLength - HEADER, data: new Uint8Array(data, HEADER)});
    };
  });
}
