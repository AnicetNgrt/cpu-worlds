# Drawing a quarter of the points

The idea: draw every fourth row of a picture, other rows in each picture. Move the real points of the last three pictures
to where they are now, by camera and distance. Where that is not good enough, draw those packets of 16 pixels as well.

**State, 30 December: stopped, for nature, towns and space.** Nothing of it is in the game. The code and all numbers are
on the local branch `t3/engine-twice-the-vms-twice-the-pictures`.

## Why it stopped

Instructions of the full drawing divided by all of the new way, preparation and rebuilder included, in space:

- 24 pictures a second: 1.57 by day and 1.69 by night in the middle of eleven views. 6 a second by day: 1.45.
- It helps least where pictures are dearest: Wheel city 1.18, Ark 1.28. Only Moon capital is dear and gains much, 2.02.
- **Looks:** what moves by itself goes wrong. Lights behind haze at the Ark turn into stripes. Stars at the ship in orbit
  flicker 1.5 times as much as in the full drawing.

Nature and towns, without the rebuilder: birch wood 1.57, lake shore 1.30, palms 1.48, square 1.62, gorge 1.40. Leaves
three metres from the eye turn into streaks and combs, because they grow faster than old points can fill.

## What must come first

1. **The first wall** is looked for in whole blocks of 8 x 8 pixels. The search has to leave out the points nobody wants,
   and keep what it found for the second packets. Today a quarter of the packets costs 39 to 61 % of a picture on the
   ground, and the second packets pay for the search again.
2. **The renderer has to tell how things move** by themselves: the sky with the clock, lights, people, trains, haze.

After that, plants and the charts for air, which are made again for every camera, are the next fixed cost.

## Learned

- A rebuilder in 16 lanes costs 0.09 to 0.24 G instructions a picture, next to nothing. A scalar one took 3.3 G.
- Many machines need no exchange: each keeps the points it drew itself, for one packet in a hundred more. What is new to
  a machine, it draws in full once: the first picture, a moved border, the picture after a lost one.
- Keep an old value where the new points around prove the old ones right. Pressed into the range of the rows around it,
  thin lines flicker seven times as much.
- Whether it pays must follow from measured cost: compare with a full picture every few seconds, take the cheaper way.
- No gain: a camera of half the size (its filters are too coarse), old points of six pictures, filling holes along edges,
  leaving out the second packets.
