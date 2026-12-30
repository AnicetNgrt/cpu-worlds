# From pieces to one video stream

Every picture is drawn in pieces by several workers. A worker packs its piece without loss (`worker/server/strip.hpp`, 0.9 to 1.9 MB per whole picture at 1080p).
The gateway hands it to the joiner, and the joiner puts the pieces together and codes one H.264 stream per player (`video.hpp`). A picture is coded when it is whole and leaves at once. There is no frame rate.

- `join.hpp`: all of it. A native program can use `join::Player` directly.
- `still.hpp`: the other way to code a picture, as a JPEG that stands alone.
- `join.cpp`: the same as a child of the gateway, pieces on stdin, coded pictures on stdout. `server/join.mjs` is its other end. `game/build.py join` makes it, as `~/cpuw-build/join`. It must lie beside the gateway's `server` folder, or `PERI_JOINER` says where.

Rules:

- `begin` starts a picture. Pictures are shown in the order in which they begin. Up to three per player may be under way.
- Pieces come in any order, from any machine. Width is a multiple of 16, height is even, both at least 32. The picture is whole when they cover it. Of two answers for one place the first counts. An empty piece keeps the pixels of the picture before.
- A whole picture waits until the older ones are whole or dropped. So `drop` a picture as soon as it is clear that it will not be finished.
- A key picture comes only when asked for, since the connection to the page loses nothing.

A packet to the page has a header in JSON with `config`, `light` and the camera, then the decoder description (`config` bytes, key pictures only), the lights for the glow (`light` bytes), and the NAL units with their lengths in front. `page/video.js` shows it.

## The dealer (not connected yet)

`deal.hpp` hands out the pieces, and `deal.cpp` makes a program of it for the gateway, whose other end is `server/deal.mjs`. It contains the joiner and will take its place. The gateway only says what each player should see now: `see`, as often as it likes.

- Drawing VMs connect to it over the private network and keep a few pieces waiting (`worker/server/pieces.hpp`), so their cores never wait for an answer. `worker/server/crew.hpp` is the crew of threads on the VM.
- When all pieces of a picture are given out, the next one starts with the newest view. Up to three pictures of a player are under way and are shown in order.
- Next is always the player for whom the least has been drawn. With `most` in `see` never more than so many VMs draw for him.
- A piece that a slow VM holds is drawn once more by a VM that would be done in half the time or has nothing else to do. The first answer counts.
