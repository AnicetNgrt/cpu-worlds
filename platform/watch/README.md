# Watch

Ten test flights on the live link every hour, a check every minute, and the dashboard that shows both.

| File | What |
| --- | --- |
| `places-before.json` | Where the robot goes in the previous game, as ids from [`places.json`](../../content/places.json). The game itself flies [`play/flights`](../play/flights) |
| `hourly`, `fly.service`, `fly.timer` | One run of [`fly.mjs`](../../tools/fly.mjs) at five past every hour. Adds lines as in [metrics](../../contracts/metrics.md) to `~/watch-data/flights.jsonl` and keeps one picture per place. Ends after 14 minutes at most |
| `up.py`, `up.service`, `up.timer` | Asks the live link for its page every minute, adds a line to `~/watch-data/up.jsonl` |
| `page.html`, `compiler-race.html` | The dashboard and the benchmark page |
| `page.py` | Puts pages and records together |
| `relay.py`, `dashboard.service` | Installed as `cpuw-dashboard.service`. Runs on the VM that holds the dashboard's link. Every minute it sends the running VMs and the last deployments to the watch VM and gets the page back, over ssh |

Everything but the relay runs on the watch VM. Data only moves over ssh. No port is open.

The dashboard says so in red when no flight was recorded for 80 minutes, when nobody checked the game for 5, or when the page itself is older than 5.

Private files, `~/watch-private/env`: `GAME_URL=...` on the watch VM, `WATCH_VM=...` and `BUILDER_VM=...` on the dashboard's VM.

After landing a change, run `boat push <watch VM> . --to /home/user/cpu-worlds`. For the relay, copy `relay.py` to `~/watch-relay/` and restart `cpuw-dashboard.service`.
