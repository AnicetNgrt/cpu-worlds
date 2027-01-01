#pragma once
#include "city-census.hpp"
#include "civ-old.hpp"
#include "habitat-watch.hpp"

namespace peri::metropolis::conurbation {
// Orthographic areas in m² and lamp exitance in linear RGB times m².
// A projected view can combine these values before evaluating its two
// stars, work shifts and photocells. The near pages use the same clock.
struct Power {
    float area=0,roof=0,wall=0,r=0,g=0,b=0,home=0,job=0,shop=0,lamp=0;
    void add(const Power& p,float w=1){
        area+=p.area*w;roof+=p.roof*w;wall+=p.wall*w;
        r+=p.r*w;g+=p.g*w;b+=p.b*w;
        home+=p.home*w;job+=p.job*w;shop+=p.shop*w;lamp+=p.lamp*w;
    }
    // Linear coefficients corresponding to the mineral finishes in
    // Glaze. Keep this small palette independent of the lighting shader,
    // which itself includes the planetary atlas for secondary rays.
    static Pt finish(int m){
        switch(m){
        case brick:return {.349,.082,.023};
        case gunmetal:return {.038,.049,.062};
        case enameled:return {.841,.863,.852};
        case bronze:return {.572,.251,.061};
        case rust:return {.412,.106,.031};
        case iron:return {.107,.138,.161};
        case basalt:return {.009,.013,.018};
        case patina:return {.018,.149,.122};
        case obsidian:return {.002,.003,.006};
        case tiles:return {.679,.646,.598};
        default:return {.539,.546,.530};
        }
    }
    template<class Section>
    static auto tint(const Section& s,const architecture::Builder&,int)
        ->decltype(s.shell,s.clay,s.shade,s.trim,Pt{}){
        return finish(s.shell)*.53+finish(s.clay)*.18+finish(s.shade)*.19+finish(s.trim)*.10;
    }
    template<class Section> static Pt tint(const Section&,const architecture::Builder& q,long){
        return finish(q.skin.stone)*.53+finish(q.skin.rind)*.18+
               finish(q.skin.inset)*.19+finish(q.skin.lining)*.10;
    }
    void lease(const Parcel& lot){
        yard::Kit empty;
        architecture::Builder builder(empty,lot);
        architecture::BlockPlan section(builder);
        auto paint=tint(section,builder,0);
        // Occupied projection from stratified elevations of the section
        // generator. Preserve each parcel's own coating and clearances.
        const double a=.873*lot.width*lot.depth;
        const double width=lot.width,depth=lot.depth;
        const double side=(2.-double(bool(lot.join&1))-double(bool(lot.join&2)))*depth;
        // A joined wall has no outward aperture. Opposite windows lose
        // sky as the street canyon deepens. The remaining light enters
        // the road and neighbouring walls and returns as diffuse spill.
        const double veil=1./(1.+.38*lot.height/(16.+.22*width));
        const double face=(1.485*width+.71*side)*lot.height;
        const double glazing=(.756*.36*width+.73*.47*width+.71*.32*side)*lot.height;
        // A lit pane includes its blind, frame, interior mask, supplier
        // temperature and lamp duty. The shift itself remains dynamic.
        float windows=float(.112*lot.occupancy*glazing*(.35+.65*veil));
        if(lot.family==1)home+=windows;
        else if(lot.family==2||lot.family==3)shop+=windows;
        else if(!lot.family||lot.family==7){
            home+=.34f*windows;job+=.44f*windows;shop+=.22f*windows;
        }else job+=windows;
        wall+=float(face);
        roof+=float(a);
        r+=float(a*paint.x);g+=float(a*paint.y);b+=float(a*paint.z);
    }
    static int fixtures(double x){return std::max(2,int((x-13.)/17.));}
    static Power block(const Block& d,int body){
        Power q;
        q.area=float(d.x*d.z*4.-87.);
        // The cap on each standard hides the upper face. Above the
        // street the source is the road's return and the two shop rows.
        q.lamp=float(fixtures(d.x)*4*1.08+.31*(d.x+d.z));
        d.parcels(body,0.,[&](const Parcel& lot){q.lease(lot);});
        return q;
    }
    static Power link(double length){
        Power q;
        q.area=float(11.6*length);
        q.lamp=float(.34*length);
        return q;
    }
    double aperture(double cosine)const{
        double sine=std::sqrt(std::max(0.,1.-cosine*cosine));
        double canyon=wall/(area+.000001);
        return (.226+1.31*sine)/(.94+.18*canyon*sine/(.36+cosine));
    }
    static Pt spectrum(const Watch& w,double home,double job,double shop,double lamp){
        double roadway=lamp*w.night;
        double amber=w.twilight*(.89*home*w.homes+.343*job*w.work+.625*shop*w.shops)+.48*roadway;
        double cool=w.twilight*(.11*home*w.homes+.657*job*w.work+.375*shop*w.shops)+.52*roadway;
        return {amber+.712*cool,.594*amber+.881*cool,.296*amber+cool};
    }
    Pt luminous(const Watch& w,double cosine)const{
        double angle=(policy()&8)?cosine:.72;
        double view=aperture(angle);
        return spectrum(w,view*home,view*job,view*shop,lamp*(.36+.64*angle));
    }
    Pt reflect(double cosine)const{
        // Blend roof and paving with the side elevation seen at grazing
        // angles. Account for the visible fraction of glazed wall.
        double share=fraction(.33*wall*std::sqrt(std::max(0.,1.-cosine*cosine))/(area+.0001));
        double road=std::max(0.f,area-roof);
        Pt roofLight=Pt{r,g,b}*.537+Pt{.042,.059,.069}*roof;
        return (roofLight+Pt{.134,.136,.142}*road)*(1.-share)+Pt{.119,.133,.146}*(share*area);
    }
};

// Keep the right-of-way with its light budget. The rendering and
// collision tests use the same centimetre centre, clearance envelope
// and signed 15-bit direction cosines. Only Pelagos has native forests.
struct RightOfWay {
    int32_t x,z;
    int16_t east,south;
    uint16_t width,depth;
    RightOfWay(Point p,Point axis,double a,double b):
        x(int32_t(std::lround(100.*p.x))),z(int32_t(std::lround(100.*p.z))),
        east(int16_t(std::lround(32767.*axis.x))),south(int16_t(std::lround(32767.*axis.z))),
        width(uint16_t(std::ceil((a+8.75)*100.))),depth(uint16_t(std::ceil((b+8.75)*100.))){}
    bool contains(Point p)const{
        double u=std::floor(100.*p.x+.5)-x,v=std::floor(100.*p.z+.5)-z;
        return std::abs(u*east+v*south)<=32767.*width&&
               std::abs(v*east-u*south)<=32767.*depth;
    }
};
struct Sheet {
    Point p;
    double x,z;
    Power flux;
};

// Each parent owns a sum of the same constructed blocks as its children.
// Preserve the footprint integral at all levels. The transition parameter
// depends only on the filter width, never on a bin or a crop boundary.
struct Tree {
    struct Node {Sheet sheet;unsigned right=0,source=0;};
    std::vector<Node> nodes;
    std::vector<RightOfWay> plots;
    double extent=0;
    bool occupied(Point p,unsigned id=0)const{
        auto& n=nodes[id];
        auto d=p-n.sheet.p;
        // A turned rectangle extends up to sqrt(2) times the crown
        // allowance beyond the unpadded daylight footprint.
        if(std::abs(d.x)>n.sheet.x+13.||std::abs(d.z)>n.sheet.z+13.)return false;
        if(n.right)return occupied(p,id+1)||occupied(p,n.right);
        return !plots.empty()&&plots[n.source].contains(p);
    }
    unsigned split(std::vector<Node>& list,unsigned lo,unsigned hi){
        unsigned here=unsigned(nodes.size());nodes.push_back({});
        if(hi-lo==1){
            auto& n=nodes[here];
            n=list[lo];return here;
        }
        Point a{1.e9,1.e9},b{-1.e9,-1.e9};
        for(unsigned j=lo;j<hi;++j){
            auto& s=list[j].sheet;
            a.x=std::min(a.x,s.p.x-s.x);a.z=std::min(a.z,s.p.z-s.z);
            b.x=std::max(b.x,s.p.x+s.x);b.z=std::max(b.z,s.p.z+s.z);
        }
        bool x=b.x-a.x>b.z-a.z;
        unsigned mid=(lo+hi)/2;
        std::nth_element(list.begin()+lo,list.begin()+mid,list.begin()+hi,[&](auto& a,auto& b){
            auto& p=a.sheet;auto& q=b.sheet;
            return x?(p.p.x==q.p.x?p.p.z<q.p.z:p.p.x<q.p.x):
                     (p.p.z==q.p.z?p.p.x<q.p.x:p.p.z<q.p.z);
        });
        auto l=split(list,lo,mid);
        auto r=split(list,mid,hi);
        auto& n=nodes[here];n.right=r;
        n.sheet={ (a+b)*.5, (b.x-a.x)*.5, (b.z-a.z)*.5, nodes[l].sheet.flux };
        n.sheet.flux.add(nodes[r].sheet.flux);
        return here;
    }
    void build(const Plan& g,int body){
        std::vector<Node> list;list.reserve(g.blocks.size()+g.links.size());
        if(!body)plots.reserve(g.blocks.size()+g.links.size());
        for(auto& d:g.blocks){
            auto sum=Power::block(d,body);
            double x=d.radius({1,0}),z=d.radius({0,1});
            list.push_back({{d.p,x,z,sum},0,unsigned(plots.size())});
            if(!body)plots.emplace_back(d.p,d.e,d.x,d.z);
            extent=std::max(extent,d.p.length()+std::hypot(x,z));
        }
        for(const auto& l:g.links){
            auto a=g.blocks[l.from].end(l.start),b=g.blocks[l.to].end(l.end);
            Point delta=b-a;
            double width=delta.length();
            list.push_back({{(a+b)*.5,6.+.5*std::abs(delta.x),6.+.5*std::abs(delta.z),
                             Power::link(width)},0,unsigned(plots.size())});
            if(!body)plots.emplace_back((a+b)*.5,delta*(1./width),.5*width,5.8);
        }
        nodes.reserve(2*list.size());split(list,0,unsigned(list.size()));
        extent=std::max(extent,nodes[0].sheet.p.length()+std::hypot(nodes[0].sheet.x,nodes[0].sheet.z));
    }
    // Integral of a normalized triangular pixel over a uniform strip.
    static double kernel(double x,double half,double width){
        auto cdf=[](double t){
            double f=std::max(0.,1.-std::abs(t));
            return t>0.?1.-.5*f*f:.5*f*f;
        };
        return (cdf((x+half)/width)-cdf((x-half)/width))*(.5/half);
    }
    void point(unsigned id,Point q,double x,double z,double gain,Power& result)const{
        auto& node=nodes[id];auto& d=node.sheet;
        auto at=q-d.p;
        if(std::abs(at.x)>d.x+x||std::abs(at.z)>d.z+z)return;
        if(node.right){
            double t=fraction(std::min(x/d.x,z/d.z)*.43-.88);
            t=t*t*(3.-2.*t);
            if(t<1.){
                point(id+1,q,x,z,gain*(1.-t),result);
                point(node.right,q,x,z,gain*(1.-t),result);
            }
            if(t<=0.)return;
            gain*=t;
        }
        double k=kernel(at.x,d.x,x)*kernel(at.z,d.z,z);
        result.add(d.flux,float(k*gain));
    }
    Power sample(Point p,double x,double z)const{
        Power q;point(0,p,x,z,1.,q);return q;
    }
};

struct Town : Climate {
    Plan street;
    Tree power;
    using Climate::Climate;
    void settle(){street.grow(*this);power.build(street,body);}
};

// A sparse three-dimensional shell index avoids longitude seams and
// polar exceptions. The vectors in a packet may hit unrelated cells.
struct Shell {
    struct Item {unsigned site,next;};
    std::vector<Item> item{{}};
    std::vector<float> lookup;
    struct Scale {int n=0,first=0;float support=0.;};
    Scale layer[7];
    static int component(double x,int n){return std::clamp(int((1.+x)*(.5*n)),0,n-1);}
    static int index(Pt v,int n){
        return component(v.x,n)+n*(component(v.y,n)+n*component(v.z,n));
    }
    void build(const std::vector<Town>& list,double radius){
        int l=0;
        for(int n=64;n;n/=2){
            int offset=int(lookup.size());
            double pitch=2.*radius/n;
            layer[l++]={n,offset,float(.173*pitch)};
            lookup.resize(offset+n*n*n);
            for(unsigned k=0;k<list.size();++k){
                auto& s=list[k];
                double pad=(.19*pitch+s.power.extent)/radius;
                auto u=s.up;
                for(int z=component(u.z-pad,n);z<=component(u.z+pad,n);z++)
                for(int y=component(u.y-pad,n);y<=component(u.y+pad,n);y++)
                for(int x=component(u.x-pad,n);x<=component(u.x+pad,n);x++){
                    float& first=lookup[offset+x+n*(y+n*z)];
                    item.push_back({k,unsigned(first)});first=float(item.size()-1);
                }
            }
        }
    }
    F cell(V n,const Scale& scale)const{
        // Even a masked sky lane takes part in the gather. Leave the
        // finite bound in the second max operand for invalid directions.
        auto axis=[&](F q){return floorF(lo(float(scale.n-1),hi((q+1.f)*(.5f*scale.n),0.f)));};
        auto at=toI(float(scale.first)+axis(n.x)+float(scale.n)*(axis(n.y)+float(scale.n)*axis(n.z)));
#ifdef __AVX512F__
        return F(_mm512_i32gather_ps(at,lookup.data(),4));
#else
        return F(_mm512_i32gather_ps(lookup.data(),at,4));
#endif
    }
};

// Settle dry benches, basin rims, low water divides and occasional
// offshore works. On Pelagos bracket real land-sea crossings before
// refining the receiving shore. On the other worlds compare elevations
// on opposite sides of the same formation. No list of handpicked ports.
struct Directory {
    int body;
    double radius;
    std::vector<Town> towns;
    Shell shell;
    explicit Directory(int id,Pt reserve,Pt terminal):
        body(id),radius(1.e6*geo::planets[id][0]){
        Draw lottery{0x745833dc21461993ull+0x9e3779b97f4a7c15ull*uint64_t(body)};
        int trials=body==0?1860:body==2?112:body==3?223:302;
        towns.reserve(trials);
        for(int i=0;i<trials;i++){
            double y=lottery.pick(-1.,1.);
            double az=lottery.pick(-plan::tau*.5,plan::tau*.5);
            double c=std::sqrt(1.-y*y);
            Pt a{c*std::cos(az),y,c*std::sin(az)};
            Location spot(id,a);
            auto first=spot.land({0.,0.});
            // Operand order is unspecified. Fix the sequence of the two draws.
            const double range=lottery.pick(12600.,121000.);
            Point probe=plan::direction(lottery.u()*plan::tau)*range;
            auto other=spot.land(probe);
            auto wet=[](Location::Survey q){return q.ground-q.bed>1.3;};
            if(!body){
                if(wet(first)!=wet(other)){
                    Point dry=wet(first)?probe:Point{0.,0.};
                    Point sea=wet(first)?Point{0.,0.}:probe;
                    for(int step=0;step<9;step++){
                        Point mid=(dry+sea)*.5;
                        if(wet(spot.land(mid)))sea=mid;else dry=mid;
                    }
                    a=spot.radial(dry);first=spot.land(dry);
                }else if(wet(first)&&wet(other)){
                    if(lottery.index(32)||first.ground-first.bed>1900.)continue;
                }else if(other.ground<first.ground){
                    a=spot.radial(probe);first=other;
                }
            }else if((other.ground<first.ground)==(lottery.index(4)!=0)){
                a=spot.radial(probe);first=other;
            }
            if((a-reserve).size()*radius<278000.||(a-terminal).size()*radius<278000.)continue;
            bool clear=true;
            for(auto& q:towns){
                auto d=a-q.up;
                if(d.dp(d)*radius*radius<270000.*270000.){clear=false;break;}
            }
            if(!clear)continue;
            towns.emplace_back(id,a,lottery.next(),first);
            if(towns.back().rank<lottery.pick(.0,.32))towns.pop_back();
        }
        // Nearby centres compete for work but share a labour market.
        // Price links by great-circle chord length at the local scale.
        // One origin may orient its export spine toward a trading partner.
        for(auto& a:towns){
            double demand=0.,best=0.;Pt route{};
            double length=id==0?890000.:id==2?530000.:1710000.;
            for(auto& b:towns)if(&a!=&b){
                Pt d=b.up-a.up;
                double r=d.dp(d)*radius*radius/(length*length);
                if(r>12.)continue;
                double pull=b.rank/((1.+r)*(1.+r));
                demand+=pull;
                if(pull>best){best=pull;route=d;}
            }
            a.trade=demand/(.49+demand);
            if(best>0.){
                Point tangent{route.dp(a.east),route.dp(a.south)};
                double factor=.42*a.trade*(1.-a.coast*.74);
                if(tangent.dot(a.bearing)<0.)factor*=-1.;
                Point approach=a.bearing+tangent*(factor/std::max(.0001,tangent.length()));
                a.bearing=approach*(1./approach.length());
            }
            a.settle();
        }
        shell.build(towns,radius);
    }
    const Town* nearest(Pt n)const{
        for(auto& town:towns){
            auto d=n-town.up;
            if(d.dp(d)*radius*radius<131000.*131000.)return &town;
        }
        return nullptr;
    }
    // Shift samples both the full epoch and the compact camera
    // shutter used by Watch. Cache the complete solar mapping so
    // that a rate change cannot alias at just one of these dates.
    struct LightClock {
        ::ephemeris::SolarFrame frame{};
        double epoch=0.;
        bool known=false;
        bool matches(double t)const{
            const auto& q=::ephemeris::solarFrameNow;
            return known&&epoch==t&&frame.anchor==q.anchor&&
                   frame.offset==q.offset&&frame.rate==q.rate;
        }
        void set(double t){epoch=t;frame=::ephemeris::solarFrameNow;known=true;}
    };
    struct Shift {
        const Town* town=nullptr;
        LightClock time;
        double direct=0,amber=0;
        Watch clock;
        void evaluate(const Town& t,double epoch){
            if(town==&t&&time.matches(epoch))return;
            town=&t;time.set(epoch);
            auto at=t.chart();
            Camera cam{};cam.nearBody=t.body;cam.time=float(epoch);
            clock.set(cam,&at,epoch);
            auto sky=::ephemeris::at(t.body,epoch);
            auto angle=[&](auto v){return std::max(0.,v.x*t.up.x+v.y*t.up.y+v.z*t.up.z);};
            direct=sky.mainFlux*angle(sky.key);
            amber=.112*sky.amberFlux*angle(sky.amber);
        }
    };
    void sample(unsigned pointer,Pt n,Pt ray,double footprint,double epoch,Pt& light,double& area)const{
        static thread_local std::array<Shift,32> known;
        double cosine=std::clamp(std::abs(ray.dp(n)),.22,1.);
        for(unsigned j=pointer;j;j=shell.item[j].next){
            auto index=shell.item[j].site;
            auto& t=towns[index];
            Pt delta=(n-t.up)*(radius+t.ground);
            double range=t.power.extent+4.8*footprint;
            if(!(delta.dp(delta)<=range*range&&n.dp(t.up)>0.))continue;
            // Match skyline ownership before accumulating any parcel. Another
            // settlement in this same pixel may still be visible.
            if(civold_ground::cleared(body,t.up,t.power.extent))continue;
            Point q{delta.dp(t.east),delta.dp(t.south)};
            // Project the pixel into this district's tangent plane.
            // Retain directional stretch and the Jacobian 1/cos(theta)
            // even when a narrow cable approaches the planetary limb.
            double east=ray.dp(t.east),south=ray.dp(t.south);
            double x=std::hypot(cosine,east),z=std::hypot(cosine,south);
            double k=footprint/std::sqrt(cosine*x*z);
            Power a=t.power.sample(q,x*k,z*k);
            if(!(a.area>0.f))continue;
            auto& hours=known[index&31];
            hours.evaluate(t,epoch);
            Pt lamps=a.luminous(hours.clock,cosine)*hours.clock.unitPower;
            Pt roof=a.reflect(cosine);
            Pt sunlight{hours.direct+hours.amber,1.02*hours.direct+.65*hours.amber,
                         1.07*hours.direct+.42*hours.amber};
            light=light+lamps+Pt{roof.x*sunlight.x,roof.y*sunlight.y,roof.z*sunlight.z};
            area+=a.area;
        }
    }
    V apply(V n,V ray,F footprint,V c,double time,F distance)const{
        // A shell lookup rejects empty packets together. A wider pixel
        // selects a coarser conservative list, with identical evaluation.
        int level=0;
        // With mu >= .22 the longest projected diagonal is < 4.8
        // pixels. Keep shell support conservative at the limb as well.
        while(level<6&&any(footprint>shell.layer[level].support*.20f))++level;
        F pointer=shell.cell(n,shell.layer[level]);
        if(!any((pointer>0)&(footprint>0.f)))return c;
        // A telephoto pixel can remain smaller than one block well
        // beyond the local chart. Continue with its true angular width.
        F w=hi(smooth(12.f,38.f,footprint),smooth(79000.f,122000.f,distance));
        V gain(0);F coverage=0;
        for(int k=0;k<int(sizeof(F)/4);k++){
            if(!(pointer.v[k]>0&&footprint.v[k]>0.f&&w.v[k]>0.f))continue;
            Pt energy{};double area=0.;
            sample(unsigned(pointer.v[k]),{n.x.v[k],n.y.v[k],n.z.v[k]},
                   {ray.x.v[k],ray.y.v[k],ray.z.v[k]},footprint.v[k],time,energy,area);
            coverage.v[k]=float(fraction(area));
            gain.x.v[k]=float(energy.x);gain.y.v[k]=float(energy.y);gain.z.v[k]=float(energy.z);
        }
        if(!any(coverage>0))return c;
        V linear=c*c*(1.f-coverage*w)+gain*w;
        return sel(coverage>0,V(sqrtF(linear.x),sqrtF(linear.y),sqrtF(linear.z)),c);
    }
};
}
