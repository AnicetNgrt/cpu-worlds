# From pieces to one video stream

Every picture is drawn in pieces by several workers. A worker packs its piece without loss (`worker/server/strip.hpp`, 0.9 to 1.9 MB per whole picture at 1080p).
It goes straight to the dealer, whose joiner puts the pieces together and codes one H.264 stream per player (`video.hpp`). A picture is coded when it is whole. It leaves as long after the moment of its camera as half of the last pictures needed, or at once when it is later, so pictures are shown nearly as evenly as they were begun.

- `join.hpp`: all of it. A native program can use `join::Player` directly.
- `still.hpp`: the other way to code a picture, as a JPEG that stands alone.

Rules:

- `begin` starts a picture and says when its camera was looked through. Pictures are shown in the order in which they begin.
- Pieces come in any order, from any machine. Width is a multiple of 16, height is even, both at least 32. The picture is whole when they cover it. Of two answers for one place the first counts. Only a picture that is whole is shown: with a broken piece it is dropped.
- A whole picture waits until the older ones are whole or dropped. So `drop` an older one when a newer one that is whole must go: `after` says how long after its camera.
- When the coder is behind, it leaves out a picture if the one after it is past its moment too. After coding nothing is left out.
- A key picture comes only when asked for, since the connection to the page loses nothing.

A packet to the page has a header in JSON with `config`, `light` and the camera, then the decoder description (`config` bytes, key pictures only), the lights for the glow (`light` bytes), and the NAL units with their lengths in front. `page/video.js` shows it.

The page prepares the glow in parallel with decoding. A worker can take up to three requests. Each reply belongs to one packet and expires as soon as the page shows it. If the reply is late the page applies the identical filter immediately. The software edge filter can take a copy of the decoded frame directly.

## The dealer

`deal.hpp` hands out the pieces, and `deal.cpp` makes a program of it for the gateway, whose other end is `server/deal.mjs`. It contains the joiner. `game/build.py deal` makes it, as `~/cpuw-build/deal`. It must lie beside the gateway's `server` folder, or `PERI_DEALER` says where. The gateway only says what each player should see now: `see`, as often as it likes.

- Drawing VMs connect to it over the private network and keep a few pieces waiting (`worker/server/pieces.hpp`), so their cores never wait for an answer. `worker/server/crew.hpp` is the crew of threads on the VM.
- The VMs draw in groups, each one picture at a time, because every VM has to prepare for a picture and two side by side only make both late. What the page shows is as old as a picture takes and half the time to the next one. The dealer takes the group size with the most pictures a second that keeps this near (`more`) what all VMs together would reach. With `most` in `see` never more than so many VMs draw for a player.
- The pictures of a player start on a grid of sixtieths of a second, with the camera of that moment. A single view takes the nearest refresh. When views compete the interval rounds up, so one view cannot use the time of the others. A group still busy tries again one refresh later.
- For a single view the dealer lets idle VMs start the next picture while others finish the previous one. It discounts the last tile and return trip delay up to `more` when deciding when to start, while the estimate of picture age still includes all of it. If a VM goes quiet with pieces pending, the lead shrinks and the dealer limits the number of pictures in flight.
- The dealer winds through columns in three horizontal bands so each VM usually gets a compact rectangle. A worker prepares one projection for the camera. Any thread that picks up a piece from a different VM shares that projection.
- Heavy pieces go first for a single view. A thread draws up to four adjacent 32 by 8 tiles per job and takes smaller jobs as the queue empties. This keeps more threads busy at the end of each picture.
- With two automatic main views and at least six drawing VMs, the gateway compares the median CPU costs of the last five completed frames. If one costs twice as much, the cheaper view gets a quarter of the VMs, rounded to the nearest whole machine with a minimum of two. The other view gets the rest. The split ends below a 1.5 ratio, when a sample goes stale or when either player chooses a limit. Jumps start a fresh measurement.
- With several players sharing the same VMs the groups are small and draw side by side. Everybody gets nearly the same number of pictures a second: a view that costs 16 times as much gets half as many. Who has waited longest comes first, and the VMs he waits for start nothing else.
- When a player presses or lets go a key (`hurry`), his older pictures are given up if nobody has begun three quarters of them, and the picture with the new view starts as soon as VMs are free. That one is kept, however fast he taps.
- What one more VM adds to the cost of a picture is learned from groups of different sizes. While all are of one size it is taken as .4 CPU-seconds.
- A VM that has work and says nothing for a quarter of a second is in no new group until it answers.
- A slow VM is not left out: it gets work by its speed, and what comes late from it is drawn again elsewhere. Rules that left out slow ones hit good ones, since the first pieces a VM draws of a view take several times as long.
- What VMs, pieces and views cost is learned from the pictures before.
- A piece that a slow VM holds is drawn once more by a VM that would be done in half the time or has nothing else to do. With only one view, an idle VM outside the group saves the cost of preparing another camera until the piece is late by `more` or its holders stall. The first answer counts.
- The first picture of a new place takes a VM up to a second, and it draws for nobody meanwhile. While others fly too, only a quarter of the VMs gets a place ready for a player at a time (`openings`), and the others get no pieces there. The gateway says when somebody is at once 300 m away or at another world (`elsewhere`).
- A piece that is late already is taken to need as long again as it is late. When all VMs that hold a piece are silent, or all of a picture's group, the others draw it at once.
- Orders wait in a line for each VM until the way takes them, and leave it when nobody needs them any more. A full way is no loss: only the end of the connection is, or 10 s without a sign that orders arrive.
- Every answer carries the sum of the view it was drawn for (`view`). One that does not match the picture it names, or has another size, is not taken and counted as `wrong` in `/health`. It must be 0.
- Two VMs lost while they drew the same piece of one picture: that view may bring down the renderer. Nobody draws for this player, the page tells him, and it goes on when he has turned, flown on or gone elsewhere.
