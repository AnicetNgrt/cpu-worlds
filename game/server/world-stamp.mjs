import {createRequire} from 'node:module';
import {keepKnot,traffic} from './flight-world.mjs';
import {demand} from './interest.mjs';

// Which state of the world every drawing VM holds: weather, wind, rain and cable, asteroids and ice, as the commands on its connection leave it, in order.
// A command counts when it has arrived at the VM. So a VM that is late is known to be late, and nothing is asked of it that it has not got.
// Every picture carries the stamp of one state, and a VM draws its pieces from exactly that one (worker/server/frame-state.hpp).
const magic = 0x31524850, FIELD = 0x344c4341, MODEL = 0x31564c53;
const STONES = 0x3144534b, ICE = 0x31425251;
const {waiting} = createRequire(import.meta.url)('./land.node'); // bytes that a connection has sent and the other side has not confirmed
const journal = new WeakMap(), u = (b, i) => b.readUInt32LE(i);

// Asteroids and ice: the moments from which on their last 16 states are valid.
const knots = [[], []]; // of all that any VM was sent
function knot(all, b) {
  const t = b.readDoubleLE(24);
  if (all.includes(t)) return;
  all.push(t); all.sort((x, y) => x - y);
  if (all.length > 16) all.shift();
}

function note(j, b) {
  const kind = u(b, 16), id = u(b, 4), c = u(b, 20);
  if (kind === FIELD) {
    const f = Buffer.alloc(16);
    f.writeUInt32LE(id); f.writeUInt32LE(b.readFloatLE(32) > 0 ? 0 : j.fields[c] ? u(j.fields[c], 0) : 0, 4); b.copy(f, 8, 24, 32);
    j.fields[c] = f;
  } else if (kind === MODEL && c >= 3 && c <= 5) {
    const m = j.models[c - 3], item = Buffer.alloc(20);
    if (u(b, 40)) m.length = 0;
    item.writeUInt32LE(u(b, 24)); item.writeUInt32LE(id, 4); item.writeUInt32LE(u(b, 44), 8); b.copy(item, 12, 32, 40);
    const t = item.readDoubleLE(12), last = m[0]?.readDoubleLE(12);
    if (c === 5) { if (t !== last || u(m[0], 4) !== id) m.unshift(item); m.length = Math.min(m.length, 6); }
    else if (t < last) m[1] = item;
    else if (t === last) m[0] = item;
    else { m.unshift(item); m.length = Math.min(m.length, 2); }
  } else if (kind === MODEL) {
    traffic(j,b,c);
  } else if (kind === STONES || kind === ICE) {
    knot(j.knots[+(kind === ICE)], b);
  }
}

// The five parts of a state are weather twice, wind, rain and cable. Every new one of a part gets the next number, the same for all VMs.
const numbers = [0, 1, 2, 3, 4].map(() => new Map());
const newest = [0, 0, 0, 0, 0];
let last = 0;
function numbered(b) {
  const kind = u(b, 16), c = u(b, 20);
  keepKnot(b,kind);
  if (kind === STONES || kind === ICE) knot(knots[+(kind === ICE)], b);
  const part = kind === FIELD ? c : kind === MODEL && c >= 3 && c <= 5 ? c - 1 : -1;
  if (part < 0) return null;
  const all = numbers[part], what = u(b, 4) + b.toString('latin1', 24, kind === FIELD ? 32 : 40);
  if (!all.has(what)) { all.set(what, newest[part] = ++last); if (all.size > 500) all.delete(all.keys().next().value); }
  return [part, all.get(what)];
}

// Everything about the world leaves through here, so that the journal knows what the VM will hold.
export function command(socket, b) {
  if (u(b, 0) !== magic) throw Error('No command for a drawing VM');
  let j = arrived(socket); // here too: without players nobody else asks, and the line would grow for ever
  if (!j) journal.set(socket, j = {fields: [null, null], models: [[], [], []], knots: [[], []], has: [0, 0, 0, 0, 0], sent: 0, line: []});
  j.sent += b.length;
  j.line.push([j.sent, b, numbered(b), performance.now()]);
  return socket.write(b);
}

// What has arrived counts. The connection carries a little more than we write, so this never counts too much.
// Where nothing arrives for a minute the connection is ended: the VM has given it up long before, and what waits for it would only fill the memory.
function arrived(socket) {
  const j = journal.get(socket);
  if (!j?.line.length) return j;
  const fd = [socket._handle?.fd, socket._parent?._handle?.fd].find(v => v >= 0);
  if (fd === undefined) return j;
  const there = j.sent - socket.writableLength - waiting(fd);
  let n = 0;
  while (n < j.line.length && j.line[n][0] <= there) {
    const [, b, number] = j.line[n++];
    note(j, b);
    if (number) j.has[number[0]] = number[1];
  }
  j.line.splice(0, n);
  if (j.line.length && performance.now() - j.line[0][3] > 60000) socket.destroy();
  return j;
}

// One state for a picture of time t, 152 bytes, or null while the first one is not complete.
function stampOf(s, t) {
  if (!s || !s.fields.every(Boolean) || !s.models.every(m => m.length)) return null;
  const out = Buffer.alloc(152);
  s.fields.forEach((f, i) => f.copy(out, 16 * i));
  s.models.forEach((m, i) => {
    let now = m[0], before = m[1];
    if (i === 2) { const k = m.findIndex(b => b.readDoubleLE(12) <= t); before = m.at(k); now = k < 0 ? before : m[Math.max(0, k - 1)]; } // the two around t
    now.copy(out, 32 + 40 * i); before?.copy(out, 52 + 40 * i);
  });
  return out;
}

// Held back: more VMs are late with something new than can be passed over, so the pictures go on with what most have got. One line in the log when it is over,
// and an alarm after a minute.
const holds = new Map();
export function hold(what, late, of) {
  const now = performance.now();
  if (now - holds.get(what)?.at > 5000) holds.delete(what); // nobody has asked for it meanwhile
  const h = holds.get(what);
  if (h) h.at = now;
  if (!late) {
    if (h && now - h.since > 1000) console.log(`World: ${what} was held back for ${((now - h.since) / 1000).toFixed(1)} s, up to ${h.late} of ${h.of} drawing VMs were late`);
    holds.delete(what);
  } else if (!h) holds.set(what, {since: now, at: now, late, of});
  else {
    if (late > h.late) h.late = late, h.of = of;
    if (!h.alarm && now - h.since > 60000) { h.alarm = true; console.error(`ALARM World: ${what} has been held back for a minute, ${late} of ${of} drawing VMs are late`); }
  }
}
export const held = () => [...holds].filter(([, h]) => performance.now() - h.at < 5000).map(([what, h]) => ({what, seconds: Math.round((performance.now() - h.since) / 1000), late: h.late, of: h.of, alarm: !!h.alarm}));

// The time of a camera, as the VMs read it (core.h, preciseTime).
function timeOf(c) {
  const exact = u(c, 64) < 16 && [0x31544f4d, 0x31534d54].includes(u(c, 704));
  return c.readFloatLE(8) + (exact ? c.readFloatLE(680) + c.readFloatLE(684) : 0);
}

const around = (all, t) => { // the moments of the two states around t, as the VMs pick them. 0 where there is none
  const out = Buffer.alloc(16);
  out.writeDoubleLE(all.findLast(k => k <= t) ?? 0);
  out.writeDoubleLE(all.find(k => k > t) ?? 0, 8);
  return out;
};
// Asteroids and ice near this view. All 0 where the view is far away, and what the gateway has not got it does not name, so a silent feed stops no picture.
// Somebody who jumps there waits for them, a second at most. After that the pictures go on with what most VMs have.
const LIKELY = 1000, missing = [0, 0], asked = [0, 0];
function nearby(have, view, t) {
  const out = Buffer.alloc(32), mask = demand(view), cores = have.reduce((s, h) => s + h.cores, 0);
  for (const [i, bit, name] of [[0, 2, 'asteroids'], [1, 1, 'ice']]) if (mask & bit) {
    let pair = around(knots[i], t);
    const now = performance.now();
    if (now - asked[i] > 500) missing[i] = 0;
    asked[i] = now;
    const count = new Map(), key = b => b.toString('latin1');
    for (const h of have) { const p = around(h.j.knots[i], t), c = count.get(key(p)) ?? {p, cores: 0, vms: 0}; c.cores += h.cores; c.vms++; count.set(key(p), c); }
    const good = count.get(key(pair));
    if ((good?.cores ?? 0) * 2 > cores) missing[i] = 0, hold(name, 0);
    else {
      missing[i] ||= now;
      hold(name, have.length - (good?.vms ?? 0), have.length);
      if (now - missing[i] > LIKELY) pair = [...count.values()].filter(c => c.p.some(Boolean)).sort((a, b) => b.cores - a.cores)[0]?.p ?? Buffer.alloc(16);
    }
    pair.copy(out, 16 * i);
  }
  return out;
}

// The state for a picture of this view from this camera: the newest that more than half of the cores have got.
export function stamp(nodes, camera, view) {
  const t = timeOf(camera), key = b => b.toString('latin1'), have = [], states = new Map();
  for (const n of nodes) {
    const j = arrived(n.sock), s = stampOf(j, t); if (!s) continue;
    have.push({j, cores: n.cores, key: key(s)});
    states.set(key(s), {s, has: j.has, streets:j.streets});
  }
  if (!have.length) return null;
  let best = have[0].key;
  if (states.size > 1) {
    // Who is further on can draw the older ones as well: a VM goes on only when a picture needs it. So the newest is the one that fewest have.
    const all = have.reduce((s, h) => s + h.cores, 0);
    const ranked = [...states].map(([k, {has}]) => { const who = have.filter(h => has.every((n, i) => h.j.has[i] >= n)); return {k, vms: who.length, cores: who.reduce((s, h) => s + h.cores, 0)}; }).sort((a, b) => a.cores - b.cores);
    best = (ranked.find(r => 2 * r.cores > all) ?? ranked.at(-1)).k;
  }
  const late = have.filter(h => newest.some((n, i) => h.j.has[i] < n)).length;
  hold('a state of the world', 2 * late < have.length ? 0 : late, have.length);
  const state=states.get(best), out=Buffer.concat([state.s, nearby(have, view, t)]);
  if(state.streets)out.streets={...state.streets};
  return out;
}
