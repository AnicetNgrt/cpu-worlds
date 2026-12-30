LAVA = simulate/lava.cpp simulate/lava.hpp
LAVA_FLAGS = $(FLAGS) -fno-trapping-math -fno-math-errno --param=vect-partial-vector-usage=1
.PHONY: vesper lava-check
vesper: $(OUT)/vesper
lava-check: $(OUT)/lava-check; $<
$(OUT)/vesper: simulate/vesper.cpp $(LAVA) state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(LAVA_FLAGS) simulate/vesper.cpp simulate/lava.cpp -o $@
$(OUT)/lava-check: simulate/lava_check.cpp $(LAVA); mkdir -p $(OUT) && $(CXX) $(LAVA_FLAGS) simulate/lava_check.cpp simulate/lava.cpp -o $@
