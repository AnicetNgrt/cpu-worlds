// An isolated renderer, using the worker and the ordinary draw benchmark.
// retry THREADS REPEATS [ppm]   cwd contains a flight unpacked by retry.mjs.
// Every state starts at a reset and includes both sides of interpolation.
// Stop on any missing input. Never fall back to the benchmark's synthetic sky.
#define CPUW_PLAYER
#include "draw.cpp"
#include <fstream>

namespace recorded {
static_assert(sizeof(Camera)==736 && sizeof(picture_state::Stamp)==184);

struct World {
    picture_state::Stamp stamp{};
    picture_state::State state{};
    bool restored=false;

    bool read(std::istream& in, uint32_t length) {
        if(!length)return restored;
        if(length<sizeof stamp||length>128u*1024*1024||!in.read((char*)&stamp,sizeof stamp))return false;
        length-=sizeof stamp;
        state={};
        worker_models::clear();
        kestrel::timeline.used=0;
        braid::timeline.reset();
        while(length){
            world_line::Event e{};
            if(length<sizeof e.q||!in.read((char*)&e.q,sizeof e.q))return false;
            length-=sizeof e.q;
            if(e.q.magic!=world_line::magic||e.q.cams||e.q.tiles>length||e.q.tiles>(1u<<20))return false;
            e.body.resize(e.q.tiles);
            if(!in.read((char*)e.body.data(),e.q.tiles))return false;
            length-=e.q.tiles;
            world_line::note(state,e);
            if(!world_line::apply(e)){
                fprintf(stderr,"State rejected for channel %u, sequence %u\n",e.q.grain,e.q.id);
                return false;
            }
        }
        restored=true;
        return true;
    }
};

static int run(int threads, int repeats, bool save){
    using namespace bench;
    std::ifstream in("retry.bin",std::ios::binary);
    char magic[8];
    if(!in.read(magic,sizeof magic)||memcmp(magic,"CWRUN01\n",8))return 2;
    const auto t=seconds(CLOCK_MONOTONIC);
    if(!start(threads,false))return 3;
    printf("{\"ready_s\":%.3f}\n",seconds(CLOCK_MONOTONIC)-t);fflush(stdout);
    World world;
    Way way;
    unsigned count=0;
    while(in.peek()!=EOF){
        uint32_t frame,length;
        Camera c;
        if(!in.read((char*)&frame,4)||!in.read((char*)&length,4)||!in.read((char*)&c,sizeof c)
           ||!sound(c)||c.w<1||c.h<1||c.w>8192||c.h>8192||!std::isfinite(c.preciseTime()))return 4;
        if(!world.read(in,length)||!world.state.fits(world.stamp,c.preciseTime())){
            fprintf(stderr,"Archived world does not match frame %u\n",frame);
            return 5;
        }
        const size_t n=size_t((c.w+way.wide-1)/way.wide)*((c.h+way.high-1)/way.high);
        std::vector<uint8_t> rgb(size_t(c.w)*c.h*3,0);
        std::vector<float> cost(n);
        for(int repeat=0;repeat<repeats;repeat++){
            Spent spent;
            rusage before,after;
            getrusage(RUSAGE_SELF,&before);
            const auto begin=seconds(CLOCK_MONOTONIC),cpu=seconds(CLOCK_PROCESS_CPUTIME_ID);
            if(!draw(c,rgb.data(),threads,way,cost.data(),spent))return 6;
            const auto wall=seconds(CLOCK_MONOTONIC)-begin,used=seconds(CLOCK_PROCESS_CPUTIME_ID)-cpu;
            getrusage(RUSAGE_SELF,&after);
            const auto worst=std::max_element(cost.begin(),cost.end());
            printf("{\"frame\":%u,\"repeat\":%d,\"matched\":true,\"wallMs\":%.3f,\"cpuMs\":%.3f,"
                   "\"startMs\":%.3f,\"idleCoreMs\":%.3f,\"slowestTile\":%zu,\"slowestMs\":%.3f,"
                   "\"faults\":%ld,\"involuntarySwitches\":%ld,\"instructions\":%lld,\"cacheMisses\":%lld}\n",
                   frame,repeat,wall*1e3,used*1e3,spent.begin*1e3,spent.idle*1e3,
                   size_t(worst-cost.begin()),*worst*1e3,after.ru_minflt-before.ru_minflt,
                   after.ru_nivcsw-before.ru_nivcsw,counted[0].load(),counted[1].load());
            fflush(stdout);
            if(save){
                page_glow::lay(lights,rgb.data(),c.w,c.h);
                auto name="frame-"+std::to_string(frame)+"-"+std::to_string(repeat);
                std::ofstream out(name+".ppm",std::ios::binary);
                out<<"P6 "<<c.w<<" "<<c.h<<" 255\n";
                out.write((char*)rgb.data(),rgb.size());
                std::ofstream tiles(name+".tiles",std::ios::binary);
                tiles.write((char*)cost.data(),cost.size()*sizeof(float));
                if(!out.flush()||!tiles.flush())return 7;
            }
        }
        count++;
    }
    return count&&!in.bad()?0:8;
}
}

int main(int argc,char** argv){
    if(argc<3||argc>4)return 1;
    const auto threads=atoi(argv[1]),repeats=atoi(argv[2]);
    if(threads<1||threads>512||repeats<1||repeats>10000)return 1;
    int status=recorded::run(threads,repeats,argc==4&&!strcmp(argv[3],"ppm"));
    fflush(stdout);fflush(stderr);peri_civ_shutdown();_exit(status);
}
