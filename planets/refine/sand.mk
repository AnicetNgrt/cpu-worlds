.PHONY: sand
sand: $(OUT)/sand
$(OUT)/sand: check/sand.cpp refine/sand.cpp refine/sand.hpp state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) check/sand.cpp refine/sand.cpp -o $@
