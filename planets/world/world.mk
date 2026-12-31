# The world machine: every law on every world, whole or in pieces. See world/README.md
.PHONY: world-check
world-check: $(OUT)/world_check; rm -rf $(OUT)/world-check && mkdir $(OUT)/world-check && $< $(OUT)/world-check
$(OUT)/world_check: world/check.cpp $(WORLD); mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
.PHONY: world-machine
world-machine: $(OUT)/window $(OUT)/cut $(OUT)/globe $(OUT)/tiles $(OUT)/law_bedrock $(OUT)/law_hot_crust $(OUT)/law_rivers $(OUT)/law_coasts $(OUT)/law_plants $(OUT)/law_snow $(OUT)/law_local_climate $(OUT)/laws $(OUT)/whole $(addprefix $(OUT)/law_,start runoff decay fine_climate later)
$(OUT)/whole: check/whole.cpp $(WORLD); mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
$(OUT)/window $(OUT)/cut $(OUT)/globe $(OUT)/tiles: $(OUT)/%: world/%.cpp $(WORLD); mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
$(addprefix $(OUT)/law_,start runoff decay fine_climate later): $(OUT)/%: world/%.cpp world/run_piece.hpp $(WORLD); mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
$(OUT)/law_bedrock: world/law_bedrock.cpp world/run_piece.hpp simulate/bedrock.cpp simulate/bedrock.hpp simulate/plates.hpp $(WORLD); mkdir -p $(OUT) && $(CXX) $(FLAGS) world/law_bedrock.cpp simulate/bedrock.cpp -o $@
$(OUT)/law_hot_crust: world/law_hot_crust.cpp world/run_piece.hpp simulate/hot_crust.cpp simulate/hot_crust.hpp simulate/plates.hpp $(WORLD); mkdir -p $(OUT) && $(CXX) $(FLAGS) world/law_hot_crust.cpp simulate/hot_crust.cpp -o $@
$(OUT)/law_rivers: world/law_rivers.cpp world/run_piece.hpp simulate/rivers.cpp simulate/rivers.hpp simulate/river_rules.hpp $(WORLD); mkdir -p $(OUT) && $(CXX) $(FLAGS) world/law_rivers.cpp simulate/rivers.cpp -o $@
$(OUT)/law_coasts: world/law_coasts.cpp world/run_piece.hpp simulate/coasts.cpp simulate/coasts.hpp simulate/coast.cpp simulate/coast.hpp refine/shore.hpp $(WORLD); mkdir -p $(OUT) && $(CXX) $(FLAGS) world/law_coasts.cpp simulate/coasts.cpp simulate/coast.cpp -o $@
$(OUT)/law_local_climate: world/law_local_climate.cpp world/run_piece.hpp simulate/local_climate.cpp simulate/local_climate.hpp simulate/snow_year.hpp simulate/climate.hpp $(WORLD); mkdir -p $(OUT) && $(CXX) $(FLAGS) world/law_local_climate.cpp simulate/local_climate.cpp -o $@
$(OUT)/law_snow: world/law_snow.cpp world/run_piece.hpp refine/snow.hpp $(WORLD); mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
$(OUT)/law_plants: world/law_plants.cpp world/run_piece.hpp $(OUT)/plants_fine.o $(WORLD); mkdir -p $(OUT) && $(CXX) $(FLAGS) world/law_plants.cpp $(OUT)/plants_fine.o -o $@
# What the live game gives the laws to start from
$(OUT)/given: live/given.cpp live/today.hpp live/frame.hpp simulate/climate.hpp $(STATE) $(wildcard $(GAME)/render/*.hpp); mkdir -p $(OUT) && $(CXX) $(LIVE) -DWITH_DUNES -DWITH_CRATERS -ffp-contract=off live/given.cpp -o $@
