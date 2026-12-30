#pragma once
// Included at the end of scene.cpp, after start-tables.hpp and before
// civ-prepare.hpp. What the first picture of a town used to make for that town
// while every other thread waited: made here for every loaded place, before the
// first connection, side by side over places and kinds. Same functions, same
// results. Nothing here depends on a camera, a clock or the weather, except the
// frame of the ground under a town, which takes its lens from whoever asks first.
//
// Bed forms are not here: the place asks for each of its forms once while it is
// built. Nor are the hours of the small lamps' points: civ-prepare.hpp asks for
// three of them just before.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <functional>
#include <memory>
#include <thread>
#include <utility>
#include <vector>
namespace peri::towntables {
inline void all(const std::vector<std::shared_ptr<const civcity::View>>& places){
    using City=civcitydraw::City;using Lamps=civcitydraw::Lamps;using CivVines=geo::Garden::CivVines;using CivFar=geo::Garden::CivFar;
    enum Kind {cuts,sky,table,ground,hours,soil,leaves,walls,rivers,edges,kinds};
    static const char* const word[kinds]={"land cuts","stored sky","lamp tables","ground from above","lamp lists of the other hours","soil of beds","leaves over beds","climbers","rivers by tile","water edges"};
    using clock=std::chrono::steady_clock;
    const auto since=[](clock::time_point t){return std::chrono::duration<double,std::milli>(clock::now()-t).count();};
    const auto begun=clock::now();const long before=civtrim::held();
    struct Job {int kind,place;std::function<void()> make;};std::vector<Job> jobs;
    std::atomic<int> made[kinds]{};std::atomic<size_t> grown{0};
    const auto* plant=civ::growthSlot().load(std::memory_order_acquire);

    // The readers of the water stay until all is done; setting one up marks this thread with the place, so the mark is put back.
    struct Water {std::unique_ptr<City> city;civwash::Reader ask;};std::vector<std::unique_ptr<Water>> water;std::unique_ptr<geo::Frame> any;
    const int was=civcitydraw::here;const auto domeWas=civcitydraw::vesperDome;
    for(size_t n=0;n<places.size();++n){
        const auto& v=places[n];if(!v)continue;const int number=civcity::numberOf(*v),at=int(n);int body=0;double m[3]{},half=0;const bool known=civcity::placeAt(number,body,m,half);
        const double far=std::sqrt(m[0]*m[0]+m[1]*m[1]+m[2]*m[2]);
        jobs.push_back({cuts,at,[&,v]{if(const char* name=civcity::setting(*v,"PERI_CIV_PLACE")){(void)cutland::Cuts::of(name);++made[cuts];}}});
        jobs.push_back({table,at,[&,v]{made[table]+=bool(Lamps::tableOf(*v));}});
        jobs.push_back({hours,at,[&,number]{Lamps::Ahead::get().now(number);++made[hours];}});
        if(!known||!(far>0))continue;
        // Not before the beds of its world are there: "none" is an answer for good.
        if(civ::SkyStore::folder()&&plant&&(body==0||civ::ring::shift()))jobs.push_back({sky,at,[&,v,body]{City t;t.view=v;t.body=body;made[sky]+=t.storedSky()!=nullptr;}});
        if(City::landSteps()&&body!=1)jobs.push_back({ground,at,[&,number,body,far,m0=m[0],m1=m[1],m2=m[2]]{
            Camera c{};c.w=1920;c.h=1080;c.tanHalf=.55f;c.time=20297;c.nearBody=body;const double p[3]={m0,m1,m2};for(int k=0;k<3;++k)c.nearEye[k]=p[k]*1e-6;
            (void)City::groundOf(number,body,p,far,c);++made[ground];}});
        if(body!=0)continue;
        if(!any)any=civwash::above(m);
        auto w=std::make_unique<Water>();w->city=std::make_unique<City>();w->city->view=v;w->city->body=0;Camera c{};c.w=1920;c.h=1080;c.tanHalf=.55f;c.time=20297;c.nearBody=0;for(int k=0;k<3;++k)c.nearEye[k]=(m[k]+m[k]/far*300)*1e-6;
        if(!w->city->wash(w->ask,*any,c,20297.))continue;
        // The rivers within 344 m of the middle, in tiles of 16 m, at the height of their own water. Edges where the answer comes from
        // what never moves; elsewhere people and boats of the moment have a part in it, and the first picture asks as before.
        const civwash::Reader* ask=&w->ask;water.push_back(std::move(w));const int reach=int(std::ceil(std::min(half>0?half:344.,344.)/civwash::side));
        for(int z=-reach;z<reach;++z)jobs.push_back({rivers,at,[&,ask,z,reach]{
            civcitydraw::here=0;
            for(int x=-reach;x<reach;++x){
                const civwash::Stream* s=ask->tile(x,z,.5*civwash::bank);++made[rivers];if(s->dry)continue;
                const int layer=int(std::floor(double(s->mean.level)/civwash::bank));if(layer){s=ask->tile(x,z,(layer+.5)*civwash::bank);if(s->dry)continue;}
                if(ask->still&&civwash::fields().bytes<civwash::limit()/2){(void)ask->field(x,z,layer);++made[edges];}
            }}});
    }
    civcitydraw::here=was;civcitydraw::vesperDome=domeWas;

    if(plant){
        civcitydraw::bedsoil::Eye eye;eye.start(Camera{});
        if(const civcitydraw::bedsoil::Census* map=eye.source){
            const size_t n=map->chart.plots.size();
            for(size_t from=0;from<n;from+=64)for(int kind:{int(soil),int(leaves)})jobs.push_back({kind,-1,[&,map,from,n,kind]{
                for(size_t i=from;i<std::min(n,from+64);++i){civ::soil::Match q;q.bed=map->chart.plots[i];q.index=unsigned(i);if(kind==soil)(void)map->read(q);else (void)map->canopy(q);++made[kind];}}});
        }
        // Half of the room all climbers share: no picture's walls are pushed out for these.
        const size_t n=plant->vines.size();
        for(size_t from=0;from<n;from+=16)jobs.push_back({walls,-1,[&,plant,from,n]{
            for(size_t i=from;i<std::min(n,from+16);++i){
                if(grown.load()>=civ::wallBytes()/2)return;const auto& v=plant->vines[i];const auto s=CivVines::shoots(v,1.e6f);grown+=CivVines::weigh(*s);
                if(!s->leaves.empty())std::call_once(s->directionsReady,[&]{CivFar::directions(v,*s,s->leafAxis,s->leafArea);});++made[walls];
            }}});
    }

    std::vector<double> took(jobs.size(),0.);std::atomic<size_t> next{0};std::atomic<int> left{0};
    const auto work=[&]{for(size_t i;(i=next.fetch_add(1))<jobs.size();){const auto t=clock::now();try{jobs[i].make();}catch(...){left.fetch_add(1);}took[i]=since(t);}};      // failed: made at first sight, as before
    {std::vector<std::thread> crew;for(unsigned k=0,n=std::min(16u,std::max(1u,std::thread::hardware_concurrency()));k<n;++k)crew.emplace_back(work);for(auto& t:crew)t.join();}
    const double whole=since(begun);

    std::vector<std::pair<double,std::pair<int,int>>> sum;
    for(size_t i=0;i<jobs.size();++i){const std::pair<int,int> of{jobs[i].kind,jobs[i].place};auto s=std::find_if(sum.begin(),sum.end(),[&](const auto& q){return q.second==of;});if(s==sum.end())sum.push_back({took[i],of});else s->first+=took[i];}
    std::sort(sum.begin(),sum.end(),[](const auto& a,const auto& b){return a.first>b.first;});
    std::fprintf(stderr,"PERI_TOWN_TABLES: %zu places, %d left, %.0f ms, %ld MiB; made",places.size(),left.load(),whole,civtrim::held()-before);
    for(int k=0;k<kinds;++k)std::fprintf(stderr,"%s %s %d",k?",":"",word[k],made[k].load());
    std::fputs("; slowest, thread ms:",stderr);
    for(size_t i=0;i<std::min<size_t>(5,sum.size());++i)std::fprintf(stderr,"%s %s%s%s %.0f",i?",":"",word[sum[i].second.first],sum[i].second.second<0?"":" of ",sum[i].second.second<0?"":civcity::nameOf(*places[size_t(sum[i].second.second)]),sum[i].first);
    std::fputs("\n",stderr);
}
}
