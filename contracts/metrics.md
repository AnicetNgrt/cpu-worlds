# Metrics, draft 1

Owner: platform. One JSON line per place and movement.

```json
{"at":"2026-12-30T14:38:00Z","run":"2026-12-30T14:36:10Z","commit":"abc1234","link":"live","vms":19,"players":1,"flight":"birch-wood","part":"walk","seconds":8,"fps":24.1,"longest_gap_ms":61,"input_to_picture_ms":90,"cpu_s_typical":0.9,"cpu_s_worst":1.8,"stages":{"visible":0.3,"refine":0.2,"materials":0.3,"light":0.3,"air":0.2,"final":0.1},"pictures_made":193,"browser_cores":2.4}
```

- `fps` counts pictures a browser really showed, not pictures sent.
- `run` is when the run of ten flights began. It ties its lines together.
- `flight` is an id from [`places.json`](../content/places.json). `players` counts the robot too.
- `input_to_picture_ms` is the median age of the newest input a shown picture contains.
- `browser_cores` is how many processor cores Chrome used, to prove that the browser is not the limit.
- `null` means the game does not tell. Never fill in a guess. A flight without pictures has `error`.
- `part` is `arrive`, `walk`, `zoom` or `rest`.
- One player at a time, unless the test is about several players.
- Lines are only ever added. Results stay on VMs and appear on the dashboard.
