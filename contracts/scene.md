# Scene, draft 0

Owner: engine. Everything that is not planet: cities, bridges, ships, trains, people, lamps.

- **Exchange format:** glTF 2.0 binary (`.glb`), metres, one file per object, origin at its own centre. Repeated parts are instances, never copies.
- **Materials:** base colour, roughness, metalness, emitted light in real units (cd/m²). Fine patterns are geometry or material parameters, not painted light or shadow.
- **Lamps:** position, colour, power in lumens, direction, and when they are on. Windows count as lamps.
- **Placement list:** object, planet, 64-bit position, rotation, id. Moving things add a path that is a function of game time, so every VM agrees.
- **Import step:** one offline tool turns this into the engine's own format, with all coarser levels built in. A coarser level keeps the total light and the average colour of what it replaces.
