.PHONY: cinder
cinder: $(OUT)/cinder
$(OUT)/cinder: simulate/cinder.cpp simulate/impacts.cpp refine/refine.cpp $(STATE) state/world.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) simulate/cinder.cpp simulate/impacts.cpp refine/refine.cpp -o $@
