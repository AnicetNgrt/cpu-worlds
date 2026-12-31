.PHONY: sand
sand: $(OUT)/sand
$(OUT)/sand: check/sand.cpp refine/sand.cpp refine/sand.hpp state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) check/sand.cpp refine/sand.cpp -o $@
# Sand of a whole planet: make wind, then build/wind <data> pelagos|earth <level>
.PHONY: wind
wind: $(OUT)/wind
$(OUT)/wind: simulate/wind.cpp simulate/wind.hpp refine/sand.cpp refine/sand.hpp state/world.hpp state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) -DWIND_MAIN simulate/wind.cpp refine/sand.cpp -o $@
# Sand and dunes on one square of land: build/dunes <years> <latitude> <longitude> <cells> <cell in m> <folder> [the same five for a wider square]
.PHONY: dunes
dunes: $(OUT)/dunes
$(OUT)/dunes: simulate/dunes.cpp refine/sand.cpp refine/sand.hpp state/tile.hpp state/layers.def state/sphere.hpp live/squares.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) simulate/dunes.cpp refine/sand.cpp -o $@
# Every kind of dunes on a bed of its own: build/dune_kinds <out folder>, two minutes on 16 cores. Then build/live_dunes lays them out on the live land
$(OUT)/dune_kinds: simulate/dune_kinds.cpp refine/sand.cpp refine/sand.hpp state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) simulate/dune_kinds.cpp refine/sand.cpp -o $@
