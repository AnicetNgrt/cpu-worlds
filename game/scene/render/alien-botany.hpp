// Within Garden. Both margins of a forked leaf reunite at the distal
// hydathode. Open fenestrae are gaps between real, independently curved
// laminae. All dimensions below are in metres, vectors in the root chart.
struct Colony {
    enum Habit { absent, basin, vane, veil, cushion, vent, fan, canal };
    struct Trait { Habit habit;float moisture,protection,clone,drought,rest=0.f,shade=0.f,extension=0.f;
        regionalHerbs::Phase<float> line{.51f,.37f,.61f,.07f};
        Vec site{};
#ifdef PERI_PLANT_COMMUNITY
        community::Site<float> dye{};
#endif
    };
    static bool enabled(){return regionalHerbs::enabled();}
    static float bed(Vec site,float frequency,uint32_t salt){
        // Use the immutable radial normal, never the bent shoot, eye
        // position or a direction derived from the image. One rhizome
        // can occupy both layers and straddle seed-chart seams.
        Vec t=scale(site,frequency);
        int i=int(std::floor(t.x)),j=int(std::floor(t.y)),k=int(std::floor(t.z));
        float a=smooth1(t.x-i),b=smooth1(t.y-j),c=smooth1(t.z-k);
        constexpr uint32_t x=0x51633e2du,y=0x68bc21ebu,z=0x02e5be93u;
        uint32_t h=uint32_t(i)*x+uint32_t(j)*y+uint32_t(k)*z+salt;
        auto pair=[&](uint32_t p){
            float left=float(mixBits(p)>>8),right=float(mixBits(p+x)>>8);
            return (left+a*(right-left))*(1.f/16777216.f);
        };
        auto row=[&](uint32_t p){float l=pair(p);return l+b*(pair(p+y)-l);};
        float l=row(h);
        return l+c*(row(h+z)-l);
    }
    static float restPhase(Vec site,double now){
        // A broad-band light receptor. Its short memory uses the sky
        // above the root at four actual stellar epochs. It therefore
        // follows the same history after a camera cut as after a walk.
        if(!ephemeris::enabled())return 0.f;
        struct Photons {Vec primary,companion;};
        struct Recent {Photons light[4];double t;bool known;};
        static thread_local Recent memo{};
        // Measure the history once in stellar time. A fixed date has the
        // same four exposures across worker reuse, cuts and changes of rate.
        const double date=ephemeris::solarTime(now);
        if(!memo.known||memo.t!=date){
            constexpr float weight[]={.263f,.407f,.227f,.103f};
            for(int j=0;j<4;++j){
                auto sky=ephemeris::sampleSolar(0,date-j*(180./ephemeris::fast));
                auto project=[](ephemeris::Vector d,float f){
                    return Vec{float(d.x)*f,float(d.y)*f,float(d.z)*f};
                };
                memo.light[j]={project(sky.key,float(sky.mainFlux)*weight[j]),
                               project(sky.amber,.112f*float(sky.amberFlux)*weight[j])};
            }
            memo.t=date;
            memo.known=true;
        }
        float dose=0.f;
        for(auto& beam:memo.light)
            dose+=std::max(0.f,dot3(beam.primary,site))+
                  std::max(0.f,dot3(beam.companion,site));
        return smooth1((.117f-dose)*(1.f/.107f));
    }
    static bool possible(const double* dir,uint32_t seed,int layer){
        if(!ecology::ready())return false;
        float chance=float(mixBits(seed^0xfbbc3491u)>>8)*(1.f/16777216.f);
        float support=layer==2?1.f:.759f;
        if(chance>support)return false;
        const double x=dir[0],y=dir[1],z=dir[2];
        const double len=std::sqrt(x*x+y*y+z*z);
        Vec site{float(x/len),float(y/len),float(z/len)};
        auto region=ecology::region(site.x,site.y,site.z);
        auto mass=regionalHerbs::distribution(region,double(biosphere::latitude(site)));
        float total=float(mass.cushion+mass.vent+mass.fan+mass.canal);
        return chance<support*total;
    }
    static Trait choose(Vec site,float biomass,float marsh,float patchiness,float arid,
                        heath::Dye<float> dye,uint32_t seed,int layer,float height=7790.f){
        // A broad genetic population and a shorter-spacing recruitment
        // front. Tundra and dry scrub both protect new organs in folds.
        float clone=bed(site,201147.f,0xaceb463du);
        float bedMoisture=bed(site,918277.f,0x154ad123u);
        float red=smooth1((dye.red-.11f)*3.71f);
        float wax=smooth1((dye.wax-.106f)*3.14f);
        float cover=smooth1((biomass-.292f)*2.09f);
        float moisture=limit(.54f*cover+.29f*wax+.55f*marsh-1.11f*arid+.14f-.144f*patchiness);
        float protection=limit(arid+.78f*red);
        float unionEdge=smooth1((.71f*bedMoisture+.29f*clone-.241f)*2.47f);
        float suitability=std::max(protection,std::max(moisture,cover*.69f));
        float recruitment=(.102f+.697f*unionEdge)*suitability*(layer==2?1.f:.68f);
        float chance=float(mixBits(seed^0xfbbc3491u)>>8)*(1.f/16777216.f);
        Habit habit=chance>=recruitment?absent:
            protection>.44f?vane:marsh>.12f||wax+.52f*clone>.707f?basin:veil;
        Trait result{habit,moisture,protection,clone,arid};
        if(ecology::ready()){
            auto guilds=ecology::region(site.x,site.y,site.z);
            auto area=regionalHerbs::distribution(guilds,double(biosphere::latitude(site)));
            // The broad ecological gate is independent of every
            // silhouette decision, including the actual eye distance.
            float support=(layer==2?1.f:.759f);
            float total=float(area.cushion+area.vent+area.fan+area.canal);
            if(chance<support*total){
                auto line=regionalHerbs::phase(site,height,clone-.5f,bedMoisture-.5f,1.f,1.f,
                   [](float x,float y,float z,float pitch,uint32_t salt,float gain){
                       return gain*(bed({x,y,z},pitch,salt)-.5f);
                   });
                float roll=chance/(line.colonized*support);
                if(roll<total){
                    result.habit=roll<float(area.cushion)?cushion:roll<float(area.cushion+area.vent)?vent:
                                 roll<float(area.cushion+area.vent+area.fan)?fan:canal;
                    result.line=line;
                    result.site=site;
                    result.shade=smooth1(1.62f*(float(guilds.tree())-.045f));
#ifdef PERI_PLANT_COMMUNITY
                    result.dye=community::sample(site,height,guilds,float(guilds.tree()),0.f);
#endif
                }
            }
        }
        return result;
    }
    // A branch or a wing always inherits its origin from an actual
    // parent joint. The support has no eye-distance or clock decisions.
    template<class Rig>
    static void grow(Rig& out,Trait trait,Vec root,Vec up,Vec east,Vec north,Vec breeze,
                     float size,heath::Dye<float> dye,uint32_t seed,int layer,float interception=.37f){
        Dice d{mixBits(seed^0x9a8b1101u)};
        const bool rain=trait.habit==basin,dry=trait.habit==vane;
        float age=.28f+.723f*d();
        float s=size*(.81f+.154f*age);
        float habit=trait.clone,wet=trait.moisture;
        // A tight fold limits solar exposure under drought. In cool
        // wet soil the same protected buds can open close to the ground
        // and intercept more oblique light without an elongated lever.
        float reserve=dry?smooth1((.73f-trait.drought)*1.57f):0.f;
        float phase=d()*6.283185307f;
        float hand=habit>.5f?1.f:-1.f;
        auto bearing=[&](float a){return add(scale(east,std::cos(a)),scale(north,std::sin(a)));};
        Vec direction=bearing(phase);
        Vec bark=blend({.078f,.105f,.034f},{.183f,.139f,.045f},d());
        Vec blade=dye.apply(blend({.103f,.372f,.152f},{.338f,.562f,.186f},.65f*habit+.35f*d()));
        Vec edge=dye.apply(blend({.377f,.538f,.202f},{.527f,.632f,.119f},d()));
        if(dry){
            // In dry air the protective tissue around the storage
            // scales is already optically dense before senescence.
            float seal=limit(.19f+.63f*(trait.protection-.5f));
            Vec sheath=blend({.132f,.173f,.155f},dye.apply(Vec{.278f,.332f,.238f}),reserve*.86f);
            blade=blend(blade,sheath,seal);
            edge=blend(edge,{.441f,.378f,.211f},seal);
        }else{
            blade=blend(blade,dye.apply(rain?Vec{.339f,.311f,.219f}:Vec{.316f,.341f,.208f}),rain?.31f:.24f);
        }
        Vec base=blend(bark,blade,.43f);
        Vec sterile=dye.apply(blend({.183f,.102f,.031f},{.338f,.263f,.061f},d()));
        Vec pollen=blend({.518f,.233f,.047f},{.781f,.549f,.148f},age);
        // Keep the membrane's actual dye on petioles and the same
        // skin around every internode. The paired ridges run beside
        // the attachment plane, so this roll belongs to the branch.
        auto rind=[](Vec tint,Vec collar,unsigned part){
            auto pigment=[](float v){return uint32_t(.5f+127.f*limit(v));};
            auto octant=[](float v){return uint32_t(4.f+3.5f*std::clamp(v,-1.f,1.f));};
            return pigment(tint.x)|(pigment(tint.y)<<7)|(pigment(tint.z)<<14)|
                   (octant(collar.x)<<21)|(octant(collar.y)<<24)|(octant(collar.z)<<27)|(part<<30);
        };
        if(trait.habit==cushion||trait.habit==vent||trait.habit==fan||trait.habit==canal){
            // Closed storage leaves, open arch leaves and the divided
            // fan share the ancestral paired margins and common root.
            // Two quadratics meet with one derivative at the widest
            // section. The lateral coordinate follows the organ.
            float pulse=trait.line.bloom,flush=trait.line.flush;
            auto weather=[&](Vec p){
#ifdef PERI_PLANT_COMMUNITY
                return trait.dye.herb(p);
#else
                return p;
#endif
            };
            // Open patches have smaller juveniles. A bend in the
            // colony changes the orientation of successive shoulders.
            float stride=trait.habit==cushion?.719f+.617f*flush:
                         trait.habit==vent?.672f+.363f*flush:
                         trait.habit==canal?.792f+.321f*flush:.709f+.402f*flush;
            s*=stride;
            // On a slope, growing runners escape the shade of their
            // upslope neighbours. On level ground, the open side turns
            // toward the equatorial sky, with a bias to morning light.
            // A whole bank turns with it, but old shoots remain mixed.
            Vec site=trait.site;
            constexpr auto pole=::ephemeris::polar;
            Vec polar=biosphere::seasonal()?Vec{float(pole.x),float(pole.y),float(pole.z)}:Vec{0,1,0};
            float lat=dot3(site,polar);
            Vec rise=cross3(polar,site);
            Vec faceSky=step(scale(rise,.432f),polar,-lat);
            float drainage=trait.habit==canal?4.371f:trait.habit==vent?1.932f:2.361f;
            Vec flux=step(faceSky,site,-drainage);
            float aim=std::atan2(dot3(north,flux),dot3(east,flux));
            float ageSpan=.53f+.41f*age-.38f*flush;
            phase=aim+(phase-3.141592654f)*ageSpan+1.481f*trait.line.alignment+.571f*(habit-.5f);
            direction=bearing(phase);
            auto leaf=[&](Vec p,Vec q,Vec mid,Vec side,float width,float tip,
                          Vec baseTint,Vec pigment,Vec margin,float mark,int outline=11){
                Vec shared=scale(diff(q,p),.5f);
                Vec low=diff(scale(diff(mid,p),2.f),shared);
                Vec high=diff(scale(diff(q,mid),2.f),shared);
                out.foil(p,mid,side,.005f*s,width,baseTint,pigment,mark,0.f,low,shared,outline);
                out.foil(mid,q,side,width,tip,pigment,margin,mark,.5f,shared,high,outline);
            };
            // The whole heel must enter the mineral layer, even
            // under the thickest collar and a tilted growth axis.
            float socket=size*(trait.habit==cushion?.131f:.087f);
            Vec buried=step(root,up,-std::max(socket,std::min(.122f,.173f*size)));
            float sleep=trait.rest;
            const bool ripe=age>(.796f-.321f*pulse)&&d()<(.183f+.733f*pulse);
            Vec seedColor=blend({.703f,.451f,.133f},{.937f,.827f,.488f},pulse);
            pollen=blend(pollen,seedColor,.7f);
            if(trait.habit==canal){
                // On the forest floor a creeping runner raises a succession
                // of bifold blades. Each pair of laminae has a common
                // gutter sloping out to a long narrow dripping tip.
                // Broad in humid shade, the uppermost pair starts furled.
                // Shade and stored water favour the blue cuticle.
                // Exposed and older leaves keep a greener, porous
                // edge. The collecting faces can still hold a film
                // immediately after rain, including on drier hills.
                float reserve=limit(.659f*wet+.416f*trait.shade+.27f*habit-
                                    .42f*trait.drought-.164f);
                float film=limit(.804f*reserve+.205f*flush+.09f*interception);
                Vec core=weather(blend({.182f,.311f,.147f},{.239f,.453f,.292f},reserve));
                Vec surface=weather(blend({.247f,.444f,.194f},{.197f,.539f,.497f},film));
                Vec rim=weather(blend({.358f,.531f,.202f},{.429f,.686f,.427f},.661f*reserve+.294f*pulse));
                Vec rindTone=weather(blend({.319f,.296f,.172f},{.389f,.537f,.249f},habit));
                // On an extending runner the lowest blade can turn
                // towards open light. Compact shoots approach a spiral.
                // Keep the paired margins tied to the same midrib.
                float bank=limit(.473f*trait.shade+.792f*wet+.247f*habit-.184f);
                float terrace=smooth1((bank+.094f*habit-.461f-.901f*trait.line.alignment)*2.04f);
                float flare=smooth1((.285f*age+.381f*flush+.477f*habit+.26f*wet-.424f)*1.68f);
                float neck=smooth1((.762f*habit+.385f*wet+.316f*age-.361f)*1.77f);
                Vec spine=bearing(phase);
                float span=.89f+.41f*age;
                Vec base=step(root,up,.108f*s);
                out.shaft(buried,base,s*.048f,s*.031f,rind(core,spine,0));
                Vec joint=base;
                int steps=2+int(.163f+1.481f*age+.49f*d());
                float diverge=2.087f+.376f*habit+.599f*terrace;
                float elongated=.71f+.409f*neck+.174f*flare;
                float slant=.12f+.47f*terrace+.19f*neck;
                for(int j=0;j<steps;++j){
                    float open=1.f-(j+.21f)/steps;
                    float compete=(steps-j-1.f)/steps;
                    float twist=hand*(.814f-.691f*habit)*compete;
                    float a=phase+j*hand*diverge+.216f*(d()-.5f)-twist;
                    Vec ray=bearing(a),across=cross3(up,ray);
                    float rise=s*(.143f+.101f*age+.067f*open)*elongated;
                    Vec pivot=step(scale(spine,slant),ray,.106f+.064f*open);
                    Vec heel=out.hinge(joint,step(scale(up,rise),pivot,rise),
                                         scale(breeze,.15f*rise));
                    out.shaft(joint,heel,s*(.021f+.011f*open),s*(.016f+.009f*open),rind(rindTone,ray,1));
                    joint=heel;
                    float size=s*span*(.703f+.337f*d())*(.581f+.421f*open)*(.917f+.164f*flare);
                    float armLength=.322f-.188f*terrace+.052f*habit;
                    Vec arm=step(step(scale(ray,armLength*size),across,-.147f*twist*size),
                                     up,size*(.37f-.105f*open-.036f*terrace));
                    Vec throat=out.hinge(heel,arm,scale(breeze,.084f*size));
                    out.shaft(heel,throat,.019f*size,.009f*size,rind(core,ray,1));
                    float half=.064f+.036f*d()+.033f*wet+.033f*terrace+.013f*flare;
                    float length=size*(.587f+.213f*d())*(1.111f-.217f*terrace-.092f*neck);
                    // The oldest gutter hangs down in the rain.
                    // A young, unexpanded blade starts near the axis.
                    float tuck=(1.f-open)*(1.f-open)*(.17f+.318f*habit+.137f*sleep);
                    float drop=.023f+.319f*open+.063f*interception-tuck;
                    float shut=.051f+.531f*(1.f-open)+.347f*sleep+.293f*(1.f-terrace)+.157f*tuck;
                    Vec arm2=step(scale(ray,length),up,-drop*length);
                    Vec end=out.hinge(throat,arm2,scale(breeze,(.081f+.061f*age)*length));
                    Vec arc=step(step(blend(throat,end,.5f),up,length*(.094f+.096f*open+.065f*sleep)),
                                 across,hand*length*(habit-.501f)*.211f*open);
                    Vec shared=scale(diff(end,throat),.5f);
                    Vec start=diff(scale(diff(arc,throat),2.f),shared);
                    Vec finish=diff(scale(diff(end,arc),2.f),shared);
                    Vec shoulder=blend(rim,core,.368f*open+.151f*age);
                    Vec lamina=blend(surface,shoulder,.093f+.294f*d()+.156f*open);
                    Vec edge=blend(shoulder,surface,.176f+.379f*d());
                    // Both transverse axes point outwards. Offset each
                    // half-patch by its interpolated half-width so each
                    // inner boundary lies on the rib even under changing
                    // curvature refinement. The root and tip remain common.
                    for(float sign:{-1.f,1.f}){
                        Vec side=unit(step(scale(across,sign),up,shut+sign*.063f));
                        float width=half*size;
                        auto panel=[&](Vec p,Vec q,Vec d0,Vec d1,float w0,float w1,
                                        Vec proximal,Vec distal,float u){
                            float dw=w1-w0;
                            Vec v0=step(d0,side,dw+std::abs(dw));
                            Vec v1=step(d1,side,dw-std::abs(dw));
                            out.foil(step(p,side,w0),step(q,side,w1),side,w0,w1,proximal,distal,
                                     a,u,v0,v1,21);
                        };
                        panel(throat,arc,start,shared,.0036f*size,width,core,lamina,0.f);
                        panel(arc,end,shared,finish,width,.0017f*size,lamina,edge,.5f);
                    }
                }
                // The rachis extends above the highest joint. Each fruit
                // hangs from it at its own station. A loaded, older rachis
                // bends below the developing one and carries drier husks.
                if(ripe){
                    Vec ray=bearing(phase+.321f+.841f*neck);
                    Vec across=cross3(up,ray);
                    float crop=.281f*age+.426f*pulse+.209f*flush;
                    float crook=.15f+.94f*crop+.057f*interception;
                    float tall=(.13f+.187f*neck)*s;
                    Vec top=out.hinge(joint,step(scale(up,tall),ray,(.119f+.12f*terrace)*s),
                                         scale(breeze,.144f*s));
                    out.shaft(joint,top,.013f*s,.0083f*s,rind(rindTone,ray,2));
                    Vec sepals=weather(blend({.524f,.319f,.124f},{.819f,.542f,.253f},habit));
                    Vec flag=blend({.742f,.749f,.554f},{.946f,.879f,.607f},pulse);
                    int pairs=2+int(1.831f*d()+1.83f*crop);
                    for(int i=0;i<pairs;++i){
                        float t=(i+1.f)/pairs;
                        float length=(.05f+.042f*habit)*s;
                        float bend=.705f+.261f*neck-1.873f*crook*t;
                        Vec arm=step(step(scale(ray,length*(1.f-.35f*t)),up,length*bend),
                                      across,length*hand*(.1f+.49f*t));
                        Vec next=out.hinge(top,arm,scale(breeze,.021f*s));
                        out.shaft(top,next,.0083f*s,.0061f*s,rind(rindTone,ray,2));
                        for(float sign:{-1.f,1.f}){
                            float reach=s*(.129f+.091f*d())*(1.f-.49f*t);
                            float spread=.276f+.331f*neck+.279f*t;
                            Vec tilt=step(scale(across,sign*spread),ray,.091f+.394f*t);
                            Vec tip=out.hinge(next,step(scale(tilt,reach),up,-reach),scale(breeze,.128f*reach));
                            Vec arc=step(blend(next,tip,.54f),across,sign*.227f*reach);
                            leaf(next,tip,arc,ray,(.149f+.062f*crop)*reach,.023f*reach,
                                 sepals,blend(flag,sepals,.21f+.48f*t),flag,phase+i,12);
                        }
                        top=next;
                    }
                }
                return;
            }
            if(trait.habit==cushion){
                // Snow-bearing shoots spread outward in fans on a low
                // creeping collar. A pair of recurved flanges encloses
                // each storage lobe without covering its narrow window.
                float winter=limit(.104f+.31f*trait.protection+.36f*habit+.225f*d()-.327f*pulse);
                float bloom=limit(.38f*pulse+.49f*age+.27f*d()-.289f);
                s*=.857f+.38f*age+.17f*habit;
                float expansion=.67f+.256f*age+.27f*d();
                Vec joint=step(root,up,.086f*s);
                Vec inner=weather(blend({.317f,.498f,.443f},{.528f,.297f,.246f},winter));
                Vec coat=weather(blend({.346f,.611f,.551f},{.738f,.324f,.241f},winter));
                Vec sheath=weather(blend({.454f,.628f,.428f},{.682f,.433f,.297f},winter));
                Vec lip=weather(blend({.439f,.613f,.422f},{.816f,.476f,.261f},winter));
                Vec tipColor=blend(lip,{.776f,.626f,.317f},.39f*bloom);
                out.shaft(buried,joint,.067f*s,.049f*s,rind(inner,direction,0));
                const int cells=3+int(1.76f*age+.67f*d());
                float spacing=6.283185307f/cells;
                for(int j=0;j<cells;++j){
                    float mark=phase+spacing*(j+.103f*(d()-.5f));
                    Vec radial=bearing(mark);
                    Vec across=cross3(up,radial);
                    float hold=.68f+.31f*d();
                    float reach=s*hold*expansion;
                    Vec heel=out.hinge(joint,step(scale(radial,.228f*reach),up,(.083f+.051f*d())*reach),
                                       scale(breeze,.016f*reach));
                    out.shaft(joint,heel,.038f*reach,.025f*reach,rind(inner,radial,1));
                    float outward=.64f+.337f*hold+.64f*d();
                    Vec axis=unit(step(up,radial,outward));
                    Vec below=unit(cross3(across,axis));
                    float length=reach*(.173f+.114f*d());
                    float r=reach*(.069f+.022f*d());
                    Vec middle=step(heel,axis,length);
                    Vec epidermis=blend(inner,coat,.414f+.539f*d());
                    out.blister(middle,axis,r,length,.461f-.115f*winter+.085f*d(),rind(epidermis,radial,3));
                    Vec lower=step(step(heel,axis,-.28f*r),below,1.31f*r);
                    out.shaft(heel,lower,.021f*reach,.011f*reach,rind(inner,radial,1));
                    // Tissue extends below the blister as a cupped
                    // shield. Its free outer tips hook upward. Neighbouring
                    // flanges drain in different directions at the base.
                    for(float sign:{-1.f,1.f}){
                        Vec side=unit(step(across,below,sign*.413f));
                        float flare=.927f+.182f*d();
                        Vec bend=step(step(step(heel,axis,.81f*length),below,1.572f*r),across,sign*r*.921f);
                        Vec free=step(step(scale(axis,length+1.831f*r),below,(.871f+.389f*sleep)*r),
                                      across,sign*flare*r);
                        Vec end=out.hinge(lower,diff(add(heel,free),lower),scale(breeze,.023f*length));
                        Vec color=blend(sheath,lip,.121f+.246f*d());
                        leaf(lower,end,bend,side,r*.711f,.004f*s,inner,color,tipColor,mark+sign,12);
                    }
                }
                // A pit in the middle stays shaded when the centre
                // leaves fold at night. Only ripe shoots raise a plume.
                Vec crown=out.hinge(joint,scale(up,.109f*s),scale(breeze,.012f*s));
                out.shaft(joint,crown,.047f*s,.026f*s,rind(inner,direction,1));
                int arms=3+int(2.17f*habit);
                for(int j=0;j<arms;++j){
                    float mark=phase+6.283185307f*(j+.13f*d())/arms;
                    Vec ray=bearing(mark);
                    Vec normal=cross3(up,ray);
                    Vec tip=out.hinge(crown,step(scale(up,s*(.092f+.171f*bloom+.078f*d())),
                                                 ray,s*(.106f-.047f*sleep)),scale(breeze,.032f*s));
                    Vec arch=step(blend(crown,tip,.5f),ray,.041f*s);
                    leaf(crown,tip,arch,normal,s*(.049f+.019f*age),.006f*s,inner,sheath,lip,mark);
                }
                if(ripe){
                    Vec end=out.hinge(crown,step(scale(up,(.28f+.24f*bloom)*s),direction,.089f*s),
                                      scale(breeze,.135f*s));
                    out.shaft(crown,end,.017f*s,.009f*s,rind(coat,direction,2));
                    for(int j=0;j<5;++j){
                        Vec ray=bearing(phase+1.25663706f*j);
                        Vec lobe=step(step(end,ray,s*(.064f+.052f*pulse)),up,s*(.037f+.109f*d()));
                        out.seed(end,lobe,cross3(up,ray),.029f*s,lip,pollen,phase+j);
                    }
                }
                return;
            }
            if(trait.habit==vent){
                // The wetland shoot grows from alternating knees. Broad
                // ribbons at the base lead into two hollow margins, which
                // meet above an open arch. The lateral sails in turn grow
                // on the arch shoulders, not on independent stalks.
                s*=.969f+.183f*age+.137f*wet;
                float bank=limit(.179f+1.481f*pulse-.561f*flush);
                float turn=smooth1((bank-.252f)*1.714f);
                float carry=float(mixBits(seed^0xf2742d2au)>>8)*(1.f/16777216.f);
                bool fertile=age>.473f&&carry<(.005f+.856f*turn*turn);
                // The weight of the ripe cluster shortens the upper
                // stalk before adding the transverse limbs.
                s=std::min(s,size*(fertile?1.041f:1.074f));
                Vec baseTone=blend({.078f,.183f,.134f},dye.apply(Vec{.183f,.267f,.148f}),.392f);
                Vec sheath=blend({.202f,.328f,.208f},{.418f,.397f,.186f},age);
                Vec cool=weather(blend({.093f,.384f,.327f},{.247f,.528f,.364f},habit));
                Vec bright=weather(blend({.385f,.692f,.513f},{.747f,.758f,.373f},.31f*d()+.27f*age+.413f*pulse));
                Vec knee=step(root,up,.207f*s);
                out.shaft(buried,knee,.046f*s,.033f*s,rind(baseTone,direction,0));
                int shoots=1+int(.231f+1.49f*age+.469f*flush+.38f*d());
                float pattern=6.283185307f/shoots;
                float flex=smooth1(.914f-.947f*habit+.323f*wet-.231f*sleep);
                for(int j=0;j<shoots;++j){
                    float t=phase+pattern*(j+.091f*d());
                    Vec radial=bearing(t),side=cross3(up,radial);
                    float stature=.411f+.239f*habit+.19f*age+.232f*d()+.054f*turn;
                    if(j>0)stature*=j==2?.686f:.714f+.298f*flex;
                    float length=s*stature;
                    Vec foot=out.hinge(knee,step(scale(radial,.222f*length),up,.196f*length),
                                         scale(breeze,.061f*length));
                    out.shaft(knee,foot,.031f*s,.017f*s,rind(baseTone,radial,1));
                    const float throatOut=(.233f+.227f*d())*length,throatUp=length*(.971f+.291f*d());
                    Vec throat=out.hinge(foot,step(scale(up,throatUp),
                                                 radial,throatOut),
                                         scale(breeze,.299f*length));
                    float spread=length*(.113f+.087f*d()-.051f*sleep+.193f*flex);
                    Vec stalk=diff(throat,foot);
                    Vec crown=step(blend(foot,throat,.557f),radial,length*(-.037f-.103f*habit));
                    Vec tipTone=blend(cool,bright,.29f+.44f*d()+.27f*pulse);
                    for(float sign:{-1.f,1.f}){
                        const bool windward=sign==hand;
                        Vec across=unit(step(side,radial,sign*(.253f+.516f*habit)));
                        float shoulder=windward?1.116f:.683f+.24f*flex;
                        Vec rib=step(step(crown,side,sign*spread*shoulder),stalk,
                                    hand*sign*(.032f+.191f*habit));
                        float half=length*(.067f+.049f*d()+.017f*habit);
                        Vec color=blend(cool,bright,.057f+.29f*d());
                        leaf(foot,throat,rib,across,half,.014f*s,baseTone,color,tipTone,t+sign);
                        // Exposed lateral flags hang from the margin of
                        // the vent and lean out of the air channel.
                        if(!windward&&d()>.31f+.62f*age)continue;
                        const float flagSide=sign*length*(.062f+.098f*d()),flagOut=length*(.166f+.181f*d());
                        Vec flag=out.hinge(rib,step(scale(radial,flagOut),
                                                   side,flagSide),
                                           step(scale(breeze,.136f*length),up,.051f*length*out.flutter(rib,t)));
                        Vec bend=step(blend(rib,flag,.5f),up,length*(.136f+.042f*d()));
                        Vec normal=unit(step(side,up,.32f*sign));
                        Vec dayColor=windward?bright:blend(bright,sheath,.471f);
                        leaf(rib,flag,bend,normal,.041f*length,.003f*s,color,tipTone,dayColor,t+.39f*sign,12);
                    }
                    const float toeUp=length*(.111f+.086f*d()),toeOut=length*(.484f+.227f*d());
                    Vec toe=out.hinge(knee,step(scale(radial,toeOut),
                                             up,toeUp),scale(breeze,.102f*length));
                    Vec elbow=step(blend(knee,toe,.5f),up,.254f*length);
                    leaf(knee,toe,elbow,side,.108f*length,.005f*s,baseTone,sheath,sterile,t+.891f,12);
                    // Short basal crooks open into a long beak on
                    // the young arches. On a drying head it curves
                    // below the shedding filaments. One face of the
                    // seed stalk stays connected to the bright seam.
                    float unfolding=.27f+.593f*age-.163f*sleep;
                    float opening=.582f+.998f*d();
                    float press=smooth1((interception-.157f)*1.46f);
                    float singe=limit(.137f+.91f*pulse+.28f*age-.54f*wet);
                    float hood=(.35f+.44f*habit+.15f*pulse)*length;
                    Vec tongue=unit(step(radial,side,hand*(.263f+.17f*habit)));
                    Vec rim=unit(step(side,up,.18f*hand));
                    Vec beak=out.hinge(throat,step(scale(tongue,.303f*opening*hood),
                               up,length*(.178f+.176f*d()-.334f*unfolding)),
                               scale(breeze,.167f*length));
                    Vec bridge=step(step(blend(throat,beak,.5f),up,.109f*hood),
                                    side,-.043f*hand*length);
                    Vec dusk=blend(bright,weather(Vec{.584f,.348f,.167f}),singe);
                    leaf(throat,beak,bridge,rim,.062f*length,.003f*s,tipTone,bright,dusk,t,12);
                    // The oldest knee sends out a separate ripe stalk.
                    // During rain, the upper collars swell, suspending
                    // each vane closer to its axis. In air the two
                    // whorls spread. This does not release a new seed.
                    if(j==0&&fertile){
                        Dice grain{mixBits(seed^0xf3cb2759u)};
                        float lift=length*(.074f+.061f*age);
                        float release=(.839f+.161f*pulse)*(1.f-.847f*press);
                        Vec hinge=unit(step(step(up,radial,-.697f),side,hand*(.513f+.767f*habit)));
                        Vec east=unit(cross3(side,hinge)),west=cross3(hinge,east);
                        Vec neck=out.hinge(throat,scale(hinge,lift),scale(breeze,.083f*length));
                        Vec fibre=weather(blend(Vec{.693f,.557f,.341f},Vec{.952f,.923f,.739f},pulse));
                        Vec husk=weather(blend(Vec{.373f,.201f,.081f},Vec{.736f,.475f,.188f},singe));
                        out.shaft(throat,neck,.011f*s,.008f*s,rind(husk,east,2));
                        int pairs=3+int(.73f*pulse+.84f*age+.77f*grain());
                        for(int k=0;k<pairs;++k){
                            float level=(k+.5f)/pairs;
                            float turn=t+2.408f*hand*k+.2f*grain();
                            Vec face=add(scale(east,std::cos(turn)),scale(west,std::sin(turn)));
                            Vec across=cross3(hinge,face);
                            float spread=.271f+.793f*level;
                            Vec upper=out.hinge(neck,step(scale(hinge,.034f*length),face,.007f*s),scale(breeze,.006f*length));
                            out.shaft(neck,upper,.009f*s,.007f*s,rind(husk,across,2));
                            Vec join=out.hinge(upper,step(scale(hinge,.011f*s),face,.033f*s),scale(breeze,.003f*s));
                            // The seed wall encloses the little pedicel.
                            // The filament must have a bearing even when
                            // the observer lies in its shedding plane.
                            Vec coat=blend(husk,pollen,.183f+.641f*level);
                            out.shaft(upper,join,.009f*s,.014f*s,rind(coat,across,2));
                            Vec blade=unit(step(scale(hinge,1.08f-spread*release),face,
                                                .179f+.724f*release*(1.17f-level)));
                            Vec lancet=unit(step(across,hinge,.18f*hand));
                            float reach=s*(.157f+.064f*grain()+.031f*age);
                            Vec point=out.hinge(join,scale(blade,reach),
                                 step(scale(breeze,.322f*reach),across,.131f*reach*out.flutter(join,t+k)));
                            Vec bow=step(step(blend(join,point,.5f),face,-.13f*reach),
                                         across,.12f*hand*reach);
                            leaf(join,point,bow,lancet,reach*(.104f+.038f*level),.002f*s,
                                 pollen,fibre,blend(fibre,dusk,.24f),turn,23);
                            neck=upper;
                        }
                    }
                }
                return;
            }
            // The fan has a woody basal heel and a pleated living ridge.
            // In dry air older wings bend toward the collar before their
            // margins shrivel. In open cool pockets paired hooks lift.
            float awake=limit(.11f+.781f*flush-.411f*trait.drought+.264f*d());
            s*=.91f+.19f*habit+.182f*age;
            Vec face=bearing(aim+1.57f+2.271f*(habit-.5f)+2.19f*trait.line.alignment+1.449f*(d()-.5f));
            Vec normal=cross3(up,face);
            Vec blade0=weather(blend({.283f,.365f,.253f},{.418f,.397f,.224f},trait.protection));
            Vec wax=weather(blend({.296f,.538f,.559f},{.793f,.681f,.378f},limit(habit-.21f+.469f*flush)));
            Vec tips=weather(blend({.624f,.348f,.214f},{.832f,.724f,.361f},.649f*age+.345f*pulse));
            Vec collar=step(root,up,.108f*s);
            out.shaft(buried,collar,.054f*s,.031f*s,rind(blade0,face,0));
            float neck=(.164f+.218f*age+.108f*awake)*s;
            float drift=hand*neck*(.244f+.34f*d());
            Vec elbow=out.hinge(collar,step(scale(up,.437f*neck),normal,drift*.724f),scale(breeze,.038f*s));
            Vec crown=out.hinge(elbow,step(scale(up,.563f*neck),face,hand*.216f*neck),scale(breeze,.058f*s));
            out.shaft(collar,elbow,.035f*s,.031f*s,rind(blade0,face,0));
            out.shaft(elbow,crown,.031f*s,.023f*s,rind(blade0,face,1));
            for(float sign:{-1.f,1.f}){
                Vec side=scale(face,sign);
                Vec point=out.hinge(collar,step(scale(normal,s*sign*(.229f+.247f*d())),up,.059f*s),
                                     scale(breeze,.059f*s));
                Vec bend=step(blend(collar,point,.5f),up,(.069f+.161f*age)*s);
                leaf(collar,point,bend,side,s*(.049f+.043f*d()),.004f*s,blade0,blend(blade0,wax,.32f),sterile,phase+sign);
            }
            // The fan grows in two whorls. Old basal leaves arch away
            // from the second bud. A shorter water-stressed plant folds
            // the older pair back down against the stem. Younger ones
            // can still open on the sunward side of the crown.
            float twist=d();
            float crease=limit(.092f+.731f*trait.protection-.36f*awake+
                               .39f*habit+.493f*(twist-.5f));
            float bowed=limit(.061f+.66f*age+.54f*flush-.432f*crease);
            int pairs=3+int(.391f+1.94f*age+.681f*d()+.48f*awake);
            float roll=(habit-.5f)*.919f+.436f*(d()-.5f);
            float reachBase=.283f+.193f*age+.239f*awake;
            float radius=.477f+.387f*age+.23f*awake+.097f*twist-.149f*sleep;
            Vec upper=unit(step(face,normal,hand*.262f));
            Vec cross=cross3(up,upper);
            float gap=.037f+.074f*habit;
            for(int j=0;j<pairs;++j){
                bool lower=j<2;
                float sign=j&1?-1.f:1.f;
                // The phyllotactic turn is strongest between whorls.
                // Lateral blades follow the same neighbouring wood.
                float wing=lower?sign:(pairs<4?0.f:2.f*(j-2)/(pairs-3)-1.f);
                Vec plane=lower?unit(step(face,normal,hand*(.931f+.8f*twist))):upper;
                Vec transverse=lower?cross3(up,plane):cross;
                float outside=wing*wing;
                float polar=lower?
                    sign*(.834f+.363f*bowed+.397f*crease+.169f*d())+.113f*roll:
                    wing*radius+roll+.164f*(d()-.5f);
                float rise=std::cos(polar),spread=std::sin(polar);
                Vec axis=step(scale(up,rise),plane,spread);
                float spin=lower?-.56f*sign:sign*(gap+.33f*d());
                Vec side=unit(step(step(scale(plane,rise),up,-spread),transverse,spin));
                float reach=s*(lower?reachBase+.283f*d():.601f+.257f*awake+.191f*d()-.207f*outside);
                float width=reach*(.088f+.056f*d()+.048f*awake-.031f*crease);
                Vec mount=lower?elbow:crown;
                float bend=out.flutter(mount,phase+polar);
                float shift=reach*hand*(.114f+.146f*habit-.071f*crease);
                float droop=reach*(lower?.106f+.195f*bowed:.014f+.046f*outside*bowed);
                // As the old whorl settles, its bent heel bears on the basal
                // collar. The rib cannot sag through that first joint.
                if(lower)droop=std::min(droop,reach*rise+.25f*neck);
                Vec flex=step(step(scale(axis,reach),transverse,shift),up,-droop);
                Vec point=out.hinge(mount,flex,
                         step(scale(breeze,reach*.183f),transverse,.079f*reach*bend));
                const float midSide=sign*reach*(.051f+.144f*d()),midUp=reach*(lower?.212f+.078f*d():.077f*outside);
                Vec mid=step(step(blend(mount,point,.5f),up,midUp),
                              transverse,midSide);
                Vec blade=blend(wax,blade0,(lower?.334f:.041f)+.173f*crease+.129f*outside);
                Vec end=blend(tips,sterile,(lower?.307f:.03f)+.33f*crease);
                if(lower||j!=2+(pairs-3)/2||age<.52f||awake<.22f){
                    leaf(mount,point,mid,side,width,.0019f*s,blade0,blade,end,phase+polar,22);
                    continue;
                }
                Vec tip=step(point,axis,-.037f*s);
                leaf(mount,tip,mid,side,width,.016f*s,blade0,blade,end,phase+polar,22);
                for(float h:{-1.f,1.f}){
                    float horn=s*(.084f+.092f*awake+.022f*d());
                    Vec arch=step(step(tip,axis,.718f*horn),side,h*.483f*horn);
                    Vec cusp=out.hinge(tip,step(scale(axis,horn),side,h*.224f*horn),
                                         scale(breeze,.061f*s));
                    Vec edge=unit(step(side,transverse,h*.397f));
                    leaf(tip,cusp,arch,edge,.024f*s,.001f*s,end,tips,wax,polar+h);
                }
                if(ripe){
                    Vec node=tip;
                    int beads=3+int(2.7f*pulse);
                    for(int i=0;i<beads;++i){
                        float t=(i+1.f)/beads,w=.05f*s;
                        Vec arm=step(scale(axis,w),transverse,w*hand*t*.479f);
                        Vec start=out.hinge(node,arm,scale(breeze,w*.219f));
                        out.shaft(node,start,.007f*s,.005f*s,rind(blade,side,2));
                        Vec ray=unit(step(transverse,side,(i&1)?1.05f:-1.05f));
                        Vec top=step(step(start,ray,.067f*s),axis,.048f*s);
                        Vec arc=step(blend(start,top,.5f),axis,.037f*s);
                        leaf(start,top,arc,side,.024f*s,.002f*s,tips,blend(tips,pollen,.764f),pollen,phase+t,12);
                        node=start;
                    }
                }
            }
            return;
        }
        Vec casing=blend(base,edge,rain?.299f:dry?.236f:.313f);
        uint32_t stipe=rind(casing,direction,0);
        // Old dry-country clones can keep just the paired basal
        // meristems. Leaf damage is held in the soil-seeded cohort.
        bool paired=dry&&trait.drought>.43f&&trait.clone>.434f;
        // The two meristems stand on a clear neck above the swollen
        // leaves. An enlarged shoulder carries their saturated mass.
        float exposed=1.f-limit(1.79f*dye.red+.57f*dye.wax);
        float turn=paired?3.14159265f+.133f*hand*habit:hand*(2.111f+.482f*habit);
        int count=paired?2:(layer==2?3:2)+int(age*1.61f)+(dry?1:0);
        float stature=dry?.42f:rain?.729f+.156f*wet:.964f;
        float rise=s*stature*(.74f+.271f*age);
        float r0=s*(dry?.032f:.021f);
        Vec buried=step(root,up,-std::min(.122f,.173f*size));
        Vec collar=step(root,up,rise*(dry?.111f:.18f)+trait.extension*s);
        out.shaft(buried,collar,r0*1.217f,r0,stipe);
        if(paired){
            // Four storage leaves are held apart by opposing shoulders.
            // Their outer surfaces carry only a small clear apical zone.
            // In drier air more of the apical shield stays opaque.
            // The paired shoot puts its wax investment on the storage
            // organ. Its long ribbons retain the local leaf pigments.
            blade=blend(blade,dye.apply(Vec{.171f,.274f,.162f}),.061f+.328f*exposed);
            edge=blend(edge,dye.apply(Vec{.265f,.343f,.178f}),.057f+.322f*exposed);
            base=blend(bark,blade,.43f);
            Dice buds{mixBits(seed^0x93d7a4c7u)};
            for(int j=0;j<4;++j){
                float angle=phase+.78539816f+j*1.57079633f;
                float ageBias=.5f+.5f*std::cos(angle-phase-.774f*hand);
                Vec front=bearing(angle);
                Vec arm=step(scale(front,(.134f+.036f*ageBias)*s),up,s*(.058f+.017f*buds()));
                Vec joint=out.hinge(collar,arm,scale(breeze,.011f*s));
                out.shaft(collar,joint,.022f*s,.017f*s,rind(casing,front,1));
                Vec axis=unit(step(up,front,.518f+.155f*buds()));
                // A short dome and a hanging body meet at one equator.
                // Keep the basal attachment on the end of the shoulder.
                float r=.962f*s*(.061f+.021f*buds())*(layer==1?.951f:1.f);
                float lower=s*(.097f+.058f*buds()+.029f*(1.f-ageBias));
                Vec center=step(joint,axis,lower);
                float window=.618f-.402f*trait.drought+.051f*buds();
                Vec lip=blend(blade,edge,.327f+.391f*buds());
                out.blister(center,axis,r,lower,window,rind(lip,front,2));
                // In this dry lineage the load is borne
                // by a ribbed shoulder and a projecting outer husk.
                // The husk curls away from the aperture, sheltering
                // the soft underside of each chamber.
                Vec side=cross3(up,front);
                Vec away=unit(step(front,axis,-dot3(front,axis)));
                Vec tilt=unit(step(side,away,hand*(.19f-.31f*ageBias)));
                float facing=limit(.53f*age+.47f*ageBias);
                Vec baseTone=blend(base,sterile,.21f+.331f*ageBias);
                Vec tipTone=blend(lip,pollen,.081f+.418f*facing);
                Vec bend=step(blend(collar,joint,.544f),side,hand*.021f*s);
                float half=s*(.043f+.037f*ageBias);
                Vec x=diff(bend,collar),y=diff(joint,bend),dx=blend(x,y,.5f);
                out.foil(collar,bend,tilt,.016f*s,half,baseTone,lip,angle,0.f,
                         step(x,diff(x,dx),.81f),dx,11);
                out.foil(bend,joint,tilt,half,.012f*s,lip,base,angle,.5f,dx,
                         step(y,diff(y,dx),.81f),11);
                Vec back=step(blend(joint,center,.623f),away,r*(1.337f+.241f*facing));
                float curl=1.537f+.529f*(1.f-ageBias);
                Vec rim=step(scale(axis,r*(1.103f+.754f*facing)),away,curl*r);
                float flick=out.flutter(center,angle);
                Vec point=out.hinge(center,step(rim,side,r*hand*.313f),
                                    step(scale(breeze,r*.21f),up,r*.25f*flick));
                float spread=r*(1.08f+.317f*(1.f-facing));
                Vec p=diff(back,joint),q=diff(point,back),tangent=blend(p,q,.5f);
                Vec lining=blend(lip,blade,.416f+.36f*facing);
                out.foil(joint,back,side,.014f*s,spread,baseTone,lining,angle,0.f,
                         step(p,diff(p,tangent),.886f),tangent,22);
                out.foil(back,point,side,spread,.0031f*s,lining,tipTone,angle,.5f,
                         tangent,step(q,diff(q,tangent),.781f),22);
            }
        }else if(dry){
            // Older, water-bearing organs remain attached to the basal
            // collar. Outward folds shade it over a much wider footprint
            // than the steep young growth. No new roots or surface marks.
            int scales=3+int(trait.drought*2.88f);
            Dice scalesD{mixBits(seed^0xf71abc71u)};
            for(int j=0;j<scales;j++){
                float a=phase+.831f+6.283185f*(j+.219f*scalesD())/scales;
                Vec ray=bearing(a),front=cross3(up,ray);
                float span=s*(.451f+.216f*scalesD())*(.691f+.151f*trait.drought);
                Vec shoulder=out.hinge(collar,step(scale(ray,span*.48f),up,span*(.382f+.217f*scalesD())),
                                        scale(breeze,.061f*span));
                Vec end=out.hinge(shoulder,step(scale(ray,span*.514f),up,span*(-.192f+.231f*scalesD())),
                                   scale(breeze,.112f*span));
                Vec side=unit(step(front,up,.39f*(scalesD()-.5f)));
                Vec dp=diff(shoulder,collar),dq=diff(end,shoulder),mid=blend(dp,dq,.5f);
                float half=span*(.171f+.109f*scalesD());
                Vec armour=blend(base,blade,.57f+.38f*scalesD());
                out.foil(collar,shoulder,side,.019f*s,half,base,armour,a,0.f,step(dp,diff(dp,mid),1.f),mid);
                out.foil(shoulder,end,side,half,.003f*s,armour,blend(edge,sterile,.54f),a,.5f,mid,step(dq,diff(dq,mid),1.f));
            }
        }
        Vec hinge=collar;
        float radius=r0;
        bool fertile=age>.68f&&d()<.84f;
        // A second whorl competes with the collector wings for
        // mechanical tissue, even before its fused seams can open.
        bool hood=fertile&&!rain&&!dry&&trait.moisture>.312f&&trait.clone>.363f;
        Dice tissue{mixBits(seed^0xb7b833d3u)};
        for(int i=0;i<count;++i){
            float t=(i+1.f)/count;
            float a=phase+turn*i+.197f*(d()-.5f);
            Vec radial=bearing(a),lateral=cross3(up,radial);
            // Older growth is downhill on an arched axis. The stipe
            // leaves a short bare interval between successive forks.
            float length=paired?rise*(i?.327f:.882f):rise*(dry?.621f:.819f)/count;
            Vec line=unit(step(step(up,direction,.189f-.331f*t),radial,dry?.18f:-.144f));
            Vec node=out.hinge(hinge,scale(line,length),scale(breeze,length*t*(dry?.23f:.71f)));
            float next=r0*std::sqrt(1.f-.893f*t);
            out.shaft(hinge,node,radius,next,stipe);
            float offset=s*(dry?.066f:rain?.135f:.197f)*(.71f+.43f*d());
            Vec elbow=out.hinge(node,scale(unit(step(radial,up,.334f+.672f*t)),offset),
                                  scale(breeze,offset*.414f));
            out.shaft(node,elbow,next*.753f,next*.467f,rind(blend(casing,blade,.59f),lateral,1));
            float inclination=paired?.284f+.173f*t+.159f*trait.drought:dry?.611f+.439f*trait.drought+1.718f*t-reserve*(.367f+.514f*t):rain?.079f+.567f*t:-.58f+1.47f*t;
            float reach=(paired?.677f+.026f*exposed+.066f*trait.drought:dry?.494f+.112f*trait.drought:rain?.458f:.492f)*s*(1.027f-.179f*t)*(.93f+.217f*d());
            if(hood)reach*=.958f;
            Vec rest=scale(unit(step(radial,up,inclination)),reach);
            // The swollen base turns the chord before wind bends it.
            // Neither the leaf age nor its rest length changes overnight.
            if(trait.rest>0.f){
                float closing=trait.rest*(dry?.198f:rain?.339f:.453f);
                closing*=(.791f+.209f*age)*(1.f-.334f*t);
                rest=scale(unit(blend(scale(rest,1.f/reach),up,closing)),reach);
            }
            float flutter=out.flutter(elbow,a);
            Vec tip=out.hinge(elbow,rest,step(scale(breeze,(dry?.141f:.489f)*reach),
                                               up,flutter*.123f*reach));
            Vec chord=diff(tip,elbow);
            Vec normal=unit(cross3(chord,lateral));
            float arc=paired?.159f:dry?.217f:rain?-.183f:.176f;
            float camber=arc*(.43f+t)+.052f*flutter+.056f*(tissue()-.5f);
            float flare=(paired?.191f+.037f*exposed:dry?.182f:rain?.296f:.269f)*(.933f+.166f*habit);
            float split=flare*(paired?.529f:dry?.496f:rain?.619f:.561f);
            float asymmetry=.116f*hand*(.47f+t)+.124f*(tissue()-.5f);
            Vec lime=scale(blade,(.78f+.296f*d())*(.87f+.216f*t));
            Vec cusp=blend(edge,blade,.228f+.354f*t);
            if(i==0&&age>.809f)cusp=blend(cusp,sterile,.66f);
            // The outer edges are load paths around an open slot. A
            // shared distal knot joins them. No overlapping cutout masks.
            Vec margins[2];
            float center=.411f+.153f*tissue();
            for(float sign:{-1.f,1.f}){
                Vec side=unit(step(lateral,normal,sign*(paired?.555f:dry?.683f:rain?.412f:.218f)+.161f*(tissue()-.5f)));
                Vec bow=add(scale(normal,camber*reach),scale(side,sign*flare*reach*(1.f+sign*asymmetry)));
                float half=reach*split*(1.f+sign*asymmetry);
                Vec mid=step(blend(elbow,tip,center),bow,1.f);
                margins[sign>0]=mid;
                Vec x0=scale(chord,.5f);
                Vec x1=step(scale(diff(mid,elbow),2.f),x0,-1.f);
                Vec x2=step(scale(diff(tip,mid),2.f),x0,-1.f);
                out.foil(elbow,mid,side,next*.337f,half,base,lime,a,0.f,x1,x0);
                out.foil(mid,tip,side,half,reach*.009f,lime,cusp,a,.5f,x0,x2);
            }
            // A transverse vascular bridge can carry a seed capsule
            // below the window. It joins the fixed crown of each branch
            // at a station retained by every level of curve refinement.
            if(rain&&t<.862f&&age>.459f){
                Vec knot=step(blend(margins[0],margins[1],.5f),normal,.016f*reach);
                Vec tangent=scale(chord,1.f/reach);
                for(auto anchor:margins)
                    out.fringe(anchor,knot,tangent,.026f*reach,.009f*reach,lime,cusp,a);
                Vec neck=knot;
                int fruit=2+int(age*2.26f);
                for(int j=0;j<fruit;++j){
                    float rank=(j+.5f)/fruit;
                    Vec down=out.hinge(neck,scale(up,-.076f*reach),scale(breeze,.034f*reach));
                    out.shaft(neck,down,.0061f*reach,.0046f*reach,rind(blend(lime,sterile,.39f),lateral,1));
                    Vec rib=bearing(a+turn*j);
                    Vec hanging=step(step(down,rib,.053f*reach),up,-reach*(.09f-.044f*rank));
                    Vec wing=unit(step(cross3(up,rib),rib,.384f*hand));
                    out.seed(down,hanging,wing,reach*(.032f-.018f*rank),sterile,blend(pollen,blade,rank),a+rank);
                    neck=down;
                }
            }
            // Hydathodes extend the common distal node into drip tips.
            // Dry-climate plants retain a short inward-facing spine.
            float spur=(paired?.073f:dry?.113f:rain?.239f:.339f)*reach;
            Vec tangent=unit(step(chord,normal,-reach*(.861f+camber)));
            Vec point=out.hinge(tip,scale(tangent,spur),scale(breeze,.667f*spur));
            out.fringe(tip,point,lateral,.039f*reach,.0003f,cusp,dry?sterile:lime,a);
            out.shaft(tip,blend(tip,point,dry?.762f:.481f),.007f*reach,.0019f*reach,rind(cusp,lateral,2));
            if(paired){
                // Strands of the oldest tissue persist beyond the stiff
                // terminal vein. Each loose end turns at two real joints.
                Dice fray{mixBits(seed^uint32_t(i?0x6911bc68u:0x4517de36u))};
                int laps=age>.56f?3:2;
                for(int k=0;k<laps;++k){
                    float roll=(k-.5f*(laps-1))*(.412f+.074f*fray());
                    float length=reach*(.173f+.114f*fray());
                    Vec along=unit(step(radial,lateral,roll));
                    Vec cross=unit(step(cross3(up,along),up,roll+.373f*flutter));
                    Vec arm=scale(unit(step(along,up,.266f-.382f*fray())),length*.507f);
                    Vec loop=out.hinge(tip,arm,scale(breeze,length*.143f));
                    Vec dip=scale(unit(step(along,up,-.472f-.513f*fray())),length*.493f);
                    Vec end=out.hinge(loop,dip,step(scale(breeze,length*.214f),up,flutter*length*.097f));
                    Vec dp=diff(loop,tip),dq=diff(end,loop),mid=blend(dp,dq,.5f);
                    Vec scar=blend(cusp,sterile,.391f+.327f*age);
                    float half=reach*(.021f+.017f*fray());
                    out.foil(tip,loop,cross,.008f*reach,half,cusp,scar,a+roll,
                             0.f,step(dp,diff(dp,mid),1.f),mid);
                    out.foil(loop,end,cross,half,half*.113f,scar,sterile,a+roll,
                             .5f,mid,step(dq,diff(dq,mid),1.f));
                }
            }
            if(!dry&&!rain&&t<.84f){
                // In deep shade an older lobe bears two downward
                // daughters. Their sheltered surfaces intercept lateral
                // light below the parent, each on its own flexible joint.
                Vec start=elbow;
                for(int j=0;j<2;++j){
                    float hand=(i+j)%2?1.f:-1.f;
                    Vec outer=unit(step(lateral,radial,-.273f*hand));
                    Vec side=unit(step(radial,up,.211f*hand));
                    Vec joint=out.hinge(start,step(scale(outer,reach*.17f*hand),up,-reach*.129f),
                                        scale(breeze,.071f*reach));
                    out.shaft(start,joint,.008f*reach,.005f*reach,rind(blend(casing,blade,.62f),radial,1));
                    Vec end=out.hinge(joint,step(scale(outer,reach*.077f*hand),up,-reach*(.32f+.109f*t)),
                                      scale(breeze,.187f*reach));
                    Vec along=scale(diff(end,joint),.5f);
                    Vec bend=scale(outer,reach*.113f*hand);
                    Vec center=add(add(joint,along),bend);
                    float half=reach*(.108f-.034f*t);
                    out.foil(joint,center,side,.003f*reach,half,base,lime,a+hand,0.f,step(along,bend,2.f),along);
                    out.foil(center,end,side,half,0.f,lime,cusp,a+hand,.5f,along,step(along,bend,-2.f));
                }
            }
            if(!rain&&!dry&&t<.731f&&age>.544f){
                // Under the older lobes, one or two suspended fertile
                // scales on a real link. Weight acts on the distal knot.
                Vec drop=out.hinge(tip,scale(up,-.158f*reach),scale(breeze,.047f*reach));
                out.shaft(tip,drop,.0072f*reach,.0046f*reach,rind(blend(sterile,cusp,.52f),radial,1));
                for(float sign:{-1.f,1.f}){
                    Vec scaleTip=step(step(drop,lateral,.066f*sign*reach),up,-reach*(.103f+.023f*sign));
                    out.seed(drop,scaleTip,unit(step(radial,lateral,sign*.616f)),
                             reach*.029f,sterile,pollen,a+sign);
                }
            }
            // The sheath wraps the insertion. Its old cuticle becomes
            // ochre where a mature lower blade peels from the stipe.
            Vec fork=unit(diff(elbow,node));
            for(float sign:{-1.f,1.f}){
                Vec collarTip=step(step(node,fork,offset*.59f),lateral,sign*next*1.83f);
                Vec side=unit(step(lateral,up,.696f*sign));
                Vec shell=blend(lime,sterile,limit(.66f*age-.433f*t));
                out.fringe(node,collarTip,side,next*.687f,.001f,shell,cusp,a+sign);
            }
            hinge=node;radius=next;
        }
        // Each carpel has two compartments. The basal cup is a rigid
        // seed cradle. A partly lignified pair of lips rotates at its
        // rim, keeping its length even under full wetting. The opening
        // responds to the same water load as the adjacent wind modes.
        Vec pole=unit(step(up,direction,.337f*hand));
        float length=(fertile?(dry?.252f:.219f):.099f)*s;
        Vec socket=out.hinge(hinge,scale(pole,length),scale(breeze,.428f*length));
        out.shaft(hinge,socket,radius,radius*.612f,rind(casing,direction,3));
        int cups=fertile&&rain?3:1;
        float ageGate=smooth1((age-.491f)*3.24f);
        float open=ageGate*smooth1((interception+.169f*wet-.126f)*1.71f);
        for(int j=0;j<cups;++j){
            Vec hub=socket;
            if(cups>1){
                Vec direction=bearing(phase+j*2.0943951f);
                // Leave enough room for both neighbouring collectors
                // to open in rain under opposing projected deflections.
                Vec axle=step(scale(direction,.108f*s),up,s*(.033f+.043f*tissue()));
                hub=out.hinge(socket,axle,scale(breeze,.024f*s));
                out.shaft(socket,hub,.0051f*s,.0033f*s,rind(blend(casing,edge,.58f),direction,3));
            }
            int sepals=fertile?(rain?8:dry?6:9):6;
            float aperture=s*(fertile?(rain?.032f:dry?.057f:.064f):.025f)*(.811f+.338f*tissue());
            if(hood)aperture*=.905f;
            float half=aperture*std::tan(3.14159265f/sepals);
            Vec axis=unit(step(up,direction,(rain?.109f:dry?.271f:.413f)*hand));
            Vec across=unit(cross3(axis,direction));
            Vec facing=cross3(across,axis);
            // In a moist shaded stand some lineages retain a second,
            // fused whorl above the pollen. Three of the ordinary sails
            // become load-bearing ribs. Openings between them remain free.
            Vec apex{},shade{};
            if(hood){
                apex=step(hub,axis,3.911f*aperture);
                shade=blend(sterile,blade,.617f);
                out.shaft(hub,apex,.133f*aperture,.061f*aperture,
                          rind(blend(sterile,pollen,.372f),facing,3));
            }
            for(int k=0;k<sepals;++k){
                float a=phase+k*6.283185307f/sepals;
                Vec radial=add(scale(facing,std::cos(a)),scale(across,std::sin(a)));
                Vec side=cross3(axis,radial);
                float wave=tissue()-.5f;
                Vec rim=step(step(hub,axis,aperture*(fertile?.837f:1.383f)),radial,aperture);
                float aspect=dot3(radial,facing)*hand;
                // The broad splash catcher has equal flutes. A dry
                // fruit overlaps short lips with longer weather seals.
                // In shade three long wings shade the escape channels.
                bool sail=!dry&&!rain&&k%3==0;
                bool guard=dry&&(k&1)==0;
                float sweep=fertile?(rain?-.366f+1.512f*open:
                           dry?(guard?-.343f:-.191f)+(guard?1.341f:1.824f)*open:
                           (sail?1.662f:1.181f)+.686f*aspect-.415f*open):-.401f;
                float span=fertile?(rain?.865f:dry?(guard?1.791f:1.283f):
                           (sail?1.693f:.883f)+.327f*aspect):1.383f;
                float theta=sweep+.194f*wave;
                Vec incline=step(scale(axis,std::cos(theta)),radial,std::sin(theta));
                // Flex only in this carpel's radial plane. A load along
                // the hinge is borne by the surrounding cup.
                Vec flex=step(breeze,side,-dot3(breeze,side));
                Vec lip=out.hinge(rim,scale(incline,span*aperture),scale(flex,aperture*(dry?.056f:.273f)));
                Vec nectar=blend(pollen,edge,.24f+.46f*wave);
                Vec cuticle=blend(blade,sterile,dry?.73f:rain?.22f:.41f);
                Vec vein=blend(edge,cuticle,dry?.332f:.193f);
                // A sealed ovule has a common apical knot. Mature walls
                // retain the same bowl, but end at the live valve hinge.
                // The radius and the half width follow the same quadratic,
                // so adjacent sectors share each edge even during refinement.
                float slope=half/aperture;
                Vec spine=scale(axis,aperture*(fertile?.837f:1.383f));
                Vec extent=scale(radial,2.f*aperture);
                out.foil(hub,rim,side,0.f,half,sterile,fertile?nectar:blade,slope,0.f,
                         add(spine,extent),spine,18);
                if(!fertile){
                    Vec apex=step(hub,spine,2.f);
                    out.foil(rim,apex,side,half,0.f,blade,vein,slope,.5f,
                             spine,diff(spine,extent),18);
                    continue;
                }
                if(hood){
                    // The single quadratic abscissa at the upper and
                    // lower corners carries the same apothem on all nine
                    // faces. A hanging eave terminates each roof panel.
                    float reach=aperture*(1.521f+.241f*age);
                    Vec descent=scale(axis,-1.057f*aperture);
                    Vec rimArm=scale(radial,reach);
                    Vec brow=add(add(apex,descent),rimArm);
                    // A loaded lobe drains along its rib. The free ends
                    // between supports narrow to six separate drip tips.
                    float fall=sail?.531f+.068f*wave:.339f+.131f*aspect+.177f*wave;
                    Vec drape=scale(axis,-aperture*fall);
                    float taper=sail?.563f+.091f*wave:.117f+.049f*aspect+.114f*wave;
                    float station=k+taper;
                    Vec bend=scale(radial,aperture*(sail?.056f:.143f+.067f*wave));
                    Vec overhang=add(add(brow,drape),bend);
                    Vec obverse=scale(side,-1.f);
                    Vec pale=blend(blade,dye.apply(Vec{.584f,.632f,.443f}),.497f);
                    Vec fringe=blend(vein,sterile,.329f);
                    float width=reach*slope;
                    out.foil(apex,brow,obverse,0.f,width,shade,pale,station,0.f,
                             step(descent,rimArm,2.f),descent,20);
                    out.foil(brow,overhang,obverse,width,width*taper,pale,fringe,station,.5f,
                             drape,step(drape,bend,2.f),20);
                    if(sail){
                        Vec arm=scale(diff(overhang,rim),.5f);
                        Vec flex=scale(radial,.124f*aperture);
                        Vec brace=add(add(rim,arm),flex);
                        float narrow=half*.216f;
                        out.foil(rim,brace,side,half,narrow,nectar,vein,a,0.f,
                                 step(arm,flex,2.f),arm);
                        out.foil(brace,overhang,side,narrow,half*.643f,vein,fringe,a,.5f,
                                 arm,step(arm,flex,-2.f));
                        continue;
                    }
                }
                Vec tangent=scale(diff(lip,rim),.5f);
                Vec keel=unit(cross3(side,tangent));
                float arch=(sail?.206f:guard?.086f:rain?.102f:.133f)*aperture;
                Vec ridge=step(step(rim,tangent,1.f),keel,arch);
                Vec foot=step(tangent,keel,2.f*arch);
                Vec tip=step(tangent,keel,-2.f*arch);
                float swell=half*(sail?1.017f:rain?.617f:guard?.515f:.634f);
                float tail=half*(sail?.337f:rain?.211f:guard?.081f:.179f);
                Vec shell=blend(vein,nectar,rain?.596f:guard?.33f:.71f);
                out.foil(rim,ridge,side,half,swell,nectar,shell,a,0.f,foot,tangent,12);
                out.foil(ridge,lip,side,swell,tail,shell,cuticle,a,.5f,tangent,tip,12);
                if(k%2==0){
                    Vec pod=step(step(hub,radial,.367f*aperture),axis,(dry?1.887f:.704f)*aperture);
                    out.seed(hub,pod,side,(dry?.244f:.181f)*aperture,sterile,pollen,a);
                }
            }
        }
    }
};
// A pressure leaf has a continuous waist between a suspended body
// and a short sunward dome. Both have the same radius and tangent there.
// They can be intersected without seams or distance-dependent facets.
struct Reservoir {
    static constexpr float crown=.849f;
    static constexpr float section=.962f;
    static void shadow(SunBrush& light,Vec mid,Vec axis,float r,float lower,float transmission){
        float m=dot3(axis,light.sun);
        Vec x=cross3(axis,light.sun);
        float h=std::sqrt(dot3(x,x));
        Vec side=h>.00001f?scale(x,1.f/h):light.a;
        Vec radial=cross3(light.sun,side);
        auto wing=[&](float length,float sign){
            // Exact projected semi-axes. The two shorter strips per
            // half have the same integral as the semi-ellipse. A ray
            // crosses the outside and inside of a closed tissue layer.
            float half=std::sqrt((length*h)*(length*h)+(r*m)*(r*m));
            float z=(length*length-r*r)*h*m/half;
            Vec rim=step(scale(radial,sign*half),light.sun,sign*z);
            Vec knee=step(mid,rim,.5f);
            float gain=2.299805f*transmission;
            light.stroke(mid,knee,side,r,.8660254f*r,gain);
            light.stroke(knee,add(mid,rim),side,.8660254f*r,0.f,gain);
        };
        wing(lower,-1.f);
        wing(crown*r,1.f);
    }
    static void render(const Garden& garden,const Blade& b,V center,V axis,V d,F pixel,V& color,F& depth){
        float r=b.radius,lower=b.length,upper=crown*r;
        F along=dot(d,center),cosine=dot(d,axis),axisMid=dot(axis,center);
        F square=dot(d,d);
        constexpr float dome=1.f/(crown*crown)-1.f;
        // The station of the spherical closest point tells which half
        // contains the actual minimum. If the entrance crosses the
        // join, the other quadratic has a real root before the waist.
        auto first=along*cosine>axisMid*square;
        F k=sel(first,F(dome),F(b.metric));
        F inv=1.f/hi(.000001f,square+k*sq(cosine));
        F near=(along+k*cosine*axisMid)*inv;
        V q=d*near-center;
        F h=dot(q,axis);
        F dist=dot(q,q)+k*sq(h)-r*r;
        F footprint=hi(.000001f,pixel*near);
        F half=hi(.0000001f,footprint*sqrtF(hi(.0000001f,dot(q,q)+k*(2.f+k)*sq(h))));
        auto possible=(near>0.f)&(dist<half)&(near-lower-r<depth*1.e6f);
        if(!any(possible))return;
        F t=near-sqrtF(hi(0.f,-dist)*inv);
        F sign=sel(first,F(-1.f),F(1.f));
        auto cross=possible&(dist<0.f)&(sign*(t*cosine-axisMid)>0.f);
        if(any(cross)){
            F other=sel(first,F(b.metric),F(dome));
            F gain=1.f/hi(.000001f,square+other*sq(cosine));
            F turn=(along+other*cosine*axisMid)*gain;
            V p=d*turn-center;
            F excess=r*r-dot(p,p)-other*sq(dot(p,axis));
            t=sel(cross,turn-sqrtF(hi(0.f,excess)*gain),t);
            k=sel(cross,other,k);
        }
        possible=possible&(t>.06f)&(t<depth*1.e6f);
        if(!any(possible))return;
        F alpha=mask(sat(.5f-.5f*dist/half)*b.fade,possible);
        V local=d*t-center;
        F height=dot(local,axis);
        V n=norm(local+axis*(height*k));
        F length=sat((height+lower)/(lower+upper));
        unsigned bits=b.rind;
        Vec raw={float(bits&127u)/127.f,float((bits>>7)&127u)/127.f,float((bits>>14)&127u)/127.f};
        V pigment=garden.dryLeaves(V(raw),b.drought);
        V paint=pigment*(.758f+.29f*length);
        F samples=r/hi(.000001f,pixel*t);
        auto resolved=possible&(samples>1.56f);
        if(any(resolved)){
            auto bearing=[&](int j){return float((bits>>j)&7u)-3.5f;};
            Vec roll=cross3(b.axis,{bearing(21),bearing(24),bearing(27)});
            if(dot3(roll,roll)<.00001f)
                roll=cross3(b.axis,std::abs(b.axis.y)<.9f?Vec{0,1,0}:Vec{1,0,0});
            Vec north=unit(roll),east=cross3(north,b.axis);
            F x=sel(resolved,dot(local,V(east))/r,F(0.f));
            F y=sel(resolved,dot(local,V(north))/r,F(0.f));
            F radial=sqrtF(hi(.000001f,sq(x)+sq(y)));
            F scale=1.f/hi(.057f,radial);
            F u=x*scale,v=y*scale;
            F longitudinal=sel(resolved,height/r,F(0.f));
            F surface=smooth(1.56f,9.f,samples);
            F clear=smooth(9.f,28.f,samples);
            F fine=smooth(27.f,84.f,samples);
            F finer=smooth(72.f,160.f,samples);
            F window=b.seed;
            V chart(4.21f*x+27.f*window,4.21f*y-9.16f*window,3.719f*longitudinal);
            F panel=noise(chart);
            F fleck=0.f,cell=0.f;
            if(any(resolved&(fine>0.f))){
                fleck=fine*noise(chart*3.94f+V(.71f*panel,.113f,.68f*panel));
                if(any(resolved&(finer>0.f)))
                    cell=finer*noise(chart*13.97f+V(fleck,.517f,panel));
            }
            // The alpine scale has three vascular bundles around a slit.
            // Five divide into paired collectors on the arid relatives.
            // Use Cartesian harmonics to keep the vessels continuous
            // through the azimuth join. All channels meet at the window.
            bool polar=(bits>>30)==3u;
            F band=polar?u*(4.f*sq(u)-3.f):u*(5.f+sq(u)*(-20.f+16.f*sq(u)));
            F side=polar?v*(3.f-4.f*sq(v)):v*(5.f+sq(v)*(-20.f+16.f*sq(v)));
            F wave=sine(5.3f*longitudinal+7.13f*window+.83f*panel);
            F arc=band+.136f*side*wave+.118f*panel;
            F mantle=smooth(.03f,.25f,radial);
            F spine=bell(5.63f*(arc-.93f));
            F fork=absF(side+.15f*panel)-(.41f+.264f*wave);
            F vein=bell(11.13f*fork)*sat(.58f+.62f*arc);
            F crossed=pow16(sat(sine(29.3f*longitudinal+3.1f*band+1.5f*panel)));
            F guide=mantle*sat(clear*(.43f*spine+.79f*vein)+fine*.23f*crossed);
            F throat=polar?sqrtF(hi(.000001f,sq(.77f*x)+sq(2.19f*y))):radial;
            F rim=throat-window-.057f*band*mantle-.146f*panel-.023f*fleck;
            F gate=surface*smooth(.28f,.61f,longitudinal);
            F lens=gate*smooth(.041f,-.044f,rim);
            F ring=gate*bell(23.f*rim);
            F scar=gate*bell(37.f*(rim-.116f));
            F pits=smooth(.23f,.58f,fleck+.47f*cell+.24f*panel)*fine;
            F pores=pow4(sat(.51f+.98f*cell+.26f*fleck))*finer;
            F reflectance=1.f+clear*(.26f*panel-.061f+.056f*band*mantle)
                +.146f*fleck+.161f*cell-.12f*pores;
            V wall=paint*reflectance;
            wall=mix(wall,V(.193f,.082f,.043f),sat(.37f*scar+.54f*pits));
            V lip=polar?V(.524f,.483f,.311f):V(.674f,.528f,.208f);
            wall=mix(wall,lip,sat(.664f*guide+.707f*ring));
            V inner=mix(V(.07f,.123f,.071f),V(.297f,.478f,.311f),
                        sat(.421f+.629f*panel+.46f*fleck+.417f*cell+.183f*vein));
            paint=mix(wall,inner,lens*(.836f-.191f*guide));
            V tangent=V(north)*u-V(east)*v;
            F relief=clear*mantle*(.057f*side+.093f*fork*vein+.043f*fleck);
            n=sel(resolved,norm(n+tangent*relief+axis*(.133f*scar-.081f*ring+.028f*cell)),n);
        }
        // Light entering a storage scale diffuses in living tissue.
        // The soft cuticle under the terminal window is glossier
        // than the mature sidewall, under the same sky field.
        F gloss=.31f+.283f*smooth(.488f,.856f,length);
        V power=foliage::flux.shade<1>(paint,n,-d,d*t,.74f+.26f*length,gloss);
        auto& contacts=foliage::branchLight;
        if(contacts.active){
            F pending=depth;
            contacts.lay(power,alpha,t,sel(alpha>.5f,t*1.e-6f,depth),pending);
        }else{
            color=foliage::flux.composite(color,power,alpha,t);
            depth=sel(alpha>.5f,t*1.e-6f,depth);
        }
    }
};
struct AlienDraw {
    Garden& garden;
    float fade,pixel;
    // Stems and water stores among the grass: the packed colour, seven bits each.
    uint32_t amid(uint32_t rind)const{
        const auto level=[&](int at){return float((rind>>at)&127u)*(1.f/127.f);};
        const Vec own=garden.among({level(0),level(7),level(14)});
        const auto code=[](float v){return uint32_t(.5f+127.f*std::clamp(v,0.f,1.f));};
        return (rind&~0x1fffffu)|code(own.x)|(code(own.y)<<7)|(code(own.z)<<14);
    }
    Vec hinge(Vec origin,Vec arm,Vec delta)const{
        return Wind::bendTo(origin,add(origin,garden.laid(arm)),delta);
    }
    float flutter(Vec p,float seed)const{return garden.currentWind.flutter(p,seed);}
    void blister(Vec center,Vec axis,float radius,float length,float window,uint32_t bark)const{
        auto& light=garden.brush;
        if(light.strength>0.f){
            Reservoir::shadow(light,center,axis,radius,length,fade);
            if(light.hidden)return;
        }
        auto before=garden.list.size();
        garden.addBlade(garden.view,center,axis,radius,length,fade,window,26);
        if(garden.list.size()!=before)garden.list[before].rind=garden.herbField?amid(bark):bark;
    }
    void shaft(Vec p,Vec q,float inner,float outer,uint32_t rind)const{
        Vec d=diff(q,p);
        float length=std::sqrt(dot3(d,d));
        if(length<.00003f)return;
        Vec axis=scale(d,1.f/length);
        if(garden.brush.strength>0.f){
            Vec side=cross3(axis,garden.sun);
            float area=dot3(side,side);
            side=area>.000001f?scale(side,1.f/std::sqrt(area)):unit(cross3(axis,std::abs(axis.y)<.9f?Vec{0,1,0}:Vec{1,0,0}));
            garden.brush.stroke(p,q,side,inner,outer,fade);
            if(garden.brush.hidden)return;
        }
        auto before=garden.list.size();
        garden.addBlade(garden.view,blend(p,q,.5f),axis,inner,.5f*length,fade,.5f,6,outer/inner);
        if(before!=garden.list.size())garden.list[before].rind=garden.herbField?amid(rind):rind;
    }
    // The solar footprint belongs to the physical membrane. Its
    // midrib is quadratic and the half width can swell between joints.
    // The width derivative drops out of the projected area because it
    // runs along the same side vector as the transverse differential.
    void silhouette(Vec p,Vec q,Vec side,float a,float b,float start,
                    Vec dp,Vec dq,float swell,int outline)const{
        auto& light=garden.brush;
        Vec chord=diff(q,p),arch=scale(diff(dp,dq),.5f);
        constexpr float scaleOfSky=SunBrush::rate;
        float x0=light.x0+scaleOfSky*dot3(p,light.a);
        float y0=light.y0+scaleOfSky*dot3(p,light.b);
        float z0=dot3(p,light.sun);
        float dx=scaleOfSky*dot3(chord,light.a),dy=scaleOfSky*dot3(chord,light.b);
        float ex=scaleOfSky*dot3(arch,light.a),ey=scaleOfSky*dot3(arch,light.b);
        float u=scaleOfSky*dot3(side,light.a),v=scaleOfSky*dot3(side,light.b);
        float j0=dx*v-dy*u,j1=ex*v-ey*u;
        float span=std::max(a,b);
        // The arch rises by a quarter of its vector, the swell adds its own width.
        const float widest=std::max(std::abs(a),std::abs(b))+std::abs(swell);
        if(light.misses(x0,y0,dx,dy,widest*std::abs(u)+.25f*std::abs(ex),widest*std::abs(v)+.25f*std::abs(ey)))return;
        float density=2.f*fade*light.strength;
        if(density*(std::abs(j0)+std::abs(j1))*span<.001f)return;
        float dz=dot3(chord,light.sun),ez=dot3(arch,light.sun),w=dot3(side,light.sun);
        float extent=std::max(std::abs(dx)+std::abs(ex),std::abs(dy)+std::abs(ey));
        int n=std::clamp(int(.567f*extent)+1,1,16);
        int m=std::clamp(int(2.08f*span*std::max(std::abs(u),std::abs(v))+1.1f),1,7);
        float unit=1.f/n,gain=density/(2*n*m);
        // Two Gauss points integrate the local cubic area exactly
        // except at a fold that crosses the star or a rounded tip.
        for(int j=0;j<n;++j)for(float at:{.2113248654f,.7886751346f}){
            float t=(j+at)*unit,lift=t*(1.f-t);
            float width=a+(b-a)*t+4.f*swell*lift;
            if(outline==12){
                float c=limit((start+.5f*t-.674f)*3.0674847f);
                width*=std::sqrt(limit(1.f-c*c));
            }
            float mass=width*gain*std::abs(j0+j1*(1.f-2.f*t));
            float cx=x0+dx*t+ex*lift,cy=y0+dy*t+ey*lift,cz=z0+dz*t+ez*lift;
            for(int i=0;i<m;++i){
                float s=((2*i+1.f)/m-1.f)*width;
                float x=cx+s*u,y=cy+s*v;
                if(x<light.xMin||y<light.yMin||x>=light.xMax-1||y>=light.yMax-1)continue;
                int ax=int(x),ay=int(y),offset=ay*SunBrush::side+ax;
                float h=cz+s*w;
                auto stamp=[&](int k,float area){
                    light.moments[k]+=area;
                    light.moments[SunBrush::count+k]+=h*area;
                    light.moments[2*SunBrush::count+k]+=h*h*area;
                };
                x-=ax;y-=ay;
                light.filled=true;
                light.touch(ax,ay);
                stamp(offset,mass*(1.f-x)*(1.f-y));
                stamp(offset+1,mass*x*(1.f-y));
                stamp(offset+SunBrush::side,mass*(1.f-x)*y);
                stamp(offset+SunBrush::side+1,mass*x*y);
            }
        }
    }
    void foil(Vec p,Vec q,Vec side,float a,float b,Vec low,Vec high,float seed,float u,Vec dp,Vec dq,int outline=11)const{
        if(garden.herbField&&outline==26){a*=.62f;b*=.62f;}      // a sedge among the grass has narrow leaves
        float strength=garden.brush.strength;
        float swell=outline==12?0.f:std::abs(a-b)*.25f;
        if(strength>0.f){
            silhouette(p,q,side,a,b,u,dp,dq,swell,outline);
            if(garden.brush.hidden)return;
            garden.brush.strength=0.f;
        }
        if(garden.herbField){low=garden.among(low);high=garden.among(high);}
        if(garden.tended)for(Vec* c:{&low,&high})if(c->y>c->x){c->x=std::max(c->x,.50f*c->y);c->z=std::min(c->z,.44f*c->y);}      // leaf green in a kept bed, as in sprout(); petals and straw keep their colour
        low=garden.dryLeaves(low);
        high=garden.dryLeaves(high);
        float pixels=std::max(a,b)*pixel;
        float coarse=smooth1((pixels-1.13f)*.47f);
        float fine=smooth1((pixels-6.f)*.21f);
        float extra=smooth1((pixels-34.f)/31.f);
        if(extra<.0001f)
            garden.curvedPatch(p,q,side,a,b,low,high,fade,seed,1,u,.5f,dp,dq,coarse,fine,swell,outline);
        else{
            Vec mid=step(blend(p,q,.5f),diff(dp,dq),.125f);
            Vec dm=step(scale(diff(q,p),1.5f),add(dp,dq),-.25f);
            Vec tone=blend(low,high,.5f);
            float radius=.5f*(a+b)+swell;
            garden.curvedPatch(p,mid,side,a,radius,low,tone,fade,seed,1,u,.25f,
                               scale(dp,.5f),scale(dm,.5f),1.f,extra,.25f*swell,outline);
            garden.curvedPatch(mid,q,side,radius,b,tone,high,fade,seed,1,u+.25f,.25f,
                               scale(dm,.5f),scale(dq,.5f),1.f,extra,.25f*swell,outline);
        }
        garden.brush.strength=strength;
    }
    void fringe(Vec p,Vec q,Vec side,float a,float b,Vec low,Vec high,float seed)const{
        garden.patch(p,q,side,a,b,low,high,fade,seed,1);
    }
    void seed(Vec p,Vec q,Vec side,float radius,Vec low,Vec high,float phase)const{
        garden.patch(p,q,side,radius,radius,low,high,fade,phase,3,0.f,1.f,{},{},4);
    }
};
