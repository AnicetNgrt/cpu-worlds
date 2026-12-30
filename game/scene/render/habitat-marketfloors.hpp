#pragma once
namespace peri::metropolis::tenancy {
inline constexpr int galleryFlag=1<<18;
#include "habitat-quarter.hpp"

// A public parcel is one walkable section of a block. It has a real
// cross passage at grade. Two solid tenancies carry an inhabited floor
// above the passage, with a second narrower floor on deeper sites.
// The survey below is also the contract with the population solver.
struct Gallery {
    const Parcel& q;
    Demand need;
    Axes a;
    int role,language;
    bool coastal,quay;
    unsigned level;
    double W,D,H,X,Z,arch,gate,deck,cap,grade=.047;
    int stone,rind,sill,glass,metal,glow;
    static constexpr double stairLength=6.04;
    struct Bay {
        double x,w,front,depth;
        unsigned seed,use;
        bool stair;
        Quarter::Type upper=Quarter::initial;
        double l()const{return x-.5*w;}
        double r()const{return x+.5*w;}
    };
    std::array<Bay,8> bays{};
    int count=0;
    double unit(unsigned seed)const{return need.unit(seed);}
    Gallery(const Parcel& lot):Gallery(lot,true){}
    // Visitors need the same doors, landings, staff positions and seat
    // axes as construction. Skip only the exterior finishes, which have
    // no bearing on the route. Keep the abbreviated survey private.
    template<class Visitor> static void occupants(const Parcel& lot,Visitor visit){
        Gallery(lot,false).life(visit);
    }
private:
    Gallery(const Parcel& lot,bool elevation):q(lot),a(Axes{q.p}.yaw(q.yaw)){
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
        if(coastal&&elevation){
            auto cast=Quarter::palette(need,role==4?repair:role==2?station:marketHall,
                                       language,quay,unit(15425));
            stone=cast.bearing;
            rind=cast.returnWall;
            sill=cast.cap;
            metal=cast.sash;
        }
        deck=3.92+.19*(language%3)+.25*unit(475);
        cap=H-(coastal?2.447:.61);
        arch=W>13.19?std::min(.228*W,3.291+1.231*unit(812)):0.;
        gate=arch?(unit(819)-.5)*std::min(.324*W,W-arch-9.314):0.;
        unsigned previous=~0u;
        auto wing=[&](double l,double r,unsigned key,bool west){
            double width=r-l;
            bool stair=coastal&&D>5.43&&width>8.34&&(west==(unit(813)>.5));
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
        if(coastal&&elevation){
            BlockClimate weather(a,q,need);
            auto prior=Quarter::initial;
            for(int i=0;i<count;++i){
                auto& g=bays[i];
                bool end=(!i&&!(q.join&1))||(i+1==count&&!(q.join&2));
                g.upper=Quarter::loft(need,weather,g.use,g.seed,g.w,2*Z-(g.stair?2.168:.167),
                                      quay,g.stair,end,prior);
                prior=g.upper;
            }
        }
    }
public:
    template<class Fn> void shop(Kit& out,const Bay& g,Fn fn)const{
        auto frame=a.shift({g.x,grade,g.front});
        Booth b(out,frame,q,g.seed,g.use,need);
        b.detached=false;
        b.primary=g.use==repair?metal:stone;
        b.clad=coastal?limestone:iron;
        if(g.upper!=Quarter::initial){
            auto local=Quarter::palette(need,g.use,language,quay,unit(g.seed+9972));
            b.primary=local.bearing;
            b.clad=local.returnWall;
        }
        b.lit=glow;
        Room room(b,g.w,g.depth,deck-.413-grade,g.stair&&role==2&&g.use==station);
        room.hood=mouth(g);
        if(coastal&&arch){
            if(std::abs(g.r()-(gate-.5*arch))<.033)room.hatch=1;
            if(std::abs(g.l()-(gate+.5*arch))<.033)room.hatch=-1;
        }
        fn(b,room);
    }
    // The span and passenger roster of the stair room share the
    // same physical plan at every scale. The aisle wraps the seats
    // to the right, where the weather throat opens to the landing.
    double upperCap(const Bay& g)const{
        return cap-std::min(.28*(cap-deck-2.08),.213+.231*(cap-deck))*unit(g.seed+9874);
    }
    int floors(double top)const{
        return std::clamp(int((top-deck)/3.345+.497),1,3);
    }
    struct Waiting {
        static constexpr double height=.448;
        double left,width,front,seat;
        int n;
        double axis(int j)const{return left+width*((j+.5)/n);}
    };
    Waiting landing(const Bay& g)const{
        if(!g.stair||!coastal||role!=2)return {};
        double top=upperCap(g),h=(top-deck)/floors(top);
        if(h<2.539||Z*2.-2.168<3.19)return {};
        double width=std::min(.426*g.w,4.59);
        double seat=Z-2.104-1.438;
        return {g.x-.162*g.w-.5*width,width,Z-2.104,seat,std::clamp(int(width/1.229),2,3)};
    }
    // The full name and its diffuser are two parts of one dry
    // entrance. No adjacent stair or planter cuts across the legend.
    Room::Hood mouth(const Bay& g)const{
        if(!g.stair)return {};
        double l=g.l()+.412,r=g.r()-1.754-stairLength-.311;
        double width=r-l;
        if(width<=1.41)return {};
        return {.5*(l+r)-g.x,width,std::min(.631,.247*width)};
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
                auto hall=landing(g);
                for(int j=0;j<hall.n;++j){
                    if(unit(g.seed+390+j)>.227+.579*need.activity())continue;
                    visit(a.at({hall.axis(j),deck,hall.seat}),q.yaw+.263*(unit(g.seed+301+j)-.5),
                          address(g.seed+180+j),.817,.813,0,hall.height);
                }
                if(role!=2)continue;
            }
            double walk=Z-g.front;
            if(!g.stair&&walk>1.297&&g.w>4.31)
                visit(a.at({g.x,grade,g.front+.526*walk}),q.yaw+pi,address(g.seed+1),
                      g.w-1.39,walk-.247,1,0.);
            // The pavement, stairs and hall are already counted.
            // These private uses have no counter or public seating.
            if(g.use==survey||g.use==domestic)continue;
            Kit empty;
            shop(empty,g,[&](Booth& b,Room& room){
                double near=room.counter-room.breadth,far=room.rear+.357;
                // The public stair occupies the outside walk. A
                // staffed counter behind the stair still opens to the
                // passage. Keep the clerk on the existing work floor.
                if(g.stair&&!room.assistance().span&&!room.crossing().open())return;
                if(room.staffed()){
                    auto desk=room.assistance();
                    double x=desk.span?desk.axis:room.work+.26*std::min(room.workW,3.)*(b.unit(802)-.5);
                    auto p=b.a.at({x,Room::floor,.5*(near+far)});
                    double turn=g.stair&&!desk.span?room.hatch*.93:0.;
                    visit(p,q.yaw+turn+.27*(b.unit(803)-.5),b.draw(9503),.83,.84,0,0.);
                }
                if(g.stair)return;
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

    void crown(Kit& out)const;
    void passage(Kit& out)const;
    void counter(Booth& b,Room::Hatch opening,int side)const;
    void tenant(Kit& out,const Bay& g)const;
    void flight(Kit& out,const Bay& g)const;
    void returnWall(Kit& out,int s)const;
    void jamb(Booth& b,Room& room,const Bay& g)const;
    void landingBase(Kit& out,const Bay& g,double left,double z)const;
    void vestibule(Kit& out,const Bay& g,double x)const;
    void assemble(Kit& out)const{
        int old=out.identity;
        out.identity=int(1+(architecture::choice(q.seed,57)&32767));
        // A flush bedding slab bears the full return. A normalised
        // corner cut on such a thin slab can undercut metres of wall.
        // Keep the paving chart on its original horizontal axes.
        out.box({a.base,a.x,a.z,a.y},coastal?footway:paving,
                {0.,0.,.5*grade},{2*(X+.048),2*(Z+.04),grade});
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
        Gallery::occupants(q,visit);
}

// Build the inhabited section above a single ground-floor tenancy.
// Every upper room has a bearing, a lantern side, a weather side and
// a roof drain. The width and setback follow the occupied room below.
// At a stair the entire assembly stops inside the head of the flight.
struct UpperRoom {
    const Gallery& plot;
    const Gallery::Bay& bay;
    const BlockClimate& weather;
    Booth b;
    const double x,w,limit,rear,z,d,hand,cap;
    const bool sea,clay;
    int solid,lip,joint,pane;
    double u(unsigned n)const{return plot.unit(bay.seed+n);}
    bool exposed(double edge)const{
        return edge>0.?!(plot.q.join&2)&&bay.r()>plot.X-.031:
                       !(plot.q.join&1)&&bay.l()<-plot.X+.031;
    }
    UpperRoom(Kit& out,const Gallery& p,const Gallery::Bay& g,const BlockClimate& c):
        plot(p),bay(g),weather(c),b(out,p.a,p.q,g.seed+9517,domestic,p.need),
        x(g.x),w(g.w-.039),limit(p.Z-(g.stair?2.104:.103)),rear(-p.Z+.064),
        z(.5*(limit+rear)),d(limit-rear),
        hand(g.stair?-1.:(c.sun>.56?c.lee:x>p.gate?1.:-1.)),
        cap(p.upperCap(g)),
        sea(p.coastal?(g.upper==Quarter::inlet||g.upper==Quarter::sawtooth||g.upper==Quarter::corner):
                      c.method==BlockClimate::coast),
        clay(p.coastal?g.upper==Quarter::vessel:c.method==BlockClimate::clay){
        solid=clay?(p.coastal?(p.language==1?limestone:brick):rust):
              sea?(p.coastal?(p.quay?enameled:limestone):iron):p.stone;
        lip=p.coastal?(clay?bronze:sea?(p.language&1?patina:bronze):heartwood):bronze;
        joint=p.coastal?(sea?patina:gunmetal):iron;
        if(p.coastal){
            auto local=Quarter::palette(p.need,g.use,p.language,p.quay,p.unit(g.seed+9972));
            solid=g.upper==Quarter::sawtooth?local.bearing:local.returnWall;
            lip=local.cap;
            joint=local.sash;
        }
        pane=g.use==domestic?residence:g.use==survey?lounge:g.use==station?atrium:p.glass;
    }
    void floor(){
        double low=plot.deck-.431;
        // A shallow shop may leave just 98 mm for its rear wall.
        // Seat the shoulder 51 mm back into that wall even at the
        // coarsest level, before any interior joinery is installed.
        // The extra depth stays inside the same upper floor outline.
        double inside=bay.front-bay.depth+.093;
        double bearing=std::min(.494*d,std::max(.372*d,z-inside+.051));
        b.fold(solid,{low,x,z,.482*w,bearing,.146},
                     {plot.deck,x,z,.499*w,.499*d,clay?.274:.169});
        if(b.level){
            b.fold(lip,{low+.121,x,z,.484*w,.467*d,.211},
                       {low+.251,x,z,.498*w,.494*d,.184});
        }
        // The narrow downlight is recessed into the soffit of the
        // supported slab. No fixture spans the transfer stair.
        if(b.level>=3&&!bay.stair&&plot.coastal){
            double f=std::min(z+.271*d,.5*(limit+bay.front));
            b.box(plot.glow,{x,low-.007,f},{std::min(2.427,w*.48),.032,.053});
        }
    }
    // The sea section grows wider as it rises out of reflected light.
    // The re-entrant face is sheltered by a projecting tapered nose.
    // Fins are set by aperture height and solar exposure.
    void coast(double y,double h,int level){
        double flare=std::min(.343*d,.382+.433*weather.sun+.29*u(903+level));
        if(level&1)flare*=.67;
        double edge=hand*w*.046;
        double drift=std::min(.5*flare,.104*d);
        double bottom=y+.189,top=y+h-.241;
        b.fold(lip,{y-.029,x-edge,z-drift,.431*w,.414*d-drift,.216},
                   {bottom+.071,x-.7*edge,z-drift,.448*w,.449*d-drift,.211});
        b.fold(level?pane:lounge,
               {bottom,x-.71*edge,z-drift,.416*w,.392*d-flare+drift,.236},
               {top+.027,x+.483*edge,z,.441*w,.386*d,.271});
        b.fold(solid,{top-.031,x+.461*edge,z,.436*w,.406*d,.241},
                     {y+h,x+.391*edge,z,.468*w,.489*d,.262});
        // Flank shear wall continues down the exposed end. The inner
        // face opens onto the room, never into the stair door.
        if(!b.level)return;
        double axis=x+hand*.376*w;
        b.fold(exposed(hand)?atrium:solid,
                     {y-.034,axis-hand*.079*w,z-.026*d,.101*w,.411*d,.197},
                     {y+h-.026,axis+hand*.021*w,z,.092*w,.471*d,.291});
        double front=z+.446*d;
        b.fold(lip,{top+.107,x+.371*edge,z,.47*w,.472*d,.192},
                   {y+h-.032,x+.341*edge,z,.479*w,.491*d,.226});
        if(!level&&!bay.stair&&plot.coastal){
            double depth=std::min(1.115,flare+.124);
            double width=std::min(.513*w,5.83);
            b.cistern(lip,x-hand*.121*w,y+.399,limit-.511*depth,width,depth,
                       std::min(h-.473,1.121+.687*u(4712)),.793,1945);
        }
        if(b.level<2)return;
        if(!level&&bay.stair)return;
        double width=std::min(.629*w,7.143);
        double centre=x-hand*.079*w;
        int n=std::clamp(int(width/(2.14-.55*weather.sun)),1,4);
        for(int i=1;i<=n;i++){
            double west=centre+width*(double(i)/(n+1)-.5);
            b.fold(joint,{bottom,west-.621*edge,z+.398*d-flare,.037,.113,.17},
                         {top+.034,west+.389*edge,front-.036*d,.041,.067,.117});
        }
        if(b.level>2&&weather.sun>.483){
            // A light shelf shades the near half of the glass, leaving
            // the rest exposed above the winter sun angle.
            double t=.673+.091*u(768+level);
            double at=bottom+t*(top-bottom),f=front-(1.-t)*flare;
            b.relief(lip,centre,at,f+.023,width,.128,.31,.217,.956);
        }
    }
    // One deep court steps out of the floor plate. Alternate the open
    // side so that a tree has the height of two storeys where possible.
    // The inhabited tower and rain gutter share a thick return wall.
    void court(double y,double h,int level,bool openAbove){
        double side=hand;
        double stem=x+side*.333*w;
        double clear=w*(.555+.079*u(281+level));
        double centre=x-side*.147*w;
        double reach=bay.stair?.12:std::min(.39*d,.731+.703*weather.sun+.334*u(73+level));
        if(level>0&&!openAbove)reach*=.487;
        double back=rear+.148,front=limit-reach;
        double z1=.5*(back+front),r=.5*(front-back);
        double base=y+.087,top=y+h-.187;
        // The sheltered glass sits behind a deep opening. The centre
        // of the inhabited volume moves inward, following its balcony.
        double pocket=recess(h);
        double inside=z1-.5*pocket,radius=r-.5*pocket;
        b.fold(level?pane:galleria,
               {base-.143,centre,inside,.5*clear,radius,.172},
               {top+.039,centre+side*.023*w,inside,.489*clear,radius,.146});
        if(pocket)stairGarden(front,pocket,y,h,level);
        bool outlook=exposed(side);
        b.fold(outlook?atrium:solid,{y-.051,stem-side*.028*w,z-.044*d,.163*w,.426*d,.218},
                                    {y+h-.037,stem,z-.013*d,.142*w,.459*d,.333});
        b.fold(lip,{top-.027,x,z1,.446*w,r+.02,.163},
                   {y+h,x,z1,.489*w,std::min(r+.191,.5*d-std::abs(z1-z)-.014),.219});
        if(!b.level)return;
        // A splayed end opens this room to the side street as well.
        bool open=exposed(-side);
        if(!open){
            b.fold(solid,{y-.069,x-side*.413*w,z1,.051*w,r*.963,.217},
                         {top+.087,x-side*.411*w,z1,.079*w,r*1.03,.161});
        }else{
            double outer=x-side*.384*w;
            double lower=y+.417;
            b.fold(solid,{y-.086,outer,z1,.101*w,r*.936,.244},
                         {lower,outer,z1,.109*w,r*.992,.181});
            b.fold(level?lounge:galleria,{lower-.043,outer,z1,.071*w,r*.879,.235},
                                         {top+.04,outer,z1+.061*r,.101*w,r*.907,.303});
            // A solid west-facing cheek receives the upper soil load.
            b.fold(solid,{lower-.064,outer,z1-.789*r,.072*w,.181*r,.192},
                         {top+.052,outer,z1-.563*r,.111*w,.284*r,.203});
            if(b.level>1){
                auto end=b;
                end.a=b.a.shift({x-side*.499*w,y,z1}).yaw(-side*.5*pi);
                double bayWidth=std::min(1.055*r,4.987);
                double depth=std::min(.653,.101*w);
                double soil=.687;
                end.cistern(lip,.273*r*side,soil,-.501*depth,bayWidth,depth,
                             std::min(h-.817,1.121+.671*u(846+level)),.784,968+level);
                if(b.level>2){
                    double cut=.761*r*side;
                    end.fold(joint,{.324,cut,-.047*w,.038,.021*w,.126},
                                   {h-.161,cut-side*.179*r,-.023*w,.057,.019*w,.262});
                    end.relief(lip,.16*r*side,h-.26,-.013,1.391*r,.178,.174,.196,.958);
                }
            }
        }
        double light=std::min(.177*w,1.379);
        double ox=stem-side*.017*w;
        double face=z+.438*d;
        if(!outlook)b.relief(level?atrium:lounge,ox,y+h*.498,face,.95*light,h*.798,
                             .143+.096*d,.207,.943);
        else b.fold(solid,{y-.023,stem,z,.157*w,.461*d,.187},
                          {y+.297,stem,z,.161*w,.457*d,.254});
        if(!bay.stair){
            double depth=std::min(1.379,reach+.118);
            double width=std::min(.479*w,6.531);
            double soil=y+.358;
            double fore=limit-depth*.527;
            b.fold(solid,{y-.177,centre,z,.505*clear,r,.163},
                         {y+.055,centre,z,.548*clear,.489*d,.22});
            double tall=std::min((openAbove?1.48:.833)*h,1.763+1.328*u(451+level));
            b.cistern(solid,centre-side*.039*w,soil,fore,width,depth,
                       tall,.655+.551*u(455),417+level);
            if(b.level>2){
                double a=centre+side*.454*clear;
                b.box(joint,{a,y+.5*h,front+.043},{.123,h-.112,.139});
                b.box(joint,{a,y+.266,.5*(front+fore)},{.121,.082,fore-front+.238});
            }
        }
        if(b.level<2)return;
        // The outer folded wall is the gutter for the terrace above.
        double crest=std::min(.497*d,.461*d+.062);
        b.fold(lip,{y-.021,ox+side*.512*light,z+.389*d,.034,.063*d,.282},
                   {top+.021,ox+side*.447*light,z+.417*d,.079,crest-.417*d,.219});
        if(b.level>2){
            b.box(joint,{ox,y+.108*h,face-.019},{1.09*light,.112,.166});
            if(!bay.stair)b.box(plot.glow,{centre,top-.041,front-.033},
                                              {std::min(1.764,clear*.537),.026,.117});
        }
    }
    // A pressure shell is thick below the skirt and thin above the
    // shoulder. One continuous bowed wall turns the corner, then
    // contracts round the exhaust light. Keep the volume asymmetrical.
    void vessel(double y,double h,int level){
        double drift=hand*.057*w;
        double base=y+.12*h,top=y+.771*h;
        double c=x-drift;
        b.neck(solid,{x,y-.091,z},{c,base+.213,z},.441*w,.46*d,.854,.973,.128);
        b.neck(level?pane:lounge,{c,base,z},{x+drift,top+.138,z+.024*d},
               .423*w,.446*d,.916,.823,.207);
        b.neck(solid,{x+drift,top,z},{x,y+h+.031,z-.019*d},
               .432*w,.464*d,.959,.713,.162);
        if(!b.level)return;
        double arm=x+hand*.326*w;
        b.neck(solid,{arm-.749*drift,y-.028,z},{arm+drift,y+h-.104,z},
               .115*w,.379*d,.812,.574,.377);
        b.neck(lip,{x+drift,top-.083,z},{x+.751*drift,top+.093,z},
               .439*w,.476*d,.916,.973,.111);
        if(!bay.stair&&plot.coastal&&!level){
            double depth=std::min(.293*d,1.087);
            b.cistern(lip,x-hand*.073*w,base+.157,limit-.523*depth,
                       std::min(.483*w,5.42),depth,1.359,.634,935);
        }
        if(b.level<2)return;
        // The edge of the inner pressure vessel is reinforced only at
        // the wider openings. The ribs tie into the displaced shoulders.
        for(int k:{-1,1}){
            double shift=k*.241*w;
            b.neck(lip,{c+shift,base-.077,z+.328*d},
                       {x+drift+.853*shift,top+.079,z+.339*d},.093,.079*d,.947,.763,.162);
        }
        if(b.level<3)return;
        double length=.237*w;
        double centre=arm-.541*drift;
        b.ovalFace(skylight,centre,y+.537*h,z+.395*d,length,.527*h,.327,.868);
        b.neck(lip,{c,base-.094,z},{c,base+.038,z},.437*w,.476*d,.897,.971,.064);
    }
    // The stairs and lobby share an unobstructed aisle around the seats.
    // Back-of-house services open onto one side. The short windscreen
    // stays over the street parapet and leaves the other side open.
    void waiting(double y,double h,Gallery::Waiting plan){
        double ledge=limit-.121,back=std::max(rear+.269,limit-3.639);
        double arch=y+h-.279;
        int shell=plot.language&1?patina:enameled,stone=sea?limestone:solid;
        double l=x-.5*w,r=x+.5*w;
        double axis=plan.left+.5*plan.width;
        double fore=plan.seat;
        // The end pier narrows with the first seat. Keep the arm,
        // shoulder and recess clear even on a short return wall.
        double pier=plan.left-l-.178;
        double shoulder=l+.5*pier;
        b.fold(clay?limestone:heartwood,
               {y-.036,x,.5*(back+rear),.467*w,.5*(back-rear),.116},
               {arch+.078,x,.5*(back+rear),.482*w,.5*(back-rear),.149});
        b.fold(sea?patina:stone,{y-.051,shoulder,z-.069*d,.463*pier,.391*d,.236},
                     {arch+.119,shoulder+.017*pier,z-.026*d,.479*pier,.444*d,.296});
        b.fold(shell,{arch,x,z,.469*w,.443*d,.179},
                     {y+h,x,z,.496*w,.498*d,.128});
        // Timber seats and the cast plinth are permanent support
        // geometry. They must survive every change in mesh density.
        double height=plan.height;
        double pitch=plan.width/plan.n;
        b.fold(stone,{y-.028,axis,fore-.071,.469*plan.width,.174,.161},
                     {y+height-.067,axis,fore-.048,.492*plan.width,.211,.196});
        for(int i=0;i<plan.n;i++){
            b.box(heartwood,{plan.axis(i),y+height-.048,fore},{pitch-.037,.096,.388});
            b.board(488+i);
        }
        // Recessed weather return. A rising sill stops short of the
        // arriving passenger and the public opening beyond the last step.
        double width=w-1.719,centre=l+.5*width;
        b.fold(stone,{y-.019,centre,ledge-.127,.494*width,.187,.178},
                     {y+.523,centre,ledge-.076,.487*width,.167,.229});
        if(!b.level)return;
        double ex=r-.287;
        b.neck(stone,{ex,y-.037,z-.033*d},{ex-.028,y+.391,z},
               .243,.469*d,.961,.997,.124);
        b.neck(sea?atrium:lounge,{ex-.043,y+.309,z},{ex-.017,arch+.079,z-.007*d},
               .233,.437*d,.793,.931,.169);
        b.neck(lip,{ex-.021,arch-.132,z},{ex,arch+.164,z},
               .251,.469*d,.968,.877,.231);
        double west=plan.left+plan.width+.437,east=r-1.923;
        double glazing=std::min(east-west,2.597);
        if(glazing>1.284){
            double cx=east-.5*glazing;
            // The glazed lower rail and high fanlight leave an open
            // band at eye height, even on a deep landing.
            b.neck(office,{cx,y+.476,ledge-.073},{cx-.011,y+1.152,ledge-.093},
                   .486*glazing,.069,.962,.993,.089);
            b.neck(atrium,{cx-.033,arch-.514,ledge-.101},{cx-.043,arch+.038,ledge-.119},
                   .486*glazing,.069,.993,.961,.109);
            b.box(lip,{cx,y+1.133,ledge-.088},{glazing,.058,.191});
            b.box(joint,{cx,arch-.502,ledge-.097},{glazing,.046,.183});
            for(int s:{-1,1}){
                double k=cx+s*.452*glazing;
                b.neck(joint,{k,y+.428,ledge-.073},{k-.04,arch+.081,ledge-.119},
                       .043,.091,.986,.991,.098);
            }
            b.box(lip,{cx,arch-.133,ledge-.124},{glazing,.266,.207});
        }
        double depth=std::min(.833,.204*d);
        b.cistern(clay?tiles:lip,shoulder,y+.736,limit-.524*depth,.882*pier,depth,
                  std::min(h-1.207,1.357+.544*u(6431)),.632,6327);
        b.relief(lip,centre,y+.989,ledge+.078,width*.994,.069,.153,.197,.982);
        b.relief(railing,centre,y+.737,ledge+.021,width*.967,.477,.047,.097,.996);
        b.relief(joint,axis,y+.684,fore-.237,plan.width-.041,.647,.111,.181,.972);
        if(b.level<2)return;

        // A series of folded frames spans the covered passage. Each
        // sits on the ticket-hall wall and carries the fascia at the eave.
        double low=plan.left-.116,high=r-.486;
        int bays=std::clamp(int((high-low)/2.336+.5),3,9);
        double module=(high-low)/bays;
        double run=ledge-back-.146;
        double rail=back+.076;
        double beam=std::min(.173,h-2.389);
        b.box(joint,{.5*(low+high),arch-.067,ledge-.176},{high-low+.146,.178,.227});
        b.box(stone,{.5*(low+high),y+.391,back+.034},{high-low,.817,.134});
        // Let the brace spring from the common head of the ticket
        // window and timetable. Low rooms use the shallower haunch.
        double spring=std::max(arch-.548,y+std::min(h-.476,2.509));
        for(int j=0;j<=bays;j++){
            double centre=low+j*module;
            b.fold(joint,{arch-beam,centre,back+.5*run,.068,.497*run,.122},
                         {arch+.082,centre,back+.5*run,.103,.524*run,.121});
            b.fold(lip,{spring,centre,back+.119,.061,.101,.161},
                       {arch-.043,centre,back+.376,.078,.426,.146});
            if(centre>=r-2.61)continue;
            b.box(joint,{centre,y+.5*(arch-y),back+.064},{.109,arch-y,.194});
        }
        // The departure board sits inside the shelter, opposite the
        // street. It belongs to the room, never the glazing above.
        double at=y+std::min(h-.807,2.184);
        double span=std::min(3.017,plan.width*.874);
        b.relief(gunmetal,axis,at,rail+.127,span+.244,.552,.222,.229,.958);
        b.imprint(tickets,axis,at,rail+.144,span,.398);
        double glow=std::min(2.452,plan.width*.767);
        b.box(warm,{axis,arch-.054,fore+.317},{glow,.115,.254});
        b.kit.parts.back().origin=5925363.f;
        if(b.level<3)return;

        // A service window has a recessed sill, a ticket reader and
        // shuttered returns. The shallow shelf leaves a continuous aisle
        // from the stair to the back of the last seat.
        double liftX=r-1.496;
        double glass=std::min(3.408,liftX-1.254-west),cab=west+.5*glass;
        if(glass>1.01){
            double top=std::min(2.212,h-.563);
            double H=top-1.021;
            b.relief(iron,cab,y+.561,back+.275,glass,1.136,.281,.107,.991);
            b.relief(atrium,cab,y+1.021+.5*H,back+.147,glass,H,.145,.116,.983);
            b.relief(heartwood,cab,y+1.057,back+.581,glass+.116,.107,.528,.124,.984);
            b.relief(bronze,cab,y+.937,back+.309,.948*glass,.047,.082,.046,.986);
            b.relief(joint,cab,y+top-.071,back+.281,glass+.077,.244,.273,.163,.99);
            b.imprint(assist,cab,y+top-.063,back+.303,glass*.878,.203);
            b.box(bronze,{cab,y+top-.206,back+.312},{glass*.846,.068,.271});
            b.box(warm,{cab,y+top-.237,back+.359},{glass*.791,.052,.151});
            b.kit.parts.back().origin=5925363.f;
            for(int s:{-1,1}){
                double cx=cab+s*.472*glass;
                b.box(lip,{cx,y+1.04+.48*H,back+.201},{.074,H,.202});
            }
            double reader=cab+.268*glass;
            b.fold(gunmetal,{y+1.089,reader,back+.411,.188,.132,.178},
                             {y+1.357,reader,back+.314,.147,.088,.212});
            b.box(cool,{reader,y+1.216,back+.478},{.179,.039,.037});
            b.box(bronze,{reader,y+1.151,back+.507},{.216,.024,.044});
        }
        // This balcony serves a ticket desk and seating. Only real
        // guideway platforms display a boarding instruction.
        double signHeight=std::min(.666,h-2.734);
        if(signHeight>.396){
            double at=west-.274,level=arch-.242-.5*signHeight,axisZ=fore-.223;
            int way=waitRoom;
            b.box(joint,{at,level,axisZ},{.192,signHeight,1.897});
            for(int s:{-1,1}){
                Booth face=b;
                face.a=b.a.shift({at,level,axisZ}).yaw(.5*pi*s);
                face.imprint(way,0,.147*signHeight,.117,1.699,.397*signHeight);
                face.imprint(tickets,0,-.224*signHeight,.117,
                             1.527,.226*signHeight);
                b.box(bronze,{at,arch-.121,axisZ+s*.659},{.053,.286,.051});
            }
        }
        // The staff hatch behind the desk does not give platform access.
        double gate=std::min(2.314,h-.674),V=back+.167;
        b.relief(joint,liftX,y+gate*.5,V,2.093,gate,.273,.169,.952);
        for(int s:{-1,1}){
            b.relief(s==1?bronze:lip,liftX+.391*s,y+.479*gate,V+.017,
                     .764,.952*gate,.134,.093,.974);
            b.box(gunmetal,{liftX+.385*s,y+gate*.694,V+.031},{.442,.479,.054});
        }
        b.box(cool,{liftX,y+gate-.041,V+.026},{1.337,.057,.091});
        b.box(lip,{liftX,y+.039,V+.064},{1.884,.074,.215});
        double head=std::min(h-.543,gate+.297);
        b.relief(gunmetal,liftX,y+head,V+.031,1.391,.387,.249,.144,.947);
        b.imprint(service,liftX,y+head,V+.058,1.143,.299);
        b.box(lip,{axis,y+.935,ledge-.063},{plan.width,.092,.218});
        b.box(warm,{axis,y+.882,ledge-.109},{plan.width*.823,.036,.097});
        b.kit.parts.back().origin=5925363.f;
        for(int i=0;i<plan.n;i++){
            b.relief(heartwood,plan.axis(i),y+.757,fore-.218,pitch-.069,.443,.139,.201,.971);
            b.board(609+i);
        }
        int cells=std::clamp(int(width/1.704),3,9);
        for(int j=1;j<cells;++j){
            double x=centre+.961*width*(double(j)/cells-.5);
            b.box(lip,{x,y+.771,ledge-.019},{.044,.514,.149});
        }
        b.fold(lip,{arch+.031,x,z,.473*w,.469*d,.151},
                   {arch+.133,x,z,.482*w,.493*d,.097});
        if(b.level<4)return;

        // Diffusers alternate along the vault. Each has a separate
        // reveal and a real light source facing the sheltered walk.
        for(int j=0;j<bays;j+=2){
            double cx=low+module*(j+.5);
            double span=.667*module;
            b.box(iron,{cx,arch-.022,back+.921},{span+.147,.139,.246});
            b.box(j%4?cool:warm,{cx,arch-.077,back+.921},{span,.066,.123});
            b.kit.parts.back().origin=j%4?5925362.f:5925363.f;
        }
        // Bronze strips close the joints between stone pavers and
        // mark the turn from the public stair to the ticket reader.
        double row=fore-.716;
        for(int j=0;j<bays;j++){
            double cx=low+(j+.5)*module;
            b.box(limestone,{cx,y+.001,row},{module-.013,.012,.611});
            b.box(bronze,{cx,y+.006,row+.261},{module-.048,.014,.046});
        }
    }
    // Roof farming follows the climate and use of the room beneath it.
    // Sheltered yards catch water on two unequal leaves, a long seaward
    // frontage needs a high wind screen, and a service lease can carry
    // a glazed reservoir below a planted upper level.
    template<class Sow>
    bool harvest(Booth& deck,double X,double Z,double base,double H,double sign,
                 double wet,const Sow& sow)const{
        if(bay.stair||X<1.24||Z<.614||H<1.861)return false;
        const double open=weather.open;
        const bool kitchen=bay.use==cafe||bay.use==marketHall;
        const bool works=bay.use==medicine||bay.use==repair||bay.use==survey;
        double grow=.279+.427*plot.need.residents+.264*wet+.176*clay;
        double shelter=.077+.477*open+.219*sea+.259*weather.sun;
        double collect=.216+.334*kitchen+.317*works+.161*(1.-wet);
        double t=u(8201)*(grow+shelter+collect+.674);
        if(t>=grow+shelter+collect)return false;
        int metal=wet>.583?patina:plot.metal;
        double skew=2.*u(8202)-1.;
        if(t<collect&&u(8203)<.656+.213*works){
            // A high butterfly roof drains to a vertical cistern.
            // Draw each canopy and its strut from the same three
            // bearing lines. The opposite edge stays open to the sky.
            double seam=sign*X*(.07+.296*u(8207));
            double throat=-.347*Z;
            double sill=base+H*(.352+.212*u(8209));
            deck.fold(joint,{base-.086,seam,throat,.213*X,.324*Z,.292},
                            {base+.181,seam,throat,.191*X,.311*Z,.139});
            deck.fold(skylight,{base+.104,seam,throat,.167*X,.296*Z,.151},
                          {sill+.013,seam,throat,.126*X,.354*Z,.337});
            Axes span{deck.a.base,deck.a.z,deck.a.y,deck.a.x};
            for(int j:{-1,1}){
                const double dir=sign*j;
                double x1=dir*X*(j<0?.784+.139*u(8211):.596+.271*u(8213));
                double depth=(j<0?.497:.349+.119*u(8215))*Z;
                double z1=(-.306+.081*j*skew)*Z;
                double peak=base+H*(j<0?.718+.174*u(8221):.577+.174*u(8223));
                double toe=seam-dir*.014;
                double a=j<0?.641:.531;
                double z2=throat+(z1-throat)*a;
                double foot=seam+.319*(x1-seam);
                double x2=toe+(x1-toe)*a;
                double y2=sill+(peak-sill)*a;
                double post=std::min(.122,.091*X);
                deck.fold(lip,{base-.051,foot,throat,1.31*post,.183*Z,.196},
                              {y2+.021,x2,z2,.697*post,.193*Z,.116});
                deck.kit.loft(span,(j<0||works)?skylight:metal,
                    {toe,throat,sill,.413*Z,.071,.173},
                    {x1,z1,peak,depth,.054,.226});
                deck.tag();
                if(deck.level>1){
                    for(int edge:{-1,1}){
                        double lip=std::min(.057,.066*Z);
                        deck.kit.loft(span,metal,
                            {seam,throat+edge*.391*Z,sill+.019,lip,.083,.194},
                            {x1+.017*dir,z1+edge*.942*depth,peak+.013,.71*lip,.057,.149});
                        deck.tag();
                    }
                }
            }
            if(deck.level){
                // The low gutter shares a jamb with the supply side.
                deck.box(metal,{seam,sill+.061,-.223*Z},{.147,.091,1.169*Z});
                deck.box(metal,{seam,.5*(sill+base)+.027,.294*Z},{.111,sill-base+.088,.131});
            }
            sow(-sign*.066*X,.567*Z,.812*X,.312*Z,8301,kitchen?3:2,.0);
        }else if(t<collect+shelter&&t>=collect){
            // Lift the sloping windward glass from a buried curb to
            // the head of each support. The steep side shades a
            // single bed, with its harvest aisle on the leeward side.
            double reach=X*(.557+.264*u(8302));
            double front=sign*(X-reach)*.517;
            double back=front+.089*skew*X;
            double top=base+H*(.614+.276*u(8307));
            double high=(-.267+.149*skew)*Z;
            double heel=-.863*Z;
            // The through draught comes from below the glass. Two
            // branching piers leave the bed open to low winter light.
            for(int side:{-1,1}){
                deck.fold(solid,{base-.091,front+side*.584*reach,-.391*Z,.106*reach,.204*Z,.216},
                        {top-.017,back+side*.52*reach,high,.071*reach,.126*Z,.143});
            }
            deck.kit.loft(deck.a,skylight,
                {heel,front,base+.113,.974*reach,.174,.179},
                {high+.056*Z,back,top,.796*reach,.077,.139});
            deck.tag();
            if(deck.level){
                deck.box(metal,{back,top+.033,high},{1.664*reach,.143,.151*Z});
                if(deck.level>1){
                    int n=std::clamp(int(1.241*reach),2,7);
                    for(int j=0;j<=n;++j){
                        double dx=(1.882*j/n-.941)*reach;
                        deck.kit.loft(deck.a,metal,
                            {heel+.019,front+dx,base+.237,.031,.087,.114},
                            {high+.041*Z,back+.814*dx,top+.056,.029,.056,.073});
                        deck.tag();
                    }
                }
            }
            double a=std::min(.716*X,reach*1.12);
            sow(-.053*X*sign,.421*Z,a,.334*Z,8371,sea?2:0,
                H*(.074+.094*u(8317)));
        }else if(t<collect||clay||Z<1.107){
            // A thermal chimney starts at the pump chamber. Its cowl
            // opens away from the crown and above the grating. On
            // shallow blocks there is room for a single orchard cell.
            double x=sign*X*(.476+.094*u(8401)),z=-.131*Z;
            double a=std::min(.306*X,.746*Z),r=std::min(.587*Z,1.471*a);
            double bend=.277*a*sign;
            double mid=base+H*(.373+.217*u(8403)),top=base+H*(.777+.119*u(8405));
            deck.neck(solid,{x,base-.077,z},{x,mid,z},a,r,.733,1.,.207);
            deck.neck(skylight,{x,mid-.073,z},{x+bend,top-.104,z+.214*r},
                      a,r,.962,.541,.067);
            deck.neck(metal,{x+bend,top-.171,z+.214*r},{x+bend,top,z+.214*r},
                      .733*a,.74*r,.743,.896,.084);
            if(deck.level){
                deck.neck(obsidian,{x+bend,top-.063,z+.214*r},{x+bend,top+.029,z+.214*r},
                          .559*a,.587*r,.911,.966,.076);
                if(deck.level>1)deck.neck(lip,{x,mid-.143,z},{x,mid-.033,z},1.04*a,1.037*r,.978,.991,.055);
            }
            sow(-sign*.369*X,.019*Z,.516*X,.779*Z,8473,0,.0);
        }else{
            // The higher bay holds a continuous water jacket beneath
            // the filter. Its free edge feeds a curtain of runners.
            double w=.561+.174*u(8503);
            double a=sign*X*(.913-w);
            double h=H*(.214+.129*u(8507));
            sow(a,-.314*Z,w*X,.418*Z,8523,0,h,.31*Z);
            double arm=.321+.117*u(8511);
            sow(-sign*.417*X,.594*Z,arm*X,.264*Z,8591,3,.0);
        }
        return true;
    }
    // Locate the actual top of the last occupied room. A gallery court
    // can step back more than a metre behind the front of the parcel.
    // The light well and the root table each need a bearing on that plate.
    void orchard(double y){
        int n=plot.floors(y);
        bool landing=n==1&&plot.landing(bay).n;
        double x0=x,z0=z,rx=.431*w,rz=.433*d;
        if(!landing){
            if(clay){
                // The lower bearing fits inside the vessel's neck. The
                // widening shoulder supports the two sides of the crown.
                z0-=.019*d;
                rx=.412*w;rz=.426*d;
                b.neck(lip,{x,y-.079,z0},{x,y+.133,z0},rx,rz,.686,1.,.092);
            }else if(sea)x0+=.017986*hand*w;
            else{
                double reach=bay.stair?.12:std::min(.39*d,.731+.703*weather.sun+.334*u(73+n-1));
                if(n>1)reach*=.487;
                z0=.5*(rear+.148+limit-reach);
                rz=std::min(.5*(limit-reach-rear-.148)+.089,.5*d-std::abs(z0-z)-.033);
            }
        }
        // Rotate the service strip with a change of span rather than
        // applying the same arrangement to all the tenancies on a block.
        auto roof=b;
        bool turn=rx<.79*rz||(.72*rx<rz&&u(4179)<.33);
        roof.a=b.a.shift({x0,y,z0}).yaw(turn?.5*pi:0.);
        if(turn)std::swap(rx,rz);
        if(clay&&!landing)y+=.112;
        double base=clay&&!landing?.112:0.;
        double head=plot.H-y-.093;
        const double handed=u(4181)<.23?-hand:hand;
        const double moisture=std::clamp(.17+.37*plot.need.residents+.19*plot.need.service+
                .191*weather.sun+.211*plot.need.accent(631)+.13*u(4183)-.119*weather.open,.12,.934);
        const double choice=u(4187)+.21*moisture-.187*weather.open;
        auto lantern=[&](double X,double Z,double a,double r,bool round){
            double h=std::min(head-.071,.349+.454*weather.sun+.472*u(4223));
            if(round){
                roof.neck(joint,{X,base-.077,Z},{X,base+.231,Z},a,r,.811,1.,.037);
                roof.neck(skylight,{X,base+.179,Z},{X+.109*handed*a,base+h,Z-.121*r},
                          .912*a,.914*r,.99,.538,.121);
            }else{
                roof.fold(joint,{base-.086,X,Z,.882*a,.891*r,.183},
                                {base+.151,X,Z,a,r,.236});
                roof.fold(skylight,{base+.096,X,Z,.943*a,.892*r,.183},
                                   {base+h,X+.114*handed*a,Z+.236*r,.643*a,.561*r,.219});
            }
            if(roof.level>1){
                roof.box(lip,{X,base+.158,Z-.879*r},{1.227*a,.084,.144*r});
                roof.box(joint,{X,base+.157,Z+.916*r},{1.071*a,.073,.193*r});
            }
        };
        auto patch=[&](double X,double Z,double a,double r,unsigned key,int role,double lift=0.,double clear=0.){
            // Continuous wicking media need far less soil than a fruit
            // tree. The broadest cells thicken over a supporting pier.
            double soil=std::clamp(.113+.27*r+.111*moisture+.086*u(key),.194,.778);
            if(role==3)soil*=.589;
            double sill=base+lift;
            double air=std::min(head-soil-lift-.043,.926+.866*moisture+.489*u(key+1)+.67*r);
            double high=sill+soil;
            auto zone=yard::arboretum::RootZone::section(soil,.64*rx*rz/(a*r),
                                           plot.need.service,weather.open,moisture);
            bool circle=(clay&&u(key+2)<.49)||role==1||u(key+2)<.131;
            if(lift>.0){
                roof.fold(skylight,{base-.086,X,Z,.616*a,.588*r,.313},
                           {sill+.029,X,Z,.796*a,.754*r,.252});
                if(roof.level>1){
                    for(int dir:{-1,1}){
                        double foot=X+dir*.507*a,wall=X+dir*.681*a;
                        roof.fold(joint,{base-.047,foot,Z,.063*a,.496*r,.179},
                                  {sill+.027,wall,Z,.079*a,.643*r,.153});
                    }
                }
            }
            if(circle)
                roof.neck(solid,{X,sill-.071,Z},{X,high-.014,Z},a,r,.684,1.,.104);
            else
                roof.fold(lip,{sill-.105,X,Z,.819*a,.761*r,.163},
                              {high-.014,X,Z,a,r,.211+.197*u(key+3)});
            auto site=roof.a.shift({X,high,Z});
            if(circle)
                roof.kit.profile(site,moss,{0,-.063,0},{0,.009,0},.951*a,.933*r,.964,1.,.036);
            else
                // The lower chamfer must fit the inclined metal face
                // 39 mm below its lip, including the shallowest tray.
                roof.kit.loft({site.base,site.x,site.z,site.y},moss,
                    {-.053,.0,.0,.922*a,.906*r,.379},{.011,.0,.0,.914*a,.902*r,.391});
            roof.kit.parts.back().origin=yard::arboretum::RootZone::ground(b.draw(key+57),zone.supply);
            // An uphill pressure return and a lower hand-removable
            // filter, both seated on the structural face of the pan.
            if(roof.level>1){
                auto rim=roof;
                rim.a=site;
                double pipe=(circle?.733:.831)*r;
                rim.box(joint,{0,-.017,-pipe},{.914*a,.093,.083*r});
                if(roof.level>2){
                    rim.box(plot.metal,{.197*a,.003,-pipe},{.309*a,.087,.132*r});
                    rim.box(iron,{.197*a,.041,-pipe},{.211*a,.049,.079*r});
                }
            }
            if(air<.181)return;
            int detail=roof.level<2?0:int(roof.level)-1;
            double span=(circle?.801:.858)*a,across=(circle?.603:.736)*r;
            auto id=b.draw(key+113);
            auto canopy=yard::arboretum::Copse{roof.kit,site,span,air,across,id,detail,
                                              zone.supply,weather.open,0.};
            if(role==1)canopy.marsh();
            else canopy.orchard(zone.medium,role);
            if(lift>.211&&r>.416&&a>1.17){
                double front=std::min((clear>0.?clear:rz*.969)-Z,r+.493*lift+.427);
                double rear=.392*r;
                double depth=(front-rear)*.5;
                auto edge=site.shift({0,0,rear+depth});
                auto vines=yard::arboretum::Copse{roof.kit,edge,.647*a,.376,depth,id^0xc8285u,
                                                  detail,zone.supply,weather.open,soil+lift-.091};
                vines.curtain(r+.012-rear-depth);
            }
            // Low crops grow in the open crescents beyond the trunks.
            // Every root is inside both the round and folded soil cuts.
            // A cluster close to the open rim can flower first.
            if(roof.level>1&&a>.647&&r>.307){
                int n=std::clamp(int(1.472+.836*a),2,5);
                unsigned start=b.draw(key+1397);
                double supply=zone.supply;
                yard::arboretum::Copse edge{roof.kit,site,.951*a,air,.941*r,start,0,
                                            supply,weather.open,.058};
                for(int j=0;j<n;++j){
                    if(roof.level<3&&j!=0)break;
                    unsigned k=key+5201+71*j;
                    double flip=((start&1u)!=unsigned(j&1))?1.:-1.;
                    double q=(2.*j+1.-n+.53*(u(k)-.5))/n;
                    double tx=a*.731*q;
                    double tz=flip*r*(.513+.107*u(k+1))*(1.-.139*q*q);
                    double w=std::min({.867,air*.704,1.77*a/n,1.174*r});
                    double h=w*(.491+.459*u(k+3));
                    Pt root{tx,0,tz};
                    unsigned kind=weather.open>.779?2u:role==3?1u:u(k+7)<supply?0u:2u;
                    edge.shoot(root,w,h,kind,k+9,.193*(u(k+4)-.5));
                    if(roof.level<4||u(k+6)>.186+.447*supply)continue;
                    double spread=std::min({.238,.442*w,.27*air});
                    Pt bud{tx*.914,std::min(air-spread,.89*h+.084),tz*.946};
                    edge.stem(root,bud,.01,.46,k+11);
                    edge.shoot(bud,spread,.89*spread,3,k+13,.131*flip);
                }
            }
            // Along the wet margin a continuous lower storey shelters
            // the young roots. Keep a bare strip along the return pipe.
            if(r>.49&&a>.571){
                int n=(a>2.93&&u(key+901)>.38?3:2);
                for(int j=0;j<n;++j){
                    unsigned k=9861+key+33*j;
                    double dx=(j*2.+1.-n)*.901*span/n;
                    double dz=(j==0?.357:-.236)*across;
                    double h=std::min({.491*air,(.17+.467*u(k))*r,1.169});
                    canopy.crown({dx,h,dz},{.984*span/n,h,.579*across},k,
                                    .469+.31*u(k+2),0.,0.,h<.411);
                }
            }
        };
        if(harvest(roof,rx,rz,base,head,handed,moisture,patch))return;
        // Topology belongs to the supply network and the shop below.
        // Leave a clear band between any two raised mouths.
        if(choice<.061){
            // Sheltered shade roof and a pair of flanking nursery cells.
            lantern(-.147*rx*handed,.107*rz,.411*rx,.703*rz,false);
            patch(handed*.637*rx,-.17*rz,.296*rx,.671*rz,4231,2);
            patch(-handed*.773*rx,-.093*rz,.184*rx,.649*rz,4271,3);
        }else if(choice<.171){
            double c=handed*.319*rx;
            lantern(c,-.041*rz,.571*rx,.708*rz,clay);
            patch(-handed*.597*rx,.079*rz,.283*rx,.573*rz,4317,3);
        }else if(choice<.321){
            // Long drier roofs grow an espalier along the sunny edge.
            patch(handed*.017*rx,.536*rz,.921*rx,.384*rz,4321,0);
            patch(-handed*.421*rx,-.353*rz,.503*rx,.437*rz,4347,3);
            lantern(handed*.574*rx,-.436*rz,.343*rx,.362*rz,false);
        }else if(choice<.486){
            patch(-handed*.287*rx,.016*rz,.647*rx,.797*rz,4393,bay.use==domestic?2:0);
            lantern(handed*.613*rx,-.081*rz,.222*rx,.531*rz,true);
        }else if(choice<.643){
            // A broad root cell over the full occupied section needs
            // no extra bearing. Light enters through the side glazing.
            patch(-.023*rx*handed,-.031*rz,.937*rx,.889*rz,4439,0);
        }else if(choice<.826){
            double edge=u(4451)<.573?1.:-1.;
            patch(-handed*.079*rx,edge*.296*rz,.797*rx,.573*rz,4497,0);
            lantern(handed*.096*rx,-edge*.573*rz,.693*rx,.236*rz,false);
        }else if(choice<.913){
            patch(-handed*.334*rx,-.311*rz,.587*rx,.586*rz,4501,0);
            patch(handed*.587*rx,-.221*rz,.311*rx,.663*rz,4507,3);
            patch(-handed*.157*rx,.688*rz,.683*rx,.214*rz,4513,1);
        }else{
            patch(-.521*rx*handed,.057*rz,.381*rx,.649*rz,4523,1);
            patch(.397*rx*handed,-.041*rz,.482*rx,.821*rz,4587,2);
            if(roof.level>1){
                roof.box(joint,{0,base+.034,-.14*rz},{1.273*rx,.151,.117});
                roof.box(patina,{0,base+.067,.071*rz},{1.163*rx,.076,.085});
            }
        }
    }
    void roof(double y){
        if(plot.coastal){orchard(y);return;}
        const double c=x+hand*.218*w;
        double span=.371*w;
        double r=std::min(.31*d,1.417);
        double top=std::min(plot.H-.072,y+.457);
        if(clay){
            b.neck(solid,{x,y-.104,z},{x+.091*hand*w,top-.08,z-.086*d},
                   .371*w,.403*d,.919,.437,.141);
            if(b.level)b.neck(skylight,{x+.086*hand*w,top-.142,z-.086*d},
                   {x+.093*hand*w,top,z-.086*d},.181*w,.216*d,.912,.811,.176);
        }else{
            // The higher lip is a northlight over the working space.
            // Opposite it, water drains to the stair or the roof garden.
            b.fold(joint,{y-.183,c,z,.574*span,r,.216},
                         {y+.103,c,z,.571*span,r,.211});
            if(b.level){
                b.fold(skylight,{y+.051,c,z,.519*span,.931*r,.246},
                                {top,c-hand*.061*w,z-.249*r,.344*span,.431*r,.316});
            }
        }
    }
#include "habitat-saltrooms.hpp"
#include "habitat-chambers.hpp"
    void build(){
        const int shape=section();
        if(shape)cladding(shape);
        floor();
        int n=plot.floors(cap);
        double h=(cap-plot.deck)/n;
        for(int k=0;k<n;k++){
            const auto first=b.kit.parts.size();
            double y=plot.deck+k*h;
            auto arrival=plot.landing(bay);
            if(shape)pressureFloor(shape,y,h,k);
            else if(!k&&arrival.n)waiting(y,h,arrival);
            else if(bay.upper==Quarter::loggia)loggia(y,h,k);
            else if(bay.upper==Quarter::sawtooth)workshop(y,h,k);
            else if(bay.upper==Quarter::corner)corner(y,h,k);
            else if(sea)coast(y,h,k);
            else if(clay)vessel(y,h,k);
            else court(y,h,k,k+1<n&&(u(8911)>.413));
            // Each pressure vessel is only one storey high in its
            // own chart. Give stacked leases independent, stable suite
            // addresses without disturbing timber, lamps or metal grain.
            // Domestic is tenancy use 6 but elevation program 1.
            unsigned service=1;
            if(!k){
                if(bay.stair||bay.use==station||bay.use==dispatch)service=3;
                else if(bay.use==medicine||bay.use==survey)service=4;
                else if(bay.use==repair)service=5;
                else if(bay.use==cafe||bay.use==marketHall)service=0;
            }
            for(size_t j=first;j<b.kit.parts.size();j++){
                auto& piece=b.kit.parts[j];
                unsigned mat=piece.skin&63;
                if(mat<office||mat>atrium||piece.origin<4194304.f||piece.origin>=4718592.f)continue;
                // The odd stride is a permutation modulo the 15-bit
                // address seen by Elevation. Keep all other skin bits.
                piece.skin^=int(((0x6aabu*unsigned(k))&32767u)<<6);
                piece.origin=float((unsigned(piece.origin)&~(7u<<9))|(service<<9));
            }
        }
        if(shape)pressureCrown(shape);
        else roof(cap);
    }
};

// A lock or laboratory has a public luminaire in the walking
// soffit, plus an inspection wash under one of its upper collars.
// The latter illuminates the outside of the actual seal. The glass
// and its inner occupant lighting stay behind that pressure boundary.
inline void pressureWorks(UpperRoom& room) {
    auto& b=room.b;
    auto& p=room.plot;
    if(p.coastal||b.level<2)return;
    const auto& g=room.bay;
    bool work=g.use==repair||g.use==survey||g.use==medicine;
    double x=room.x,w=room.w,d=room.d,z=room.z;
    double edge=room.limit,low=p.deck-.431;
    double light=std::min(w*.556,2.447);
    // The soffit tapers rapidly. Seat the appliance into the thick
    // part of the transfer slab, clear of the set-back door legend.
    double axis=std::clamp(z+.334*d,g.front+.241,edge-.214);
    b.fold(room.joint,{low-.096,x,axis,.553*light,.186,.193},
                      {low+.129,x,axis-.045,.611*light,.245,.21});
    b.box(work?cool:warm,{x,low-.099,axis},{light,.041,.271});
    b.kit.parts.back().origin=work?5925362.f:5925363.f;
    if(b.level<3)return;

    // One equipment access per stack. Cast the throat of the
    // maintenance collar into the wall of the occupied course,
    // where it opens onto the bay's leeward service chase.
    int n=p.floors(room.cap);
    double pitch=(room.cap-p.deck)/n;
    // Inspect a folded gallery from its public transfer. A round
    // service vessel instead has the access level of its own chamber.
    int floor=room.sea?0:std::min(n-1,int(n*room.u(31981)));
    double y=p.deck+floor*pitch;
    double sill=y+(room.clay?.756*pitch-.081:pitch-.216);
    double centre=x-room.hand*w*(.049+.093*room.u(31982));
    double length=std::min(.282*w,1.634);
    double lip=edge+.081,tail=z+.208*d,depth=.5*(lip-tail);
    b.fold(room.lip,{sill,centre,lip-depth,.619*length,depth,.267},
                    {sill+.193,centre,lip-depth-.014,.718*length,depth,.272});
    // The canted diffuser shines down and inward. Its local -Z
    // face is proud of the steel lip and clear of the vessel.
    Booth visor=b;
    visor.a=b.a.shift({centre,sill-.044,edge-.014}).pitch(-1.032);
    visor.box(room.joint,{0,0,0},{1.131*length,.286,.136});
    visor.box(work?warm:cool,{0,.013,-.071},{length,.174,.032});
    visor.kit.parts.back().origin=6356996.f;
}

inline void Gallery::crown(Kit& out)const{
    const BlockClimate weather(a,q,need);
    for(int i=0;i<count;++i){
        UpperRoom section(out,*this,bays[i],weather);
        section.build();
        pressureWorks(section);
    }
}

// An occupied concourse. Cut the side wall on both sides of the
// bearing. The sill bridges from the through-passage to the counter
// of the actual adjacent shop. X here points along the public aisle,
// Z faces its centre and Y is height above the parcel foundation.
inline void Gallery::counter(Booth& b,Room::Hatch opening,int side)const{
    const double width=opening.front-opening.rear;
    const double w=.5*width,rise=opening.sill+grade,head=opening.head+grade;
    const double post=std::min(.157,.117*w);
    const double back=-opening.wall+.094;
    const bool desk=role==2;
    const bool goods=role==1||role==3;
    const int stoneware=desk?(language&1?tiles:enameled):stone;
    const int facing=desk?(language&1?patina:bronze):sill;
    const int top=goods?tiles:desk?bronze:heartwood;
    // The wide lower counter tapers to a kickplate, with an inset
    // ticket return or serving ledge and a flush, reachable nose.
    b.fold(metal,{grade,0.,.061,w+.053,.261,.121},
                 {grade+.193,0.,.068,w+.037,.297,.096});
    b.fold(stoneware,{grade+.161,0.,.083,w+.016,.223,.118},
                     {rise-.086,0.,.097,w+.079,.282,.263});
    b.fold(top,{rise-.126,0.,.5*(back+.389),w+.042,.5*(.389-back),.159},
               {rise+.012,0.,.5*(back+.447),w+.133,.5*(.447-back),.195});
    // A ceramic jamb on the approach and a service spine on the
    // outgoing side carry the lintel. Both return inside the tenant.
    for(int k:{-1,1}){
        bool approach=k==side;
        double x=k*(w+.027);
        b.fold(approach?stoneware:facing,
              {rise-.024,x,.5*(back+.269),post,.5*(.193-back),.216},
              {head+.141,x-k*.084,.5*(back+.323),post+.094,.5*(.247-back),.319});
    }
    b.fold(facing,{head-.097,0.,.5*(back+.384),w+.182,.5*(.384-back),.279},
                  {head+.193,0.,.5*(back+.278),w+.124,.5*(.278-back),.177});
    if(level<2)return;
    double light=std::min(2.42,.84*width);
    b.box(desk?warm:glow,{desk?.387*side*std::max(0.,w-.5*light):0.,head-.099,.181},{light,.037,.219});
    b.kit.parts.back().origin=desk||glow==warm?5925363.f:5925362.f;
    if(level<3)return;
    const double span=w-post;
    // Set the appliance into the dark return, clear of the service
    // hatch. A short directional panel is visible from either walk.
    b.relief(metal,0,.5*(rise+grade)-.027,.371,width-.075,.343,.142,.197,.974);
    b.box(facing,{0,grade+.229,.327},{width-.146,.049,.107});
    if(desk){
        double x=side*.593*span;
        double size=std::min(.87,.75*span);
        b.relief(metal,x,rise+.243,.384,size,.491,.254,.263,.893);
        b.relief(obsidian,x,rise+.306,.412,.853*size,.257,.069,.147,.964);
        b.imprint(side>0?platformA:platformB,x,rise+.312,.433,size*.693,.174);
        b.box(enameled,{x,rise+.141,.403},{size*.759,.067,.073});
        b.box(bronze,{x,rise+.109,.421},{size*.617,.023,.049});
        if(width>1.811){
            double v=-side*.493*span,h=.227;
            double key=std::min(1.639,.921*span);
            b.relief(patina,v,head-.23,.139,key+.138,h+.114,.133,.213,.941);
            b.imprint(side>0?tickets:assist,v,head-.23,.158,key,h);
        }
    }else{
        double count=std::clamp(int(width/.697),2,5);
        for(int j=0;j<count;++j){
            double x=(2.*(j+.5)/count-1.)*span;
            double size=.731*span/count;
            if(goods){
                double h=.138+.193*b.unit(241+j);
                b.neck(j%2?tiles:brick,{x,rise-.019,.157},{x,rise+h,.157},
                       size,.169,.71,.997,.068);
                if(level>3)b.oval(moss,{x,rise+h,.157},{size*1.632,.163,.269});
            }else{
                double r=std::min(size,.107);
                b.neck(j%2?bronze:tiles,{x,rise+.008,.138},{x,rise+.197,.138},
                       r,r,.819,.986,.037);
            }
        }
    }
    if(level<4)return;
    // Folded service panels with a graspable rim and a shaded slot.
    int n=std::clamp(int(width/.504),2,6);
    double pitch=(width-.167)/n;
    for(int i=0;i<n;++i){
        double x=pitch*(i+.5-.5*n);
        b.relief(i&1?stoneware:facing,x,.5*(rise+grade)-.028,.393,pitch-.027,
                 .296,.05,.139,.958);
        b.board(511+i);
        b.box(metal,{x,.5*(rise+grade)+.039,.396},{.67*pitch,.033,.039});
    }
}

inline void Gallery::passage(Kit& out)const{
    const BlockClimate climate(a,q,need);
    bool sea=climate.method==BlockClimate::coast;
    bool clay=climate.method==BlockClimate::clay;
    double rear=-Z+.103,front=Z-.226;
    double z=.5*(rear+front),r=.5*(front-rear);
    Booth cut(out,a,q,4105,role==2?station:dispatch,need);
    // Street and quay are linked by one full-depth cut. Below head
    // height the entire public strip stays clear. Above it the cast
    // shoulders flare inwards to meet the narrower upper crossing.
    for(double s:{-1.,1.}){
        double x=gate+.5*s*arch;
        Room::Hatch opening;
        double street=0.;
        if(coastal)for(int j=0;j<count;++j){
            const auto& g=bays[j];
            if(std::abs((s>0?g.l():g.r())-x)>.033)continue;
            shop(out,g,[&](Booth&,Room& inside){opening=inside.crossing();});
            street=g.front;
            // Under a public flight, continue the service counter
            // forward to the ticket reader at the toe of the stairs.
            // Its shallow tail clears the first tread and its shoes.
            if(g.stair&&opening.open()){
                opening.front=Z-.722-street;
                opening.wall=std::min(opening.wall,.273);
            }
            break;
        }
        if(opening.open()){
            // Keep the two columns at the true edges of the service
            // opening. Each cheek has a different bevel on its exposed
            // corner, with a continuous compression zone above the slot.
            double lower=street+opening.rear,upper=street+opening.front;
            auto pier=[&](double l,double h){
                double k=.5*(l+h),d=.5*(h-l);
                cut.fold(stone,{grade,x,k,.137,d,.122},
                               {deck-.319,x,k,.17,d,.162});
            };
            // The permanent street pier supports the shoulder even
            // in the first silhouette. Every added course sits behind it.
            pier(upper,front);
            if(level){
                pier(rear,lower);
                double center=.5*(lower+upper),width=.5*(upper-lower);
                cut.fold(stone,{grade+opening.head+.051,x,center,.128,width+.077,.076},
                               {deck-.333,x,center,.193,width+.093,.094});
                Booth shelf=cut;
                shelf.a=a.shift({x,0.,center}).yaw(-s*.5*pi);
                counter(shelf,opening,int(s));
            }
        }else{
            cut.fold(stone,{grade,x,z,.137,r,.192},
                           {deck-.319,x,z,.17,r,.221});
        }
        // The narrowest stair has 0.58 m between its toe and the
        // gate axis. Its full bounding interval clears the splay.
        double shoulder=std::min(.111*arch,.358);
        double spring=2.341+climate.sun*.183;
        // Set the cast springers into the jambs. Their recessed
        // reveal remains distinct where the head crosses both jambs.
        cut.fold(clay?brick:stone,{spring,x,z,.154,r-.037,.161},
                                  {deck-.349,x-s*shoulder,z,shoulder+.157,r-.037,.269});
        if(!level)continue;
        if(opening.open()){
            if(level>2)cut.box(metal,{gate+s*(.5*arch-.313),grade,0.},{.099,.007,D-.332});
            continue;
        }
        Booth shop=cut;
        shop.a=a.shift({x,0.,z}).yaw(-s*.5*pi);
        double width=std::min(4.883,1.671*r);
        shop.relief(sill,0,1.432,.203,width,1.82,.313,.231,.962);
        shop.relief(porch,0,1.439,.236,width-.204,1.593,.271,.213,.945);
        if(level>1){
            shop.box(glow,{0,2.127,.247},{std::min(1.71,width*.591),.032,.023});
            shop.box(metal,{0,.386,.168},{1.923*r,.287,.086});
        }
        if(level>2){
            shop.box(sill,{0,.611,.215},{width-.128,.127,.106});
            cut.box(metal,{gate+s*(.5*arch-.313),grade,0.},{.099,.007,D-.332});
        }
    }
    cut.fold(stone,{deck-.432,gate,z,.497*arch,r-.016,.186},
                   {deck+.017,gate,z,.5*arch+.073,r-.016,.148});
    // Working rooms are linked over the back of the opening. The roof
    // steps down here so the break reads from the opposite pavement.
    double crown=std::min(cap-.121,deck+2.257+.793*climate.head);
    double cross=.583*r;
    double center=z-.311*r;
    if(clay){
        cut.neck(atrium,{gate,deck-.132,center},{gate,crown,center},
                 .56*arch,cross,.958,.511,.346);
        cut.neck(metal,{gate,crown-.109,center},{gate,crown+.181,center},
                 .362*arch,.49*cross,.984,.781,.124);
    }else{
        // Return the crossing onto its own bearing. The projecting
        // cheek of the neighbouring room can end at this same height.
        cut.fold(sea?lounge:galleria,{deck-.088,gate,center,.5*arch+.073,cross,.11},
                                      {crown-.171,gate,center-.093*r,.5*arch+.041,.794*cross,.19});
        cut.fold(sea?sill:stone,{crown-.226,gate,center-.09*r,.5*arch+.039,.883*cross,.183},
                                {crown,gate,center-.043*r,.5*arch+.051,.944*cross,.231});
    }
    if(!level)return;
    double base=deck-.507,edge=std::min(arch-.012,4.27);
    unsigned word=!coastal?locks:role==2?concourse:quay?(q.join&1?coaster:marina):
                  role==4?service:role==3?coastRoad:role==1?market:garden;
    // The portal is the meeting of the upper crossing and the
    // service counters below it. Cast the throat to the width of the
    // walkway. The route band turns back into its two shoulders.
    int face=role==2?(language&1?patina:enameled):sea?patina:clay?brick:sill;
    cut.fold(face,{base-.403,gate,Z-.497,.462*edge,.356,.213},
                  {base+.442,gate,Z-.563,.512*edge,.558,.107});
    if(level>1){
        cut.fold(role==2?bronze:sill,{base-.479,gate,Z-.442,.413*edge,.267,.116},
                                {base-.344,gate,Z-.498,.487*edge,.413,.18});
    }
    cut.relief(role==2?gunmetal:metal,gate,base+.029,Z+.016,edge-.266,.677,.378,.181,.974);
    cut.imprint(word,gate,base+.029,Z+.041,edge-.483,.525);
    if(level>1){
        cut.box(glow,{gate,base-.481,Z-.317},{edge-.858,.037,.149});
        if(coastal){
            double depth=std::min(.497*r,1.193);
            cut.cistern(stone,gate,deck+.362,front-.5*depth,arch-.223,depth,
                         std::min(crown-deck,1.366+.547*unit(467)),.411,4665);
        }
    }
    if(level>2){
        for(int j:{-1,1}){
            double axis=gate+j*arch*.338;
            double open=deck-.491;
            cut.box(sill,{axis,open+.021,z},{.177,.098,r*1.829});
            cut.box(metal,{axis,deck+.477,front-.211},{.068,.937,.069});
        }
        cut.box(metal,{gate,deck+.933,front-.206},{arch+.096,.068,.083});
    }
}

#include "habitat-staircourt.hpp"
inline void Gallery::tenant(Kit& out,const Bay& g)const{
    double back=-Z+.119,depth=g.front-g.depth;
    course(out,stone,g.l()+.016,g.r()-.016,grade,deck-.342,
           back-.008,depth+.093,.261);
    shop(out,g,[&](Booth& b,Room& room){
        if(coastal)jamb(b,room,g);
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
    landingBase(out,g,stop,z);
    vestibule(out,g,g.r()-.935);
    if(!level)return;
    auto edge=a.shift({.5*(stop+start),.5*(deck+grade)+.436,z}).roll(angle);
    for(int s:{-1,1}){
        if(s<0||role!=2)out.box(edge,s<0?metal:rind,{0.,0.,s*.773},{len-.081,.836,.113});
        else{
            // The outside stringer carries a shoe, open stainless
            // infill and an upper timber grip. Tie the intermediate
            // posts to both chords at the structural panel joints.
            out.box(edge,language&1?bronze:patina,{0.,-.319,.773},{len-.061,.223,.118});
            for(int j=0;j<=6;++j){
                if(level<2&&j%3)continue;
                double x=(j/6.-.5)*(len-.16);
                out.box(edge,metal,{x,.093,.779},{.081,.637,.071});
            }
            if(level>1)for(int j=1;j<=4;++j)
                out.box(edge,language&1?limestone:bronze,{0.,-.212+j*.121,.723},{len-.117,.037,.053});
        }
        out.box(edge,sill,{0.,.416,s*.773},{len,.079,.165});
        out.parts.back().origin=6356994.f;
    }
    out.box(a,rind,{g.r()-.931,deck+.433,z+.788},{1.704,.881,.123});
    out.box(a,rind,{g.r()-.137,deck+.433,z},{.134,.889,1.695});
    if(level<2)return;
    Booth b(out,a,q,g.seed+183,g.use,need);
    // The street door before the flight and the upper waiting room
    // share one cast throat. Keep its luminous reveal inside both
    // landings, using the clear length left by the inclined flight.
    auto hood=mouth(g);
    if(hood.span){
        double width=hood.span,centre=g.x+hood.axis,reach=hood.projection;
        double h=deck-.754,z0=g.front;
        int shell=role==2?(language&1?patina:enameled):rind;
        b.fold(shell,{h,centre,z0-.392+.5*reach,.437*width,.5*reach+.413,.196},
                     {deck-.261,centre,z0-.236+.5*reach,.491*width,.5*reach+.416,.272});
        // A shaded diffuser seats into the snout of the curve. Use
        // paired pools above a double entrance, one at a smaller bay.
        int n=width>5.47?2:1;
        double length=std::min(2.612,width*.713/n);
        for(int j=0;j<n;j++){
            double x=centre+.897*width*((j+.5)/n-.5),f=z0+.589*reach;
            b.box(metal,{x,h-.017,f},{length+.132,.079,.291});
            b.box(role==2?cool:warm,{x,h-.054,f+.008},{length,.037,.232});
            out.parts.back().origin=role==2?5925362.f:5925363.f;
        }
    }
    double x=g.r()-.935,front=Z-1.88;
    double h=std::min(2.422,cap-deck-.191);
    if(!landing(g).n){
        // The closed door sinks past the landing chamfer. The open
        // public route retains its full apron and parapet clearance.
        front+=.073;
        b.relief(metal,x,deck+.5*h-.019,front,1.579,h+.038,.494,.119,.988);
        b.box(atrium,{x,deck+.5*h,front},{1.343,h-.084,.044});
        b.box(glow,{x,deck+h-.022,front},{1.196,.058,.103});
    }else{
        // A short recessed bridge closes the drainage joint at the
        // upper landing. Two real jambs leave a through doorway.
        b.box(footway,{x,deck-.092,Z-2.456},{1.663,.164,1.862});
        for(int s:{-1,1})
            b.fold(language&1?bronze:patina,
                   {deck-.037,x+s*.773,front-.269,.078,.251,.119},
                   {deck+h-.033,x+s*.736,front-.231,.096,.211,.167});
        b.relief(metal,x,deck+h-.101,front,1.837,.291,.483,.097,.996);
        b.box(cool,{x,deck+h-.251,front-.113},{1.217,.037,.164});
        b.kit.parts.back().origin=5925362.f;
    }
    int steps=int(dy/.176+.5);
    for(int i=0;i<steps;i++){
        double x=start+(i+.5)*(dx/steps),y=grade+(i+.5)*(dy/steps);
        b.box(sill,{x,y-.021,z},{dx/steps,dy/steps+.043,1.493});
        out.parts.back().origin=6356992.f;
        if(level>2&&i%3==0){
            b.box(glow,{x-.5*dx/steps,y,z+.386},{.024,.042,.474});
            out.parts.back().origin=6356995.f;
        }
    }
    if(level>2){
        b.box(metal,{g.r()-.932,deck+.891,z+.788},{1.747,.067,.154});
        out.parts.back().origin=6356994.f;
        b.box(metal,{g.r()-.137,deck+.891,z},{.135,.069,1.715});
        out.parts.back().origin=6356994.f;
        if(landing(g).n)b.imprint(waitRoom,x,deck+h-.101,front+.023,1.263,.203);
        else b.sign(x,deck+.693*h,front+.041,1.1,.204,service);
    }
}
inline void Gallery::returnWall(Kit& out,int s)const{
    const auto& g=bays[s<0?0:count-1];
    const BlockClimate climate(a,q,need);
    bool round=coastal?g.upper==Quarter::vessel:climate.method==BlockClimate::clay;
    double rear=-Z+.131,front=g.front-.116;
    double depth=front-rear,centre=.5*(front+rear);
    Booth end(out,a.shift({s*X,0.,centre}).yaw(s*.5*pi),q,g.seed,g.use,need);
    double width=std::min(depth-.212,5.84);
    double top=std::min(2.802,deck-1.214);
    // The corner grows out of the side of the shop. The upper glass
    // and its curved shoulder turn continuously around this end. Leave
    // them visible, including the cut back to the stair on a steep lot.
    end.fold(stone,{grade,0.,-.253,.5*depth,.238,.138},
                   {deck-.28,0.,-.279,.5*depth+.072,.281,.154});
    if(!level)return;
    const double bottom=.341+.176*unit(g.seed+82);
    const double span=top-bottom;
    const double y=.5*(top+bottom);
    if(round){
        end.ovalFace(sill,0,y,.009,width+.087,span+.174,.311,.979);
        end.ovalFace(porch,0,y,.034,width-.082,span-.056,.244,.973);
    }else{
        end.relief(metal,0,y,.016,width+.116,span+.161,.312,.264,.951);
        end.relief(porch,0,y,.037,width-.075,span-.053,.221,.243,.957);
    }
    // A tenant or the name of the public crossing is carved into the
    // binding course, on the same axis as the side window.
    double edge=std::min(depth+.11,5.97);
    double h=std::min(.796,.283*edge);
    double mid=deck-.392;
    unsigned word=end.name();
    if(coastal&&edge>4.61&&unit(g.seed+793)>.38){
        constexpr unsigned ward[][3]={{greenRoom,grove,garden},{market,cityExchange,seaside},
            {tickets,concourse,hall},{coastRoad,moor,marina},{mill,glassware,brickworks},
            {lantern,peak,havenReach}};
        word=ward[role%6][architecture::choice(q.seed,g.seed+714)%3];
    }
    // Keep the side fascia clear of the downpipe and the other
    // tenant's transom around the corner. The backplate adds .123 m
    // at each end. The drain and its clamps need another .135 m.
    double margin=std::clamp(.179*depth,.318,.397);
    double full=depth-2*margin;
    // Approach from the avenue. Keep complete type between the
    // approach corner and the projected weather pier, including its
    // quarter-turn return. Deep stations reserve the sheltered end
    // for the route medallion. The crossing name faces the pavement.
    bool route=role==2&&coastal&&full>3.64;
    // On a landing the bearing continues outward. Carry the
    // lettering dry around the exposed end, where it is readable
    // ahead of a pedestrian passing the adjacent arcade.
    double reach=route&&s>0&&g.stair?.344:0.;
    double reserve=route?std::min(3.426,.561*full):.056*full;
    double signW=std::min(full+reach-reserve,h*labelAdvance(text[word])/21.);
    double along=-s*(full+2.*reach-signW)*.499;
    int block=role==2?(language&1?patina:enameled):
              climate.method==BlockClimate::coast?patina:sill;
    double fascia=signW+(route?reserve:0.);
    end.relief(block,-s*.5*(full+2.*reach-fascia),mid,.016,fascia+.246,h+.082,.236,.233,.968);
    end.imprint(word,along,mid,.039,signW,h);
    if(route&&level>1){
        double x=s*(.5*full-reserve*.5);
        double size=std::min(.826*reserve,h*.881);
        end.ovalFace(bronze,x,mid,.031,size,size,.086,.973);
        end.imprint(s>0?platformA:platformB,x,mid,.057,.831*size,.374*size);
    }
    if(level<2)return;
    end.box(sill,{0,bottom-.091,.015},{width-.031,.133,.119});
    end.box(glow,{0,top-.036,.009},{std::min(1.72,.427*width),.029,.088});
    if(level<3)return;
    if(!round){
        int n=std::max(1,int(width/1.683+.173));
        for(int i=1;i<n;++i)
            end.box(metal,{(double(i)/n-.5)*width,y,.034},{.053,span-.062,.064});
    }
    // At ground level the weather side collects the concentrated
    // runoff at the end of the sill and delivers it to the pavement.
    double drain=s*(.5*depth-.048);
    end.neck(metal,{drain,grade,.009},{drain,mid,.004},.069,.055,1.,.711,.088);
    if(level>3)for(double y:{bottom-.241,top-.113}){
        end.box(bronze,{drain,y,-.007},{.174,.049,.119});
    }
}

}
