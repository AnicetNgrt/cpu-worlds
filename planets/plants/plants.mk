# Trees and grass. make plants: checks and cost. build/plants-draw: pictures
PLANTS = plants/tree.cpp plants/grass.cpp plants/stand.cpp
PLANTS_USE = $(wildcard plants/*.hpp plants/*.def) state/sphere.hpp materials/table.hpp
plants: $(OUT)/plants-check; $<
$(OUT)/plants-draw: plants/draw.cpp $(PLANTS) $(PLANTS_USE); mkdir -p $(OUT) && $(CXX) $(FLAGS) plants/draw.cpp $(PLANTS) -o $@
$(OUT)/plants-check: plants/check.cpp $(PLANTS) $(PLANTS_USE); mkdir -p $(OUT) && $(CXX) $(FLAGS) plants/check.cpp $(PLANTS) -o $@
$(OUT)/earth: plants/earth.cpp simulate/plants.hpp plants/kinds.def state/world.hpp state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) plants/earth.cpp -o $@
$(OUT)/plants: simulate/plants.cpp simulate/plants.hpp plants/kinds.def state/plants.def state/world.hpp state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) simulate/plants.cpp -o $@
$(OUT)/plants-land: plants/land.cpp refine/refine.cpp refine/plants.hpp $(PLANTS) $(PLANTS_USE) $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) plants/land.cpp refine/refine.cpp plants/stand.cpp plants/tree.cpp -o $@
# The law of soil and plants on fine ground: a part for the runner of the world
$(OUT)/plants_fine.o: simulate/plants_fine.cpp simulate/plants_fine.hpp simulate/plants.hpp plants/kinds.def world/piece.hpp world/facts.hpp worlds.def $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) -c $< -o $@
