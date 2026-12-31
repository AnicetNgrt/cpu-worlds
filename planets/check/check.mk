# Tools of the critic: make build/draw build/laws build/why
LAND = check/land.hpp refine/refine.cpp $(wildcard materials/*.hpp) $(STATE)
$(OUT)/draw: check/draw.cpp $(LAND); mkdir -p $(OUT) && $(CXX) $(FLAGS) check/draw.cpp refine/refine.cpp -o $@
$(OUT)/laws: check/laws.cpp $(LAND); mkdir -p $(OUT) && $(CXX) $(FLAGS) check/laws.cpp refine/refine.cpp -o $@
$(OUT)/why: check/why.cpp $(LAND); mkdir -p $(OUT) && $(CXX) $(FLAGS) check/why.cpp refine/refine.cpp -o $@
# Stored tiles against their neighbours and their finer ones: make stored-check FOLDER=<folder of tiles>
.PHONY: stored-check
stored-check: $(OUT)/stored; $< $(FOLDER)
$(OUT)/stored: check/stored.cpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
# Runoff beside the Earth's gauged rivers: see check/runs_off.py
$(OUT)/runs_off: check/runs_off.cpp simulate/runs_off.hpp simulate/snow_year.hpp simulate/climate.hpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
