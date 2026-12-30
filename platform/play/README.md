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
- **Questions go ahead.** They ask about where the player will be when the answer arrives, up to 12 questions 60 times a second, and one every 0.1 s for a player who stands still.
- **Speed in flight** is about 1.5 times the distance to the nearest surface each second, 4 times that with the fast key. The same rule holds from 30 cm to other planets.
- **Up** turns towards the planet between 2 radii and 0.15 radii above it. Far out there is no up.
- **Changing planet** happens when another one is closer by a fifth. Position, speed and view are converted at the same moment.
- **On foot** the eye rests on a damped spring above the floor: 1.7 m, 0.35 m when crouching. Steps up to 50 cm are walked, up to 1.4 m climbed. Steeper than 53 degrees slides.
- **Moving floors** carry and turn whoever stands on them, by the speed in the answers. Someone they squeeze is pushed out at 5 m/s at most, towards a spot known to be free.
- **In water** the player floats with the eye 15 cm above the surface. Holding down, or looking down and going ahead, dives. Buoyancy shrinks with depth: near the surface it lifts, at about 3 m it holds, below that the diver sinks slowly to the bed and walks there. Drag grows with the square of the speed. 1.8 m/s, or with the fast key faster the more room there is. Holding up swims back up. Only pressing up again at the surface flies.
- **Land key**: goes straight down to the ground and stands, or into the water, from any height. Again, or holding up: flies.
- The camera is the player's state carried on to the exact moment of the picture, with every input so far. Nothing is smoothed over time to hide a delay.

## What the engine must do

- Fill in `velocity` and `bed`, and leave out movers with `CPUW_NOT_SOLID`, as [`contracts/frame.h`](../../contracts/frame.h) says.
- Answer a question from under water with the nearest solid, never with the water's surface.
- Answer for the time in the question, which lies a few milliseconds ahead.

## Test

`make -j4 test` on a VM. `build/rules` checks one promise after another. `build/test 1000000` does a million random dives, walks, swims and wall runs in eight small worlds, with answers 0 to 50 ms late and 1% lost.
