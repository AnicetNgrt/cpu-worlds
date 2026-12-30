// Turns mouse, keyboard, touch and gamepad into the one message of game.h, CpuwIntent. No network code.
//   const c = controls(element, bytes => socket.send(bytes)); c.release(); c.land();
// Mouse: click to look around, wheel to zoom. Keys: WASD move, Space up, C down, Shift fast, Alt slow, G land or take off,
// Q E roll, arrows turn, + - zoom, 0 no zoom. Touch: left half moves, right half looks, two fingers zoom.
// Gamepad: sticks move and look, triggers down and up, bumpers zoom, A fast, X slow, B land or take off.
const FAST = 1, SLOW = 2, LAND = 4, MOUSE = 0.9;

export function pack(m, bytes = new ArrayBuffer(56)) {
  const v = new DataView(bytes); let o = 16;
  v.setUint32(0, m.number, true); v.setUint32(4, m.buttons, true); v.setFloat64(8, m.at, true);
  for (const x of [...m.move, ...m.turn, ...m.look, m.zoom, m.zooming]) { v.setFloat32(o, x, true); o += 4; }
  return bytes;
}

export function controls(element, send) {
  const down = new Set(), fingers = new Map(), stop = new AbortController(), on = (t, type, f, o = {}) => t.addEventListener(type, f, { signal: stop.signal, ...o });
  let number = 0, look = [0, 0], zoom = 0, last = '', queued = false, pad = null, press = 0, stick = [0, 0];
  const held = (...k) => +k.some(x => down.has(x)), height = () => element.clientHeight || innerHeight, clamp = x => Math.max(-1, Math.min(1, x));
  const dead = x => Math.abs(x) < 0.12 ? 0 : (Math.abs(x) - 0.12) / 0.88 * Math.sign(x);

  function flush() {
    queued = false;
    const a = pad?.axes.map(dead) ?? [0, 0, 0, 0], b = i => pad?.buttons[i]?.value ?? 0, curve = x => x * Math.abs(x);
    const move = [held('KeyD') - held('KeyA') + a[0] + stick[0], held('Space') - held('KeyC') + b(7) - b(6), held('KeyW') - held('KeyS') - a[1] - stick[1]].map(clamp);
    const turn = [held('ArrowRight') - held('ArrowLeft') + curve(a[2]) * 1.6, held('ArrowUp') - held('ArrowDown') - curve(a[3]) * 1.6, held('KeyE') - held('KeyQ')].map(clamp);
    const buttons = (held('ShiftLeft', 'ShiftRight') || b(0) ? FAST : 0) | (held('AltLeft', 'AltRight') || b(2) ? SLOW : 0) | (held('KeyG') || b(1) || press ? LAND : 0);
    const zooming = clamp(held('Equal', 'NumpadAdd') - held('Minus', 'NumpadSubtract') + b(5) - b(4)), now = JSON.stringify([buttons, move, turn, zooming]);
    if (now === last && !look[0] && !look[1] && !zoom) return;
    last = now; send(pack({ number: ++number, buttons, at: performance.now() / 1000, move, turn, look, zoom, zooming })); look = [0, 0]; zoom = 0;
    if (press) { press = 0; soon(); }  // let go of it again
  }
  // Everything that happens in one turn of the page goes into one message, sent at once: never waits for the next picture.
  const soon = () => { if (!queued) { queued = true; queueMicrotask(flush); } };
  const turnBy = (x, y) => { look[0] += x / height(); look[1] -= y / height(); soon(); };
  const release = () => { down.clear(); fingers.clear(); stick = [0, 0]; soon(); };

  on(window, 'keydown', e => {
    if (e.repeat || e.ctrlKey || e.metaKey || /^(INPUT|TEXTAREA|SELECT)$/.test(e.target.tagName)) return;
    if (/^(Space|Arrow|Alt)/.test(e.code)) e.preventDefault();
    if (e.code === 'Digit0') zoom = -10;
    down.add(e.code); soon();
  });
  on(window, 'keyup', e => { down.delete(e.code); soon(); });
  on(window, 'blur', release); on(document, 'visibilitychange', () => document.hidden && release());
  on(element, 'mousedown', () => { if (document.pointerLockElement !== element) element.requestPointerLock?.({ unadjustedMovement: true })?.catch?.(() => element.requestPointerLock()); });
  on(element, 'mousemove', e => { if (document.pointerLockElement === element) turnBy(e.movementX * MOUSE, e.movementY * MOUSE); });
  on(element, 'wheel', e => { e.preventDefault(); zoom -= e.deltaY * (e.deltaMode === 1 ? 16 : e.deltaMode === 2 ? 400 : 1) * (e.ctrlKey ? 0.01 : 0.0025); soon(); }, { passive: false });

  const spread = () => { const [a, b] = [...fingers.values()].filter(f => !f.left); return a && b ? Math.hypot(a.x - b.x, a.y - b.y) : 0; };
  on(element, 'pointerdown', e => {
    if (e.pointerType === 'mouse') return;
    const box = element.getBoundingClientRect(), left = e.clientX - box.left < box.width / 2 && ![...fingers.values()].some(f => f.left);
    element.setPointerCapture(e.pointerId); fingers.set(e.pointerId, { left, x: e.clientX, y: e.clientY, x0: e.clientX, y0: e.clientY });
  });
  on(element, 'pointermove', e => {
    const f = fingers.get(e.pointerId); if (!f) return;
    const before = spread(), dx = e.clientX - f.x, dy = e.clientY - f.y; f.x = e.clientX; f.y = e.clientY;
    if (f.left) { stick = [clamp((f.x - f.x0) / 60), clamp((f.y - f.y0) / 60)]; soon(); return; }
    const after = spread(); if (before && after) { zoom += Math.log2(after / before); soon(); } else turnBy(dx * 1.5, dy * 1.5);
  });
  const up = e => { const f = fingers.get(e.pointerId); if (!f) return; fingers.delete(e.pointerId); if (f.left) stick = [0, 0]; soon(); };
  on(element, 'pointerup', up); on(element, 'pointercancel', up); element.style.touchAction = 'none';

  const poll = setInterval(() => { const p = navigator.getGamepads?.().find(p => p?.connected) ?? null; if (p || pad) { pad = p; soon(); } }, 8);
  return { release, land() { press = 1; soon(); }, close() { stop.abort(); clearInterval(poll); } };
}
