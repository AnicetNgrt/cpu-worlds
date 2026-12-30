// What the player wants, from mouse, keyboard, touch and gamepad, sent as it happens. The server decides what it does.
// The message is CpuwIntent in platform/play/game.h.
const MOVE = 0, TURN = 3; // places in `axes`: move right up forward, turn right up roll, zooming
const held = {KeyW: [MOVE + 2, 1], KeyS: [MOVE + 2, -1], KeyA: [MOVE, -1], KeyD: [MOVE, 1], Space: [MOVE + 1, 1], KeyC: [MOVE + 1, -1], ControlLeft: [MOVE + 1, -1],
  ArrowUp: [TURN + 1, 1], ArrowDown: [TURN + 1, -1], ArrowLeft: [TURN, -1], ArrowRight: [TURN, 1], KeyQ: [TURN + 2, -1], KeyE: [TURN + 2, 1],
  Equal: [6, 1], NumpadAdd: [6, 1], Minus: [6, -1], NumpadSubtract: [6, -1]};
const button = {ShiftLeft: 1, ShiftRight: 1, AltLeft: 2, KeyL: 4}; // fast, slow, land
const STICK = 60; // pixels from a finger's first touch to full speed

export function capture(keep, send, ui, element) {
  const keys = keep.keys ??= new Set(), touches = new Map(), end = new AbortController();
  const listen = (target, type, f) => target.addEventListener(type, f, {signal: end.signal, passive: false});
  const packet = new DataView(new ArrayBuffer(56)), since = [0, 0, 0]; // look right, look up, zoom
  let stick = [0, 0], pad = [0, 0, 0, 0, 0, 0, 0], padButtons = 0, last = '', frame, pinch = 0;

  const flush = () => {
    const axes = [...pad];
    axes[MOVE] += stick[0];
    axes[MOVE + 2] += stick[1];
    let buttons = padButtons;
    for (const k of keys) if (held[k]) axes[held[k][0]] += held[k][1]; else buttons |= button[k];
    const now = axes.map(a => Math.max(-1, Math.min(1, a))), mark = now.join() + buttons;
    if (mark === last && !since.some(Boolean)) return;
    last = mark;
    packet.setUint32(0, keep.inputs = (keep.inputs ?? 0) + 1, true);
    packet.setUint32(4, buttons, true);
    packet.setFloat64(8, performance.now() / 1000, true);
    [...now.slice(0, 6), ...since, now[6]].forEach((v, i) => packet.setFloat32(16 + 4 * i, v, true));
    since.fill(0);
    send(packet.buffer);
  };
  const look = (dx, dy, k) => { // so that the picture follows the finger, at any size
    const height = Math.min(element.clientHeight, element.clientWidth * 9 / 16) || 1;
    since[0] += dx / height * k;
    since[1] -= dy / height * k;
  };

  listen(window, 'keydown', e => {
    if (e.metaKey || e.target.matches?.('input')) return;
    if (held[e.code] || button[e.code]) { e.preventDefault(); keys.add(e.code); flush(); }
    else if (!e.repeat && ui.key(e.code)) e.preventDefault();
  });
  listen(window, 'keyup', e => { if (keys.delete(e.code)) flush(); });
  const release = () => { keys.clear(); touches.clear(); stick = [0, 0]; flush(); };
  listen(window, 'blur', release);
  listen(document, 'visibilitychange', release);

  listen(element, 'pointerdown', e => {
    e.preventDefault();
    ui.close();
    if (e.pointerType === 'mouse') {
      element.setPointerCapture(e.pointerId);
      element.requestPointerLock?.()?.catch?.(() => {});
      return;
    }
    const left = e.clientX < innerWidth / 2 && ![...touches.values()].some(t => t.left);
    touches.set(e.pointerId, {left, x: e.clientX, y: e.clientY, fromX: e.clientX, fromY: e.clientY});
    pinch = 0;
  });
  listen(window, 'pointermove', e => {
    if (e.pointerType === 'mouse') {
      if (document.pointerLockElement !== element && !(e.buttons & 1 && e.target === element)) return;
      look(e.movementX, e.movementY, 1.8);
      return flush();
    }
    const t = touches.get(e.pointerId);
    if (!t) return;
    const dx = e.clientX - t.x, dy = e.clientY - t.y;
    t.x = e.clientX;
    t.y = e.clientY;
    const all = [...touches.values()];
    if (all.length === 2 && (all[0].left === all[1].left || Math.hypot(all[0].fromX - all[1].fromX, all[0].fromY - all[1].fromY) < innerWidth * .35)) { // two fingers close together: pinch
      const size = Math.hypot(all[0].x - all[1].x, all[0].y - all[1].y);
      if (pinch) since[2] += Math.log2(size / pinch) * 2;
      pinch = size;
      stick = [0, 0];
    } else if (t.left) stick = [(t.x - t.fromX) / STICK, (t.fromY - t.y) / STICK].map(v => Math.max(-1, Math.min(1, v)));
    else look(dx, dy, 1.5);
    flush();
  });
  const lift = e => {
    if (touches.get(e.pointerId)?.left) stick = [0, 0];
    if (touches.delete(e.pointerId)) { pinch = 0; flush(); }
  };
  listen(window, 'pointerup', lift);
  listen(window, 'pointercancel', lift);
  listen(element, 'wheel', e => { // two fingers on a trackpad, a pinch, or a wheel
    e.preventDefault();
    const pixels = e.deltaY * (e.deltaMode ? 16 : 1);
    since[2] -= Math.max(-1, Math.min(1, pixels * (e.ctrlKey ? .02 : .004)));
    flush();
  });
  for (const type of ['contextmenu', 'gesturestart', 'gesturechange', 'touchstart', 'touchmove', 'dblclick']) listen(element, type, e => e.preventDefault());

  const each = () => { // a gamepad has no events, so look at it before each picture
    frame = requestAnimationFrame(each);
    const g = navigator.getGamepads?.().find(Boolean);
    if (!g) return;
    const axis = i => { const v = g.axes[i] ?? 0; return Math.abs(v) < .12 ? 0 : (v - Math.sign(v) * .12) / .88; }, press = i => g.buttons[i]?.value ?? 0;
    pad = [axis(0), press(0) - press(1), -axis(1), axis(2), -axis(3), press(5) - press(4), press(7) - press(6)];
    padButtons = (press(10) ? 1 : 0) | (press(11) ? 2 : 0) | (press(3) ? 4 : 0);
    flush();
  };
  frame = requestAnimationFrame(each);
  last = '';
  flush();
  return {stop() { end.abort(); cancelAnimationFrame(frame); }};
}
