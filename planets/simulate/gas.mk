FAST = -ffast-math
.PHONY: aurelia rings gas_clouds heaps cloud_sheet globe_air globe_air_view clouds air ring_blocks ring_view gas_deep eddies
aurelia: $(OUT)/aurelia
rings: $(OUT)/rings
gas_clouds: $(OUT)/gas_clouds
heaps: $(OUT)/heaps
cloud_sheet: $(OUT)/cloud_sheet
globe_air: $(OUT)/globe_air
globe_air_view: $(OUT)/globe_air_view
clouds: $(OUT)/clouds
air: $(OUT)/air; $<
ring_blocks: $(OUT)/ring_blocks
$(OUT)/aurelia: simulate/aurelia.cpp simulate/gas.cpp simulate/gas.hpp simulate/gas_deep.hpp state/world.hpp state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) $(FAST) simulate/aurelia.cpp simulate/gas.cpp -o $@
$(OUT)/rings: simulate/rings.cpp simulate/rings.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
$(OUT)/gas_clouds: simulate/gas_clouds.cpp simulate/cloud_block.hpp simulate/gas_deep.hpp simulate/fft.hpp state/air.hpp state/world.hpp state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) $(FAST) $< -o $@
$(OUT)/cloud_sheet: simulate/cloud_sheet.cpp simulate/cloud_sheet.hpp simulate/cloud_tile.hpp simulate/heaps.hpp simulate/cloud_block.hpp simulate/fft.hpp state/air.hpp state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
$(OUT)/globe_air: simulate/globe_air.cpp simulate/weather_clouds.hpp simulate/cloud_sheet.hpp simulate/cloud_tile.hpp simulate/cloud_block.hpp simulate/fft.hpp state/ready_air.hpp state/air.hpp state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
$(OUT)/globe_air_view: check/globe_air.cpp state/ready_air.hpp state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) $(FAST) $< -o $@
$(OUT)/heaps: simulate/heaps.cpp simulate/heaps.hpp simulate/cloud_block.hpp simulate/fft.hpp state/air.hpp state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) $(FAST) $< -o $@
$(OUT)/clouds: check/clouds.cpp state/air.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) $(FAST) $< -o $@
$(OUT)/air: check/air.cpp state/air.hpp state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
$(OUT)/ring_blocks: simulate/ring_blocks.cpp simulate/rings.hpp simulate/fft.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) $(FAST) $< -o $@
ring_view: $(OUT)/ring_view
$(OUT)/ring_view: check/ring_blocks.cpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) $(FAST) $< -o $@
gas_deep: $(OUT)/gas_deep; $<
$(OUT)/gas_deep: check/gas_deep.cpp simulate/gas_deep.hpp state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) $< -o $@
eddies: $(OUT)/eddies
$(OUT)/eddies: simulate/eddies.cpp simulate/fft.hpp state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) $(FAST) $< -o $@
