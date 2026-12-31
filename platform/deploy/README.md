# Deployment

A landing on `main` that changes the game's page goes live on the user's link by itself. VM names and links come from `env` in the private folder. The commands run from the laptop, the work happens on VMs.

| Command | Does |
| --- | --- |
| `deploy [COMMIT]` | The same by hand, for any commit that landed |
| `back` | The page before this one, in seconds |
| `banks COUNT [HOURS]` | New drawing VMs, ready for a version. VMs on a busy host are deleted after one minute of measuring |
| `builder/install`, `page/install VM`, `router/install VM` | Set up or update the three programs below. A landing does not do that |
| `net/net` | The private network, below |

**Not yet:** a landing that changes the gateway, the renderer or the simulation in `game/` does not go live by itself. Those still run as version 0.76.202 on their VMs. `builder/game.mjs` can start the version of any commit beside it, see below.

## What happens to a landing

1. `tools/land` puts `main` in a private Git repository on the builder VM, `~/cpuw/main.git`, and then on GitHub, after a check for private tokens and names. Deployment never waits for GitHub: the builder looks in its own repository every second. A new commit starts a deployment. It replaces one that is still building, but only once in a row, so frequent landings cannot block each other.
2. `builder/page.mjs` puts the page together: `game/page`, and `game/server/page.mjs` and `shell.mjs` that answer the browser. The name of a release is a hash of its files. If it is the one that is live, nothing is switched.
3. Chrome on the builder plays the new page with the real game behind it, before any player gets it. Four pictures must arrive within 30 seconds, without an error in the page.
4. The files go to the VM behind the link and one pointer changes. The link must then answer with exactly the page that was tested, three times. Otherwise the pointer goes back.

Players get the new page when they next load it. Flights go on: their connections do not pass through the page server.

## The way into the game

- `router/router.mjs` holds `127.0.0.1:8080` behind the link. The first request of a connection decides: a WebSocket is a flight and goes straight to the game, everything else goes to the page server. Port 8088 on the private network always leads to the game. Places are in `~/cpuw/route`, and if one does not answer, the next one does. systemd holds the ports, so they stay open while the router restarts, but open connections are cut. So restart it only while nobody flies.
- A trial: the line `some 3 tcp ADDRESS PORT` lets three players fly at that place, those who fly already first. Nobody else notices. Without the line they go back. Who flies where is in `~/cpuw/route-players.json`: a short hash per player, no name or address.
- `page/page.mjs` serves `~/cpuw/page/current` and asks the game for all it does not know. If it is gone, the game answers with its own page.

## A second version beside the live one

`builder/game.mjs` runs on the builder VM and starts the version of the checkout it is in. Its gateway runs on a front, its renderer on workers, all on the private network. The VMs are in `~/cpuw/machines.json`.

- `keys`: all keys are made here.
- `worlds ADDRESS ADDRESS`: the VMs that work out the running world: weather, storms, towns, tether, orbits and ring ice. All work out the same states at the same seconds, so when one is late, silent or gone, the next one goes on without a jump. Each keeps its last three states and a new VM asks the others for theirs. `clocks` in `machines.json` says which moment a state belongs to: never change it while players fly.
- `feeds switch`: the front takes the running world from those VMs and hands it on, so all versions show the same world. `feeds ADDRESS...`: the same for the spare gateway or for drawing VMs, without addresses for all of those. While no world VM answers, players keep the last state; `feeds` then refuses, because the programs that hold that state would start again without one.
- `data`: every machine gets the files of `game/data.json` that it lacks, from `~/game-data` on the builder. Each new file is checked by SHA-256 once. Files of a running version are never removed.
- `build`: gateway parts, renderer and video joiner of this checkout. They belong together. It compiles on the VM named `build` in `machines.json`, never on the builder: that one watches over the players, and two builds at once filled its memory.
- `gate SLOT spare|front`: only the gateway of this checkout, for drawing VMs that keep the program they have loaded. It refuses when the two programs differ. Such a version needs no flights of the benchmark.
- `start SLOT BANK...`, `add SLOT BANK...`, `ready SLOT`, `stop SLOT`: there are three slots, 0 to 2, so a new version can start while others still draw. BANK is the address of a VM that draws for it. `start` does `build` and `data` first, and `add` gives a running version more banks. The checkout lies in `~/cpuw/versions/COMMIT`, which gives the version its name. `ready` waits until all banks draw, and fails if they do not run the same program, because the strips of one picture come from many banks.
- `places SLOT`: Chrome visits eleven places. For each a picture, the pictures per second and the processor seconds of all VMs for one picture. It stops when it costs the players anything.
- `trial SLOT N link`: only N players move over. `players SLOT link` shows how it goes for each of them. `trial SLOT 0 link` sends them back, and only them.
- `turn SLOT link`: everybody moves over. The old gateway writes down where everyone is and lets go, and the new one reads that when their pages knock, a moment later. `turn back link` is the way back, to the last version players had before, wherever it is loaded, if it draws. A file `~/cpuw/trains/VERSION/no` with the reason keeps a version from the players for good, also as the way back. A version that players never had needs the benchmark's yes first, see [the contract](../../contracts/release.md).
- `guard`, all the time: every minute the share of its processor time that each machine loses to its host, and its memory, in `~/cpuw/machines.jsonl`. `machines-now.json` holds the newest state and the alarms (more than 10% lost). A worker with less than 3 GB left starts again, one at a time. A clock on every drawing VM and on both gateways tells the longest time in which the VM stood still, and 200 pings a round from each gateway tell the latest answer: means hide both. A drawing VM with more than 500 ms of either in three rounds one after the other is exchanged, one in ten minutes at most; at rest and for a gateway the limit is 100 ms. For a gateway, twice in five rounds writes an ALARM with its numbers into `exchanges.jsonl`, and nobody is moved by that. An ALARM comes too when one of the world VMs is not open for two rounds, and from a week before the day in `ends` of `machines.json` on which a VM stops. A gateway that lost 45% gave six players 0.3 pictures per second, on a quiet VM 9.
- `spare ADDRESS`: a quiet VM gets all that the gateway's VM has: keys, feeds, data and every version. `swap`: it takes the place and the address of the gateway's VM, with the places of the players, so no worker loads again. The players see no new picture for about 40 s and keep their places. The old VM must still answer. The VM that was replaced does not become the next spare.
- `status link`: which version draws for the players, since when and why.

## The hourly train

`builder/install` sets up two services on the builder.

- `cpuw-train`, every hour at half past: takes the newest `main`, asks the benchmark for its 250 flights, and does all the rest beside them on the free VMs: build, load, eleven places, a test player who walks, turns, climbs and rides in the cable car as before (`controls.mjs`), and one who keeps the place through the move. Ten minutes after the sheet of the places, old beside new, and after the last flight, all players move. It is a no when a flight died, when the flights cost more than 1.11 times the cycles, when the eleven places together stay under 90% of the pictures per second or one place costs more than 1.25 times the cycles, both measured twice, or when a file `~/cpuw/trains/COMMIT/no` holds a reason. `node train.mjs go COMMIT` takes another commit, for example `main` without the change that failed.
- At its end the version that players have is loaded on the VMs that are then free. It is flown to the eleven places there, once, for the comparison with the next version, and lies ready as the reserve. `node train.mjs prepare` does only this.
- `cpuw-refill`, always: brings the players' version and the one behind it back to 14 drawing VMs, one at a time, from the `spares` in `machines.json`. A spare is tested, loads, and sees every town with a test player at the spare gateway. Only then it joins, while no person flies (`builder/refill.mjs`).
- `cpuw-follow`, always: watches the version that the link leads to and sends everybody back to the one before when most of them suffer. When too few VMs draw, it waits 15 s if a whole set stands behind, a minute if only part of one does, and stays with an alarm if that one is down as well (`builder/dip.mjs`). When one player gets under 5 pictures per second for 10 s, or none for 2 s, it writes the place and what each drawing VM was doing into `~/cpuw/alarms.jsonl`, at most once a minute for each of the two, and `ALARM` into its log (`builder/alarm.mjs`).

`~/cpuw/trains.jsonl` has a line for every step.

## Hours without anybody

- `limits [HOURS]`, from the laptop: every VM that the game needs lives at least that long, 72 hours if not given. When each ends is in `ends` in `machines.json`; `shortest_hours` in `machines-now.json` says how long the first one still has, and the guard raises an alarm a day before. The builder cannot renew them itself.
- Tests carry a name that begins with `cpuw-` in the browser. The gateway passes it on as `robot`, and no test counts as a person: it holds up no opening and sends nobody back.

## Records

On the builder VM, in `/home/user/cpuw`:

- `deployments.jsonl`: one line per deployment, only ever added. `commit`, `landed`, `start`, `live`, `visible_seconds` (from start until the link answered with it), `result` (`live`, `back`, `failed`, `stopped`), `reason`, `steps`, `page` and `before` (the releases of the page).
- `pictures/page-<release>.jpg`: what Chrome saw.
- `live.json`: pages that went live, newest first.
- `sudo journalctl -u cpuw-builder -u cpuw-deployment` tells the rest.

## Private network between VMs

WireGuard, interface `cpuw0`, one fixed address per name in `10.88.0.0/16`. The builder VM is the hub: it gives out addresses and keys. Pictures go directly from VM to VM, never through the hub.

```sh
net/net join VM NAME      # let a VM in, about 5 s, 25 s when it has to install WireGuard first. Prints its address
net/net list              # everyone, and round-trip times in ms
net/net near 8 front-a    # the 8 members closest together around front-a, one address per line
net/net speed A B         # gigabits per second from A to B
net/net remove NAME
```

- New members know everyone within 3 seconds. Distances are measured every 25 seconds.
- Programs listen on their `10.88.` address or on `127.0.0.1`, never on `0.0.0.0` or `::`.
- VMs made by one `boat new --count N` usually land in the same data centre. Check with `near`.
