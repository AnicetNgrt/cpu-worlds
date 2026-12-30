# Benchmark

The renderer that players get, timed on recorded flights, in C++, FTLC, Odin, Rattle and Blood.

```
benchmark/run FLIGHT LANGUAGE [RUNS]     # either may be "all" or a,b,c; FLIGHT may be "sample10". 10 runs if not said
```

| File | What |
| --- | --- |
| `run` | Sends this checkout to the queue's VM, queues what is missing, starts VMs. This computer is not needed after that |
| `line.py`, `line.service` | The queue: builds the programs, hands out runs, keeps numbers and videos, serves the page. Listens on its own VM only. Workers come in through Boat's private HTTPS link |
| `worker.py` | Runs on every benchmark VM. Takes runs until none are left, then switches the VM off |
| `build.py` | Links the game's own objects with `player.cpp` instead of the worker's network side |
| `player.cpp` | Gets the renderer ready once, then flies flight after flight |

The camera of each flight and 31 seconds of recorded weather, sea, trains and people lie on the queue's VM and in the VM image, not here.

## Rules

- 30 of a flight's 720 pictures are timed, spread evenly. Two untimed pictures come before each, because the renderer keeps work from one picture to the next.
- A run belongs to the C++ program, its language's program and the flight. If none of them changed, it is never done again. New C++ makes everything run again.
- VMs take runs at random, but stay with the program they have ready. A VM that says nothing for 20 s loses its run to another.
- New results replace those of older code. Repeats are averaged.
- One more run per flight and language draws every picture and makes the video. It is not timed.

## Speed on shared hosts

A VM with 16 cores often gets half of them or less: other VMs share the host. So the player counts the clock cycles that the renderer really got, and `fps` is what 16 cores at 3.83 GHz, the clock of a quiet host, would give. `raw_fps` is by the wall clock.

## The page

The queue serves the files of `page/` at `/page/`, with `data.json` and `videos/` beside them. The dashboard passes `/compiler-race/` on to it.

| Field of `data.json` | What |
| --- | --- |
| `flights[]` | `id`, `fps` `{language: speed}`, `unsure` `{language: ± percent, from 2 runs on}`, `runs` `{language: [done, wanted]}`, `first` (speed of the first C++ on this flight), `video` `{language: file in videos/}` |
| `totals` | `{language: [speed, ± percent]}` over the `shared` flights that all languages with a result have flown |
| `done`, `runs`, `rate`, `running`, `vms` | Runs done, runs wanted, runs per minute over the last 10 minutes, runs being drawn, VMs heard in the last 20 s |
| `known`, `timed`, `drawing` | Flights there are, pictures timed per run, up to 3 runs being drawn |
