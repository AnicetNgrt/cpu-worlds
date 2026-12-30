# Tools that fill the live game's data files. GAME: folder of the game's scene source (it holds core.h and out/wide)
GAME ?= $(HOME)/live/engines/cpp/scene
LIVE = $(FLAGS) -w -include fstream -DPERI_CIVIC -DPERI_WEATHER -DPERI_NATIVE -DPERI_COLUMNS -I$(GAME) -I$(GAME)/out/wide -I$(GAME)/kit -I$(GAME)/kit/extra -I$(GAME)/kit/civ/history/shared6
.PHONY: vesper-map lava-squares
vesper-map: $(OUT)/vesper-map
lava-squares: $(OUT)/lava-squares
$(OUT)/vesper-map: live/vesper_map.cpp live/vesper.hpp $(STATE); mkdir -p $(OUT) && $(CXX) $(LIVE) -DPERI_EROSION_BAKE live/vesper_map.cpp -o $@
$(OUT)/lava-squares: live/lava_squares.cpp live/vesper.hpp refine/refine.cpp $(STATE); mkdir -p $(OUT) && $(CXX) $(LIVE) live/lava_squares.cpp refine/refine.cpp -o $@
