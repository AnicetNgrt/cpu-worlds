#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

// Include after core.h and work-grid.hpp.
namespace work_grid {
// Cost is private to one worker. The only history is one rectangular task
// layout, its radial projection and one measured service time per task.
// No pixels, actor state or dependencies between cameras are retained.
class Demand {
    struct Projection {
        int body=-1;
        unsigned left=0,right=0,top=0,bottom=0;
        float tanHalf=0;
        double time=0,radius=0,normal[3]{};
        bool follows(const Projection& p) const {
            if(body!=p.body||left!=p.left||right!=p.right||top!=p.top||bottom!=p.bottom||
               tanHalf!=p.tanHalf||time<p.time||time-p.time>1.||std::abs(radius-p.radius)>1.e-6)return false;
            const double tolerance=double(tanHalf)/1080.;
            for(unsigned k=0;k<3;k++)if(std::abs(normal[k]-p.normal[k])>tolerance)return false;
            return true;
        }
    };
    static constexpr unsigned limit=512;
    Projection prior;
    uint32_t usec[limit]{};
    unsigned active=0,previous=0;
    bool summed=false;
    unsigned strategy=[](){
        const char* text=std::getenv("PERI_GRID_DEMAND");
        if(text&&text[0]&&!text[1]&&(text[0]=='1'||text[0]=='2'||text[0]=='3'))return unsigned(text[0]-'0');
        return 0u;
    }();
public:
    // Only the submitting thread calls reset and arrange. All work from
    // the previous command has joined before these counters are read.
    void reset(){previous=active;active=0;summed=false;}
    bool arrange(std::vector<Task>& jobs,const Camera& c,unsigned x0,unsigned x1,unsigned y0,unsigned y1,unsigned teams){
        if(!strategy||teams<2||teams>32||jobs.empty()||jobs.size()>limit||c.w!=1920||c.h!=1080||
           c.nearBody<0||c.nearBody>=5||!(c.tanHalf>0.f))return false;
        for(auto& q:jobs)if(!q.x1||q.height!=Queue::dy)return false;
        const double x=c.nearEye[0],y=c.nearEye[1],z=c.nearEye[2];
        const double length=std::sqrt(x*x+y*y+z*z);
        if(!(length>0.))return false;
        auto proj=[&](Vec v){return (v.x*x+v.y*y+v.z*z)/length;};
        Projection now{c.nearBody,x0,x1,y0,y1,c.tanHalf,c.preciseTime(),length,
                       {proj(c.right),proj(c.up),proj(c.forward)}};
        active=unsigned(jobs.size());
        for(unsigned k=0;k<active;k++)jobs[k].key=k;
        const bool same=previous==active&&now.follows(prior);
        prior=now;
        if(!same)return false;
        // Order only disjoint rectangles. Their original band counters
        // still fence RGB conversion. Equal costs keep Morton order.
        uint64_t sum=0;
        if(strategy==2)for(unsigned j=0;j<active;++j)sum+=usec[j];
        const auto rate=[&](unsigned j){
            return uint64_t(usec[j])*active>=sum?usec[j]:0u;
        };
        std::sort(jobs.begin(),jobs.end(),[&](const Task& a,const Task& b){
            auto u=rate(a.key),v=rate(b.key);
            return u==v?a.key<b.key:u>v;
        });
        if(strategy==3){
            // Compare the two orders on the same recorded workloads. Skip
            // changes below one millisecond or two percent of command time.
            // Neither order affects the per-band readiness counts.
            auto finish=[&](bool sorted){
                uint64_t end[32]{};
                for(unsigned j=0;j<active;++j){
                    auto first=std::min_element(end,end+teams);
                    *first+=usec[sorted?jobs[j].key:j];
                }
                return *std::max_element(end,end+teams);
            };
            const auto nominal=finish(false),reordered=finish(true);
            if(nominal<=reordered+std::max<uint64_t>(1000,nominal/50)){
                std::sort(jobs.begin(),jobs.end(),[](const Task& a,const Task& b){return a.key<b.key;});
                return false;
            }
        }
        return true;
    }
    // Rectangles in parts (Queue::split): the cost of a rectangle is the sum of its parts, which different threads draw. Call after arrange, before drawing.
    void parts(){summed=true;for(unsigned j=0;j<active;++j)usec[j]=0;}
    void record(const Task& q,uint32_t duration){
        if(!active)return;
        if(summed)__atomic_fetch_add(&usec[q.key],duration,__ATOMIC_RELAXED);
        else usec[q.key]=duration;
    }
};
}
