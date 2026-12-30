#pragma once
namespace peri::metropolis {
struct Strand:Corpus {
    // All columns are set to the outside of the public through routes.
    // Recessed entries come from a surveyed pedestrian stop, never a
    // random position in a shopfront texture.
    void arcadeFace(const Axes& a,double w,double h,Legend name,int n,bool formal){
        const int road=n%3==0?patina:n%3==1?iron:bronze;
        const int shade=n%4==0?brick:n%4==1?patina:n%4==2?bronze:rust;
        const int limestoneBand=n%3==1?limestone:enameled;
        const int panels=std::max(3,int(w/4.61));
        const double pitch=(w-.64)/panels;
        // Projecting frames conceal the slab at each end. The deep
        // commercial soffit and the thinner upper cornice stay separate.
        box(a,road,{0,4.061,.36},{w+.31,.632,1.34});
        box(a,limestoneBand,{0,4.52,.62},{w+.57,.278,2.08});
        box(a,bronze,{0,4.213,1.306},{w+.49,.18,.38});
        box(a,gunmetal,{0,3.8,1.023},{w+.34,.092,.331});
        box(a,warm,{0,3.746,1.03},{w-.24,.052,.086});
        box(a,road,{0,.318,.054},{w,.646,.618});
        for(int i=0;i<=panels;i++){
            const double x=(i-panels*.5)*pitch;
            if(std::abs(x)<1.747)continue;
            box(a,road,{x,1.959,.298},{.174,3.898,.371});
            box(a,bronze,{x,2.126,.506},{.049,3.016,.136});
            box(a,limestone,{x,.37,.31},{.47,.74,.671});
            box(a,enameled,{x,3.514,.36},{.336,.483,.52});
        }
        box(a,iron,{0,2.77,.223},{w,.123,.462});
        for(double s:{-1.,1.}){
            double x=s*.48*w;
            box(a,limestoneBand,{x,2.167,.463},{.642,4.31,.947});
            box(a,road,{x,3.326,.62},{.861,.183,1.21});
            box(a,road,{x,.44,.621},{.749,.91,1.046});
            auto lamp=a.shift({x,0,1.28});
            shaft(lamp,iron,{0,2.51,.231},{0,2.51,-.412},.04);
            drum(lamp,warm,2.69,.351,.127,.127);
            drum(lamp,bronze,2.93,.112,.187,.187);
        }
        // Curved acrylic awnings consist of three ribs. End plates follow
        // the slope, with a shallower storefront valance over the opening.
        for(int j=0;j<2;j++){
            auto bay=a.shift({(j?1.:-1.)*(w*.224+1.24),0,0});
            double width=w*.428-1.42;
            if(width<1)continue;
            for(int k=0;k<3;k++){
                const double y[]={3.53,3.437,3.112,2.737};
                const double z[]={.36,1.181,1.83,2.31};
                strut(bay,shade,{0,y[k],z[k]},{0,y[k+1],z[k+1]},.077,width);
                parts.back().origin=-32003;
                for(double s:{-1.,1.})
                    shaft(bay,bronze,{s*width*.5,y[k],z[k]},{s*width*.5,y[k+1],z[k+1]},.063);
            }
            box(bay,shade,{0,2.691,2.301},{width,.226,.069});
            box(bay,enameled,{0,2.588,2.309},{width,.047,.061});
            if(width>4){
                for(double s:{-1.,1.})
                    shaft(bay,iron,{s*width*.411,2.26,.322},{s*width*.411,2.774,2.256},.031);
            }
        }
        if(formal){
            int bays=static_cast<int>(w/8.1);
            for(int j=0;j<bays;j++){
                double x=(j-.5*(bays-1))*8.1;
                box(a,iron,{x,8.231,.348},{.314,7.77,.694});
                box(a,patina,{x,5.246,.733},{1.176,.859,1.272});
                box(a,enameled,{x,10.631,.414},{8.074,.243,1.52});
                box(a,bronze,{x,10.491,.617},{8.033,.125,1.431});
            }
            sign(a,name,{0,5.27,1.589},8.022,1.048);
            box(a,iron,{0,5.077,1.196},{8.341,1.462,.578});
        }
        auto door=a.shift({0,0,.373});
        hatch(door,name,w<13);
    }
    void fabric(Key i){
        namespace waterfront=civic::haven;
        const auto& q=waterfront::areas[i];
        const auto& d=waterfront::details[i];
        if(q.use==Use::Garden||q.use==Use::Quay||q.district==0)return;
        auto a=Axes{metres(q.centre)}.yaw(d.face<0?tau*.5:0.);
        double w=q.width,b=q.depth,h=q.height;
        int n=d.style;
        identity=21+seed(i,34)%431;
        if(q.district==8){
            constexpr Legend names[]={shipping,harborFish,customs,coaster,moor,porter,fishbar,tea,metropolis::wing};
            auto legend=names[std::clamp(int(std::lround((a.base.x+232.33)/96.)),0,8)];
            // The operator enters from land. Public facing glass and shops
            // open to the covered arcade on the water side.
            const auto back=a.yaw(tau*.5).shift({0,0,b*.5-.762});
            hatch(back,legend);
            auto lower=a.shift({0,0,b*.5-.745});
            for(int k=-1;k<=1;k++){
                auto bay=lower.shift({k*21.84,0,0});
                auto label=k==0?legend:k>0?(n%2?coffee:transit):(n%2?harborFish:marina);
                arcadeFace(bay,21.14,h,label,n+k,true);
            }
            box(lower,patina,{0,h-2.37,0},{w+.28,.62,.773});
            if(h>=16.){
                const auto crest=lower.shift({0,h+1.1,-.116});
                box(crest,bronze,{0,.33,.213},{36.68,.514,1.236});
                box(crest,iron,{0,1.168,.017},{35.72,2.34,.73});
                sign(crest,a.base.x>0?pelagos:havenReach,{0,1.324,.517},25.736,2.184);
                for(double x:{-16.,-11.,-5.,5.,11.,16.})
                    shaft(crest,enameled,{x,-1.4,-3.36},{x,2.35,-.3},.217);
                for(double side:{-1.,1.}){
                    const auto vane=crest.shift({side*24.,0,-12.});
                    drum(vane,iron,.31,3.11,4.13,4.13);
                    drum(vane,limestone,2.09,.591,4.31,4.31);
                    drum(vane,vent,3.3,1.91,3.7,3.7);
                    drum(vane,patina,4.34,.342,3.811,3.8);
                }
            }
            return;
        }
        bool commercial=q.use==Use::Shop||q.use==Use::Clinic||q.use==Use::Hotel;
        auto front=a.shift({0,0,b*.5});
        // Permanent entrances and balconies are independent of view range.
        Legend name=q.use==Use::Clinic?pharmacy:q.use==Use::Shop?
             (n%3==0?tea:n%2==0?glassware:silk):q.use==Use::Hotel?inn:
             q.use==Use::Office?exchange:q.use==Use::Lab?atlas:q.use==Use::School?hall:entry;
        box(front,iron,{0,1.74,0},{3.47,3.482,.41});
        box(front,limestone,{0,3.951,.311},{4.681,.27,2.234});
        if(commercial)box(front,n%2?brick:patina,{0,3.436,.734},{w-.5,.49,2.318});
        if(h<=40){
            int m=n%4==0?bronze:n%3?patina:brick;
            const double pitch=(h-4.7)/(d.floors-1);
            for(int j=0;j<d.floors-1;j++){
                const double y=4.811+j*pitch;
                if((j+2*n)%4==0)continue;
                double sign=n%2?-1.:1.;
                int count=w>40?2:1;
                for(int l=0;l<count;l++){
                    double x=w*(count==1?.138*sign:(l?-.206:.206));
                    auto porch=front.shift({x,y,0});
                    double width=std::min(w*.483,13.4);
                    box(porch,limestone,{0,.012,.604},{width,.222,1.64});
                    box(porch,m,{0,.662,1.373},{width-.149,1.044,.086});
                    parts.back().origin=-32004;
                    box(porch,bronze,{0,1.2,1.382},{width+.056,.084,.162});
                }
            }
            for(double s:{-1.,1.}){
                const double x=(w*.5-.712)*s;
                box(front,limestone,{x,h*.5,.26},{.318,h,.504});
                box(front,m,{x,h-.661,.284},{.724,.316,.528});
            }
        }
        if(h>40){
            double hh=4.57;
            auto entrance=front.shift({0,0,1.1});
            for(double sign:{-1.,1.}){
                box(entrance,patina,{sign*6.93,hh*.5,0},{1.22,hh,.724});
                strut(entrance,bronze,{sign*6.93,3.09,0},{sign*7.18,5.61,2.47},.22,.362);
            }
            box(entrance,iron,{0,5.811,1.4},{18.94,.37,4.826});
            box(entrance,waterglass,{0,5.73,1.44},{18.71,.26,4.784});
        }
        if(commercial||h>40)sign(front,name,{0,3.912,1.563},4.011,.646);
    }
    void tideGate(double x){
        const auto a=Axes{{x,6.20,154}};
        // An open passage 6.5 m wide, flush with the public gangway.
        for(double s:{-1.,1.}){
            const auto tower=a.shift({s*6.01,0,0});
            box(tower,basalt,{0,.329,0},{2.31,.661,1.92});
            chamfer(tower,enameled,.62,8.91,2.012,1.763,.29,.47,.67);
            box(tower,patina,{0,2.681,.89},{1.311,2.461,.191});
            box(tower,bronze,{0,2.79,1.018},{.112,3.941,.085});
            for(double side:{-1.,1.}){
                shaft(tower,iron,{side*.38,5.72,.1},{side*1.418,6.617,0},.123);
                shaft(tower,bronze,{side*.383,8.83,.21},{side*1.337,8.833,.26},.069);
                drum(tower.shift({side*1.291,0,.228}),warm,8.711,.59,.131,.13);
            }
            auto kiosk=a.shift({s*4.217,0,.41});
            box(kiosk,gunmetal,{0,.531,.027},{.387,1.062,.971});
            box(kiosk,enameled,{0,1.046,0},{.433,.236,1.014});
            box(kiosk,patina,{0,1.19,-.165},{.408,.114,.589});
            box(kiosk,cool,{0,1.197,.31},{.331,.066,.213});
            sign(tower,transit,{0,2.52,1.14},1.42,.321);
            for(int j=0;j<6;j++){
                auto z=.81*j-5.31;
                box(a,saffron,{s*2.83,.005,z},{.186,.011,.641});
            }
        }
        box(a,patina,{0,7.14,0},{14.713,1.637,1.2});
        box(a,bronze,{0,7.984,.161},{14.834,.122,1.23});
        box(a,warm,{0,6.274,.019},{11.91,.132,.197});
        sign(a,x>0?routeEast:routeWest,{0,7.08,.746},7.421,.98);
        sign(a.yaw(tau*.5),x>0?routeEast:routeWest,{0,7.08,.753},7.421,.98);
    }
    // A diagonal boarding approach may cross the nominal lamp line.
    // Slide the base along the same landward margin. Keep the whole
    // kerb profile beyond the walking strip and a shoulder's clearance.
    static bool lampFree(Pt p){
        constexpr double base=.247,edge=.55;
        for(const auto& lane:civic::haven::paths){
            const auto a=metres(civic::haven::stops[lane.a].p);
            const auto b=metres(civic::haven::stops[lane.b].p);
            const double clear=base+edge+.5*lane.w;
            if(p.x<std::min(a.x,b.x)-clear||p.x>std::max(a.x,b.x)+clear||
               p.z<std::min(a.z,b.z)-clear||p.z>std::max(a.z,b.z)+clear)continue;
            const double dx=b.x-a.x,dz=b.z-a.z;
            const double length=dx*dx+dz*dz;
            double f=length>1.e-10?std::clamp(((p.x-a.x)*dx+(p.z-a.z)*dz)/length,0.,1.):0.;
            const double x=p.x-a.x-f*dx,z=p.z-a.z-f*dz;
            const double y=a.y+f*(b.y-a.y)-p.y;
            if(y>7.5||y< -2.35)continue;
            if(x*x+z*z<clear*clear)return false;
        }
        return true;
    }
    void lamp(Axes a,double height){
        if(!lampFree(a.base)){
            bool found=false;
            // Keep the search on this bay's service strip. Omit a
            // pole if the whole strip is needed for passenger access.
            for(int j=1;j<=24&&!found;++j)for(double sign:{-1.,1.}){
                const auto q=a.shift({sign*j*.2,0.,0.});
                if(lampFree(q.base)){a=q;found=true;break;}
            }
            if(!found)return;
        }
        drum(a,iron,.12,.24,.247,.247);
        drum(a,bronze,.54,.832,.161,.161);
        drum(a,gunmetal,height*.5,height,.083,.083);
        drum(a,bronze,height-.727,.233,.125,.125);
        for(double side:{-1.,1.}){
            double x=side*1.011;
            strut(a,iron,{0,height-1.11,0},{x,height-.041,0},.072,.124);
            shaft(a,iron,{0,height-.14,0},{x,height-.14,0},.063);
            shaft(a,bronze,{x,height-.043,0},{x,height-.469,0},.064);
            drum(a.shift({x,0,0}),iron,height-.444,.136,.401,.401);
            oval(a,warm,{x,height-.53,0},{.542,.316,.542});
        }
    }
    void kiosk(const Axes& a,int style){
        // Insulated service island. A recessed counter, warm stock
        // lighting and a refractory back replace open pavilions.
        const int jacket=style%2?brick:iron;
        chamfer(a,basalt,-.037,.211,6.374,3.917,.326,.987,.966);
        chamfer(a,iron,.177,.931,6.112,3.647,.231,1.04,1.016);
        chamfer(a,jacket,.913,.996,6.391,3.972,.197);
        auto spine=a.shift({0,0,-.991});
        chamfer(spine,jacket,.858,2.291,6.045,1.414,.165,.863,.681);
        chamfer(spine,gunmetal,2.233,2.397,5.396,1.184,.27,.937,.947);
        sign(a,style%2?tea:fishbar,{0,1.957,-.355},3.131,.427);
        sign(a.yaw(tau*.5),style%2?tea:fishbar,{0,1.924,1.59},3.17,.423);
        box(a,warm,{0,1.67,-.358},{4.714,.043,.066});
        for(int i=0;i<9;i++){
            int u=seed(i,style);
            double h=.231+.042*(u%5);
            auto display=a.shift({(i-4.)*.569,0,-.094});
            drum(display,u%3==0?limestone:u%2?brick:patina,.994+.5*h,h,.164,.164);
            drum(display,iron,h+1.013,.064,.161,.161);
        }
        for(int i=0;i<4;i++){
            auto tray=a.shift({i*.74-1.024,0,1.491});
            box(tray,gunmetal,{0,1.03,0},{.573,.089,.549});
            box(tray,iron,{0,1.071,0},{.54,.063,.521});
            oval(tray,limestone,{0,1.111,0},{.398,.091,.279});
        }
        auto pay=a.shift({2.109,0,1.123});
        box(pay,basalt,{0,1.157,0},{.57,.352,.273});
        box(pay,waterglass,{0,1.213,.145},{.505,.201,.04});
        box(pay,warm,{0,1.103,.144},{.25,.017,.024});
    }
    void terrace(const Axes& a,int style){
        for(int i=-1;i<=1;i++){
            auto area=a.shift({i*4.169,0,0});
            drum(area,iron,.036,.064,.42,.42);
            drum(area,patina,.36,.698,.081,.081);
            drum(area,bronze,.716,.137,.805,.805);
            drum(area,limestone,.764,.074,.788,.788);
            for(double s:{-1.,1.}){
                auto seat=area.shift({s*1.09,0,0});
                drum(seat,iron,.052,.11,.217,.217);
                drum(seat,bronze,.251,.416,.063,.063);
                drum(seat,brick,.478,.094,.291,.291);
                box(seat,iron,{s*.219,.64,0},{.054,.322,.111});
                box(seat,patina,{s*.201,.833,0},{.116,.17,.48});
            }
            auto tea=area.shift({.44,0,-.104});
            drum(tea,style%2?limestone:brick,.883,.149,.061,.061);
            drum(tea,gunmetal,.957,.008,.047,.047);
            auto jar=area.shift({-.31,0,.135});
            drum(jar,tiles,.946,.281,.088,.088);
            drum(jar,iron,1.102,.044,.087,.087);
        }
    }
    void promenade(){
        for(Key k=0;k<std::size(civic::haven::areas);k++)fabric(k);
        for(double x:civic::haven::boarding)tideGate(x);
        identity=17;
        // A marble compass at each arcade entrance and a pair of solid
        // tracks lead directly to the boarding gates. Do not pave the water.
        for(int j=0;j<9;j++){
            double x=-232.33+j*96.;
            auto bay=Axes{{x,6.20,138.86}};
            int hue=(j%3==1)?bronze:j%2?patina:brick;
            for(double side:{-1.,1.}){
                auto court=bay.shift({side*21.,0,0});
                kiosk(court,j+int(side+1));
                terrace(court.shift({side*12.3,0,0}),j+int(side+1));
                lamp(bay.shift({side*36.46,0,17.74}),6.871);
                bench(bay.shift({side*23.1,0,18.022}).yaw(tau*.5));
                bench(bay.shift({side*17.41,0,18.022}).yaw(tau*.5));
                if(x<=-171||x>=201)lamp(bay.shift({side*32.,0,-39.8}),8.113);
            }
            auto at=bay.shift({0,0,-.8});
            drum(at,bronze,.002,.003,6.1,6.1);
            drum(at,limestone,.004,.004,5.78,5.78);
            drum(at,hue,.006,.003,5.13,5.13);
            drum(at,tiles,.007,.003,4.41,4.41);
            for(int s=0;s<8;s++){
                auto ray=at.yaw(tau*s/8.);
                loft(ray,s%2?iron:bronze,{.04,0,.012,.711,.002,.01},
                     {s%2?3.12:4.71,0,.012,.061,.002,.01});
            }
            drum(at,limestone,.015,.006,1.52,1.52);
            box(bay,bronze,{0,.003,13.04},{96,.006,.11});
            box(bay,patina,{0,.003,2.614},{96,.006,.21});
            box(bay,bronze,{0,.003,-37.4},{96,.006,.219});
        }
    }
};
}
