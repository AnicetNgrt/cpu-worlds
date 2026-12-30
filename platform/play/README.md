# Play

The game itself: players, one clock, movement, places, fixed flights. A C++20 library without network code: [`game.h`](game.h).

## Where everything is

[`planets.json`](planets.json) is the only place with sizes, masses, spin and orbits. The engine reads it too, for the sun and for planets in the sky.

- Orbits are circles around the star or another planet. Time 0 is 1 January 2026, UTC. `phase_deg` is the angle on the orbit at time 0.
- Not in the file, because they follow from it: gravity = 4/3 · π · G · density · radius. A year = 2π · √(orbit³ / (G · mass in the middle)).
- `day_hours` is one turn against the stars. `"locked"` always shows the same face to what it circles.
- `top_m`: no ground is higher than this above the radius.
- A camera position is in the frame that turns with its planet: +Z north, +X at longitude 0. `Planets::frame` gives the turn, `Planets::sun` the direction of the sunlight.

[`places.json`](places.json): where players can go. The first is where new players start.

- `lat`, `lon`, `heading` (0 north, 90 east) and `pitch` in degrees, `height` in metres above the first thing met on the way down.
- `hour` instead of `lon`: wherever it is that time of day right now. For places in space, so that they are always lit.
- `go()` looks for the ground first, makes sure there is room, and only then moves the player. At 2.5 m or lower the player stands.

[`flights/`](flights): ten fixed flights of 30 seconds, used by the hourly test, the engine and the benchmark.

- `hour` is the time of day at the first key. It sets the game time, so the light is the same in every replay.
- A key has a time, a position like a place, and `heading` and `pitch`, or `at`: a spot (`lat`, `lon`, `height`) or a `planet` to look at. `zoom` goes from 1 to 1000.
- Heights are above the ground and fade to heights above the radius between 50 and 500 km. `Flight::settle` asks the engine for the ground once. The same world gives the same flight, bit for bit.
- `build/flight flights/<name>.json 24 [surface socket]` prints every camera as text, for programs in other languages. Without a socket the ground is a bare sphere.

## Moving

- **Every answer from the engine is an empty ball**: "the nearest surface is 40 m away" means 40 m of nothing around that spot. A player only ever moves inside such balls. Late or missing answers can stop it, never let it through.
- **Questions go ahead.** They ask about where the player will be when the answer arrives, up to 8 questions 60 times a second, and one every 0.1 s for a player who stands still.
- **Speed in flight** is about 1.5 times the distance to the nearest surface each second, 4 times that with the fast key. The same rule holds from 30 cm to other planets.
- **Up** turns towards the planet between 2 radii and 0.15 radii above it. Far out there is no up.
- **Changing planet** happens when another one is closer by a fifth. Position, speed and view are converted at the same moment.
- **On foot** the eye rests on a damped spring above the floor: 1.7 m, 0.35 m when crouching, 0.45 m in water. Steps up to 50 cm are walked, up to 1.4 m climbed. Steeper than 53 degrees slides.
- **Land key**: goes straight down to the ground and stands, from any height. Again, or holding up: flies.
- The camera is the player's state carried on to the exact moment of the picture, with every input so far. Nothing is smoothed over time to hide a delay.

## What the engine must do

- Leave movers with flag 1 (`CPUW_NOT_SOLID`) out of surface answers: those are players, and a player would bump into itself.
- Answer for the time in the question, which lies a few milliseconds ahead.
- Until the answers carry the speed of the surface, `play` guesses which mover it stands on: the smallest ball in `Mover::radius` around the spot.

## Test

`make -j4 test` on a VM. `build/rules` checks one promise after another. `build/test 1000000` does a million random dives, walks and wall runs in eight small worlds, with answers 0 to 50 ms late and 1% lost. `node tests/controls.mjs` checks the bytes of [`controls.mjs`](controls.mjs).
