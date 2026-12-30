# Gallery

One page on its own VM: the pictures and films of CPU Worlds ("New game", newest first) and the 134,000 of the game before it ("Old game").

| File | What |
| --- | --- |
| `server.py` | The server. Lists, filters and sends pictures. Runs as `gallery.service` |
| `page.html` | The page: overview, slider for pairs, player for films |
| `post.py` | Sent along by [`tools/show`](../../tools/show). Checks, measures and converts on the gallery VM |
| `deploy` | Puts `server.py` and `page.html` live, keeps the old files beside them, goes back by itself if pictures are missing |

- A pair of pictures is stored without loss. A pair of films becomes one film with two halves, so they cannot drift apart.
- "Visibly differs" is the share of the picture that changes by more than 7 of 255 after shrinking it 4 times. Under 5% `tools/show` prints a warning.
- In a pair: drag moves the line, tap or space flips, `1` shows one picture pixel per screen pixel, arrows go to the next item.
- `index.jsonl` on the VM only ever grows. Never rewrite it, and never delete from `m/`.

To test a change, mount a copy whose lower layer is the live folder, so nothing in it can change. Start `server.py` with `GALLERY_ROOT` and `GALLERY_PORT` set, and run `tools/show` with the same two:

```sh
sudo mount -t overlay test -o lowerdir=$HOME/gallery,upperdir=$T/up,workdir=$T/work $T/all
```
