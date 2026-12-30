.PHONY: climate
climate: $(OUT)/climate
$(OUT)/climate: simulate/climate.cpp simulate/climate.hpp simulate/climate_flow.hpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) -DCLIMATE_MAIN $< -o $@
