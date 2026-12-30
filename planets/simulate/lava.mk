LAVA = simulate/lava.cpp simulate/lava.hpp
.PHONY: vesper volcano lava-check
vesper: $(OUT)/vesper
volcano: $(OUT)/volcano
lava-check: $(OUT)/lava-check; $<
$(OUT)/vesper: simulate/vesper.cpp simulate/lava.hpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) simulate/vesper.cpp -o $@
$(OUT)/volcano: simulate/volcano.cpp $(LAVA) state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) simulate/volcano.cpp simulate/lava.cpp -o $@
$(OUT)/lava-check: simulate/lava_check.cpp $(LAVA); mkdir -p $(OUT) && $(CXX) $(FLAGS) simulate/lava_check.cpp simulate/lava.cpp -o $@
