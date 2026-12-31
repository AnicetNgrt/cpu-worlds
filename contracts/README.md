# Contracts

What one part gives another. These are first drafts, meant to be improved quickly by their owner.

| Contract | Owner | Used by |
| --- | --- | --- |
| [`planet-state.md`](planet-state.md): what the planet is at any spot and scale | Planets | Engine, platform |
| [`climate-fields.md`](climate-fields.md): warmth, rain, wind, snow and one moment of weather, as files with units | Planets | Planets, engine |
| [`weather-hours.md`](weather-hours.md): the fixed moment of weather in a version, and the hours that follow each other later | Planets | Planets, engine |
| [`ready-tiles.md`](ready-tiles.md): land and air worked out ahead by background VMs, draft | Planets and engine | Drawing VMs |
| [`town-seat.md`](town-seat.md): how each town stands in its land: heights, foundations, streets, and what it does to the ground, draft | Planets | Engine, platform |
| [`scene.md`](scene.md): cities, ships, moving things, lights | Engine | Platform |
| [`frame.md`](frame.md): camera in, finished picture out, and its cost | Engine | Platform |
| [`release.md`](release.md): how an area hands over what goes live | Platform | Everyone |
| [`metrics.md`](metrics.md): how we record speed | Platform | Everyone |

- Only the owner changes a contract. Others propose the change on `main` in one commit. The owner answers within the hour.
- Prefer adding to changing. A breaking change raises the version number and updates every user in the same landing.
- Every contract has one small sample and one check that reads it.
