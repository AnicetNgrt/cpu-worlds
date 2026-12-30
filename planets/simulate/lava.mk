.PHONY: vesper
vesper: $(OUT)/vesper
$(OUT)/vesper: simulate/vesper.cpp simulate/lava.cpp simulate/lava.hpp state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) -fno-trapping-math -fno-math-errno --param=vect-partial-vector-usage=1 simulate/vesper.cpp simulate/lava.cpp -o $@
