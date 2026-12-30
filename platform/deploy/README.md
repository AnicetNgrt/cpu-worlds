# Deployment

Landing on `main` puts it live by itself. VM names and links come from `env` in the private folder. The commands run from the laptop, the work happens on VMs.

| Command | Does |
| --- | --- |
| `deploy [COMMIT]` | The same by hand, for any commit that landed |
| `back` | Players return to the release before this one |
| `old` | The previous game on the user's link, at once |
| `link new` | The live release on the user's link |
| `builder/install` | Sets up or updates the builder and the fronts. Only needed after changing `builder.mjs`, `router.mjs` or `install` |
| `pool/pool want N` | N engine workers, below |
| `net/net` | The private network, below |

## What happens to a landing

1. `tools/land` puts `main` in a private Git repository on the builder VM, `~/cpuw/main.git`. Nothing goes to GitHub. The builder looks there every second. A new commit starts a deployment. It replaces one that is still building, but only once in a row, so frequent landings cannot block each other. Otherwise the newest waits for the running one.
2. Every `<area>/build.sh` runs at the same time, with ccache and without network. The new engine then draws one picture on the builder. That finds an engine that crashes, and prepares the models it keeps in `CPUW_CACHE`, 50 seconds when they changed. Every front and worker gets those files with the release. If the built files are the same as the running release's, nothing is switched, and it counts as live at once.
3. **Rehearsal on the spare front**, which runs the same release as the players' front but has no players. Chrome looks at the new release: a first picture, five full-size test pictures in five places, then its speed near the ground next to the running one at the same moment. Then the spare front switches while a page is open, exactly as players will see it.
4. The release starts on the players' front, and the router sends players to it. The old front tells its pages to move over, so they see no break. If someone plays, their own pictures show that the release works; otherwise Chrome opens a page there. Five seconds later the spare is free for the next one.

A release does not go live if a picture is empty where the running release shows something, no picture arrives, front and engine disagree about the shared memory (known within a second), it shows 20% fewer pictures per second, an open page cannot follow, or a program crashes. All of that is found on the spare front, so players never notice. If something still goes wrong in step 4, they go back, and also later if the release keeps crashing.

Nothing can hold it up: each step has a time limit, and the whole deployment ends after 10 minutes. `deploy.mjs` runs from the commit that goes live, so a broken one only fails itself. Without a spare front, step 3 is left out and `spare` in the record says why.

## Records

On the builder VM, in `/home/user/cpuw`:

- `deployments.jsonl`: one line per deployment, only ever added. `commit`, `landed`, `start`, `live`, `visible_seconds` (from start until a browser showed it), `seconds` (until the next one could start), `result` (`live`, `back`, `failed`, `stopped`), `reason`, `steps`, `fps_new` and `fps_old` (at the same moment), `rehearsal_gap_ms` and `switch_gap_ms` (longest wait for a picture in an open page, on the spare and on the players' front), `same_as` (the running release had the same files), `workers` (how many got the release), `players` and `players_fps` (who played during the switch, and their pictures per second after it), `said` (the last lines of the programs of a refused release).
- `pictures/<release>/1.jpg` to `5.jpg`: the test pictures.
- `live.json`: releases that went live, newest first.
- `sudo journalctl -u cpuw-builder -u cpuw-deployment` tells the rest.

## Router

`router/router.mjs` holds `127.0.0.1:8080` behind a link, and port 8088 on the private network, and pipes every connection to the place in `~/cpuw/route`. It runs on the link VM and on every front. systemd holds the port, so it stays open while the router restarts. `router/install VM` installs it.

## Engine workers

`pool/pool want 8` makes or deletes VMs until there are eight. A worker starts from a saved image, joins the private network, and is only kept if it is within 3 ms of the front, because the engine leaves out VMs beyond 2 ms while it has nearer ones. Boat picks the data centre: 3 of 14 VMs were near enough, all within 1 ms. So it starts several for each one missing, but never more than platform's limit of 10 VMs allows, and deletes the others. Then it gets the live release's `engine`, and its address goes into the file that `engine serve --workers` reads. A worker that goes silent is taken out of that file within 40 seconds. While there is no worker, the players' front draws by itself. The spare front always does, so a rehearsal takes nothing from the players. `pool/pool image` saves a new image.

It runs from the laptop, because Boat does not let a VM make VMs. Growing and shrinking without a laptop needs a Boat key on the builder that may create and delete VMs.

`pool.jsonl` on the builder has one line per started worker: seconds until the VM was there, measured, joined and ready.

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
