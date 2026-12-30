# Benchmark

The live game's own core, timed on the same flights in C++, FTLC, Odin, Rattle and Blood.

```
benchmark/run FLIGHT LANGUAGE [RUNS]     # either may be "all" or a,b,c. 10 runs if not said
benchmark/run all                        # everything that is missing for this checkout
```

| File | What |
| --- | --- |
| `run` | Sends this checkout to the queue's VM, queues what is missing, starts VMs. This computer is not needed after that |
| `line.py`, `line.service` | The queue: builds the programs, hands out runs, keeps numbers and videos. Listens on its own VM only. Workers come in through Boat's private HTTPS link |
| `worker.py` | Runs on every benchmark VM. Takes runs until none are left, then switches the VM off |
| `player.cpp` | Plays the platform's side of [`frame.h`](../contracts/frame.h) for one flight and measures from outside |
| `flights.py` | The 257 flights: ten from [Play](../platform/play/flights) and the rest made here. `python3 benchmark/flights.py` lists them |

## Rules

- A run belongs to the C++ program, its language's program, the player and the flight. If none of them changed, it is never done again. New C++ makes everything run again, another language only itself, also in the middle of a benchmark.
- VMs take runs at random, so every language meets the same mix of VMs. A VM that says nothing for 20 s loses its run to another.
- New results replace those of older code. Repeats are averaged.
- 24 more flights stay hidden from whoever optimises. The queue mixes them in from a private folder.
- A place in [`places.json`](../content/places.json) without `lat` and `lon` gets a spot by rule. Add them, and its flights go there.

## Speed on shared hosts

A VM with 16 cores often gets half of them or less: other VMs share the host. The same run took from 1 to 5 times as long. So the player counts the clock cycles that the engine really got, and `fps` is what 16 cores at 3.83 GHz, the clock of a quiet host, would give. `raw_fps` is by the wall clock.

| 100 runs on 40 VMs, 30 December 2026 | Spread of one run | Busy host against quiet host |
| --- | --- | --- |
| By the wall clock | 54% | 0.31 |
| By the cycles it got | 13% | 0.78 |

So the mean of 10 runs is within about 4%. What is left comes from neighbours on the same physical cores.
