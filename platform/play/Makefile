# make -j: the library, build/libplay.a, and the tools. make test: dives, walks and wall runs. A million: build/test 1000000
CXXFLAGS ?= -std=c++20 -O3 -march=x86-64-v3 -Wall -Wextra
OBJ = build/planets.o build/pilot.o build/game.o
all: build/libplay.a build/flight
build/libplay.a: $(OBJ); rm -f $@; ar rcs $@ $^
build/%.o: %.cpp *.h ../../contracts/frame.h; @mkdir -p build; $(CXX) $(CXXFLAGS) -c $< -o $@
build/flight: tools/flight.cpp build/libplay.a; $(CXX) $(CXXFLAGS) $^ -o $@
build/test: tests/test.cpp tests/worlds.h build/libplay.a; $(CXX) $(CXXFLAGS) -pthread tests/test.cpp build/libplay.a -o $@
build/rules: tests/rules.cpp build/libplay.a; $(CXX) $(CXXFLAGS) $^ -o $@
test: build/test build/rules; build/rules && build/test
clean: ; rm -rf build
