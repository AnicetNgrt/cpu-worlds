// A buoyant filter feeder. The bladder changes volume slowly. A pair
// of flexible pectoral vanes trims the trajectory while smaller grazing
// nets curl into the mouth. The tail follows the body with phase lag.
void aeriform(){
    constexpr auto air=Tissue::bladder,cloth=Tissue::ribbon;
    constexpr auto fringe=Tissue::veil,valve=Tissue::gill;
    const auto& g=a.genome;
    const double beat=a.beat;
    const double tide=std::sin(.139*a.age+tau*g.draw(412));
    const double throttle=.5+.5*std::sin(.629*beat+.75);
    const double lung=.178+.008*tide;
    const double width=.177+.047*g.draw(509);
    const double breadth=.432+.126*g.draw(451);
    const D milk=lerp(h.soft,h.ivory,.313);
    const D ink=lerp(h.deep,h.coat,.2);
    const D bronze=lerp(h.signal,h.coat,.489);
    const D pearl=lerp(h.soft,h.coat,.234);
    const D flank=lerp(h.coat,pearl,.18);

    // One uninterrupted pressure hull, a tapered lower keel and the
    // folded rim of the intake. The exterior carries the septal field.
    oval({-.014,.054,0.},{.405,lung,width},h.coat,air,x-y*.08);
    oval({.022,-.024,0.},{.379,.123,width*.93},pearl,air,x+y*.034);
    tendon({.137,.006,0.},{.296,-.006,0.},.153,.108,flank,air,y,1.,1.26);
    double open=.035+.018*throttle;
    oval({.373,-.044,0.},{.044,open,.111},h.deep,valve,x-y*.124);
    oval({.351,-.004,0.},{.077,.042,.125},h.coat,air,x-y*.134);
    oval({.355,-.068-open*.68,0.},{.062,.019,.106},milk,air,x-y*.124);
    oval({.247,-.091,0.},{.132,.044,.126},pearl,air,x-y*.163);
    auto shell=[&](double u){
        double v=.274-.57*u;
        double rise=std::sqrt(std::max(.01,1.-(v+.014)*(v+.014)/.164));
        return D{v,.054-.08*v+lung*rise,0.};
    };
    // The inflated keel supports a thin comb. It bends in transverse
    // wind, but every strut is rooted on the current lung surface.
    auto crest=[&](double u){
        double angle=tau*u*.5;
        double r=std::sin(angle)*(.077+.033*std::sin(angle*1.72-.331*tide));
        return shell(u)+D{-.146*r,.87*r-.003,r*.233*std::sin(.721*beat-3.2*u)};
    };
    for(int k=0;k<14;k++){
        double u=k/14.,v=(k+1)/14.;
        D jaw=crest(u),tip=crest(v);
        tendon(jaw,tip,.0047,.0042,bronze,fringe,y,1.312,.391);
        D from=shell(u)-y*.023;
        D to=crest(.348*u+.652*v);
        tendon(from,to,.0194,.0124,flank,cloth,x,1.414,.316);
    }

    // Long converging keels support the ventral filter and eyes.
    for(int s:{-1,1}){
        D out=z*double(s);
        D eye={.306,.02,.131*s};
        D look=(out+x*.402+y*.091).unit();
        oval(eye-out*.008,{.046,.026,.023},ink,air,x+y*.135);
        oval(eye+look*.009,{.009,.022,.018},h.deep,valve,look,x+y*.17);
        lens(eye+look*.014,look,x+y*.091,.014,.017,.012);
        D root={.313,-.038,.106*s};
        double cast=.046+.018*throttle;
        D jaw=root+out*cast+x*.084-y*.017;
        D lip=jaw+x*.091-out*(.038+.026*throttle)+y*(.092-.033*throttle);
        auto arch=[&](double v){return root+(jaw-root)*(2.*v)+(lip-jaw*2.+root)*(v*v);};
        for(int k=0;k<9;k++){
            double u=k/9.,v=(k+1)/9.;
            auto width=[](double t){return .0048+.028*(1.-t*t);};
            tendon(arch(u),arch(v),width(u),width(v),lerp(pearl,bronze,u),air,out,.762,1.089);
        }
        D fringeTip=lip+x*.028+y*.028;
        tendon(lip,fringeTip,.004,.00093,bronze,fringe);
        for(int k=0;k<8;k++){
            double u=(k+.342)/8.;
            D base=arch(.288+.644*u);
            D fin=base-out*(.049-.023*u)-x*.006-y*(.016+.009*std::sin(beat-.4*k));
            tendon(base,fin,.0047,.0010,lerp(milk,bronze,u),fringe,y,1.33,.79);
        }
        // Suction rolls along the bell train toward the tail. Each dark
        // slit lies behind the rim of the bell in front of it.
        for(int k=0;k<6;k++){
            double u=k*.2;
            double thrust=.5+.5*std::sin(beat*1.63-u*2.941);
            double j=.189-.263*u;
            double lateral=width*(.763+.154*std::sin(u*2.54));
            D rim={j,-.047+.017*u,s*(lateral-.008)};
            D normal=(out+y*.15-x*(.21+.23*thrust)).unit();
            oval(rim,{.013+.007*thrust,.025,.021},ink,valve,normal,x-y*.314);
            oval(rim+x*.006+out*.005,{.017,.021,.013},lerp(bronze,flank,.47),cloth,
                 normal+y*.064,x-y*.304);
        }

        // Arc length is fixed in each span element. Upstroke and
        // downstroke bend from shoulder to tip with a moving twist.
        constexpr int count=15;
        D rootEdge={.107,.023,s*(width*.594)};
        D last=rootEdge;
        double radius=.0272;
        for(int k=0;k<count;k++){
            double u=k/double(count),v=(k+1)/double(count);
            double center=.5*(u+v);
            double ripple=beat-1.812*center+.031*s;
            double angle=-.032+.094*a.activity+.584*std::sin(ripple)+.259*center*center;
            double length=breadth/count;
            double sweep=.101+.524*center;
            D outer=last+D{-length*sweep,length*std::sin(angle),s*length*std::cos(angle)};
            D rib=(y*std::cos(angle)-out*std::sin(angle)+x*(.197*std::cos(ripple))).unit();
            double widthQ=.00094+.02626*(1.-v*v)*(.957+.105*std::cos(2.207*v));
            D pigment=lerp(h.coat,ink,ease((center-.38)/.676));
            Flex chart(s*angle,last.y,last.z,rootEdge.y,rootEdge.z+s*breadth*u);
            tendon(last,outer,radius,widthQ,pigment,cloth,rib,.907,6.92,chart);
            radius=widthQ;
            last=outer;
        }
        // A pair of narrow stabilizers flexes opposite the main fins.
        D aft={-.252,-.015,.082*s};
        D hinge=aft-x*.092+out*.097-y*(.058+.054*std::sin(beat-.88));
        D tip=hinge+out*.057+y*(.016-.027*std::sin(beat-1.51))-x*.147;
        tendon(aft,hinge,.039,.037,flank,cloth,y,.44,1.31);
        tendon(hinge,tip,.037,.001,lerp(ink,flank,.488),cloth,y,.397,1.24);

        // Ribbon-like fishing appendages trail below the flow. Their
        // distal paired barbs open toward the ventral intake.
        for(int line=0;line<2;line++){
            D root={.164-.274*line,-.107,s*(.064+.019*line)};
            int nodes=line?13:15;
            for(int i=0;i<nodes;i++){
                double v=i/double(nodes);
                double hold=.661*beat-.361*i+line*1.562;
                double lateral=.008*std::sin(hold)+s*(.011+.004*std::sin(v*4.6));
                D follow=root+D{-.043-.013*v,-.024+.029*v+.015*std::cos(hold),lateral};
                double wide=.002+.009*(1.-v)*(1.-v);
                D hue=lerp(milk,bronze,v*.748);
                tendon(root,follow,wide,wide*.812,hue,fringe,out,.34,1.);
                if((i%3)==1&&i>4){
                    D lure=follow+y*(.027-.033*std::sin(hold))-x*.036;
                    link(follow,lure,.0037,.008,bronze,fringe,y,.004);
                }
                root=follow;
            }
        }
    }
    // A continuous narrow tail from the compressed trailing edge.
    D spine={-.233,.006,0.};
    double girth=.094;
    for(int k=0;k<12;k++){
        double v=(k+1)/12.;
        double shift=beat-2.971*v;
        double r=.0061+.088*(1.-v)*(1.-.422*v);
        D last=spine;
        spine=last+D{-.044,.009*.77+.011*std::sin(shift),.021*std::cos(shift*.613)*v};
        tendon(last,spine,girth,r,lerp(flank,h.deep,v),air,y,1.08,.813);
        girth=r;
    }
    for(int s:{-1,1}){
        D tip=spine+D{-.086,.024*std::sin(beat-2.971),.044*s};
        link(spine,tip,.024,.004,bronze,cloth,y,.006);
    }
}
