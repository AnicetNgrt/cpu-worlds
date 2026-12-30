# Trees and grass. make plants: checks and cost. build/plants-draw: pictures
PLANTS = plants/tree.cpp plants/grass.cpp
PLANTS_USE = $(wildcard plants/*.hpp plants/*.def) state/sphere.hpp materials/table.hpp
plants: $(OUT)/plants-check; $<
$(OUT)/plants-draw: plants/draw.cpp $(PLANTS) $(PLANTS_USE); mkdir -p $(OUT) && $(CXX) $(FLAGS) plants/draw.cpp $(PLANTS) -o $@
$(OUT)/plants-check: plants/check.cpp $(PLANTS) $(PLANTS_USE); mkdir -p $(OUT) && $(CXX) $(FLAGS) plants/check.cpp $(PLANTS) -o $@
