# Pairs from the real game

**Off since 30 December, 22:17 UTC.** A build here and one of a new version filled the memory of the builder VM, which also watches over the players. To switch it on again: a VM of its own with 16 cores and 32 GB, `~/cpuw/main.git` and `~/game-data` like the builder, its id as `PAIRS_VM` in the private `env`, then `install`.

```sh
tools/pair "The dunes have sharp crests now" main~3 main "dunes 0 dune-field 3000 20 0 25"
```

Draws the same view with the programs of two commits, on that VM, and puts both on the front of the gallery with their CPU-seconds. The view is one line of [`game/draw/views.mjs`](../../game/draw/views.mjs).

- Both sides get the same camera, hour, weather, sea, trains and people. Settings and gateway code are those of each commit.
- Each side is drawn twice with 8 threads and the cheaper run counts. Only the places that the camera can see are prepared, which changes no pixel. One pair is drawn at a time, others wait.
- A commit that has not landed works too. Its program is built first, which takes minutes. The builder keeps the programs of the last 20 commits on `main`.
- It prints the numbers and then `in the gallery`. That can take 2 to 3 minutes, and 10 more for every program that still has to be built. Leave it running.
- `cpuw-pairs` starts by itself with the VM. To look at it on the builder: `systemctl status cpuw-pairs`, `journalctl -u cpuw-pairs -n 20`.

| File | What |
| --- | --- |
| `keep.py`, `install` | The service `cpuw-pairs` on that VM: builds the draw program of every commit that lands. `install` puts a changed `keep.py` there |
| `draw.py` | Sent along by `tools/pair`, draws both sides |
| `live.mjs` | Flies to places in a running game, like a player, and saves the picture players see, with its exact camera. Give it the link of a test game, never the players' own link. `tools/pair` and `game/draw/draw.py` take that camera: `gorge camera gorge.json` |
