// The same roots used by the near-field generator, gathered on demand
// from visible receivers. The geographic bank is immutable. It holds
// no observer, solar direction, weather, coverage or animated fields.
struct StandOptics {
    // Each geographic block bins projected crown moments. The solar
    // and eye rays test the same actual trees, integrated over the
    // pixel footprint in the plane normal to each respective ray.
    static constexpr int bins=14;
    static constexpr float cell=float(TreeRange::width/bins);
    static constexpr double R=planets[0][0]*1.e6;
    static float dim(Vec a,int i){return i?i==1?a.y:a.z:a.x;}
    // Separate bands of centre height. They are packed together
    // inside each geographic region. Near the zenith, one lookup
    // still visits all bands and no angular cache is needed.
    static constexpr int bands=2;
    static constexpr float centers[bands]={8.75f,22.f};
    struct Crown {
        Vec center,axis;
        float r2,l2,inverse;
    };
    // What stands round a crown: in each of six directions the tree that
    // hides most of the sky there, by its distance and the height of its top.
    struct Around {
        static constexpr int sides=6;
        static constexpr float open=1.e4f;
        float near[sides],top[sides];
        float low=0.f,slope=0.f,foot=1.f;      // the open sky at two heights of the crown, see settle()
        Around(){for(int i=0;i<sides;i++){near[i]=open;top[i]=-open;}}
        static float weight(float near,float top){return top-.7f*near;}
        // The share that a neighbour hides of a light that climbs by `rise` for each metre, at a point `y` above the
        // foot and `out` metres towards that light. A crown thins out upwards, so its shade begins softly.
        float hidden(int side,float y,float out,float rise)const{
            return smooth1((top[side]-y-std::max(0.f,near[side]-out)*rise+1.2f)*.22f);
        }
        float hidden(float turn,float y,float out,float rise)const{
            const int a=std::min(sides-1,int(turn)),b=a+1<sides?a+1:0;const float t=turn-a;
            return hidden(a,y,out,rise)*(1.f-t)+hidden(b,y,out,rise)*t;
        }
        // The sky that is left there: the mean over the six sides at half height of the sky.
        void settle(float middle,float half){
            const auto open=[&](float y){float sum=0.f;for(int i=0;i<sides;i++)sum+=hidden(i,y,0.f,1.f);return 1.f-sum/sides;};
            low=middle-.6f*half;foot=open(low);slope=(open(middle+.6f*half)-foot)/std::max(.1f,1.2f*half);
        }
        float sky(float y)const{return std::clamp(foot+slope*(y-low),0.f,1.f);}
    };
    struct Pigment {Vec power,normal;uint32_t form,climate;const CrownForms::SunStudy* study;Vec bend,up;float height,level,leaves;Around around;};
    struct Context {
        double eye[3];
        int axis,sign;
        const Camera& camera;
        float air;
        Context(const Garden& garden):camera(garden.view),air(garden.crownSeason){
            const auto& c=camera;
            for(int i=0;i<3;i++)eye[i]=c.nearEye[i]*1.e6;
            axis=std::abs(eye[0])>std::abs(eye[1])?(std::abs(eye[0])>std::abs(eye[2])?0:2):
                  (std::abs(eye[1])>std::abs(eye[2])?1:2);
            sign=eye[axis]<0?-1:1;
        }
    };
    // Test a native packet of crowns at once. The result still enters
    // the column in geographic order, with the original float rounding.
#if defined(__AVX512F__)
    static constexpr int width=16,span=4;
    using Packet=float __attribute__((vector_size(64)));
    static unsigned nearby(Packet r){
        return _mm512_cmp_ps_mask(r,_mm512_set1_ps(1.f),_CMP_LT_OQ);
    }
    static unsigned positive(Packet v){
        return _mm512_cmp_ps_mask(v,_mm512_setzero_ps(),_CMP_GT_OQ);
    }
    static unsigned inside(Packet ahead,Packet gate){
        return _mm512_cmp_ps_mask(ahead,_mm512_set1_ps(-.8f),_CMP_GE_OQ)&
               _mm512_cmp_ps_mask(gate,_mm512_setzero_ps(),_CMP_GT_OQ);
    }
    static Packet root(Packet x){return _mm512_sqrt_ps(x);}
    static int highest(Packet v){return __builtin_ctz(_mm512_cmp_ps_mask(v,_mm512_set1_ps(_mm512_reduce_max_ps(v)),_CMP_EQ_OQ));}
#else
    static constexpr int width=8,span=3;
    using Packet=float __attribute__((vector_size(32)));
    static unsigned nearby(Packet r){
        return unsigned(__builtin_ia32_movmskps256((Packet)(r<1.f)));
    }
    static unsigned positive(Packet v){
        return unsigned(__builtin_ia32_movmskps256((Packet)(v>0.f)));
    }
    static unsigned inside(Packet ahead,Packet gate){
        return unsigned(__builtin_ia32_movmskps256((Packet)((ahead>=-.8f)&(gate>0.f))));
    }
    static Packet root(Packet x){return __builtin_ia32_sqrtps256(x);}
    static int highest(Packet v){int n=0;for(int k=1;k<width;k++)if(v[k]>v[n])n=k;return n;}
#endif
    static Packet blendEdge(Packet x){
        x=x<0.f?0.f:x>1.f?1.f:x;
        return x*x*(3.f-2.f*x);
    }
    struct Group {
        Packet x,y,z,r2,l2,u,v,w,inverse;
    };
    // Collect neighbours once per region. The two masks retain the
    // exact fine-bin rectangle of each crown, including chart margins.
    static constexpr int regions=(bins+span-1)/span;
    struct Slots {
        std::array<uint16_t,width> id;
        uint16_t x[span]{},y[span]{};
        uint16_t layer[bands]{};
        // Prefixes of the same group below 4, 6, 8, 10 and 12 m.
        // The last entry always contains every member. No sorting.
        uint16_t small[6]{};
    };
    static_assert(9*TreeRange::side*TreeRange::side*5<65536);
    using Source=StandResidency<TreeRange::Tile>;
    static Source& sources(){static Source data;return data;}
    static Source::Roots roots(int axis,int sign,int x,int y,Vec sun){
        // A projected tile may already own the roots beyond the nominal
        // local cache. Hold a strong reference while the page reads them.
        if(auto held=TreeRange::Aside::get(axis,sign,x,y);held&&held->matches(axis,sign,x,y))
            return Source::Roots(held);
        // Aside keys use three face bits at 60..62. Standalone worlds
        // without civic beds use a separate namespace before publication.
        const bool published=civ::growthSlot().load(std::memory_order_acquire)!=nullptr;
        const uint64_t key=TreeRange::Aside::key(axis,sign,x,y)|(uint64_t(published)<<63);
        if(auto hot=sources().find(key,axis,sign,x,y))return hot;
        auto fresh=TreeRange::local(axis,sign,x,y,sun);
        sources().admit(key,*fresh);
        return Source::Roots(fresh);
    }
    struct Page {
        int i,j,axis,sign;
        double anchor[3];
        std::vector<Pigment> pigment;
        // A page may outlive both its original tile and its original season.
        // Store the undressed colour only for trees that can hold snow.
        struct Frost {landplants::CrownClimate climate;Vec green;float drought;};
        std::vector<Frost> frost;
        Vec power(const Pigment& ink,float air)const{
            if(!ink.climate)return ink.power;
            const auto& f=frost[ink.climate-1];
            const float dry=f.climate.stress(f.drought,air);
            if(dry>=0.f)return ink.power;
            const auto t=crownPopulation::senesce(f.green,dry);
            return {t.x*t.x,t.y*t.y,t.z*t.z};
        }
        Vec radial,east,north;
        // A direction as a turn over the six sides, and its climb for each metre along the ground.
        struct Bearing {float x,z,turn,rise;};
        Bearing bearing(Vec d)const{
            const float x=dot3(d,east),z=dot3(d,north),flat=std::max(.02f,std::sqrt(x*x+z*z));
            const float turn=std::atan2(z,x)*(Around::sides/6.2831853f);
            return {x/flat,z/flat,turn<0.f?turn+Around::sides:turn,dot3(d,radial)/flat};
        }
        struct Heights {float low=1.e6f,high=-1.e6f;};
        Heights levels[regions*regions][6];
        int offset[regions*regions*bands+1]{};
        std::vector<Group> groups;
        std::vector<Slots> membership;
        bool same(int x,int y,const Context& c)const{return i==x&&j==y&&axis==c.axis&&sign==c.sign;}
        IN_LEAVES void generate(int x,int y,const Context& c,Vec sun)
#ifdef PART_LEAVES
        {
            i=x;j=y;axis=c.axis;sign=c.sign;
            int a=(axis+1)%3,b=(axis+2)%3;
            auto origin=StandOptics::roots(axis,sign,i,j,sun);
            for(int k=0;k<3;k++)anchor[k]=origin.anchor[k];
            radial=unit({float(anchor[0]),float(anchor[1]),float(anchor[2])});
            east=unit(cross3(radial,std::abs(radial.y)<.9f?Vec{0.f,1.f,0.f}:Vec{1.f,0.f,0.f}));north=cross3(east,radial);
            static_assert(regions*regions<=32);
            // Feet and tops of the pigments, in metres on the page's own plane.
            struct Foot {float x,z,base,top,r;};
            std::vector<Foot> feet;feet.reserve(origin.trees.size()*5/3);
            struct Box {int x0,x1,y0,y1,band;uint32_t touches;};
            std::vector<Crown> lobes;
            std::vector<Box> boxes;
            size_t reserve=origin.trees.size()*5/3;
            const RootVacancies roots(civ::growthSlot().load(std::memory_order_acquire)!=nullptr);
            lobes.reserve(reserve);boxes.reserve(reserve);pigment.reserve(reserve);
            for(int row=j-1;row<=j+1;row++)for(int col=i-1;col<=i+1;col++){
                if((col!=i||row!=j)&&roots.barren(axis,sign,col,row))continue;
                auto tile=(col==i&&row==j)?origin:StandOptics::roots(axis,sign,col,row,sun);
                if(tile.trees.empty())continue;
                Vec relative{float(tile.anchor[0]-anchor[0]),float(tile.anchor[1]-anchor[1]),float(tile.anchor[2]-anchor[2])};
                for(auto& q:tile.trees){
                    const auto& shape=CrownForms::moments(q.form,q.code,q.family);
                    Vec p=step(add(relative,q.base),q.axis,q.height*((q.pine?.639f:q.fan?.731f:.683f)+shape.y));
                    p=step(p,q.bend,shape.x*q.spread);
                    p=step(p,cross3(q.axis,q.bend),shape.z*q.spread);
                    double px=anchor[0]+p.x,py=anchor[1]+p.y,pz=anchor[2]+p.z;
                    double k=R/std::sqrt(px*px+py*py+pz*pz);
                    float u=float((anchor[a]+dim(p,a))*k-i*TreeRange::width);
                    float v=float((anchor[b]+dim(p,b))*k-j*TreeRange::width);
                    float r=q.spread*shape.r*(q.pine?.884f:1.f);
                    float h=q.height*shape.h*(q.pine?.947f:1.f);
                    // The same eight projected apertures are measured by
                    // the compiled tree bank and the regional population.
                    // Stretch radial and axial dimensions so the integral
                    // of the individual smooth disc carries both moments.
                    constexpr float prior=(1.136f-.5f)/.673f;
                    float ratio=std::sqrt(crownPopulation::topOpacity[q.form]/prior);
                    r*=ratio;
                    h*=crownPopulation::edgeOpacity[q.form]/(ratio*prior);
                    float level=dot3(diff(p,add(relative,q.base)),q.up);
                    int band=level<15.f?0:1;
                    // A low-angle ray reaches the same height displaced by
                    // tan(theta) times the vertical interval. Expand the
                    // inclined crown and the last full-strength pixel in
                    // quadrature, before adding that centre displacement.
                    constexpr float variance=.339f*6.1f*6.1f;
                    constexpr float spread=(1.136f/.673f)/(1.f-1.f/3.9f);
                    constexpr float radial=1.f/(1.f-1.f/3.9f);
                    auto range=[&](float t2,float sheet){
                        float bound=r*r+variance+t2*(h*h+variance);
                        return std::sqrt(spread*bound)+std::sqrt(radial*t2)*std::abs(level-sheet);
                    };
                    // Resolve down to a view cosine of .4 before tapering.
                    float reach=range(5.25f,centers[band]);
                    float extent=reach+.23f;
                    int x0=std::max(0,int(std::floor((u-extent)/cell)));
                    int y0=std::max(0,int(std::floor((v-extent)/cell)));
                    int x1=std::min(bins-1,int(std::floor((u+extent)/cell)));
                    int y1=std::min(bins-1,int(std::floor((v+extent)/cell)));
                    if(x0>x1||y0>y1)continue;
                    // Projected support is circular in the tangent plane.
                    // Enclose its projection onto the two chart axes,
                    // allowing for curvature and the floating origin.
                    constexpr float block=span*cell;
                    const float radius=reach+.5f;
                    uint32_t touches=0;
                    for(int y=y0/span;y<=y1/span;y++){
                        float dy=std::max(0.f,std::abs(v-(y+.5f)*block)-.5f*block);
                        for(int x=x0/span;x<=x1/span;x++){
                            float dx=std::max(0.f,std::abs(u-(x+.5f)*block)-.5f*block);
                            if(dx*dx+dy*dy<=radius*radius)touches|=1u<<(y*regions+x);
                        }
                    }
                    if(!touches)continue;
                    Vec t=bladeSense::paint(q.form,q.hue,q.aridity,q.family);
                    Vec power{t.x*t.x,t.y*t.y,t.z*t.z};
                    lobes.push_back({p,q.axis,r*r,h*h,1.f/(reach*reach)});
                    uint32_t slot=0;
                    if(q.climate){
                        frost.push_back({tile.climates[q.climate-1],bladeSense::paint(q.form,q.hue,0.f,q.family),q.aridity});
                        slot=uint32_t(frost.size());
                    }
                    pigment.push_back({power,q.terrainNormal,uint32_t(q.form),slot,&shape.sky,q.bend,q.up,q.height,level,1.f-.7f*std::clamp(q.aridity-1.f,0.f,1.f),Around()});
                    const float middle=dot3(p,this->radial);
                    feet.push_back({dot3(p,east),dot3(p,north),middle-level,middle+.80f*h,r});boxes.push_back({x0,x1,y0,y1,band,touches});
                }
            }
            // Who stands beside whom. Trees within one square of 14 m and its neighbours can hide each other's light.
            {
                constexpr float square=14.f;constexpr int across=24;
                const int count=int(feet.size());
                std::vector<int> order(count);int start[across*across+1]{};
                auto place=[&](float v){return std::clamp(int(std::floor(v/square))+across/2,0,across-1);};
                auto at=[&](const Foot& f){return place(f.z)*across+place(f.x);};
                for(const auto& f:feet)start[at(f)+1]++;
                for(int k=0;k<across*across;k++)start[k+1]+=start[k];
                int fill[across*across];std::copy(start,start+across*across,fill);
                for(int t=0;t<count;t++)order[fill[at(feet[t])]++]=t;
                // The same trees square by square, a whole packet of them asked at once.
                std::vector<float> line(4*size_t(count+width));float* const lx=line.data(),* const lz=lx+count+width,* const lt=lz+count+width,* const lr=lt+count+width;
                for(int k=0;k<count;k++){const auto& f=feet[order[k]];lx[k]=f.x;lz[k]=f.z;lt[k]=f.top;lr[k]=f.r;}
                const auto load=[](const float* v){Packet p;std::memcpy(&p,v,sizeof p);return p;};
                Packet lane;for(int n=0;n<width;n++)lane[n]=float(n);
                for(int own=0;own<count;own++){
                    const int t=order[own];const auto& f=feet[t];auto& round=pigment[t].around;const int px=place(f.x),pz=place(f.z);
                    Packet most[Around::sides],near[Around::sides],top[Around::sides];
                    for(int side=0;side<Around::sides;side++){most[side]=Packet{}+Around::weight(Around::open,-Around::open);near[side]=Packet{}+Around::open;top[side]=Packet{}-Around::open;}
                    for(int z=std::max(0,pz-1);z<=std::min(across-1,pz+1);z++){
                        const int from=start[z*across+std::max(0,px-1)],to=start[z*across+std::min(across-1,px+1)+1];
                        for(int k=from;k<to;k+=width){
                            const Packet dx=load(lx+k)-f.x,dz=load(lz+k)-f.z,d2=dx*dx+dz*dz,over=load(lt+k)-f.base,wide=load(lr+k);
                            const auto asked=(lane<float(to-k))&(lane!=float(own-k))&(d2<=square*square)&(over>=1.f);
                            if(!positive(asked?1.f:Packet{}))continue;
                            const Packet d=root(d2),close=d-.6f*wide,edge=close>0.f?close:Packet{},ax=dx>0.f?dx:-dx,az=dz>0.f?dz:-dz;
                            const auto flat=1.7320508f*az<=ax,right=dx>0.f,up=dz>0.f;
                            const decltype(asked) in[Around::sides]={flat&right,~flat&up&right,~flat&up&~right,flat&~right,~flat&~up&~right,~flat&~up&right};
                            const auto big=wide>.7f*d;      // a wide crown close by covers more than one side
                            for(int side=0;side<Around::sides;side++){
                                const auto beside=big&(in[(side+1)%Around::sides]|in[(side+Around::sides-1)%Around::sides]);
                                const Packet away=in[side]?edge:d,value=over-.7f*away;
                                const auto better=asked&(in[side]|beside)&(value>most[side]);
                                most[side]=better?value:most[side];near[side]=better?away:near[side];top[side]=better?over:top[side];
                            }
                        }
                    }
                    for(int side=0;side<Around::sides;side++){const int n=highest(most[side]);round.near[side]=near[side][n];round.top[side]=top[side][n];}
                    round.settle(pigment[t].level,1.25f*(f.top-f.base-pigment[t].level));
                    if(round.sky(f.top-f.base)<.25f)boxes[t].touches=0;      // it stands under its neighbours all around: nobody sees it from out here
                }
            }
            auto visit=[&](const Box& box,auto&& take){
                for(uint32_t bits=box.touches;bits;bits&=bits-1)
                    take(__builtin_ctz(bits)*bands+box.band);
            };
            int cursor[regions*regions*bands]{};
            for(const auto& box:boxes)visit(box,[&](int k){cursor[k]++;});
            for(int k=0;k<regions*regions*bands;k++){
                offset[k+1]=offset[k]+cursor[k];
                if((k+1)%bands==0)offset[k+1]=(offset[k+1]+width-1)/width*width;
                cursor[k]=offset[k];
            }
            groups.resize(offset[regions*regions*bands]/width);
            membership.resize(groups.size());
            // Scatter in the original order. Each pigment is kept
            // once, no matter how many neighbouring regions it touches.
            for(size_t t=0;t<boxes.size();t++){
                const auto& q=lobes[t];
                const auto& box=boxes[t];
                // Project the unfiltered broad sphere onto page up.
                // A crown wider than 20 m needs the unrestricted test.
                const float altitude=dot3(radial,q.center),extent=std::sqrt(1.692f*std::max(q.r2,q.l2));
                const int start=std::max(q.r2,q.l2)>400.f?0:std::clamp(int(pigment[t].height*.5f)-1,0,5);
                visit(box,[&](int k){
                    const int index=cursor[k]++,n=index%width;
                    auto& pack=groups[index/width];
                    pack.x[n]=q.center.x;pack.y[n]=q.center.y;pack.z[n]=q.center.z;
                    pack.u[n]=q.axis.x;pack.v[n]=q.axis.y;pack.w[n]=q.axis.z;
                    pack.r2[n]=q.r2;pack.l2[n]=q.l2;pack.inverse[n]=q.inverse;
                    auto& slots=membership[index/width];
                    slots.id[n]=uint16_t(t);
                    for(int h=start;h<6;h++){
                        slots.small[h]|=uint16_t(1u<<n);
                        auto& level=levels[k/bands][h];
                        level.low=std::min(level.low,altitude-extent);
                        level.high=std::max(level.high,altitude+extent);
                    }
                    slots.layer[k%bands]|=uint16_t(1u<<n);
                    int u=(k/bands)%regions*span,v=k/bands/regions*span;
                    for(int i=std::max(0,box.x0-u);i<=std::min(span-1,box.x1-u);i++)slots.x[i]|=uint16_t(1u<<n);
                    for(int j=std::max(0,box.y0-v);j<=std::min(span-1,box.y1-v);j++)slots.y[j]|=uint16_t(1u<<n);
                });
            }
            for(int k=0;k<regions*regions*bands;k++)for(int j=cursor[k];j<offset[k+1];j++){
                auto& pack=groups[j/width];
                pack.r2[j%width]=pack.l2[j%width]=1.f;
            }
        }
#else
        ;
#endif
    };
    static const Page& page(int i,int j,const Context& c,Vec sun){
        // Spread horizontal and vertical strips across sets equally.
        // Each set can retain two independent clipped camera fields.
        using Store=TreeRange::Cache<Page,19,5,16>;
        // Preserve locality for empty pages without evicting live pages
        // from the shared set. An empty page has zero offsets in every bin.
        struct Hot {
            int i=0,j=0,axis=-1,sign=0;
            bool published=false;
            std::shared_ptr<const Page> content;
        };
        static const Page empty{};
        static thread_local Hot recent[256];
        auto& slot=recent[(i&15)+16*(j&15)];
        auto& current=slot.content;
        const bool cached=slot.i==i&&slot.j==j&&slot.axis==c.axis&&slot.sign==c.sign;
        if(cached&&current)return *current;
        const bool published=civ::growthSlot().load(std::memory_order_acquire)!=nullptr;
        if(cached&&slot.published==published)return empty;
        if(RootVacancies(published).neighborhood(c.axis,c.sign,i,j)){
            slot={i,j,c.axis,c.sign,published,{}};
            return empty;
        }
        auto same=[&](const Page& p){return p.same(i,j,c);};
        auto create=[&](Page& p){p.generate(i,j,c,sun);};
        current=Store::bank(i,j).get(i,j,same,create);
        slot.i=i;slot.j=j;slot.axis=c.axis;slot.sign=c.sign;
        return *current;
    }
    // Convolve the projected ellipsoid with the pixel footprint.
    // The determinant ratio preserves its integrated cross section.
    // Blend in power only after accumulating front-to-back extinction.
    // Solve the spherical chart for all rays together, retaining
    // double precision on the full ten-million-metre planet radius.
    // These are points on the viewing or lighting ray, not root
    // positions. A long grazing interval can straddle the whole stand.
    // Only the chart singularity is invalid. The page carries the actual
    // min/max heights of the projected source trees for each region.
    template<class D> static auto projects(D radius){
        return (radius>0.)&(radius<std::numeric_limits<double>::infinity());
    }
    struct Address {
        static constexpr int lanes=sizeof(F)/4;
        int x[lanes],y[lanes],index[lanes];
        V focus;
        void project(const Context& c,V p){
            using D=nursery::D;
            using P=nursery::Float;
            using J=nursery::S;
            constexpr int n=sizeof(D)/sizeof(double);
            static_assert(sizeof(J)==sizeof(P)&&n*2==lanes);
            focus=p;
            const int a=(c.axis+1)%3,b=(c.axis+2)%3;
            for(int i=0;i<lanes;i+=n){
                auto lift=[&](F v){
                    P q;__builtin_memcpy(&q,reinterpret_cast<const unsigned char*>(&v)+i*sizeof(float),sizeof(q));
                    return __builtin_convertvector(q,D);
                };
                D v[3]={lift(p.x)+c.eye[0],lift(p.y)+c.eye[1],lift(p.z)+c.eye[2]};
                D r=nursery::Grid::root4(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
                const auto live=projects(r);
                D scale=R/(live?r:R);
                D u=live?v[a]*scale/TreeRange::width:0.,w=live?v[b]*scale/TreeRange::width:0.;
                D h=nursery::Grid::floor4(u),k=nursery::Grid::floor4(w);
                J fx=__builtin_convertvector((u-h)*bins,J);
                J fy=__builtin_convertvector((w-k)*bins,J);
                J bx=__builtin_convertvector(h,J),by=__builtin_convertvector(k,J);
                J cell=(fy<bins?fy:bins-1)*bins+(fx<bins?fx:bins-1);
                J good=__builtin_convertvector(live,J);
                cell=good?cell:-1;
                __builtin_memcpy(x+i,&bx,sizeof(J));__builtin_memcpy(y+i,&by,sizeof(J));
                __builtin_memcpy(index+i,&cell,sizeof(J));
            }
        }
        Vec value(int lane)const{return {focus.x.v[lane],focus.y.v[lane],focus.z.v[lane]};}
    };
    struct Sweep {
        Address level[bands];
        bool spread;
        void project(const Context& c,V ground,V direction,F mu){
            // A vertical ray maps every height to the same horizontal
            // chart point. Open the layers only as parallax develops.
            F split=smooth(.765f,.5f,mu);
            spread=any(split>0.f);
            // The tangent plane y=H+dot(gradient,x) meets a ray at
            // H/(mu-gradient.direction). Bound the denominator
            // change in broken ground while keeping its first derivative.
            const auto& flux=foliage::flux;
            F slope=dot(direction,flux.projectedGrade);
            F delta=slope/(1.f+absF(slope)/hi(.23f,mu));
            mu=mu-delta;
            V rise=direction*(1.f/hi(.113f,mu));
            for(int k=0;k<(spread?bands:1);k++){
                F center=13.f+(centers[k]-13.f)*split;
                level[k].project(c,ground+rise*center);
            }
        }
    };
    // Visible leaf area, average squared pigment and geometric moments of
    // real crown solids under a footprint. The spectral transfer is
    // shared by all camera distances, after geometric integration.
    struct Bundle {
        V pigment=V(0);
        F alpha=0,beam=0,open=0,linear=0,polar=0,pole=0,forward=0;
    };
    // Part of a crown that is still missing behind its standing form.
    // The two parts together have exactly the crown's own opacity.
    static float leftOver(const Context& c,float cover,float height,Vec p,float x,float y,float z){
        const Vec q{p.x+x,p.y+y,p.z+z};
        // Match TreeRange's handover for saplings on both eye and
        // solar rays. The actual crown dimensions stay unchanged.
        const float alone=individualTree(c.camera,height,std::sqrt(dot3(q,q)));
        return cover*(1.f-alone)/std::max(.0000001f,1.f-cover*alone);
    }
    // Adjacent interval centres share a single sight line. Resolve a
    // packet of their chart addresses before walking the nearby trees.
    struct Strip {
        using D=nursery::D;
        using P=nursery::Float;
        using J=nursery::S;
        static constexpr int lanes=sizeof(D)/sizeof(double);
        J x,y,u,v;
        void resolve(const Context& c,Vec p,Vec d,int k,float pace){
            P offset;
            for(int i=0;i<lanes;i++)offset[i]=.5f-i;
            P t=(float(k)+offset)*pace;
            D w[3]={__builtin_convertvector(p.x+t*d.x,D)+c.eye[0],
                    __builtin_convertvector(p.y+t*d.y,D)+c.eye[1],
                    __builtin_convertvector(p.z+t*d.z,D)+c.eye[2]};
            D r=nursery::Grid::root4(w[0]*w[0]+w[1]*w[1]+w[2]*w[2]);
            auto valid=projects(r);
            D scale=R/((valid?r:R)*TreeRange::width);
            D a=valid?w[(c.axis+1)%3]*scale:0.;
            D b=valid?w[(c.axis+2)%3]*scale:0.;
            D h=nursery::Grid::floor4(a),g=nursery::Grid::floor4(b);
            x=__builtin_convertvector(h,J);
            y=__builtin_convertvector(g,J);
            J fx=__builtin_convertvector((a-h)*bins,J);
            J fy=__builtin_convertvector((b-g)*bins,J);
            u=__builtin_convertvector(valid,J)?(fx<bins?fx:bins-1):-1;
            v=fy<bins?fy:bins-1;
        }
    };
    // Walk down the sight line through the crown layer. A crown belongs
    // to the interval that holds its closest point, so it counts once.
    // Nearer intervals cover farther ones. Light uses the crown's own
    // directional study at the point where the ray enters it.
    static constexpr float CLOSED=.05f;      // a gap this small between crowns counts as none
    static void crowd(const Context& c,Vec p,Vec d,Vec sun,Vec amber,bool primary,bool second,float pixel,float gain,
                      float mu,float limit,int ray,Bundle& column,float fraction){
        constexpr float stride=14.f,top=tallestTree;
        const float flat=std::sqrt(std::max(.04f,1.f-mu*mu));
        const float length=std::min(limit,top/std::max(.03f,mu));
        const int steps=std::max(1,int(std::ceil(length*flat/stride)));
        const float pace=length/steps,variance=.339f*pixel*pixel;
        float mass=0.f,clear=1.f,exposure=0.f,warm=0.f,opening=0.f,pole=0.f,forward=0.f;
        Vec power{};
        Strip strip;
        const Page* known=nullptr;Page::Bearing toSun{},toAmber{};      // the two lights as seen from the page of the last trees
        // For a finite interval, centre = p + ahead*d + residual.
        // The transverse test limits the residual to 27.2 m for
        // 20 m semi-axes and 10.4 m pixels. The extra room covers
        // reconstruction error and the camera ray's normalization.
        // Taller trees are already fully drawn by TreeRange.
        float meters=0.f,unit=0.f;
        if(steps>1&&pixel<=10.4f){
            meters=std::sqrt(dot3(p,p));
            const Vec remainder=step(p,d,meters);
            if(meters<1.e5f&&length<=meters&&dot3(remainder,remainder)<4.f&&dot3(d,d)<1.0001f)
                unit=1.5f*treeSize()*c.camera.tanHalf/c.camera.h;
        }
        for(int k=steps-1;k>=0&&clear>CLOSED;k--){
            int site=(steps-1-k)%Strip::lanes;
            if(!site)strip.resolve(c,p,d,k,pace);
            if(strip.u[site]<0)continue;
            const unsigned xBin=strip.u[site],yBin=strip.v[site];
            auto& e=page(strip.x[site],strip.y[site],c,sun);
            const int region=yBin/span*regions+xBin/span;
            int from=e.offset[region*bands],to=e.offset[region*bands+bands];
            if(from==to)continue;
            from/=width;to=(to+width-1)/width;
            const Vec point=add(Vec{float(c.eye[0]-e.anchor[0]),float(c.eye[1]-e.anchor[1]),float(c.eye[2]-e.anchor[2])},p);
            const float low=k?k*pace:-.8f,high=k+1<steps?(k+1)*pace:1.e9f;
            int filter=5;
            if(steps>1&&dot3(point,point)<1.e8f){
                // Bucket the largest possible unresolved height in
                // two-metre units, rounding outward. The final interval
                // has an open far end so always uses the entire group.
                const float bucket=(meters-low+40.f)*unit;
                if(unit>0.f&&k+1<steps&&bucket<6.f)filter=std::max(0,int(bucket)-1);
                const auto& level=e.levels[region][filter];
                // sqrt(a+b) <= sqrt(a)+sqrt(b). The extra radius is
                // at most sqrt(1.692*.339) times the projected pixel.
                const float altitude=dot3(e.radial,point),slope=dot3(e.radial,d),pad=.25f+.760f*pixel;
                const float a=altitude+low*slope,b=altitude+high*slope;
                if(std::max(a,b)<level.low-pad||std::min(a,b)>level.high+pad)continue;
            }
            for(int index=from;index<to;index++){
                const auto& g=e.groups[index];
                const auto& slots=e.membership[index];
                unsigned mask=slots.x[xBin%span]&slots.y[yBin%span]&slots.small[filter];
                if(!mask)continue;
                Packet x=g.x-point.x,y=g.y-point.y,z=g.z-point.z;
                Packet ahead=x*d.x+y*d.y+z*d.z;
                Packet xx=x-d.x*ahead,yy=y-d.y*ahead,zz=z-d.z*ahead;
                Packet cross2=xx*xx+yy*yy+zz*zz;
                Packet bound=1.692f*((g.r2>g.l2?g.r2:g.l2)+variance);
                // Both interval ends and the transverse bound are
                // independent. Test all three before loading the axis.
                mask&=inside(ahead-low-.8f,bound-cross2)&positive(high-ahead);
                if(!mask)continue;
                Packet axial=g.u*d.x+g.v*d.y+g.w*d.z;
                Packet radius=g.r2+variance;
                Packet height=g.l2+(g.r2-g.l2)*axial*axial;
                Packet extent=height+variance;
                Packet projection=(x*g.u+y*g.v+z*g.w)-ahead*axial;
                Packet norm2=cross2*extent+(g.r2-g.l2)*projection*projection;
                Packet measure=radius*extent;
                Packet dose=.673f*norm2;
                mask&=positive(1.136f*measure-dose);
                if(!mask)continue;
                Packet inverse=1.f/measure;
                Packet gate=1.136f-dose*inverse;
                Packet portion=(g.r2*height)*inverse;
                Packet impact=blendEdge(gate)*blendEdge((ahead+.8f)*.4f)*root(portion>0.f?portion:0.f);
                while(mask){
                    const int lane=__builtin_ctz(mask);mask&=mask-1;
                    const auto& ink=e.pigment[slots.id[lane]];
                    float cover=std::min(1.f,impact[lane])*ink.leaves;
                    if(!(cover>.0005f))continue;
                    if(treeSize()>0.f){cover=leftOver(c,cover,ink.height,p,x[lane],y[lane],z[lane]);if(!(cover>.0005f))continue;}
                    const float w=cover*clear;
                    if(w<.08f*mass){clear*=1.f-cover;continue;}      // what little shows behind the crowns in front has their mean light and colour
                    const auto& leaf=bladeSense::types[ink.form];
                    // The front of the crown on this ray, from its centre.
                    const float R2=g.r2[lane],L2=g.l2[lane];
                    const float rim=std::max(0.f,1.f-std::min(1.f,norm2[lane]*inverse[lane]));
                    const float walk=.64f*std::sqrt(rim*R2*L2/std::max(.0001f,height[lane]));
                    const Vec rel{-xx[lane]+d.x*walk,-yy[lane]+d.y*walk,-zz[lane]+d.z*walk};
                    const Vec across=cross3(ink.up,ink.bend);
                    const float r=std::sqrt(R2),h=std::sqrt(L2);
                    const Vec local{dot3(rel,ink.bend)/r,dot3(rel,ink.up)/h,dot3(rel,across)/r};
                    // Other crowns between this point and the light: lower parts and small trees stand in the shade of their neighbours.
                    const float y=ink.level+dot3(rel,ink.up);
                    if(known!=&e){known=&e;if(primary)toSun=e.bearing(sun);if(second)toAmber=e.bearing(amber);}
                    auto reaches=[&](const Page::Bearing& way){
                        const float out=dot3(rel,e.east)*way.x+dot3(rel,e.north)*way.z;
                        return 1.f-.55f*ink.around.hidden(way.turn,y,out,std::max(.02f,way.rise));
                    };
                    auto lit=[&](Vec star){
                        const auto field=ink.study->evaluate({dot3(ink.bend,star),dot3(ink.up,star),dot3(across,star)});
                        return std::min(1.f/(1.f-crownSky),std::max(1.f-crownStar,field.offset+dot3(local,field.slope)));
                    };
                    const float open=w*leaf.sky;
                    opening+=open*(.52f+.48f*ink.around.sky(y));
                    if(primary)exposure+=open*lit(sun)*reaches(toSun);
                    if(second)warm+=open*lit(amber)*reaches(toAmber);
                    pole+=w*leaf.pole;
                    power=step(power,e.power(ink,c.air),w);
                    forward+=w*std::max(0.f,ahead[lane]);
                    mass+=w;
                    clear*=1.f-cover;
                }
            }
        }
        if(!(mass>0.f&&opening>0.f))return;
        const float inv=1.f/mass;
        column.alpha.v[ray]=foliage::behind(std::min(1.f,(1.f-clear)*(1.f/(1.f-CLOSED))),fraction)*gain;
        column.forward.v[ray]=forward*inv;
        column.beam.v[ray]=primary?exposure/opening:1.f;
        column.linear.v[ray]=second?warm/opening:1.f;
        column.pole.v[ray]=pole*inv;
        column.open.v[ray]=opening*inv;
        column.pigment.x.v[ray]=power.x*inv;
        column.pigment.y.v[ray]=power.y*inv;
        column.pigment.z.v[ray]=power.z*inv;
    }
    template<bool cast> __attribute__((always_inline)) static inline float layer(const Context& c,Vec p,Vec d,Vec sun,float pixel,float gain,
                     const Sweep& sweep,int ray,Bundle& column,float fraction=1.f,Vec receiver={},float radiusSun=0.f){
        const Vec split{receiver.x-d.x,receiver.y-d.y,receiver.z-d.z};
        float angular2=dot3(split,split);
        const float angular=angular2+.5f*radiusSun*radiusSun;
        float mass=0.f,trans=1.f,umbra=0.f,forward=0.f;
        Vec power{};float exposure=0.f,opening=0.f,linear=0.f,polar=0.f,pole=0.f;
        const float variance=.339f*pixel*pixel;
        int stride=sweep.spread?1:bands;
        for(int band=0;band<bands;band+=stride){
            const auto& address=sweep.level[band];
            int bin=address.index[ray];
            if(bin<0)continue;
            Vec q=address.value(ray);
            auto& e=page(address.x[ray],address.y[ray],c,sun);
            const int xBin=bin%bins,yBin=bin/bins;
            const int region=yBin/span*regions+xBin/span;
            int from=e.offset[region*bands+band],to=e.offset[region*bands+band+stride];
            if(from==to)continue;
            from/=width;
            to=(to+width-1)/width;
            Vec anchor{float(c.eye[0]-e.anchor[0]),float(c.eye[1]-e.anchor[1]),float(c.eye[2]-e.anchor[2])};
            Vec point=add(anchor,p),focus=add(anchor,q);
            for(int index=from;index<to;index++){
                const auto& g=e.groups[index];
                const auto& slots=e.membership[index];
                unsigned mask=slots.x[xBin%span]&slots.y[yBin%span];
                if(stride==1)mask&=slots.layer[band];
                if(!mask)continue;
                Packet x=g.x-point.x,y=g.y-point.y,z=g.z-point.z;
                Packet ahead=x*d.x+y*d.y+z*d.z;
                // Bounding sphere in the plane normal to the ray.
                // Broad testing is padded past the ellipsoid kernel.
                Packet xx=x-d.x*ahead,yy=y-d.y*ahead,zz=z-d.z*ahead;
                Packet cross2=xx*xx+yy*yy+zz*zz;
                Packet bound=1.692f*((g.r2>g.l2?g.r2:g.l2)+variance);
                if(!(mask&inside(ahead,bound-cross2)))continue;
                Packet axial=g.u*d.x+g.v*d.y+g.w*d.z;
                Packet radius=g.r2+variance;
                Packet height=g.l2+(g.r2-g.l2)*axial*axial;
                Packet extent=height+variance;

                Packet projection=(x*g.u+y*g.v+z*g.w)-ahead*axial;
                Packet norm2=cross2*extent+(g.r2-g.l2)*projection*projection;
                Packet measure=radius*extent;
                Packet dose=.673f*norm2;
                mask&=inside(ahead,1.136f*measure-dose);
                if(!mask)continue;
                // Evaluate the geographic margin only for rays that
                // intersect the actual inclined ellipsoid.
                Packet fx=g.x-focus.x,fy=g.y-focus.y,fz=g.z-focus.z;
                Packet z0=fx*e.radial.x+fy*e.radial.y+fz*e.radial.z;
                Packet r=((fx*fx+fy*fy+fz*fz)-z0*z0)*g.inverse;
                mask&=nearby(r);
                if(!mask)continue;
                Packet fade=blendEdge((1.f-r)*3.9f)*blendEdge((ahead+.8f)*.4f);
                Packet inverse=1.f/measure;
                Packet gate=1.136f-dose*inverse;
                Packet portion=(g.r2*height)*inverse;
                Packet impact=blendEdge(gate)*fade*root(portion>0.f?portion:0.f);
                while(mask){
                    const int lane=__builtin_ctz(mask);mask&=mask-1;
                    const int crown=slots.id[lane];
                    const auto& ink=e.pigment[crown];
                    float weight=impact[lane]*ink.leaves;
                    if constexpr(cast){
                        if(treeSize()>0.f)weight=leftOver(c,std::min(1.f,weight),ink.height,p,x[lane],y[lane],z[lane]);
                        // A solar footprint and an uncovered view through this
                        // same crown are correlated near opposition. Only the
                        // unresolved fraction contributes to their covariance.
                        // K = smoothstep(1.136 - .673 r²) has area pi*.636/.673,
                        // second moment pi*(.136 + 13/35)/.673 and gradient
                        // energy 4.8*pi*.636 in normalized crown units.
                        constexpr float opacity=(.136f+13.f/35.f)/.636f;
                        constexpr float edge2=(9.f/70.f)/(.673f*4.8f*.636f);
                        constexpr float reach=8.f*edge2;
                        float ax=x[lane],ay=y[lane],az=z[lane];
                        float R=g.r2[lane],L=g.l2[lane];
                        float dist2=ax*ax+ay*ay+az*az;
                        if(angular*dist2<reach*std::max(R,L)){
                            float u=g.u[lane],v=g.v[lane],w=g.w[lane];
                            float tilt=split.x*u+split.y*v+split.z*w;
                            // Convert the stellar disc's second moment and the
                            // chord between the rays into the ellipsoid metric.
                            float chord=angular+(R/L-1.f)*tilt*tilt;
                            float match=std::max(0.f,1.f-(dist2*chord)/(reach*R));
                            float sharing=match*match*opacity*(1.f-portion[lane]);
                            float t=ax*receiver.x+ay*receiver.y+az*receiver.z;
                            float px=ax-receiver.x*t,py=ay-receiver.y*t,pz=az-receiver.z*t;
                            float normal=u*receiver.x+v*receiver.y+w*receiver.z;
                            float heightV=L+(R-L)*normal*normal;
                            float extentV=heightV+variance;
                            float proj=px*u+py*v+pz*w;
                            float inv=1.f/((R+variance)*extentV);
                            float loss=(px*px+py*py+pz*pz)*extentV+(R-L)*proj*proj;
                            float eye=smooth1(1.136f-.673f*loss*inv)*fade[lane]*std::sqrt(R*heightV*inv);
                            float correlated=std::max(0.f,weight-eye)/std::max(1.e-6f,1.f-eye);
                            weight-=sharing*(weight-correlated);
                        }
                        float exposed=.19f+.81f*smooth1((dot3(ink.normal,sun)+.18f)*1.84f);
                        umbra+=weight*exposed*(1.f-umbra);
                        continue;
                    }
                    mass+=weight;trans*=1.f-std::min(1.f,weight);
                    // The view sweep points from the ground to the eye.
                    // Keep the first moment of the same elevated lobes
                    // whose mass supplies the pigment and the light.
                    forward+=weight*std::max(0.f,ahead[lane]);
                    const auto& leaf=bladeSense::types[ink.form];
                    float w=weight*leaf.sky;
                    opening+=w;
                    exposure+=w*leaf.mean;
                    linear+=w*leaf.linear;
                    polar+=w*leaf.square;
                    pole+=weight*leaf.pole;
                    power=step(power,e.power(ink,c.air),weight);
                }
            }
        }
        if(cast)return gain*.747f*umbra;
        if(mass<=0.f)return 0.f;
        float inv=1.f/mass;
        // Conditional occupancy behind the projected branch layer.
        // The composite then has exactly the original area at every
        // aperture when both estimates agree on a crown silhouette.
        float covered=1.f-trans;
        column.alpha.v[ray]=foliage::behind(covered,fraction)*gain;
        column.forward.v[ray]=forward*inv;
        column.beam.v[ray]=exposure/opening;
        column.linear.v[ray]=linear/opening;
        column.polar.v[ray]=polar/opening;
        column.pole.v[ray]=pole*inv;
        column.open.v[ray]=opening*inv;
        column.pigment.x.v[ray]=power.x*inv;
        column.pigment.y.v[ray]=power.y*inv;
        column.pigment.z.v[ray]=power.z*inv;
        return 0.f;
    }
    // Light on the gathered crowns, laid over what the ray already carries.
    static void lay(const Bundle& column,bool volume,V up,V back,V ground,F meters,V& color){
        if(!any(column.alpha>0.f))return;
        const auto& light=foliage::flux.skyAtCrown();
        V n=(volume?up:light.normal)*column.pole;
        V rgb=foliage::display(column.pigment);
        bladeSense::Optics cone{column.open,column.pole,column.beam,column.linear,column.polar};
        F primary=lo(1.f,column.open*(volume?column.beam:cone.direct(dot(light.normal,light.sun))));
        const metropolis::LampWanted lampsFor_(column.alpha>0.f,13);V power=foliage::flux.shade<4>(rgb,n,back,ground,column.open,.49f,primary,F(0),&light);
        if(light.warm){
            V part=foliage::flux.sample.second;
            F change=(volume?lo(column.linear,1.f/hi(.00001f,column.open)):cone.direct(dot(light.normal,light.amber)))-1.f;
            power=power+part*change;
            foliage::flux.sample.second=part+part*change;
        }
        // The common terrain horizon is evaluated at the visible
        // foliage centroid. Do not pin this fraction to the soil
        // while its explicit counterpart moves up into the crown.
        static const bool contact=[](){
            const char* text="1";
            return text&&text[0]=='1'&&!text[1];
        }();
        F receiverDepth=(contact||volume)?hi(0.f,meters-column.forward):meters;
        color=foliage::flux.composite(color,power,column.alpha,receiverDepth);
    }
    // A ray that just clears a ridge goes through the crowns that stand on it. The upper edge of a far wood
    // is made of the same trees as its face, against the sky as well as against the land behind.
    IN_LEAVES static void ridges(const Garden& garden,const Horizon& horizon,V d,F pixel,V& color,F depth)
#ifdef PART_LEAVES
    {
        if(!standVolume()||!(treeSize()>0.f))return;
        const auto& lens=garden.lens;
        const float first=float(screen::radius(garden.view,smallestTree,1.))/(1.5f*treeSize());
        const F meters=depth*1.e6f;
        const V up(garden.radialUp),back=-d;
        const F y=dot(d,V(horizon.frame.up));
        constexpr float tall=tallestTree,behind=tallestTree,before=80.f;
        auto live=meters>first+before;
        if(!any(live))return;
        // What the pass over the ground takes with it from the place where the ray ends.
        const F mu=sat(dot(back,up)),slope=dot(back,foliage::flux.projectedGrade);
        const F level=mu-slope/(1.f+absF(slope)/hi(.23f,mu));
        const F taken=lo(lo(F(900.f),.45f*meters),tallestTree/hi(.03f,level));
        const F limit=sel(meters<lens.reach(),meters-taken,meters);
        const auto& light=foliage::flux.skyAtCrown();
        const Vec sun=garden.sun,amber{light.amber.x.v[0],light.amber.y.v[0],light.amber.z.v[0]};
        std::unique_ptr<Context> c;
        F far=depth;
        for(int turn=0;turn<3;turn++){
            const auto ridge=horizon.crest(d,y,far);
            const F at=ridge.t*1.e6f,over=ridge.over*1.e6f;
            // No nearer ridge is higher than this one. Where even the nearest far tree would stay below the ray, nothing is left to find.
            live=live&(at>first)&(over*first<at*tall);
            if(!any(live))return;
            const F pitch=pixel*at,gate=lens.moments(at,pitch);
            const F start=lo(at+behind,limit),length=start-(at-before);
            const auto meets=live&(over<tall)&(gate>0.f)&(length>20.f);
            if(any(meets)){
                if(!c)c=std::make_unique<Context>(garden);
                Bundle column;
                const F here=mask(F(1.f),meets);
                for(int i=0;i<int(sizeof(F)/4);i++)if(here.v[i]>0.f){
                    const Vec way{back.x.v[i],back.y.v[i],back.z.v[i]};
                    crowd(*c,scale(way,-start.v[i]),way,sun,amber,light.primary,light.warm,pitch.v[i],gate.v[i],0.f,length.v[i],i,column,1.f);
                }
                lay(column,true,up,back,d*at,at,color);
            }
            far=sel(live,(at-before-40.f)*1.e-6f,F(0.f));
        }
    }
#else
    ;
#endif
    IN_LEAVES static void apply(const Garden& garden,V d,F pixel,V& color,F depth,TreeRange::Soil& receiver)
#ifdef PART_LEAVES
    {
        const auto& lens=garden.lens;
        F meters=depth*1.e6f;
        const bool sized=treeSize()>0.f;
        const float first=sized?float(screen::radius(garden.view,smallestTree,1.))/(1.5f*treeSize()):921.f*lens.geometry;
        auto active=(meters>first)&(meters<lens.reach());
        if(!any(active))return;
        F range=meters/lens.geometry,pitch=pixel*meters;
        F gate=lens.moments(meters,pitch);
        F fraction=sized?F(1.f):ease(sat((range-1274.f)/866.f));
        F caustic=sized?gate:GroveLens::shadow(range,gate,fraction);
        auto visible=active&(gate>0.f)&(fraction>0.f);
        auto needed=visible|(active&(caustic>0.f));
        if(!any(needed))return;
        Context c(garden);
        auto& state=foliage::flux;
        const auto& light=state.skyAtCrown();
        Vec sun=garden.sun,up=garden.radialUp;
        Vec amber{light.amber.x.v[0],light.amber.y.v[0],light.amber.z.v[0]};
        float solar=dot3(sun,up),secondary=dot3(amber,up);
        float lamp=light.primary?smooth1((solar+.012f)*16.f):0.f;
        float red=light.warm?smooth1((secondary+.012f)*16.f):0.f;
        constexpr int rays=sizeof(F)/4;
        V back=-d,ground=d*sel(active,meters,F(0));
        // A cloud, wall or slope can have removed one direct beam
        // before any leaves are drawn. Skip those shadow gathers.
        auto exposed=[&](V beam){
            return (beam.x+beam.y+beam.z>0.f)&(state.soil>0.f)&(caustic>0.f);
        };
        auto main=exposed(state.soilKey),second=exposed(state.soilWarm);
        if(ephemeris::enabled()&&!any(main))lamp=0.f;
        if(!any(second))red=0.f;
        auto white=ephemeris::enabled()?mask(F(1),main):F(1);
        auto rim=mask(F(1),second);
        Sweep shadow,warm,canopy;
        if(lamp>0.f)shadow.project(c,ground,V(sun),F(solar));
        if(red>0.f)warm.project(c,ground,V(amber),F(secondary));
        const bool volume=standVolume();
        if(!volume&&any(visible))canopy.project(c,ground,back,sat(dot(back,V(up))));
        Bundle column;
        F level=0.f;
        if(volume){
            F mu=sat(dot(back,V(up)));
            F slope=dot(back,foliage::flux.projectedGrade);
            level=mu-slope/(1.f+absF(slope)/hi(.23f,mu));
        }
        const float mainRadius=lamp>0.f?shadeworld::sourceRadius():0.f;
        const float warmRadius=red>0.f?shadeworld::sourceRadius(1):0.f;
        F obscured=0.f,reddened=0.f;
        for(int i=0;i<rays;i++){
            if(!(caustic.v[i]>0.f||(gate.v[i]>0.f&&fraction.v[i]>0.f)))continue;
            Vec pos{ground.x.v[i],ground.y.v[i],ground.z.v[i]};
            Vec direction{back.x.v[i],back.y.v[i],back.z.v[i]};
            if(lamp>0.f&&white.v[i]>0.f)obscured.v[i]=layer<true>(c,pos,sun,sun,pitch.v[i],lamp*caustic.v[i],shadow,i,column,1.f,direction,mainRadius);
            if(red>0.f&&rim.v[i]>0.f)reddened.v[i]=layer<true>(c,pos,amber,amber,pitch.v[i],red*caustic.v[i],warm,i,column,1.f,direction,warmRadius);
            if(fraction.v[i]>0.f&&gate.v[i]>0.f){
                if(volume)crowd(c,pos,direction,sun,amber,light.primary,light.warm,pitch.v[i],gate.v[i],level.v[i],
                                std::min(900.f,.45f*meters.v[i]),i,column,fraction.v[i]);
                else layer<false>(c,pos,direction,sun,pitch.v[i],gate.v[i],canopy,i,column,fraction.v[i]);
            }
        }
        // The two estimates share one shadow, so interpolate the
        // obscured area before removing any direct power.
        receiver.shade=receiver.shade+obscured;
        receiver.amber=receiver.amber+reddened;
        lay(column,volume,V(up),back,ground,meters,color);
    }
#else
    ;
#endif
};
