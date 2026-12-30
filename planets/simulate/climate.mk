.PHONY: climate
climate: $(OUT)/climate
$(OUT)/climate: simulate/climate.cpp simulate/climate.hpp simulate/climate_flow.hpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) -DCLIMATE_MAIN $< -o $@
.PHONY: sky
sky: $(OUT)/sky
$(OUT)/sky: simulate/clouds.cpp simulate/clouds.hpp simulate/climate.hpp state/air.hpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) -DCLOUDS_MAIN $< -o $@
