// Part of struct Garden: included inside it after seed-shell.hpp. Grows the beds of civ-ground.hpp with the engine's own plants.
// Small plants go through shoot(), trees join the engine's tree tiles, so near form, far crown, shadow and the change between
// them are the engine's. No light, colour or plant form of our own in here.
struct CivBeds {
    static constexpr float cell[6]={.227f,.713f,1.63f,.139f,.674f,1.779f};     // spacing, range and pad as in meadow()
    static constexpr float range[6]={9.8f,18.f,34.f,6.8f,38.f,111.f};
    static constexpr float pad[6]={.72f,1.4f,3.2f,.39f,2.86f,3.14f};
    static constexpr float tall[6]={.45f,.85f,1.9f,.16f,.85f,.95f};            // largest height and reach
    static constexpr float wide[6]={.30f,.60f,1.2f,.12f,.55f,.85f};
    static constexpr float deep[6]={.06f,.18f,.30f,.01f,.12f,.15f};            // soil it needs: our choice, not Codex's
    // How much farther than a wild plant one in a bed is drawn, and how far beds are looked at. Unset: as the meadow.
    static float setting(const char* name,float most){const char* v=std::getenv(name);const float k=v?float(std::atof(v)):1.f;return k>1.f?std::min(k,most):1.f;}
    static float stretch(){static const float k=setting("PERI_CIV_BED_REACH",16.f);return k;}
    static float outer(){static const float f=range[5]*setting("PERI_CIV_BED_FAR",4.f);return f;}
    static Vec small(civ::D3 a){return {float(a.x),float(a.y),float(a.z)};}
    // What the planet offers here: the same calls seedbed() makes. The bed adds water and soil, never a plant from elsewhere.
    struct Climate {
        Vec up;float dry,life,wet;uint32_t pigment=0;Pasture pasture{};
        IN_PLANTING Climate(const civ::Bed& b)
#ifdef PART_PLANTING
        {
            const civ::D3 n=civ::unit(b.middle);
            Frame site;site.init(0,n.x,n.y,n.z);
            const bool regional=cover::active.heath();
            ecology::Pools<double> guilds{};
            life=biomassAt(site,(regional||biosphere::seasonal())?&guilds:nullptr);
            up=small(n);dry=biosphere::seasonal()?float(ecology::drought(guilds)):climate::annual().drought(up);
            wet=limit(float(b.w.rain+b.w.water*(1.-b.w.rain)))*(.55f+.45f*limit(float(b.w.depth)*2.f));
            if(regional)pigment=heath::pack(guilds,biosphere::latitude(up));
            pasture=Pasture::sample(guilds);
        }
#else
        ;
#endif
    };
    struct Seed {Root site;civ::D3 at;Dice dice;uint32_t code;float most=1e9f;Vec lean{0,0,0};uint32_t kin=0;float low=1e9f;};      // most, lean: see settle(); low: height of a low broad plant, most is then its width
    // How a small plant fits between the walls around it: it leans away from what stands beside it and grows no larger than the free
    // space in every direction. Found by rays once, when the bed is sown. false = no room at all.
    static bool settle(Seed& s,int l){
        const auto* world=civ::growth().world;if(!world||!world->hit||l==3||l==4)return true;
        const civ::D3 up=civ::unit(s.at),e=civ::unit(civ::cross(std::abs(up.y)<.96?civ::D3{0,1,0}:civ::D3{1,0,0},up)),n=civ::cross(up,e),from=s.at+up*.08;
        const double far=l==0?.45:l==1?.95:1.3;double t;civ::D3 m;bool wall;struct Way {civ::D3 d;double t;};Way ways[25];int count=0;civ::D3 away{0,0,0};
        for(int ring=0;ring<4;ring++)for(int k=0;k<(ring==3?1:8);k++){
            const double a=.785398*(k+.5*(ring&1)),h=ring==0?.12:ring==1?.62:ring==2?1.15:1.57;
            const civ::D3 d=e*(std::cos(a)*std::cos(h))+n*(std::sin(a)*std::cos(h))+up*std::sin(h);double free=far;
            if(world->hit(from,d,far,t,m,wall)){free=t;const civ::D3 flat=m-up*civ::dot(m,up);away=away+flat*(1-t/far);}
            ways[count++]={d,free};
        }
        const double push=std::sqrt(civ::dot(away,away));if(push>.05)away=away*(std::min(.75,.35*push)/push);else away={0,0,0};
        const civ::D3 axis=civ::unit(up+away);double most=9;
        for(int i=0;i<count;i++)if(ways[i].t<far){
            const double c=civ::dot(ways[i].d,axis),reach=s.low<1e8f?(c>.35?.85:1.1):c>.9?1.12:c>.7?1.02:c>.35?.85:c>0?.55:.25;
            if(s.low<1e8f&&c>.7){s.low=std::min(s.low,float(std::max(.02,ways[i].t-.015)/1.12));continue;}      // what hangs over a low plant takes its height only
            most=std::min(most,std::max(.02,ways[i].t-.015)/reach);}
        if(l==5)return most>.75;                                                       // a tussock has one size
        s.lean=small(away);if(most<9)s.most=float(most);return most>(l==0?.09:.17)&&s.low>.05f;
    }
    // All roots of one bed, the same for every camera. Kept for the last visited beds only.
    #include "civic-herb.hpp"
    struct Roots {
        const civ::Bed* bed=nullptr;
        std::vector<Seed> layer[6];
        void sow(const civ::Bed& b){
            bed=&b;
            const auto& w=b.w;const Climate here(b);
            double lo[2]={1e9,1e9},hi[2]={-1e9,-1e9};
            for(int i=0;i<w.count;i++)for(int k=0;k<2;k++){lo[k]=std::min(lo[k],w.outline[i][k]);hi[k]=std::max(hi[k],w.outline[i][k]);}
            for(int l=0;l<6;l++){
                layer[l].clear();
                if(w.depth<deep[l]||w.headroom<tall[l]*.5f)continue;
                if(l==3&&std::min(hi[0]-lo[0],hi[1]-lo[1])<.6)continue;                // loose straw stays on beds and pits: over the rim of a pot it stood out like bent wire
                // Troughs and pockets are planted closer than a meadow grows, or hardly anything but grass would find a place in 30 cm of soil.
                static constexpr double close[6]={.62,.42,.40,.8,.8,.45};const double c=cell[l]*(w.kind&8?close[l]:1.);const bool fine=l==0||l==3;
                for(int j=int(std::floor(lo[1]/c));j<=int(std::floor(hi[1]/c))+1;j++)for(int i=int(std::floor(lo[0]/c));i<=int(std::floor(hi[0]/c))+1;i++){
                    Dice dice{uint32_t(civ::mix64(w.bed^civ::mix64(uint64_t(uint32_t(i))|uint64_t(uint32_t(j))<<32)^uint64_t(l+1)*0x9e3779b97f4a7c15ull))};
                    const double x=c*(i+(dice()-.5)*.9),y=c*(j+(dice()-.5)*.9);
                    const float luck=dice(),habit=dice(),shelter=dice()-.5f,patch=dice()-.5f;
                    double room;
                    if(b.inside(x,y,room)<0||room<wide[l]*(.55f+.45f*habit))continue;
                    float h,soil;b.rise(x,y,h,soil);
                    if(soil<(fine?.05f:.12f)||luck>(fine?smooth1(soil*4.f):soil)*.95f)continue;
                    float a0,a1,b0,b1,none;constexpr double e=.05;
                    b.rise(x-e,y,a0,none);b.rise(x+e,y,a1,none);b.rise(x,y-e,b0,none);b.rise(x,y+e,b1,none);
                    const Vec n=small(civ::unit(w.normal-w.u*((a1-a0)/(2*e))-w.v*((b1-b0)/(2*e))));
                    Seed s{{},w.origin+w.u*x+w.v*y+w.normal*double(h),dice,dice.h};
                    Root& r=s.site;
                    const civ::D3 up=civ::unit(s.at);
                    r.up=small(up);r.height=civ::dot(s.at,up)-civ::RADIUS[0];
                    r.slope=diff(r.up,scale(n,1.f/std::max(.35f,dot3(n,r.up))));       // height gradient; steeper than 70 degrees counts as 70
                    r.marsh=limit(.02f+.17f*here.wet+.10f*shelter*here.wet);           // below .24: no reeds in a watered bed
                    r.zone=limit(std::max(here.life,.28f+.52f*here.wet)+.40f*shelter);
                    r.patchiness=.8f*patch;
                    r.aridity=limit((.35f+.65f*here.dry)*(1.f-here.wet));
                    r.pigment=here.pigment;if(l>=3)r.pasture=here.pasture;
                    if(settle(s,l))layer[l].push_back(s);
                }
                layer[l].shrink_to_fit();
            }
        }
    };
    static std::shared_ptr<const Roots> roots(const civ::Bed& b){
        using Store=TreeRange::Cache<Roots,32,0,8>;                                    // 8,192 beds, the least used goes first; up to 1,200 lie in range of one viewer
        const int x=int(uint32_t(b.w.part)),y=int(uint32_t(b.w.part>>32));
        return Store::bank(x,y).get(x,y,[&](const Roots& r){return r.bed==&b;},[&](Roots& r){r.sow(b);});
    }
    // Along a kerb or low wall: grass right behind the stone, so that its blades hang over it, a herb here and there, litter caught
    // behind the stone and in the gutter. The engine's own tufts and litter on the engine's own surfaces; numbers of density are ours.
    struct Verge {
        const civ::Curb* edge=nullptr;std::vector<Seed> layer[6];
        void sow(const civ::Curb& q){
            edge=&q;for(auto& l:layer)l.clear();
            civ::Bed soil;soil.middle=q.middle;soil.w.rain=1;soil.w.water=0;soil.w.depth=.5;const Climate here(soil);
            std::unique_ptr<CivicHabitat> managed;
            if(native())managed=std::make_unique<CivicHabitat>(soil);
            const auto& world=*q.world;const float rich=.45f+.55f*limit(1.3f*here.life);
            //                                 grass herb shrub litter leaves tussock
            static constexpr double cell_[6]={.12,.45,0,.11,.40,0},first[6]={.02,.16,0,.0,.08,0},deep_[6]={.50,.62,0,.50,.55,0};
            for(int side=0;side<2;side++)for(int l=0;l<5;l++){                    // side 0 = open ground, 1 = gutter
                const double c=cell_[l],wide=side?q.gutter-.04:deep_[l];if(c<=0||wide<=0||(side&&l<3))continue;
                const double start=.5*q.thick+(q.coped?.04:0.)+(side?.01:first[l]);   // the coping stands out 4 cm on either side
                for(int i=int(std::floor(q.from/c))-1;i<=int(std::floor((q.from+q.length)/c))+1;i++)for(int j=0;j<int(std::ceil(wide/c));j++){
                    Dice dice{uint32_t(civ::mix64(q.id^civ::mix64(uint64_t(uint32_t(i))|uint64_t(uint32_t(j*2+side))<<32)^uint64_t(l+11)*0x9e3779b97f4a7c15ull))};
                    const double s=c*(i+.5+(dice()-.5)*.95),d=c*(j+.5+(dice()-.5)*.95),t=(s-q.from)/q.length;const float luck=dice(),shelter=dice()-.5f,patch=dice()-.5f;
                    if(t<0||t>=1||d>wide||q.gap(s))continue;
                    const civ::D3 level=q.a*(1-t)+q.b*t,out=civ::unit(q.na*(1-t)+q.nb*t);civ::D3 p=level+out*((side?-1:1)*(start+d));
                    const float near_=float(1.-d/wide),tuft=.5f+.5f*float(civ::earthNoise(p,.8,q.id));
                    const float chance=side?(.10f+.55f*near_*near_)*tuft:l==1?.35f*tuft:(l==0?.55f+.45f*near_:.35f+.5f*near_)*(.55f+.45f*tuft);
                    if(luck>chance*(managed?1.f:rich))continue;
                    const civ::D3 up=civ::unit(p);double top;civ::D3 n=up;bool wall=false;
                    if(side){                                                       // lies on the stone that is really there, or nowhere
                        if(!world.hit||!world.hit(p+up*.5,up*-1,1.,top,n,wall)||civ::dot(n,up)<.8)continue;
                        p=p+up*(.5-top);
                    }else{
                        const double land=world.land(up),want=civ::dot(level,up)+q.ground[0]*(1-t)+q.ground[1]*t;
                        if(!(std::abs(land-want)<.5))continue;                      // plan and planet disagree: no plant in the air
                        p=up*land;if(world.hit&&world.hit(p+up*.6,up*-1,.62,top,n,wall))continue;      // a step or another wall stands here
                        const civ::D3 x=civ::unit(q.b-q.a-up*civ::dot(q.b-q.a,up)),z=civ::cross(up,x);constexpr double e=.06;
                        const auto rise=[&](civ::D3 w){return (world.land(civ::unit(p+w*e))-world.land(civ::unit(p-w*e)))/(2*e);};
                        n=civ::unit(up-x*rise(x)-z*rise(z));
                    }
                    Seed g{{},p,dice,dice.h};Root& r=g.site;r.up=small(up);r.height=civ::dot(p,up)-civ::RADIUS[0];const Vec m=small(n);
                    r.slope=diff(r.up,scale(m,1.f/std::max(.35f,dot3(m,r.up))));
                    if(managed){
                        // Airborne litter can lodge on a gutter. A
                        // living shoot still requires its own soil.
                        if(side&&(l!=3||!fallen(dice)))continue;
                        if(!survive(g,*managed,l,luck,chance,0.f,{}))continue;
                        if(side)r.zone=0.f;
                        layer[l].push_back(g);
                        continue;
                    }
                    r.marsh=.02f;r.zone=limit(std::max(here.life,.28f+.30f*here.wet)+.40f*shelter);r.patchiness=.8f*patch;
                    r.aridity=limit(here.dry*(side?1.f:.75f));r.pigment=here.pigment;              // rain runs off the stone to these roots
                    layer[l].push_back(g);
                }
            }
            for(auto& l:layer)l.shrink_to_fit();
        }
    };
    static std::shared_ptr<const Verge> verge(const civ::Curb& q){
        using Store=TreeRange::Cache<Verge,16,0,8>;const uint64_t k=civ::mix64(q.id^uint64_t(std::llround(q.from*1000)));
        const int x=int(uint32_t(k)),y=int(uint32_t(k>>32));
        return Store::bank(x,y).get(x,y,[&](const Verge& r){return r.edge==&q;},[&](Verge& r){r.sow(q);});
    }
    // Sparse inventory of protected columns. Generated on the immutable
    // planting chart, then shared by all cameras. These are geometric
    // constraints, never authored tree colors, species or branch poses.
    struct Headroom {
        struct Cell {
            int16_t ix,iz;
            int32_t mm;
            uint16_t radius,depth;
            bool operator<(const Cell& other)const{
                return ix!=other.ix?ix<other.ix:iz!=other.iz?iz<other.iz:mm<other.mm;
            }
        };
        std::vector<Cell> cells;
        bool active=false;
        Headroom(){
            const char* name=std::getenv("PERI_CIV_CROWNS");
            if(!name||!*name)return;
            active=true;
            auto* input=std::fopen(name,"rb");
            int count=0,x=0,z=0,y=0,r=0,d=0;
            if(input&&std::fscanf(input,"CVC1 %d",&count)==1&&count>0&&count<=1000000){
                cells.reserve(size_t(count));
                for(int i=0;i<count;i++){
                    if(std::fscanf(input,"%d%d%d%d%d",&x,&z,&y,&r,&d)!=5||
                       x<-32768||x>32767||z<-32768||z>32767||
                       r<1||r>65535||d<1||d>65535)break;
                    const Cell c{int16_t(x),int16_t(z),int32_t(y),uint16_t(r),uint16_t(d)};
                    if(!cells.empty()&&!(cells.back()<c))break;
                    cells.push_back(c);
                }
            }
            if(input)std::fclose(input);
            if(count<=0||int(cells.size())!=count){
                cells.clear();
                std::fprintf(stderr,"PERI_CIV_CROWNS: invalid clearance ledger, deck trees withheld\n");
            }
        }
        static const Headroom& ledger(){static const Headroom h;return h;}
        const Cell* find(const civ::Plot& p)const{
            const double x=std::floor(p.chartX/civ::Plot::orchardPitch);
            const double z=std::floor(p.chartZ/civ::Plot::orchardPitch);
            if(!(x>=-32768&&x<=32767&&z>=-32768&&z<=32767&&std::abs(p.chartY)<2.e6))return nullptr;
            const Cell key{int16_t(x),int16_t(z),int32_t(std::llround(p.chartY*1000.)),0,0};
            const auto it=std::lower_bound(cells.begin(),cells.end(),key);
            return it==cells.end()||key<*it?nullptr:&*it;
        }
    };
    // Map the planted lattice through the *surface* chart. A rectangle
    // may be clipped, rotated, mirrored or subdivided by the builder.
    // Invert the two affine coordinates once for all sites in this plot.
    struct Orchard {
        int across=0,down=0;
        double x0=0,z0=0,dx=0,dz=0,ex=0,ez=0;
        bool mapped=false;
        explicit Orchard(const civ::Bed& b) {
            const auto& w=b.w;
            const auto c=civ::plot(b,w.origin);
            if(c.type==civ::Plot::ground){
                // An elevated deck with no authoring chart has no
                // tree positions. Do not scatter wild trees onto paths.
                const double high=civ::RADIUS[0]+10390.;
                mapped=civ::dot(w.origin,w.origin)>high*high;
                return;
            }
            mapped=true;
            if(c.type==civ::Plot::bank||w.headroom<2.||w.depth<.4)return;
            const auto a=civ::plot(b,w.origin+w.u),d=civ::plot(b,w.origin+w.v);
            const double ux=a.chartX-c.chartX,uz=a.chartZ-c.chartZ;
            const double vx=d.chartX-c.chartX,vz=d.chartZ-c.chartZ;
            const double det=ux*vz-uz*vx;
            if(!(std::abs(det)>.41))return;
            double lx=1.e20,hx=-1.e20,lz=1.e20,hz=-1.e20;
            for(int i=0;i<w.count;++i){
                const auto p=w.outline[i];
                const double x=c.chartX+p[0]*ux+p[1]*vx,z=c.chartZ+p[0]*uz+p[1]*vz;
                lx=std::min(lx,x);hx=std::max(hx,x);lz=std::min(lz,z);hz=std::max(hz,z);
            }
            constexpr double pitch=civ::Plot::orchardPitch;
            const double x=std::ceil(lx/pitch-.5),z=std::ceil(lz/pitch-.5);
            across=std::max(0,int(std::floor(hx/pitch-.5)-x+1.));
            down=std::max(0,int(std::floor(hz/pitch-.5)-z+1.));
            const double ax=(x+.5)*pitch-c.chartX,az=(z+.5)*pitch-c.chartZ;
            x0=(ax*vz-az*vx)/det;z0=(az*ux-ax*uz)/det;
            dx=pitch*vz/det;dz=-pitch*uz/det;
            ex=-pitch*vx/det;ez=pitch*ux/det;
        }
    };
    // One tree in the middle third of a bed that has room for it. Kind, age and size by the engine's own succession, as for a wild tree.
    static bool stem(const civ::Bed& b,int number,TreeRange::Bough& q,civ::D3& foot,
                     const Orchard* row=nullptr,const TreeRange::Tile* owner=nullptr){
        if(!row){
            const Orchard local(b);
            return stem(b,number,q,foot,&local,owner);
        }
        const auto& w=b.w;
        Dice dice{uint32_t(civ::mix64(w.bed^civ::mix64(uint64_t(number)+0x5eedull)))};
        double lo[2]={1e9,1e9},hi[2]={-1e9,-1e9};
        for(int i=0;i<w.count;i++)for(int k=0;k<2;k++){lo[k]=std::min(lo[k],w.outline[i][k]);hi[k]=std::max(hi[k],w.outline[i][k]);}
        const int across=std::max(1,int((hi[0]-lo[0])/spacing)),i=number%across,j=number/across,down=std::max(1,int((hi[1]-lo[1])/spacing));
        const double loose=b.old?.1:.5;
        double x=lo[0]+(hi[0]-lo[0])*(i+.5+(dice()-.5)*loose)/across,y=lo[1]+(hi[1]-lo[1])*(j+.5+(dice()-.5)*loose)/down;
        if(row->mapped){
            if(number<0||number>=row->across*row->down)return false;
            const int a=number%row->across,c=number/row->across;
            x=row->x0+row->dx*a+row->ex*c;y=row->z0+row->dz*a+row->ez*c;
        }
        const float luck=dice(),roll=dice(),years=dice(),age=b.old?1.f:years;
        const uint32_t code=dice.h;
        double room;
        const double edge=b.inside(x,y,room);
        if(edge<.25||(!row->mapped&&luck>.62f&&!b.old&&!(ordinaryPlaces(b)==1&&w.depth>=1.)))return false;           // a deep pit was dug for its tree
        float h,soil;b.rise(x,y,h,soil);
        if(soil<.3f)return false;
        foot=w.origin+w.u*x+w.v*y+w.normal*double(h);
        const civ::D3 n=civ::unit(foot);
        // The narrow owner test is identical to join's tile ownership.
        // Perform it before expensive site ecology for all adjacent plots.
        if(owner){
            const double site[3]={n.x,n.y,n.z},R=civ::RADIUS[0];
            const int a=(owner->axis+1)%3,c=(owner->axis+2)%3;
            if((site[owner->axis]<0?-1:1)!=owner->side)return false;
            const int col=int(std::floor(site[a]*R/TreeRange::cell))-owner->i*TreeRange::side;
            const int rowIndex=int(std::floor(site[c]*R/TreeRange::cell))-owner->j*TreeRange::side;
            if(col<0||col>=TreeRange::side||rowIndex<0||rowIndex>=TreeRange::side)return false;
        }
        const Headroom::Cell* roomAbove=nullptr;
        if(row->mapped){
            const auto region=civ::plot(b,foot);
            if(region.type!=civ::Plot::orchard||region.path<=.70||region.tree>.01)return false;
            const auto& stock=Headroom::ledger();
            if(stock.active){
                if(std::abs(h)>.001f)return false;
                // The key identifies a layer in the signed seat list.
                // Rounded Earth can lift that seat by half a millimetre.
                // Keep the actual foot at its solved top, but look up the
                // surveyed position before the surface height correction.
                const auto seat=h==0.f?region:civ::plot(b,foot-w.normal*double(h));
                if(!(roomAbove=stock.find(seat)))return false;
            }
        }
        // A registered imported orchard grows from its mainland
        // seed bank. The actual lean, headroom and foot remain here.
        const double R=civ::RADIUS[0];
        auto origin=n;
        double elevation=civ::dot(foot,n)-R;
        const bool imported=CivicHabitat::source(b,origin,elevation);
        const double dir[3]={origin.x,origin.y,origin.z};
        const auto state=succession::settle(dir[0]*R,dir[1]*R,dir[2]*R,woodlandAt(dir[0]*R,dir[1]*R,dir[2]*R));
        const auto wide=[](float type){return type<.266f?.178f:type>.81f?.371f:.307f;};
        const double latitude=biosphere::latitude(dir[0],dir[1],dir[2]);
        const bool nursery=CivicHabitat::managed()&&biosphere::seasonal();
        const float climateC=nursery?plantHabit::annual(V(small(origin)),F(float(elevation))).v[0]:10.f;
        // LEY2 establishment bounds. The native seed rain includes a
        // small immigrant component even where no tree could establish.
        // A deliberately dug pit still needs a viable perennial.
        if(climateC<=-22.f||climateC>=42.f)return false;
        auto accepts=[&](float type){
            return type<.266f?climateC<19.f:type>.81f?climateC>3.f:climateC>-11.f;
        };
        auto plant=[&](float rank){
            auto next=succession::grow(state,latitude,elevation,rank,age);
            if(!nursery||accepts(next.type))return next;
            // Keep the original authoring draws for age, habit and
            // branch geometry. Sample only the incompatible species again.
            Dice donor{mixBits(code^uint32_t(rank*16777216.f)^0x350eedu)};
            for(int j=0;j<12;++j){
                next=succession::grow(state,latitude,elevation,donor(),age);
                if(accepts(next.type))return next;
            }
            next.type=climateC<=-11.f?.11f:.54f;
            return next;
        };
        auto traits=plant(roll);
        if(b.old){
            Dice lone{mixBits(code^0x10a3f7u)};
            for(int k=0;k<24;k++){
                const auto other=plant(lone());
                if(wide(other.type)*other.span>wide(traits.type)*traits.span)traits=other;
            }
        }
        const float amount=float(state.amount),type=traits.type;
        const bool pine=type<.266f,fan=type>.81f;
        float height=(3.25f+9.3f*std::sqrt(age))*(.769f+.431f*amount)*(.78f+.46f*(b.old?std::max(.9f,dice()):dice()))*traits.stature;
        const float thick=dice(),slim=(.01f+.016f*(b.old?1.f+.35f*thick:thick))*traits.stout;    // an old trunk is thick for its height
        // Stand projection and explicit branches share phase, bark, hue and
        // scaffold. Keep the bed's original third draw for its spread so
        // that clearance and the planted roster remain unchanged.
        q.branchKey=dice.h;q.seed=dice();dice();q.hue=dice();
        dice();
        const float open_=q.hue,spread=wide(type)*(.77f+.37f*(b.old?1.f:open_))*traits.span;
        // A bed is a pot: soil depth, free air and the room to the sides limit the tree, not the other way round.
        height=std::min({height,float(w.depth)*9.f,float(w.headroom)/1.12f,float(std::max(room,edge))/std::max(.05f,spread)});
        const int chosen=Arboretum::choose(state,type,age,elevation,code);
        if(roomAbove){
            // The broad physical bound already follows every wind joint
            // and the longest leaf path. Include projection padding and
            // the shift of its centre relative to the deck's true normal.
            const float reserve=1.14f*(pine?.178f:fan?.371f:.307f);
            const double extent=TreeRange::envelope(chosen,code)*std::max(1.f,spread/reserve);
            const double normal=civ::dot(n,w.normal);
            const double drift=.52*std::sqrt(std::max(0.,1.-normal*normal));
            const double radius=roomAbove->radius*.001;
            // Each stored cylinder is clear from its seat to twice its
            // radius. A minimum ratio of .52 also bounds the top face.
            height=std::min(height,float((radius-2.)/(std::max(.52,extent)+drift)));
        }
        // A crown may overhang the plot. A trunk or a root may not.
        // Test the three tapered shafts in the plot's own frame,
        // including both extrema of their wind deflection. First make
        // room for an upright leader, then retain as much lean as fits.
        const double vertical=civ::dot(n,w.normal);
        const double tilt=std::sqrt(std::max(0.,1.-vertical*vertical));
        const double depth=roomAbove?std::min(double(w.depth),.001*roomAbove->depth):double(w.depth);
        const double column=std::max(.0,depth+std::min(.0,double(h))-.003);
        if(.68*vertical+height*slim*(tilt+.026)>column)
            height=std::min(height,float(column/(.137*vertical+slim*(tilt+.026))));
        const double tip=pine?.013:.109;
        if(height<1.8f)return false;
        double reserve=1.e6;
        for(int e=0;e<w.count;e++){
            if(w.seams>>e&1)continue;
            const double *a=w.outline[e],*z=w.outline[(e+1)%w.count];
            double dx=z[0]-a[0],dy=z[1]-a[1],l=std::sqrt(dx*dx+dy*dy);
            if(l<1.e-6)continue;
            const civ::D3 wall=(w.u*dy-w.v*dx)*(1./l);
            const double span=(dx*(y-a[1])-dy*(x-a[0]))/l-.005;
            const double drift=civ::dot(wall,n);
            const double reach=std::max({2.42*slim,-.137*drift+slim,
                         .313*drift+slim,.603*drift+.774*slim,.922*drift+.51*slim+.0057});
            height=std::min(height,float(span/reach));
            reserve=std::min(reserve,(span/height-std::max({.313*drift+slim,
                        .603*drift+.774*slim,.922*drift+.51*slim+.0057}))/tip);
        }
        const float adopt=limit(float(reserve));
        q.lean=uint8_t(255.f*adopt);
        if(height<1.8f)return false;
        const Frame site=[&]{Frame f;f.init(0,dir[0],dir[1],dir[2]);return f;}();
        const float wet=limit(float(w.rain+w.water*(1.-w.rain)));
        q.up=small(n);q.height=height;q.girth=height*slim;q.spread=height*spread;q.amount=amount;q.pine=pine;q.fan=fan;
        const Vec east=unit(cross3(std::abs(q.up.y)>.96f?Vec{1,0,0}:Vec{0,1,0},q.up)),north=cross3(q.up,east);
        q.bend=add(scale(east,std::cos(q.seed*6.283185307f)),scale(north,std::sin(q.seed*6.283185307f)));
        q.axis=unit(step(q.up,q.bend,(pine?.0141f:.1175f)*(q.lean/255.f)));
        q.aridity=TreeRange::civDrought(q.up,state)*waterStress(site,0.f)*(1.f-wet);
        q.form=chosen;
        // The same functions the wild trees ask. The bed's water counts like a river bank's.
        q.family=TreeRange::civLineage(site,state,elevation,small(w.normal),q.form,dir,R,code,waterStress(site,0.f)*(1.f-wet),0.f);
        if(CivicHabitat::managed())CivicHabitat::crown(q,site,w,state,elevation,dir,R,code,imported,n);
        q.code=dice.h;if(Scaffold::palm(q.form,q.code%48u))q.code-=8u;q.terrainNormal=small(w.normal);q.bed=&b;
        return true;
    }
    static constexpr double spacing=4.2;                                               // metres between trees of one bed, our choice
    static int places(const civ::Bed& b){
        const Orchard row(b);
        return row.mapped?row.across*row.down:ordinaryPlaces(b);
    }
    static int ordinaryPlaces(const civ::Bed& b){
        double lo[2]={1e9,1e9},hi[2]={-1e9,-1e9};
        for(int i=0;i<b.w.count;i++)for(int k=0;k<2;k++){lo[k]=std::min(lo[k],b.w.outline[i][k]);hi[k]=std::max(hi[k],b.w.outline[i][k]);}
        return std::max(1,int((hi[0]-lo[0])/spacing))*std::max(1,int((hi[1]-lo[1])/spacing));
    }
    // Where trees really stand in beds that carry the lawn: stem() itself is asked, once for the whole town.
    struct Trunks {
        std::vector<civ::D3> at;std::unordered_map<uint64_t,std::vector<uint32_t>> grid;
        static constexpr double cell=2.;
        static int lot(double v){return int(std::floor(v/cell));}
        static uint64_t key(int x,int y,int z){return civ::mix64(uint64_t(uint32_t(x))|uint64_t(uint32_t(y))<<32)^civ::mix64(uint64_t(uint32_t(z))+77);}
        static const Trunks& all(){
            static const Trunks made=[]{
                Trunks t;
                for(const auto& bed:civ::growth().beds){
                    if(!bed.lawn||bed.w.depth<.4||bed.w.headroom<2.)continue;
                    const int slots=places(bed);
                    for(int k=0;k<slots;k++){
                        TreeRange::Bough tree{};civ::D3 p;if(!stem(bed,k,tree,p))continue;
                        const uint32_t id=uint32_t(t.at.size());t.at.push_back(p);
                        for(int x=-1;x<2;x++)for(int y=-1;y<2;y++)for(int z=-1;z<2;z++)
                            t.grid[key(lot(p.x)+x,lot(p.y)+y,lot(p.z)+z)].push_back(id);
                    }
                }
                return t;
            }();
            return made;
        }
    };
    // Share of the sward left round a town tree: 0 at the trunk, whole again from a ragged .40 to .70 m on.
    // dir is a unit vector. Only for places in a town that is already published.
    static float trodden(const double* dir,double radius){
        const auto& t=Trunks::all();if(t.at.empty())return 1.f;
        const civ::D3 n{dir[0],dir[1],dir[2]},p=n*radius;
        const auto c=t.grid.find(Trunks::key(Trunks::lot(p.x),Trunks::lot(p.y),Trunks::lot(p.z)));if(c==t.grid.end())return 1.f;
        double most=1.;
        for(const uint32_t i:c->second){const civ::D3 d=p-t.at[i];const double up=civ::dot(d,n);most=std::min(most,civ::dot(d,d)-up*up);}
        if(most>=.52)return 1.f;
        const float edge=.46f+.18f*heapGrid(dir,radius*5.5,7919);      // the bays of the edge are a hand wide
        return smooth1((float(std::sqrt(std::max(0.,most)))-edge)*8.f+.5f);
    }
    // Adds the trees of all beds in this tile, in the tile's order of rows. Called from Tile::generate while row[] still counts.
    static void join(TreeRange::Tile& t,Vec& low,Vec& high){
        const auto& g=civ::growth();
        if(g.beds.empty()||!g.near(t.anchor,1.8*TreeRange::width))return;
        struct Item {TreeRange::Bough tree;TreeRange::Tile::World at;int row;};
        std::vector<Item> all;
        const int a=(t.axis+1)%3,b=(t.axis+2)%3;
        constexpr double R=planets[0][0]*1.e6;
        const civ::D3 centre=civ::unit({t.anchor[0],t.anchor[1],t.anchor[2]});
        const auto close=civ::Growth::pick(g.bedGroups,[&](civ::D3 m,double r){const civ::D3 d=(civ::unit(m)-centre)*R;const double far=TreeRange::width*1.8+r;return civ::dot(d,d)<=far*far;});
        for(const uint32_t number:close){
            const auto& bed=g.beds[number];
            if(bed.w.depth<.4||bed.w.headroom<2.)continue;
            const civ::D3 d=(civ::unit(bed.middle)-centre)*R;
            const double far=TreeRange::width*1.8+bed.bound;                           // the chart stretches a tile by up to 1.74
            if(civ::dot(d,d)>far*far)continue;
            const Orchard row(bed);
            const int slots=row.mapped?row.across*row.down:ordinaryPlaces(bed);
            for(int k=0;k<slots;k++){
                Item q{};civ::D3 p;
                if(!stem(bed,k,q.tree,p,&row,&t))continue;
                const civ::D3 n3=civ::unit(p);const double w[3]={n3.x*R,n3.y*R,n3.z*R};
                if((w[t.axis]<0?-1:1)!=t.side)continue;
                const int x=int(std::floor(w[a]/TreeRange::cell))-t.i*TreeRange::side,y=int(std::floor(w[b]/TreeRange::cell))-t.j*TreeRange::side;
                if(x<0||y<0||x>=TreeRange::side||y>=TreeRange::side)continue;
                q.at={{p.x,p.y,p.z},uint8_t(x)};q.row=y;
                q.tree.base={float(p.x-t.anchor[0]),float(p.y-t.anchor[1]),float(p.z-t.anchor[2])};
                const Vec& v=q.tree.base;
                low={std::min(low.x,v.x),std::min(low.y,v.y),std::min(low.z,v.z)};
                high={std::max(high.x,v.x),std::max(high.y,v.y),std::max(high.z,v.z)};
                all.push_back(q);
            }
        }
        if(all.empty())return;
        std::vector<TreeRange::Bough> trees;std::vector<TreeRange::Tile::World> positions;
        size_t next=0;
        for(int r=0;r<TreeRange::side;r++){
            for(int k=0;k<t.row[r+1];k++,next++){trees.push_back(t.trees[next]);positions.push_back(t.positions[next]);}
            int more=0;
            for(auto& q:all)if(q.row==r){trees.push_back(q.tree);positions.push_back(q.at);more++;}
            t.row[r+1]=uint16_t(t.row[r+1]+more);
        }
        t.trees.swap(trees);t.positions.swap(positions);
    }
    // Collar::grow asks the planet for the ground under each root flare. The same flare on the bed's own surface.
    static void flare(Collar& c,const civ::Bed& b,const double* at,const TreeRange::Bough& q){
        const auto& w=b.w;const civ::D3 foot{at[0],at[1],at[2]};
        const Vec across=cross3(q.up,q.bend);const float girth=q.girth;
        const double fall=std::max(.2,civ::dot(w.normal,civ::unit(foot)));
        const civ::D3 start=foot-w.origin;
        double space;
        const double edge=b.inside(civ::dot(start,w.u),civ::dot(start,w.v),space);
        // Preserve the root pattern that accompanied the original bed.
        Dice dice{q.branchKey};
        dice();dice();dice();
        dice.h=mixBits(dice.h^0x56ca7c45u);
        for(int i=0;i<Collar::arms;++i){
            const float a=1.570796327f*i+.642f*(dice()-.5f);
            const Vec radial=step(scale(q.bend,std::cos(a)),across,std::sin(a)),side=cross3(q.up,radial);
            const float extension=girth*(3.74f+2.42f*dice()),deflect=girth*(dice()-.5f);
            const float turn=dice()>.5f?1.f:-1.f,split=turn*girth*(.65f+.81f*dice());
            c.weight[i]=girth*(.88f+.26f*dice());
            c.shoulder[i]=step(scale(q.up,girth*(1.46f+.79f*dice())),radial,.411f*girth);
            Vec* p=c.ground+4*i;
            p[0]=step(scale(radial,1.203f*girth),side,.271f*deflect);
            p[1]=step(scale(radial,.583f*extension),side,.96f*deflect);
            p[2]=step(scale(radial,extension),side,.753f*deflect-.327f*split);
            p[3]=step(scale(radial,.832f*extension),side,.96f*deflect+split);
            // The plane may be tilted. Projecting the flare along
            // gravity onto it stretches a horizontal arm by at most
            // 1/fall. Preserve its fork by retracting all four joints.
            if(edge<7.7*girth/fall){
                const double room=(edge-.004)*fall-.82*c.weight[i];
                float factor=1.f;
                for(int k=0;k<4;k++)factor=std::min(factor,float(room/std::sqrt(dot3(p[k],p[k]))));
                for(int k=0;k<4;k++)p[k]=scale(p[k],std::max(.0f,factor));
            }
            constexpr float exposure[4]={.244f,.037f,-.328f,-.264f};
            for(int k=0;k<4;k++){
                const civ::D3 d=foot+civ::D3{p[k].x,p[k].y,p[k].z}-w.origin;
                float h,soil;b.rise(civ::dot(d,w.u),civ::dot(d,w.v),h,soil);
                p[k]=step(p[k],q.up,float((h-civ::dot(d,w.normal))/fall)+c.weight[i]*exposure[k]);
            }
        }
    }
};
// How much farther away things look through this lens than through the usual one (tanHalf .55): exactly 1 there, .001 at 1000 times.
static float civLens(const Camera& c){return c.tanHalf/.55f;}
float cramped=1e9f,lowly=1e9f;Vec leaning{0,0,0};                             // largest size and lean of the plant being drawn: CivBeds::settle(). Wild plants: no limit, no lean
uint32_t kinship=0;bool tended=false;                    // 0: each plant its own kind, else all with this number are of one; tended: in a bed somebody keeps
float bedStretch=1.f;float lensed=1.f;                                                  // shoot() gets the distance as it looks; divided by this it is the real one
static bool civInPicture(const Camera& c,Vec p,float r){          // may a ball touch the picture?
    const float z=dot3(p,c.forward),wide=c.tanHalf*float(c.w)/c.h;
    return z>-r&&std::abs(dot3(p,c.right))<=z*wide+r*std::sqrt(1.f+wide*wide)&&std::abs(dot3(p,c.up))<=z*c.tanHalf+r*std::sqrt(1.f+c.tanHalf*c.tanHalf);
}
// Beds or climbers near enough, for this lens, to have leaves drawn? From above, or through a long lens, no wild tree need be near.
static bool civInSight(const Camera& c){
    const auto& g=civ::growth();const civ::D3 e{c.nearEye[0]*1.e6,c.nearEye[1]*1.e6,c.nearEye[2]*1.e6};const float lens=civLens(c),pixels=.5f*c.h/c.tanHalf;
    if(!g.beds.empty()&&g.near(&e.x,CivBeds::outer()/lens))for(const auto& q:g.bedGroups){
        const auto seen=[&](civ::D3 m,double r){const civ::D3 d=m-e;return (std::sqrt(civ::dot(d,d))-r)*lens<CivBeds::outer()&&civInPicture(c,CivBeds::small(d),float(r)+6.5f);};
        if(seen(q.middle,q.bound))for(const uint32_t i:q.list)if(seen(g.beds[i].middle,g.beds[i].bound))return true;
    }
    if(!g.edges.empty()&&g.near(&e.x,CivBeds::range[4]/lens))for(const auto& q:g.edgeGroups){
        const auto seen=[&](civ::D3 m,double r){const civ::D3 d=m-e;return (std::sqrt(civ::dot(d,d))-r)*lens<CivBeds::range[4]&&civInPicture(c,CivBeds::small(d),float(r)+6.5f);};
        if(seen(q.middle,q.bound))for(const uint32_t i:q.list)if(seen(g.edges[i].middle,g.edges[i].bound))return true;
    }
    if(!g.vines.empty()&&g.near(&e.x,4000./lens))for(const auto& q:g.vineGroups){
        const auto seen=[&](civ::D3 m,double r,float size){const Vec p=CivBeds::small(m-e);const float b=float(r);return CivVines::share(size*pixels/std::max(.25f,dot3(p,c.forward)-b)).seen>0.f&&civInPicture(c,p,b);};
        if(seen(q.middle,q.bound,1.6f))for(const uint32_t i:q.list)if(seen(g.vines[i].middle,g.vines[i].bound,CivVines::kind(g.vines[i]).size))return true;
    }
    return false;
}
// A built terrace can meet the eye above a cliff or open sea.
static int plantedLight(){
    static const int mode=[](){const char* q=std::getenv("PERI_CIV_LEAF_LIGHT");return q?std::atoi(q):0;}();
    return mode;
}
static float plantedDistance(const Camera& c){
    const auto& g=civ::growth();
    if(!(plantedLight()&2)||(g.beds.empty()&&g.edges.empty()))return 1.e9f;
    const civ::D3 e{c.nearEye[0]*1.e6,c.nearEye[1]*1.e6,c.nearEye[2]*1.e6};
    double nearest=11.;
    auto collect=[&](const auto& groups,const auto& all){
        for(const auto& q:groups){
            const auto v=q.middle-e;
            if(civ::dot(v,v)>(q.bound+nearest)*(q.bound+nearest))continue;
            for(const auto i:q.list){
                const auto& bed=all[i];const auto d=bed.middle-e;
                nearest=std::min(nearest,std::sqrt(civ::dot(d,d))-bed.bound);
            }
        }
    };
    collect(g.bedGroups,g.beds);collect(g.edgeGroups,g.edges);
    return float(nearest);
}
// What meadow() prepares, without wild plants, waterfalls and spray: the city's green alone.
void civAlone(const Camera& c,const Frame& frame){
    const float nearBed=plantedDistance(c);
    if(nearBed<11.f)brush.begin(c,frame,sun,nearBed);
    else{brush.active=brush.hidden=false;brush.strength=0.f;}
    dapple.begin(c,frame,sun,air.shade);clearRapids();prepareLeaves();focal=.5f*c.h/c.tanHalf;
    civBeds(c,frame);civVines(c,frame);
}
// The small plants of all beds in sight, after meadow(): in the ground shards, split among them, in the engine's order of layers.
IN_PLANTING void civBeds(const Camera& c,const Frame& frame)
#ifdef PART_PLANTING
{
    const auto& g=civ::growth();
    const bool native=CivBeds::native();
    // Absence of the sea floor says nothing about a planted deck.
    static const bool masked=std::getenv("PERI_TEST_BEDMASK")!=nullptr;if(masked)return;
    if((g.beds.empty()&&g.edges.empty())||(!native&&DeepFloor::absent(frame)))return;
    const double eye[3]={c.nearEye[0]*1.e6,c.nearEye[1]*1.e6,c.nearEye[2]*1.e6};
    const float lens=civLens(c);if(!g.near(eye,CivBeds::outer()/lens))return;
    const civ::D3 e{eye[0],eye[1],eye[2]};
    std::vector<std::pair<float,std::shared_ptr<const CivBeds::Roots>>> here;std::vector<std::pair<float,uint32_t>> want;
    for(const uint32_t number:civ::Growth::pick(g.bedGroups,[&](civ::D3 m,double r){const civ::D3 d=m-e;const double far=CivBeds::outer()/lens+r;return civ::dot(d,d)<far*far;})){
        const auto& b=g.beds[number];const civ::D3 d=b.middle-e;const double l=std::sqrt(civ::dot(d,d))-b.bound;
        // civInPicture already tests the rear plane with a margin
        // for the whole shoot. Keep nearer casters on either side
        // of the camera so that turning around cannot switch them off.
        if(l*lens<CivBeds::outer()&&(l<9.8||civInPicture(c,CivBeds::small(d),float(b.bound)+6.5f)))want.push_back({float(l*lens),number});
    }
    // What nobody has seen yet is grown first, each thread its own share, so that they do not all wait for the same bed.
    std::vector<std::pair<float,std::shared_ptr<const CivBeds::Nursery>>> plots;
    if(native){
        if(shards>1)for(size_t k=size_t(shard);k<want.size();k+=size_t(shards))CivBeds::siteOf(g.beds[want[k].second]);
        for(const auto& w:want)plots.push_back({w.first,CivBeds::siteOf(g.beds[w.second])});
    }else{
        if(shards>1)for(size_t k=size_t(shard);k<want.size();k+=size_t(shards))CivBeds::roots(g.beds[want[k].second]);
        for(const auto& w:want)here.push_back({w.first,CivBeds::roots(g.beds[w.second])});
    }
    std::vector<std::pair<float,std::shared_ptr<const CivBeds::Verge>>> along;want.clear();
    for(const uint32_t number:civ::Growth::pick(g.edgeGroups,[&](civ::D3 m,double r){const civ::D3 d=m-e;const double far=CivBeds::range[4]/lens+r;return civ::dot(d,d)<far*far;})){
        const auto& b=g.edges[number];const civ::D3 d=b.middle-e;const double l=std::sqrt(civ::dot(d,d))-b.bound;
        if(l*lens<CivBeds::range[4]&&(l<9.8||civInPicture(c,CivBeds::small(d),float(b.bound)+6.5f)))want.push_back({float(l*lens),number});
    }
    if(shards>1)for(size_t k=size_t(shard);k<want.size();k+=size_t(shards))CivBeds::verge(g.edges[want[k].second]);
    for(const auto& w:want)along.push_back({w.first,CivBeds::verge(g.edges[w.second])});
    CIV_NOTE(Roots);CIV_ASKED((long long)(plots.size()+here.size()+along.size()));
    const float before=stress;lensed=lens;bedStretch=CivBeds::stretch();
    struct Memo {std::once_flag once;CivBeds::Canopy canopy;};static std::mutex gate_;static std::unordered_map<const CivBeds::Nursery*,std::pair<std::weak_ptr<const CivBeds::Nursery>,std::shared_ptr<Memo>>> memo_;
    std::vector<std::shared_ptr<Memo>> stands;
    if(foliage::LampDepth::slant()>0.f)for(const auto& p:plots){
        std::shared_ptr<Memo> m;{std::lock_guard<std::mutex> hold(gate_);if(memo_.size()>8192)memo_.clear();auto& q=memo_[p.second.get()];if(!q.second||q.first.lock()!=p.second)q={p.second,std::make_shared<Memo>()};m=q.second;}
        std::call_once(m->once,[&]{m->canopy=CivBeds::canopy(*p.second->bed);});stands.push_back(std::move(m));}
    for(int layer=5;layer>=0;--layer){
        const float reach=CivBeds::reach(layer);
        auto emit=[&](const CivBeds::Seed& s,Vec donor={},double height=-1.){
            const Vec base=CivBeds::small(s.at-e);cramped=s.most;lowly=s.low;leaning=s.lean;kinship=s.kin;
            const float dist=std::sqrt(dot3(base,base))*lens;
            if(dist<reach)shoot({s.site,s.code,base,s.dice,dist,CivBeds::pad[layer],reach,layer},c,donor,height);
        };
        for(size_t plot_=0;plot_<plots.size();++plot_)if(const auto& p=plots[plot_];p.first<reach){
            const auto& donor=p.second->habitat;tended=civ::useFor(p.second->bed->w)!=nullptr;
            CivBeds::visit(*p.second,layer,e,lens,shard,shards,[&](const CivBeds::Seed& s){
                if(!stands.empty()){const auto& k=stands[plot_]->canopy;const auto& w=p.second->bed->w;const auto a=s.at-w.origin;stand.area=k.over.empty()?k.all():k.above(civ::dot(a,w.u),civ::dot(a,w.v));stand.tall=std::max(.08f,1.25f*k.tall);stand.base=CivBeds::small(s.at-e);stand.up=CivBeds::small(w.normal);}
                emit(s,donor.donor,donor.imported?double(donor.donorMetres):-1.);
            });
            stand.area=-1.f;tended=false;
        }
        for(size_t k=0;k<here.size()+along.size();k++){
            const bool bed=k<here.size();const float gap=bed?here[k].first:along[k-here.size()].first;
            if(gap>=reach)continue;
            const auto& seeds=bed?here[k].second->layer[layer]:along[k-here.size()].second->layer[layer];
            for(size_t i=size_t(shard);i<seeds.size();i+=size_t(shards))emit(seeds[i]);
        }
    }
    stress=before;lensed=1.f;bedStretch=1.f;cramped=lowly=1e9f;leaning={0,0,0};kinship=0;
}
#else
;
#endif
// Lets leaves shade what people built. Call right before garden->draw, when buildings are already in color and depth.
//   built = 1 where the visible surface is ours, key/warm = share (0..1 per colour) of its LINEAR light that comes straight
//   from the white and the amber sun, as seedbed-light.hpp fills it for the soil. Lamps and sky stay out of both.
static void civReceive(F built,F depth,V key,V warm,V sky=V(0),F bare=F(0)){
    auto& f=foliage::flux;
    const auto ours=built>0.f;
    f.soil=sel(ours,built,f.soil);f.soilDepth=sel(ours,depth,f.soilDepth);
    if(plantedLight()&1){
        // Never borrow a buried terrestrial receiver from behind
        // a wall. Real local tree closure still comes from the field.
        f.soilSky=sel(ours,foliage::saturate(sky),f.soilSky);
        if(foliage::landEnabled()){
            f.standGap=sel(ours,bare*f.standGap,f.standGap);
            f.overhead=sel(ours,mix(F(1),f.overhead,bare),f.overhead);
            f.cool=sel(ours,mix(F(1),f.cool,bare),f.cool);
            V leaf=foliage::localReturn?V(foliage::localReturn->leaf):V(0);
            f.groundBounce=sel(ours,mix(leaf,f.groundBounce,bare),f.groundBounce);
        }
    }
    f.soilKey=sel(ours,foliage::saturate(key),f.soilKey);f.soilWarm=sel(ours,foliage::saturate(warm),f.soilWarm);
}
