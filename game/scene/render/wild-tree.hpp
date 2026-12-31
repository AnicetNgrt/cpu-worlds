#pragma once
// One wild tree of Pelagos: does this seed grow, where does it stand, how high, how thick and of what kind. In peri::geo, included by terrain.hpp.
// The picture plants its woods with it (stands.hpp) and the server its trunks (land/land-node.cpp), so what is seen is what stops a body.
namespace wild {
struct Dice {
    uint32_t h;
    float operator()(){h=mixBits(h+2992727u);return float(h>>8)*(1.f/16777216.f);}
};
inline float smooth1(float x){x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);}
inline Vec cross3(Vec a,Vec b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline Vec unit(Vec a){const float t=1.f/std::sqrt(a.x*a.x+a.y*a.y+a.z*a.z);return {a.x*t,a.y*t,a.z*t};}
inline constexpr double R=planets[0][0]*1.e6;
// Eight of the 48 habits of the fan trees are palms, once the world has islands or warm coasts.
inline bool palmHabit(int form,uint32_t slot){return form==2&&slot>=40u&&(isles::on()||warmcoast::on());}
inline bool turnover(){return cover::active.roots&&regrowth::active();}
inline float collar(const double* dir){return smooth1((biosphere::active.treeEnd-std::abs(float(biosphere::latitude(dir[0],dir[1],dir[2]))))/biosphere::active.treeSpan);}
// The years since a tree found room, from 0 to 1, evenly spread over a whole wood. Giants fall one by one and leave gaps some
// tens of metres wide. Storm, fire and slides clear hundreds of metres at once, now and then a kilometre and more. What comes up
// together is of one age. A cleared piece is made of whole gaps, so its edge is as ragged as they are. Few trees outlive such a day,
// more of them stand where only a neighbour fell. Places are metres on the face that carries the tile.
struct Ages {
    static constexpr double gap=52.;
    static constexpr int n=5;      // the gaps round a square of 98 m
    struct Seed {double a,b;float age;bool cleared;};
    Seed seeds[n*n];int i0,j0;uint32_t face;
    struct Spot {double a,b;uint32_t key;};
    Spot spot(double size,int i,int j,uint32_t salt)const{
        uint32_t state=mixBits(uint32_t(i)*uint32_t(pitchX)+uint32_t(j)*uint32_t(pitchY)+face+groveSalt+salt);
        Spot s;s.key=mixBits(state^0x2c9277b5u);
        state=mixBits(state+2992727u);s.a=(i+(state>>8)*(1./16777216.))*size;
        state=mixBits(state+2992727u);s.b=(j+(state>>8)*(1./16777216.))*size;
        return s;
    }
    struct Around {double size;uint32_t salt;int i=1<<30,j=0;Spot spots[9];};      // the nine that can be nearest, kept while the square stays the same
    uint32_t event(double a,double b,Around& near)const{
        const int i=int(std::floor(a/near.size)),j=int(std::floor(b/near.size));double best=1.e18;uint32_t found=0;
        if(near.i!=i||near.j!=j){near.i=i;near.j=j;for(int k=0;k<9;k++)near.spots[k]=spot(near.size,i+k%3-1,j+k/3-1,near.salt);}
        for(const Spot& s:near.spots){const double d=(s.a-a)*(s.a-a)+(s.b-b)*(s.b-b);if(d<best){best=d;found=s.key;}}
        return found;
    }
    Ages(int axis,int side,double a,double b):i0(int(std::floor(a/gap))-n/2),j0(int(std::floor(b/gap))-n/2),face(uint32_t(axis*2+(side>0))*uint32_t(pitchZ)){
        Around storm{1350.,0x2f90d6b3u},slide{310.,0x71b52c9du};
        for(int y=0;y<n;y++)for(int x=0;x<n;x++){
            const Spot s=spot(gap,i0+x,j0+y,0x5d1c03a7u);uint32_t key=s.key;bool cleared=false;
            if(const uint32_t wide=event(s.a,s.b,storm);(wide&255u)<26u){key=wide;cleared=true;}
            else if(const uint32_t some=event(s.a,s.b,slide);(some&255u)<38u){key=some;cleared=true;}
            seeds[y*n+x]={s.a,s.b,float(key>>8)*(1.f/16777216.f),cleared};
        }
    }
    // lot: chance of this tree. alone: its age if it came up by itself.
    float at(double a,double b,float lot,float alone)const{
        if(lot>.88f)return alone;
        const int i=std::clamp(int(std::floor(a/gap))-i0,1,n-2),j=std::clamp(int(std::floor(b/gap))-j0,1,n-2);
        double best=1.e18;const Seed* found=seeds;
        for(int y=j-1;y<=j+1;y++)for(int x=i-1;x<=i+1;x++){
            const Seed& s=seeds[y*n+x];const double d=(s.a-a)*(s.a-a)+(s.b-b)*(s.b-b);
            if(d<best){best=d;found=&s;}
        }
        return !found->cleared&&lot>.66f?alone:found->age;
    }
};
// face: the axis of the cube that is longest here. Both sides of a tile's edge know the same gaps, so the pieces can be kept.
inline float ageAt(const double* dir,float lot,float alone){
    const double x=std::abs(dir[0]),y=std::abs(dir[1]),z=std::abs(dir[2]);
    const int axis=x>y?(x>z?0:2):(y>z?1:2),side=dir[axis]<0.?-1:1;const double a=dir[(axis+1)%3]*R,b=dir[(axis+2)%3]*R;
    const int i=int(std::floor(a/98.)),j=int(std::floor(b/98.));
    struct Slot {int axis=-1,side=0,i=0,j=0;std::optional<Ages> ages;};
    static thread_local Slot slots[16];Slot& s=slots[(unsigned(i)*5u+unsigned(j)*3u+unsigned(axis))&15u];
    if(s.axis!=axis||s.side!=side||s.i!=i||s.j!=j){s.ages.emplace(axis,side,(i+.5)*98.,(j+.5)*98.);s.axis=axis;s.side=side;s.i=i;s.j=j;}
    return s.ages->at(a,b,lot,alone);
}
struct Seed {
    double dir[3],opening,occupancy;float acceptance;uint32_t key;Dice dice;
    int grid[3];bool connected;      // connected: rivers may feed it
};
struct Tree {
    double elevation=0.,lift=0.;float known=0.f,rise=0.f,type=0.f,age=0.f,height=0.f,girth=0.f,press=0.f,seed=0.f,hue=0.f,bowed=0.f,exposure=0.f,damage=0.f;
    bool palm=false,pale=false,pine=false,fan=false;int canyon=0;uint8_t lean=255;uint32_t branchKey=0;Dice dice{0};
    alluvial::Site<double> ward{};ecology::Pools<double> parent{};succession::Site state{};succession::Phenotype traits{};volcano::Tree slope{};
};
// site: scratch, afterwards the ground at the root. taken(height): is the ground cleared by an old town? bulk: roots that were solved together.
template<class Taken> inline bool grows(Tree& out,const Seed& q,Frame& site,Taken&& taken,const nursery::Roots* bulk=nullptr,int lane=0){
    const double* dir=q.dir;const double opening=q.opening;double occupancy=q.occupancy;const float acceptance=q.acceptance;const uint32_t tree=q.key;Dice dice=q.dice;
    const double ceiling=turnover()?regrowth::ceiling:1.;
    out.known=-1.f;const auto known=[&]{if(out.known<0.f)out.known=landplants::inside(dir);return out.known;};      // asked only for seeds that it can decide
    if(dunes::enabled()){const double dry=dunes::barren(dir[0],dir[1],dir[2]),wet=.03+.97*double(dunes::chance(tree));if(dry*1.03>wet&&dry*(1.-known())*1.03>wet)return false;}
    site.init<true>(0,dir[0],dir[1],dir[2],bulk,lane);
    // The upper habitat factor is zero at 10390 m. Above
    // 10220 m even saturated banks provide no recruitment.
    const double soil=site.scalarHeight*1.e6;
    if((soil>=10390.||(soil>=10220.&&acceptance>occupancy*ceiling))&&known()<=0.f)return false;
    float isle[3]{};const bool ocean=biosphere::islandLife&&biosphere::islandLife(dir[0],dir[1],dir[2],isle)&&isle[1]>.5f;
    if(ocean?!(isle[0]>0.f):site.riverWet>.15f)return false;
    if(site.desert.q&&site.desert.rise>.02f&&site.riverWet<.15f&&site.riverCover<.5f)return false;
    const Vec toEast=unit(cross3(std::abs(site.up.y)>.96f?Vec{1,0,0}:Vec{0,1,0},site.up)),toNorth=cross3(site.up,toEast);float climb[2]{};
    const auto survey=[&](float reach,auto&& level,float here){for(int k=0;k<2;++k){const Vec& w=k?toNorth:toEast;double a=dir[0]+w.x*double(reach)/R,b=dir[1]+w.y*double(reach)/R,c=dir[2]+w.z*double(reach)/R;const double l=1./std::sqrt(a*a+b*b+c*c);
        climb[k]=(level(a*l,b*l,c*l)-here)/reach;}};
    if(ocean)survey(12.f,[](double a,double b,double c){float q[3];biosphere::islandLife(a,b,c,q);return q[2];},isle[2]);
    auto& ward=out.ward;
    float rooted=ocean?smooth1((1.30f-std::sqrt(climb[0]*climb[0]+climb[1]*climb[1]))/.55f):alluvial::rooting(site);
    rooted*=::peri::geo::newland::stand(site,dir);
    if(q.connected&&!ocean){
        auto supply=alluvial::at(site);
        alluvial::substrate(supply,double(rooted),site.scalarHeight*1.e6);
        if(supply.change()>0.){
            auto guilds=ecology::region(dir[0]*R,dir[1]*R,dir[2]*R);
            ward=alluvial::establish(guilds,supply);
            float collar=smooth1((biosphere::active.treeEnd-std::abs(float(biosphere::latitude(dir[0],dir[1],dir[2]))))/biosphere::active.treeSpan);
            occupancy=cover::alluvialChance(dir,opening,ward.available,ward.loss)*collar;
        }
    }
    if(acceptance>occupancy*ceiling)return false;
    const double elevation=out.elevation=site.scalarHeight*1.e6;
    const double lift=out.lift=ocean?17.*isle[0]:0.;
    float habitat=community::landward(site.strand,float(elevation-7790.),float(lift),site.coast)*(known()+(1.f-known())*smooth1(float((10390.-elevation)/923.)));
    const double probability=occupancy*habitat*rooted;
    if(!(probability>0.)||acceptance>probability*ceiling)return false;
    if(taken(elevation))return false;
    if(volcano::closed(0,R,dir)||civ::growth().occupied(dir,R+elevation,.9,12.))return false;
    const auto slope_=out.slope=volcano::tree(0,R,dir);
    if(slope_.vigour<1.f&&float(mixBits(tree^0x3a91c6d5u)>>8)*(1.f/16777216.f)>.22f+.78f*slope_.vigour)return false;
    // Occupancy admits a seed. Test its individual space
    // requirement with the same rank as the root solver.
    auto& parent=out.parent;auto& state=out.state;
    state=succession::settle(dir[0]*R,dir[1]*R,dir[2]*R,opening,
                              ward.change()>0.?&ward:nullptr,&parent);
    float roll=dice(),age=dice();
    age=ageAt(dir,float(mixBits(tree^0x4be98134u)>>8)*(1.f/16777216.f),age);
    regrowth::Event<float> turn{};
    if(turnover()&&!ocean){
        float warmth=0.f;turn=regrowth::sample(site,float(state.dry),float(ward.available),&warmth);
        // The slope that faces the sun is warm and dry and carries trees that love light, the slope that faces the pole
        // stays cool and moist and carries needles. Trees that love light also come first where a wood was cleared.
        warmth=std::clamp(warmth,-.6f,.6f);
        state.dry=std::clamp(state.dry+.30*warmth,0.,1.);state.soil=std::clamp(state.soil-.22*warmth,0.,1.);
        state.pine*=std::exp(-1.7f*warmth);state.broad*=std::exp(-.4f*warmth);state.pioneer*=std::exp(1.5f*warmth)*(.6f+.8f*(1.f-age));
    }
    const auto traits=out.traits=succession::grow(state,biosphere::latitude(dir[0],dir[1],dir[2]),elevation,roll,age);
    // Young trees stand close, and most of them die as the others grow.
    double survival=traits.survival*crownPopulation::stems(age);
    if(turnover()&&!ocean){
        // Fold opening loss into the same occupied area after
        // competition. The original seed and age remain fixed.
        float collar=smooth1((biosphere::active.treeEnd-std::abs(float(biosphere::latitude(dir[0],dir[1],dir[2]))))/biosphere::active.treeSpan);
        double occupied=occupancy*survival/(.858*collar);
        out.exposure=turn.exposure;out.damage=turn.damage;
        survival*=regrowth::ratio(occupied,double(turn.share),double(turn.gap));
    }
    if(acceptance>probability*survival)return false;
    float type=traits.type;
    // Palms hold the edge of the beach and the sand islets; higher up only a few stand among the other trees.
    const auto draw=[&](uint32_t salt){return float(mixBits(tree^salt)>>8)*(1.f/16777216.f);};
    const float rise=out.rise=lift>0.?isle[2]:float(elevation-7790.);const double lat=biosphere::latitude(dir[0],dir[1],dir[2]);const float reach=ocean&&biosphere::islandCool?0.f:lift>0.?1.f:warmcoast::on()&&rise<14.f?warmcoast::share(lat*lat):0.f;
    const bool palm=out.palm=reach>0.f&&draw(0x51ed270bu)<reach*(lift>0.&&rise<3.6f?1.f:rise<7.f?.93f:std::max(lift>0.?.05f:0.f,.93f-.13f*(rise-7.f)));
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
    const int canyonTree=out.canyon=::peri::geo::canyonstrata::kind(site,dir,tree);
    if(canyonTree)type=canyonTree==6?.9f:.5f;
    else if(!pale)type=::peri::geo::newland::settled(type,dir,tree);
    if(canyonTree)pale=false;
    // In a rainforest one tree in twenty-five rises over the closed roof and spreads a flat dome there.
    const bool giant=!palm&&!pale&&!canyonTree&&type>=.266f&&draw(0x29b6f0a1u)<.045f*float(parent.humid/std::max(.05,parent.tree()));
    if(giant){type=.9f;age=std::max(age,.86f);}
    float height=crownPopulation::tall(age)*(.769f+.431f*float(state.amount))*(.78f+.46f*dice())*traits.stature;
    float girth=height*(.01f+.016f*dice())*traits.stout;
    // A crown fills the light it gets: in a close stand it is drawn up tall and narrow, alone it stays low and grows wide.
    // The two sides balance at the mean tree of a wood, so the ground under crowns stays the same.
    const float press=out.press=float(opening)-.62f;
    height*=std::exp(.36f*press);
    height=giant?std::min(GIANT,1.30f*height):std::min(TALLEST,height);
    if(palm){       // its own seed among those that give the habit of a palm and a lean to the open light, down the beach
        if(!ocean)survey(20.f,[](double a,double b,double c){Frame q;q.init<true>(0,a,b,c);return float(q.scalarHeight*1.e6-7790.);},float(elevation-7790.));
        const float fall=std::sqrt(climb[0]*climb[0]+climb[1]*climb[1]);
        for(int k=0;k<600;++k){
            Dice t{mixBits(tree+0x9e3779b9u*uint32_t(k+1))};const uint32_t key=t.h;const float turn=t()*6.283185307f;t();t();t();
            if(!palmHabit(2,t.h%48u))continue;
            if(k<500&&fall>.004f&&-(std::cos(turn)*climb[0]+std::sin(turn)*climb[1])<.75f*fall)continue;
            dice=Dice{key};break;
        }
    }
    out.branchKey=dice.h;
    out.seed=dice();
    dice(); // bark
    out.hue=.45f*dice()+.55f*(1.f-age);       // young leaves are light, an old roof is dark
    if(pale){
        // One in four is a young tree, thin and low.
        const float draw=float(mixBits(tree^0x61c0a7f3u)>>8)*(1.f/16777216.f);
        const float grown=draw<.26f?.22f+1.9f*draw:1.f;
        height*=BIRCH*grown;girth*=.74f*(grown<1.f?.55f+.45f*grown:1.f);
    }
    if(slope_.vigour<1.f){const float small=.34f+.66f*slope_.vigour;height*=small;girth*=.30f+.70f*small;}      // thicker for their height than a young tree
    if(palm&&lift>0.&&draw(0x64c1b7e3u)<.30f)return false;      // room between the stems
    if(palm){height=lift>0.?7.5f+6.5f*draw(0x3b0f61c5u):6.f+8.5f*draw(0x3b0f61c5u);girth=height*(.0105f+.003f*draw(0x7d11a90fu));}
    out.pine=type<.266f;out.fan=type>.81f;
    const int permit=alluvial::mappedSupport(site)?
        standSpace::permit(q.grid[0],q.grid[1],q.grid[2],out.pine,height,girth):255;
    if(permit<0)return false;
    out.lean=uint8_t(permit);
    out.bowed=palm?.7f+2.3f*draw(0x19c3d44du)+(lift>0.?1.2f*(1.f-smooth1((rise-.8f)*.5f)):0.f):0.f;
    out.type=type;out.age=age;out.height=height;out.girth=girth;out.pale=pale;out.dice=dice;
    return true;
}
} // namespace wild
