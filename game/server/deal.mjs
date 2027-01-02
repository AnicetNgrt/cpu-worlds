// The gateway's side of the dealer (game/stream/deal.cpp). It says what every player should see now, and gets the coded pictures back.
// The dealer is a program of its own: handing out pieces and coding never wait for the gateway, and a crash in it costs a few pictures, not the game.
import {spawn} from 'node:child_process';

const SAY = 28, TELL = 28, CODED = 32, AREA = 16, ROW = 24;
const SEE = 1, LEAVE = 2, KEY = 3, RESUME = 4, HURRY = 5;
const PICTURE = 1, DRAWN = 2, VMS = 3, BEGUN = 4, STOPPED = 5;

export class Dealer {
  // picture(player, frame, {key, gather, code, config, lights, units}): a coded picture, in order.
  // begun(player, frame): VMs draw this view now. drawn(player, frame, {ms, cpu, areas: [{x, y, w, h, vm, ms}]}): all its pieces are there.
  // stopped(player): two VMs were lost while they drew the same piece for him. Nobody draws for him until resume.
  // vms({rows: [{vm, cores, pieces, cpu, idle, oldest}], pictures, twice, refused, wrong, late, stuck}): every second. lost(): it stopped, what it held is gone.
  constructor(program, args, on) { this.program = program; this.args = args.map(String); this.on = on; this.ended = false; this.#start(); }

  #start() {
    const child = this.child = spawn(this.program, this.args, {stdio: ['pipe', 'pipe', 'inherit']});
    let parts = [], have = 0, want = 4;
    child.stdout.on('data', chunk => {
      parts.push(chunk); have += chunk.length; if (have < want) return;
      let all = parts.length === 1 ? chunk : Buffer.concat(parts, have);
      for (want = 4; all.length >= 4;) {
        want = 4 + all.readUInt32LE(0); if (all.length < want) break;
        this.#hear(all.subarray(0, want));
        all = all.subarray(want); want = 4;
      }
      parts = all.length ? [all] : []; have = all.length;
    });
    const over = why => {
      if (this.child !== child) return; this.child = null; if (this.ended) return;
      console.error('Dealer stopped:', why); this.on.lost(); setTimeout(() => { if (!this.ended) this.#start(); }, 250);
    };
    child.on('error', e => over(e.message)); child.on('exit', (code, signal) => over(signal ?? code)); child.stdin.on('error', () => {});
  }

  #hear(b) {
    const n = k => b.readUInt32LE(4 * k), kind = n(1), player = n(2), frame = n(3), body = b.subarray(TELL);
    if (kind === PICTURE) {
      const m = k => body.readUInt32LE(4 * k), config = CODED + m(6), lights = config + m(7);
      this.on.picture(player, frame, {key: !!m(3), gather: m(4) / 1000, code: m(5) / 1000, config: body.subarray(CODED, config), lights: body.subarray(config, lights), units: body.subarray(lights)});
    } else if (kind === BEGUN) this.on.begun(player, frame);
    else if (kind === STOPPED) this.on.stopped(player);
    else if (kind === DRAWN) {
      const areas = Array.from({length: n(6)}, (_, k) => {
        const at = AREA * k, [x, y, w, h] = [0, 2, 4, 6].map(o => body.readUInt16LE(at + o));
        return {x, y, w, h, vm: body.readUInt32LE(at + 8), ms: body.readUInt32LE(at + 12) / 1000};
      });
      this.on.drawn(player, frame, {ms: n(4) / 1000, cpu: n(5) / 1000, areas});
    } else if (kind === VMS) {
      const rows = Array.from({length: n(6)}, (_, k) => {
        const at = ROW * k;
        return {vm: body.readUInt32LE(at), cores: body.readUInt32LE(at + 4), pieces: body.readUInt32LE(at + 8), cpu: body.readFloatLE(at + 12), idle: body.readFloatLE(at + 16), oldest: body.readFloatLE(at + 20)};
      });
      this.on.vms({rows, pictures: frame, twice: n(4), refused: n(5), wrong: player, late: body.readUInt32LE(ROW * rows.length), stuck: body.readUInt32LE(ROW * rows.length + 4)});
    }
  }

  #tell(kind, player, {frame = 0, w = 0, h = 0, quality = 0, most = 65535, still = false, elsewhere = false, pixelSamples, edgePercent} = {}, ...data) {
    const to = this.child?.stdin; if (!to?.writable) return false;
    const b = Buffer.alloc(SAY);
    b.writeUInt32LE(SAY - 4 + data.reduce((n, d) => n + d.length, 0), 0);
    [kind, player, frame].forEach((v, k) => b.writeUInt32LE(v, 4 + 4 * k));
    const edges = edgePercent ? (edgePercent << 4) | (Math.ceil(Math.sqrt(pixelSamples)) << 1) : 0;
    [w, h, quality, most, edges | +still, +elsewhere].forEach((v, k) => b.writeUInt16LE(v, 16 + 2 * k));
    to.write(Buffer.concat([b, ...data])); return true;
  }
  // What this player should see now. The next picture that starts shows the newest view; those in between are never drawn.
  // most: never more VMs than so many draw for this player. quality: tenths of an x264 CRF step, or with still that of a JPEG that stands alone.
  // elsewhere: he has not come there by flying. Few VMs get such a place ready at a time while others fly, and older pictures are given up.
  see(player, frame, {w, h, quality, still, most, elsewhere, pixelSamples, edgePercent}, world, camera) { return this.#tell(SEE, player, {frame, w, h, quality, still, most, elsewhere}, world, camera); }
  leave(player) { this.#tell(LEAVE, player); }
  key(player) { this.#tell(KEY, player); }
  resume(player) { this.#tell(RESUME, player); }
  // After see: he has pressed or let go a key, so this view comes before the older ones.
  hurry(player) { this.#tell(HURRY, player); }
  close() { this.ended = true; this.child?.kill(); }
}
