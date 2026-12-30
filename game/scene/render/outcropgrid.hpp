#pragma once
// Inside peri::geo::strata. Immutable body-space pages reuse exact
// polytope geometry along a flight. The primary projection, shadow bins,
// fades and visibility tests still run at every new camera pose.
struct OutcropPage {
    static constexpr int side=12;
    static constexpr int floor(int i){return i>=0?i/side:-((side-1-i)/side);}
    struct Cell {int i; Site site;};
    struct Group {std::once_flag ready;std::unique_ptr<Polytope[]> pieces;};
    int begin[side+1];
    std::vector<Cell> cells;
    std::unique_ptr<Group[]> groups;
    std::once_flag ready;
    int id,layer,axis,x,y;
    bool positive;
    double radius;
    // Each column visits exactly the original five radial neighbours.
    // Reject empty strata in parallel, then emit the surviving sites in
    // column-major, increasing-depth order. The scalar picker retains
    // every tie, barycentric derivative, geological and terrace test.
    struct Sweep {
        static constexpr int lanes=sizeof(I)/sizeof(double);
        using Real=double __attribute__((vector_size(lanes*sizeof(double))));
        using Int=int __attribute__((vector_size(lanes*sizeof(int))));
        using Hash=uint32_t __attribute__((vector_size(lanes*sizeof(uint32_t))));
        static inline Hash mix(Hash q){
            q^=q>>16;q*=0x7feb352du;
            q^=q>>15;q*=0x846ca68bu;return q^(q>>16);
        }
        static inline Real jitter(Hash q){
            return __builtin_convertvector(mix(q)>>8,Real)*(.72/16777216.);
        }
        static_assert(lanes==4||lanes==8);
    };
    void create(){
        using Hash=Sweep::Hash;
        using Int=Sweep::Int;
        using Real=Sweep::Real;
        constexpr int lanes=Sweep::lanes;
        int a=(axis+1)%3,b=(axis+2)%3;
        const double cell=spacing[layer],r=radius;
        const double bound=chance[id][layer]*(id==4?3.04:1.55);
        const auto limit=uint32_t(std::min(16777216.,bound*16777216.+2.));
        const uint32_t salt=(lithicSeed[id]+layer*17)*0x4ab127ddu;
        const double low=r-.305*cell,high=r+.305*cell;
        for(int v=0;v<side;v++){
            begin[v]=int(cells.size());
            const int j=y*side+v;
            double w=(j+.5)*cell;
            for(int part=0;part<side;part+=lanes){
                Int column[3],base;
                for(int p=0;p<lanes;p++){
                    int i=x*side+part+p;
                    double u=(i+.5)*cell;
                    double z=std::copysign(std::sqrt(std::max(0.,r*r-u*u-w*w)),positive?1.:-1.);
                    column[a][p]=i;column[b][p]=j;
                    column[axis][p]=base[p]=int(std::floor(z/cell))-2;
                }
                constexpr uint32_t pitch[]={pitchX,pitchY,pitchZ};
                Hash h=Hash(column[0])*uint32_t(pitchX)+Hash(column[1])*uint32_t(pitchY)+
                       Hash(column[2])*uint32_t(pitchZ)+salt;
                uint64_t active=0;
                for(int k=0;k<5;k++,h+=pitch[axis],column[axis]+=1){
                    auto allowed=(Sweep::mix(h)>>8)<limit;
                    int any=0;
                    for(int p=0;p<lanes;p++)any|=int(allowed[p]);
                    if(!any)continue;
                    Real x=(__builtin_convertvector(column[0],Real)+.14+Sweep::jitter(h+1))*cell;
                    Real y=(__builtin_convertvector(column[1],Real)+.14+Sweep::jitter(h+2))*cell;
                    Real z=(__builtin_convertvector(column[2],Real)+.14+Sweep::jitter(h+3))*cell;
                    Real d=x*x+y*y+z*z;
                    auto inside=(d>low*low)&(d<high*high);
                    for(int p=0;p<lanes;p++)active|=(uint64_t(inside[p])&uint64_t(allowed[p])&1)<<(5*p+k);
                }
                if(part+lanes>side)active&=(1ull<<(5*(side-part)))-1;
                while(active){
                    int bit=__builtin_ctzll(active);active&=active-1;
                    int i=x*side+part+bit/5;
                    int index[3];index[axis]=base[bit/5]+bit%5;index[a]=i;index[b]=j;
                    Site site;
                    if(!site.pick(id,layer,index[0],index[1],index[2],r))continue;
                    cells.push_back({i,site});
                }
            }
        }
        begin[side]=int(cells.size());
        groups.reset(new Group[cells.size()]);
    }

    const Polytope* pieces(int i){
        auto& g=groups[i];
        std::call_once(g.ready,[&,i]{
            auto s=cells[i].site;
            s.prepare(radius);
            g.pieces.reset(new Polytope[s.count]);
            for(int t=0;t<s.count;t++)g.pieces[t].form(s,t,radius);
        });
        return g.pieces.get();
    }
    static std::shared_ptr<OutcropPage> acquire(int id,int k,int axis,bool positive,int x,int y,double r){
        // Bounded set associative storage. A request holds its
        // own shared reference across concurrent eviction and filling.
        struct Entry {uint64_t used=0;std::shared_ptr<OutcropPage> data;};
        struct Set {std::mutex guard;uint64_t clock=0;Entry entries[8];};
        static Set sets[256];
        unsigned h=uint32_t(x)*pitchX+uint32_t(y)*pitchY+unsigned(id+7*k+axis*61+positive*241)*pitchZ;
        auto& set=sets[mixHash(h)&255];
        std::shared_ptr<OutcropPage> page;
        {
            std::lock_guard<std::mutex> hold(set.guard);
            Entry* old=&set.entries[0];
            for(auto& slot:set.entries){
                auto p=slot.data.get();
                if(p&&p->x==x&&p->y==y&&p->id==id&&p->layer==k&&p->axis==axis&&p->positive==positive&&p->radius==r){
                    page=slot.data;slot.used=++set.clock;break;
                }
                if(slot.used<old->used)old=&slot;
            }
            if(!page){
                page=std::make_shared<OutcropPage>();
                page->x=x;page->y=y;page->id=id;page->layer=k;page->axis=axis;
                page->positive=positive;page->radius=r;
                old->data=page;old->used=++set.clock;
            }
        }
        std::call_once(page->ready,[&]{page->create();});
        return page;
    }
};
