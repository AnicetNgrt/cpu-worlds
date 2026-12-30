.PHONY: coast
coast: $(OUT)/coast
$(OUT)/coast: simulate/coast.cpp simulate/coast.hpp refine/shore.hpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) -DCOAST_MAIN $< -o $@
.PHONY: water
water: $(OUT)/water; $<
$(OUT)/water: check/water.cpp materials/water.hpp materials/material.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
