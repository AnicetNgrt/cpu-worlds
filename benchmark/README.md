# Benchmark

The renderer that players get, timed on recorded flights, in C++, FTLC, Odin, Rattle and Blood.

Nobody hands anything in. `benchmark/run keep` does all of this by itself, see [`contracts/release.md`](../contracts/release.md):

1. **Check.** Deployment asks for a version of the game with a file on the builder VM. Its C++ is built at once on a build VM that does nothing else, and every flight is flown once, ahead of all other work: 30 times three pictures. A flight that ends the player on two VMs makes the answer no at once, and so do two crashes on two VMs in whatever flights. A single crash that does not come back stands in `once`. Lines such as `lookout-ark 50` in the file fly a flight 50 more times. A VM that goes away or cannot read its disk does not, and a fault of `worker.py` does not: those flights are flown again. 125 VMs fly it, because its 250 flights take 22,000 seconds and getting towns ready up to 140. 25 of them do nothing but checks: the quietest model, one on each host, kept until 90 minutes after the last check was asked for. The other 100 are the best of those that do runs. They fetch the changed maps while the C++ is built, and take no new run in the last minute before it is expected. A VM keeps its towns from check to check if they still need it.
2. **Round.** The runs belong to the version that players have. When they have had one with other drawing code for a minute the round changes to it. While players have the old game the round is on the newest version that passed.
3. **Languages.** Each is built from `ports/` of main for the newest version that has passed its check, and joins the round when players have it. A version without a check of its own that draws with the same code as a checked one flies under the name of that one. A newer program joins a running round only when fewer than 300 of its runs are left, because its own runs start again; those that are ready then join together. It joins at once if its bytes are the same, if the one that flies draws most flights wrong, or if `BENCH_BROKEN="LANGUAGE=COMMIT"` in the private env names the commit of `ports/LANGUAGE` that flies as wrong. A language that is named there rests until its next commit. If it does not build, its last scores stay, the page's data name it in `behind`, and the error is in `build-errors/LANGUAGE.txt` in the private folder. A new `ports/LANGUAGE` on main makes only this language's runs new. The first run of each flight is the check of a language: if its pictures are right the other nine follow, else the page's data say how far they are off.
4. **Order.** Run 1 of every flight in C++ and every language that is ready, then run 2, up to 10. Films last. A VM goes up to two runs ahead before it changes to other towns, which takes minutes.

`run keep` is the launchd agent `cpu-worlds.benchmark` on the laptop, in a worktree of its own that follows main, and writes to `benchmark.log` in the private folder. While the laptop sleeps the VMs go on with what is queued. Each counts the time without work itself and switches off after 15 minutes, those that wait for checks after 90, and in any case 3 hours after its start. No VM is replaced, no VM beside the game is taken away, no check begins or is answered, and the round does not follow the game. It could run on a VM if that VM had a copy of the repository. Only starting, listing and deleting VMs needs Boat's login. That part would have to stay on the laptop, or the VM would have to be trusted with the whole account.

| File | What |
| --- | --- |
| `run` | Builds and queues checks, rounds and languages, starts VMs and replaces lost ones |
| `line.py`, `line.service` | The queue: hands out runs, keeps numbers and videos, serves the page. Listens on its own VM only. Workers come in through Boat's private HTTPS link |
| `test.py` | Tries the rules of `run` and `line.py` without a VM: when a language is built and joins, how checks share the VMs, which VMs go back. Seconds |
| `worker.py` | Runs on every benchmark VM. Takes runs until none are left, then switches the VM off. It says every 5 seconds that it lives, also while it only reads its disk |
| `build.py` | Links the game's own objects with `player.cpp` instead of the worker's network side |
| `share.py` | The build VMs of the languages compile for a check too, beside what they build themselves. The list of missing objects and the finished ones lie on the queue's VM, and the program is the same to the byte. VMs in `BENCH_HELPERS` do nothing else and reach nobody: the VM that links gives them the source and each object to make, and takes what they made |
| `player.cpp` | Gets the renderer ready once, then flies flight after flight |
| `flights/` | Makes the cameras of the flights, see [below](#how-the-flights-are-made) |

The camera of each flight and 31 seconds of recorded weather, sea, trains and people lie on the queue's VM and in the VM image, not here.

## How the flights are made

`flights/record.mjs ROUTES.json OUT` flies routes with the game's own travel and controls and writes one camera for each picture, 24 a second. It only does what a player can do: press keys, move the mouse, turn the zoom, pick from the menu. It needs the gateway's data files and `land.node` of the same version, 4.4 GB for each `--jobs`, and a few seconds for each flight.

| Routes | What |
| --- | --- |
| `views.py`, `flights/views.json` | Not flights but the few single views that once ended the program or hung it, each with its reason. `views.py PROGRAM DATA` draws them with a finished program and says of each: drawn, refused, crashed, or not back in time. Those without numbers must be refused, all others drawn. `views.py --track FILE` writes them as one track for a player that runs already (`TRACK each`); the queue's checks fly the tracks in `~/bench/views` that way |
| `flights/travel.json` | 25 flights that travel on purpose: trips between towns and worlds, dives from space, low passes, one by night, long looks through the binoculars and then the trip |
| `flights/worlds.json` | Worlds from space, rings, coasts, open ground, and one flight of five minutes |
| `flights/places.json` | 189 flights at one place. Each begins with an older recording there, `from.flight` in the folder of `--recordings`, and goes on by a rule: round the place, towards it, then back and up until all of it is in view |
| [flights/motion.json](flights/motion.json) | 50 fixed camera paths at 50 locations across five worlds. Half look at structures and half at natural scenes. See [Motion](#motion) |

Three more flights of five minutes are older recordings and have no route.

- A route is `from` (a town, a height over one, a menu entry or a recording), `do` (steps with `keys`, `look`, `zoom`, `go`) and `sun`, the degrees over the horizon that the light may have. `title` is what the page shows.
- The recorder names as a fault: under the ground or through a wall, standing still for more than 1.5 s, turning faster than 120 degrees a second, dark on arrival, steps that were not reached. A flight with a fault is not used.
- **The recorded files are what counts.** The trip planner depends on its timing, so a second recording can differ a little. The files lie on the queue's VM, the older ones too.
- **New land can lie over old flights.** `record.mjs --check FOLDER` names the flights that are under the land of now, or that stay in the leaves of a tree for a second. Run it for every version that changes the land or the trees, with `--game` for the folder `game` of that version. It takes about a minute and draws nothing. On 31 December it found 11 of the 250 older ones.
- Look at the pictures of a new flight before it goes in. No number says that a wall fills the view.

## Motion

These tracks prescribe the camera at each instant. The 25 zooms look in from a distance at 13 structures and 12 places on Pelagos. Magnification increases at a constant logarithmic rate for five seconds and returns in five. The other 25 keep the eye still, turn 180° in five seconds and then turn back in five. Both change direction immediately at the midpoint.

Generate them on a VM with the gateway's maps and compiled modules. Use an empty output folder separate from the active queue. The default reference time is world second 720. Each location picks the nearest hour with its requested sunlight.

```sh
node benchmark/flights/motion.mjs "$TRACKS" --game "$GAME"
node benchmark/flights/motion-test.mjs "$GAME"
node benchmark/flights/record.mjs --check "$TRACKS" --game "$GAME"
```

In the recipe, `camera` holds the four fields after the place in [views.mjs](../game/draw/views.mjs). An optional `raise` adds metres along the local vertical. The four zoom fields give the range in metres, peak magnification, tilt from vertical in degrees (zero keeps the original sightline) and the target distance along the original view in metres.

Each `turn-*` or `zoom-*` file contains eight lead cameras followed by 240 timed positions at 24 Hz, all at 1920 × 1080. The last lead camera is time zero. Measured positions 120 and 240 are the reversal and return. The test checks geometry at 60 Hz and every recorded camera. It also checks the names and durations on the benchmark page.

Use the ordinary 30-picture sample for comparisons with the other flights. Pass `TRACK 240` to the player to exercise a whole sequence. The player's per-picture costs help locate expensive views. For stutters measure the full ten-second window in the browser, including delays to the first movement and after the last new picture. Count each newly shown input once. Keep the time until a picture from the return leg arrives, including cases where it never arrives in the window.

### Measuring stutters

Save one JSON object per route and player, or an array of them. Use the same monotonic browser clock in milliseconds for `start`, send times and display times. The fields are

- `id` from the motion recipe and `start` when movement begins
- `inputs` in order, each `[sequence, routeTime, sentAt]`. Include 0, 5000 and 10000. Use increasing sequence numbers, including for any earlier warm-up inputs at route time zero.
- `shown` in presentation order, each `[sequence, shownAt, repeat]`. Set `repeat` for a reused picture. Keep recording through the final hold.
- Optional `driverLag`, the maximum input delay including skipped ticks.

```sh
node benchmark/flights/score-motion-test.mjs
node benchmark/flights/score-motion.mjs run1.json run2.json
```

The report pools the actual gaps for all routes and for each movement type. A fully frozen route contributes one 10,000 ms gap. `excessFraction` counts only the part of each gap beyond 250 ms, divided by total motion time. `missedLegs` counts runs missing either direction. `lateDrivers` counts runs where input fell behind by over 50 ms. Keep these visible when deciding whether to repeat a measurement.

`ageMs` measures input age when a new picture arrives. `onScreenAgeMs` measures the age of the picture visible at a random instant. Its clock starts at zero when motion begins and resets to the incoming picture's input age each time the display advances. During a freeze it keeps counting. `overOneSecondFraction` gives the fraction of time the visible input was over a second old.

## What a language must bring

`ports/<language>/build.sh OUT` puts a program `player` and the settings `worker.json` into OUT. The program behaves like `player.cpp`:

- `player WORLD` starts with the settings of `worker.json` as its environment. `PERI_CIV_PLACES` names the list of towns to get ready. The queue shortens that list to the towns of the flight's worlds, so nothing may count on a town that is not in it.
- Its threads get 32 MB of stack, as the game's worker does. `worker.py` sets that, for all languages alike.
- When it is ready it writes a line with `PLAYER ready` to its error output. A VM holds up to three players, C++ and two other languages, and only one of them draws or gets ready at a time.
- It then reads flights from its input, one per line, and answers each with one line of JSON. It lives until its input ends. Lines that do not start with `{"pictures"` or `{"error"` are skipped.
- `TRACK 30 FILE` times 30 pictures, spread over the flight, with 2 untimed ones before each, and afterwards writes the 30 into FILE: three bytes for each pixel, one picture after the other. `TRACK 0-120 FILE.mp4` draws those pictures of the flight into a film and times nothing.
- Nothing of one flight may change the pictures of the next.
- In C++ a picture that takes over 180 s ends the program with SIGALRM and the stacks of all its threads. A program that hangs is so found like one that crashes.
- The answer has `pictures`, `size` (width and height), `ready_s`, `drawing_s` (all pictures, also the untimed), `stolen_s` (what the host took from the cores meanwhile), `fps`, `raw_fps`, `cpu_s`, `cycles` and `instructions` (per picture) and `marks`, a hash of each timed picture. `player.cpp` says how each is made. Measure the same way.
- `worker.py` adds `peak_mb`, the most memory of the program in this flight with the pages of the maps that it reads, and `own_mb`, what it holds without them at the end. If a program ends in a flight, the error says who ended it: itself, the system for lack of memory, or `worker.py` and why.

## Rules

- The round and a check fly the same: each flight from its first picture to its last. A flight is known by the SHA-256 of what is flown: one that changes is flown again, the others are not, and `totals` never has both forms in it.
- 30 of a flight's pictures are timed, spread evenly. Two untimed pictures come before each, because the renderer keeps work from one picture to the next. 10 groups of 3 would need a third less drawing but gave 4.0 and 4.4 pictures per second where all 720 gave 4.7 and 5.4: ten places are too few.
- A VM flies one flight in C++ and in the other languages that it holds, one after the other, in random order. The speed of another language is the C++ speed of that flight times the mean ratio of such pairs. C++ runs that are only there for a pair add to the C++ mean.
- A round belongs to one state of the code. A flight's old speed stays in each language until the new round has one. `totals` compares only flights where all languages have a speed with the same C++ program, and never two versions.
- A run belongs to the C++ program, its language's program and the flight. If none of them changed, it is never done again. New drawing code makes everything run again.
- A flight's right pictures are those that most of its C++ runs draw, of equals the first. All models of processors draw the same, to the last bit, when nothing goes wrong. A C++ run that draws others sends them along, packed without loss. If they become the right ones, all runs of the flight are judged again. What another language did against the old ones is flown again and is not a wrong run.
- All runs of a flight have exactly the same towns ready: those of the worlds that its camera visits. One town more can change a few pixels: far lights of towns on other worlds are missing from the benchmark's pictures, 1 to 60 pixels in 64 of 250 flights, in all languages alike. Getting towns ready takes minutes, so a VM stays with the flights of its towns until none waits, and then goes where most work waits for each VM.
- A picture is right when, against the right one, at most 2% of its pixels differ at all, each colour by at most 2 of 255, no more than 4 changed pixels touch each other, also at the corners, and in no square of 32 x 32 pixels, wherever it lies, more than 5% differ. The four numbers of every picture stay with every run, `off`, also with those that did not count.
- A run with one wrong picture is a wrong run. It never counts for the speed, stays written down and is flown again. A flight has a speed in a language when at least two of its runs there are right and at most one in ten is wrong, or one while there are fewer than ten. The rule is the same for every language. Without C++ no language has a speed there. `unsteady` names those flights.
- Of a C++ run with one or two wrong pictures, against those of at least two other VMs, everything is kept for the search for the cause: its pictures and the right ones, its player's whole log, the flights that the same process flew before, its VM, processor and host. The last 20 lie in `odd/` on the queue's VM. About 7 in 92,000 runs are such.
- No run is taken again more than twice, or four times when only its VMs ended. Then it stays failed, and the page's data say why.
- A VM draws only with the maps that `game/data.json` names. `run` brings new ones from the builder to the queue's VM and into the VM image, and a VM compares all of them with their SHA-256 while its first players get ready, before they draw, and fetches what differs. A new VM's disk comes over the network when it is read, so this also brings the maps. The program itself does not start without all of them.
- A VM works for 6 seconds on all cores before its first job, and again after each run that its host spoilt. It goes back and another one comes if its host gives it less than 90% of them, if it is new and four of ours are there already, or if the host spoilt three runs and 20% of all in the last 6 hours and gives less than 95% now. A new one goes at once. Of the others those with the least go first, and 95% of the wanted VMs always stay at work, so 20 of 400 are on their way at most. While fewer than one in four new places have 90%, 80% is enough. While so few have 80%, nobody goes. In 4 hours hosts below 80% spoilt 29 of 100 runs, those below 90% 7 and the others 2. A VM that lost much time early lost much later too (correlation 0.85).
- **A new VM with an older processor goes back at once**, unless fewer than one in four new ones have AMD's Zen 5 (family 26). The others, mostly Zen 4, need 1.26 to 1.77 times the time for a job. On 2 January they were 10% of the new VMs and 20% of those at work. They stay while fewer than 95% of the wanted VMs are at work, so about 1% of the runs still come from them. Measured against the newer ones alone, for the same flight, language and program: 51,588 runs of the morning took 6.8% more time because of them, and 9,227 runs of the round after the change 0.7%. So the same VMs fly 6% more runs in an hour. This moved the numbers, and not because of the code: the pictures per second rose by 2 to 3%, and beside C++ in the same job Rattle fell by 0.3%, Blood and Odin by 0.1%, and FTLC rose by 0.3%, because Rattle was 3 to 5% faster on the older ones and FTLC 2 to 4% slower. `processors` in the page's data says how many runs of the round were flown on which, and when the last one on an older processor came.
- Older processors leave the flights of a check to the others, and take one only when nobody else has for 20 seconds: a check waits for its slowest flight.
- A VM whose host took 8% or more of its cores in a run of the last 30 minutes leaves the last 60 flights of a check to others in the same way, and those with more than 8 towns. About 3 in 10 VMs are on such a host. The flights with most towns go first to VMs that lost under 1%.
- The benchmark never shares a host with the live game. `run keep` looks every 15 seconds where all VMs of the account stand, by the first half of their address, and deletes each of its own that stands beside one of the game's or of others who must not be disturbed, also when that one comes later. Their names are in the private `env`. The run goes back to the queue at once and this does not count as a try. When most new VMs come to such hosts it asks for only 10 at a time: the hosts free of the game are the true limit.
- A new `line.py` or `worker.py` on main goes to 5 VMs first, new ones among them. The new queue runs beside the old one, which hands on to it what these VMs say. All others go on as before. After 5 good runs of 4 VMs, one of them new, all get it. If that does not come in 20 minutes the old ones stay and `run` says so in its log. They fly the round also while a check flies, but get no flight of it, and the step to all VMs waits until no check flies. A VM changes its `worker.py` after its run.
- When the queue does not answer, or something else answers in its place, a VM asks again for 10 minutes before it switches off. No run counts as lost while no VM at all can be heard.
- A VM takes no work and says why if its C library is not that of the VM that built the C++ program, or if its processor lacks FMA or AVX2: then the last bit of sin, exp and others differs. The same holds for a VM that builds. With both, Zen 4, Zen 5 and Intel's Ice Lake give the same bits for 28 functions over a million inputs each, in float and double.
- A VM that ends itself says why before it does, and `run` writes the reasons of the last 10 minutes into its log. `silent` there is a VM that said nothing for 60 s.
- The queue never deletes the pictures of the round, of the last two versions that players had, and of the last four that were checked. Pictures of other versions, and of flights that are no longer flown, go each time a program joins the round. `BENCH_WHOLE="VERSION ..."` in the private env names versions of which everything stays, also after 20 newer checks.
- `player.cpp` belongs to every language. Before it changes, compile it once in each one that is in the round.
- When the program crashes, `player.cpp` writes the stack of the thread that died and those of all others, and the queue puts the names of the functions in. They stay with the run, in `unused`.
- A VM on which the program crashed in two flights that went well elsewhere is broken: it gets no more work, and what it brought in the last hour is flown again. Its crashes stay written down and count in a check.
- Every hour a copy of `queue.db` goes to the build VM for checks. The last 24 stay there.
- When 20 runs in a row fail, the queue hands out nothing more until new runs are queued. Flights that die in a check do not count for this.
- A VM whose disk gives errors ends at once. One whose first two jobs both fail gets no more work, and that was no try of its runs. What crashes on a VM that never did a run well counts in a check only when that flight crashes on four of them.
- When the system ends a program for lack of memory while another one is there, the whole job flies once more, each run alone, C++ too: what is compared for its speed has to fly in the same way.
- New maps come with the VM image. A VM fetches only what is missing there, each map once and two at a time. One above 50 MB never comes as it is over the queue's link: VMs give it to each other packed, and the queue packs it if no list names a patch for it. On 31 December 180 VMs that each fetched one of 3.8 GB whole got 1 MB/s and never flew. Else two files at once: when 380 VMs fetched 1.3 GB each with 32 connections, the queue's link gave 8 MB/s in place of 190.
- Programs and new maps go from VM to VM. The queue says who has a file, each gives it to two others at a time, so those that have it double with every copy. It goes over the ssh that every VM has anyway, with a key that opens nothing but this folder and that only the queue gives out, through its private link. Whoever gets a file checks its SHA-256. New maps come packed, or as a patch against the one before.
- Among the flights of its towns a VM takes the lowest runs first, and of those the flights that it has not flown. A VM that says nothing for 60 s loses its run to another.
- New results replace those of older code. Repeats are averaged. No run is dropped for its speed. One whose host took more than a quarter of the cores is taken again, but the third counts as it is. The page says how many were.
- Pieces of 180 pictures, drawn by different VMs, make one video per flight and language. They are not timed.

## Speed on shared hosts

A VM with 16 cores often gets half of them or less: other VMs share the host. So the player counts the clock cycles that the renderer really got, and `fps` is what 16 cores at 3.83 GHz, the clock of a quiet host, would give. `raw_fps` is by the wall clock.

This takes out about half of the loss. In 149 C++ runs on 16 flights, compared with runs of the same flight on hosts that took less than 2%:

| The host took | `fps` | `raw_fps` |
| --- | --- | --- |
| 2 to 5% | 0.85 | 0.77 |
| 5 to 10% | 0.88 | 0.81 |
| 10 to 25% | 0.83 | 0.68 |
| over 25% | 0.81 | 0.51 |

Quiet runs of one flight still differ by 13% (one standard deviation). That is why languages are compared in pairs on one VM.

## Rare blots, cause found for the towns only

C++ drew 7 wrong spots in 92,250 runs until 2 January 2027, each in one picture and gone when drawn again. All were in flights with the 22 towns of Pelagos, and 6 of the 9 seen in any language were in picture 1, 29 or 30. So that nobody looks there again:

- **Found:** those in the flights over the lava bridge were the faces of people: a stored face did not know everything it was made from, so the first to ask decided. Repaired on 2 January.
- **Not it, by the queue's records:** one bad host or processor, the flight before, high memory, the resting eye, late records of weather, ice or sea.
- **Not it, by test, pictures equal:** town memory moved to disk every second (4 flights, 120 pictures), new memory filled with 0, 63 or 255 and the stack with 254 (one flight, 3 pictures), the shadow pages full of junk, helpers handed out at random (7 flights, 91 pictures each), kept shade (240,000) and stone columns (20,000) worked out again.
- **Read and found sound, so less sure:** the stores and keys of plants, grass, trees, ground rows, stones, snow, craters, rivers, lakes, coast, ice, clouds and their shadows, lamps, light of sky and planets.
- **The one kept whole**, drift-watershed-forest picture 3: 28 pixels on eight tufts of grass, up to 16 of 255. Equal pictures with one town came from tiles in reverse and in three random orders, one or two threads, pieces of 8 rows, 1,750 small pictures with 48 threads on 16 cores, and 30 pictures with every row of plants surveyed again. Not tried in these ways: all 22 towns loaded.

## The page

The queue serves the files of `page/` at `/page/`, with `data.json` and `videos/` beside them. The dashboard passes `/compiler-race/` on to it.

| Field of `data.json` | What |
| --- | --- |
| `flights[]` | `id`, `fps` `{language: speed}`, `unsure` `{language: ± percent, from 2 runs on}`, `runs` `{language: [done, wanted]}`, `first` (speed of the first C++ on this flight), `video` `{language: file in videos/}` |
| `totals` | `{language: [speed, ± percent]}` over the `shared` flights that all languages with a result have flown |
| `done`, `runs`, `rate`, `running`, `vms` | Runs done, runs wanted, runs per minute over the last 10 minutes, runs being drawn, VMs heard in the last 60 s |
| `flights[].code` | `{language: the C++ program that this speed belongs to}`. Two speeds may only be compared if it is the same |
| `behind` | Languages that are not built for this round's version. Their scores are of an older one |
| `flights[].why` | `{language: why it has no speed}` |
| `repeated` | Runs done again because the host took too much, and C++ runs that only served a pair |
| `left_s` | Seconds until all is done with the VMs that are there |
| `round` | `commit`, `committed`, `began`: the code of these runs |
| `alarm` | What is wrong with the benchmark itself, for example that too few VMs work. Empty when nothing is |
| `unsteady` | Flights that C++ draws wrong in more than one of ten runs |
| `flights[].wrong` | `{language: runs with wrong pictures}`, where there are any |
| `known`, `timed`, `drawing` | Flights there are, pictures timed per run, up to 3 runs being drawn |
