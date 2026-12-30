.PHONY: sand
sand: $(OUT)/sand
$(OUT)/sand: check/sand.cpp refine/sand.cpp refine/sand.hpp state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) check/sand.cpp refine/sand.cpp -o $@
# Sand of a whole planet: make wind, then build/wind <data> pelagos|earth <level>
.PHONY: wind
wind: $(OUT)/wind
$(OUT)/wind: simulate/wind.cpp simulate/wind.hpp refine/sand.cpp refine/sand.hpp state/world.hpp state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) -DWIND_MAIN simulate/wind.cpp refine/sand.cpp -o $@
