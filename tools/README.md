# Tools

| Command | What it does |
| --- | --- |
| `tools/setup` | Turns on the safety checks and a private commit address. Run once per clone |
| `tools/check` | Data files, links between documents, scripts, file sizes |
| `tools/check-secrets` | Looks for keys, private links, VM ids and personal data. `--staged`, `A..B` (those commits, what `tools/land` does), `--all` (whole history) |
| `tools/check-known` | Part of `check-secrets`: looks for the exact tokens, links and VM names of your private folder |
| `tools/land` | From an agent's worktree: rebase on `main`, run all checks, move `main` forward, share it. The builder then makes it live |
| `tools/share` | Sends `main` to the builder VM, then to the public GitHub repository. `hooks/pre-push` checks it and refuses any other place |
| `tools/show "what to look at" file...` | Puts each picture or film in the gallery with one plain sentence. `--check` only tests access |
| `tools/show --pair "what to look at" before after` | One item with a slider: two pictures of the same camera, time and size. Two films play side by side in step. Warns when they look the same. `--game` puts it on the gallery's front, only for pictures drawn by the live game's own program |
| `tools/pair "what to look at" BEFORE AFTER "VIEW"` | Draws one view at two commits with the real renderer and puts both on the gallery's front, with CPU-seconds. See [`platform/pairs`](../platform/pairs/README.md) |
| `tools/data VM FILE SETTING...` | A new data file for the live game, such as a planet's map: copies it from that VM to the builder, points the settings to it and lists it in `game/data.json`. Then commit and land |
| `tools/fly.mjs` | Flies the live game in Chrome on a VM and prints pictures per second and gaps |

Send PNG to `tools/show`, because small differences matter. Films: at most 5 minutes. A 1080p pair takes about 5 seconds, most of it upload.

`tools/show` reads VM names from `env` in the private folder: `$CPU_WORLDS_PRIVATE`, or `~/cpu-worlds-private`.

Run `fly.mjs` on a VM with Node 22 or newer and Chrome. The hourly run is in [`platform/watch`](../platform/watch/README.md).

```sh
echo '{"url":"<game link>","out":"/dev/shm/fly","flights":["garden-town","gorge"]}' | node tools/fly.mjs
```
