# Metrics, draft 0

Owner: platform. One JSON line per place and movement.

```json
{"at":"2026-12-30T14:38:00Z","commit":"abc1234","link":"live","vms":19,"players":1,"flight":"birch-wood","part":"walk","seconds":8,"fps":24.1,"longest_gap_ms":61,"input_to_picture_ms":90,"cpu_s_typical":0.9,"cpu_s_worst":1.8,"stages":{"visible":0.3,"refine":0.2,"materials":0.3,"light":0.3,"air":0.2,"final":0.1}}
```

- `fps` counts pictures a browser really showed, not pictures sent.
- `part` is `arrive`, `walk`, `zoom` or `rest`.
- One player at a time, unless the test is about several players.
- Lines are only ever added. Results stay on VMs and appear on the dashboard.
