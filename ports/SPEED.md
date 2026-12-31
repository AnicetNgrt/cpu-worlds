# The fastest version in each language

The translated renderer in Odin, Rattle and Blood, and the C++ source as FTLC compiles it, are the start. For each language one agent makes the latest game as fast as that language can be, with the same pictures. The hot parts are written by hand, everything else stays translated, so that new game code comes in by itself.

## How

1. **Read first:** the language's own guide to performance and its standard library, from the version in `install.sh`. Note what matters in the language's README, in a few lines.
2. **Measure where the time goes,** on whole flights of different kinds: near towns by day and night, nature, sea, space. Sort by pass, not by function: the profile is flat, no function takes over 7%.
3. **Biggest cost first, whole passes at a time.** What C++ needs, measured by the engine on 30 December 2026:
   - nature: haze and clouds 16% on the ground up to 60% from the air, ground 13 to 47%, plants 3 to 42%
   - towns: the first surface that a ray meets 8 to 24%, thin layers 5 to 37%, light of the sky on walls 5 to 18%, discs of the sun 4 to 21%, material 4 to 12%, plants 7 to 17%, lamps 5 to 8%
   - memory calls to the system 6 to 15% before they were repaired
4. **In the style that is best in this language:** data laid out for the way it is read (an array for each field, hot and cold apart, small indices in place of pointers), work in batches of the processor's full vector width, no allocation while drawing, few branches, blocks that fit the caches, each thing computed once and not once per pixel.
5. A pass that is only written again line by line gains little. Change what work is done and in which order, not the result.

## Rules

- **Pictures:** against C++ of the same commit, on every flight that is ready: at most 2% of the pixels differ, each colour by at most 2 of 255, no group of more than 4, at most 5% of any 32 x 32 block. Look at worst pictures at full size too.
- Not allowed: fewer pixels, parts of older pictures, results kept from one run to the next that a first run would not have, anything that knows a flight or a place by name, C or C++ in the hot path. A shortcut that only the benchmark would notice is a mistake.
- The same input gives the same picture, whatever the number of threads and the order of the work.
- **Speed** counts beside C++ on the same VM, before and after in turn, at least three times each, with the instructions (`perf stat`) next to the seconds. Hosts are shared, so seconds of different minutes cannot be compared.
- A gain goes to `main` and into the benchmark within the hour. Small and finished before large and open.
- What also makes the C++ version faster goes to the engine at once, so that players get it.
- Drop a direction that has not moved its number in 2 hours. Write in one line what it was, so that no other language tries it again.

## Parts written by hand

They lie in `ports/LANGUAGE/by-hand/`. `parts.tsv` names for each one the C++ function that it stands for and a hash of that function with everything it calls, taken from the translated stream (for FTLC from the C++ source). The build compares: if the hash is the same, the hand-written part is linked in place of the translated one. If the game's code has changed, the translated function is used, and the build says `STALE` with the name, until someone has looked at the change. So a new version of the game is never wrong because of an old hand-written part. The last line of the build says how many are missing. New options of the C++ compiler do the same to parts whose C++ did not change: then compare the two texts of the stream, and take the new hash if only the spelling differs.
