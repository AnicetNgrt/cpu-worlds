#include <chrono>
#include <thread>
#include <iostream>
#include <string>
#include "transfer.hpp"
#include "restart.hpp"

int main(int argc,char** argv){
    using namespace peri::metropolis::metro;
    using Clock=std::chrono::steady_clock;
    auto init=Clock::now();
    auto arg=[&](int i,unsigned fallback){return i<argc?unsigned(std::stoul(argv[i])):fallback;};
    unsigned count=arg(1,0),millis=arg(2,500),first=arg(3,1),seed=arg(4,190741),warm=arg(5,1340),site=arg(6,4);
    if(!first||warm>100000||millis>90000||first>50000000||site<4||site>5)return 2;
    // The second of the world at which this city's clock was at zero. Everything after it follows from it and the seed.
    const double epoch=argc>7?std::stod(argv[7]):157000.;
    Transit city(site==4?0:2,seed,epoch);
    Broadcast fleet(city,seed);
    auto built=Clock::now();
    const std::string file=argc>8?argv[8]:"";
    peri::restart::Title title{0x3154454d,2,site,seed,warm,fleet.stats.network};
    const unsigned kept=peri::restart::load(file,title,city);
    if(kept)first=std::max(first,kept+1);
    else for(unsigned j=0;j<warm*2u;++j)city.step();
    for(unsigned j=std::max(1u,kept);j<first;++j)city.step();
    auto origin=Clock::now();
    std::cerr<<"built "<<std::chrono::duration<double>(built-init).count()
             <<" warm "<<std::chrono::duration<double>(origin-built).count()<<'\n';
    for(unsigned i=0;!count||i<count;++i){
        if(millis)std::this_thread::sleep_until(origin+std::chrono::milliseconds(uint64_t(i)*millis));
        city.verify(i%120==0);
        fleet.sample(city,first+i);
        fleet.write(stdout);
        if(!i||i%120==0||i+1==count){
            auto& s=fleet.stats;
            std::cerr<<"step "<<s.sequence<<" weekday "<<city.day<<" homes "<<s.inhabitants<<" jobs "<<s.workers
                     <<" road "<<s.road<<" rail "<<s.rail<<" boarding "<<s.boardings
                     <<" waiting "<<s.stopped<<" aboard "<<s.onboard<<" foot "<<s.walkers<<" total "<<s.visible<<'\n';
        }
        title.sequence=first+i;
        if((first+i)%64==0||i+1==count)peri::restart::save(file,title,city);
        if(count&&i+1==count)break;
        city.step();
    }
    std::cerr<<"running "<<std::chrono::duration<double>(Clock::now()-origin).count()<<'\n';
}
