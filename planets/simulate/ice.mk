# Snow and ice: make snow, make build/ice
.PHONY: snow
snow: $(OUT)/snow-check sample; $< $(OUT)/tiles/pelagos-0-8-140-190.tile
$(OUT)/snow-check: check/snow.cpp refine/snow.hpp refine/refine.cpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) check/snow.cpp refine/refine.cpp -o $@
$(OUT)/ice: simulate/ice.main.cpp simulate/ice.cpp simulate/ice.hpp refine/snow.hpp simulate/river_rules.hpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) simulate/ice.main.cpp simulate/ice.cpp -o $@
$(OUT)/glacia: simulate/glacia.cpp simulate/globe.hpp simulate/ice_plates.hpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) simulate/glacia.cpp -o $@
