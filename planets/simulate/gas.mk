FAST = -ffast-math
DRAWN = -std=c++20 -O2 -ffp-contract=off -march=x86-64-v4 -fopenmp -w -DPERI_WEATHER -DPERI_NATIVE -I../game/scene -I../game/scene/render -I../game/scene/kit/civ/history/shared6 -I../game/scene/kit -I../game/scene/kit/extra  # with the game's own way of drawing
.PHONY: aurelia rings gas_clouds heaps cloud_sheet globe_air globe_air_view skies sky_tile sky_view near_sky two_skies cloud_prefix cloud_projection cloud_support clouds air ring_blocks ring_view gas_deep eddies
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
skies: $(OUT)/skies
$(OUT)/skies: simulate/skies.cpp simulate/sky_forcing.hpp simulate/sky_airmass.hpp simulate/skies.hpp simulate/cloud_block.hpp simulate/fft.hpp state/air.hpp state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) $(FAST) $< -o $@
sky_tile: $(OUT)/sky_tile
$(OUT)/sky_tile: simulate/sky_tile.cpp simulate/sky_tile.hpp simulate/ice_settling.hpp simulate/sky_forcing.hpp simulate/sky_airmass.hpp simulate/skies.hpp simulate/cloud_block.hpp simulate/fft.hpp state/air.hpp state/sphere.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) $(FAST) $< -o $@
sky_view: $(OUT)/sky_view
$(OUT)/sky_view: check/sky_view.cpp simulate/sky_tile.hpp; mkdir -p $(OUT) && $(CXX) $(FLAGS) $(FAST) $< -o $@
near_sky: $(OUT)/near_sky
$(OUT)/near_sky: simulate/near_sky.cpp simulate/near_volume.hpp simulate/near_sky.hpp simulate/sky_tile.hpp simulate/globe_weather.cpp simulate/globe_weather.hpp state/sphere.hpp simulate/cloud-globe-read.hpp simulate/cloud-globe.hpp; mkdir -p $(OUT) && $(CXX) $(DRAWN) -c simulate/globe_weather.cpp -o $(OUT)/globe_weather.o && $(CXX) $(FLAGS) $(FAST) simulate/near_sky.cpp $(OUT)/globe_weather.o -o $@
two_skies: $(OUT)/two_skies
$(OUT)/two_skies: check/two_skies.cpp $(wildcard simulate/cloud-globe*.hpp ../game/scene/render/near-sky*.hpp ../game/scene/render/radial.hpp); mkdir -p $(OUT) && $(CXX) $(DRAWN) $< -o $@
cloud_prefix: $(OUT)/cloud_prefix
$(OUT)/cloud_prefix: check/cloud_prefix.cpp $(wildcard ../game/scene/render/near-sky*.hpp ../game/scene/render/radial.hpp ../game/scene/render/airbank.hpp ../game/scene/render/simd.hpp ../game/scene/render/daylight.hpp ../game/scene/core.h); mkdir -p $(OUT) && $(CXX) $(DRAWN) $< -o $@
cloud_projection: $(OUT)/cloud_projection
$(OUT)/cloud_projection: check/cloud_projection.cpp $(wildcard ../game/scene/render/near-sky*.hpp ../game/scene/render/radial.hpp ../game/scene/render/airbank.hpp ../game/scene/render/simd.hpp ../game/scene/render/daylight.hpp ../game/scene/core.h); mkdir -p $(OUT) && $(CXX) $(DRAWN) $< -o $@
cloud_support: $(OUT)/cloud_support
$(OUT)/cloud_support: check/cloud_support.cpp $(wildcard ../game/scene/render/near-sky*.hpp ../game/scene/render/radial.hpp ../game/scene/render/airbank.hpp ../game/scene/render/simd.hpp ../game/scene/render/daylight.hpp ../game/scene/core.h); mkdir -p $(OUT) && $(CXX) $(DRAWN) $< -o $@

.PHONY: cloud_flow cloud_transforms cloud_stencil cloud_sun
cloud_flow: $(OUT)/cloud_flow
$(OUT)/cloud_flow: check/cloud_flow.cpp $(wildcard ../game/scene/render/near-sky*.hpp ../game/scene/render/sky-support.hpp ../game/scene/render/cloud-shadow.hpp ../game/scene/render/footprint.hpp ../game/scene/render/radial.hpp ../game/scene/render/airbank.hpp ../game/scene/render/simd.hpp ../game/scene/render/daylight.hpp ../game/scene/core.h); mkdir -p $(OUT) && $(CXX) $(DRAWN) $< -o $@
cloud_transforms: $(OUT)/cloud_transforms
$(OUT)/cloud_transforms: check/cloud_transforms.cpp $(wildcard ../game/scene/render/near-sky*.hpp ../game/scene/render/sky-support.hpp ../game/scene/render/cloud-shadow.hpp ../game/scene/render/footprint.hpp ../game/scene/render/radial.hpp ../game/scene/render/airbank.hpp ../game/scene/render/simd.hpp ../game/scene/render/daylight.hpp ../game/scene/core.h); mkdir -p $(OUT) && $(CXX) $(DRAWN) $< -o $@
cloud_stencil: $(OUT)/cloud_stencil
$(OUT)/cloud_stencil: check/cloud_stencil.cpp $(wildcard ../game/scene/render/near-sky*.hpp ../game/scene/render/sky-support.hpp ../game/scene/render/cloud-shadow.hpp ../game/scene/render/footprint.hpp ../game/scene/render/radial.hpp ../game/scene/render/airbank.hpp ../game/scene/render/simd.hpp ../game/scene/render/daylight.hpp ../game/scene/core.h); mkdir -p $(OUT) && $(CXX) $(DRAWN) $< -o $@

cloud_sun: $(OUT)/cloud_sun
$(OUT)/cloud_sun: check/cloud_sun.cpp simulate/near_volume.hpp simulate/near_sky.hpp state/sphere.hpp $(wildcard ../game/scene/render/near-sky*.hpp ../game/scene/render/cloud-*.hpp ../game/scene/render/sky-support.hpp ../game/scene/render/footprint.hpp ../game/scene/render/radial.hpp ../game/scene/render/airbank.hpp ../game/scene/render/simd.hpp ../game/scene/render/daylight.hpp ../game/scene/core.h)
	mkdir -p $(OUT) && $(CXX) $(DRAWN) $< -o $@
