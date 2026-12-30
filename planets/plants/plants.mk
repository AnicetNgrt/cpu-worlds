# Trees and grass: make build/draw, make build/plants-check
PLANTS = plants/tree.cpp plants/grass.cpp
PLANTS_USE = $(wildcard plants/*.hpp plants/*.def) state/sphere.hpp
$(OUT)/draw: plants/draw.cpp $(PLANTS) $(PLANTS_USE); mkdir -p $(OUT) && $(CXX) $(FLAGS) plants/draw.cpp $(PLANTS) -o $@
$(OUT)/plants-check: plants/check.cpp $(PLANTS) $(PLANTS_USE); mkdir -p $(OUT) && $(CXX) $(FLAGS) plants/check.cpp $(PLANTS) -o $@
