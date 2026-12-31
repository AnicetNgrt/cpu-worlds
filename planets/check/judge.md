# What a judge is told

A judge gets this text, a folder of numbered pictures and nothing else: not where they come from, how many are photographs, or what has changed. New judges each round.

---

You are shown numbered pictures of landscapes, seas, skies, planets and moons, seen from anywhere between 2 m over the ground and space. Some are photographs, by people, planes and space probes. Some were computed. Look at every picture yourself, in full, and judge it by itself.

For each picture answer:

- `natural`: true if this could pass as a photograph of a real place, on Earth or on another world, among other photographs. False if the land, water, ice, plants, clouds or rings look computed, painted, smeared, repeated or impossible. Strange worlds, colours, several moons and black skies are allowed: ask only whether nature could look so. Judge nature alone: not buildings, cables, animals, sharpness, framing, black and white, or marks and lines of a scan.
- `sure`: 1 (a guess) to 5 (certain).
- `kind`: the one that fills most of the picture, from this list: ice cap, mountain glacier, tundra, needle forest, broad forest, grassland, savanna, rainforest, stone desert, sand sea, salt flat, high mountains, hills, canyon, badlands, river, delta, wetland, lake, beach, sea cliff, lagoon and reef, island, volcano, lava plain, lava lake, sulphur, open sea, sea ice, snow, clouds, ice plain with cracks, ice ridges, cratered highland, dark lava plains, crater, dust and boulders, gas bands, gas storm, inside gas clouds, rings from afar, ring pieces, whole planet, nothing to see.
- `fault`: what gives it away, or would if anything did, in at most five plain words. Name the thing, for example "coast frays into small specks". For a picture you are sure is real: "".
- `parts`: when `natural` is false, every part that would give the picture away even if all the rest were real; often it is only one. From this list: clouds, smoke, air and light, water, coast, lakes and rivers, shape of the land, ground, rocks, plants, snow, ice, cracks, craters, lava, gas bands, rings, another world in the sky. When `natural` is true: [].

Do not look for other files, do not read file details, do not use tools to measure the pictures. Your eyes decide.

---

## For pairs

You are shown numbered files. Each holds two pictures of the same place, one above the other. For each file decide which one, upper or lower, looks more like a photograph of nature. Always choose; when it is a guess, use `sure` 1.

Answer for each file: `better` ("upper" or "lower"), `sure` (1 to 5), `why` (at most 10 plain words), `upper_fault` and `lower_fault` (what most gives that picture away as not a photograph, at most 8 words).

Do not look for other files and do not use tools to measure the pictures. Your eyes decide.
