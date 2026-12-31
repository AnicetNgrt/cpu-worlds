#pragma once
#include "parts.hpp"
// Included as part of Garden. Render the same planet-fixed stands as
// groves(), retaining the scatter seed, occupied cells and physical roots.
// Tile geometry never depends on which camera caused the cache miss.

    static float rooting(const Frame& site){return alluvial::rooting(site);}
struct TreeRange{
    // The local bed sets a stem's roots and vigour. Its climate is
    // inherited from the PVE district. Read the district elevation
    // using the same four nodes and weights as province::district7302.
    // The root solver already located the folded chart coordinates.
    static float habitatHeight(const Frame& site,float height){
        const auto* map=plates::pelagos().channels;
        if(!map)return height;
        const auto& c=site.crust;
        int stride=c.extent+2;
        const auto* at=map+c.i0+stride*c.j0;
        auto pair=[&](int i){
            float a=float(at[i]&32767u),b=float(at[i+1]&32767u);
            return a+(b-a)*c.startX;
        };
        float a=pair(0),b=pair(stride);
        return 7790.f+(a+(b-a)*c.startY)*(1.f/3);
    }
    static constexpr int side=16;
    static constexpr double cell=6.125, width=cell*side;
    static constexpr float reach=2140.f;
    // A built terrace can carry roots above the climatic treeline or
    // above an otherwise empty seabed. The plant registry is immutable
    // after publication. Every convex plot is contained in its group
    // sphere; reserve an extra metre for the bed surface and rounding.
    struct Inhabited {
        float bottom=7790.f,top=landsheet::on()?13300.f:10390.f;      // trees of the land sheet climb as high as its summers allow
        bool planted=false;
    };
    static Inhabited inhabited(const Frame& frame,double reach){
        const auto& g=civ::growth();
        if(g.beds.empty()||!g.near(frame.crust.xyz,reach+256.))return {};
        static const Inhabited district=[](){
            Inhabited result;
            for(const auto& group:civ::growth().bedGroups){
                double h=std::sqrt(civ::dot(group.middle,group.middle))-civ::RADIUS[0];
                result.bottom=std::min(result.bottom,float(std::floor(h-group.bound-1.)));
                result.top=std::max(result.top,float(std::ceil(h+group.bound+1.)));
                result.planted=true;
            }
            return result;
        }();
        return district;
    }
    static bool above(const Frame& frame,float reach){
        return frame.altitude>Inhabited{}.top+30.f+reach&&
               frame.altitude>inhabited(frame,reach).top+30.f+reach;
    }
    // Ask a larger copy of the exact tile admission test on the equal-area
    // chart. This only rules out explicit stems. The coarse projected
    // pigment and its integration radius remain independent.
    static bool unseeded(const Frame& f,double distance,const double* focus=nullptr){
        if(!cover::active.roots||!(distance<=32000.)||f.id!=0||f.altitude<1.f)return false;
        if(!civ::growth().beds.empty()&&civ::growth().near(focus?focus:f.crust.xyz,distance+256.))return false;
        {const double* q=focus?focus:f.crust.xyz;if(isles::on()&&isles::near(q[0],q[1],q[2],distance+256.))return false;}
        constexpr double R=planets[0][0]*1.e6;
        constexpr int n=cover::size;
        // The projected foot of an admitted root lies within its physical
        // eye distance, measured in metres at the planet radius. A tile
        // centre differs by less than 82 m tangentially. The dominant
        // coordinate stays beyond 0.57 R, giving a total shift < 180 m.
        // Include a further margin for local floating-point projections.
        const double extent=distance+256.;
        const double* p=focus?focus:f.crust.xyz;
        for(int k=0;k<3;k++)if(std::abs(p[k])<extent+1040.)return false;
        // One chart coordinate is r*a/2 or r*(1-a)/2 up to reflection,
        // where r=sqrt(1-|y|) and a=2*longitude/pi in a single octant.
        // Its two orthogonal unit-sphere derivatives have magnitudes at
        // most 1/sqrt(8) and 1/pi. Their norm is below 0.476. Over this
        // range arc/chord is below 1.001. Keep two extra cells on every
        // side so each enclosed tile passes its own 5 by 5 test.
        auto uv=cover::map({p[0],p[1],p[2]});
        int x=int(n*uv.u),y=int(n*uv.v);
        int radius=2+int(std::ceil(.5*extent*n/R));
        if(x<radius||y<radius||x>=n-radius||y>=n-radius)return false;
        constexpr uint32_t tree=255u<<(8*(cover::tree-1));
        const auto* center=cover::active.roots+x+y*n;
        if(center->seed&tree)return false;
        for(int j=-radius;j<=radius;j++)for(int i=-radius;i<=radius;i++)
            if(center[j*n+i].seed&tree)return false;
        return true;
    }
    // A long lens can aim far beyond an eye-centred search disk.
    // Certify the seed map around a second physical position. The
    // packet still has to land there at its actual resolved depth.
    struct Clearing {
        Vec offset{};
        float radius2=0.f;
        void prepare(const Frame& f,const Camera& c){
            if(!cover::active.roots||c.nearBody!=0||f.id!=0)return;
            constexpr double R=planets[0][0]*1.e6;
            constexpr double water=R+7790.;
            double d[3]={c.forward.x,c.forward.y,c.forward.z};
            double rr=0,dd=0,dot=0,p[3];
            for(int j=0;j<3;j++){
                p[j]=c.nearEye[j]*1.e6;
                rr+=p[j]*p[j];dd+=d[j]*d[j];dot+=d[j]*p[j];
            }
            double h=rr-water*water,disc=dot*dot-dd*h;
            if(!(h>0.&&dot<0.&&disc>0.))return;
            double range=h/(std::sqrt(disc)-dot);
            if(!(range<1.e7))return;
            const int axis=std::abs(p[0])>std::abs(p[1])?(std::abs(p[0])>std::abs(p[2])?0:2):
                           (std::abs(p[1])>std::abs(p[2])?1:2);
            const int sign=p[axis]<0?-1:1;
            for(int j=0;j<3;j++)p[j]=(p[j]+range*d[j])*(R/water);
            // Pages remain on the observer's chart. Do not cross
            // its equator or enter the steep part of its radial graph.
            if(!(sign*p[axis]>.52*R))return;
            static_assert(width<=98.);
            // Allow up to 356 m of grazing parallax, including a 240 m
            // side search. Across all nine root tiles the planar offset
            // is at most 1.5*98*sqrt(2) m from a sampled page point.
            // Every point stays above .5 R on the chosen axis, so
            // lifting those offsets to the sphere costs at most 416 m.
            // Include both, chart rounding and future crown padding.
            for(double r:{30720.,15360.,7680.,3840.,1920.,960.}){
                if(!unseeded(f,r+1024.,p))continue;
                offset={float(d[0]*range),float(d[1]*range),float(d[2]*range)};
                radius2=float(r*r);
                return;
            }
        }
        bool contains(V d,F depth)const{
            if(radius2<=0.f)return false;
            V p=d*(depth*1.e6f)-V(offset);
            return all(dot(p,p)<radius2);
        }
    };
    struct Bough{
        Vec base,up,axis;
        float height,spread,amount,hue,seed,girth,aridity;
        bool pine,fan;
        uint8_t family,lean=255; // Bed-grown stems use the full bend encoded by their axis.
        Vec bend;uint32_t code;int form;uint32_t branchKey;
        Vec terrainNormal;
        const civ::Bed* bed=nullptr;
        float bowed=0.f;float bow()const{return bowed>0.f?bowed:lean/255.f;}      // bowed: a stem that leans more than its place in a wood asks for (palms)
    };
    struct Tile {
        int axis,side,i,j;
        double anchor[3];
        std::vector<Bough> trees;
        // The conventional float anchor is sufficient for a remote
        // footprint. Preserve the same root in doubles for the near
        // camera and the articulated skeleton used by all pilots.
        struct World {double at[3];uint8_t x;};
        std::vector<World> positions;
        // Nearby pilots and clipped workers share the exact same root
        // contacts. Allocate a slot table on the first close visit, and
        // terrain samples only for trees that actually enter reach.
        struct Cell {std::once_flag done;std::unique_ptr<Collar> tree;};
        mutable std::shared_ptr<Cell[]> collars;
        const Collar& collar(int k)const{
            static std::mutex guard[64];
            Cell* cell;
            {
                std::lock_guard<std::mutex> lock(guard[(unsigned(i)+unsigned(j)*17u)&63u]);
                if(!collars)collars.reset(new Cell[trees.size()]);
                cell=&collars[k];
            }
            std::call_once(cell->done,[&](){
                const auto& q=trees[k];
                auto root=std::make_unique<Collar>();
                if(q.bed)CivBeds::flare(*root,*q.bed,positions[k].at,q);
                else root->grow(positions[k].at,q.up,q.bend,q.girth,q.code);
                cell->tree=std::move(root);
            });
            return *cell->tree;
        }
        uint16_t row[TreeRange::side+1]{};
        Vec center;
        float bound;
        bool matches(int ax,int s,int x,int y)const{return axis==ax&&side==s&&i==x&&j==y;}
        bool emptySupport()const{
            constexpr double R=planets[0][0]*1.e6;
            // Away from grazing charts, the radial graph has slope
            // below two. Even the outer radial samples remain within
            // 180 m of the 98 m patch centre, before normalization.
            if(std::abs(anchor[axis])<R*.5)return false;
            if(std::abs(biosphere::latitude(anchor[0],anchor[1],anchor[2]))>(R+8360.)*(biosphere::active.treeEnd+.0001))return true;
            if(!cover::active.roots)return false;
            if(isles::on()&&isles::near(anchor[0],anchor[1],anchor[2],256.))return false;
            // A normalized displacement below 4e-5 spans less than one
            // parent in this equal-area chart. Fall back at every fold.
            for(double d:anchor)if(std::abs(d)<1024.)return false;
            auto uv=cover::map({anchor[0],anchor[1],anchor[2]});
            constexpr int n=cover::size;
            int x=int(uv.u*n),y=int(uv.v*n);
            if(x<2||y<2||x>=n-2||y>=n-2)return false;
            // The possible parents form a 3 by 3 square. Include the
            // extra ring used by interpolation. Refinement cannot
            // create any tree mass if all 25 samples are exactly zero.
            constexpr uint32_t tree=255u<<(8*(cover::tree-1));
            const auto* center=cover::active.roots+x+y*n;
            if(center->seed&tree)return false;
            for(int j=-2;j<=2;j++){
                const auto* p=center+n*j;
                if((p[-2].seed|p[-1].seed|p->seed|p[1].seed|p[2].seed)&tree)return false;
            }
            return true;
        }
        // Test the same bins that feed the two spatial water inputs to
        // alluvial::at. A hit means "possibly wet" and keeps normal evaluation.
        static bool bankPossible(const double* dir){
            const auto x=dir[0],y=dir[1],z=dir[2];
            // settle() cannot increase coverage. A surviving stage at least
            // 2431 m above sea level floors the final soil at 10221 m, too
            // high for any grant. Otherwise its presence needs the full solve.
            auto pool=basin::get(x,y,z);
            if(pool.coverage>.149 && pool.stage>0. &&
               (pool.stage<2431.||!plates::pelagos().channels))return true;

            constexpr double radius=planets[0][0]*1.e6;
            const double len=std::sqrt(x*x+y*y+z*z);
            if(!(len*1.e6-radius<23600.))return true;
            const double scale=radius/len;
            hydro::Chart c;
            c.init(x*scale,y*scale,z*scale);
            const int i=int(std::floor(c.x*(1.f/hydro::width)));
            const int j=int(std::floor(c.y*(1.f/hydro::width)));
            const float a=c.x-i*hydro::width,b=c.y-j*hydro::width;
            const auto& cell_=hydro::fetch({c.face,c.i+i,c.j+j});
            if(cell_.channel){
                const auto q=cell_.channel->bins.at(a,b);
                if(q.first!=q.last)return true;
            }
            // localShape: no contact before the relevant, inside and humid
            // gates. Each local branch has an outer reach at most 66 m.
            for(auto k:cell_.local.at(a,b)){
                const auto& e=cell_.arcs[k];
                if(hydro::relevant(a,b,e))return true;
            }
            // Aquifer storage uses the separate wide bin. Match supply's
            // footprint calculation with zero displacement and outward slack.
            for(auto k:cell_.wide.at(a,b)){
                const auto& e=cell_.arcs[k];
                if(e.flow+std::max(0.f,e.df)<=14.f)continue;
                const float u=((c.base.x-e.base.x)+0.f)+(c.rest.x-e.rest.x);
                const float v=((c.base.y-e.base.y)+0.f)+(c.rest.y-e.rest.y);
                const float w=((c.base.z-e.base.z)+0.f)+(c.rest.z-e.rest.z);
                const auto d=e.along,l=e.across;
                const float axial=u*d.x+v*d.y+w*d.z;
                const float t=hydro::confined(axial*e.inv),s=t*(1.f-t);
                const float bend=s*((1.f-t)*e.k0-t*e.k1+4.f*s*(e.sweep+e.curve*(2.f*t-1.f)));
                const float dx=axial-t*e.length,dy=u*l.x+v*l.y+w*l.z-bend;
                if(!(dx*dx+dy*dy>5477.f))return true;
            }
            return false;
        }
        IN_TREES void generate(int ax,int sign,int x,int y,Vec)
#ifdef PART_TREES
        {
            collars.reset();
            axis=ax;side=sign;i=x;j=y;
            const int a=(axis+1)%3,b=(axis+2)%3;
            constexpr double R=planets[0][0]*1.e6;
            anchor[a]=(i+.5)*width;anchor[b]=(j+.5)*width;
            anchor[axis]=sign*std::sqrt(std::max(0.,R*R-anchor[a]*anchor[a]-anchor[b]*anchor[b]));
            for(double& v:anchor)v*=1.+8360./R;
            auto town=metropolis::conurbation::forestDistrict(anchor);
            Vec low{1.e9f,1.e9f,1.e9f},high{-1.e9f,-1.e9f,-1.e9f};
            trees.clear();positions.clear();std::fill_n(row,TreeRange::side+1,uint16_t(0));
            // The unsigned draw can equal exactly zero. A zero habitat
            // probability must still mean no stem in both solvers.
            const bool planted=!civ::growth().beds.empty()&&civ::growth().near(anchor,1.8*TreeRange::width);
            if(!planted&&emptySupport()){center={};bound=0.f;return;}
            struct Root {
                double position[3],opening,occupancy;
                float acceptance;uint32_t key;Dice dice;uint8_t x,y;
                int grid[3];
            };
            Root pending[nursery::lanes];
            static_assert(nursery::lanes<32);
            unsigned rejectBits=0;
            int count=0;
            const bool connected=cover::active.roots&&alluvial::active()&&alluvial::possible(anchor);
            // The hydrologic directory bounds water only. Wind, frost
            // and dry-season mortality continue across its page edges.
            const bool turnover=cover::active.roots&&regrowth::active();
            const double ceiling=turnover?regrowth::ceiling:1.;
            auto plant=[&](){
                // Keep the original grouping, positions and scalar tail.
                // A failed lane can leave a whole-vector solve untouched.
                const unsigned rejected=rejectBits;rejectBits=0;
                if(rejected==(1u<<count)-1u){count=0;return;}
                nursery::Roots batch;
                const nursery::Roots* bulk=nullptr;
                if(count==nursery::lanes){
                    nursery::D x,y,z;
                    for(int i=0;i<count;i++){
                        x[i]=pending[i].position[0];y[i]=pending[i].position[1];z[i]=pending[i].position[2];
                    }
                    batch.solve(x,y,z);
                    bulk=&batch;
                }
                for(int n=0;n<count;n++){
                    if((rejected>>n)&1u)continue;
                    const auto& root=pending[n];
                    const double* dir=root.position;
                    double occupancy=root.occupancy;
                    float acceptance=root.acceptance;
                    uint32_t tree=root.key;
                    // This seed test uses only planet direction and tree
                    // identity. Preserve the nursery batches and lanes.
                    const float known=landplants::inside(dir);
                    if(dunes::enabled()&&dunes::barren(dir[0],dir[1],dir[2])*(1.-known)*1.03>.03+.97*double(dunes::chance(tree)))continue;
                    Dice dice=root.dice;
                    Frame site;
                    site.init<true>(0,dir[0],dir[1],dir[2],bulk,n);
                    // The upper habitat factor is zero at 10390 m. Above
                    // 10220 m even saturated banks provide no recruitment.
                    const double soil=site.scalarHeight*1.e6;
                    if(known<=0.f&&(soil>=10390.||(soil>=10220.&&acceptance>occupancy*ceiling)))continue;
                    float isle[3]{};const bool ocean=biosphere::islandLife&&biosphere::islandLife(dir[0],dir[1],dir[2],isle)&&isle[1]>.5f;
                    if(ocean?!(isle[0]>0.f):site.riverWet>.15f)continue;
                    if(site.desert.q&&site.desert.rise>.02f&&site.riverWet<.15f&&site.riverCover<.5f)continue;
                    const Vec toEast=unit(cross3(std::abs(site.up.y)>.96f?Vec{1,0,0}:Vec{0,1,0},site.up)),toNorth=cross3(site.up,toEast);float climb[2]{};
                    const auto survey=[&](float reach,auto&& level,float here){for(int k=0;k<2;++k){const Vec& w=k?toNorth:toEast;double a=dir[0]+w.x*double(reach)/R,b=dir[1]+w.y*double(reach)/R,c=dir[2]+w.z*double(reach)/R;const double l=1./std::sqrt(a*a+b*b+c*c);
                        climb[k]=(level(a*l,b*l,c*l)-here)/reach;}};
                    if(ocean)survey(12.f,[](double a,double b,double c){float q[3];biosphere::islandLife(a,b,c,q);return q[2];},isle[2]);
                    alluvial::Site<double> ward{};
                    float rooted=ocean?smooth1((1.30f-std::sqrt(climb[0]*climb[0]+climb[1]*climb[1]))/.55f):rooting(site);
                    rooted*=::peri::geo::newland::stand(site,dir);
                    if(connected&&!ocean){
                        auto supply=alluvial::at(site);
                        alluvial::substrate(supply,double(rooted),site.scalarHeight*1.e6);
                        if(supply.change()>0.){
                            auto guilds=ecology::region(dir[0]*R,dir[1]*R,dir[2]*R);
                            ward=alluvial::establish(guilds,supply);
                            float collar=smooth1((biosphere::active.treeEnd-std::abs(float(biosphere::latitude(dir[0],dir[1],dir[2]))))/biosphere::active.treeSpan);
                            occupancy=cover::alluvialChance(dir,root.opening,ward.available,ward.loss)*collar;
                        }
                    }
                    if(acceptance>occupancy*ceiling)continue;
                    double elevation=site.scalarHeight*1.e6;
                    const double lift=ocean?17.*isle[0]:0.;
                    float habitat=smooth1(float((elevation-7791.+lift)/19.))*(known+(1.f-known)*smooth1(float((10390.-elevation)/923.)));
                    const double probability=occupancy*habitat*rooted;
                    if(!(probability>0.)||acceptance>probability*ceiling)continue;
                    if(town&&metropolis::conurbation::reclaimed(*town,dir,elevation))continue;
                    if(volcano::closed(0,R,dir)||civ::growth().occupied(dir,R+elevation,.9,12.))continue;
                    const auto slope_=volcano::tree(0,R,dir);
                    if(slope_.vigour<1.f&&float(mixBits(tree^0x3a91c6d5u)>>8)*(1.f/16777216.f)>.22f+.78f*slope_.vigour)continue;
                    // Occupancy admits a seed. Test its individual space
                    // requirement with the same rank as the root solver.
                    ecology::Pools<double> parent{};
                    auto state=succession::settle(dir[0]*R,dir[1]*R,dir[2]*R,root.opening,
                                                  ward.change()>0.?&ward:nullptr,&parent);
                    float exposure=0.f,damage=0.f;
                    float roll=dice(),age=dice();
                    auto traits=succession::grow(state,biosphere::latitude(dir[0],dir[1],dir[2]),elevation,roll,age);
                    double survival=traits.survival;
                    if(turnover&&!ocean){
                        // Fold opening loss into the same occupied area after
                        // competition. The original seed and age remain fixed.
                        auto q=regrowth::sample(site,float(state.dry),float(ward.available));
                        float collar=smooth1((biosphere::active.treeEnd-std::abs(float(biosphere::latitude(dir[0],dir[1],dir[2]))))/biosphere::active.treeSpan);
                        double occupied=occupancy*survival/(.858*collar);
                        exposure=q.exposure;damage=q.damage;
                        survival*=regrowth::ratio(occupied,double(q.share),double(q.gap));
                    }
                    if(acceptance>probability*survival)continue;
                    double amount=state.amount;
                    Vec base={float(dir[0]*(R+elevation)-anchor[0]),float(dir[1]*(R+elevation)-anchor[1]),
                              float(dir[2]*(R+elevation)-anchor[2])};
                    float type=traits.type;
                    // Palms hold the edge of the beach and the sand islets; higher up only a few stand among the other trees.
                    const auto draw=[&](uint32_t salt){return float(mixBits(tree^salt)>>8)*(1.f/16777216.f);};
                    const float rise=lift>0.?isle[2]:float(elevation-7790.);const double lat=biosphere::latitude(dir[0],dir[1],dir[2]);const float reach=ocean&&biosphere::islandCool?0.f:lift>0.?1.f:warmcoast::on()&&rise<14.f?warmcoast::share(lat*lat):0.f;
                    const bool palm=reach>0.f&&draw(0x51ed270bu)<reach*(lift>0.&&rise<3.6f?1.f:rise<7.f?.93f:std::max(lift>0.?.05f:0.f,.93f-.13f*(rise-7.f)));
                    if(palm)type=.93f;
                    bool pale=birch::on()&&float(mixBits(tree^0x2f6e2b1du)>>8)*(1.f/16777216.f)<birch::share(dir,R,elevation);
                    if(pale)type=.5f;
                    else if(birch::on()&&type>.81f){
                        const float cold=birch::cold(dir,elevation),draw=float(mixBits(tree^0x18f3a65du)>>8)*(1.f/16777216.f);
                        if(draw<cold){
                            const float wet=1.f-float(state.dry);
                            if(draw<cold*.5f*wet)pale=true;
                            type=pale?.5f:(type-.81f)*1.35f;
                        }
                    }
                    const int canyonTree=::peri::geo::canyonstrata::kind(site,dir,tree);
                    if(canyonTree)type=canyonTree==6?.9f:.5f;
                    else if(!pale)type=::peri::geo::newland::settled(type,dir,tree);
                    if(canyonTree)pale=false;
                    float height=(3.25f+9.3f*std::sqrt(age))*(.769f+.431f*float(amount))*(.78f+.46f*dice())*traits.stature;
                    float girth=height*(.01f+.016f*dice())*traits.stout;
                    if(palm){       // its own seed among those that give the habit of a palm and a lean to the open light, down the beach
                        if(!ocean)survey(20.f,[](double a,double b,double c){Frame q;q.init<true>(0,a,b,c);return float(q.scalarHeight*1.e6-7790.);},float(elevation-7790.));
                        const float fall=std::sqrt(climb[0]*climb[0]+climb[1]*climb[1]);
                        for(int k=0;k<600;++k){
                            Dice t{mixBits(tree+0x9e3779b9u*uint32_t(k+1))};const uint32_t key=t.h;const float turn=t()*6.283185307f;t();t();t();
                            if(!Scaffold::palm(2,t.h%48u))continue;
                            if(k<500&&fall>.004f&&-(std::cos(turn)*climb[0]+std::sin(turn)*climb[1])<.75f*fall)continue;
                            dice=Dice{key};break;
                        }
                    }
                    uint32_t branchKey=dice.h;
                    float seed=dice();
                    dice(); // bark
                    float hue=dice();
                    if(pale){
                        // One in four is a young tree, thin and low.
                        const float draw=float(mixBits(tree^0x61c0a7f3u)>>8)*(1.f/16777216.f);
                        const float grown=draw<.26f?.22f+1.9f*draw:1.f;
                        height*=1.12f*grown;girth*=.74f*(grown<1.f?.55f+.45f*grown:1.f);
                    }
                    if(slope_.vigour<1.f){const float small=.34f+.66f*slope_.vigour;height*=small;girth*=.30f+.70f*small;}      // thicker for their height than a young tree
                    if(palm&&lift>0.&&draw(0x64c1b7e3u)<.30f)continue;      // room between the stems
                    if(palm){height=lift>0.?7.5f+6.5f*draw(0x3b0f61c5u):6.f+8.5f*draw(0x3b0f61c5u);girth=height*(.0105f+.003f*draw(0x7d11a90fu));}
                    bool pine=type<.266f,fan=type>.81f;
                    int permit=alluvial::mappedSupport(site)?
                        standSpace::permit(root.grid[0],root.grid[1],root.grid[2],pine,height,girth):255;
                    if(permit<0)continue;
                    uint8_t lean=uint8_t(permit);
                    positions.push_back({{dir[0]*(R+elevation),dir[1]*(R+elevation),
                                           dir[2]*(R+elevation)},root.x});
                    ++row[root.y+1];
                    float spread=height*(pine?.178f:fan?.371f:.307f)*(.77f+.37f*dice())*traits.span;
                    if(pale)spread*=Scaffold::birchSpread;
                    if(canyonTree==1)spread*=.55f;
                    Vec g=alluvial::foothold(site,10);
                    g=step(g,site.up,-dot3(g,site.up));
                    Vec normal=unit(diff(site.up,g));
                    Vec east=unit(cross3(std::abs(site.up.y)>.96f?Vec{1,0,0}:Vec{0,1,0},site.up));
                    Vec north=cross3(site.up,east);
                    Vec bend=add(scale(east,std::cos(seed*6.283185307f)),scale(north,std::sin(seed*6.283185307f)));
                    if(palm)spread=3.6f+1.2f*draw(0x2ce7b391u);
                    const float bowed=palm?.7f+2.3f*draw(0x19c3d44du)+(lift>0.?1.2f*(1.f-smooth1((rise-.8f)*.5f)):0.f):0.f;
                    Vec axis=unit(step(site.up,bend,(pine?.0141f:.1175f)*(lean/255.f)));
                    if(palm)axis=unit(step(site.up,bend,.1175f*bowed));
                    // This tree can be seen from several climate cells in
                    // one frame. Preserve its own drought on every path.
                    float drought=civDrought(site.up,state);
                    float aridity=drought*waterStress(site,site.riverCover*smooth1((14.f-site.riverMargin)*.0833f));
                    if(known>0.f){      // broad leaves are off in the cold weeks, but for the evergreen ones; needles hold snow while it freezes
                        const auto today=landplants::day(V(site.up));const float bare=known*(1.f-today.leaves.v[0]),held=known*today.held.v[0];
                        const double broad=parent.deciduous+parent.savanna,green=parent.humid;
                        if(!pine&&!palm&&bare>0.f&&draw(0x51c0de07u)*(broad+green)<broad)aridity=1.f+bare;else if(held>aridity)aridity=-held;
                    }
                    int form=pale?birch::form():Arboretum::choose(state,type,age,elevation,tree,exposure);
                    if(palm)form=2;
                    if(canyonTree)form=canyonTree;
                    uint8_t family=civLineage(site,state,elevation,normal,form,dir,R,tree,waterStress(site,0.f),.96f*site.riverCover*smooth1((51.f-site.riverMargin)*(1.f/42.f)));
                    if(cover::active.regional()&&cover::active.grouped()){
                        auto patch=community::sample(site.up,float(elevation),parent,float(parent.tree()),float(ward.available));
                        if(slope_.scorch>0.f)damage=std::max(damage,std::min(1.f,slope_.scorch*(.25f+1.5f*float(mixBits(tree^0x71d0be43u)>>8)*(1.f/16777216.f))));
                        regrowth::injury(patch,damage);
                        family|=community::tissue(patch);
                    }
                    if(pale)family=uint8_t((family&~7u)|crownPopulation::ecotype|birch::line);
                    uint32_t habit=dice.h;if(!palm&&Scaffold::palm(form,habit%48u))habit-=8u;      // away from the shore no fan tree grows as a palm; place and size stay
                    if(palm){family=3;hue=.45f+.5f*hue;}                                             // sunlit yellow green
                    trees.push_back({base,site.up,axis,height,spread,float(amount),hue,seed,girth,aridity,pine,fan,family,lean,bend,habit,
                                     form,branchKey,normal});
                    trees.back().bowed=bowed;
                    low={std::min(low.x,base.x),std::min(low.y,base.y),std::min(low.z,base.z)};
                    high={std::max(high.x,base.x),std::max(high.y,base.y),std::max(high.z,base.z)};
                }
                count=0;
            };
            const int row=TreeRange::side;
            // Test five adjacent radial cells for each of four (AVX2)
            // or eight (AVX-512) consecutive columns. Both the radius and
            // position arithmetic use the original double precision.
            constexpr int lanes=sizeof(I)/sizeof(double);
            static_assert(row%lanes==0 && lanes*5<=64);
            using Real=double __attribute__((vector_size(lanes*sizeof(double))));
            using Int=int __attribute__((vector_size(lanes*sizeof(int))));
            using Hash=uint32_t __attribute__((vector_size(lanes*sizeof(uint32_t))));
            auto scramble=[](Hash x){
                x^=x>>16; x*=0x7feb352du; x^=x>>15;
                x*=0x846ca68bu; return x^(x>>16);
            };
            for(int v=j*row;v<(j+1)*row;v++)for(int u=i*row;u<(i+1)*row;u+=lanes){
                Int column[3];
                const double db=(v+.5)*cell;
                for(int l=0;l<lanes;l++){
                    const double da=(u+l+.5)*cell;
                    double radius=sign*std::sqrt(std::max(0.,R*R-da*da-db*db));
                    column[a][l]=u+l;column[b][l]=v;
                    column[axis][l]=int(std::floor(radius/cell))-2;
                }
                struct Samples {Hash seed,state;Real x[3],radius2;};
                Samples batch[5];
                uint64_t alive=0;
                for(int h=0;h<5;h++){
                    auto& q=batch[h];
                    Hash state=scramble(Hash(column[0])*uint32_t(pitchX)+
                                        Hash(column[1])*uint32_t(pitchY)+
                                        Hash(column[2])*uint32_t(pitchZ)+groveSalt);
                    q.seed=state;
                    for(int t=0;t<3;t++){
                        state=scramble(state+2992727u);
                        Real u01=__builtin_convertvector(state>>8,Real)*(1./16777216.);
                        q.x[t]=cell*(__builtin_convertvector(column[t],Real)+.5+(u01-.5)*.844);
                    }
                    q.state=state;
                    q.radius2=q.x[0]*q.x[0]+q.x[1]*q.x[1]+q.x[2]*q.x[2];
                    constexpr double span=.439*cell;
                    auto hit=(q.radius2>=(R-span)*(R-span))&(q.radius2<=(R+span)*(R+span));
                    for(int l=0;l<lanes;l++)alive|=(uint64_t(hit[l])&1)<<(5*l+h);
                    column[axis]+=1;
                }
                // Restore the original column-major order before accepting
                // roots, with an exact final spherical shell comparison.
                while(alive){
                    int bit=__builtin_ctzll(alive);
                    alive&=alive-1;
                    const auto& q=batch[bit%5];
                    int lane=bit/5;
                    const double l=std::sqrt(q.radius2[lane]);
                    if(std::abs(l-R)>.438*cell)continue;
                    uint32_t tree=q.seed[lane];
                    Dice dice{q.state[lane]};
                    double pos[3]={q.x[0][lane],q.x[1][lane],q.x[2][lane]};
                    double dir[3]={pos[0]/l,pos[1]/l,pos[2]/l};
                    float acceptance=dice();
                    float collar=smooth1((biosphere::active.treeEnd-std::abs(float(biosphere::latitude(dir[0],dir[1],dir[2]))))/biosphere::active.treeSpan);
                    if(!(collar>0.f)||acceptance>.858*collar)continue;
                    if(harbor::cleared(dir)||!caverns::soil(dir))continue;
                    double opening=woodlandAt(dir[0]*R,dir[1]*R,dir[2]*R);
                    auto population=[&](){return succession::settle(dir[0]*R,dir[1]*R,dir[2]*R,opening);};
                    succession::Site state{};
                    if(!cover::active.roots)state=population();
                    // Recover the existing root probability from its one frontier
                    // lookup. When connected, estimate the largest possible bank
                    // recruitment before solving displacement and river contact.
                    double occupancy;
                    bool emptyEvenWet=false;
                    if(connected){
                        auto patch_=cover::frontier(dir[0],dir[1],dir[2],9);
                        const double m=patch_[cover::tree-1];
                        occupancy=std::clamp(cover::recruitment(m,opening),0.,.858)*collar;
                        if(acceptance>occupancy*ceiling){
                            // Loss can only remove mass. The largest grant in
                            // alluvial::establish is 2.6 / 3.6 with saturated
                            // roots, water, seed and demand. Round outward.
                            const double r=patch_[0],frost=patch_[3];
                            const double vacant=std::max(0.,1.-m-r-frost);
                            const double maxMass=m+vacant*.723*cover::fertile(m,r,frost);
                            const double best=std::clamp(cover::recruitment(maxMass,opening),0.,.858);
                            emptyEvenWet=acceptance>best*collar*ceiling;
                        }
                    }else occupancy=cover::rooted(dir,opening,state.amount)*collar;
                    if(!(occupancy>0.)||(!connected&&acceptance>occupancy*ceiling))continue;
                    if(ranges::enabled()&&acceptance>.8581*double(::peri::geo::newland::mostly(dir))*ceiling)continue;
                    bool removed=emptyEvenWet;
                    if(connected&&acceptance>occupancy*ceiling){
                        if(!removed&&!bankPossible(dir))removed=true;
                    }
                    rejectBits|=unsigned(removed)<<count;
                    pending[count++]={{dir[0],dir[1],dir[2]},opening,occupancy,acceptance,tree,dice,
                        uint8_t((u+lane)&(row-1)),uint8_t(v&(row-1)),
                        {int(std::floor(pos[0]/cell)),int(std::floor(pos[1]/cell)),int(std::floor(pos[2]/cell))}};
                    if(count==nursery::lanes)plant();
                }
            }
            if(count)plant();
            if(planted)CivBeds::join(*this,low,high);
            // These arrays are immutable after planting. Return excess
            // capacity once, before publishing a tile to other cameras.
            if(trees.size()+8<trees.capacity()){
                trees.shrink_to_fit();
                positions.shrink_to_fit();
            }
            for(int v=1;v<=TreeRange::side;v++)this->row[v]+=this->row[v-1];
            center=scale(add(low,high),.5f);
            Vec delta=diff(high,center);
            bound=trees.empty()?0.f:std::sqrt(dot3(delta,delta))+78.f;
        }
#else
        ;
#endif
    };
    // Independent pilots can cross the same chart residue while
    // observing entirely different stands. Keep a bounded set of
    // immutable entries and reuse the least recently visited slot.
    struct Keep {
        template<class Item> bool operator()(const Item&)const{return true;}
    };
    template<class Item,int period,int skew,int ways> struct Cache {
        // An item is built outside the lock. Others who want the same one
        // wait for it alone; everybody else goes on with this set.
        struct Job {uint64_t key;std::shared_ptr<const Item> item;bool done=false;};
        std::mutex guard;
        std::condition_variable built;
        std::vector<std::shared_ptr<Job>> jobs;
        uint64_t tag[ways]{},age[ways]{},clock=0;
        std::shared_ptr<const Item> slot[ways];
        static Cache& bank(int x,int y){
            static constexpr int n=period*period+skew*skew;
            static Cache sets[n];
            if constexpr(skew){
                // The two periods (skew,-period) and (period,skew) are
                // orthogonal. Their squared length is the number of sets.
                int index=int((int64_t(x)*period+int64_t(y)*skew)%n);
                return sets[index<0?index+n:index];
            }else{
                auto wrap=[](int k){int a=k%period;return a<0?a+period:a;};
                return sets[wrap(x)+period*wrap(y)];
            }
        }
        template<class Same,class Build,class Active=Keep> std::shared_ptr<const Item> get(int x,int y,Same same,Build build,bool retain=true,Active active={}){
            const uint64_t key=uint64_t(uint32_t(x))<<32|uint32_t(y);
            std::unique_lock<std::mutex> hold(guard);
            std::shared_ptr<Job> mine;
            for(;;){
                for(int i=0;i<ways;i++)if(tag[i]==key&&slot[i]&&same(*slot[i])){
                    age[i]=++clock;
                    return slot[i];
                }
                if(!retain)return {};
                std::shared_ptr<Job> other;
                for(const auto& q:jobs)if(q->key==key){other=q;break;}
                if(!other)break;
                built.wait(hold,[&]{return other->done;});
                if(other->item&&same(*other->item))return other->item;
            }
            mine=std::make_shared<Job>();mine->key=key;jobs.push_back(mine);
            hold.unlock();
            std::shared_ptr<Item> created;
            const auto close=[&]{
                mine->done=true;
                jobs.erase(std::find(jobs.begin(),jobs.end(),mine));
                built.notify_all();
            };
            try{created=std::make_shared<Item>();build(*created);}
            catch(...){hold.lock();close();throw;}
            const bool keep=active(*created);
            hold.lock();
            mine->item=created;close();
            if(!keep)return created;
            int next=0;
            for(int i=1;i<ways;i++)if(age[i]<age[next])next=i;
            slot[next]=created;tag[next]=key;age[next]=++clock;
            return created;
        }
    };
    // Wild trees and the trees of beds ask these two, so both always read the same colour table and the same drought (moved here
    // word for word from Tile::generate by hook729.py).
    template<class State> static float civDrought(Vec up,const State& state){
        float drought=biosphere::seasonal()?float(state.dry):climate::annual().drought(up);
        if(ecology::ready()&&!biosphere::seasonal())drought=.329f*drought+.671f*float(state.dry);
        return drought;
    }
    template<class State> static uint8_t civLineage(const Frame& site,const State& state,double elevation,Vec normal,int form,const double* dir,double R,uint32_t tree,float water,float bankLoss){
        uint8_t family=0;
        if(cover::active.regional()){
            auto pool=crownPopulation::lineages(float(state.pine),float(state.broad),float(state.pioneer),
                float(state.soil),float(state.dry),float(state.mature),biosphere::latitude(site.up),habitatHeight(site,float(elevation)));
            if(cover::active.grouped()){
                float latitude=biosphere::latitude(site.up);
                float sun=(latitude-biosphere::latitude(normal))*(latitude>=0.f?1.f:-1.f);
                float aspect=std::clamp(2.6f*sun+.68f*(water-.72f)-bankLoss,-1.f,1.f);
                family=crownPopulation::recruit(pool,form,dir,R,tree,aspect);
            }else family=crownPopulation::inherit(pool,float(mixBits(tree^0x7d0cf419u)>>8)*(1.f/16777216.f));
        }
        return family;
    }
    // At a shallow angle the inhabited altitude interval can meet
    // thousands of tiles above or below the detector. Retain the exact
    // occupied sphere after the tile itself has left the root cache.
    // These are planet-fixed metres, never a camera visibility result.
    struct Footprint {
        struct Item { int x,y,face; Vec center; float bound; };
        std::mutex guard;
        int next=0;
        Item slots[16]{};
        static Footprint& bin(int x,int y){
            static Footprint rows[4096];
            return rows[mixBits(unsigned(x)*0x93d765ddu+unsigned(y))&4095u];
        }
        bool get(int x,int y,int face,Item& result){
            std::lock_guard<std::mutex> hold(guard);
            for(auto& q:slots)if(q.x==x&&q.y==y&&face==q.face){result=q;return true;}
            return false;
        }
        void remember(const Tile& tile){
            std::lock_guard<std::mutex> hold(guard);
            const int face=tile.side*(1+tile.axis);
            for(auto& q:slots)if(q.x==tile.i&&q.y==tile.j&&face==q.face)return;
            slots[next]={tile.i,tile.j,face,tile.center,tile.trees.empty()?-1.f:tile.bound};
            next=(next+1)%16;
        }
    };
    template<class Active=Keep> static std::shared_ptr<const Tile> local(int ax,int sign,int x,int y,Vec sun,bool retain=true,Active active={}){
        // Two 64 by 64 stands, with the original 8,192 tile budget.
        using Store=Cache<Tile,32,0,8>;
        auto same=[&](const Tile& t){return t.matches(ax,sign,x,y);};
        auto create=[&](Tile& t){t.generate(ax,sign,x,y,sun);};
        return Store::bank(x,y).get(x,y,same,create,retain,active);
    }
    // Tiles that a kept picture still holds, found again by their place. This list keeps none of them alive.
    struct Aside {
        struct Shelf {std::mutex guard;std::unordered_map<uint64_t,std::weak_ptr<const Tile>> list;size_t next=512;};
        static uint64_t key(int ax,int sign,int x,int y){
            return uint64_t(ax*2+(sign<0))<<60|uint64_t(uint32_t(x)&0x3fffffffu)<<30|uint64_t(uint32_t(y)&0x3fffffffu);
        }
        static Shelf& shelf(uint64_t k){static Shelf all[64];return all[(k*0x9e3779b97f4a7c15ull)>>58];}
        static std::shared_ptr<const Tile> get(int ax,int sign,int x,int y){
            const uint64_t k=key(ax,sign,x,y);auto& s=shelf(k);
            std::lock_guard<std::mutex> hold(s.guard);
            const auto q=s.list.find(k);
            return q==s.list.end()?nullptr:q->second.lock();
        }
        static void put(const std::shared_ptr<const Tile>& t){
            const uint64_t k=key(t->axis,t->side,t->i,t->j);auto& s=shelf(k);
            std::lock_guard<std::mutex> hold(s.guard);
            s.list[k]=t;
            if(s.list.size()<s.next)return;
            for(auto q=s.list.begin();q!=s.list.end();)if(q->second.expired())q=s.list.erase(q);else ++q;
            s.next=std::max<size_t>(512,2*s.list.size());
        }
    };
    struct Crown{
        Vec center,axis;
        float dotAxis,metric,radius,invLength,weight,pole,opening;
        Vec green;
        float fill;
        int y0,y1;
        float closest;
        int guide;
        float share,recession;
        CrownForms::SolarGradient white{},warm{};
        float envelope=1.f;
    };
    struct TrunkSegment {
        Vec center,axis;
        float half,radius;
    };
    struct Shaft {
        TrunkSegment leg[3];
        Vec stain;
        Shaft(const Spine& s,float girth){
            auto place=[](Vec a,Vec b,float radius){
                Vec line=diff(b,a);
                float length=std::sqrt(dot3(line,line));
                return TrunkSegment{blend(a,b,.5f),scale(line,1.f/length),.5f*length,radius};
            };
            leg[0]=place(s.foot,s.lower,girth);
            leg[1]=place(s.lower,s.upper,girth*.774f);
            leg[2]=place(s.upper,s.tip,girth*.51f);
        }
    };
    std::vector<Shaft> spines;
    // The projected end disks of a solar capsule can lie on opposite
    // sides of a telephoto image. Retain their true silhouettes until
    // the row intersection, even for an end outside the worker view.
    struct PathProjection {
        struct Disk {
            int x0,x1,y0,y1;
            bool set(const Camera& c,Vec p,float r){
                float z=dot3(p,c.forward);
                if(z<=r+.5f)return false;
                float zz=z*z-r*r,f=.5f*c.h/(c.tanHalf*zz);
                auto interval=[&](float a,int span,int& lo,int& hi){
                    float off=f*r*std::sqrt(zz+a*a),mid=.5f*span+f*z*a;
                    if(!(std::abs(mid)+off<1048576.f))return false;
                    lo=int(mid-off)-4;hi=int(mid+off)+4;return true;
                };
                return interval(dot3(p,c.right),c.w,x0,x1)&&interval(-dot3(p,c.up),c.h,y0,y1);
            }
        };
        Disk a,b;
        int dy0,dy1,dx0,dx1;
        float inv0,inv1;
        bool set(const Camera& c,Vec head,Vec tail,float r){
            if(!a.set(c,head,r)||!b.set(c,tail,r))return false;
            dx0=b.x0-a.x0;dx1=b.x1-a.x1;
            dy0=b.y0-a.y0;dy1=b.y1-a.y1;
            inv0=dy0?1.f/dy0:0.f;inv1=dy1?1.f/dy1:0.f;
            return true;
        }
        void across(int y,int& first,int& last)const{
            float lo=0.f,hi=1.f;
            auto edge=[&](int diff,int d,float inv){
                if(d>0)hi=std::min(hi,float(diff)*inv);
                else if(d<0)lo=std::max(lo,float(diff)*inv);
                else if(diff<0)lo=2.f;
            };
            edge(y+10-a.y0,dy0,inv0);
            edge(a.y1+2-y,-dy1,-inv1);
            if(lo>hi)return;
            first=std::min(first,a.x0+int(std::min(lo*dx0,hi*dx0))-3);
            last=std::max(last,a.x1+int(std::max(lo*dx1,hi*dx1))+3);
        }
    };
    struct Stem{
        Vec base,center,axis;
        float maxWalk,shaft,fade,radius,metric,sunProjection,sunInverse,girth,beam,seed;
        float near,far;
        float footprint,opacity,invDisk,projection,light,invLength,taper;
        int sx0,sx1,sy0,sy1;
        int y0,y1;float shaftWeight;int guide;
        float amberProjection,amberInverse,amberBeam,amberArea;int spine;
    };
    // A telephoto ray still resolves individual branchlets beyond the
    // normal local grove. Retain the same scatter, joints, phenology and
    // moving leaf volumes whenever a tree spans enough detector samples.
    // Allocate projection buffers only when a worker sees such a tree.
    std::shared_ptr<Garden> resolved;
    Focus focalFrame;
    bool hasResolved=false;
    // At low solar angles, the upper hemisphere replaces the direct
    // lobe. Keep sky return and distant bark on the near-tree exposure.
    // These are view constants, never cached in the geographic tile.
    float shadowTransmission=1.f,amberTransmission=0.f,amberFilter=0.f;
    float solarRadius=.0061f,amberRadius=.0032f;
    Vec amber{};
    // Radius of every primitive that a resolved projection can add.
    // The local tree chart is centred 0.52 heights above its base.
    // Each wind joint rotates its arm but preserves its length. Sum
    // arm lengths from the trunk, then include the crown and pipe.
    // The caller adds two metres plus 256 float ulps of range.
    static float envelope(int species,uint32_t code,uint8_t family=0){
        static float bounds[Scaffold::models];
        static std::once_flag done[Scaffold::models];
        int i=Scaffold::modelIndex(species,code,family);
        std::call_once(done[i],[&](){
            const auto& tree=Scaffold::model(species,code,family);
            bool pine=(species&3)==0,fan=(species&3)==2;
            float spread=1.14f*(pine?.178f:fan?.371f:.307f);
            float span=spread*(pine?1.f:1.183f);
            // The trunk ends at 0.922 heights. Its lateral offset
            // never exceeds 0.109 plus 0.0057 from the in-plane wind.
            float tip=.420f+Arboretum::apex(species);
            float limit=std::max(.712f,tip+1.531f*spread*
                        std::max(Arboretum::tuft(species),Arboretum::plumb(species)));
            float paths[88];
            for(int j=0;j<tree.count;j++){
                const auto& link=tree.links[j];
                Vec joint=link.parent<0?Vec{0,link.neck,0}:tree.links[link.parent].p;
                Vec delta=diff(link.p,joint);
                float y=link.neck-.52f;
                float base=link.parent<0?std::sqrt(y*y+.116f*.116f):paths[link.parent];
                float arm=std::sqrt(delta.y*delta.y+
                    (delta.x*delta.x+delta.z*delta.z)*span*span);
                paths[j]=base+arm;
                // Bent segments can protrude beyond the chord. The two
                // turning components have combined magnitude below .24
                // of that chord. Include both halves of each sphere.
                limit=std::max(limit,base+1.25f*arm+.043f*link.pipe);
                float radius=link.size*std::max(1.f,link.aspect);
                limit=std::max(limit,paths[j]+1.531f*spread*radius);
            }
            bounds[i]=limit*1.013f;
        });
        return bounds[i];
    }
    // The local and long-range tree owners meet at the same physical
    // radius. Subtract the eye before rounding to floats. Subtracting
    // the tile anchor instead can drop or duplicate the entire tree.
    static Vec relativeRoot(const double* point,const double* eye){
        return {float(point[0]-eye[0]),float(point[1]-eye[1]),float(point[2]-eye[2])};
    }
    static float detail(const Camera& c,float range,float height,float lens=1.f){
        float pitch=2.f*c.tanHalf/c.h;
        float pixels=height/std::max(.00001f,range*pitch);
        float resolved=smooth1((pixels-37.f)/26.f);
        float direct=smooth1((184.f-range)/80.f);
        return std::max(direct,resolved)*smooth1((reach-range/lens)/866.f);
    }
    std::vector<Stem> stems;
    // The projected depth interval lives alongside the receiver mask.
    // Do not fetch a whole tree just to reject an 8-row span.
    struct Interval {int index;uint32_t mask;};
    // A telephoto stem can cross dozens of packets. For its ground
    // shadow, group four adjacent columns in one ordered reference.
    // Bits 16..19 state exactly which 16-ray intervals were present.
    // The lower two row masks retain receiver and shaft coverage.
    int groundShift=4,groundColumns=0,groundOrigin=0;
    int groundAt(int x16,int y8)const{
        return (x16>>(groundShift-4))+y8*groundColumns-groundOrigin;
    }
    std::vector<std::vector<Interval>> groundBins;
    struct Extent { float near=1.e12f,far=0.f,nearest=1.e12f; uint32_t stems=0; };
    bool normalFov=false;
    std::vector<Extent> extentBins;
    std::vector<Crown> list;
    std::vector<CrownForms::Guide> forms;
    std::vector<std::vector<int>> bins;
    int columns=0,originBin=0;
    int binAt(int x,int y)const{return y*columns+x-originBin;}
    bool active=false;
    // The six projections index one shell of Cartesian root cells. If
    // |a| and |b| differ by more than twice the farthest accepted range,
    // a root cannot exchange those axes with the eye. Otherwise traverse
    // all possible owners in axis order, resolving ties on the root.
    static unsigned charts(const double* eye,double range){
        double greatest=std::max({std::abs(eye[0]),std::abs(eye[1]),std::abs(eye[2])});
        unsigned result=0;
        for(int i=0;i<3;i++)if(greatest-std::abs(eye[i])<=2.*(range+8.))result|=1u<<i;
        return result;
    }
    static bool owns(const double* root,int axis){
        double x=std::abs(root[0]),y=std::abs(root[1]),z=std::abs(root[2]);
        return axis==(x>y?(x>z?0:2):(y>z?1:2));
    }
    IN_TREES void init(const Garden& garden,const Camera& c,const Frame& frame)
#ifdef PART_TREES
    {
        active=false;hasResolved=false;noted=false;
        const float scaleFactor=garden.lens.geometry;
        const float reach=scaleFactor*TreeRange::reach;
        const Inhabited shell=inhabited(frame,reach);
        if(frame.altitude>shell.top+30.f+reach)return;
        if(!shell.planted&&std::abs(biosphere::latitude(frame.up))>biosphere::active.treeEnd+reach*1.02e-7f)return;
        // For radii E and Q above R, the distance between two sites
        // is at least R times the chord between their unit directions.
        // Include another metre for the two local float translations.
        if(unseeded(frame,reach))return;
        if(!shell.planted&&reach<=4095.f&&frame.altitude>1.f&&
           Garden::DeepFloor::absent(frame,nullptr,double(reach)+1.))return;
        active=true;
        if(ephemeris::enabled()){
            const float mu=dot3(garden.radialUp,garden.sun);
            shadowTransmission=(1.f-smooth1((.048f-mu)/.058f));
            const auto v=ephemeris::sun().amber;
            amber={float(v.x),float(v.y),float(v.z)};
            amberTransmission=smooth1((dot3(garden.radialUp,amber)+.01f)/.058f);
            amberFilter=smooth1((mu-.012f)/.113f);
            solarRadius=1.10909091f*shadeworld::sourceRadius();
            amberRadius=1.10909091f*float(ephemeris::sun().amberAngle);
        }
        const double R=planets[0][0]*1.e6;
        const double eye[3]={c.nearEye[0]*1.e6,c.nearEye[1]*1.e6,c.nearEye[2]*1.e6};
        const double d=std::sqrt(eye[0]*eye[0]+eye[1]*eye[1]+eye[2]*eye[2]);
        focalFrame.aim(c,eye,R,d);
        // Those of the last picture stay until this one has found its own.
        const auto before=std::move(held_);const auto beforeSpare=std::move(spare_);
        held_.clear();spare_.clear();noted=false;
        blocks.resize(grid(garden.band,blockWidth,blockHeight,blockColumns,blockOrigin));
        for(auto& b:blocks){
            if(!b)b=std::make_unique<Block>();
            b->release();b->notes.clear();b->ready.store(false,std::memory_order_relaxed);b->asked.store(false,std::memory_order_relaxed);
        }
        unsigned faces=charts(eye,reach);
        const bool shared=(faces&(faces-1))!=0;
        // A grazing telephoto chart can span many periods in one
        // direction. The first eight distinct tiles in each set are
        // enough to fill it. Continue to test every subsequent tile
        // and build its exact roots on demand, without flushing the
        // useful prefix on each scan of the same region.
        uint8_t visits[32*32];
        uint8_t* used=scaleFactor>8.f?visits:nullptr;
        if(used)std::fill_n(visits,32*32,uint8_t(0));
        for(;faces;faces&=faces-1)projectChart(garden,c,frame,eye,d,__builtin_ctz(faces),shared,used,shell);
    }
#else
    ;
#endif
    #include "grove-scope.hpp"
    IN_TREES void projectChart(const Garden& garden,const Camera& c,const Frame& frame,
                      const double* eye,double d,int axis,bool shared,uint8_t* used,const Inhabited& shell)
#ifdef PART_TREES
    {
        const float scaleFactor=garden.lens.geometry;
        const float reach=scaleFactor*TreeRange::reach;
        const double R=planets[0][0]*1.e6;
        constexpr float near=65.f;
        constexpr float tangent=1.974f; // maximum chart dilation
        const int sign=eye[axis]<0?-1:1;
        const int a=(axis+1)%3,b=(axis+2)%3;
        const int i0=int(std::floor(eye[a]*R/(d*width))),j0=int(std::floor(eye[b]*R/(d*width)));
        const int count=int(reach/width)+2;
        const float tx=c.tanHalf*c.w/c.h,edge=std::sqrt(1+tx*tx);
        const float maxPixel=2*c.tanHalf/c.h;
        const float focal=.5f*c.h/c.tanHalf;
        auto clipped=[&](Vec p,float r){
            if(dot3(p,p)>float(reach+r)*float(reach+r))return true;
            if(std::abs(dot3(c.right,p))>tx*dot3(c.forward,p)+edge*r)return true;
            return garden.outside(p,r);
        };
        // Project the enclosing cone onto the local tangent axes first.
        // Over radius L, the spherical sag is at most (L+256)^2/(2R).
        // Pad for a finite tree, the solar cone, and all cell centres.
        int il=i0-count,ir=i0+count,jl=j0-count,jr=j0+count;
        Scope scope;
        if(scaleFactor>8.f)scope.plan(garden,c,eye,reach,a,b,jl,jr,shell);
        if(scope.enabled){
            jl=scope.lo;jr=scope.hi;
        }else if(scaleFactor>1.f){
            Vec n=frame.up;
            auto interval=[&](Vec ax){
                float center=dot3(ax,c.forward);
                float horizontal=dot3(ax,c.right);
                float vertical=dot3(ax,c.up);
                float x0=horizontal*(garden.columnsClipped?-garden.leftLimit:-tx);
                float x1=horizontal*(garden.columnsClipped?garden.rightLimit:tx);
                float y0=vertical*(-garden.lower),y1=vertical*garden.upper;
                return std::pair<float,float>{center+std::min(x0,x1)+std::min(y0,y1),
                                              center+std::max(x0,x1)+std::max(y0,y1)};
            };
            // Clip *both* ends of the sightline against the inhabited
            // shell. Its sag depends on transverse displacement only.
            // A vertical telescope never needs a corridor from the eye
            // to a distant surface patch, even at orbital altitude.
            const float mu=dot3(c.forward,n);
            float sine=std::sqrt(std::max(0.f,1.f-mu*mu));
            float cone=std::sqrt(tx*tx+c.tanHalf*c.tanHalf);
            float across=reach*std::min(1.f,sine+cone)+256.f;
            const float pad=244.f+across*across/(1.98f*float(R));
            float begin=0.f,bound=reach+256.f;
            auto vertical=interval(n);
            float low=shell.bottom-float(d-R)-pad,high=shell.top-float(d-R)+pad;
            if(vertical.second<-.00001f)bound=std::min(bound,low/vertical.second);
            else if(vertical.second>.00001f)begin=std::max(begin,low/vertical.second);
            if(vertical.first>.00001f)bound=std::min(bound,high/vertical.first);
            else if(vertical.first<-.00001f)begin=std::max(begin,high/vertical.first);
            if(bound<begin)return;
            begin*=float(R/(R+shell.top));
            auto limit=[&](int dim,int& first,int& last){
                Vec basis={float(dim==0),float(dim==1),float(dim==2)};
                auto x=interval(step(basis,n,-dot3(basis,n)));
                double offset=eye[dim]*R/d;
                first=std::max(first,int(std::floor((offset+(x.first<0?bound:begin)*x.first-pad)/width)));
                last=std::min(last,int(std::floor((offset+(x.second>0?bound:begin)*x.second+pad)/width)));
            };
            limit(a,il,ir);limit(b,jl,jr);
            // The broad sag guard is inexpensive near the surface. In
            // orbit it adds kilometres to both sides of an oblique cut.
            // A surviving tile's centre lies within 243 m of each of the
            // two clipped image axes. Allow 384 m for their diagonal and
            // roundoff. Bracket z analytically on the enlarged shell.
            auto rigid=[&](){
                float drift=std::abs(dot3(c.right,c.right)-1.f)+std::abs(dot3(c.up,c.up)-1.f)+
                   std::abs(dot3(c.forward,c.forward)-1.f)+std::abs(dot3(c.right,c.up))+
                   std::abs(dot3(c.right,c.forward))+std::abs(dot3(c.up,c.forward));
                return drift<.000005f&&std::abs(n.x-eye[0]/d)+std::abs(n.y-eye[1]/d)+std::abs(n.z-eye[2]/d)<.000001;
            };
            if(garden.columnsClipped&&scaleFactor>24.f&&cone<.03f&&
               frame.altitude>32768.f&&vertical.second<-.12f&&rigid()){
                constexpr double rim=384.,epsilon=2.e-5;
                const double high=R+shell.top+rim,low=R+shell.bottom-rim;
                const double x=std::max(std::abs(garden.leftLimit),std::abs(garden.rightLimit));
                const double y=std::max(std::abs(garden.upper),std::abs(garden.lower));
                const double v0=1.-epsilon,v1=1.+x*x+y*y+epsilon;
                const double u0=-vertical.second-epsilon,u1=-vertical.first+epsilon;
                auto slope=[&](double h,double u,double v){
                    double s=(d-h)*(d+h),c=d*u;
                    double delta=c*c-v*s;
                    return delta>=0.?s/(c+std::sqrt(delta)):0.;
                };
                double first=slope(high,u1,v0),last=slope(low,u0,v1);
                // Both roots are on the decreasing limb of the radius
                // within reach. If the ray could turn around inside the
                // worker volume, retain the original broad interval.
                if(x<.035&&y<.035&&first>0.&&last>=first&&last<.1*R&&d*u0>v1*(reach+8192.)){
                    // A point is the sum of its tangent displacement and
                    // a shorter radius along n. Normalise both to the same
                    // planet as the immutable tile coordinates.
                    first*=R/(R+shell.top);last*=R/(R+shell.bottom);
                    double across0=std::max(0.,first*std::sqrt(std::max(0.,v0-u1*u1))-rim);
                    double across1=last*std::sqrt(std::max(0.,v1-u0*u0))+rim;
                    double radial0=std::sqrt(1.-across1*across1/(R*R));
                    double radial1=std::sqrt(1.-across0*across0/(R*R));
                    auto narrow=[&](int dim,int& left,int& right){
                        Vec axis={float(dim==0),float(dim==1),float(dim==2)};
                        auto range=interval(step(axis,n,-dot3(axis,n)));
                        double x=range.first-epsilon,y=range.second+epsilon;
                        double center=eye[dim]*R/d;
                        double l=center*(center<0.?radial1:radial0)+x*(x<0.?last:first)-rim;
                        double r=center*(center<0.?radial0:radial1)+y*(y<0.?first:last)+rim;
                        left=std::max(left,int(std::floor(l/width)));
                        right=std::min(right,int(std::floor(r/width)));
                    };
                    narrow(a,il,ir);narrow(b,jl,jr);
                }
            }
        }
        // Preserve the full projection, optical scales, traversal order
        // and seed tests. Only shorten the two iteration intervals.
        // The chord on R is no longer than the chord to either root.
        // A root on a retained tile is at most 98 m from either chart
        // coordinate of its centre. Pad by an additional full tile.
        if(garden.foreground){
            constexpr int margin=int((Garden::nearLimit+2048.f)/width)+3;
            il=std::max(il,i0-margin);ir=std::min(ir,i0+margin);
            jl=std::max(jl,j0-margin);jr=std::min(jr,j0+margin);
        }
        // A first pass names the stands that are not in store. Each is one
        // item for all threads. The second pass then finds every one made.
        std::vector<std::pair<int,int>> missing;
        std::vector<std::shared_ptr<const Tile>> fresh;
        auto make=[&](int pass){
            if(pass)return;
            if(used)fresh.resize(missing.size());
            garden.crew->run(missing.size(),[&](size_t k){
                if(!used){local(axis,sign,missing[k].first,missing[k].second,garden.sun);return;}
                auto own=std::make_shared<Tile>();
                own->generate(axis,sign,missing[k].first,missing[k].second,garden.sun);
                fresh[k]=own;Aside::put(fresh[k]);
            });
        };
        for(int pass=garden.crew?0:1;pass<2;make(pass++))
        for(int j=jl;j<=jr;j++)for(auto span:scope.row(j,il,ir).walks)for(int i=span.begin;i<=span.end;i++){
            if((i&(garden.shards-1))!=garden.shard)continue;
            double da=(i+.5)*width,db=(j+.5)*width;
            if(std::hypot(da-eye[a]*R/d,db-eye[b]*R/d)>reach+width)continue;
            double tile[3]{};
            tile[a]=da;tile[b]=db;
            tile[axis]=sign*std::sqrt(std::max(0.,R*R-da*da-db*db));
            // Each chart coordinate is within half a tile plus 3 m
            // of its centre, allowing for the radial normalisation of
            // the jittered cell. Dilation <= 1.974 on an owning tile,
            // so the difference between two components shifts < 256 m.
            bool boundary=false;
            if(shared){
                double gap=std::abs(tile[axis])-std::max(std::abs(da),std::abs(db));
                if(gap< -256.)continue;
                boundary=gap<256.;
            }
            // Reject only if both endpoints of the inhabited height interval
            // are outside the same plane of the camera or worker band.
            auto at=[&](double h){
                return Vec{float(tile[0]*(1.+h/R)-eye[0]),float(tile[1]*(1.+h/R)-eye[1]),float(tile[2]*(1.+h/R)-eye[2])};
            };
            const Vec low=at(shell.bottom),high=at(shell.top);
            const float pad=.755f*tangent*width+78.f;
            const float z0=dot3(low,c.forward),z1=dot3(high,c.forward);
            const float x0=dot3(low,c.right),x1=dot3(high,c.right);
            const float y0=dot3(low,c.up),y1=dot3(high,c.up);
            if(std::min(x0-z0*tx,x1-z1*tx)>pad*edge || std::min(-x0-z0*tx,-x1-z1*tx)>pad*edge)continue;
            if(std::min(y0-z0*garden.upper,y1-z1*garden.upper)>pad*garden.topCap||
               std::min(-y0-z0*garden.lower,-y1-z1*garden.lower)>pad*garden.bottomCap)continue;
            if(garden.columnsClipped||scope.enabled){
                // Clip the full inhabited altitude interval against all
                // worker planes. The chart dilation covers each displaced
                // root. Add range for trunk tilt and canopy shadow reach.
                // A tile is a patch of the sphere over two fixed
                // Cartesian axes. Project that tangent parallelogram
                // onto each worker plane. Each in-plane displacement
                // is at most 49+2.7 m including radial jitter. For
                // |tile[axis]|>R/2 the graph's Hessian norm is <9/R,
                // giving less than 4 mm of curvature on this patch.
                float lower=0.f,upper=1.f;
                const bool local=scope.enabled&&std::abs(tile[axis])>.5*R;
                auto keep=[&](float first,float last,float cap,Vec u){
                    float guard=(pad+18.f)*cap;
                    if(local){
                        float norm=axis==0?u.x:axis==1?u.y:u.z;
                        float x=a==0?u.x:a==1?u.y:u.z;
                        float y=b==0?u.x:b==1?u.y:u.z;
                        double m=norm/tile[axis];
                        double span=std::abs(x-m*da)+std::abs(y-m*db);
                        guard=std::min(guard,98.f*cap+52.1f*float(span));
                    }
                    first-=guard;last-=guard;
                    if(first>0&&last>0)return false;
                    if(first>0)lower=std::max(lower,first/(first-last));
                    if(last>0)upper=std::min(upper,first/(first-last));
                    return lower<=upper;
                };
                float left=garden.columnsClipped?garden.leftLimit:tx;
                float right=garden.columnsClipped?garden.rightLimit:tx;
                if(!keep(x0-z0*right,x1-z1*right,garden.columnsClipped?garden.rightCap:edge,step(c.right,c.forward,-right))||
                   !keep(-x0-z0*left,-x1-z1*left,garden.columnsClipped?garden.leftCap:edge,step(c.right,c.forward,left))||
                   !keep(y0-z0*garden.upper,y1-z1*garden.upper,garden.topCap,step(c.up,c.forward,-garden.upper))||
                   !keep(-y0-z0*garden.lower,-y1-z1*garden.lower,garden.bottomCap,step(c.up,c.forward,garden.lower)))continue;
            }
            // Use the identical anchor construction as Tile::generate.
            // A miss still runs the original root and support tests.
            if(!pass&&!used){
                if(!local(axis,sign,i,j,garden.sun,false))missing.push_back({i,j});
                continue;
            }
            Footprint* record=nullptr;
            if(used){
                Footprint::Item sample;
                auto& bank=Footprint::bin(i,j);
                if(!bank.get(i,j,sign*(axis+1),sample))record=&bank;
                else if(sample.bound<0.f||clipped(add(at(8360.),sample.center),sample.bound))continue;
            }
            // The picture itself keeps its tiles. The next one finds them there, so a view with more than the store holds makes none twice.
            std::shared_ptr<const Tile> held;
            if(!used)held=local(axis,sign,i,j,garden.sun);
            else{
                held=local(axis,sign,i,j,garden.sun,false);
                if(!held)held=Aside::get(axis,sign,i,j);
                if(!pass){if(!held)missing.push_back({i,j});continue;}
                if(!held){
                    auto own=std::make_shared<Tile>();
                    own->generate(axis,sign,i,j,garden.sun);
                    held=own;
                }
                Aside::put(held);
            }
            const auto patch=held.get();
            if(record)record->remember(*patch);
            if(patch->trees.empty())continue;
            Vec relative{float(patch->anchor[0]-eye[0]),float(patch->anchor[1]-eye[1]),float(patch->anchor[2]-eye[2])};
            if(clipped(add(relative,patch->center),patch->bound))continue;
            const auto& ref=focalFrame.pin;
            Vec pin=focalFrame.active()?Vec{float(patch->anchor[0]-ref[0]),float(patch->anchor[1]-ref[1]),
                                         float(patch->anchor[2]-ref[2])}:relative;
            const uint32_t place=uint32_t(held_.size());
            bool any_=false;
            for(const auto& q:patch->trees){
                if(boundary&&!owns(patch->positions[&q-patch->trees.data()].at,axis))continue;
                any_|=note(garden,c,q,add(relative,q.base),place,uint32_t(&q-patch->trees.data()));
            }
            if(any_)held_.push_back({held,relative,pin});
            else if(used)spare_.push_back(held);
        }
    }
#else
    ;
#endif
    // A distant tree is not made with the picture. One pass over the tiles
    // notes it in every block of the picture that it or its shadow can
    // reach. Whoever draws first in a block makes its trees, for this block
    // alone. A block that nobody draws here costs nothing.
    static constexpr int blockWidth=128,blockHeight=64;
    struct Held {std::shared_ptr<const Tile> tile;Vec relative,pin;};
    struct Note {uint32_t tile,tree;};
    struct Block {
        std::vector<Note> notes;
        std::unique_ptr<TreeRange> stands;
        std::atomic<bool> ready{false},asked{false};
        std::mutex guard;
        // The trees of a block serve one picture. Their storage then goes
        // to the next block that is drawn, in whichever view.
        struct Idle {
            std::mutex guard;std::vector<std::unique_ptr<TreeRange>> list;
            static Idle& get(){static Idle s;return s;}
        };
        void release(){
            if(!stands)return;
            if(stands->resolved){stands->resolved->list.clear();stands->resolved->leaves.clear();}
            std::unique_ptr<TreeRange> old=std::move(stands);
            auto& s=Idle::get();
            std::lock_guard<std::mutex> hold(s.guard);
            if(s.list.size()<128)s.list.push_back(std::move(old));
        }
        void borrow(){
            auto& s=Idle::get();
            std::lock_guard<std::mutex> hold(s.guard);
            if(!s.list.empty()){stands=std::move(s.list.back());s.list.pop_back();}
        }
    };
    std::vector<Held> held_;
    std::vector<std::shared_ptr<const Tile>> spare_;      // read for this picture, though none of their trees shows
    std::vector<std::unique_ptr<Block>> blocks;
    int blockColumns=0,blockOrigin=0;
    bool noted=false;
    bool notedAt(int x,int y)const{
        return active&&noted&&!blocks[(y/blockHeight)*blockColumns+x/blockWidth-blockOrigin]->notes.empty();
    }
    // The trees of the block that holds this pixel, or nothing.
    IN_TREES const TreeRange* seen(const Garden& owner,int x,int y)const
#ifdef PART_TREES
    {
        if(!active||!noted)return nullptr;
        const int i=x/blockWidth,j=y/blockHeight;
        Block& b=*blocks[j*blockColumns+i-blockOrigin];
        if(b.notes.empty())return nullptr;
        if(!b.ready.load(std::memory_order_acquire)){
            std::lock_guard<std::mutex> hold(b.guard);
            if(!b.ready.load(std::memory_order_relaxed)){
                thread_local std::unique_ptr<Garden> yard;
                if(!yard)yard=std::make_unique<Garden>();
                yard->lend(owner,{std::max(owner.band.first,j*blockHeight),std::min(owner.band.last,(j+1)*blockHeight),
                                  std::max(owner.band.left,i*blockWidth),std::min(owner.band.right,(i+1)*blockWidth)});
                if(!b.stands)b.borrow();
                if(!b.stands)b.stands=std::make_unique<TreeRange>();
                b.stands->gather(*yard,*this,b.notes);
                b.ready.store(true,std::memory_order_release);
            }
        }
        return b.stands.get();
    }
#else
    ;
#endif
    bool note(const Garden& garden,const Camera& c,const Bough& q,Vec base,uint32_t tile,uint32_t tree){
        const float scaleFactor=garden.lens.geometry,reach=scaleFactor*TreeRange::reach;
        const float dist2=dot3(base,base);
        if(dist2<65.f*65.f||dist2>reach*reach)return false;
        const float dist=std::sqrt(dist2);
        const float bySize=treeSize()>0.f?standsAlone(float(screen::radius(c,std::max(q.height,smallestTree),dist))):-1.f;
        if(bySize==0.f)return false;
        // The radius that also admits its branches, with a quarter more for
        // the blurred edge and the drift of the crown seen as a volume.
        const float support=std::max(q.height,q.spread/(1.14f*(q.pine?.178f:q.fan?.371f:.307f)));
        const float room=3.f+.0001f*dist+1.25f*support*envelope(q.form,q.code,q.family);
        const Vec middle=step(base,q.up,.52f*q.height);
        Bounds box=project(garden.view,0,middle,room);
        if(bySize>=0.f||dist/scaleFactor<1640.f){
            // Its shadow ends at most this far down the light, as in plant().
            const float white=dot3(q.terrainNormal,garden.sun);
            const float low=amberTransmission>0.f?std::min(white,dot3(q.terrainNormal,amber)):white;
            const float walk=std::min(57.f,6.f+(q.height*.79f+room)/std::max(.178f,low));
            auto include=[&](Vec light){
                const Bounds w=project(garden.view,0,step(middle,light,-walk),room+.12f*q.height);
                box.x0=std::min(box.x0,w.x0);box.x1=std::max(box.x1,w.x1);
                box.y0=std::min(box.y0,w.y0);box.y1=std::max(box.y1,w.y1);
            };
            include(garden.sun);
            if(amberTransmission>0.f)include(amber);
        }
        const auto& band=garden.band;
        const int left=std::max(band.left,box.x0-4),right=std::min(band.right,box.x1+4);
        const int top=std::max(band.first,box.y0-4),bottom=std::min(band.last,box.y1+4);
        if(left>=right||top>=bottom)return false;
        for(int y=top/blockHeight;y<=(bottom-1)/blockHeight;y++)
            for(int x=left/blockWidth;x<=(right-1)/blockWidth;x++)
                blocks[y*blockColumns+x-blockOrigin]->notes.push_back({tile,tree});
        return noted=true;
    }
    void gather(const Garden& garden,const TreeRange& all,const std::vector<Note>& notes){
        const Camera& c=garden.view;
        const float scaleFactor=garden.lens.geometry;
        active=true;hasResolved=false;
        shadowTransmission=all.shadowTransmission;amberTransmission=all.amberTransmission;amberFilter=all.amberFilter;
        solarRadius=all.solarRadius;amberRadius=all.amberRadius;amber=all.amber;
        focalFrame=all.focalFrame;
        bins.resize(grid(garden.band,16,8,columns,originBin));
        for(auto& v:bins)v.clear();
        groundShift=scaleFactor>8.f?6:4;
        groundBins.resize(grid(garden.band,1<<groundShift,8,groundColumns,groundOrigin));
        for(auto& v:groundBins)v.clear();
        extentBins.assign(groundBins.size(),{});
        stems.clear();spines.clear();
        list.clear();forms.clear();
        normalFov=2*c.tanHalf/c.h<=.005f;
        const double eye[3]={c.nearEye[0]*1.e6,c.nearEye[1]*1.e6,c.nearEye[2]*1.e6};
        for(const auto& n:notes){
            const auto& at=all.held_[n.tile];
            plant(garden,c,eye,at.tile.get(),at.tile->trees[n.tree],at.relative,at.pin);
        }
        if(hasResolved)resolved->indexBranches();
    }
    IN_TREES void plant(const Garden& garden,const Camera& c,const double* eye,const Tile* patch,const Bough& q,Vec relative,Vec pin)
#ifdef PART_TREES
    {
        const float scaleFactor=garden.lens.geometry;
        const float reach=scaleFactor*TreeRange::reach;
        constexpr float near=65.f;
        const float tx=c.tanHalf*c.w/c.h,edge=std::sqrt(1+tx*tx);
        const float maxPixel=2*c.tanHalf/c.h;
        const float focal=.5f*c.h/c.tanHalf;
        auto clipped=[&](Vec p,float r){
            if(dot3(p,p)>float(reach+r)*float(reach+r))return true;
            if(std::abs(dot3(c.right,p))>tx*dot3(c.forward,p)+edge*r)return true;
            return garden.outside(p,r);
        };
        // The tile holds the static terrain tangent, not a solar
        // coefficient from the first camera to visit this stand.
        float elevationCos=dot3(q.terrainNormal,garden.sun);
        float groundBeam=.19f+.81f*smooth1((elevationCos+.18f)*1.84f);
        Vec base=add(relative,q.base);
        float dist2=dot3(base,base);
        if(dist2<near*near||dist2>reach*reach)return;
        // StandOptics starts at the nine-pixel distance of
        // smallestTree. A younger sapling still needs its own
        // projection until the receiver can see its stand.
        const float bySize=treeSize()>0.f?standsAlone(float(screen::radius(c,std::max(q.height,smallestTree),std::sqrt(dist2)))):-1.f;
        if(bySize==0.f)return;
        float r=0.f;
        float l=0.f;
        Vec localBase=focalFrame.active()?add(pin,q.base):base;
        Vec center=step(localBase,q.axis,q.height*(q.pine?.639f:q.fan?.731f:.683f));
        int species=std::clamp(int(q.form),0,7);
        // Match projected area across mature silhouettes. Slot order
        // follows Arboretum::choose. Coarse and voxel outlines use
        // the same isolated views of the explicit branch models.
        static constexpr float outline[8]={1.011f,.965f,.951f,.977f,.918f,.921f,.998f,.909f};
        float scaleModel=outline[species];
        float bound=0.f;
        float dist=std::sqrt(dist2);
        float show=detail(c,dist,q.height,scaleFactor);
        // envelope() bounds a seed using the widest ordinary
        // spread at unit height. Expand both axes whenever the
        // current lateral reach exceeds that nominal interval.
        float support=std::max(q.height,q.spread/(1.14f*(q.pine?.178f:q.fan?.371f:.307f)));
        float filtered=dist/scaleFactor;
        // Keep the existing projected pose. Only the decision
        // to emit its branches must agree with groveChart.
        auto distant=[&](){
            Vec at=relativeRoot(patch->positions[&q-patch->trees.data()].at,eye);
            return std::sqrt(dot3(at,at))>=184.f;
        };
        if(show>.001f&&distant()&&!clipped(base,3.f*q.height+2.f)&&
           !clipped(step(base,q.up,.52f*q.height),
                    2.f+.000030518f*dist+support*envelope(q.form,q.code,q.family))){
            if(!hasResolved){
                if(!resolved)resolved=std::make_shared<Garden>();
                resolved->beginBranches(garden);
                resolved->focus=focalFrame;
                hasResolved=true;
            }
            resolved->stress=q.aridity;
            resolved->leafFamily=q.family;
            Vec trunk=localBase;
            if(c.tanHalf/c.h<0x1p-16f)
                trunk=resolved->focus.target(c,eye,patch->positions[&q-patch->trees.data()].at);
            resolved->growTree(trunk,q.up,q.height,q.girth,q.pine?.11f:q.fan?.96f:.437f,
                               q.amount,show,dist,Dice{q.branchKey},q.form,Garden::footLens(c)<1.f&&dist*Garden::footLens(c)<38.f?&patch->collar(int(&q-patch->trees.data())):nullptr,q.spread,q.bow(),
                               patch->positions[&q-patch->trees.data()].at);
            resolved->leafFamily=0;
        }
        // Keep the crown pose and its solar shadow together.
        // The tile retains its immutable tree, only this view
        // interpolates wind deflection, fading below a pixel.
        if(maxPixel*dist<1.217f)
            center=step(center,garden.currentWind.sway(base,q.height,q.form),.538f*smooth1((1.217f-maxPixel*dist)/.801f));
        // Select the directional model by projected length.
        // A long lens samples exactly the same crown as a nearer
        // observer. Filtering depends on the ray footprint.
        float pixels=q.height/std::max(.00001f,dist*maxPixel);
        float gain=smooth1((pixels-2.31f)/5.7f);
        const auto& shape=CrownForms::moments(species,q.code,q.family);
        Vec across=cross3(q.axis,q.bend);
        center=step(center,q.bend,shape.x*q.spread*(1.f-gain));
        center=step(center,across,shape.z*q.spread*(1.f-gain));
        center=step(center,q.axis,q.height*(shape.y*(1.f-gain)+CrownForms::offset(species)*gain));
        const Vec localCenter=center;
        center=focalFrame.camera(localCenter);
        const float crownRadius=q.spread*shape.r*(q.pine?.884f:1.f);
        const float crownHeight=q.height*shape.h*(q.pine?.947f:1.f);
        r=crownRadius;l=crownHeight;
        r+=gain*(q.spread*scaleModel*CrownForms::width(species)-r);
        l+=gain*(q.height*scaleModel*CrownForms::span(species)-l);
        bound=std::max(l,r);
        int guide=-1;
        auto guideFor=[&](){
            if(gain>0.f&&guide<0){
                Vec zdir=unit(cross3(q.axis,q.bend));
                Vec xdir=cross3(zdir,q.axis);
                Vec drift=garden.currentWind.tips(center,q.seed*6.283185307f,q.spread*.769f);
                guide=int(forms.size());
                forms.push_back({CrownForms::pick(species,q.code),xdir,zdir,drift,gain});
            }
            return guide;
        };
        if(bySize>=0.f||filtered<1640.f){
            float ratio=r*r/(l*l)-1.f;
            float redMu=dot3(q.terrainNormal,amber);
            float limit=amberTransmission>0.f?std::min(elevationCos,redMu):elevationCos;
            float maxWalk=std::min(57.f,6.f+(q.height*.79f+bound)/std::max(.178f,limit));
            // Bound both swept shadows by their own capsules.
            // Expanding every hull by the end-point separation
            // also tests a long strip of unrelated trees.
            Vec tail=step(center,garden.sun,-maxWalk);
            Vec redTail=amberTransmission>0.f?step(center,amber,-maxWalk):tail;
            if(!clipped(blend(center,tail,.5f),.5f*maxWalk+bound+12.f)||
               (amberTransmission>0.f&&!clipped(blend(center,redTail,.5f),.5f*maxWalk+bound+12.f))){
                auto envelope=[&](Vec p,Vec q,float width){
                    auto outer=project(garden.view,0,p,width);
                    if(amberTransmission>0.f){
                        auto w=project(garden.view,0,q,width);
                        outer.x0=std::min(outer.x0,w.x0);
                        outer.y0=std::min(outer.y0,w.y0);
                        outer.x1=std::max(outer.x1,w.x1);
                        outer.y1=std::max(outer.y1,w.y1);
                    }
                    return outer;
                };
                // Conservatively bound both the trunk and the finite
                // volume swept by the crown away from the sun.
                auto one=project(garden.view,0,base,1.42f*r+1.f);
                auto two=project(garden.view,0,center,bound+2.6f);
                auto three=envelope(tail,redTail,bound+2.6f);
                int left=std::max(garden.band.left,std::min(one.x0,std::min(two.x0,three.x0)));
                int right=std::min(garden.band.right,std::max(one.x1,std::max(two.x1,three.x1)));
                int top=std::max(garden.band.first,std::min(one.y0,std::min(two.y0,three.y0)));
                int bottom=std::min(garden.band.last,std::max(one.y1,std::max(two.y1,three.y1)));
                if(left<right&&top<bottom){
                    float cosine=dot3(garden.sun,q.axis);
                    float shade=smooth1((dist-near)/44.f)*(bySize>=0.f?bySize:smooth1((1640.f-filtered)/719.f));
                    int id=int(stems.size());
                    // A stem's pixel footprint lies inside the
                    // projection of a capsule with this radius.
                    int shaft=-1,sx0=0,sx1=0,sy0=0,sy1=0;
                    float shaftWidth=q.girth+1.01f*maxPixel*(dist+q.height+1.f)+.02f;
                    float shaftWeight=std::min(shade,1.f-show);
                    if(shaftWeight>0.f){
                        Vec east=unit(cross3(std::abs(q.up.y)>.96f?Vec{1,0,0}:Vec{0,1,0},q.up));
                        Spine path(localBase,q.up,q.bend,east,q.height,q.pine,c.preciseTime(),q.seed*6.283185307f,q.bow());
                        // The projection of the swept taper lies inside
                        // the convex hull of its endpoint balls.
                        auto extent=project(garden.view,0,focalFrame.camera(path.foot),shaftWidth);
                        auto include=[&](Vec p){
                            auto box=project(garden.view,0,focalFrame.camera(p),shaftWidth);
                            extent.x0=std::min(extent.x0,box.x0);extent.y0=std::min(extent.y0,box.y0);
                            extent.x1=std::max(extent.x1,box.x1);extent.y1=std::max(extent.y1,box.y1);
                        };
                        include(path.lower);include(path.upper);include(path.tip);
                        sx0=extent.x0;sx1=extent.x1;sy0=extent.y0;sy1=extent.y1;
                        if(sx0<right&&sx1>left&&sy0<bottom&&sy1>top){
                            shaft=int(spines.size());
                            spines.emplace_back(path,q.girth);
                            Dice dye{q.branchKey};
                            dye(); // branch phase
                            spines.back().stain=barkMean(species,q.girth,dye());
                            if(birch::is(q.family))spines.back().stain=birch::mean;
                        }
                    }
                    // At nonzero occlusion the receiver lies on the
                    // swept ellipsoid with projected footprint padding.
                    // d²/r² < 1.184 + 1.233*pixel*depth/r, so
                    // sqrt(d²/r²) <= 1.09 + .567*pixel*depth/r.
                    // The capsule segment includes one metre up-sun.
                    Vec head=step(center,garden.sun,1.f);
                    Vec edge=step(center,garden.sun,std::clamp(-dot3(center,garden.sun),-maxWalk,1.f));
                    Vec redHead=amberTransmission>0.f?step(center,amber,1.f):head;
                    float extent=1.09f*bound+.567f*(bound/r)*maxPixel*(dist+maxWalk+64.f)+.02f;
                    float minDepth=std::sqrt(dot3(edge,edge))-extent;
                    float maxDepth=std::sqrt(std::max(dot3(head,head),dot3(tail,tail)))+extent;
                    if(amberTransmission>0.f){
                        Vec redEdge=step(center,amber,std::clamp(-dot3(center,amber),-maxWalk,1.f));
                        minDepth=std::min(minDepth,std::sqrt(dot3(redEdge,redEdge))-extent);
                        maxDepth=std::max(maxDepth,std::sqrt(std::max(dot3(redHead,redHead),dot3(redTail,redTail)))+extent);
                    }
                    minDepth=std::min(minDepth,dist-1.433f*r-.02f);
                    maxDepth=std::max(maxDepth,dist+1.433f*r+.02f);
                    if(maxPixel>.005f){minDepth=0.f;maxDepth=1.e12f;}
                    float redCos=dot3(q.axis,amber);
                    // Preserve the actual projected cross section
                    // as the lighter of the two shadow passes is
                    // broadened. The filter uses the measured
                    // transmission of these same branch forms.
                    float redArea=.813f*r*r;
                    if(amberTransmission>0.f&&gain>0.f){
                        float a=redCos*redCos,b=std::max(0.f,1.f-a);
                        float u=crownRadius*crownPopulation::topOpacity[species];
                        float v=crownHeight*crownPopulation::edgeOpacity[species];
                        float ratio2=(a*u*u+b*v*v)/(a*r*r+b*l*l);
                        float area=r*crownRadius*std::sqrt(ratio2);
                        redArea+=gain*(area-redArea);
                    }
                    stems.push_back({localBase,localCenter,q.axis,maxWalk,q.height*.869f,shade,r,ratio,
                        ratio*cosine,1.f/(1.f+ratio*cosine*cosine),q.girth,groundBeam,q.seed,minDepth,maxDepth,.364f*(r*r),.813f*r*r,1.42f/(r*r),dot3(q.axis,localBase),(.548f+.452f*groundBeam),1.f/l,q.pine?.782f:.221f,sx0,sx1,sy0,sy1,top,bottom,shaftWeight,guideFor(),
                        ratio*redCos,1.f/(1.f+ratio*redCos*redCos),.19f+.81f*smooth1((redMu+.18f)*1.84f),redArea,shaft});
                    // A perspective projection of a convex capsule
                    // is inside the convex hull of its projected end
                    // spheres. Intersect the two linear y half-spaces
                    // with this 8-row strip before emitting ranges.
                    auto pit=project(garden.view,0,base,1.433f*r+.029f);
                    auto topDisk=envelope(head,redHead,extent+.04f);
                    auto tailDisk=envelope(tail,redTail,extent+.04f);
                    int dy0=tailDisk.y0-topDisk.y0,dy1=tailDisk.y1-topDisk.y1;
                    float invDy0=dy0?1.f/dy0:0.f,invDy1=dy1?1.f/dy1:0.f;
                    auto bounded=[&](const Bounds& box){
                        return box.x0>-15&&box.x1<c.w+15&&box.y0>-15&&box.y1<c.h+15&&
                               box.x0<box.x1&&box.y0<box.y1;
                    };
                    // project clips outside its guard frame. A hull
                    // can use the endpoints only before that clip.
                    bool useHull=bounded(topDisk)&&bounded(tailDisk);
                    bool trim=!useHull&&maxPixel<0x1p-14f&&dist>280.f;
                    PathProjection primary,companion;
                    if(trim){
                        // Include both the ordinary ellipse and the
                        // finite-disc penumbra of the current form.
                        auto radius=[&](float source,float filtered){
                            float aperture=1.21f*r*maxPixel*maxDepth;
                            float w=.364f*r*r+aperture;
                            float ordinary=.813f*r*r+(.57f/.56f)*w;
                            float square=ordinary;
                            if(guide>=0){
                                float disc=r*(maxPixel*maxDepth+source*maxWalk);
                                square=std::max(ordinary,r*r+.61f*disc);
                                if(filtered>0.f)square=std::max(square,redArea+.364f*r*r+1.21f*disc);
                            }
                            return (bound/r)*std::sqrt(square)+.070f+0x1p-19f*dist;
                        };
                        trim=(shadowTransmission<=0.f||primary.set(c,head,tail,radius(solarRadius,0.f)))&&
                             (amberTransmission<=0.f||companion.set(c,redHead,redTail,radius(amberRadius,amberFilter)));
                    }
                    auto clip=[](float& t0,float& t1,int q,int d,float inv){
                        if(d>0)t1=std::min(t1,float(q)*inv);
                        else if(d<0)t0=std::max(t0,float(q)*inv);
                        else if(q<0)t0=2.f;
                    };
                    for(int y=top/8;y<=(bottom-1)/8;y++){
                        auto bits=[&](int a,int b){
                            return (1u<<std::clamp(b-y*8,0,8))-(1u<<std::clamp(a-y*8,0,8));
                        };
                        uint32_t rows=bits(top,bottom);
                        uint32_t stem=shaft>=0?bits(sy0,sy1)<<8:0u;
                        int first=left,last=right;
                        if(useHull){
                            first=right;last=left;
                            float t0=0.f,t1=1.f;
                            clip(t0,t1,(y+1)*8+2-topDisk.y0,dy0,invDy0);
                            clip(t0,t1,topDisk.y1+2-y*8,-dy1,-invDy1);
                            if(t0<=t1){
                                int dx0=tailDisk.x0-topDisk.x0,dx1=tailDisk.x1-topDisk.x1;
                                first=topDisk.x0+int(std::min(t0*dx0,t1*dx0))-3;
                                last=topDisk.x1+int(std::max(t0*dx1,t1*dx1))+3;
                            }
                            if(bits(pit.y0,pit.y1)){first=std::min(first,pit.x0);last=std::max(last,pit.x1);}
                            if(stem){first=std::min(first,sx0);last=std::max(last,sx1);}
                            first=std::max(first,left);last=std::min(last,right);
                            if(first>=last)continue;
                        }else if(trim){
                            first=right;last=left;
                            if(shadowTransmission>0.f)primary.across(y*8,first,last);
                            if(amberTransmission>0.f)companion.across(y*8,first,last);
                            if(bits(pit.y0,pit.y1)){first=std::min(first,pit.x0);last=std::max(last,pit.x1);}
                            if(stem){first=std::min(first,sx0);last=std::max(last,sx1);}
                            first=std::max(first,left);last=std::min(last,right);
                            if(first>=last)continue;
                        }
                        auto append=[&](int box,int x0,int x1,uint32_t columns){
                            uint32_t mask=rows|(columns<<16);
                            if(stem&&x1>sx0&&x0<sx1)mask|=stem;
                            auto& span=extentBins[box];
                            span.near=std::min(span.near,minDepth);
                            span.far=std::max(span.far,maxDepth);
                            span.stems|=(mask>>8)&255u;
                            if(mask&0xff00u)span.nearest=std::min(span.nearest,normalFov?
                                    dist-q.height-2.f*shaftWidth-.75f:0.f);
                            groundBins[box].push_back({id,mask});
                        };
                        if(groundShift==4){
                            for(int x=first/16;x<=(last-1)/16;x++)
                                append(binAt(x,y),x*16,x*16+16,15u);
                        }else{
                            const int lo=first>>4,hi=((last-1)>>4)+1;
                            for(int x=lo/4;x<=(hi-1)/4;x++){
                                int a=std::max(lo-4*x,0),b=std::min(hi-4*x,4);
                                append(x+y*groundColumns-groundOrigin,64*x+16*a,64*x+16*b,
                                       (1u<<b)-(1u<<a));
                            }
                        }
                    }
                }
            }
        }
        if(dist<104.f||show>=1.f)return;
        // The 45-sample bough sections resolve a 31-pixel crown
        // without the diffuse field. Keep their support through
        // the same 16-pixel limit, with no additional trees.
        float relief=smooth1((pixels-16.f)/15.f);
        float envelope=1.f;
        const CrownForms::Boughs* branches=nullptr;
        if(relief>0.f){
            // The sphere encloses every active section including
            // filter margins and the current tip displacement.
            if(clipped(center,3.f*bound+2.f))return;
            auto& form=forms[guideFor()];
            branches=CrownForms::boughs(species,q.code,q.family);
            envelope=branches->support*(1.f+std::sqrt(dot3(form.drift,form.drift))/std::min(l,r));
            bound*=envelope;
        }
        if(clipped(center,bound+2.f))return;
        float z=dot3(c.forward,center);
        if(z<=bound)return;
        float inv=1.f/z;
        float sx=dot3(c.right,center)*inv,sy=dot3(c.up,center)*inv;
        float perspective=focal/(z-bound);
        float az=dot3(q.axis,c.forward);
        auto extent=[&](Vec axis,float xy){
            float tilt=dot3(axis,q.axis)-xy*az;
            return perspective*envelope*std::sqrt(std::max(.0001f,r*r*(1+xy*xy)+(l*l-r*r)*tilt*tilt))+2.f;
        };
        float ex=extent(c.right,sx),ey=extent(c.up,sy);
        float xx=.5f*c.w+sx*focal,yy=.5f*c.h-sy*focal;
        int left=std::max(garden.band.left,int(xx-ex)),right=std::min(garden.band.right,int(xx+ex)+1);
        int top=std::max(garden.band.first,int(yy-ey)),bottom=std::min(garden.band.last,int(yy+ey)+1);
        if(top>=bottom||left>=right)return;
        int id=int(list.size());
        float fade=std::max(0.f,(bySize>=0.f?bySize:smooth1((TreeRange::reach-filtered)/866.f))-show);
        // Six angles with all branch variants, in the same
        // area measure as the stand integrator. Each column
        // uses the conditional light of the visible terminals.
        static constexpr float topCover[8]={0.862866f,0.744829f,0.764524f,0.751695f,0.963677f,0.663182f,0.730560f,0.445991f};
        static constexpr float edgeCover[8]={0.442549f,0.673056f,0.644455f,0.653727f,0.451800f,0.571425f,0.527811f,0.533380f};
        float projected=0.f;
        if(gain<1.f){
            // The blend changes the work envelope. Compare
            // projected areas in the actual view before mixing.
            float mu=dot3(q.axis,center);
            float a=std::min(1.f,mu*mu/std::max(.0001f,dot3(center,center)));
            float v=crownRadius*topCover[species],h=crownHeight*edgeCover[species];
            float actual=r*std::sqrt(a*r*r+(1.f-a)*l*l);
            float wanted=crownRadius*std::sqrt(a*v*v+(1.f-a)*h*h);
            if(gain>0.f){
                // Interpolating the support shrinks all visible
                // terminals. Give this missing area to the
                // unresolved fraction of the same population.
                float x=q.spread*scaleModel*CrownForms::width(species);
                float y=q.height*scaleModel*CrownForms::span(species);
                float full=x*std::sqrt(a*x*x+(1.f-a)*y*y);
                wanted*=1.f+gain*(full-actual)/(full*std::max(.0001f,1.f-gain));
            }
            projected=std::min(1.f,wanted/actual);
        }
        Vec color=crownPopulation::adapt(Arboretum::pigment(species,.1695f+.661f*q.hue),species,q.family);
        color=scale(color,Sprays::packing[species]*(1.f/.63625f));
        Vec dark=Sprays::dark[species&3],bright=Sprays::bright[species&3];
        auto paint=[&](float x){
            Vec ink=Arboretum::tint(blend(dark,bright,x),color);
            return garden.colorLeaves(ink,q.aridity);
        };
        float flush=.337f*.661f*(q.hue-.5f);
        Vec tint=paint(bladeSense::tissue[species]+flush);
        float detail=1.f-show;
        float weight=fade/std::max(.000001f,detail);
        list.push_back({localCenter,q.axis,dot3(localCenter,q.axis),r*r/(l*l)-1.f,r,1.f/l,weight,
            bladeSense::types[species].pole,bladeSense::types[species].sky,
            tint,projected,top,bottom,
            maxPixel<=.005f?dist-64.f:0.f,guideFor(),detail,smooth1((1.f-fade)*1.912f)});
        auto& crown=list.back();
        crown.envelope=envelope;
        if(branches){
            forms[guide].branches=branches;
            forms[guide].detail=relief;
        }
        auto projectSun=[&](Vec sun){
            Vec across=cross3(q.up,q.bend);
            Vec source={dot3(q.bend,sun),dot3(q.up,sun),dot3(across,sun)};
            return shape.sky.evaluate(source).project(q.bend,q.up,across,r,l,gain);
        };
        crown.white=projectSun(garden.sun);
        if(ephemeris::enabled())crown.warm=projectSun(amber);
        else crown.warm.offset=1.f;
        if(guide>=0){
            auto& form=forms[guide];
            float base=.5f+flush;
            form.tint=paint(base);
            form.slope=scale(diff(paint(base+.237f),paint(base-.237f)),.5f/.237f);
        }
        for(int y=top/8;y<=(bottom-1)/8;y++)for(int x=left/16;x<=(right-1)/16;x++)
            bins[binAt(x,y)].push_back(id);
    }
#else
    ;
#endif
    struct Soil{
        F shade,shaft,light,alpha;
        V stem=V(0),stain=V(0);
        F amber=0.f;
    };
    // The solar ray and the camera ray share the same planet-fixed crown.
    // Increase the integration width with the angular extent of the sun
    // and with the footprint of a receiver pixel. The unresolved limit
    // is the integral already used when the whole canopy is subpixel.
    inline void support(int x,int y,V ray,F pixel,F depth,Soil& cover)const{
        if(!active)return;
        const int box=groundAt(x>>4,y/8);
        const auto& group=groundBins[box];
        if(group.empty())return;
        V sun=key();
        const uint32_t row=1u<<(y&7);
        const auto& span=extentBins[box];
        const uint32_t live=row|(1u<<(16+((x>>4)&3)));
        if((!(span.stems&row)||!any(depth>span.nearest))&&!any((depth>span.near)&(depth<span.far)))return;
        const auto& field=foliage::flux;
        auto direct=[&](V beam){return any((field.soil>0.f)&(beam.x+beam.y+beam.z>0.f));};
        // A rooted shoot can receive a beam hidden from the soil by
        // its normal or its coating. Its crown shadow still belongs to
        // this receiver even when every substrate term is zero.
        const bool linked=foliage::localReturn&&foliage::landEnabled()&&any(field.soil>0.f);
        const bool white=shadowTransmission>0.f&&(!ephemeris::enabled()||linked||direct(field.soilKey));
        const bool warm=amberTransmission>0.f&&(linked||direct(field.soilWarm));
        if(!white&&!warm&&!(span.stems&row))return;
        auto pathOrigin=focalFrame.active()?focalFrame.at(x,y):Focus::Packet{};
        V p=focalFrame.active()?pathOrigin.shift+ray*((depth-focalFrame.plane)-pathOrigin.extra):ray*depth;
        for(const auto& item:group){
            if((item.mask&live)!=live)continue;
            const auto& b=stems[item.index];
            bool projected=(white||warm)&&any((depth<b.far)&(depth>b.near));
            if(!projected&&!(item.mask&(row<<8)))continue;
            V base(b.base),axis(b.axis);
            if(projected){
                V q=p-V(b.center);
                F along=dot(q,axis);
                F w=b.footprint+1.21f*b.radius*pixel*depth;
                auto intercept=[&](V direction,float projection,float inverse,float beam,float transmission,float source,float filtered){
                    F offset=dot(q,direction)+projection*along;
                    F t=-offset*inverse;
                    if(filtered==1.f&&b.guide>=0){
                        // The filtered projection needs only the minimum
                        // squared distance of the ray to this ellipsoid.
                        // Evaluate its quadratic at the stationary point
                        // without constructing a second surface vector.
                        F d2=hi(0.f,dot(q,q)+b.metric*sq(along)+offset*t);
                        F aperture=hi(.00001f,w+1.21f*b.radius*source*absF(t));
                        F shade=sat(.5f+.5f*(b.amberArea-d2)/aperture);
                        return shade*(.97f*beam*transmission)*sat((b.maxWalk-t)*.219f)*sat((t+1.f)*.47f);
                    }
                    V u=q+direction*t;
                    F d2=dot(u,u)+b.metric*sq(dot(u,axis));
                    F shade=sat(.57f-.56f*(d2-b.opacity)/w);
                    F scale=pixel*depth+source*absF(t);
                    if(b.guide>=0&&filtered<1.f&&any((shade>0.f)&(t>-1.f)&(t<b.maxWalk))){
                        // Trace the same bent, rooted leaf volume toward the
                        // star. The disc broadens the footprint with distance
                        // from the receiving rock, ground or meadow.
                        const auto& form=forms[b.guide];
                        F path=sqrtF(hi(0.f,sq(b.radius)-d2)*inverse);
                        auto trace=CrownForms::trace<true>(form,u,direction,axis,path,scale,1.f/b.radius,b.invLength);
                        F gate=sat((t+1.f)*4.f)*sat((b.maxWalk-t)*4.f);
                        F maskDisc=sat(.5f+.5f*(sq(b.radius)-d2)/hi(.00001f,1.22f*b.radius*scale));
                        F optical=trace.opacity;
                        F open=smooth(.14f,.921f,scale/b.radius);
                        F leaves=maskDisc*optical*(1.011f-0.331f*open);
                        shade=mix(shade,leaves,gate*form.gain);
                    }
                    if(b.guide>=0&&filtered>0.f){
                        F aperture=hi(.00001f,b.footprint+1.21f*b.radius*scale);
                        F blurred=sat(.5f+.5f*(b.amberArea-d2)/aperture);
                        shade=mix(shade,blurred,F(filtered));
                    }
                    return shade*0.97f*beam*sat((b.maxWalk-t)*.219f)*sat((t+1.f)*.47f)*transmission;
                };
                V foot=p-base;
                F root=sat(1.f-dot(foot,foot)*b.invDisk);
                if(white){
                    F shade=intercept(sun,b.sunProjection,b.sunInverse,b.beam,shadowTransmission,solarRadius,0.f);
                    cover.shade=hi(cover.shade,b.fade*hi((ephemeris::enabled()?.747f:.587f)*shade,.241f*root));
                }
                if(warm){
                    F second=intercept(V(amber),b.amberProjection,b.amberInverse,b.amberBeam,amberTransmission,amberRadius,amberFilter);
                    cover.amber=hi(cover.amber,b.fade*hi(.747f*second,.241f*root));
                }
            }
            if(!(item.mask&(row<<8))||b.spine<0||x+int(sizeof(F)/4)<=b.sx0||x>=b.sx1)continue;
            for(const auto& part:spines[b.spine].leg){
                V center(part.center),pole(part.axis);
                if(focalFrame.active())center=center-pathOrigin.shift;
                ShootHit hit(center,pole,ray,part.half,part.radius,.744f);
                F along=focalFrame.active()?focalFrame.plane+(hit.t+pathOrigin.extra):hit.t;
                F width=hi(.00000001f,hit.radius*hi(.000001f,along*pixel));
                F pitch=hi(.000001f,along*pixel);
                if(!any(hit.dist<hit.lineBound(pitch)))continue;
                F alpha=hit.lineArea(pitch)*b.shaftWeight;
                if(!any(alpha>cover.alpha))continue;
                F station;
                F first=hit.front(.093f*width,station);
                F distance=focalFrame.active()?focalFrame.plane+(first+pathOrigin.extra):first;
                auto better=(alpha>cover.alpha)&(distance>0.f)&(distance<depth);
                if(!any(better))continue;
                V n=ray*first-center-pole*station;
                cover.stem=sel(better,n*(1.f/sqrtF(hi(.000001f,dot(n,n)))),cover.stem);
                cover.alpha=sel(better,alpha,cover.alpha);
                cover.light=sel(better,b.light,cover.light);
                cover.stain=sel(better,V(spines[b.spine].stain),cover.stain);
                cover.shaft=sel(better,distance,cover.shaft);
            }
        }
    }
    inline void draw(int x,int y,V d,F pixel,V& color,F& depth)const{
        if(!active||(normalFov&&!any(depth>39.999e-6f)))return;
        const auto& group=bins[binAt(x>>4,y/8)];
        if(group.empty())return;
        auto offset=focalFrame.active()?focalFrame.at(x,y):Focus::Packet{};
        for(int index:group){
            const auto& b=list[index];
            if(y<b.y0||y>=b.y1)continue;
            if(!any(depth>b.closest*1.e-6f))continue;
            V center(b.center),axis(b.axis);
            F axial=dot(d,axis);
            F inv=1/hi(.031f,1+b.metric*sq(axial));
            F intercept=b.dotAxis;
            if(focalFrame.active()){
                center=center-offset.shift;
                intercept=dot(center,axis);
            }
            F local=(dot(d,center)+b.metric*intercept*axial)*inv;
            F t=focalFrame.active()?focalFrame.plane+(local+offset.extra):local;
            F cone=hi(.00001f,pixel*t);
            V q=d*local-center;
            F z=dot(q,axis);
            F dist=dot(q,q)+b.metric*sq(z)-b.radius*b.radius;
            F width=1.22f*b.radius*cone;
            F clearance=dist-(b.envelope*b.envelope-1.f)*b.radius*b.radius;
            const F entry=t-(b.radius+1.f/b.invLength)*b.envelope;
            auto possible=(clearance<width)&(entry<depth*1.e6f)&~foliage::branchLight.closed(entry);
            if(!any(possible))continue;
            float gain=b.guide<0?0.f:forms[b.guide].gain;
            F coverage=0,walk=0,recession=0;
            V observed(0); F opening=0,scatter=0;
            if(gain<1.f){
                // Integral of the linearly filtered ellipse over the
                // sensor plane. When the footprint exceeds the radius,
                // divide out the missing half of the transfer ramp.
                F disk=b.radius*b.radius*b.fill;
                F analytic=dist+(b.radius*b.radius-disk);
                F excess=hi(0.f,width-disk)/(width+disk);
                coverage=sat(.5f-.5f*analytic/width)*(1.f-sq(excess));
                walk=-.64f*sqrtF(hi(0.f,-analytic)*inv);
            }
            if(b.guide>=0){
                F path=sqrtF(hi(0,-clearance)*inv);
                auto result=CrownForms::trace(forms[b.guide],q,d,axis,path,cone,1.f/b.radius,b.invLength);
                F edge=sat(.5f-.5f*dist/width);
                edge=mix(edge,F(1.f),F(forms[b.guide].detail));
                // Project the same stand of terminal blades as the
                // explicit layer. Retire a common footprint only once.
                F surface=result.opacity*edge;
                recession=(path-result.offset)*b.recession;
                coverage=surface*gain+coverage*(1.f-gain);
                walk=result.offset*gain+walk*(1.f-gain);
                observed=result.normal;
                opening=result.open;
                scatter=result.scatter;
            }
            t=t+walk;
            possible=possible&(t<depth*1.e6f)&(coverage>0.f)&~foliage::branchLight.closed(t);
            if(!any(possible))continue;
            F alpha=mask(Sprays::share(coverage,b.share)*b.weight,possible);
            V normal=axis*b.pole,leaf(b.green);
            F open=b.opening;
            if(b.guide>=0){
                auto& form=forms[b.guide];
                normal=mix(normal,observed,F(gain));
                leaf=mix(leaf,V(form.tint)+V(form.slope)*scatter,F(gain));
                open=mix(open,opening,F(gain));

            }
            V point=q+d*walk;
            F exposure=lo(1.f,open*b.white.at(point));
            const metropolis::LampWanted lampsFor_(alpha>0.f,9);V power=foliage::flux.shade<4>(leaf,normal,-d,d*t,open,.49f,exposure);
            if(foliage::flux.skyAtCrown().warm){
                V part=foliage::flux.sample.second;
                F change=lo(b.warm.at(point),1.f/hi(.00001f,open))-1.f;
                power=power+part*change;
                foliage::flux.sample.second=part+part*change;
            }
            if(foliage::branchLight.active){
                foliage::branchLight.lay(power,alpha,t,sel(alpha>.47f,lo(depth,(t+recession)*1.e-6f),depth),depth);
                continue;
            }
            color=foliage::flux.composite(color,power,alpha,t);
            // A forming crown voxel includes the explicit near shoots.
            // Retain the back of that same optical column while both
            // samplers contribute. Pull the test toward the extinction
            // front once its individual branches have retired.
            depth=sel(alpha>.47f,lo(depth,(t+recession)*1.e-6f),depth);
        }
    }
};
TreeRange stands;
// put-life.py
