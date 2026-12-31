#include "parts.hpp"
// Inside peri::civcitydraw. Only a submitted, matched bed top reaches this
// receiver. Colour is supplied by the actual wild material APIs. A planter
// contributes its body, access to water, planting area and local light.
namespace bedsoil {
using Habitat=geo::Garden::CivicHabitat;
struct Census {
    struct Location {
        std::once_flag first,second;
        const geo::Garden::CivBeds::Canopy* canopy=nullptr;
        float dry=0,life=0,census=0,exposure=0,contact=0,wood=0,marsh=0;
        Vec origin{};
        float level=0;
        bool imported=false;
        Vec earth{.1f,.075f,.055f},stone{.2f,.19f,.18f},low{.05f,.07f,.03f};      // reflectance of this bed's worked soil and stones, for places without land
        void init(const civ::Bed& b){
            Habitat q(b);
            dry=q.dry;life=q.life;census=q.census;
            exposure=q.exposure;contact=q.contact;wood=float(q.guilds.tree());marsh=q.marsh;
            imported=q.imported;
            origin=q.donor;level=q.donorMetres;
            if(imported){
                using namespace geo;auto c=terrestrial::sample(V(F(origin.x),F(origin.y),F(origin.z)));c.dry=F(1.f-std::clamp(float(b.w.water),0.f,1.f)*.8f);
                const V k=terrestrial::workedSoil(c),s=c.bedrock*c.bedrock;const float bright=std::max(.02f,.2126f*s.x.v[0]+.7152f*s.y.v[0]+.0722f*s.z.v[0]),down=std::min(1.f,.26f/bright);
                low={c.herb.x.v[0]*c.herb.x.v[0],c.herb.y.v[0]*c.herb.y.v[0],c.herb.z.v[0]*c.herb.z.v[0]};
                earth={k.x.v[0]*k.x.v[0],k.y.v[0]*k.y.v[0],k.z.v[0]*k.z.v[0]};stone={s.x.v[0]*down,s.y.v[0]*down,s.z.v[0]*down};
            }
        }
    };
    civ::soil::Chart chart;
    std::unique_ptr<Location[]> locations;
    explicit Census(const civ::Growth& g):chart(g),locations(new Location[chart.plots.size()]){}
    const geo::Garden::CivBeds::Canopy& canopy(const civ::soil::Match& q)const{
        auto& m=locations[q.index];
        std::call_once(m.second,[&]{m.canopy=&geo::Garden::CivBeds::canopy(*q.bed);});
        return *m.canopy;
    }
    const Location& read(const civ::soil::Match& q)const{
        auto& m=locations[q.index];
        std::call_once(m.first,[&]{m.init(*q.bed);});
        return m;
    }
};
struct Eye {
    civ::D3 origin{};
    const Census* source=nullptr;
    float lens=1.f;
    static float mean(){static const float g=[]{const char* v=std::getenv("PERI_CIV_BED_MEAN");return v?std::max(0.f,float(std::atof(v))):0.f;}();return g;}
    void start(const Camera& c){
        lens=c.tanHalf/.55f;
        static const bool enabled=[]{
            const char* value="1";
            return value&&std::atoi(value)>0;
        }();
        if(!enabled)return;
        const auto* plant=civ::growthSlot().load(std::memory_order_acquire);
        if(!plant||(plant->beds.empty()&&civ::soil::unplanted().empty()))return;
        static const Census map(*plant);
        source=&map;
        origin={c.nearEye[0]*1.e6,c.nearEye[1]*1.e6,c.nearEye[2]*1.e6};
    }
};
// What lies on dug earth: dead leaves, small stones, crumbs. Scattered shapes in the bed's own axes; smaller than a pixel they become their mean.
struct Fleck {float cover=0,tone=.5f;};
inline float part16(uint64_t h,int s){return float(h>>s&0xffff)*(1.f/65536.f);}
inline uint64_t spotKey(uint64_t part,int64_t i,int64_t j){return civ::mix64(part^civ::mix64(uint64_t(i)*73856093ull^uint64_t(j)*0x9e3779b97f4a7c15ull));}
inline float lumps(double u,double v,uint64_t part){
    const double x=std::floor(u),y=std::floor(v);float a=float(u-x),b=float(v-y);a=a*a*(3-2*a);b=b*b*(3-2*b);
    const auto k=[&](int i,int j){return part16(spotKey(part,int64_t(x)+i,int64_t(y)+j),8);};
    return (k(0,0)*(1-a)+k(1,0)*a)*(1-b)+(k(0,1)*(1-a)+k(1,1)*a)*b;
}
inline Fleck scatter(double u,double v,uint64_t part,double cell,float share,float slim,float px){
    const float mean=.518f*slim*share,far=std::clamp((px/float(cell)-.35f)*2.f,0.f,1.f);Fleck r;if(far>=1.f)return {mean,.5f};
    const int64_t iu=int64_t(std::floor(u/cell)),iv=int64_t(std::floor(v/cell));
    for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){
        const uint64_t h=spotKey(part,iu+i,iv+j);if(part16(h,0)>share)continue;const uint64_t k=civ::mix64(h);
        const float x=float(u-(double(iu+i)+.5+.9*(part16(h,16)-.5))*cell),y=float(v-(double(iv+j)+.5+.9*(part16(h,32)-.5))*cell);
        const float turn=6.2831853f*part16(h,48),c=std::cos(turn),n=std::sin(turn),a=float(cell)*(.28f+.24f*part16(k,0)),b=a*slim;
        const float p=(x*c+y*n)/a,q=(y*c-x*n)/b,away=(std::sqrt(p*p+q*q)-1.f)*b,cover=std::clamp(.5f-away/std::max(px,.0012f),0.f,1.f)*a*b/(a*b+.1f*px*px);
        if(cover>r.cover){r.cover=cover;r.tone=part16(k,16);}
    }
    r.cover+=(mean-r.cover)*far;r.tone+=(.5f-r.tone)*far;return r;
}
struct Contact {
    F leafy=0.f,leafTone=.5f,pebble=0.f,pebbleTone=.5f,crumb=1.f,under=0.f;
    static bool littered(){static const bool on=[]{const char* v="1";return v&&*v=='1';}();return on;}
    F occupied=0.f,soil=1.f,alive=0.f,rain=1.f,water=0.f;
    F dry=.5f,life=0.f,census=0.f,contact=0.f,wood=0.f,wet=0.f,area=0.f;
    V skyPower=V(0),panelLight=V(0);
    F standing=0.f;                // leaf area over this spot, drawn or not
    F through=1.f,hidden=0.f;      // hidden: leaf area over the soil of plants too far to be drawn
    V provenance=V(0);
    F imported=0.f,sourceHeight=0.f;
    F mown=0.f;                    // share of the lawn that goes on over the level earth round a tree, see civ::Growth::close()
    // h.t measures distance along the original, unit ray. Do this part
    // before projecting onto a local map. A float planet position loses
    // the entire thickness of a typical planter.
    IN_CITYLIGHT bool trace(const Eye& e,const civcity::Hits& h,const civcity::Rays& ray,unsigned bits)
#ifdef PART_CITYLIGHT
    {
        if(!e.source)return false;
        bool found=false;
        for(int i=0;i<lanes;i++){
            if(!((bits>>i)&1)||h.metal[i]>.01f||h.bare[i]>0.f)continue;
            const civ::D3 d{ray.d[0][i],ray.d[1][i],ray.d[2][i]};
            const civ::D3 normal{h.flat[0][i],h.flat[1][i],h.flat[2][i]};
            auto p=e.origin+d*double(h.t[i]);
            auto q=e.source->chart.at(p,normal,h.t[i]);
            if(!q.bed)continue;
            if(h.glow[0][i]>0.f||h.glow[1][i]>0.f||h.glow[2][i]>0.f){
                // On an installed Earth panel the craft reports reflected
                // light from its tubes and floods in the glow channels.
                // Recover the incident light for the new soil. Lamps,
                // screens, metal and unregistered faces keep their own hit.
                if(!e.source->chart.imported[q.index]||!q.bed->surface.at||
                   h.metal[i]!=0.f||h.rough[i]<.34f)continue;
                const auto lamp=[&](int c){
                    return h.colour[c][i]>0.f?h.glow[c][i]/h.colour[c][i]:0.f;
                };
                panelLight.x.v[i]=lamp(0);
                panelLight.y.v[i]=lamp(1);
                panelLight.z.v[i]=lamp(2);
            }
            const auto& w=q.bed->w;
            // The city already applied two-interface glass transmission
            // to its old reflectance. The new material replaces that value.
            // Retain the matching direct path here, then let the city add
            // the front reflection when it resolves the pane.
            if(h.pane[i]>0.f){
                const double c=std::min(1.,std::abs(h.paneN[0][i]*d.x+h.paneN[1][i]*d.y+h.paneN[2][i]*d.z));
                const double m=1.-c;
                const int rule=civcity::glassMirror();
                through.v[i]=float(rule==0?1.-(.08+.92*m*m*m*m*m):rule==3?0.:1.-civcity::glassBoth(c));
            }
            const auto& env=e.source->read(q);
            const auto parcel=civ::plot(*q.bed,p);
            const float allowed=((w.kind&1)||w.depth<.06||w.headroom<.225||parcel.path<.1)?0.f:float(parcel.soil);
            const float bank=float(parcel.water);
            const float irrigation=float(w.water);
            found=true;
            if(littered()&&(w.care>0.||w.water>0.)&&allowed>0.f&&geo::Garden::CivBeds::native()){
                const auto at=p-w.origin;const double a=civ::dot(at,w.u),b=civ::dot(at,w.v);const float px=.00102f*h.t[i]*e.lens;
                const float leaves=e.source->canopy(q).above(a,b),lump=lumps(a/.55,b/.55,w.part);
                const auto dead=scatter(a,b,w.part^11,.052,std::min(.7f,(.08f+.55f*lump*lump)*(.25f+.95f*std::min(1.f,leaves))),.45f,px),rock=scatter(a,b,w.part^23,.031,.045f,.74f,px);
                const auto big=scatter(a,b,w.part^37,.027,.55f,.8f,px),fine=scatter(a,b,w.part^41,.011,.6f,.85f,px);
                leafy.v[i]=dead.cover*q.soil;leafTone.v[i]=dead.tone;pebble.v[i]=rock.cover*q.soil;pebbleTone.v[i]=rock.tone;
                crumb.v[i]=(1.f+big.cover*.62f*(big.tone-.45f)+fine.cover*.45f*(fine.tone-.48f))*civ::dug(w,civ::useFor(w),a,b);
                under.v[i]=1.f-std::exp(-.55f*leaves);
            }
            if(e.mean()>0.f&&allowed>0.f&&geo::Garden::CivBeds::native()){
                const auto& leaves=e.source->canopy(q);float sum=0;
                for(int k=0;k<8;k++)if(leaves.leaf[k]>0.f)sum+=leaves.leaf[k]*geo::Garden::CivBeds::fading(k,h.t[i]*e.lens);
                hidden.v[i]=e.mean()*sum*allowed*q.soil;
            }
            if(foliage::LampDepth::slant()>0.f&&geo::Garden::CivBeds::native()){const auto& k=e.source->canopy(q);const auto a_=p-w.origin;standing.v[i]=k.over.empty()?k.all():k.above(civ::dot(a_,w.u),civ::dot(a_,w.v));}
            occupied.v[i]=1;soil.v[i]=q.soil;alive.v[i]=allowed;
            rain.v[i]=float(w.rain);
            water.v[i]=irrigation+(1.f-irrigation)*bank;
            // The grant is that of the local low perennial layer. A cut
            // lawn loses its tall tips, not its roots or fallen tissue.
            const float waterStress=env.dry*(1.f-.8f*bank);
            const float supply=std::max(env.marsh,bank);
            float zone=std::max(env.life,.93f*supply);
            zone+=irrigation*(1.f-zone)*(1.f-waterStress);
            const float carry=.37f*geo::Garden::smooth1((.951f-waterStress)*3.94f);
            const float habitat=env.exposure*(1.f-.917f*(1.f-carry)*waterStress);
            wet.v[i]=supply;dry.v[i]=waterStress;life.v[i]=zone;
            census.v[i]=env.census+(1.f-env.census)*irrigation*zone;
            area.v[i]=habitat*allowed*q.soil;wood.v[i]=env.wood;
            contact.v[i]=env.contact;
            if(q.bed->lawn){            // the ring round the trunk keeps the earth of the bed
                const double far=std::sqrt(civ::dot(p,p));const civ::D3 way=p*(1./far);
                mown.v[i]=geo::community::lawn(env.census,env.dry)*allowed*q.soil*geo::Garden::CivBeds::trodden(&way.x,far);
            }
            if(env.imported){
                imported.v[i]=1;
                provenance.x.v[i]=env.origin.x;provenance.y.v[i]=env.origin.y;provenance.z.v[i]=env.origin.z;
                sourceHeight.v[i]=env.level;
            }
        }
        return found;
    }
#else
    ;
#endif
    // Places in the clouds light their own surfaces; there only the colour of the soil is ours.
    static void dress(const Eye& e,civcity::Hits& h,const civcity::Rays& ray,unsigned bits){
        if(!e.source||!littered())return;
        for(int i=0;i<lanes;++i){
            if(!((bits>>i)&1)||h.metal[i]>.01f||h.pane[i]>0.f)continue;
            const civ::D3 d{ray.d[0][i],ray.d[1][i],ray.d[2][i]},p=e.origin+d*double(h.t[i]);
            const auto q=e.source->chart.at(p,{h.flat[0][i],h.flat[1][i],h.flat[2][i]},h.t[i]);if(!q.bed)continue;
            const auto& w=q.bed->w;const auto& own=e.source->read(q);const auto at=p-w.origin;const double a=civ::dot(at,w.u),b=civ::dot(at,w.v);const float px=.00102f*h.t[i]*e.lens;
            const float leaves=e.source->canopy(q).above(a,b),lump=lumps(a/.55,b/.55,w.part);
            const auto dead=scatter(a,b,w.part^11,.052,std::min(.7f,(.08f+.55f*lump*lump)*(.25f+.95f*std::min(1.f,leaves))),.45f,px),rock=scatter(a,b,w.part^23,.031,.045f,.74f,px);
            const auto big=scatter(a,b,w.part^37,.027,.55f,.8f,px),fine=scatter(a,b,w.part^41,.011,.6f,.85f,px);
            const auto* plan=civ::planOf(w.bed);float ridge=1.f;if(plan&&plan->mode<4){const double hv=std::abs(w.outline[0][1])-.10;const int rows=std::max(1,int(2*hv/plan->gap));ridge=1.f+.16f*float(std::cos(6.2831853*(b+hv)*rows/(2*hv)));}      // furrows between the rows: darker, for they hold the water
            const float crumb=(1.f+big.cover*.62f*(big.tone-.45f)+fine.cover*.45f*(fine.tone-.48f))*(.86f+.28f*lump)*ridge*civ::dug(w,civ::useFor(w),a,b),shade=1.f-.35f*(1.f-std::exp(-.55f*leaves));
            const float g[3]={own.earth.x,own.earth.y,own.earth.z},s[3]={own.stone.x,own.stone.y,own.stone.z},tan[3]={1.24f,.98f,.62f},y=.2126f*g[0]+.7152f*g[1]+.0722f*g[2],leaf=std::clamp(y*(1.3f+2.6f*dead.tone),.08f,.30f);
            const float lg[3]={own.low.x,own.low.y,own.low.z},patch=plan&&plan->mode<4?0.f:std::clamp((lumps(a/.34,b/.34,w.part^53)*.6f+lumps(a/.1,b/.1,w.part^59)*.4f+.2f*std::min(1.f,leaves)-(plan?.36f:.47f))*6.f,0.f,1.f);
            const auto small=scatter(a,b,w.part^61,.019,.95f,.62f,px),wide2=scatter(a,b,w.part^67,.034,.8f,.7f,px);const float flat=patch*std::max(small.cover,wide2.cover),lift=.85f+1.f*(wide2.cover>small.cover?wide2.tone:small.tone);
            for(int c=0;c<3;++c){float v=g[c]*crumb;v+=(s[c]*(.55f+.8f*rock.tone)-v)*rock.cover;v+=(tan[c]*leaf-v)*dead.cover;v+=(g[c]*.55f-v)*.5f*patch;v+=(lg[c]*lift-v)*flat;h.colour[c][i]=v*shade;}
            h.rough[i]=1.f;
        }
    }
    IN_CITYLIGHT geo::seedbedLight::BedPower sample(
            const geo::Frame& f,const geo::Intersection& point,V d,V ng,V flat,
            F level,F pixel,foliage::Field& field,F white,F amber,F opening)const
#ifdef PART_CITYLIGHT
    {
        using namespace geo;
        auto active=occupied>0.f;
        Intersection hit=point;
        V n=point.up;
        ng=sel(active,ng,n);flat=sel(active,flat,n);
        F width=hi(.00001f,pixel);
        F footprint=width/hi(.163f,-dot(d,ng));
        F support=sqrtF(width*footprint);
        F distance=point.t*1.e6f;
        V grade=flat-ng*(1.f/hi(.2f,dot(flat,ng)));
        F slope=len(grade);
        // Retrieve the local mineral and sediment signature. A floor that
        // does not meet the land is neither a stretch of river nor sea.
        auto& s=hit.field;
        s=evaluate<true>(f,point.dp,distance,hi(.00003f,f.projection*distance));
        s.raw=level-f.level;s.bed=s.raw;s.rock=1.f-soil;
        s.normal=grade;s.bedGradient=grade;
        s.riverWet=s.jet=s.inundation=s.lake=F(0);
        s.riverCover=wet;s.margin=0.f;
        s.jointSlope=s.jointSlope*contact;
        s.jointGain=s.jointGain*contact;
        s.jointChip=s.jointChip*contact;
        s.slopeVariance=s.slopeVariance*contact;
        // A transported bed carries the composition of its seed source.
        // Leave the mulch texture, normals, light paths and blades fixed
        // to the physical receiver, even on an elevated deck.
        const V seed=sel(imported>0.f,provenance,n);
        const F seedLevel=sel(imported>0.f,sourceHeight,level);
        auto air=climate::sample(seed);
        auto guilds=ecology::region(seed);
        auto geology=province::district7302(seed);
        terrestrial::BedWater roots{dry,rain,water};
        auto c=terrestrial::sample<true>(seed,air,guilds,geology,false,&roots);
        // Watered, composted ground is darker than the open land beside it. Stones keep their colour.
        static const float damp=[]{const char* v=std::getenv("PERI_CIV_SOIL_DAMP");return v?std::min(1.f,std::max(0.f,float(std::atof(v)))):0.f;}();
        if(damp>0.f){
            // Dark, worked earth sheds a thin dusting of snow, as the paving beside it does. A real cover of snow stays.
            c.frost=c.frost*smooth(.45f,.8f,c.frost);
            F moist=damp*hi(water,F(.55f))*(1.f-imported)*(1.f-sat(c.frost))*sat(.86f+.5f*(.783f*s.grain+.41f*s.sediment));
            const F tended=smooth(0.f,.1f,water);moist=moist*tended;const V own=c.soil;const F before=c.dry;c.dry=before*(1.f-moist);c.soil=own+(terrestrial::workedSoil(c)-own)*tended;c.dry=before;
        }
        F grant=1.f;
        if(any(support<52.f))grant=community::density(f.crust.xyz,hit.dp,level,support);
        const F standing=community::standing(census,wood,dry,grant);
        F growing=area*smooth(1.3f,.38f,slope)*standing,skin=1.f;
        if(Eye::mean()>0.f){          // the green mat of the ground stands only for plants too far to be drawn: what is drawn must not be painted under itself
            growing=1.f-peri::ringsim::expNeg(hidden*.5f/hi(.15f,-dot(d,ng)));
            // Low cover is grown (Parcel::grow), never painted: colour alone lay on sand and lawn like cut-out leaves.
            skin=growing;
            static const bool tone=[]{const char* v="1";return v&&std::atoi(v)>0;}();if(tone)c.herb=c.herb*V(1.114f,.846f,1.101f);
        }
        if(any(mown>0.f)){          // real blades of the lawn stand here: the earth between them is that of the lawn beside it
            growing=hi(growing,mown*community::watered(level-7790.f,F(0.f),F(1.f))*smooth(1.3f,.38f,slope));skin=hi(skin,growing);
        }
        F area=1.f-c.frost;
        c.rock=area*s.rock;c.trees=c.crowns=F(0);
        c.grass=area*growing;
        c.soilCover=hi(0.f,area-c.rock-c.grass);
        c.cover=c.grass;
        c.foliage=c.herb;
        c.albedo=terrestrial::rootPower(terrestrial::floorPower(c));
        regrowth::Event<F> gap{0.f,0.f,0.f,0.f,0.f,0.f};
        V parent=plantMaterial(c,c.albedo,seed,seedLevel,wet,support,f,hit,gap,&c.grass);
        parent=sel(alive>0.f,parent,c.albedo);
        {static const bool tone=[]{const char* v="1";return v&&std::atoi(v)>0;}();if(tone&&Eye::mean()>0.f)parent=sel(alive>0.f,mix(parent,parent*V(1.114f,.846f,1.101f),skin),parent);}
        if(littered()){
            const V earth=c.soil*c.soil,stone=c.bedrock*c.bedrock;const auto bright=[](V q){return hi(.0001f,.2126f*q.x+.7152f*q.y+.0722f*q.z);};
            const F leaf=lo(.30f,hi(.08f,bright(earth)*(1.3f+2.6f*leafTone))),rock=lo(.32f,bright(stone))*(.55f+.8f*pebbleTone);
            V power=parent*parent*crumb;
            power=mix(power,mix(V(1.f),stone*(1.f/bright(stone)),.5f)*rock,pebble);
            power=mix(power,V(1.24f,.98f,.62f)*leaf,leafy);
            parent=sel(alive>0.f,terrestrial::rootPower(power),parent);
        }
        c.herb=sel(alive>0.f,c.herb,c.soil);
        F grain=.783f*s.grain+.41f*s.sediment;
        F grit=sat(.5f+(-.01f+.39f*grain+.26f*s.sediment+.163f*s.fine)/sqrtF(1+2.16f*s.pigmentVariance));
        F light=smooth(-.21f,.164f,dot(n,field.sun));
        F diffuse=sqrtF(sat(dot(ng,field.sun)+.061f))*light*white;
        F outcrop=smooth(.238f,1.21f,slope+.82f*s.rock);
        seedbedLight::Patch surface;
        alpine::Fragment pattern;
        alpine::shade(f,hit,d,ng,V(0),level,width,footprint,white,light,grain,c,&pattern,false);
        turf::surface(f,hit,d,ng,V(0),level,width,footprint,white,light,diffuse,
                      life*alive,slope,c.dry,c,&surface,&alive);
        if(Eye::mean()>0.f){surface.coverage=surface.coverage*skin;surface.transfer=surface.transfer*skin;}
        seedbedLight::BedPower power;
        seedbedLight::receive(f,hit,d,ng,V(0),parent,occupied,surface,pattern,
            grain,grit,0.f,outcrop,s.slopeVariance/(1.f+sq(slope)),0.f,white,amber,
            opening,0.f,level,0.f,-1.f,0.f,bladeSense::Optics{},c.foliage,field,
            crownPopulation::Profile{},littoral::Surroundings{},1.f,
            c.grass+.53f*c.frost,&power);
        if(littered()){const F left=1.f-under;power.total=foliage::positive(power.total-power.diffuse*under);power.diffuse=power.diffuse*left;}
        static const bool masked=std::getenv("PERI_TEST_BEDMASK")!=nullptr;
        if(masked){power.total=V(4.f,0.f,4.f);power.rho=V(0);power.primary=power.companion=power.diffuse=V(0);}
        return power;
    }
#else
    ;
#endif
    void apply(const geo::seedbedLight::BedPower& p,V d,F t,V reflected,
               const peri::civ::LampLight* local,Lit& lit){
        auto use=occupied>0.f;
        const V let=foliage::LampDepth::slant()>0.f?foliage::LampDepth::through(standing,V(.25f)):V(1.f);
        V sum=p.total+p.rho*(foliage::LampDepth::slant()>0.f?reflected+panelLight*let:reflected+panelLight);
        const V rhoLamp=foliage::LampDepth::slant()>0.f?p.rho*let:p.rho;
        const metropolis::LampWanted wanted(use,17);
        if(local)sum=sum+local->incident(d*t,p.normal,-d,p.rough,occupied).front*rhoLamp;
        else if(metropolis::lampReady()){const metropolis::ShipLight own_;sum=sum+metropolis::lampFront(d*t,p.normal,-d,p.rough)*rhoLamp;}
        lit.all=sel(use,sum*through,lit.all);
        lit.main=sel(use,p.primary*through,lit.main);
        lit.second=sel(use,p.companion*through,lit.second);
        skyPower=p.diffuse*through;
#ifdef PERI_CIV_SKY_PART
        if(geo::Garden::plantedLight()&1)lit.diffuse=sel(use,skyPower,lit.diffuse);
#endif
    }
};
}
