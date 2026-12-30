# Release, draft 2

Owner: platform. A landing on `main` goes live on the user's link by itself. This is what everyone who edits `game/` keeps to.

- **The page** is the folder `game/page`, and `server/page.mjs` and `server/shell.mjs`, which answer the browser. It goes live without the gateway, in seconds, so a new page must work with the gateway that is running. When both must change, land the gateway first.
- `server/page.mjs` and `server/shell.mjs` import nothing else from the game.
- A page that is open stays as it is until it is loaded again, or until the version of the game changes and it renews itself.
- The page gives the test browser `window.perihelion`: `stats()` with `displayed`, `connected` and `metadataErrors`.
- A page does not go live if Chrome sees fewer than four pictures in 30 seconds or any error in it.
- **The gateway, the renderer and the simulation** do not go live by themselves yet. They will start beside the running version and take the players over.
- `game/build.py` must give the same files for the same source. Data files are not in the repository, `game/data.json` lists them.
- How it works, and where the record of every deployment is: [`platform/deploy`](../platform/deploy/README.md).
