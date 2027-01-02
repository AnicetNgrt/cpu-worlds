# Tools that fill the live game's data files. GAME: folder of the game's scene source (it holds core.h and render)
GAME ?= ../game/scene
LIVE_SOURCE = $(GAME)/source_keys.py $(GAME)/core.h $(wildcard $(GAME)/render/*.hpp)
LIVE = $(FLAGS) -w -include fstream -DPERI_CIVIC -DPERI_WEATHER -DPERI_NATIVE -DPERI_COLUMNS -DPERI_GAS_ROWS -DPERI_SOLAR_WING $(or $(shell python3 $(GAME)/source_keys.py),$(error Missing field identities)) -I$(GAME) -I$(GAME)/render -I$(GAME)/kit -I$(GAME)/kit/extra -I$(GAME)/kit/civ/history/shared6 -DPART_ALL
.PHONY: vesper-map vesper-flows lava-squares glacia-lines glacia-map
vesper-flows: $(OUT)/vesper-flows
$(OUT)/vesper-flows: live/vesper_flows.cpp live/old_sheets.hpp live/vesper.hpp $(STATE) $(LIVE_SOURCE); mkdir -p $(OUT) && $(CXX) $(LIVE) $< -o $@
glacia-lines: $(OUT)/glacia-lines
$(OUT)/glacia-lines: live/glacia_lines.cpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
glacia-map: $(OUT)/glacia-map
$(OUT)/glacia-map: live/glacia_map.cpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
vesper-map: $(OUT)/vesper-map
lava-squares: $(OUT)/lava-squares
$(OUT)/vesper-map: live/vesper_map.cpp live/vesper.hpp $(STATE) $(LIVE_SOURCE); mkdir -p $(OUT) && $(CXX) $(LIVE) -DPERI_EROSION_BAKE live/vesper_map.cpp -o $@
$(OUT)/lava-squares: live/lava_squares.cpp live/vesper.hpp refine/refine.cpp $(STATE) $(LIVE_SOURCE); mkdir -p $(OUT) && $(CXX) $(LIVE) live/lava_squares.cpp refine/refine.cpp -o $@
$(OUT)/live_land: live/land.cpp live/frame.hpp $(STATE) $(LIVE_SOURCE); mkdir -p $(OUT) && $(CXX) $(LIVE) live/land.cpp -o $@
$(OUT)/live_coast: live/coast.cpp live/land.hpp live/plates.hpp simulate/plates.hpp $(STATE) $(LIVE_SOURCE); mkdir -p $(OUT) && $(CXX) $(LIVE) live/coast.cpp -o $@
$(OUT)/live_dunes: live/dunes.cpp live/frame.hpp simulate/wind.hpp refine/sand.cpp $(GAME)/render/dune-file.hpp $(GAME)/render/yearly-rain.hpp $(STATE) $(LIVE_SOURCE); mkdir -p $(OUT) && $(CXX) $(LIVE) live/dunes.cpp refine/sand.cpp -o $@
$(OUT)/live_isles: live/isles.cpp live/land.hpp live/frame.hpp simulate/island.hpp simulate/river_rules.hpp $(STATE) $(LIVE_SOURCE); mkdir -p $(OUT) && $(CXX) $(LIVE) live/isles.cpp -o $@
$(OUT)/specks: live/specks.cpp live/squares.hpp $(LIVE_SOURCE); mkdir -p $(OUT) && $(CXX) $(LIVE) $< -o $@
$(OUT)/live_drainage: live/drainage.cpp $(LIVE_SOURCE); mkdir -p $(OUT) && $(CXX) $(LIVE) $< -o $@
$(OUT)/fold_belt: live/fold_belt.cpp live/land.hpp live/squares.hpp state/beds.hpp state/sphere.hpp $(LIVE_SOURCE); mkdir -p $(OUT) && $(CXX) $(LIVE) $< -o $@
# What the law of rock keeps of the live land
$(OUT)/live_old_land: live/old_land.cpp live/today.hpp live/frame.hpp live/plates.hpp simulate/plates.hpp $(STATE) $(LIVE_SOURCE); mkdir -p $(OUT) && $(CXX) $(LIVE) -DWITH_DUNES -DWITH_CRATERS -ffp-contract=off $< -o $@
$(OUT)/live_climate: live/climate.cpp live/frame.hpp simulate/climate.cpp simulate/climate.hpp simulate/climate_flow.hpp $(WORLD); mkdir -p $(OUT) && $(CXX) $(FLAGS) live/climate.cpp simulate/climate.cpp -o $@
$(OUT)/live_weather: live/weather.cpp live/frame.hpp simulate/climate.cpp simulate/climate.hpp simulate/climate_flow.hpp simulate/clouds.cpp simulate/clouds.hpp state/air.hpp $(WORLD); mkdir -p $(OUT) && $(CXX) $(FLAGS) -DPART_FRAME -I$(GAME) live/weather.cpp simulate/climate.cpp simulate/clouds.cpp -o $@
$(OUT)/live_maps: live/maps.cpp live/frame.hpp simulate/plants.hpp plants/kinds.def $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
$(OUT)/live_cover: live/cover.cpp $(LIVE_SOURCE); mkdir -p $(OUT) && $(CXX) $(LIVE) $< -o $@
.PHONY: cinder-map
cinder-map: $(OUT)/cinder-map
.PHONY: aurelia-film
aurelia-film: $(OUT)/aurelia-film
$(OUT)/aurelia-film: live/aurelia_film.cpp $(GAME)/render/film-pack.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) -ffast-math $< -o $@
$(OUT)/cinder-map: live/cinder-map.cpp $(STATE) state/world.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) live/cinder-map.cpp -o $@
$(OUT)/live_lakes: live/lakes.cpp live/balance.hpp $(LIVE_SOURCE); mkdir -p $(OUT) && $(CXX) $(LIVE) $< -o $@
$(OUT)/live_valleys: live/valleys.cpp live/balance.hpp $(GAME)/render/valley-file.hpp simulate/rivers.cpp simulate/rivers.hpp simulate/river_rules.hpp $(STATE) $(LIVE_SOURCE); mkdir -p $(OUT) && $(CXX) $(LIVE) live/valleys.cpp simulate/rivers.cpp -o $@
# New land in squares, see live/README.md
.PHONY: squares cloud_ground mesoscale sky_mixing
cloud_ground: $(OUT)/cloud_ground
$(OUT)/cloud_ground: live/cloud_ground.cpp live/cloud_ground.hpp live/frame.hpp $(LIVE_SOURCE); mkdir -p $(OUT) && $(CXX) $(LIVE) -DWITH_DUNES -DWITH_CRATERS -O2 -ffp-contract=off $< -o $@
mesoscale: $(OUT)/mesoscale
$(OUT)/mesoscale: live/mesoscale.cpp live/cloud_ground.hpp live/cloud_analysis.hpp live/frame.hpp $(GAME)/../sim/src/sim/sphere-grid.hpp simulate/near_sky.hpp state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
sky_mixing: $(OUT)/sky_mixing
$(OUT)/sky_mixing: simulate/sky_mixing.cpp simulate/near_volume.hpp state/sphere.hpp simulate/near_sky.hpp simulate/sky_tile.hpp; mkdir -p $(OUT) && $(CXX) -std=c++17 -O3 -ffp-contract=off -fopenmp -Wall -Wextra $< -o $@
# The meshed atmospheric state is reproducible with contraction disabled.
# Keep the original atlas tools' math flags for the historic input volumes.
.PHONY: organisation
organisation: $(OUT)/organisation
$(OUT)/organisation: live/organisation.cpp simulate/near_sky.hpp state/sphere.hpp
	mkdir -p $(OUT) && $(CXX) -std=c++20 -O3 -ffp-contract=off -fopenmp -Wall -Wextra $< -o $@

.PHONY: ridge_cloud
ridge_cloud: $(OUT)/skies_layer $(OUT)/sky_layer $(OUT)/add_layer
$(OUT)/skies_layer: simulate/skies.cpp simulate/sky_forcing.hpp simulate/sky_airmass.hpp simulate/skies.hpp simulate/cloud_block.hpp simulate/fft.hpp state/air.hpp state/sphere.hpp
	mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
$(OUT)/sky_layer: simulate/sky_tile.cpp simulate/sky_tile.hpp simulate/ice_settling.hpp simulate/sky_forcing.hpp simulate/sky_airmass.hpp simulate/skies.hpp simulate/cloud_block.hpp simulate/fft.hpp state/air.hpp state/sphere.hpp
	mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
$(OUT)/add_layer: live/add_layer.cpp simulate/near_volume.hpp simulate/near_sky.hpp simulate/sky_tile.hpp state/sphere.hpp
	mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
squares: $(OUT)/squares $(OUT)/heights $(OUT)/added
$(OUT)/squares: live/squares.cpp live/squares.hpp refine/region.cpp refine/region.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) live/squares.cpp refine/region.cpp -o $@
$(OUT)/heights $(OUT)/added: $(OUT)/%: live/%.cpp live/squares.hpp $(LIVE_SOURCE); mkdir -p $(OUT) && $(CXX) $(LIVE) -DWITH_DUNES -DWITH_CRATERS -O2 -ffp-contract=off $< -o $@
$(OUT)/valley_check: live/valley_check.cpp $(LIVE_SOURCE); mkdir -p $(OUT) && $(CXX) $(LIVE) $< -o $@
.PHONY: sheet
sheet: $(OUT)/sheet $(OUT)/sheet_check $(OUT)/tiles_check
$(OUT)/sheet $(OUT)/sheet_check $(OUT)/tiles_check: $(OUT)/%: live/%.cpp live/layers.hpp live/squares.hpp state/layers.def $(LIVE_SOURCE); mkdir -p $(OUT) && $(CXX) $(LIVE) $< -o $@
# Ready ground tiles for drawing
.PHONY: ready
ready: $(OUT)/ready
$(OUT)/ready: live/ready.cpp live/frame.hpp live/squares.hpp $(STATE) $(LIVE_SOURCE); mkdir -p $(OUT) && $(CXX) $(LIVE) -DWITH_DUNES -DWITH_CRATERS -O2 -ffp-contract=off $< -o $@
# Soil and plants of a square of land from its layers
$(OUT)/live_plants: live/plants.cpp simulate/plants_fine.cpp live/frame.hpp live/squares.hpp simulate/plants_fine.hpp simulate/plants.hpp plants/kinds.def world/piece.hpp world/facts.hpp worlds.def $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) live/plants.cpp simulate/plants_fine.cpp -o $@
$(OUT)/live_region: live/region.cpp live/balance.hpp live/squares.hpp simulate/rivers.cpp simulate/rivers.hpp simulate/river_rules.hpp $(STATE) $(LIVE_SOURCE); mkdir -p $(OUT) && $(CXX) $(LIVE) live/region.cpp simulate/rivers.cpp -o $@
.PHONY: shore-square
shore-square: $(OUT)/shore_square
$(OUT)/shore_square: live/shore_square.cpp simulate/coast.cpp simulate/coast.hpp refine/shore.hpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) live/shore_square.cpp simulate/coast.cpp -o $@
# Glaciers and snow of a square of new land
$(OUT)/gulf-ice: live/gulf_ice.cpp live/frame.hpp live/squares.hpp simulate/ice.cpp simulate/ice.hpp simulate/river_rules.hpp refine/snow.hpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) live/gulf_ice.cpp simulate/ice.cpp -o $@
# Land in squares as cause tiles on the cube grid
.PHONY: causes
causes: $(OUT)/causes
$(OUT)/causes: live/causes.cpp live/layers.hpp live/squares.hpp live/frame.hpp $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
# Rivers and slopes on one piece of the cube grid, on the live land
$(OUT)/live_piece: live/piece.cpp live/balance.hpp live/frame.hpp simulate/climate.hpp simulate/rivers.cpp simulate/rivers.hpp simulate/river_rules.hpp $(STATE) $(LIVE_SOURCE); mkdir -p $(OUT) && $(CXX) $(LIVE) live/piece.cpp simulate/rivers.cpp -o $@
# The light in a world's air from its facts: build/air-light glacia
.PHONY: air-light
air-light: $(OUT)/air-light
$(OUT)/air-light: live/air.cpp world/facts.hpp worlds.def $(STATE); mkdir -p $(OUT) && $(CXX) $(FLAGS) -ffast-math $< -o $@
