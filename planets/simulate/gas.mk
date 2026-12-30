FAST = -ffast-math
.PHONY: aurelia rings gas_clouds clouds air
aurelia: $(OUT)/aurelia
rings: $(OUT)/rings
gas_clouds: $(OUT)/gas_clouds
clouds: $(OUT)/clouds
air: $(OUT)/air; $<
$(OUT)/aurelia: simulate/aurelia.cpp simulate/gas.cpp simulate/gas.hpp state/world.hpp state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) $(FAST) simulate/aurelia.cpp simulate/gas.cpp -o $@
$(OUT)/rings: simulate/rings.cpp simulate/rings.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
$(OUT)/gas_clouds: simulate/gas_clouds.cpp state/air.hpp state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) $(FAST) $< -o $@
$(OUT)/clouds: check/clouds.cpp state/air.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) $(FAST) $< -o $@
$(OUT)/air: check/air.cpp state/air.hpp state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
