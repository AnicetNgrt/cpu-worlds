# Benchmark

The renderer that players get, timed on recorded flights, in C++, FTLC, Odin, Rattle and Blood.

```
benchmark/run FLIGHT LANGUAGE [RUNS]     # either may be "all" or a,b,c; FLIGHT may be "sample10". 10 runs if not said
```

| File | What |
| --- | --- |
| `run` | Sends this checkout to the queue's VM, queues what is missing, starts VMs and replaces lost ones until all is done |
| `line.py`, `line.service` | The queue: builds the programs, hands out runs, keeps numbers and videos, serves the page. Listens on its own VM only. Workers come in through Boat's private HTTPS link |
| `worker.py` | Runs on every benchmark VM. Takes runs until none are left, then switches the VM off |
| `build.py` | Links the game's own objects with `player.cpp` instead of the worker's network side |
| `player.cpp` | Gets the renderer ready once, then flies flight after flight |

The camera of each flight and 31 seconds of recorded weather, sea, trains and people lie on the queue's VM and in the VM image, not here.

## What a language must bring

`ports/<language>/build.sh OUT` puts a program `player` and the settings `worker.json` into OUT. The program behaves like `player.cpp`:

- `player WORLD` starts with the settings of `worker.json` as its environment. `PERI_CIV_PLACES` names the list of towns to get ready. The queue shortens that list to what the VM's flights need, so nothing may count on a town that is not in it.
- When it is ready it writes a line with `PLAYER ready` to its error output. A VM holds up to three players, C++ and two other languages, and only one of them draws or gets ready at a time.
- It then reads flights from its input, one per line, and answers each with one line of JSON. It lives until its input ends. Lines that do not start with `{"pictures"` or `{"error"` are skipped.
- `TRACK 30 FILE` times 30 pictures, spread over the flight, with 2 untimed ones before each, and afterwards writes the 30 into FILE: three bytes for each pixel, one picture after the other. `TRACK 0-120 FILE.mp4` draws those pictures of the flight into a film and times nothing.
- Nothing of one flight may change the pictures of the next.
- The answer has `pictures`, `size` (width and height), `ready_s`, `drawing_s` (all pictures, also the untimed), `stolen_s` (what the host took from the cores meanwhile), `fps`, `raw_fps`, `cpu_s` and `cycles` (per picture) and `marks`, a hash of each timed picture. `player.cpp` says how each is made. Measure the same way.

## Rules

- 30 of a flight's 720 pictures are timed, spread evenly. Two untimed pictures come before each, because the renderer keeps work from one picture to the next. 10 groups of 3 would need a third less drawing but gave 4.0 and 4.4 pictures per second where all 720 gave 4.7 and 5.4: ten places are too few.
- A VM flies one flight in C++ and in the other languages that it holds, one after the other, in random order. The speed of another language is the C++ speed of that flight times the mean ratio of such pairs. C++ runs that are only there for a pair add to the C++ mean.
- A round belongs to one state of the code. A flight's old speed stays until the new round has flown it.
- A run belongs to the C++ program, its language's program and the flight. If none of them changed, it is never done again. New C++ makes everything run again.
- The first C++ run of a flight has all towns ready, and its 30 pictures are the right ones. They are kept without loss on the queue's VM. All other runs, in every language, have only the towns of the worlds that the flight visits, and are compared with them.
- A picture is right when at most 2% of its pixels differ by more than 2 of 255 in any colour, and in no square of 16 x 16 pixels more than half do. The first allows scattered pixels, the second finds a thing that is missing. A run with one wrong picture does not count and is done again with all towns. `unsteady` names the flights that C++ itself does not draw twice the same.
- No run is taken again more than twice, whatever the reason. Then it stays failed, and the page's data say why.
- A VM draws only with the maps that `game/data.json` names. `run` brings new ones from the builder to the queue's VM and into the VM image, and a VM fetches what it still lacks: the game draws a world without its lakes when that file is missing, and does not say so.
- When 20 runs in a row fail, the queue hands out nothing more until `run` asks for them again.
- VMs take runs at random, but first those that they are ready for. A VM that says nothing for 20 s loses its run to another.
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
| `done`, `runs`, `rate`, `running`, `vms` | Runs done, runs wanted, runs per minute over the last 10 minutes, runs being drawn, VMs heard in the last 20 s |
| `flights[].why` | `{language: why it has no speed}` |
| `repeated` | Runs done again because the host took too much, and C++ runs that only served a pair |
| `left_s` | Seconds until all is done with the VMs that are there |
| `round` | `commit`, `committed`, `began`: the code of these runs |
| `unsteady` | Flights that C++ does not draw twice the same |
| `known`, `timed`, `drawing` | Flights there are, pictures timed per run, up to 3 runs being drawn |
