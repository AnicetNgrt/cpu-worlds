# Data files for the live game

These programs make the files that the live game reads. The files stay on VMs; `tools/data` carries one to the game.

## New land: squares

`square.sh` makes a square of land, some 130 km wide, in which rivers and slopes have worked for 20 million years.
Shapes wider than 15 km stay, everything finer is new: valleys that join, ridges, basins, beds of hard and soft rock.

1. `heights` asks the game itself for its ground, with an empty square there, and where lakes stand.
2. `squares grow` runs the rivers and slopes (`../refine/region.cpp`), from 256 m cells down to the last.
3. It stores the difference to the old ground in the game's own form (`game/scene/render/ranges.hpp`, kind 3).
   The difference fades to nothing over 8 km at the edge and over 4 km at a lake.

A square must not touch a place: `heights pick` tells how far the next one is.
`heights points` before and after shows whether ground stayed the same to the bit, `heights rays` whether rays and feet agree.
