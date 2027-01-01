import assert from 'node:assert/strict';
import {waitingForFrame} from '../../platform/deploy/builder/dip.mjs';

const p = {here: 1000};
assert.equal(waitingForFrame(p, null, 1000), 0);
assert.equal(waitingForFrame(p, null, 6000), 5000);
assert.equal(waitingForFrame(p, 32, 8000), 32);

// Resume the same socket after a 28-minute pause. Its last receipt is old.
p.here = 8000 + 28 * 60000;
for (const dt of [0, 1000, 7000, 30000, 30001])
  assert.equal(waitingForFrame(p, 28 * 60000 + 32 + dt, p.here + dt), dt);
assert.equal(waitingForFrame(p, 22, p.here + 31000), 22);

// An active stall still trips after 30 seconds. A page reload starts a
// separate blank interval, including when no intervening poll saw it leave.
assert.equal(waitingForFrame(p, 30023, p.here + 61001), 30023);
assert.equal(waitingForFrame(p, null, p.here + 62000), 0);
assert.equal(waitingForFrame(p, null, p.here + 92005), 30005);
assert.equal(waitingForFrame(p, 12, p.here + 94000), 12);
assert.equal(waitingForFrame(p, null, p.here + 95000), 0);
assert.equal(waitingForFrame(p, 20, p.here + 95050), 20);
