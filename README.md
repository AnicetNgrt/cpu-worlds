# CPU Worlds

A multiplayer space game drawn entirely on CPUs. Many cloud VMs draw each 1080p picture together and stream it to a browser. No GPU anywhere.

You can fly from outer space down to 30 cm above the ground on five planets: Pelagos, Aurelia, Cinder, Vesper and Glacia.

The live game is improved in place, part by part. There is one game, and every change goes into it.

## Where things are

| Folder | What | Owner |
| --- | --- | --- |
| [`game/`](game/README.md) | The live game: page, gateway, worker, places, and the renderer in `game/scene` that draws the picture | All three, each its part |
| [`planets/`](planets/README.md) | Simulates the planets and everything natural on them | Planets |
| [`platform/`](platform/README.md) | Live game around the engine: controls, video stream, web page, deployment, gallery | Platform |
| [`benchmark/`](benchmark/README.md), [`ports/`](ports/README.md) | The same game core in C++, Odin, FTLC, Rattle and Blood, timed on the same flights | Platform |
| [`content/`](content/README.md) | Places and cities | Platform |
| [`contracts/`](contracts/README.md) | How the three parts talk to each other | Shared |
| [`docs/`](docs/RESOURCES.md) | Goals, numbers, reference material | Shared |
| [`tools/`](tools/README.md) | Checks, landing changes, test flights | Shared |

Read [the goals](docs/GOALS.md) and [how we work](AGENTS.md) first.

## Start

```sh
tools/setup     # once per copy: turns on the safety checks
tools/check     # quick checks, no compiler needed
```

`tools/setup` needs Git, Python 3 and [gitleaks](https://github.com/gitleaks/gitleaks) (`brew install gitleaks`).
