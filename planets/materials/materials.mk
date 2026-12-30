materials: $(OUT)/materials-check $(OUT)/materials-speed; $(OUT)/materials-check && $(OUT)/materials-speed
$(OUT)/materials-check: materials/check.cpp $(wildcard materials/*.hpp); mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
$(OUT)/materials-speed: materials/speed.cpp $(wildcard materials/*.hpp); mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
$(OUT)/patch: materials/patch.cpp $(wildcard materials/*.hpp); mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
$(OUT)/bark: materials/bark.cpp $(wildcard materials/*.hpp); mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
$(OUT)/region: materials/region.cpp live/squares.hpp state/tile.hpp state/layers.def $(wildcard materials/*.hpp); mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
