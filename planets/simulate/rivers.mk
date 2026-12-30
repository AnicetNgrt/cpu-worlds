# Whole-planet rivers: make rivers, then build/rivers <data> <planet> <level> and build/rivers-check <data> <planet> <level>
RIVERS = simulate/rivers.cpp simulate/rivers.hpp simulate/river_rules.hpp state/world.hpp state/sphere.hpp
.PHONY: rivers
rivers: $(OUT)/rivers $(OUT)/rivers-check
$(OUT)/rivers: simulate/rivers.main.cpp $(RIVERS); mkdir -p $(OUT) && $(CXX) $(FLAGS) simulate/rivers.main.cpp simulate/rivers.cpp -o $@
$(OUT)/rivers-check: simulate/rivers.check.cpp $(RIVERS); mkdir -p $(OUT) && $(CXX) $(FLAGS) simulate/rivers.check.cpp -o $@
$(OUT)/valleys: simulate/valleys.main.cpp $(RIVERS) refine/refine.cpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) simulate/valleys.main.cpp simulate/rivers.cpp refine/refine.cpp -o $@
