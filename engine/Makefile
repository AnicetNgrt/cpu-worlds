# Runs on a VM: make -j8 all; make look
CXX = clang++
FLAGS = -std=c++20 -O3 -march=x86-64-v4 -mavx512vbmi -mavx512vbmi2 -mavx512vpopcntdq -mtune=znver4 -ffp-contract=off -fno-math-errno -Wall -Wextra -Wno-missing-field-initializers -pthread
OUT ?= build
SHARED = $(wildcard shared/*.hpp test/*.hpp ../planets/state/*.hpp ../planets/state/*.def)
.PHONY: all look check
all: $(OUT)/import $(OUT)/bench-grey $(OUT)/block/places.json
$(OUT)/import: import/import.cpp $(SHARED); @mkdir -p $(OUT); $(CXX) $(FLAGS) $< -o $@
$(OUT)/bench-grey: test/bench.cpp test/grey.cpp $(SHARED); @mkdir -p $(OUT); $(CXX) $(FLAGS) test/bench.cpp test/grey.cpp -o $@
AIR = $(wildcard air/*.cpp)
$(OUT)/air-%.o: air/%.cpp $(wildcard air/*.hpp) $(SHARED); @mkdir -p $(OUT); $(CXX) $(FLAGS) -c $< -o $@
$(OUT)/bench-air: $(AIR:air/%.cpp=$(OUT)/air-%.o); $(CXX) $(FLAGS) $^ -o $@
$(OUT)/bench.o: test/bench.cpp $(SHARED); @mkdir -p $(OUT); $(CXX) $(FLAGS) -c $< -o $@
$(OUT)/voxels.o: voxels/draw.cpp $(wildcard voxels/*.hpp) air/air.hpp $(SHARED); @mkdir -p $(OUT); $(CXX) $(FLAGS) -c $< -o $@
$(OUT)/bench-voxels: $(OUT)/bench.o $(OUT)/voxels.o $(patsubst air/%.cpp,$(OUT)/air-%.o,$(filter-out air/bench.cpp,$(AIR))); $(CXX) $(FLAGS) $^ -o $@
$(OUT)/triangles.o: triangles/triangles.cpp $(wildcard triangles/*.hpp) air/air.hpp $(SHARED); @mkdir -p $(OUT); $(CXX) $(FLAGS) -c $< -o $@
$(OUT)/bench-triangles: $(OUT)/bench.o $(OUT)/triangles.o $(patsubst air/%.cpp,$(OUT)/air-%.o,$(filter-out air/bench.cpp,$(AIR))); $(CXX) $(FLAGS) $^ -o $@
$(OUT)/block/places.json: test/plainblock.py; python3 test/plainblock.py $(OUT)/block
check: all; $(OUT)/import $(OUT)/block/places.json
