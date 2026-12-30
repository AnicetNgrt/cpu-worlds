// A colony's coordinates describe its home range. Actual nest anchors
// come from the same world tree cells and river surface as the pilots.
// The roots are immutable, so the survey and colony are shared by all
// views, independent of which camera first crossed the estuary.
struct RoostSite {
    rookery::Site site{};
    struct Place {rookery::Roost perch;float cost;int slot;};
    struct Bed {float y,bed;bool dry;};
    Bed surface(float x,float z)const{
        auto p=site.world({x,0,z});
        Frame f;
        f.init(0,(site.origin[0]+p.x)*1.e-6,(site.origin[1]+p.y)*1.e-6,(site.origin[2]+p.z)*1.e-6);
        return {-f.clearance,std::min(0.f,f.bedOffset)-f.clearance,f.riverWet<.08f&&f.scalarHeight*1.e6>7791.};
    }
    bool separate(rookery::P p,int mask,int slot)const{
        for(int i=0;i<rookery::brood;i++)if(mask&(1<<i)){
            auto d=p-site.bough[i].nest;
            if(d.x*d.x+d.z*d.z<4.2f*4.2f)return false;
            // Delayed departures rotate the occupied sector. Two
            // well separated perches can otherwise feed one approach.
            auto bearing=[&](rookery::P q){return std::atan2(q.z/site.rz,q.x/site.rx);};
            float omega=3.f*rookery::tau*site.hand/(site.seconds-2.65f);
            float delta=bearing(p)-bearing(site.bough[i].nest)-.95f*omega*(slot-i);
            if(std::cos(delta)>.91f)return false;
        }
        return true;
    }
    // Prefer a dry ledge for all three feet of a low brush nest.
    rookery::Roost ledge(rookery::P old,int mask,int slot)const{
        // If a flooded map has no bare ledge in reach, retain a
        // bed-rooted cane tripod. No zero-coordinate nest may escape.
        auto tripod=[&](float x,float z,Bed base,Bed a,Bed b){
            float y=std::max({a.y,b.y,base.y})+2.42f;
            return rookery::Roost{{x,base.bed-.19f,z},{x,y,z},0.f,0.f,
                                  {{x-.34f,a.bed-.19f,z+.14f},{x+.22f,b.bed-.19f,z+.37f}}};
        };
        auto out=tripod(old.x,old.z,surface(old.x,old.z),surface(old.x-.34f,old.z+.14f),
                        surface(old.x+.22f,old.z+.37f));
        float best=1.e7f;
        for(int ring=0;ring<=24&&best>1.e6f;ring++){
            for(int j=0;j<=ring*5;j++){
                float angle=j*2.39996323f;
                float x=old.x+1.63f*ring*std::cos(angle),z=old.z+1.63f*ring*std::sin(angle);
                if(!separate({x,0,z},mask,slot))continue;
                Bed base=surface(x,z);
                if(!base.dry)continue;
                Bed a=surface(x-.34f,z+.14f),b=surface(x+.22f,z+.37f);
                if(!a.dry||!b.dry)continue;
                float cost=std::abs(a.y-base.y)+std::abs(b.y-base.y);
                if(cost>best)continue;
                best=cost;
                out=tripod(x,z,base,a,b);
            }
        }
        return out;
    }
    void survey(const rookery::Site& home){
        site=home;
        int axis=0;
        const double* e=site.origin;
        for(int k=1;k<3;k++)if(std::abs(e[k])>std::abs(e[axis]))axis=k;
        const double k=planets[0][0]*1.e6/(TreeRange::width*std::sqrt(e[0]*e[0]+e[1]*e[1]+e[2]*e[2]));
        int x=int(std::floor(e[(axis+1)%3]*k)),y=int(std::floor(e[(axis+2)%3]*k));
        std::vector<Place> seats;
        for(int j=y-1;j<=y+1;j++)for(int i=x-1;i<=x+1;i++){
            auto tile=TreeRange::local(axis,e[axis]<0?-1:1,i,j,unit({-.82f,.34f,-.085f}));
            for(size_t n=0;n<tile->trees.size();n++){
                const auto& q=tile->trees[n];
                auto p=tile->positions[n].at;
                Vec base{float(p[0]-e[0]),float(p[1]-e[1]),float(p[2]-e[2])};
                float phase=q.seed*6.283185307f;
                Vec east=unit(cross3(std::abs(q.up.y)>.96f?Vec{1,0,0}:Vec{0,1,0},q.up));
                Vec tip=step(step(base,q.up,.922f*q.height),q.bend,(q.pine?.013f:.109f)*q.height*(q.lean/255.f));
                tip=step(tip,east,float(q.height*(.001+.0047*std::sin(double(phase)))));
                rookery::P stem{dot3(tip,wingVec(site.across)),dot3(tip,wingVec(site.up)),dot3(tip,wingVec(site.along))};
                float radius=stem.x*stem.x/(site.rx*site.rx)+stem.z*stem.z/(site.rz*site.rz);
                // The wind-displaced cruise ring crosses tree crowns,
                // including slender stems unsuitable for a nest. Keep
                // the pilot's maximum sink, heave and primary feathers
                // above the upper branch on that section of the ring.
                if(radius>.31f&&radius<2.10f){
                    float cosine=stem.x/(site.rx*std::sqrt(radius));
                    float sink=std::abs(site.descent)*(site.descent<0?1.f-cosine*cosine:.5f+.5f*cosine);
                    float high=stem.y+.11f*q.height+5.25f;
                    float lift=high-site.slope*stem.z-site.crossSlope*stem.x+sink;
                    float sine=stem.z/(site.rz*std::sqrt(radius));
                    for(int i=0;i<site.knots;i++){
                        float a=rookery::tau*i/site.knots;
                        float ahead=cosine*std::cos(a)+sine*std::sin(a);
                        // Smoothly climb before the trees and glide
                        // down to the lee side past the upper foliage.
                        site.crown[i]=std::max(site.crown[i],lift-16.f*(1.f-ahead));
                    }
                }
                if(q.height<5.f||q.girth<.086f||radius<.27f||radius>4.1f)continue;
                for(int m=0;m<rookery::brood;m++){
                    auto prior=home.bough[m].stem;
                    auto d=prior-stem;
                    float cost=d.x*d.x+d.z*d.z+.17f*d.y*d.y;
                    if(cost>26.f*26.f)continue;
                    float h=std::max(1.95f,.184f*q.height+.61f);
                    rookery::P nest=stem+rookery::sky*h;
                    rookery::Roost seat{};
                    seat.stem=stem;seat.nest=nest;seat.aridity=q.aridity;
                    seat.cross=.0047f*q.height*std::cos(phase);
                    seat.sway=.0047f*q.height*std::sin(phase);
                    seats.push_back(Place{seat,cost,m});
                }
            }
        }
        std::stable_sort(seats.begin(),seats.end(),[](const auto& a,const auto& b){return a.cost<b.cost;});
        int mask=0;
        for(const auto& option:seats)if(!(mask&(1<<option.slot))&&separate(option.perch.nest,mask,option.slot)){
            site.bough[option.slot]=option.perch;
            mask|=1<<option.slot;
        }
        for(int m=0;m<rookery::brood;m++)if(!(mask&(1<<m))){
            auto& seat=site.bough[m];
            seat=ledge(home.bough[m].stem,mask,m);
            auto p=site.world(seat.stem);
            Frame ground;
            ground.init(0,(site.origin[0]+p.x)*1.e-6,(site.origin[1]+p.y)*1.e-6,(site.origin[2]+p.z)*1.e-6);
            float dry=climate::annual().drought(ground.up);
            if(ecology::ready()){
                auto cell=ecology::region(ground.up.x,ground.up.y,ground.up.z);
                dry=biosphere::seasonal()?float(ecology::drought(cell)):.329f*dry+.671f*float(ecology::drought(cell));
            }
            float marsh=ground.riverCover*smooth1((14.f-ground.riverMargin)*.0833f);
            seat.aridity=dry*waterStress(ground,marsh);
            mask|=1<<m;
        }
        // Survey the flight corridor in the same tangent chart. The
        // existing pilot flies a banked ellipse, with an explicit energy
        // trade on its descent. Preserve that descent over higher banks.
        for(int j=0;j<52;j++){
            float a=rookery::tau*j/52.f;
            for(float r:{.8f,1.f,1.23f}){
                float x=site.rx*r*std::cos(a),z=site.rz*r*std::sin(a);
                float sink=std::abs(site.descent)*(site.descent<0?std::sin(a)*std::sin(a):.5f+.5f*std::cos(a));
                float need=surface(x,z).y-site.slope*z-site.crossSlope*x+sink+4.72f;
                site.clearance=std::max(site.clearance,need);
            }
        }
        for(auto& h:site.crown)h=std::max(0.f,h-site.clearance);
    }
};
static const rookery::Site& occupiedSite(int id){
    struct Record {std::once_flag done;RoostSite bank;};
    static Record sites[std::size(rookery::sites)];
    auto& local=sites[id];
    std::call_once(local.done,[&](){local.bank.survey(rookery::sites[id]);});
    return local.bank.site;
}
