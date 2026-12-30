LAVA = simulate/lava.cpp simulate/lava.hpp
LAVA_FLAGS = $(FLAGS) -fno-trapping-math -fno-math-errno
.PHONY: volcano lava-check
volcano: $(OUT)/volcano
lava-check: $(OUT)/lava-check; $<
$(OUT)/volcano: simulate/volcano.cpp $(LAVA) state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(LAVA_FLAGS) simulate/volcano.cpp simulate/lava.cpp -o $@
$(OUT)/lava-check: simulate/lava_check.cpp $(LAVA); mkdir -p $(OUT) && $(CXX) $(LAVA_FLAGS) simulate/lava_check.cpp simulate/lava.cpp -o $@
