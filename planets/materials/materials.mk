materials: $(OUT)/materials-speed; $<
$(OUT)/materials-speed: materials/speed.cpp $(wildcard materials/*.hpp); mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
$(OUT)/patch: materials/patch.cpp $(wildcard materials/*.hpp); mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
