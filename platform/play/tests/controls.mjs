// node tests/controls.mjs: the bytes that controls.mjs writes are the struct of game.h.
import { pack } from '../controls.mjs';
const v = new DataView(pack({ number: 7, buttons: 5, at: 1.5, move: [1, 2, 3], turn: [4, 5, 6], look: [7, 8], zoom: 9, zooming: 10 }));
const got = [v.getUint32(0, true), v.getUint32(4, true), v.getFloat64(8, true)]; for (let i = 16; i < 56; i += 4) got.push(v.getFloat32(i, true));
if (v.byteLength !== 56 || got.join() !== '7,5,1.5,1,2,3,4,5,6,7,8,9,10') throw Error('wrong bytes: ' + got);
console.log('ok    controls.mjs writes 56 bytes in the order of CpuwIntent');
