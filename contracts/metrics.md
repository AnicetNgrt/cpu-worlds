# Metrics, draft 1

Owner: platform. One JSON line per place and movement.

```json
{"at":"2026-12-30T17:49:12Z","run":"2026-12-30T17:48:40Z","flight":"garden-town","part":"walk","seconds":8,"commit":"0.76.202","vms":17,"players":1,"fps":0.8,"longest_gap_ms":2271,"input_to_picture_ms":1778,"pictures_made":8,"pictures_shown":7,"browser_cores":0.6}
```

- Only the live link is flown.
- `run` is when the run of ten flights began. It ties its lines together.
- `flight` is an id from [`places.json`](../content/places.json), `part` is `arrive`, `walk`, `zoom` or `rest`. The hourly ten are in [`routes.json`](../platform/watch/routes.json).
- `fps` counts pictures a browser really showed, not pictures sent.
- `input_to_picture_ms` is the median age of the newest input a shown picture contains.
- CPU-seconds per picture are not in these lines. Lines before 30 December 2026, 19:00 UTC, have `cpu_s` and `cpu_pictures`: wrong, do not use. They came from the gateway's counters, which add up the clock of the whole worker process from order to answer for every strip, so work for other players and overlapping pictures counts several times.
- The true number is one line per run in `cpu.jsonl`, for all players together: `{"at":"2026-12-30T19:05:30Z","seconds":352.1,"cpu_s":5120.4,"pictures":310,"vms":20}`. `cpu_s` is the processor time that the worker programs in use took on all drawing VMs, read from `/proc` before and after, with their background work. `pictures` are the whole pictures the gateway finished in those seconds. When one VM does not answer or the drawing group changes, there is no line.
- `pictures_made` comes from the picture numbers. It must equal `pictures_shown`.
- `vms` is how many workers drew the last picture. `players` counts the robot too.
- `browser_cores` is how many processor cores Chrome used, to prove that the browser is not the limit.
- `null` means the game does not tell. Never fill in a guess.
- A flight that fails has a line with `error`. A flight without a single picture or without all four parts, or an hour without a run, counts as failed.
- A perfect run: ten flights, none failed, every picture shown, no gap over 250 ms.
- Which renderer draws now is a line of its own, printed by [`renderer.py`](../platform/watch/renderer.py). A second version of the game gives the same line:
  `{"version":"0.76.112","since":"2026-12-30T18:10:06Z","machines":19,"before":"0.76.201","why":"players waited too long for a whole picture","by_itself":true}`.
  `why` is in plain words and follows "Changed from ...:". What is not known is `null`. When there is no certain answer, print nothing and fail: the dashboard then says "not known".
- Lines are only ever added. Results stay on VMs and appear on the dashboard.
