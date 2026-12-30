// What the player wants, from mouse, keyboard, touch and gamepad, sent as it happens. The server decides what it does.
const held = {KeyW: [2, 1], ArrowUp: [2, 1], KeyS: [2, -1], ArrowDown: [2, -1], KeyA: [0, -1], ArrowLeft: [0, -1], KeyD: [0, 1], ArrowRight: [0, 1],
  Space: [1, 1], KeyC: [1, -1], ControlLeft: [1, -1], KeyQ: [5, -1], KeyE: [5, 1], Equal: [6, 1], NumpadAdd: [6, 1], Minus: [6, -1], NumpadSubtract: [6, -1]};
const LOOK = .0022, STICK = 60, ZOOM_SPEED = 2.5, ROLL_SPEED = 1.5, PAD_LOOK = 2.4; // radians per pixel, pixels, doublings, radians and radians per second

export function capture(keep, send, ui, element) {
  const keys = keep.keys ??= new Set(), touches = new Map(), end = new AbortController();
  const listen = (target, type, f) => target.addEventListener(type, f, {signal: end.signal, passive: false});
  const packet = new DataView(new ArrayBuffer(44)), turn = [0, 0, 0, 0]; // yaw pitch roll zoom since the last packet
  let stick = [0, 0], pad = [0, 0, 0], buttons = 0, padButtons = 0, last = '', before = performance.now(), frame, pinch = 0;

  const flush = () => {
    const axes = [stick[0] + pad[0], pad[1], stick[1] + pad[2]];
    for (const k of keys) if (held[k]?.[0] < 3) axes[held[k][0]] += held[k][1];
    const fast = buttons | padButtons | (keys.has('ShiftLeft') || keys.has('ShiftRight') ? 1 : 0);
    const all = [...axes.map(a => Math.max(-1, Math.min(1, a))), ...turn], now = all.join() + fast;
    if (now === last && !turn.some(Boolean)) return;
    turn.fill(0);
    last = all.slice(0, 3).join() + ',0,0,0,0' + fast;
    packet.setUint32(0, 1, true);
    packet.setUint32(4, fast, true);
    packet.setFloat64(8, performance.now(), true);
    all.forEach((v, i) => packet.setFloat32(16 + 4 * i, v, true));
    send(packet.buffer);
  };

  listen(window, 'keydown', e => {
    if (e.metaKey || e.target.matches?.('input')) return;
    if (held[e.code] || e.code.startsWith('Shift')) { e.preventDefault(); keys.add(e.code); flush(); }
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
      turn[0] += e.movementX * LOOK;
      turn[1] -= e.movementY * LOOK;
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
      if (pinch) turn[3] += Math.log2(size / pinch) * 2;
      pinch = size;
      stick = [0, 0];
    } else if (t.left) stick = [(t.x - t.fromX) / STICK, (t.fromY - t.y) / STICK].map(v => Math.max(-1, Math.min(1, v)));
    else {
      turn[0] += dx * LOOK * 1.8;
      turn[1] -= dy * LOOK * 1.8;
    }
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
    turn[3] -= Math.max(-1, Math.min(1, pixels * (e.ctrlKey ? .02 : .004)));
    flush();
  });
  for (const type of ['contextmenu', 'gesturestart', 'gesturechange', 'touchstart', 'touchmove', 'dblclick']) listen(element, type, e => e.preventDefault());

  const each = now => { // what changes while a key or a stick is held
    frame = requestAnimationFrame(each);
    const dt = Math.min((now - before) / 1000, .1);
    before = now;
    for (const k of keys) {
      if (held[k]?.[0] === 5) turn[2] += held[k][1] * ROLL_SPEED * dt;
      if (held[k]?.[0] === 6) turn[3] += held[k][1] * ZOOM_SPEED * dt;
    }
    const g = navigator.getGamepads?.().find(Boolean), dead = v => Math.abs(v) < .12 ? 0 : (v - Math.sign(v) * .12) / .88;
    pad = g ? [dead(g.axes[0]), (g.buttons[0]?.value ?? 0) - (g.buttons[1]?.value ?? 0), -dead(g.axes[1])] : [0, 0, 0];
    padButtons = g?.buttons[10]?.pressed ? 1 : 0;
    if (g) {
      turn[0] += dead(g.axes[2] ?? 0) * PAD_LOOK * dt;
      turn[1] -= dead(g.axes[3] ?? 0) * PAD_LOOK * dt;
      turn[2] += ((g.buttons[5]?.value ?? 0) - (g.buttons[4]?.value ?? 0)) * ROLL_SPEED * dt;
      turn[3] += ((g.buttons[7]?.value ?? 0) - (g.buttons[6]?.value ?? 0)) * ZOOM_SPEED * dt;
    }
    flush();
  };
  frame = requestAnimationFrame(each);
  last = '';
  flush();
  return {stop() { end.abort(); cancelAnimationFrame(frame); }};
}
