#pragma once
#include "civ-trim.hpp"
// Last lines of scene.cpp. Codex: call peri_civ_prepare() once before the worker takes any job. True: every listed place is built. False: at least one failed,
// peri_civ_report() says which; that worker must not join. Not called: pictures show untouched nature. PERI_CIV not 1: nothing to do.
#if __has_include("civ-cable-draw.hpp")
#include "civ-cable-draw.hpp"
#define CIV_HAS_CABLE
#endif
#include <malloc.h>
#include <chrono>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <exception>
#include <thread>
#include <future>
#ifdef _OPENMP
#include <omp.h>
#endif
// Every crown form is a fact of its species and seed. Built on first sight, one
// thread makes it and all others who meet such a tree wait: a machine that gets
// a new piece of the picture stood still. Make all of them before the first job.
inline void civ_forms(){
    using Forms=peri::geo::Garden::CrownForms;
    constexpr int each=Forms::perKind,rows=Forms::kinds+1;
    const auto begun=std::chrono::steady_clock::now();const long before=civtrim::held();
    std::atomic<int> next{0};
    const auto work=[&]{
        for(int i;(i=next.fetch_add(1))<rows*each;){
            // The last row is the birch, a family of the seventh habit.
            const bool birch=i/each==Forms::kinds;const int species=birch?7:i/each;
            const uint8_t family=birch?uint8_t(peri::geo::crownPopulation::ecotype|peri::geo::birch::line):uint8_t(0);
            try{Forms::moments(species,uint32_t(i%each),family);Forms::boughs(species,uint32_t(i%each),family)->prepare();if(!birch)Forms::pick(species,uint32_t(i%each));}catch(...){}      // left for first sight, as before
        }
    };
    std::vector<std::thread> crew;
    for(unsigned k=1,n=std::min(16u,std::max(1u,std::thread::hardware_concurrency()));k<n;++k)crew.emplace_back(work);
    work();for(auto& t:crew)t.join();
    std::fprintf(stderr,"PERI_FORMS: %d crown forms, %.2f s, %ld MiB\n",rows*each,std::chrono::duration<double>(std::chrono::steady_clock::now()-begun).count(),civtrim::held()-before);
}
// The leaves of a near tree and the tufts at the feet are facts of their kind as
// well. The startup pictures are 36 lines high: a shoot must be within about 6 of
// its own radii there before its fine sheets are asked for, against 87 at 720
// lines, so hardly any startup picture makes them. The first piece near a tree built them
// one by one while every other thread that met the same kind waited. Make all here.
inline void civ_leaves(){
    using Garden=peri::geo::Garden;using Sprays=Garden::Sprays;using Models=Garden::Scaffold;
    constexpr int shoots=8*Sprays::variants,swards=Garden::Sward::variants,stands=8,trees=Models::models;
    const auto begun=std::chrono::steady_clock::now();const long before=civtrim::held();
    std::atomic<int> next{0},left{0};
    const auto work=[&]{
        for(int i;(i=next.fetch_add(1))<shoots+swards+stands+trees;)try{      // the longest first
            int k=i;
            if(k<shoots){const int form=k/Sprays::variants,variant=k%Sprays::variants;(void)Sprays::relief(form,variant,Sprays::brick(form,variant)->skeleton);continue;}
            k-=shoots;if(k<swards){(void)Garden::Sward::model(uint32_t(k));continue;}
            k-=swards;if(k<stands){(void)Garden::GrassStand::model(unsigned(k));continue;}
            k-=stands;const bool birch=k/Models::diversity==8;      // the last row, as in civ_forms
            (void)Garden::TreeRange::envelope(birch?7:k/Models::diversity,uint32_t(k%Models::diversity),birch?uint8_t(peri::geo::crownPopulation::ecotype|peri::geo::birch::line):uint8_t(0));
        }catch(...){left.fetch_add(1);}      // made at first sight, as before
    };
    std::vector<std::thread> crew;
    for(unsigned k=1,n=std::min(16u,std::max(1u,std::thread::hardware_concurrency()));k<n;++k)crew.emplace_back(work);
    work();for(auto& t:crew)t.join();
    malloc_trim(0);      // each thread held some 32 MB of drafts
    std::fprintf(stderr,"PERI_LEAVES: %d shoots, %d tufts, %d stands, %d bounds, %d left, %.2f s, %ld MiB\n",shoots,swards,stands,trees,left.load(),std::chrono::duration<double>(std::chrono::steady_clock::now()-begun).count(),civtrim::held()-before);
}
extern "C" bool peri_civ_prepare(){
    civ_forms();
    civ_leaves();
    // Build the immutable weather volume once, before a camera can
    // enter sky() inside a render team. There the inner OpenMP work
    // would be serial and every ray would wait on the same static.
    // Preparation of the town index and the volume are independent.
    // Keep the worker's own team settings and join before admission.
#ifdef _OPENMP
    const int lanes=std::min(4,omp_get_max_threads());
#else
    const int lanes=1;
#endif
    auto atmosphere=std::async(std::launch::async,[lanes]{
#ifdef _OPENMP
        omp_set_num_threads(lanes);
#endif
        const auto* path=std::getenv("PERI_NEAR_SKY");
        if(!path||!*path)return true;
        const auto begun=std::chrono::steady_clock::now();
        try{
            if(!peri::nearsky::there())return false;
        }catch(const std::exception& e){
            std::fprintf(stderr,"PERI_NEAR_SKY preparation failed: %s\n",e.what());
            return false;
        }
        const auto elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-begun);
        std::fprintf(stderr,"PERI_NEAR_SKY ready in %.2f s on %d lanes\n",elapsed.count(),lanes);
        return true;
    });
    if(!::civ::on())return atmosphere.get();
#ifdef CIV_HAS_CABLE
    // Nothing is shared between the elevator and the places; it only reads settings. An exception waits here for join() and is thrown again on this thread.
    struct Beside {std::thread run;double t=0;std::exception_ptr bad;bool on=false;~Beside(){if(run.joinable())run.join();}} beside;
    if(const char* q="1";q&&*q=='1'){beside.on=true;beside.run=std::thread([&beside]{try{beside.t=peri::cabledraw::warm();}catch(...){beside.bad=std::current_exception();}});}
#endif
    // The ways of the ships need their own files and nothing of the places, and take one core many seconds. The planting, when all places stand, waits for the landing fields.
    auto ships=std::async(std::launch::async,[]{if(peri::traffic::on())(void)peri::traffic::clearings(0);});
    bool good=civcity::prepareAll();ships.get();peri::civcitydraw::settle();std::vector<std::shared_ptr<const civcity::View>> places;if(good)places=peri::civcitydraw::warmLamps();
    // Made once and kept, and until now by the first picture that knows the local ground, one thread making and all others waiting:
    // the register of dug soil, the far files, and of every town with small lamps its file of points and their tree.
    if(good){
        const auto clock=[]{return std::chrono::steady_clock::now();};const auto ms=[](auto a,auto b){return std::chrono::duration<double,std::milli>(b-a).count();};
        const auto t0=clock();std::vector<std::shared_ptr<const civcity::View>> far;bool seen[5]{};int body=0;double m[3],half=0;
        for(int k=0;civcity::placeAt(k,body,m,half);++k){
            if(body<0||body>4||seen[body])continue;seen[body]=true;
            // From twice the planet's radius, looking away from it: no town of light is in sight, the others answer from any distance.
            const double r=std::sqrt(m[0]*m[0]+m[1]*m[1]+m[2]*m[2]);if(!(r>0))continue;const double u[3]={m[0]/r,m[1]/r,m[2]/r};
            const bool pole=std::abs(u[1])>.999;double e[3]={pole?1:u[2],0,pole?0:-u[0]};      // along the ground, east by the planet's axis
            const double l=std::sqrt(e[0]*e[0]+e[1]*e[1]+e[2]*e[2]);for(double& q:e)q/=l;
            Camera c{};c.w=64;c.h=32;c.time=20297;c.tanHalf=.55f;c.nearBody=body;for(int i=0;i<3;++i)c.nearEye[i]=2*m[i]*1e-6;
            c.forward={float(u[0]),float(u[1]),float(u[2])};c.right={float(e[0]),float(e[1]),float(e[2])};
            c.up={float(e[1]*u[2]-e[2]*u[1]),float(e[2]*u[0]-e[0]*u[2]),float(e[0]*u[1]-e[1]*u[0])};
            // Day, evening and night: the three hours the lamps of a town know.
            for(int hour=0;hour<3;++hour){float sun[3];for(int i=0;i<3;++i)sun[i]=float(hour?(-u[i]+(hour==1?e[i]:-e[i]))*std::sqrt(.5):u[i]);for(auto& v:civcity::faraway(c,sun,sun,.0046f,.0046f,nullptr))far.push_back(std::move(v));}
        }
        std::atomic<size_t> next{0};const auto lamps=[&]{for(size_t i;(i=next.fetch_add(1))<far.size();)try{
            civcity::Rays r{};float back[civcity::most]{},add[3][civcity::most]{},metres[civcity::most]{};civcity::points(*far[i],r,0,0,back,true,add,metres);}catch(...){}};      // no ray: only what all rays need. Failed: left for first sight, as before
        std::vector<std::thread> crew;for(size_t k=0,n=std::min<size_t>(far.size(),std::max(1u,std::thread::hardware_concurrency()));k<n;++k)crew.emplace_back(lamps);
        const auto t1=clock();peri::civcitydraw::bedsoil::Eye{}.start(Camera{});const auto t2=clock();
        for(auto& t:crew)t.join();
        std::fprintf(stderr,"PERI_CIV before the first ground: soil register %.1f ms, small lamps of %zu towns and hours, all %.1f ms\n",ms(t1,t2),far.size(),ms(t0,clock()));
    }
#ifdef CIV_HAS_CABLE
    if(beside.on){beside.run.join();if(beside.bad)std::rethrow_exception(beside.bad);}const double t=beside.on?beside.t:peri::cabledraw::warm();if(t<0)good=false;if(t)std::fprintf(stderr,"PERI_CIV elevator: %s, %.1f s\n",t<0?"FAILED":"ready",t);
#endif
    if(!atmosphere.get())return false;
    peri::starttables::all();
    if(good)peri::towntables::all(places);places.clear();
    malloc_trim(0);civtrim::begin();return good;
}
extern "C" const char* peri_civ_report(){return civcity::report();}
// Called after the last foreground picture. All camera and place registries
// are still alive. These jobs are speculative, never camera deliveries.
extern "C" void peri_civ_shutdown(){
    peri::civcitydraw::Lamps::Ahead::shutdown();
    std::fputs("PERI_CIV joined lamps ahead\n",stderr);
    civtrim::trimmer.stop();
    std::fputs("PERI_CIV joined trim guard\n",stderr);
    peri::civcitydraw::Lamps::Cells::shutdown();
    std::fputs("PERI_CIV joined lamp queue\n",stderr);
    peri::geo::coastal::Ahead::shutdown();
    std::fputs("PERI_CIV joined coastal queue\n",stderr);
    peri::geo::shadeworld::Foresight::shutdown();
    std::fputs("PERI_CIV joined pages ahead\n",stderr);
}
// The helpers above work in stores that are built on first use, many of them
// after the helper started, and the program takes those down first. An atexit
// handler set when a helper starts is therefore too late. What belongs to the
// main thread ends before anything static does, on return from main and on
// exit() alike: so they are stopped and joined there. Reached from the main
// thread only, by the initializer below, or the end of any drawing thread
// would stop them. Stopping twice does nothing.
inline void civ_stop_before_statics(){
    struct End {~End(){peri_civ_shutdown();}};
    static thread_local End end;(void)end;
}
[[maybe_unused]] static const bool civ_stops_before_statics=(civ_stop_before_statics(),true);
