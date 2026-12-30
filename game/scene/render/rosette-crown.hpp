// Within Garden. A swollen stem carries one whorl of water
// stores, each with a separate cuticle, guard blade and receptacle.
struct Caudex {
    struct Bed {
        Vec normal;
        float lift;
    };
    static bool needsBed(Vec up,float zone,float marsh,float aridity,float patchiness,
                         heath::Dye<float> dye,uint32_t seed,int layer,float height){
        Dice cohort{mixBits(seed^0xa319d4e5u)};
        float water=cohort(),kind=cohort();
        bool basal=marsh<.24f&&water<aridity*(layer?.719f:.161f)&&(!layer||kind<.584f);
        if(!layer||(!basal&&aridity<=.43f))return basal;
        auto t=Colony::choose(up,zone,marsh,patchiness,aridity,dye,seed,layer,height);
        return (basal&&t.habit==Colony::absent)||(t.habit==Colony::vane&&aridity>.43f&&t.clone>.434f);
    }
    // A broad root plate cannot track an individual grain. Fit the
    // growth axis to two rings under the guard leaves and shoulder.
    // The survey uses the true planet radius and never the viewer.
    static Bed seat(Vec up,Vec bank,const double* dir,double radius,float size){
        Vec east=unit(cross3(std::abs(up.y)<.96f?Vec{0,1,0}:Vec{1,0,0},up));
        Vec north=cross3(up,east);
        constexpr float radii[]={.288f,.525f};
        Vec rays[8],slope[2]{};
        float height[2][8];
        for(int i=0;i<8;i++){
            float phase=i*.7853981634f;
            rays[i]=add(scale(east,std::cos(phase)),scale(north,std::sin(phase)));
        }
        float length=std::max(size,.001f);
        for(int j=0;j<2;j++)for(int i=0;i<8;i++){
            Vec q=scale(rays[i],size*radii[j]);
            Frame sample;
            sample.init(0,(dir[0]*radius+q.x)*1.e-6,(dir[1]*radius+q.y)*1.e-6,(dir[2]*radius+q.z)*1.e-6);
            float h=-sample.clearance/length;
            height[j][i]=h;
            slope[j]=step(slope[j],rays[i],.25f*h/radii[j]);
        }
        // Keep the basal grade. Only a higher outcrop can then
        // turn the shoot farther. A drop away from the crown has
        // no such leverage. Remaining relief extends the collar.
        Vec tilt=blend(bank,blend(slope[0],slope[1],.548f),.614f);
        for(int pass=0;pass<2;pass++){
            Vec pressure{};
            float stress=0.f;
            for(int j=0;j<2;j++)for(int i=0;i<8;i++){
                float excess=height[j][i]/radii[j]-dot3(tilt,rays[i])-.22f;
                float force=std::clamp(excess,0.f,1.3f);
                pressure=step(pressure,rays[i],force*force);
                stress+=force;
            }
            tilt=step(tilt,pressure,.754f/std::max(.754f,stress));
        }
        float residual=0.f;
        for(int j=0;j<2;j++)for(int i=0;i<8;i++){
            float q=height[j][i]-radii[j]*dot3(tilt,rays[i]);
            residual=std::max(residual,q-.121f*j);
        }
        // A sill just beyond the shoulder can still catch a
        // downwind leaf. Sample between the first two surveys'
        // spokes. Only the high side can lift the stock farther.
        float sill=0.f;
        for(int i=0;i<8;i++){
            float phase=(i+.5f)*0.7853981634f;
            Vec side=add(scale(east,std::cos(phase)),scale(north,std::sin(phase)));
            Vec q=scale(side,size*0.703f);
            Frame frame;
            frame.init(0,(dir[0]*radius+q.x)*1.e-6,(dir[1]*radius+q.y)*1.e-6,(dir[2]*radius+q.z)*1.e-6);
            float relief=-frame.clearance/length-0.703f*dot3(tilt,side);
            sill=std::max(sill,relief-0.142f);
        }
        float incline=dot3(bank,bank);
        float extension=.088f*incline/(.22f+incline)+std::clamp(.85f*(residual-.018f),0.f,.155f);
        // High roughness under the plate and at the edge can be
        // independent. Limit their sum by the length of the collar.
        extension=std::min(0.267f,extension+.92f*sill);
        return {unit(step(up,tilt,-.813f)),extension};
    }
    static void turn(const Bed& seat,Vec& up,Vec& east,Vec& north){
        Vec axis=seat.normal;
        east=unit(step(east,add(up,axis),-dot3(axis,east)/(1.f+dot3(up,axis))));
        north=cross3(axis,east);
        up=axis;
    }
    static uint32_t rind(Vec p,Vec pole,unsigned part){
        auto pigment=[](float v){return uint32_t(.5f+127.f*limit(v));};
        auto octant=[](float v){return uint32_t(4.f+3.5f*std::clamp(v,-1.f,1.f));};
        return pigment(p.x)|(pigment(p.y)<<7)|(pigment(p.z)<<14)|
               (octant(pole.x)<<21)|(octant(pole.y)<<24)|(octant(pole.z)<<27)|(part<<30);
    }
    template<class Rig>
    static void grow(Rig& out,Vec root,Vec up,Vec east,Vec north,Vec breeze,float size,
                     float shade,Dice dice,int layer,Vec site,float patch,float moisture,
                     float stress,heath::Dye<float> dye,float extension=0.f){
        float phase=dice()*6.283185307f;
        bool spear=dice()<.547f;
        float age=dice(),vigor=dice(),tint=dice();
        float line=Colony::bed(site,201147.f,0xaceb463du);
        float front=Colony::bed(site,918277.f,0x154ad123u);
        float cold=smooth1((dye.red+.48f*dye.wax-.111f)*2.12f);
        float compact=limit(.53f*stress+.54f*cold-.171f*moisture+.39f*(1.f-line));
        float hydration=limit(.52f+.53f*moisture-.57f*stress+.18f*patch+.183f*vigor);
        // Dry faults carry a flush of short translucent windows. Farther
        // down a drainage line the vascular tissue reaches the leaf tip.
        bool crest=cold>.491f;
        bool clasp=!crest&&line+.312f*(vigor-.5f)+.387f*patch>.509f;
        float protect=.73f*compact+.27f*(1.f-hydration);
        float s=size*(layer==0?.787f:.877f)*(.833f+.184f*vigor+.055f*age);
        float lift=s*(.067f+.041f*age+extension);
        float trunk=s*(.079f+.119f*hydration+(clasp?.092f:0.f));
        float side=.044f+.143f*patch+.109f*(shade-.5f);
        auto bearing=[&](float a){return add(scale(east,std::cos(a)),scale(north,std::sin(a)));};
        constexpr auto star=::ephemeris::polar;
        Vec pole=biosphere::seasonal()?Vec{float(star.x),float(star.y),float(star.z)}:Vec{0,1,0};
        Vec light=step(scale(cross3(pole,site),.339f),pole,-dot3(pole,site));
        light=step(light,site,-1.47f);
        float aspect=std::atan2(dot3(north,light),dot3(east,light));
        float heading=aspect+(phase-3.141592654f)*(.41f+.47f*age)+1.54f*(line-.5f);
        Vec direction=bearing(heading);
        Vec cork=blend({.134f,.088f,.061f},{.279f,.215f,.141f},tint);
        Vec skin=dye.apply(blend({.113f,.286f,.131f},{.268f,.523f,.208f},
                                   limit(.463f*hydration+.317f*tint+.174f*front)));
        Vec seal=blend({.478f,.287f,.139f},{.582f,.486f,.242f},line);
        Vec glaucous=blend({.277f,.371f,.304f},{.433f,.526f,.442f},vigor);
        Vec pulp=blend(skin,glaucous,limit((spear?.38f:.17f)+.237f*front-.223f*cold));
        Vec ember=blend({.341f,.118f,.062f},{.682f,.328f,.138f},.47f*front+.53f*tint);
        Vec bud=blend(skin,seal,protect*.47f);
        Vec core=blend(cork,pulp,.41f+.16f*hydration);
        Vec heel=step(root,up,-std::min(.12f,.29f*size));
        Vec collar=step(root,up,lift);
        Vec foot=collar;
        float radius=.053f*s;
        out.shaft(heel,collar,radius*1.179f,radius,rind(cork,east,0));
        int stems=(spear?6:5)+int(2.94f*age);
        float pitch=6.283185307f/stems;
        // A helical sleeve carries each store on a short arm. The
        // base faces the same light field as the crown. On the
        // shaded side a cohort of newly unfurled scales stays low.
        float sway=clasp?.16f:crest?.084f:.33f;
        float start=dice()*6.283185307f;
        float winding=front>.5f?1.f:-1.f;
        Vec terminal=step(up,direction,.28f*(vigor-.5f));
        for(int i=0;i<stems;++i){
            float turn=heading+pitch*i+pitch*.167f*(dice()-.5f);
            float sun=.5f+.5f*std::cos(turn-heading);
            float crown=.5f+.5f*std::cos(turn-start);
            float young=limit(.614f*crown+.127f*sun+.279f*dice());
            float folded=smooth1((.515f*young+.385f*sun+.34f*(1.f-age)-.316f)*1.679f);
            float tall=crest?.316f*young:clasp?.389f+.36f*young:.943f*young;
            float drift=limit(.61f*front+.29f*(1.f-tall)+.263f*dice());
            float order=(i+.41f)/stems;
            float lift=trunk/stems;
            Vec joint=out.hinge(foot,step(scale(up,lift),direction,side*lift),
                                 scale(breeze,.061f*lift*order));
            float next=radius*(.921f-.031f*order);
            out.shaft(foot,joint,radius,next,rind(core,direction,1));
            Vec ray=bearing(turn),arc=cross3(up,ray);
            float scaleR=1.f+.143f*std::cos(turn-heading+1.031f);
            float reach=(.159f+.047f*drift+.029f*dice())*s*scaleR*(1.f-.207f*folded);
            Vec pad=out.hinge(foot,step(scale(ray,reach),up,(.314f+.414f*young)*reach),
                               scale(breeze,.037f*reach));
            // An internode curls as the leaf unfolds. The vascular
            // bundle, sheath and end of the storage blade share knots.
            float bend=winding*reach*(.101f+.064f*drift);
            Vec knot=step(step(blend(foot,pad,.562f),arc,bend),up,reach*(.146f-.214f*young));
            float jointR=s*(.0091f+.0068f*young);
            Vec skin0=blend(core,cork,.141f+.266f*sun);
            Vec skin1=blend(bud,glaucous,.098f+.104f*folded);
            out.shaft(foot,knot,jointR*1.419f,jointR,rind(skin0,arc,1));
            out.shaft(knot,pad,jointR,jointR*(.71f+.233f*hydration),rind(skin1,arc,1));
            Vec tilt=unit(step(arc,up,winding*(.68f*young-.34f)));
            Vec leader=diff(knot,foot),tail=diff(pad,knot),neck=blend(leader,tail,.5f);
            float wrap=reach*(.197f+.12f*folded+.111f*line);
            Vec rib=blend(skin1,pulp,.17f+.54f*drift);
            out.foil(foot,knot,tilt,.012f*s,wrap,skin0,rib,turn,0.f,
                     step(leader,diff(leader,neck),.82f),neck,11);
            out.foil(knot,pad,tilt,wrap,.009f*s,rib,core,turn,.5f,neck,
                     step(tail,diff(tail,neck),.82f),11);
            float longAxis=(.198f+.165f*dice()+.079f*drift)*s*scaleR*(1.f-.408f*folded);
            float thickness=s*(spear?.046f:.066f)*(.811f+.297f*dice()+.19f*hydration)*(1.f-.314f*folded);
            Vec rest=unit(step(ray,up,.19f+.273f*young+1.961f*tall*tall));
            Vec arm=out.hinge(pad,scale(rest,longAxis),step(scale(breeze,.081f*longAxis),
                up,.042f*longAxis*out.flutter(pad,turn)));
            Vec axis=unit(diff(arm,pad));
            float old=limit(.51f*(1.f-young)+.39f*stress+.273f*age+.191f*dice());
            float retreat=smooth1((old-.494f)*2.616f);
            Vec wax=blend(pulp,seal,.36f*retreat+.21f*cold);
            Vec garnet=blend(wax,ember,limit(.08f+.39f*retreat+.31f*cold+.22f*sun));
            Vec cuticle=blend(core,wax,.141f+.779f*dice());
            Vec tissue=blend(wax,garnet,limit(.191f+.51f*retreat+.381f*sun));
            Vec veins=unit(step(arc,up,sway*(dice()-.5f)));
            float window=.29f+.227f*hydration+.096f*young+.071f*dice();
            out.blister(arm,axis,thickness,longAxis,window,rind(tissue,veins,crest?3:2));
            // A second lobe cups the underside, leaving the apical
            // window open. The support follows both ends in a gust.
            Vec normal=unit(cross3(axis,arc));
            float husk=1.241f+.572f*drift;
            Vec back=step(blend(pad,arm,.711f),normal,-husk*thickness);
            float overhang=.087f+.18f*old+.072f*dice();
            float wing=longAxis*overhang;
            Vec tip=step(arm,axis,thickness+wing);
            float droop=clasp?.112f-.479f*sun:crest?.21f:.511f*drift;
            Vec along=step(scale(normal,-thickness*(1.419f+droop)),arc,(.094f-dice()*.188f)*longAxis);
            Vec point=out.hinge(arm,add(diff(tip,arm),along),scale(breeze,.047f*longAxis));
            float width=s*(.059f+.035f*drift+.032f*dice())*scaleR*(1.f-.183f*folded);
            Vec low=blend(cork,wax,.417f+.449f*young);
            Vec edge=blend(tissue,seal,.276f+.217f*dice());
            Vec end=blend(edge,ember,.619f*retreat);
            Vec p=diff(back,pad),q=diff(point,back),tangent=blend(p,q,.5f);
            out.foil(pad,back,veins,.013f*s,width,low,cuticle,turn,0.f,
                     step(p,diff(p,tangent),.71f),tangent,22);
            out.foil(back,point,veins,width,.002f*s,cuticle,end,turn,.5f,tangent,
                     step(q,diff(q,tangent),.74f),22);
            // Once the wing has lifted clear, its weathered outer
            // fibres curl toward the blade, away from the aperture.
            if(spear&&retreat>.271f){
                float spike=s*(.049f+.087f*retreat);
                Vec hook=out.hinge(point,scale(unit(step(normal,axis,.81f+young)),spike),
                                    scale(breeze,spike*.734f));
                out.fringe(point,hook,veins,width*.209f,.0002f,end,cork,turn);
                out.shaft(point,hook,width*.067f,.00036f,rind(end,arc,1));
            }
            foot=joint;radius=next;
        }
        bool set=layer>0&&age>.61f&&front+.437f*vigor>.58f;
        // The flowering axis divides at its last two nodes. Ripe seed
        // chambers subtend the spent flower and keep a translucent crown.
        if(!set){
            float len=s*(.074f+.098f*hydration+.047f*vigor);
            Vec arm=out.hinge(foot,scale(unit(terminal),len),scale(breeze,len*.093f));
            Vec axis=unit(diff(arm,foot));
            Vec terminalSkin=blend(pulp,seal,.431f*protect);
            out.blister(arm,axis,s*(.034f+.021f*hydration),len,.27f,rind(terminalSkin,east,3));
        }else{
            Vec elbow=out.hinge(foot,step(scale(up,.391f*s),direction,.257f*s),scale(breeze,.176f*s));
            Vec head=out.hinge(elbow,step(scale(up,s*(.317f+.283f*hydration)),direction,-.177f*s),scale(breeze,.241f*s));
            float stem=s*.0171f;
            out.shaft(foot,elbow,radius,stem,rind(bud,direction,1));
            out.shaft(elbow,head,stem,.56f*stem,rind(bud,direction,2));
            int ears=2+int(3.f*vigor);
            for(int i=0;i<ears;++i){
                float t=(i+1.f)/ears;
                Vec base=blend(elbow,head,.126f+.874f*t);
                Vec ray=bearing(phase+2.39996323f*i);
                Vec arm=unit(step(ray,up,.131f+1.226f*t));
                Vec axis=unit(step(arm,up,.137f+.269f*age));
                float len=s*(.067f+.034f*dice());
                Vec join=out.hinge(base,scale(arm,len),scale(breeze,len*.461f));
                out.shaft(base,join,.65f*stem,.427f*stem,rind(bud,ray,1));
                Vec tip=step(join,axis,len);
                Vec tone=blend(ember,bud,.16f+.481f*t);
                out.blister(tip,axis,s*(.021f+.011f*dice()),len,.36f,rind(tone,ray,2));
            }
        }
    }
};
