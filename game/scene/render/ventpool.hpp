#pragma once
// The existing tile workers claim disjoint runs of the conduit
// lattice. Publication waits on the per-run once flags. Reduction is
// always in lattice order, irrespective of how many workers arrive.
    static constexpr int stripe=8,jobs=3*stripe;
    std::once_flag prepared,ready[jobs];
    std::unique_ptr<Eruptions> slice[jobs];
    std::atomic<int> next{0};
    std::atomic<bool> complete{false};
    bool same(const Camera& c)const{
        return weatherVersion==transport::Wind::version()&&view.w==c.w&&view.h==c.h&&
            // The plume birth clock and jet use the shutter residual.
            view.time==c.time&&view.preciseTime()==c.preciseTime()&&view.tanHalf==c.tanHalf&&
            // The projected ash columns and their incident light
            // also depend on the sun at this physical shutter.
            (!ephemeris::enabled()||ephemeris::solarFrame(view).date(view.preciseTime())==
                                    ephemeris::solarFrame(c).date(c.preciseTime()))&&
            !std::memcmp(&view.forward,&c.forward,sizeof(Vec))&&
            !std::memcmp(&view.right,&c.right,sizeof(Vec))&&
            !std::memcmp(&view.up,&c.up,sizeof(Vec))&&
            !std::memcmp(view.nearEye,c.nearEye,3*sizeof(double));
    }
    void assist(){
        if(complete.load(std::memory_order_acquire))return;
        auto work=[&](int i){
            std::call_once(ready[i],[&]{
                constexpr int cut[stripe+1]={-5,-3,-2,-1,0,1,2,4,6};
                int k=i%stripe;
                auto& item=slice[i];
                item=std::make_unique<Eruptions>();
                item->view=view;
                item->source(view,2+(i/stripe)*3,cut[k],cut[k+1]);
            });
        };
        for(;;){
            int i=next.fetch_add(1,std::memory_order_relaxed);
            if(i>=jobs)break;
            work(i);
        }
        for(int i=0;i<jobs;++i)work(i);
        std::call_once(prepared,[this]{
            size_t particles=0,lights=0,vents=0;
            for(auto& q:slice){
                particles+=q->parcels.size();
                lights+=q->sources.size();
                vents+=q->events.size();
            }
            parcels.reserve(particles);lighting.resize(particles);
            sources.reserve(lights);events.reserve(vents);
            auto add=[](auto& out,const auto& part){
                out.insert(out.end(),part.begin(),part.end());
            };
            for(auto& q:slice){
                for(auto& p:q->parcels)p.layer+=layer;
                layer+=q->layer;
                std::copy(q->lighting.begin(),q->lighting.end(),lighting.begin()+parcels.size());
                add(shadow.particles,q->shadow.particles);
                add(parcels,q->parcels);
                add(sources,q->sources);
                add(events,q->events);
                q.reset();
            }
            shadow.prepare();
            stride=(view.w+binWidth-1)/binWidth;
            tiles.resize(stride*((view.h+binHeight-1)/binHeight));
            for(unsigned id=0;id<parcels.size();++id){
                const auto& p=parcels[id];
                for(int y=p.lo/binHeight;y*binHeight<p.hi;++y)
                    for(int x=std::max(0,p.left-15)/binWidth;x*binWidth<p.right;++x)
                        tiles[y*stride+x].push_back(id);
            }
            complete.store(true,std::memory_order_release);
        });
    }
    static std::shared_ptr<const Eruptions> get(const Camera& c){
        if(c.nearBody==0){if(!volcano::enabled()||!volcano::smoking(0,planets[0][0]*1.e6,c.nearEye))return nullptr;}
        else if(c.nearBody!=3||types[3][8]!=13)return nullptr;
        struct Slot {std::shared_ptr<Eruptions> p;uint64_t used=0;};
        static Slot slots[8];
        static std::mutex guard;
        static uint64_t clock=0;
        std::shared_ptr<Eruptions> item;
        {
            std::lock_guard<std::mutex> hold(guard);
            Slot* next=slots;
            for(auto& slot:slots){
                if(slot.p&&slot.p->same(c)){next=&slot;break;}
                if(slot.used<next->used)next=&slot;
            }
            if(!next->p||!next->p->same(c)){
                next->p=std::make_shared<Eruptions>();
                next->p->view=c;
                next->p->weatherVersion=transport::Wind::version();
            }
            next->used=++clock;
            item=next->p;
        }
        item->assist();
        return item;
    }
