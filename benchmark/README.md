# Benchmark

The renderer that players get, timed on recorded flights, in C++, FTLC, Odin, Rattle and Blood.

```
benchmark/run hand LANGUAGE     # hands in the program of ports/LANGUAGE as it is in your checkout
```

That is all a language needs. A build VM builds it for the drawing code of the round that runs, and only this language's runs become new. The first run of each flight is the check: if its pictures are right the other nine follow, else the page says how far they are off. A new `ports/LANGUAGE` on main is handed in without this command.

`benchmark/run keep` runs all the time on one computer, as the launchd agent `cpu-worlds.benchmark` in a worktree of its own that follows main. It keeps the VMs at work and starts the next round when one is done and main has new drawing code. It writes to `benchmark.log` in the private folder.

| File | What |
| --- | --- |
| `run` | Sends code to the queue's VM and queues what is missing. `run keep` starts VMs, replaces lost ones and begins new rounds |
| `line.py`, `line.service` | The queue: hands out runs, keeps numbers and videos, serves the page. Listens on its own VM only. Workers come in through Boat's private HTTPS link |
| `worker.py` | Runs on every benchmark VM. Takes runs until none are left, then switches the VM off |
| `build.py` | Links the game's own objects with `player.cpp` instead of the worker's network side |
| `player.cpp` | Gets the renderer ready once, then flies flight after flight |

The camera of each flight and 31 seconds of recorded weather, sea, trains and people lie on the queue's VM and in the VM image, not here.

## What a language must bring

`ports/<language>/build.sh OUT` puts a program `player` and the settings `worker.json` into OUT. The program behaves like `player.cpp`:

- `player WORLD` starts with the settings of `worker.json` as its environment. `PERI_CIV_PLACES` names the list of towns to get ready. The queue shortens that list to the towns of the flight's worlds, so nothing may count on a town that is not in it.
- When it is ready it writes a line with `PLAYER ready` to its error output. A VM holds up to three players, C++ and two other languages, and only one of them draws or gets ready at a time.
- It then reads flights from its input, one per line, and answers each with one line of JSON. It lives until its input ends. Lines that do not start with `{"pictures"` or `{"error"` are skipped.
- `TRACK 30 FILE` times 30 pictures, spread over the flight, with 2 untimed ones before each, and afterwards writes the 30 into FILE: three bytes for each pixel, one picture after the other. `TRACK 0-120 FILE.mp4` draws those pictures of the flight into a film and times nothing.
- Nothing of one flight may change the pictures of the next.
- The answer has `pictures`, `size` (width and height), `ready_s`, `drawing_s` (all pictures, also the untimed), `stolen_s` (what the host took from the cores meanwhile), `fps`, `raw_fps`, `cpu_s` and `cycles` (per picture) and `marks`, a hash of each timed picture. `player.cpp` says how each is made. Measure the same way.

## Rules

- 30 of a flight's 720 pictures are timed, spread evenly. Two untimed pictures come before each, because the renderer keeps work from one picture to the next. 10 groups of 3 would need a third less drawing but gave 4.0 and 4.4 pictures per second where all 720 gave 4.7 and 5.4: ten places are too few.
- A VM flies one flight in C++ and in the other languages that it holds, one after the other, in random order. The speed of another language is the C++ speed of that flight times the mean ratio of such pairs. C++ runs that are only there for a pair add to the C++ mean.
- A round belongs to one state of the code. A flight's old speed stays until the new round has flown it.
- A run belongs to the C++ program, its language's program and the flight. If none of them changed, it is never done again. New drawing code makes everything run again.
- The first C++ run of a flight on each model of processor makes the 30 right pictures for that model. They are kept without loss on the queue's VM, and all other runs on that model, in every language, are compared with them. Two models round a few colours differently.
- All runs of a flight have exactly the same towns ready: those of the worlds that its camera visits. One town more can change a few pixels: far lights of towns on other worlds are missing from the benchmark's pictures, 1 to 60 pixels in 64 of 250 flights, in all languages alike. Getting towns ready takes minutes, so a VM stays with the flights of its towns until none waits, and then goes where most work waits for each VM.
- A picture is right when, against the first C++ run, at most 2% of its pixels differ at all, each colour by at most 2 of 255, no more than 4 changed pixels touch each other, also at the corners, and in no square of 32 x 32 pixels, wherever it lies, more than 5% differ. The four numbers of every picture stay with every run, `off`, also with those that did not count. A run with one wrong picture does not count and is done again.
- A flight that C++ does not draw twice within that rule has no speed in any language, until the cause is repaired. `unsteady` names it.
- No run is taken again more than twice, or four times when only its VMs ended. Then it stays failed, and the page's data say why.
- A VM draws only with the maps that `game/data.json` names. `run` brings new ones from the builder to the queue's VM and into the VM image, and a VM compares all of them with their SHA-256 while its first players get ready, before they draw, and fetches what differs. A new VM's disk comes over the network when it is read, so this also brings the maps. The program itself does not start without all of them.
- A new VM first works for 6 seconds on all cores. If its host gives it less than 70% of them, or already has four of our VMs, it goes back before it prepares anything and another one comes. At most twice as many go back as stay. One that finds one to three of ours there goes back too, but at most half as many as stay: one VM on each host is best, many at work are better. Later a VM leaves when its host took more than a quarter of the cores from two of its runs in a row, one in twenty within 5 minutes at most. In a round with 97 VMs 24 stood on two hosts, and those were not ready after 20 minutes. A VM that lost much time early lost much later too (correlation 0.85).
- The benchmark never shares a host with the live game. `run keep` looks every 15 seconds where all VMs of the account stand, by the first half of their address, and deletes each of its own that stands beside one of the game's or of others who must not be disturbed, also when that one comes later. Their names are in the private `env`. The run goes back to the queue at once and this does not count as a try. When most new VMs come to such hosts it asks for only 10 at a time: the hosts free of the game are the true limit.
- A VM whose `worker.py` is older than the queue's gets the new one after its run and goes on with it.
- When the queue does not answer, or something else answers in its place, a VM asks again for 10 minutes before it switches off. No run counts as lost while no VM at all can be heard.
- When 20 runs in a row fail, the queue hands out nothing more until new runs are queued.
- Among the flights of its towns a VM takes runs at random, first those that it has not flown. A VM that says nothing for 60 s loses its run to another.
- New results replace those of older code. Repeats are averaged. No run is dropped for its speed. One whose host took more than a quarter of the cores is taken again, but the third counts as it is. The page says how many were.
- Pieces of 120 pictures, drawn by different VMs, make one video per flight and language. They are not timed.

## Speed on shared hosts

A VM with 16 cores often gets half of them or less: other VMs share the host. So the player counts the clock cycles that the renderer really got, and `fps` is what 16 cores at 3.83 GHz, the clock of a quiet host, would give. `raw_fps` is by the wall clock.

This takes out about half of the loss. In 149 C++ runs on 16 flights, compared with runs of the same flight on hosts that took less than 2%:

| The host took | `fps` | `raw_fps` |
| --- | --- | --- |
| 2 to 5% | 0.85 | 0.77 |
| 5 to 10% | 0.88 | 0.81 |
| 10 to 25% | 0.83 | 0.68 |
| over 25% | 0.81 | 0.51 |

Quiet runs of one flight still differ by 13% (one standard deviation). That is why languages are compared in pairs on one VM.

## The page

The queue serves the files of `page/` at `/page/`, with `data.json` and `videos/` beside them. The dashboard passes `/compiler-race/` on to it.

| Field of `data.json` | What |
| --- | --- |
| `flights[]` | `id`, `fps` `{language: speed}`, `unsure` `{language: ± percent, from 2 runs on}`, `runs` `{language: [done, wanted]}`, `first` (speed of the first C++ on this flight), `video` `{language: file in videos/}` |
| `totals` | `{language: [speed, ± percent]}` over the `shared` flights that all languages with a result have flown |
| `done`, `runs`, `rate`, `running`, `vms` | Runs done, runs wanted, runs per minute over the last 10 minutes, runs being drawn, VMs heard in the last 60 s |
| `flights[].why` | `{language: why it has no speed}` |
| `repeated` | Runs done again because the host took too much, and C++ runs that only served a pair |
| `left_s` | Seconds until all is done with the VMs that are there |
| `round` | `commit`, `committed`, `began`: the code of these runs |
| `alarm` | What is wrong with the benchmark itself, for example that too few VMs work. Empty when nothing is |
| `unsteady` | Flights that C++ does not draw twice the same |
| `known`, `timed`, `drawing` | Flights there are, pictures timed per run, up to 3 runs being drawn |
