#pragma once
namespace peri::metropolis::tenancy {
inline constexpr int galleryFlag=1<<18;

// A public parcel is one walkable section of a block. It has a real
// cross passage at grade. Two solid tenancies carry an inhabited floor
// above the passage, with a second narrower floor on deeper sites.
// The survey below is also the contract with the population solver.
struct Gallery {
    const Parcel& q;
    Demand need;
    Axes a;
    int role,language;
    bool coastal,quay,stepped=false;
    unsigned level;
    double W,D,H,X,Z,arch,gate,deck,cap,grade=.047;
    int stone,rind,sill,glass,metal,glow;
    static constexpr double stairLength=6.04;
    struct Bay {
        double x,w,front,depth;
        unsigned seed,use;
        bool stair;
        double l()const{return x-.5*w;}
        double r()const{return x+.5*w;}
    };
    std::array<Bay,8> bays{};
    int count=0;
    double unit(unsigned seed)const{return need.unit(seed);}
    Gallery(const Parcel& lot):q(lot),a(Axes{q.p}.yaw(q.yaw)){
        unsigned bits=q.style;
        role=(bits>>7)&7u;language=(bits>>20)&7u;
        coastal=q.world==0;quay=bits&(1u<<19);
        auto local=q;local.family=(bits>>10)&7u;
        need=Demand::parcel(local);
        need.capital=((bits>>13)&15u)/15.;
        if(bits&(1u<<17))need.exchange=.308+.692*need.exchange;
        level=q.detail;
        W=q.width;D=q.depth;H=q.height;X=.5*W-.077;Z=.5*D-.09;
        double native=need.accent(281);
        stone=coastal?(language==1||language==5?brick:language==3?tiles:limestone):
                      (q.world==2?basalt:brick);
        metal=coastal?(native>.43?bronze:gunmetal):gunmetal;
        rind=coastal?(language==3?brick:language==0?heartwood:language==4?enameled:
                       language==2?bronze:tiles):iron;
        sill=coastal?(language==5||language==1?limestone:language==3?patina:heartwood):bronze;
        glass=coastal?(quay?lounge:role==2?office:residence):office;
        glow=coastal&&role==2?cool:warm;
        deck=3.92+.19*(language%3)+.25*unit(475);
        cap=H-(coastal?2.447:.61);
        arch=W>13.19?std::min(.228*W,3.291+1.231*unit(812)):0.;
        gate=arch?(unit(819)-.5)*std::min(.324*W,W-arch-9.314):0.;
        unsigned previous=~0u;
        auto wing=[&](double l,double r,unsigned key,bool west){
            double width=r-l;
            bool stair=coastal&&D>5.43&&width>8.34&&(west==(unit(813)>.5));
            stepped|=stair;
            int n=stair?1:std::clamp(int(width/7.42+.45),1,std::min(4,std::max(1,int(width/4.64))));
            double pitch=width/n;
            for(int i=0;i<n;++i){
                unsigned seed=key+i*881;
                unsigned use=need.trade(seed+37);
                if(i==0&&west)use=role==0?cafe:role==1?marketHall:role==2?station:
                                   role==3?survey:role==4?repair:domestic;
                if(quay&&role==3)use=west?cafe:marketHall;
                if(q.join&1&&i==0&&west)use=need.trade(seed+901);
                if(use==previous)use=(use+1u+unsigned(6*unit(seed)))%8;
                previous=use;
                double walk=stair?1.936:std::min(.32*D,.51+.473*unit(seed+11)+.181*D);
                if(coastal&&D>3.7&&D<5.43&&(use==cafe||use==marketHall))
                    walk=std::min(walk,1.048);
                double front=Z-walk;
                double d=std::min(4.485,front+Z-.116);
                bays[count++]={l+(i+.5)*pitch,pitch-.027,front,d,seed,use,stair};
            }
        };
        if(arch){
            wing(-X,gate-.5*arch,701,true);
            wing(gate+.5*arch,X,4397,false);
        }else wing(-X,X,7243,true);
    }
    void shop(Kit& out,const Bay& g,auto fn)const{
        auto frame=a.shift({g.x,grade,g.front});
        Booth b(out,frame,q,g.seed,g.use,need);
        b.detached=false;
        b.primary=g.use==repair?metal:stone;
        b.clad=coastal?limestone:iron;
        b.lit=glow;
        Room room(b,g.w,g.depth,deck-.413-grade);
        fn(b,room);
    }
    template<class Visitor> void life(Visitor visit)const{
        if(!coastal)return;
        auto address=[&](unsigned k){return architecture::choice(q.seed,k);};
        if(arch)visit(a.at({gate,grade,0}),q.yaw-.5*pi,address(7004),
                      D-.44,arch-1.11,2,0.);
        for(int i=0;i<count;i++){
            const auto& g=bays[i];
            if(g.stair){
                // The top landing is part of the continuous first floor.
                visit(a.at({g.r()-.935,deck,Z-1.082}),q.yaw,address(g.seed+71),
                                       1.03,1.05,0,0.);
                continue;
            }
            double walk=Z-g.front;
            if(walk>1.297&&g.w>4.31)
                visit(a.at({g.x,grade,g.front+.526*walk}),q.yaw+pi,address(g.seed+1),
                      g.w-1.39,walk-.247,1,0.);
            Kit empty;
            shop(empty,g,[&](Booth& b,Room& room){
                double near=room.counter-room.breadth,far=room.rear+.357;
                if(room.staffed()){
                    double x=room.work+.26*std::min(room.workW,3.)*(b.unit(802)-.5);
                    auto p=b.a.at({x,Room::floor,.5*(near+far)});
                    visit(p,q.yaw+.27*(b.unit(803)-.5),b.draw(9503),.83,.84,0,0.);
                }
                for(int j=0;j<room.seats();j++){
                    if(b.unit(832+j)>.174+.61*need.activity())continue;
                    visit(b.a.at(room.stool(j)),q.yaw+pi+.279*(b.unit(847+j)-.5),
                          b.draw(9602+j),.762,.812,0,Room::barTop-Room::floor);
                }
            });
        }
    }
    // A horizontal section is a chamfered polygon. Moving its top and
    // bottom sections by different amounts makes the load-bearing
    // taper and rain-shedding lip part of the actual ray intersection.
    void course(Kit& out,int material,double l,double r,double bottom,double top,
                double rear,double front,double bevel=.142,double lean=0.)const{
        auto floor=Axes{a.base,a.x,a.z,a.y};
        double x=.5*(l+r),rx=.5*(r-l),z=.5*(rear+front),rz=.5*(front-rear);
        if(rx<=.001||rz<=.001||top-bottom<=.001)return;
        out.loft(floor,material,{bottom,x,z,rx,rz,bevel},
            {top,x,z+.5*lean,rx,rz+.5*lean,bevel*.84});
    }
    double upstairs()const{
        return Z-(stepped?2.104:std::min(.337*D,.994+.781*unit(547)));
    }
    void bed(Kit& out,const Axes& soil,double w,double depth,double tall,unsigned seed,double drop=0.)const{
        if(level<2||!coastal)return;
        auto wall=soil.shift({0.,0.,-.076*depth});
        out.box(wall,unit(seed+38)<.51?sill:metal,{0,-.222,0},{w,.362,.828*depth});
        out.box(wall,basalt,{0,-.042,0},{w-.087,.084,.813*depth});
        yard::arboretum::plant(out,soil,{w-.119,tall,depth},q.seed^seed,
                                level-2,.73+.24*unit(seed+7),need.exposed,drop);
        if(level>2){
            out.box(wall,bronze,{0.,-.087,.38*depth},{w+.011,.041,.067*depth});
            out.box(wall,metal,{0.,-.357,.397*depth},{.84*w,.045,.047*depth});
        }
    }
    void crown(Kit& out)const;
    void passage(Kit& out)const;
    void tenant(Kit& out,const Bay& g)const;
    void flight(Kit& out,const Bay& g)const;
    void returnWall(Kit& out,int s)const;
    void assemble(Kit& out)const{
        int old=out.identity;
        out.identity=int(1+(architecture::choice(q.seed,57)&32767));
        out.loft(a,coastal?footway:paving,
            {-Z-.04,0.,.5*grade,X+.048,.5*grade,.186},
            { Z+.04,0.,.5*grade,X+.048,.5*grade,.186});
        // Continue the same drainage and paving bond through every
        // entrance on the run, including across parcel seams.
        auto phase=[](double t){return unsigned(std::llround(512.*t))&32767u;};
        auto& surface=out.parts.back();
        surface.origin=float(0x5c0000u|((unsigned(q.style)&7u)<<15)|phase(q.datum));
        surface.skin=(surface.skin&63)+int((phase(-Z)|(unsigned(quay)<<15))<<6);
        size_t glassStart=out.parts.size();
        crown(out);
        if(arch)passage(out);
        for(int i=0;i<count;i++){
            auto& g=bays[i];
            tenant(out,g);
            if(g.stair)flight(out,g);
        }
        if(!(q.join&1))returnWall(out,-1);
        if(!(q.join&2))returnWall(out,1);
        // The procedural elevation shader expects a complete aperture
        // chart on domestic glazing, including elliptical returns.
        for(size_t i=glassStart;i<out.parts.size();i++){
            auto& piece=out.parts[i];
            unsigned mat=piece.skin&63;
            if(mat>=office&&mat<=atrium&&piece.origin>=4194304.f&&piece.origin<4718592.f){
                piece.skin|=1<<22;
                // In a wall relief, local loft Z measures height. The
                // transposed wall chart puts Z on the optical vertical.
                if(piece.type==3&&std::abs(piece.w.y)>.99)
                    piece.origin=float(int(piece.origin)|256);
            }
        }
        out.identity=old;
    }
};
template<class Visitor> inline void publicLife(const Parcel& q,Visitor visit){
    if(q.family==13&&(q.style&galleryFlag)&&q.world==0)
        Gallery(q).life(visit);
}

// The two occupied sides bear the public rooms above the cut. In
// section, each unit steps back for light except where the street stair
// reaches its door. The rounded bay on each ledge uses the same centre
// as its shop below, including in the lower detail pages.
inline void Gallery::crown(Kit& out)const{
    double rear=-Z+.184;
    double face=upstairs();
    double ceiling=deck-.431;
    double outer=stepped?Z-1.947:Z-.263;
    double roomTop=cap-.21,levelH=roomTop-deck;
    int stories=levelH>5.53?2:1;
    double high=levelH/stories;
    course(out,stone,-X+.019,X-.019,ceiling,deck,rear-.132,outer-.179,.193,.181);
    course(out,rind,-X+.19,X-.19,deck-.087,roomTop,rear,face,.283);
    course(out,stone,-X+.047,X-.047,roomTop-.12,cap,rear-.12,face+.34,.23,-.131);
    Booth side(out,a,q,2858,domestic,need);
    double width=2.*X-.908;
    for(int k=0;k<stories;++k){
        double y=deck+k*high;
        double height=std::min(3.43,high-.347),mid=y+.54*high;
        side.relief(glass,0,mid,face+.144,width,height,.68,.243,.994);
        if(!level)continue;
        if(k)course(out,stone,-X+.131,X-.131,y-.186,y+.123,rear-.084,face+.349,.271);
        Booth back=side;
        back.a=a.shift({0.,0.,rear}).yaw(pi);
        back.relief(quay?waterglass:residence,0.,mid,.118,width-.311,height*.846,.593,.288,.944);
        for(int i=0;i<count;++i){
            auto& g=bays[i];
            if(g.stair&&k==0)continue;
            double f=face+.162;
            double broad=.534+.335*unit(g.seed+123);
            double w=broad*g.w;
            double x=g.x+.64*(unit(g.seed+51)-.5)*(g.w-w);
            bool crescent=(g.use==survey||g.use==medicine||g.use==domestic)&&
                            (unit(g.seed+33)<.776||k);
            bool terrace=coastal&&k==0&&!crescent;
            double sweep=std::min(Z-f-.15,.489+.474*unit(g.seed+62));
            if(sweep<.213)continue;
            double base=y+.116,head=y+high-.113;
            if(crescent){
                // A reading room projects through the glazing plane.
                // Its sill meets the slab inside a deep curved reveal.
                side.neck(k?glass:lounge,{x,base+.181,f},{x,head-.138,f},
                          .5*w,sweep,.79,.927,.191);
                side.neck(k?metal:sill,{x,base-.119,f},{x,base+.279,f},
                          .51*w,sweep+.108,.741,.971,.114);
                if(level>1)side.neck(stone,{x,head-.19,f},{x,head+.139,f},.51*w,
                          sweep+.136,.962,.807,.132);
            }else if(terrace){
                double front=Z-.252;
                if(stepped)course(out,stone,g.l()+.017,g.r()-.017,
                          ceiling-.004,deck-.003,face-.332,front-.398,.223,.326);
                double wall=std::min(.572,.358+.272*unit(g.seed+57));
                course(out,sill,g.l()+.041,g.r()-.041,
                       deck-.153,deck+wall,front-.382,front-.036,.196,.059);
                if(level<2)continue;
                double depth=std::min(.746+.31*unit(g.seed+161),Z-face-.311);
                if(depth<.374)continue;
                double length=std::min(g.w-.557,3.54+2.012*unit(g.seed+126));
                double center=g.x+.741*(unit(g.seed+51)-.5)*(g.w-length);
                auto plant=a.shift({center,deck+wall+.217,Z-.022-.5*depth});
                bed(out,plant,length,depth,std::min(high-wall-.384,
                    1.178+.891*unit(g.seed+114)),g.seed+2,.533+.787*unit(g.seed+115));
                double zone=std::min(5.306,g.w-.632);
                side.relief(g.use==station?porch:galleria,g.x,y+.541*high,
                            f+.017,zone,.846*high,.411,.182,.978);
                if(level>2){
                    // Upright supply in the solid reveal beside the
                    // window. Its spout feeds the planting gutter.
                    double along=g.x+((center>g.x)?-.456:.456)*g.w;
                    double h=high-.097;
                    side.box(metal,{along,y+.5*h,f+.013},{.109,h,.202});
                    side.box(metal,{along,y+wall,.5*(front+f)},
                              {.121,.107,front-f+.181});
                    side.box(glow,{g.x,y+.942*high,f+.064},
                             {std::min(zone-.144,2.411),.028,.043});
                }
            }else{
                side.relief(k?glass:office,x,.5*(base+head),f+.681*sweep,
                           w,head-base-.174,sweep+.314,.521,.899);
                if(level>1)side.relief(sill,x,base+.082,f+.722*sweep,
                                              w+.113,.321,sweep+.214,.271,.971);
            }
        }
    }
    if(!level)return;
    course(out,sill,-X+.01,X-.01,deck-.296,deck-.173,rear-.15,outer+.055,.318);
    if(arch||D>5.){
        double width=std::min(7.7,.546*W);
        double x=arch?gate:(unit(623)-.5)*.381*W;
        double depth=std::min(2.56,.669*(face-rear));
        auto sun=a.shift({x,cap,.5*(rear+face)});
        out.profile(sun,skylight,{0,-.071,0},{0,coastal?.687:.497,0},
                    .5*width,.5*depth,.939,.618,.135);
        side.tag();
    }
    if(level<2)return;
    // The topsoil and wet-weather intake sit directly over the thermal
    // mass. A solar collector shares the rest of the roof plate.
    if(coastal){
        double x=(unit(836)>.5?1.:-1.)*.686*X;
        bed(out,a.shift({x,cap+.174,.5*(face+rear)}),std::min(5.33,.498*X),
                std::min(1.633,.69*(face-rear)),1.717+.486*unit(311),3645);
    }
    if(level<3)return;
    for(int i=0;i<count;++i){
        auto& g=bays[i];
        if(g.stair)continue;
        // A shielded slot washes the doorstep below it. A full-width
        // luminous ceiling would also light the other side of the road.
        double length=std::min(g.w-.582,2.523);
        side.box(glow,{g.x,ceiling-.007,.5*(Z-.53+g.front)},
                      {length,.027,.063});
        for(int j:{-1,1}){
            double x=g.x+j*.405*g.w;
            side.box(metal,{x,.5*(deck+roomTop),face+.153},
                            {.114,levelH-.097,.171});
        }
    }
}
inline void Gallery::passage(Kit& out)const{
    // At head height the shoulder is outside the pedestrian envelope.
    // The two flares spring from the shop party walls into the room
    // above. Both street and waterfront see a continuous open cut.
    for(int s:{-1,1}){
        double x=gate+.5*s*arch;
        double back=-Z+.072,front=Z-.216;
        course(out,stone,x-.179,x+.179,grade,deck-.392,back,front,.146);
        if(!level)continue;
        Axes up{a.base,a.x,a.z,a.y};
        out.loft(up,sill,{2.236,x,.5*(front+back),.191,.5*(front-back),.111},
                    {deck-.319,x,.5*(front+back),.241*arch,.5*(front-back),.25});
        if(level<2)continue;
        auto at=a.shift({x,0.,0.}).yaw(-s*.5*pi);
        Booth b(out,at,q,3982+s,role==2?station:survey,need);
        double w=std::min(4.72,.681*D);
        b.relief(metal,0,1.403,.221,w,1.85,.292,.286,.944);
        b.relief(porch,0,1.406,.268,w-.225,1.603,.213,.186,.942);
        b.box(glow,{0,2.073,.272},{.677*w,.037,.023});
        if(level>2){
            b.box(sill,{0,.548,.298},{w-.116,.098,.246});
            b.box(metal,{0,.199,.171},{D-.411,.228,.176});
        }
    }
    if(!level)return;
    auto hand=a.shift({gate,0.,Z-.115});
    Booth sign(out,hand,q,4105,role==2?station:dispatch,need);
    double h=deck-.511,w=std::min(arch+.079,4.01);
    sign.relief(rind,0,h,-.086,w,.944,.849,.245,.923);
    unsigned title=!coastal?locks:role==2?transit:quay?(q.join&1?coaster:marina):
                  role==4?service:role==3?coastRoad:role==1?market:garden;
    double span=std::min(w-.348,.578*double(labelAdvance(text[title]))/21.);
    sign.sign(0,h,-.062,span,.578,title);
    if(level>=2)sign.box(glow,{0,h-.457,-.343},{w-.892,.042,.062});
    if(level>=3)for(int s:{-1,1}){
        out.box(a,metal,{gate+s*(.5*arch-.313),grade,0.},{.099,.007,D-.332});
    }
}

inline void Gallery::tenant(Kit& out,const Bay& g)const{
    double back=-Z+.119,depth=g.front-g.depth;
    course(out,stone,g.l()+.016,g.r()-.016,grade,deck-.342,
           back-.008,depth+.093,.261);
    shop(out,g,[&](Booth& b,Room& room){
        if(!level){
            // Even the one-shape pedestrian proxy must land on the
            // same finished floor or bench as the walking-scale actor.
            if(room.staffed()||room.seats()){
                room.floorSlab();
                if(room.seats())room.stools();
            }
            return;
        }
        room.furnish();
        // An independent public face along the leeward walk keeps
        // working stores and the market's back-of-house on one service
        // line. The door above the stair is on the other side.
        Booth outside=b;
        outside.a=a.shift({g.x,grade,back}).yaw(pi);
        double h=std::min(2.674,room.h-.672);
        double w=g.w-.629;
        outside.relief(g.use==dispatch?vent:g.use==domestic?residence:waterglass,
                        0,.5*h+.326,.072,w,h,.176,.153,.954);
        if(level<2)return;
        double x=(room.hand>0?.5:-.5)*(w-1.742);
        outside.relief(metal,x,1.235,.108,1.569,2.482,.143,.111,.993);
        outside.box(b.sealed?vent:atrium,{x,1.177,.109},{1.274,2.287,.039});
        if(level<3)return;
        outside.box(sill,{-.798*room.hand,.389,.126},{w-1.892,.159,.144});
        outside.box(glow,{x,2.483,.117},{.924,.029,.054});
        if(level>=4){
            outside.box(bronze,{x+.425,1.021,.151},{.051,.774,.057});
            outside.sign(x,1.741,.155,.787,.219,g.use==dispatch?freight:exit);
        }
    });
}
inline void Gallery::flight(Kit& out,const Bay& g)const{
    // One cast flight and two solid parapets. Keep the stair in front
    // of the shop line. The landing meets a full-size upper door.
    double stop=g.r()-1.754,start=stop-stairLength;
    double z=Z-1.015,dx=stop-start,dy=deck-grade;
    double angle=std::atan2(dy,dx);
    double len=std::sqrt(dx*dx+dy*dy);
    auto slope=a.shift({.5*(stop+start),.5*(deck+grade),z}).roll(angle);
    out.box(slope,stone,{.166,-.112,0.},{len-.219,.157,1.621});
    course(out,stone,stop-.173,g.r()-.079,grade,deck,z-.866,z+.866,.219);
    if(!level)return;
    auto edge=a.shift({.5*(stop+start),.5*(deck+grade)+.436,z}).roll(angle);
    for(int s:{-1,1}){
        out.box(edge,s<0?metal:rind,{0.,0.,s*.773},{len,.836,.113});
        out.box(edge,sill,{0.,.416,s*.773},{len,.079,.165});
    }
    out.box(a,rind,{g.r()-.931,deck+.433,z+.788},{1.704,.881,.123});
    out.box(a,rind,{g.r()-.137,deck+.433,z},{.134,.889,1.695});
    if(level<2)return;
    Booth b(out,a,q,g.seed+183,g.use,need);
    double x=g.r()-.935,front=Z-1.88;
    double h=std::min(2.422,cap-deck-.191);
    b.relief(metal,x,deck+.5*h,front,1.579,h,.494,.119,.988);
    b.box(atrium,{x,deck+.5*h,front},{1.343,h-.084,.044});
    b.box(glow,{x,deck+h-.022,front},{1.196,.058,.103});
    int steps=int(dy/.176+.5);
    for(int i=0;i<steps;i++){
        double x=start+(i+.5)*(dx/steps),y=grade+(i+.5)*(dy/steps);
        b.box(sill,{x,y-.021,z},{dx/steps+.006,dy/steps+.043,1.493});
        if(level>2&&i%3==0)
            b.box(glow,{x-.5*dx/steps,y,z+.386},{.024,.042,.474});
    }
    if(level>2){
        b.box(metal,{g.r()-.932,deck+.891,z+.788},{1.747,.067,.154});
        b.box(metal,{g.r()-.137,deck+.891,z},{.135,.069,1.715});
        b.sign(x,deck+.693*h,front+.037,1.1,.204,entry);
    }
}
inline void Gallery::returnWall(Kit& out,int s)const{
    if(!level)return;
    auto& g=bays[s<0?0:count-1];
    double rear=-Z+.151,front=g.front-.223;
    double span=front-rear,centre=.5*(front+rear);
    Booth end(out,a.shift({s*X,0.,centre}).yaw(s*.5*pi),q,g.seed,g.use,need);
    double w=std::min(span-.192,5.591);
    double top=std::min(2.659,deck-1.42);
    // The corner shop has two public addresses. Its side window
    // exposes the trade from down the street before the main entrance
    // is in view. The city-level name sits on the entresol above it.
    end.relief(stone,0,.5*deck,-.037,span+.171,deck-.158,.75,.256,.956);
    end.relief(porch,0,.5*top+.269,.031,w,top-.172,.387,.243,.931);
    double edge=std::min(D-.561,5.97);
    double high=std::min(.986,.281*edge);
    double mid=deck-.21;
    end.a=a.shift({s*X,0.,-.157}).yaw(s*.5*pi);
    // The returns identify either the adjoining tenant or the address
    // of the neighbourhood hall, in a natural signwriter's aspect ratio.
    unsigned word=end.name();
    if(coastal&&edge>4.61&&unit(g.seed+793)>.38){
        constexpr unsigned ward[][3]={{greenRoom,grove,garden},{market,cityExchange,seaside},
            {harborTrain,transit,hall},{coaster,moor,marina},{mill,glassware,brickworks},
            {lantern,peak,havenReach}};
        word=ward[role%6][architecture::choice(q.seed,g.seed+714)%3];
    }
    double aspect=double(labelAdvance(text[word]))/21.;
    span=std::min(edge-.418,aspect*high);
    high=std::min(high,1.173*span/aspect);
    double signX=(unit(g.seed+45)-.5)*(edge-span-.333);
    end.relief(sill,signX,mid,.006,span+.298,high+.194,.565,.242,.976);
    end.sign(signX,mid,.027,span,high,word);
    if(level<2)return;
    double f=upstairs();
    double width=f-rear;
    end.a=a.shift({s*X,0.,.5*(rear+f)}).yaw(s*.5*pi);
    double h=cap-deck-.673-.5*high;
    double bottom=cap-.367-h;
    int stories=h>4.37?2:1;
    double storey=h/stories;
    double opening=width-.149;
    for(int k=0;k<stories;++k){
        double low=bottom+storey*k;
        double y=low+.498*storey;
        // A separate stockroom behind these upper windows uses a
        // smaller warm-lit aperture than the civic room on the front.
        end.relief(sill,0,y,-.041,opening,storey-.135,.662,.291,.89);
        end.relief(k?galleria:office,0,y,.001,opening-.352,storey-.411,.391,.201,.949);
        if(level>2){
            int panes=std::max(1,int((opening-.32)/1.501+.31));
            for(int j=1;j<panes;j++)
                end.box(metal,{(double(j)/panes-.5)*(opening-.35),y,.006},
                        {.082,storey-.395,.088});
            end.box(sill,{0,low+.137,.017},{opening-.317,.164,.101});
        }
    }
    if(level>=3){
        end.a=a.shift({s*X,0.,centre}).yaw(s*.5*pi);
        end.box(sill,{0,.327,.012},{w-.076,.126,.117});
        end.box(glow,{0,top+.123,.021},{.487*w,.023,.042});
        int n=std::max(1,int(w/1.717));
        for(int i=1;i<n;++i)
            end.box(metal,{(double(i)/n-.5)*w,.5*top+.26,.021},{.062,top-.086,.094});
    }
}

}
