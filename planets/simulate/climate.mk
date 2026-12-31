.PHONY: climate
climate: $(OUT)/climate
$(OUT)/climate: simulate/climate.cpp simulate/climate.hpp simulate/climate_flow.hpp $(WORLD); mkdir -p $(OUT) && $(CXX) $(FLAGS) -DCLIMATE_MAIN $< -o $@
.PHONY: sky
sky: $(OUT)/sky
$(OUT)/sky: simulate/clouds.cpp simulate/climate.cpp simulate/clouds.hpp simulate/climate.hpp simulate/climate_flow.hpp state/air.hpp $(WORLD); mkdir -p $(OUT) && $(CXX) $(FLAGS) -DCLOUDS_MAIN simulate/clouds.cpp simulate/climate.cpp -o $@
$(OUT)/snow_year: simulate/snow_year.cpp simulate/snow_year.hpp $(WORLD); mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
