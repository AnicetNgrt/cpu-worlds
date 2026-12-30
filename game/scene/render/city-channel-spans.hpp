// An open reach of a shipping channel gets a wind shelter and a pair
// of tied ribs. The carriage gauge, deck grade, bearings, pier profile
// and transfer machinery are common to every crossing.
bool openReach(const plan::Span& route,const Bridge& h)const{
    if(body||!sub||sub+1>=h.count)return false;
    double length=route.distance/h.count;
    if(length<73.)return false;
    Point along=route.b.p-route.a.p;
    Point point=route.a.p+along*((sub+.5)/h.count);
    Point axis=along*(1./route.distance);
    piazza::Apron apron{point,axis,.48*length,7.36};
    const auto& survey=yard::gardens::Catchments::table();
    const Point middle=(route.a.p+route.b.p)*.5;
    // An overlapping conservative envelope selects the ordinary span.
    // This also keeps tall framing away from a lower quay or dry bank.
    return survey.bins(apron,1.,[&](int k){
        for(unsigned j:survey.index[k]){
            const auto& f=survey.space[j];
            // Exclude the surveyed deck itself. Crossings, landings
            // and other routes stay reserved at their original gauge.
            if(f.bank<0&&(f.a.p-middle).length()<1.e-6&&std::abs(axis.dot(f.a.e))>.9999999)continue;
            if(apron.near(f.a,1.))return false;
        }
        return true;
    });
}
void shelter(const plan::Span& q,const Bridge& h,const Axes& bed,double u,double half,bool rail){
    if(!openReach(q,h))return;
    const auto& city=fabric(0);
    unsigned home=q.a.deck<city.islands.size()?q.a.deck:q.b.deck;
    if(home>=city.islands.size())return;
    const auto& district=city.wards[city.islands[home].ward];
    Point axis=(q.b.p-q.a.p)*(1./q.distance);
    double cross=axis.right().dot(plan::direction(.52));
    int wind=cross>=0.?1:-1;
    // The local current and the approach tell the shelter which way
    // to open. On longer reaches leave the adjacent spans open to sky.
    unsigned mark=architecture::choice(city.islands[home].seed,1081u+q.b.deck);
    bool works=district.use==5||district.use==6;
    int style=works?1:std::abs(cross)>.71?2:unsigned(district.style)%2;
    if(h.count>5&&(sub+mark%5u)%4u>=2u+(rail?1u:0u))return;
    int belly=works?iron:district.style%3?bronze:patina;
    int rib=works?rust:rail?enameled:limestone;
    int cover=works?patina:district.style%3?enameled:bronze;
    auto span=bed.yaw(.25*plan::tau);
    using Slice=Kit::Frame;
    constexpr double limit=.946; // leaves the bearing joint exposed
    const double extent=limit*u;
    const double centre=double(sub+.5)/h.count;
    const double lift=8.74+.85*std::sin(.5*plan::tau*centre)+.65*std::abs(cross);
    for(int s:{-1,1}){
        bool upwind=s==wind;
        double height=lift*(style==2&&!upwind?.88:1.);
        const double out=7.152;
        // Outside the 6.949 m service lip wherever a frontage can
        // open. Only the unloaded ends and midspan touch the deck web.
        box(bed,belly,0,-.624,s*out,2.*extent+.38,.43,.424);
        for(double x:{-extent,0.,extent}){
            double a=half-.93,b=out+.187;
            box(bed,belly,x,-.785,s*.5*(a+b),1.25,1.02,b-a);
        }
        auto crest=[&](double t){
            double a=std::abs(t);
            double arch=1.-a*a;
            if(style==1){
                double d=(a-.48)/.52;
                arch=a>.48?1.-d*d:1.-.136*(1.-a*a/(.48*.48));
            }else if(style==2){
                double d=std::max(0.,1.-a*a);
                arch=d*(1.+.29*t*wind);
            }
            return -.589+(height+.589)*arch;
        };
        auto section=[&](double t){
            double y=crest(t);
            double z=out;
            return Slice{extent*t,-s*z,y,.174,.461+.174*(1.-std::abs(t)),.23};
        };
        constexpr double stations[]={-1.,-.91,-.76,-.60,-.48,-.28,0.,.28,.48,.60,.76,.91,1.};
        for(int k=1;k<13;k++){
            double a=stations[k-1],b=stations[k];
            auto p=section(a),r=section(b);
            kit.loft(span,rib,p,r);
            // Split shell with a longitudinal opening. Windward edges
            // reach toward the protected walkway, still letting direct
            // daylight through to the train on the inside of a bend.
            if(std::min(p.y,r.y)>6.94&&(upwind||style!=2)){
                auto panel=[&](Slice e,double t){
                    // The panels bear on the inside shoulder of the
                    // rib. The ruled loft's conservative rectangular
                    // envelope includes half of its change in width.
                    double end=std::abs(e.x)-.137;
                    double inner=(upwind?.56:1.55)+1.52*std::abs(t+.142*s)+.34*t*wind;
                    double w=(end-inner)*.5;
                    return Slice{e.z,-s*(end-w),e.y+.12,w+.085,.152,.145};
                };
                kit.loft(span,cover,panel(p,a),panel(r,b));
            }
            if(k%2==0&&k<12){
                double top=r.y;
                pipe(bed,belly,{r.z,-.6,s*out},{r.z,top,r.x*(-1.)},.124);
            }
        }
        if(!level||!upwind)continue;
        // A folded strut ties each shelter to the opposite side.
        // Match the exact curved station at each end of the bar.
        for(double t:{-.28,0.,.28}){
            auto e=section(t);
            double y=style==2?(e.y+.589)*.88-.589:e.y;
            pipe(bed,belly,{e.z,e.y,-e.x},{e.z,y,-s*out},.162);
        }
    }
}
