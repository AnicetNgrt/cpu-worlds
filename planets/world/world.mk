# The world machine: every law on every world, whole or in pieces. See world/README.md
WORLD = $(wildcard world/*.hpp) worlds.def $(STATE)
.PHONY: world-check
world-check: $(OUT)/world_check; rm -rf $(OUT)/world-check && mkdir $(OUT)/world-check && $< $(OUT)/world-check
$(OUT)/world_check: world/check.cpp $(WORLD); mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
