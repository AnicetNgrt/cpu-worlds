# Runs on a VM: make sample check
CXX = g++
FLAGS = -std=c++20 -O3 -march=x86-64-v4 -fwrapv -ffp-contract=off -fno-math-errno -fno-trapping-math -Wall -Wextra -fopenmp
OUT ?= build
STATE = $(wildcard state/*.hpp state/*.def) $(wildcard refine/*.hpp) materials/vector.hpp simulate/impacts.hpp
WORLD = $(wildcard world/*.hpp) worlds.def $(STATE)
.PHONY: sample check materials
sample: $(OUT)/sample; mkdir -p $(OUT)/tiles && $< $(OUT)/tiles
check: $(OUT)/tiles-check sample; $< $(OUT)/tiles
$(OUT)/sample: state/sample.cpp refine/refine.cpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) state/sample.cpp refine/refine.cpp -o $@
$(OUT)/pack: state/pack.cpp state/world.hpp refine/streams.hpp refine/refine.cpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) state/pack.cpp refine/refine.cpp -o $@
$(OUT)/tiles-check: check/tiles.cpp refine/refine.cpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) check/tiles.cpp refine/refine.cpp -o $@
include materials/materials.mk
include check/check.mk
include refine/refine.mk
include refine/sand.mk
include simulate/coast.mk
include simulate/climate.mk
include simulate/rivers.mk
include simulate/pelagos.mk
include simulate/cinder.mk
include simulate/crust.mk
include plants/plants.mk
include simulate/gas.mk
include simulate/lava.mk
include live/live.mk
include simulate/ice.mk
include world/world.mk
