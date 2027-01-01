// Build with c++ -std=c++17 -O3 -pthread game/test/vegetation-clock.cpp
#include "../scene/render/vegetation-clock.hpp"
#include <thread>

int main(){
    using namespace peri::landplants;
    // Force the other camera's write between binding and shading.
    // The test also covers nested rendering and an unbound worker.
    std::atomic<int> stage{0};
    bool first=false,second=false;
    std::thread a([&]{
        DateScope summer(85.);
        stage.store(1);
        while(stage.load()!=2)std::this_thread::yield();
        first=currentDate()==85.;
        {
            DateScope other(247.);
            first=first&&currentDate()==247.;
        }
        first=first&&currentDate()==85.;
        stage.store(3);
    });
    std::thread b([&]{
        while(stage.load()!=1)std::this_thread::yield();
        DateScope winter(121.);
        stage.store(2);
        while(stage.load()!=3)std::this_thread::yield();
        second=currentDate()==121.;
    });
    a.join();
    b.join();
    return first&&second&&currentDate()==121. ? 0 : 1;
}
