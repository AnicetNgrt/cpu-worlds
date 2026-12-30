# Release, draft 4

Owner: platform. A landing on `main` goes live on the user's link by itself. This is what everyone who edits `game/` keeps to.

- **The page** is the folder `game/page`, and `server/page.mjs` and `server/shell.mjs`, which answer the browser. It goes live without the gateway, in seconds, so a new page must work with the gateway that is running. When both must change, land the gateway first.
- `server/page.mjs` and `server/shell.mjs` import nothing else from the game.
- A page that is open stays as it is until it is loaded again, or until the version of the game changes and it renews itself.
- The page gives the test browser `window.perihelion`: `stats()` with `displayed`, `connected` and `metadataErrors`.
- A page does not go live if Chrome sees fewer than four pictures in 30 seconds or any error in it.
- **The gateway, the renderer and the settings** of one commit are one version. It starts beside the running one on its own VMs, is tested there, takes a few players over, then all. The players keep their places. This does not start by itself yet.
- All VMs that draw one picture run the same program, byte for byte.
- A version has a slot, 0 to 2. Its ports are the ports in the code plus 100 for each slot: read them from the settings, never write a second fixed port.
- `game/build.py` must give the same files for the same source. Data files are not in the repository, `game/data.json` lists them. The gateway and the renderer look for all of them before anything else and do not start if one is missing, so a player never gets a world with an old or missing map.
- **No version goes to players before the benchmark has flown it.** Both sides talk through files on the builder VM, in `~/cpuw/checks`, so nobody has to be awake. An empty file `COMMIT.ask` asks for the check. All 250 flights are then flown once in C++, ahead of everything else. The answer is `COMMIT.json`: `{"commit", "passed": true or false, "flown": 250, "died": [{"flight", "picture", "why"}], "asked", "answered"}`. Before all have flown there is `COMMIT.now` with `flown` and `died` so far. A flight that dies is flown again at once on another VM, ahead of all others. When it dies there too the answer is no, at once: `vms` in `died` says on how many it died. What says nothing about the version is never an answer, and the flight is flown again elsewhere: a VM that goes silent or runs out of memory, a disk that does not give a page (the player ends with 75), a fault of `worker.py`. The rest still flies and the list in `COMMIT.json` grows. If several are asked for, the newest goes first.
- **The benchmark follows what players have.** It reads the last line of `~/cpuw/turns-link.jsonl`, which `game.mjs turn` writes. A new `version` there ends the running round and starts one on that commit, unless the drawing code is the same. A `version` of `null` means that players have the old game. A trial for a few players writes nothing. While players have the old game, the round runs on the newest commit that passed.
- How it works, and where the record of every deployment is: [`platform/deploy`](../platform/deploy/README.md).
