# Gallery

One page on its own VM. The front is **The game**: pairs drawn by the live game's own program, newest first. **Trials** has everything else sent with `tools/show`, **Older** the 134,000 pictures from before 30 December 2026.

| File | What |
| --- | --- |
| `server.py` | The server. Lists, filters and sends pictures. Runs as `gallery.service` |
| `page.html` | The page: overview, slider for pairs, player for films |
| `post.py` | Sent along by [`tools/show`](../../tools/show). Checks, measures and converts on the gallery VM |
| `deploy` | Puts `server.py` and `page.html` live, keeps the old files beside them, goes back by itself if pictures are missing |

- A pair of pictures is stored without loss. A pair of films becomes one film with two halves, so they cannot drift apart.
- "Visibly differs" is the share of the picture that changes by more than 7 of 255 after shrinking it 4 times. Under 5% `tools/show` prints a warning.
- In a pair: drag moves the line, tap or space flips, `1` shows one picture pixel per screen pixel, arrows go to the next item.
- `tools/pair` puts its pairs on the front. `tools/show --pair --game` does the same for two pictures drawn by the game elsewhere. `--group` puts pairs under one heading, `--labels` names the two sides.
- `index.jsonl` on the VM only ever grows. Never rewrite it, and never delete from `m/`.

Show pictures, films and pairs from any checkout. Nobody has to look after the gallery, `gallery.service` starts by itself with its VM:

```sh
tools/show "What to look at" picture.png film.mp4
tools/show --pair "What changed" before.png after.png
tools/show --check                      # does the gallery answer?
```

To test a change, mount a copy whose lower layer is the live folder, so nothing in it can change. Start `server.py` with `GALLERY_ROOT` and `GALLERY_PORT` set, and run `tools/show` with the same two:

```sh
sudo mount -t overlay test -o lowerdir=$HOME/gallery,upperdir=$T/up,workdir=$T/work $T/all
```
