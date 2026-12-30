.PHONY: coast
coast: $(OUT)/coast
$(OUT)/coast: simulate/coast.cpp simulate/coast.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) -DCOAST_MAIN $< -o $@
