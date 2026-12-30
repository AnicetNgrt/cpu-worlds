// Inside Garden. Keep climatic stress and shelter in different units.
// A bed open to the sky receives local precipitation. A roof removes
// some of that supply. Watering only replaces the deficit that remains.
struct CivicHabitat {
    civ::D3 n;
    Vec up;
    ecology::Pools<double> guilds{};
    float life,dry,wet,marsh,census,exposure;
    uint32_t pigment=0;
    Pasture pasture{};
    float watering,rain,contact,annual,airC;
    double elevation;
    Vec donor;
    float donorMetres;
    bool imported;
    static void registerClimate(civ::ClimateMap map){civ::registerClimate(map);}
    static bool source(const civ::Bed& b,civ::D3& unit,double& level){
        const auto map=civ::climateMap();
        civ::D3 p{};
        if(!map||!managed()||!map(b,p))return false;
        const double r=std::sqrt(civ::dot(p,p));
        if(!std::isfinite(r)||r<civ::RADIUS[0])return false;
        unit=p*(1./r);
        level=r-civ::RADIUS[0];
        return true;
    }
    static float residual(float natural,float sky,float irrigation){
        return (natural+(1.f-natural)*(1.f-sky))*(1.f-irrigation);
    }
    static float coupling(const civ::WorldPatch& w,double height,const Frame& site){
        // A planter hanging above a floodplain cannot draw on its
        // aquifer. Where the bed reaches native earth it exchanges
        // water across the submerged part of the rooting depth.
        double lift=std::max(0.,height-site.scalarHeight*1.e6);
        if(w.depth<=0.)return 0.f;
        return smooth1(float(1.-lift/w.depth));
    }
    IN_PLANTING explicit CivicHabitat(const civ::Bed& b)
#ifdef PART_PLANTING
    {
        n=civ::unit(b.middle);
        up={float(n.x),float(n.y),float(n.z)};
        elevation=civ::dot(b.middle,n)-civ::RADIUS[0];
        auto origin=n;
        double level=elevation;
        imported=source(b,origin,level);
        donor={float(origin.x),float(origin.y),float(origin.z)};
        donorMetres=float(level);
        rain=limit(float(b.w.rain));
        watering=limit(float(b.w.water));
        // Thousands of plots may share a mainland donor. Reuse just
        // its immutable geography, never the level, supply, lift or
        // optical state of a prior planter. Keep each worker independent.
        struct Source {
            civ::D3 n{};
            double level{};
            ecology::Pools<double> guilds{};
            Pasture pasture{};
            uint32_t pigment{};
            float life{},annual{},airC{},census{},exposure{};
        };
        static thread_local Source last{};
        if(imported&&origin.x==last.n.x&&origin.y==last.n.y&&origin.z==last.n.z&&level==last.level){
            guilds=last.guilds;pasture=last.pasture;pigment=last.pigment;
            life=last.life;annual=last.annual;airC=last.airC;
            census=last.census;exposure=last.exposure;
            contact=0.f;marsh=0.f;
            dry=residual(annual,rain,watering);
            wet=1.f-dry;
            return;
        }
        Frame site;site.init(0,origin.x,origin.y,origin.z);
        life=biomassAt(site,&guilds);
        contact=imported?0.f:coupling(b.w,level,site);
        marsh=contact*site.riverCover*smooth1((4.8f-site.riverMargin)*.259f);
        life=std::max(.93f*marsh,life);
        annual=biosphere::seasonal()?float(ecology::drought(guilds)):climate::annual().drought(site.up);
        const float local=waterStress(site,marsh);
        const float storage=1.f-contact*(1.f-local);
        dry=residual(annual*storage,rain,watering);
        wet=1.f-dry;
        const double dir[3]={origin.x,origin.y,origin.z};
        census=cover::herbs(dir,std::min(1.f,.36f+.81f*life));
        // Bed soil has its own bearing. Retain the wild upper and polar
        // growing limits, with no cliff penalty for a levelled terrace.
        exposure=smooth1((11110.f-donorMetres)/1310.f)*
                 smooth1((.942f-std::abs(biosphere::latitude(site.up)))/.138f);
        // A planter at the local grade has the same growing season as
        // wild ground. Guilds already pay for local frost. Apply only
        // the additional loss of growing conditions due to a raised site.
        const float localMetres=float(std::max(0.,site.scalarHeight*1.e6-7790.));
        const float planted=float(std::max(0.,level-7790.));
        const F latitude(biosphere::latitude(site.up));
        airC=ecology::temperature(latitude,F(planted)).v[0];
        if(planted>localMetres){
            const float ambient=ecology::temperature(latitude,F(localMetres)).v[0];
            const auto growth=[](float c){return smooth1((c+2.f)*(1.f/13.f));};
            exposure*=1.f-(growth(ambient)-growth(airC));
        }
        if(cover::active.heath())pigment=heath::pack(guilds,biosphere::latitude(site.up));
        pasture=Pasture::sample(guilds);
        if(imported)last={origin,level,guilds,pasture,pigment,life,annual,airC,census,exposure};
    }
#else
    ;
#endif
    // Bed walls can hold rain back; watering only replaces the unmet
    // part. The water attached to this point cannot migrate between
    // planted strata that happen to occupy the same surface chart.
    static bool managed(){
        static const bool enabled=[]{
            const char* value="1";
            return value&&std::atoi(value)>0;
        }();
        return enabled;
    }
    static void crown(TreeRange::Bough& q,const Frame& site,const civ::WorldPatch& w,
                      const succession::Site& source,double elevation,const double* dir,double radius,uint32_t code,bool imported,const civ::D3& planted){
        const float link=imported?0.f:coupling(w,elevation,site);
        auto local=source;
        auto communitySeed=ecology::region(dir[0],dir[1],dir[2]);
        alluvial::Site<double> ward{};
        if(link>0.f&&cover::active.roots&&alluvial::active()){
            auto supply=alluvial::at(site);
            alluvial::substrate(supply,double(rooting(site)),site.scalarHeight*1.e6);
            supply.available*=link;
            supply.reed*=link;
            supply.loss*=link;
            if(supply.change()>0.){
                ward=alluvial::establish(communitySeed,supply);
                const double x=dir[0]*radius,y=dir[1]*radius,z=dir[2]*radius;
                local=succession::settle(x,y,z,woodlandAt(x,y,z),&ward,&communitySeed);
            }
        }
        const float sky=limit(float(w.rain)),irrigation=limit(float(w.water));
        const float bank=link*site.riverCover;
        const float capillary=bank*smooth1((14.f-site.riverMargin)*.0833f);
        const float supply=1.f-link*(1.f-waterStress(site,capillary));
        const float climateStress=TreeRange::civDrought(imported?site.up:q.up,local)*supply;
        q.aridity=residual(climateStress,sky,irrigation);
        if(!cover::active.regional()||!cover::active.grouped())return;
        // The basal family and the flush in its upper bits are consumed
        // by both explicit shoots and their measured angular moments.
        const float aspect=residual(1.f-link*(1.f-waterStress(site,0.f)),sky,irrigation);
        const float loss=.96f*bank*smooth1((51.f-site.riverMargin)*(1.f/42.f));
        const Vec normal={float(w.normal.x),float(w.normal.y),float(w.normal.z)};
        // A shared mainland seed bank supplies species, not one
        // replicated founder. Keep the 43 and 148 m seed neighbourhoods
        // and the shorter leaf-water gradients on the planted surface.
        const double row[3]={planted.x,planted.y,planted.z};
        q.family=TreeRange::civLineage(site,local,elevation,normal,q.form,imported?row:dir,radius,code,aspect,loss);
        const float grant=float(ward.available);
        const float added=imported?climateStress-q.aridity:
            irrigation*(climateStress+(1.f-climateStress)*(1.f-sky));
        auto tissue=community::sample(imported?q.up:site.up,float(elevation),communitySeed,float(communitySeed.tree()),grant+(1.f-grant)*added);
        if(link>0.f&&regrowth::active()){
            auto exposure=regrowth::sample(site,float(local.dry),grant);
            regrowth::injury(tissue,link*exposure.damage);
        }
        q.family|=community::tissue(tissue);
    }

};
