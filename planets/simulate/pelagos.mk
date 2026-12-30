# Whole Pelagos: make pelagos, then build/pelagos <data> <level> [most rounds]
.PHONY: pelagos
pelagos: $(OUT)/pelagos
PELAGOS = $(addprefix simulate/, pelagos.cpp crust.cpp crust.mantle.cpp crust.layers.cpp climate.cpp rivers.cpp)
$(OUT)/pelagos: $(PELAGOS) $(wildcard simulate/crust*.hpp simulate/climate*.hpp) simulate/rivers.hpp simulate/river_rules.hpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) $(PELAGOS) -o $@
