# The world machine: every law on every world, whole or in pieces. See world/README.md
WORLD = $(wildcard world/*.hpp) worlds.def $(STATE)
.PHONY: world-check
world-check: $(OUT)/world_check; rm -rf $(OUT)/world-check && mkdir $(OUT)/world-check && $< $(OUT)/world-check
$(OUT)/world_check: world/check.cpp $(WORLD); mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
.PHONY: world-machine
world-machine: $(OUT)/window $(OUT)/cut $(OUT)/globe $(OUT)/law_rivers $(OUT)/law_coasts $(OUT)/laws
$(OUT)/window $(OUT)/cut $(OUT)/globe: $(OUT)/%: world/%.cpp $(WORLD); mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
$(OUT)/law_rivers: world/law_rivers.cpp world/run_piece.hpp simulate/rivers.cpp simulate/rivers.hpp simulate/river_rules.hpp $(WORLD); mkdir -p $(OUT) && $(CXX) $(FLAGS) world/law_rivers.cpp simulate/rivers.cpp -o $@
$(OUT)/law_coasts: world/law_coasts.cpp world/run_piece.hpp simulate/coasts.cpp simulate/coasts.hpp simulate/coast.cpp simulate/coast.hpp refine/shore.hpp $(WORLD); mkdir -p $(OUT) && $(CXX) $(FLAGS) world/law_coasts.cpp simulate/coasts.cpp simulate/coast.cpp -o $@
# What the live game gives the laws to start from
$(OUT)/given: live/given.cpp live/balance.hpp live/frame.hpp simulate/climate.hpp $(STATE); mkdir -p $(OUT) && $(CXX) $(LIVE) live/given.cpp -o $@
