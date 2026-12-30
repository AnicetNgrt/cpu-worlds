$(OUT)/refined: check/refined.cpp refine/refine.cpp state/world.hpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) check/refined.cpp refine/refine.cpp -o $@
