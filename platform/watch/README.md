# Watch

Ten test flights on the live link every hour, a check every minute, and the dashboard that shows both.

| File | What |
| --- | --- |
| `routes.json` | The ten places the robot flies to, as ids from [`places.json`](../../content/places.json) |
| `hourly`, `fly.service`, `fly.timer` | One run of [`fly.mjs`](../../tools/fly.mjs) at five past every hour. Adds lines as in [metrics](../../contracts/metrics.md) to `~/watch-data/flights.jsonl` and keeps one picture per place. Ends after 14 minutes at most |
| `up.py`, `up.service`, `up.timer` | Asks the live link for its page every minute, adds a line to `~/watch-data/up.jsonl` |
| `page.html` | The dashboard |
| `page.py` | Puts pages and records together |
| `renderer.py` | Which renderer draws for the players now, since when, on how many machines, and why. Reads the gateway's own note and compares it with its log. Runs on the gateway's VM, sent there every minute |
| `relay.py`, `dashboard.service` | `cpuw-dashboard.service` on the VM that holds the dashboard's link. That disk is full, so it keeps everything in memory. Its program lies beside its env, so that it also starts when the VM's login to Boat has ended; then `/compiler-race/` works and the dashboard has no numbers. Once an hour it also reads the processor time of the drawing programs, as in [metrics](../../contracts/metrics.md). Every minute it sends the running VMs and the last deployments to the watch VM and gets the page back, over ssh |

Everything but the relay runs on the watch VM. Data only moves over ssh. No port is open.

The dashboard says so in red when no flight was recorded for 80 minutes, when nobody checked the game for 5, or when the page itself is older than 5.

Private files, `~/watch-private/env`: `GAME_URL=...` and `RENDERER_VM=...` (the VM of the gateway that players use) on the watch VM, `WATCH_VM=...`, `BUILDER_VM=...` and `BENCH_URL=...` on the dashboard's VM. `/compiler-race/` is the page of the [benchmark](../../benchmark/README.md)'s queue, passed on from there.

After landing a change, run `boat push <watch VM> . --to /home/user/cpu-worlds`. The relay goes to `~/watch-private/relay.py` on the dashboard's VM, then restart `cpuw-dashboard.service`.

The watch VM only runs the hourly flights. Another robot there would take their processor time. Use a VM of your own for `fly.mjs`.
