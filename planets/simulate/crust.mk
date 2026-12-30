# Pelagos: 4 thousand million years of plates. crust <data> <level> [age in million years] [seed]
.PHONY: crust
crust: $(OUT)/crust
$(OUT)/crust: simulate/crust.cpp simulate/crust.mantle.cpp simulate/crust.layers.cpp simulate/crust.hpp simulate/crust.layers.hpp simulate/crust.break.hpp simulate/crust.mantle.hpp state/world.hpp state/sphere.hpp state/rocks.def; mkdir -p $(OUT) && $(CXX) $(FLAGS) -DCRUST_MAIN simulate/crust.cpp simulate/crust.mantle.cpp simulate/crust.layers.cpp -o $@
