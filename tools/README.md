# Tools

| Command | What it does |
| --- | --- |
| `tools/setup` | Turns on the safety checks and a private commit address. Run once per clone |
| `tools/check` | Data files, links between documents, scripts, file sizes |
| `tools/check-secrets` | Looks for keys, private links, VM ids and personal data. `--staged`, `A..B` (those commits, what `tools/land` does), `--all` (whole history) |
| `tools/land` | From an agent's worktree: rebase on `main`, run all checks, move `main` forward, share it. The builder then makes it live |
| `tools/share` | Sends `main` to its private repository on the builder VM. Nothing goes to GitHub, `hooks/pre-push` refuses it |
| `tools/show "what to look at" file...` | Puts each picture or film in the gallery with one plain sentence. `--check` only tests access |
| `tools/show --pair "what to look at" before after` | One item with a slider: two pictures of the same camera, time and size. Two films play side by side in step. Warns when they look the same |
| `tools/fly.mjs` | Flies the live game in Chrome on a VM and prints pictures per second and gaps |

Send PNG to `tools/show`, because small differences matter. Films: at most 5 minutes. A 1080p pair takes about 5 seconds, most of it upload.

`tools/show` reads VM names from `env` in the private folder: `$CPU_WORLDS_PRIVATE`, or `~/cpu-worlds-private`.

Run `fly.mjs` on a VM with Node 22 or newer and Chrome. The hourly run is in [`platform/watch`](../platform/watch/README.md).

```sh
echo '{"url":"<game link>","out":"/dev/shm/fly","flights":["garden-town","gorge"]}' | node tools/fly.mjs
```
