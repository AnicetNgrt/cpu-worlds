// Called from within namespace peri::metropolis::tenancy.
// In the landing frame +X faces town, +Z and -Z hold the two doors.
// The inland waiting room can open onto the road without bringing
// anyone through a hoistway. The return looks out under the span.
inline void terminus(Booth& foot,const BlockClimate& climate,bool rail,double half,
                     double rise,int body,int trim,int weather){
    const double hi=rise-1.433,wide=half-.551;
    const bool wet=climate.method==BlockClimate::coast;
    const bool fired=climate.method==BlockClimate::clay;
    const double wind=climate.lee;
    const int casing=foot.sealed?gunmetal:wet?enameled:fired?limestone:bronze;
    const int lintel=foot.sealed?bronze:wet?patina:fired?brick:enameled;
    Booth street=foot,quay=foot;
    street.a=foot.a.yaw(.5*pi);
    quay.a=foot.a.yaw(-.5*pi);
    // Retain a continuous bearing at each end of the machinery core.
    // These are also the wind seals behind the public glazing.
    street.box(body,{0,.5*(hi-.949),3.124},{2*(wide-.051),hi+.949,.168});
    quay.box(body,{0,.5*(hi-.943),2.742},{2*(wide-.049),hi+.943,.22});
    if(hi<3.96)return;
    const double crown=std::min(hi-.011,3.911+.209*climate.open);
    const double apron=3.186+climate.open*.062;
    // The full-width dry recess is open at each end. The service
    // window leans back under the ledge. No step crosses the route.
    street.fold(body,{-.936,0,3.477,wide-.138,.397,.312},
                     {.407,0,3.386,wide-.211,.31,.236});
    street.fold(rail?atrium:lounge,{.287,0,3.326,wide-.339,.227,.221},
                     {2.994,wind*.091,apron,wide-.318,.151,.22});
    street.fold(lintel,{2.832,0,3.732,wide-.114,.64,.147},
                     {crown,wind*.027,3.801,wide-.031,.703,.284});

    // The sea face has no street access. Its battered foot supports
    // an occupied lookout and a sloping flood deflector.
    quay.fold(body,{-.917,0,3.677,wide-.036,.977,.374},
                   {.755,0,3.383,wide-.237,.695,.287});
    if(fired){
        quay.neck(lounge,{0.,.583,3.729},{-.117*wind,crown,3.752},
                    wide-.269,.966,.779,.724,.434);
    }else{
        quay.fold(galleria,{.657,0,3.132,wide-.143,.456,.519},
                          {crown,.121*wind,3.643,wide-.169,.918,.382});
    }
    const double edge=std::min(hi-.003,crown+.04);
    quay.fold(casing,{crown-.43,.132*wind,3.685,wide-.167,1.017,.263},
                     {edge,0.,3.757,wide-.014,1.116,.348});

    // Light from the clerestory reaches the upper hall over the two
    // return cheeks. The inclined edge follows the exposed side.
    const double H=hi-crown;
    if(H>.073){
        const double turn=wind*(.109+.144*climate.sun);
        const double a=wide*.692;
        street.fold(wet?waterglass:office,
               {crown-.207,turn*wide,3.687,a,.508,.187},
               {hi-.006,-turn*wide,3.482,wide*.698,.421,.226});
        quay.fold(foot.sealed?iron:vertical,
               {crown-.137,0.,3.447,wide-.193,.763,.297},
               {hi-.011,-.051*wind,3.576,wide-.261,.89,.217});
        if(foot.level){
            const int side=fired?trim:body;
            street.fold(side,
               {crown-.181,-.667*wind*wide,3.731,wide*.286,.571,.224},
               {hi-.039,-.742*wind*wide,3.461,wide*.241,.378,.285});
            street.fold(casing,
               {crown-.153,.851*wind*wide,3.572,wide*.127,.458,.368},
               {hi-.043,.672*wind*wide,3.619,wide*.241,.418,.235});
            quay.fold(trim,{hi-std::min(H+.21,.489),.046*wind,3.645,wide-.193,.92,.187},
                           {hi-.018,0.,3.694,wide-.113,1.041,.228});
        }
        if(foot.level>=2&&H>2.6){
            int n=std::clamp(int(H*.286),1,7);
            for(int j=0;j<n;++j){
                double k=(j+.5)/n,y=crown+k*H;
                double x=(1.-2.*k)*turn*wide;
                double f=4.197-.296*k;
                street.relief(weather,x,y,f+.092,1.351*wide,.153,.296,.149,.979);
                street.board(983+j);
            }
        }
    }

    // One large inscription at the decision point, with a folded
    // enamel chevron towards each real side entrance.
    const double y=3.351;
    street.relief(foot.dark,0.,y,4.466,5.468,.922,.27,.189,.966);
    street.imprint(lift,0.,y,4.489,3.017,.713);
    if(!foot.level)return;
    for(int dir:{-1,1}){
        double e=double(dir);
        for(double slope:{-1.,1.}){
            Booth slash=street;
            slash.a=street.a.shift({e*1.973,y+slope*.154,4.471+.004*slope}).roll(-slope*e*.631);
            slash.box(enameled,{},{.563,.1,.049});
        }
        double x=e*(wide-.384);
        street.fold(casing,{.137,x,3.386,.293,.311,.248},
                           {2.961,x+.019*e,3.302,.203,.221,.132});
        quay.fold(trim,{.612,e*(wide-.679),3.481,.179,.694,.151},
                       {crown-.187,e*(wide-.573),3.677,.142,.917,.156});
    }
    if(foot.level<2)return;
    // A recessed diffuse strip lights the service desk and the
    // pavement directly in front of it. Its emitting face points down.
    street.box(weather,{0.,2.846,4.077},{3.864,.123,.347});
    street.box(foot.sealed?cool:warm,{0.,2.781,4.077},{3.691,.038,.193});
    street.kit.parts.back().origin=foot.sealed?5925362.f:5925363.f;
    for(int dir:{-1,1}){
        double x=dir*(wide-.632)*.423;
        street.fold(trim,{.321,x,3.474,.062,.141,.174},
                         {2.891,x+wind*.091,apron+.127,.039,.096,.167});
    }
    if(foot.level<3)return;
    const double w=std::min(2.164,(wide-.747)*.797);
    street.relief(weather,0.,.822,3.687,w+.14,.147,.574,.136,.948);
    street.relief(casing,0.,.876,3.811,w,.068,.673,.176,.981);
    if(foot.level<4)return;
    street.relief(foot.dark,0.,2.314,3.605,w,.451,.497,.156,.973);
    unsigned service=rail?(foot.sealed?oreRail:harborTrain):transit;
    street.imprint(service,0.,2.312,3.627,w-.11,.287);
}

