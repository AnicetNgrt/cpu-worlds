# Runs on a VM: make sample check
CXX = g++
FLAGS = -std=c++20 -O3 -march=x86-64-v4 -ffp-contract=off -fno-math-errno -fno-trapping-math -Wall -Wextra -fopenmp
OUT ?= build
STATE = $(wildcard state/*.hpp state/*.def) refine/refine.hpp refine/craters.hpp simulate/impacts.hpp
.PHONY: sample check materials snow
sample: $(OUT)/sample; mkdir -p $(OUT)/tiles && $< $(OUT)/tiles
check: $(OUT)/tiles-check sample; $< $(OUT)/tiles
$(OUT)/sample: state/sample.cpp refine/refine.cpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) state/sample.cpp refine/refine.cpp -o $@
$(OUT)/pack: state/pack.cpp state/world.hpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) state/pack.cpp -o $@
$(OUT)/tiles-check: check/tiles.cpp refine/refine.cpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) check/tiles.cpp refine/refine.cpp -o $@
include materials/materials.mk
include check/check.mk
include refine/refine.mk
include refine/sand.mk
include simulate/coast.mk
include simulate/cinder.mk
snow: $(OUT)/snow-check sample; $< $(OUT)/tiles/pelagos-0-8-140-190.tile
$(OUT)/snow-check: check/snow.cpp refine/snow.hpp refine/refine.cpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) check/snow.cpp refine/refine.cpp -o $@
include plants/plants.mk
include simulate/gas.mk
include simulate/lava.mk
