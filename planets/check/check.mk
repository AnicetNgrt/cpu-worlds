# Tools of the critic: make build/draw build/laws build/why
LAND = check/land.hpp refine/refine.cpp materials/material.hpp materials/table.def $(STATE)
$(OUT)/draw: check/draw.cpp $(LAND); mkdir -p $(OUT) && $(CXX) $(FLAGS) check/draw.cpp refine/refine.cpp -o $@
$(OUT)/laws: check/laws.cpp $(LAND); mkdir -p $(OUT) && $(CXX) $(FLAGS) check/laws.cpp refine/refine.cpp -o $@
$(OUT)/why: check/why.cpp $(LAND); mkdir -p $(OUT) && $(CXX) $(FLAGS) check/why.cpp refine/refine.cpp -o $@
