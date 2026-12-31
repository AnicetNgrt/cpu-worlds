.PHONY: coast
coast: $(OUT)/coast
$(OUT)/coast: simulate/coast.cpp simulate/coast.hpp refine/shore.hpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) -DCOAST_MAIN $< -o $@
# The law of every shore: a part for the runner of the world
$(OUT)/coasts.o: simulate/coasts.cpp simulate/coasts.hpp simulate/coast.cpp simulate/coast.hpp world/piece.hpp world/facts.hpp worlds.def $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) -c $< -o $@
.PHONY: water
water: $(OUT)/water; $<
$(OUT)/water: check/water.cpp materials/water.hpp materials/material.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
