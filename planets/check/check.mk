# Tools of the critic: make build/draw
LAND = check/land.hpp refine/refine.cpp materials/material.hpp materials/table.def $(STATE)
$(OUT)/draw: check/draw.cpp $(LAND); mkdir -p $(OUT) && $(CXX) $(FLAGS) check/draw.cpp refine/refine.cpp -o $@
