// Within Garden. The same three-ranked rhizome sends a pendant
// raceme above flooded ledges and an upright pair into the wind
// on dry, open benches. Seed order and occupancy stay with sprout.
struct MarshLeaf {
    template<class Rig>
    static void grow(Rig& out,Vec root,Vec up,Vec east,Vec north,Vec breeze,
                     float size,Vec site,heath::Dye<float> dye,float patchiness,
                     float stress,float marsh,float phase,Dice d,bool wet){
        auto spin=[&](float a){return add(scale(east,std::cos(a)),scale(north,std::sin(a)));};
        float kin=Colony::bed(site,201147.f,0xaceb463du);
        float stand=Colony::bed(site,918277.f,0x154ad123u);
        float lagoon=limit((marsh-.164f)*1.36f);
        float water=wet?.69f+.31f*lagoon:.23f*lagoon;
        float age=limit(.526f*d()+.363f*stand+.267f*kin-.052f);
        float reserve=limit(.43f*water+.51f*(1.f-stress)+.22f*stand-.13f*patchiness);
        float cure=smooth1(limit(.41f*age+.61f*(1.f-reserve)+.381f*stress));
        float bend=kin>.5f?1.f:-1.f;
        Vec spine=spin(phase);
        Vec heart=dye.apply(blend({.103f,.177f,.061f},{.243f,.322f,.126f},kin));
        Vec skin=dye.apply(blend({.148f,.351f,.181f},{.477f,.566f,.152f},.39f*stand+.61f*kin));
        Vec young=blend(skin,{.393f,.592f,.207f},.21f+.29f*reserve);
        Vec older=blend(skin,{.577f,.448f,.157f},.69f*cure);
        Vec parchment=blend({.486f,.316f,.126f},{.858f,.692f,.392f},.63f*cure+.17f*stand);
        Vec grain=blend({.253f,.322f,.119f},{.627f,.247f,.083f},age);
        auto rind=[](Vec tint,Vec collar,unsigned part){
            auto pigment=[](float v){return uint32_t(.5f+127.f*limit(v));};
            auto octant=[](float v){return uint32_t(4.f+3.5f*std::clamp(v,-1.f,1.f));};
            return pigment(tint.x)|(pigment(tint.y)<<7)|(pigment(tint.z)<<14)|
                   (octant(collar.x)<<21)|(octant(collar.y)<<24)|(octant(collar.z)<<27)|(part<<30);
        };
        // Two halves share both the central tangent and the width of
        // the vascular bundle. The collector opens from a short sheath.
        auto blade=[&](Vec start,Vec mid,Vec end,Vec side,float width,
                       Vec foot,Vec lip,float mark){
            Vec joint=scale(diff(end,start),.5f);
            Vec rise=diff(scale(diff(mid,start),2.f),joint);
            Vec fall=diff(scale(diff(end,mid),2.f),joint);
            Vec color=blend(foot,lip,.72f);
            out.foil(start,mid,side,.53f*width,width,foot,color,mark,0.f,rise,joint,26);
            out.foil(mid,end,side,width,.013f*width,color,lip,mark,.5f,joint,fall,26);
        };
        Vec base=step(root,up,-.064f*size);
        Vec crown=step(root,up,.067f*size);
        out.shaft(base,crown,.034f*size,.019f*size,rind(heart,spine,0));
        int leaves=(wet?9:6)+int(3.681f*reserve+1.814f*d());
        for(int i=0;i<leaves;i++){
            float rank=(i+.391f*d())/leaves;
            float old=smooth1(rank);
            float mark=phase+2.0943951f*(i%3)+bend*(.234f+.237f*stand)*(i/3)+.29f*(d()-.5f);
            Vec radial=spin(mark);
            Vec side=unit(step(cross3(radial,up),radial,bend*(.231f+.42f*rank)));
            Vec start=blend(root,crown,.946f-.702f*rank);
            float arm=size*(.581f+.457f*d())*(.816f+.064f*water);
            // Shorter levers face uphill where the raised rock
            // would otherwise catch an old blade in a gust.
            float bank=smooth1(limit(6.83f*dot3(radial,site)));
            float gravel=smooth1((patchiness+.016f)*2.86f);
            float curl=wet?0.f:old*(.149f+.217f*stress+.574f*gravel);
            float rise=arm*(.974f-(.21f-.081f*bank)*old+.237f*curl);
            float spread=arm*((.111f+(.422f-.368f*water)*old+.116f*d())*(1.f-.216f*water))*
                         (1.f-.463f*bank)*(1.f-.69f*curl);
            float fold=arm*(.542f-.183f*old+.109f*curl);
            Vec stem=step(scale(up,fold),radial,spread*(.141f+.121f*old));
            Vec outer=step(step(scale(up,rise),radial,spread),side,bend*arm*.064f);
            Vec mid=out.hinge(start,stem,scale(breeze,.121f*arm));
            Vec end=out.hinge(mid,diff(outer,stem),scale(breeze,arm*((wet?.213f:.148f)+.097f*d())));
            float width=(wet?.0229f-.003f*size:.0065f+.0101f*size)*(.74f+.59f*d());
            Vec tint=blend(young,older,old);
            tint=wet?Vec{tint.x*.784f,tint.y*.831f,tint.z*.802f}:step(tint,Vec{.036f,.039f,.12f},.33f);
            blade(start,mid,end,side,width,blend(heart,skin,.28f),scale(tint,.88f+.26f*d()),mark);
        }
        // Each joint carries its descendants through the same gust.
        // On wet banks the terminal internode rolls over, exposing
        // the individual seed sacs beneath its sheltering bract.
        int shoots=1+int(age+.53f*d()+.149f*(1.f-water));
        for(int i=0;i<shoots;i++){
            float heading=phase+i*(2.0943951f+.514f*d())+.473f*(stand-.5f);
            Vec ray=spin(heading),side=cross3(ray,up);
            float head=smooth1((.83f*age+.374f*stand+.239f*kin-.312f)*1.47f);
            float h=size*(1.043f+.174f*age+.187f*d()-.096f*float(i));
            float drift=h*(.127f+.193f*d()-.081f*water);
            Vec knee=out.hinge(crown,step(scale(up,.49f*h),ray,.243f*drift),scale(breeze,.133f*h));
            Vec elbow=out.hinge(knee,step(scale(up,.328f*h),ray,.371f*drift),scale(breeze,.202f*h));
            Vec shoulder=out.hinge(elbow,step(scale(up,.093f*h),ray,.291f*drift),scale(breeze,.067f*h));
            Vec end=out.hinge(shoulder,step(scale(up,.044f*h),ray,(.184f+.22f*head)*drift),scale(breeze,.038f*h));
            out.shaft(crown,knee,.0108f*size,.0082f*size,rind(skin,ray,1));
            auto huskTone=rind(blend(skin,parchment,.248f),ray,1);
            out.shaft(knee,elbow,.0082f*size,.0068f*size,huskTone);
            out.shaft(elbow,shoulder,.0068f*size,.0061f*size,huskTone);
            out.shaft(shoulder,end,.0061f*size,.0051f*size,huskTone);
            Vec start=blend(knee,elbow,wet?.284f:.461f);
            Vec curl=wet?step(scale(ray,.80f),side,-.60f):ray;
            Vec middle=step(step(start,up,.115f*h),curl,-.047f*h);
            Vec point=out.hinge(middle,step(scale(curl,-.113f*h),up,.051f*h),scale(breeze,.123f*h));
            blade(start,middle,point,side,.021f*size,skin,young,heading+.432f);
            float reach=(.159f-.04f*water+.081f*kin)*size;
            float droop=.703f+.294f*kin-.467f*water-.647f*water*head;
            Vec run=unit(step(scale(up,droop),ray,.293f+.596f*water));
            Vec tip=out.hinge(end,scale(run,reach),scale(breeze,.134f*reach));
            Vec axis=unit(diff(tip,end));
            Vec vent=unit(cross3(axis,side));
            Vec rimSide=unit(cross3(vent,axis));
            Vec middleRib=step(blend(tip,end,.5f),vent,-.103f*reach);
            Vec peak=step(middleRib,vent,-.108f*reach);
            blade(end,peak,tip,rimSide,(.031f-.008f*head)*size,skin,blend(young,parchment,head),heading+3.317f);
            auto stemTone=rind(older,ray,2);
            out.shaft(end,middleRib,.0051f*size,.004f*size,stemTone);
            out.shaft(middleRib,tip,.004f*size,.0018f*size,stemTone);
            if(head<.134f)continue;
            const int count=2+int(.271f*kin+head*2.076f);
            Vec husk=blend(young,blend(grain,parchment,.476f*kin),.118f+.864f*head);
            float radius=(.149f+.059f*head)*reach/count;
            for(int j=0;j<count;j++){
                float sign=j&1?-1.f:1.f;
                float t=(j+.67f)/count;
                Vec base=t<.5f?blend(end,middleRib,t+t):blend(middleRib,tip,t+t-1.f);
                Vec ward=unit(step(step(vent,rimSide,.642f*sign),axis,.097f+.272f*t));
                float len=radius*(1.68f+.602f*age+.72f*d());
                Vec stalk=out.hinge(base,scale(ward,.91f*radius),scale(breeze,.177f*radius));
                out.shaft(base,stalk,.226f*radius,.147f*radius,rind(older,ray,2));
                Vec pendant=unit(diff(stalk,base));
                out.blister(step(stalk,pendant,len),pendant,radius,len,.126f+.068f*age,rind(blend(husk,parchment,.311f*t),ray,3));
            }
        }
    }
};
