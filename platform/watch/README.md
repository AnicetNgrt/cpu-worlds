# Watch

Ten test flights on the live link, every hour, by one robot player in Chrome on its own VM.

| File | What |
| --- | --- |
| `flights.json` | The ten places, as ids from [`places.json`](../../content/places.json) |
| `hourly` | One run. Adds lines as in [metrics](../../contracts/metrics.md) to `~/watch-data/flights.jsonl` and keeps one picture per place |
| `fly.service`, `fly.timer` | Start a run at five past every hour, also after a reboot. A run is ended after 14 minutes |

The VM reads the link from `~/watch-private/env`, which holds one line: `GAME_URL=...`
