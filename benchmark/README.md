# Benchmark

The live game's own core, timed on the same flights in C++, Odin, FTLC, Rattle and Blood.

- One command runs flight X in language Y. Free VMs take random jobs from one queue and send back only numbers and a small video.
- One benchmark, one graph, one grid. New results replace results of older code. Repeats of the same code are averaged.
- [`old-scenarios.json`](old-scenarios.json) lists the 254 flights of the previous benchmark. Use the ideas, not the format.
- Some flights stay hidden from whoever optimises. They are not in this repository.

Size check: 254 flights × 5 languages × 10 runs × 720 pictures × 2 CPU-seconds = 18.3 million CPU-seconds. 400 VMs with 16 cores need 48 minutes for that if they never wait.
