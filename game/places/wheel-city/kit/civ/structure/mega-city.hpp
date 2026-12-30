#pragma once
// Great works without ground, by rule (A229). One maker, two sets of families; every number comes from family and seed, never from a place.
//   piece mega-hang-N   hanging city: towers under balloons, tied by lived-in bridges         (in a gas giant's air)
//   piece mega-stack-N  stacked city: ring streets above each other round a stem               (air)
//   piece mega-fleet-N  drifting fleet: town ships under long envelopes, in flight order        (air)
//   piece mega-axle-N   station of spinning wheels on one axle                                  (orbit)
//   piece mega-braid-N  ring of three lived-in strands wound round each other                   (orbit)
//   piece mega-lattice-N  station grown in a cubic frame                                        (orbit)
//   piece mega-beads-N  globes on a line kilometres long, held straight by the planet's pull    (orbit)
//   piece mega-slips-N  shipyard with several half-built giants round one hub                   (orbit)
// Same kit as sky-city.hpp and void-city.hpp: rooms behind every pane, real lamps, no painted light. Metres. y up in the air; in orbit y is the axis, or away from the planet.
// Berths: berth() notes where a ship can lie. PERI_MEGA_BERTHS=1 prints them: name, middle, way out, longest ship, in the piece's own frame.
#include "void-city.hpp"
#include <map>
namespace civ::sky {
struct Mega:Drift {
    using Drift::Drift;
    struct Berth {const char* what;P at,out;double ship;};std::vector<Berth> berths;
    void berth(const char* what,P at,P out,double ship){berths.push_back({what,at,out.unit(),ship});}
    static P flat(double a){return {std::sin(a),0,std::cos(a)};}
    void lampAt(P p,double r_){b.put(Oval,p,{r_,r_,r_},Lamp);if(dressed_&&r_<.5){b.drum(p.x,p.z,p.y+r_*.80,p.y+r_*1.02,r_*.66,r_*.66,r.frame);b.drum(p.x,p.z,p.y-r_*1.02,p.y-r_*.84,r_*.58,r_*.58,r.frame);}}      // a glass globe between cap and foot
    void turned(int part,P at,P x,P y,unsigned seed,int dress=0){const P v=y.unit(),u=(x-v*x.dot(v)).unit();Maker::set(part,at,u,v,u.cross(v),seed);b.copies.back().dress=dress;}      // x of the part along x, its y along y
    // A bar of a frame: four chords and slanted ties, so that it has the size it needs and no more.
    void truss(P a,P c,double wide_,double thick,int m){
        const P d=(c-a).unit(),s=d.cross(std::abs(d.y)<.9?P{0,1,0}:P{1,0,0}).unit(),t=d.cross(s);const double L=(c-a).size();const int n=std::max(1,int(L/(wide_*1.6)));
        const auto at=[&](int k,double q){return a+d*q+s*((k&1?.5:-.5)*wide_)+t*((k&2?.5:-.5)*wide_);};for(int k=0;k<4;++k)b.rod(at(k,0),at(k,L),thick,m);
        static const int side[4][2]={{0,1},{1,3},{3,2},{2,0}};for(int i=0;i<n;++i)for(int k=0;k<4;++k){const int e=(i+k)&1;b.rod(at(side[k][e],L*i/n),at(side[k][1-e],L*(i+1)/n),thick*.55,m);}
        for(int i=0;i<=n;++i)for(int k=0;k<4;++k)b.rod(at(side[k][0],L*i/n),at(side[k][1],L*i/n),thick*.5,m);
    }
    // ---- one piece of street, 104.7 m along x, houses on both faces, roofs with gardens on top, keel and gear below. Stands in every stacked ring, town ship, wheel and strand.
    static constexpr double chord=16*6.545;std::vector<int> streets;
    int streetPiece(int v,bool orbit){
        const Aside aside(*this);const double h=chord/2;const int n=int(d.of(r.low,r.high+.99)),m=2+v%3;const double D=30+4*(v%3);
        for(int e:{-1,1}){const int f=front(n,false,true),g=front(m);const auto s0=unsigned(d.next());const auto s1=unsigned(d.next());
            b.place(f,{e>0?h:-h,0,e*D},e>0?pi:0,1,1,1,s0);b.place(g,{e>0?h:-h,-4.*m,e*(D+12)},e>0?pi:0,1,1,1,s1);      // upper houses stand back; the lower row carries their walk
            b.box(-h,h,-.5,0,e>0?D-13:-D-12.4,e>0?D+12.4:-D+13,Pave);b.place(rail,{-h,0,e*(D+12.2)},0);
            for(int i=0;i<4;++i){const double x=-h+chord*(i+.5)/4;b.rod({x,0,e*(D+10)},{x,4.4,e*(D+10)},.07,r.frame);b.put(Oval,{x,4.65,e*(D+10)},{.32,.32,.32},Lamp);}
            for(int i=0;i<3;++i){const double x0=-h+chord*(i+.12)/3,x1=-h+chord*(i+.80)/3,z=e*(D+7);b.box(x0,x1,0,.5,z-1.2,z+1.2,i%2?int(Timber):r.trim);b.bed(x0+.1,x1-.1,.47,z-1.1,z+1.1,.7,4.6,.5,.8);}}
        const double low=-4.*m,yard_=D-13;                                     // the lane between the two rows, 34 to 50 m wide
        b.box(-h,h,low,-.5,-D-9,D+9,r.wall);b.box(-h,h,-.5,0,-yard_,yard_,Pave);
        for(int i=0;i<2;++i){const double x0=-h+3+i*chord/2,x1=x0+chord/2-9;b.box(x0,x1,0,.55,-yard_*.45,yard_*.45,Slab);b.bed(x0+.2,x1-.2,.5,-yard_*.45+.2,yard_*.45-.2,.8,9,.6,.8,true);b.rod({x1+3,0,0},{x1+3,5,0},.08,r.frame);b.put(Oval,{x1+3,5.2,0},{.36,.36,.36},Lamp);}
        if(v%3==1){b.arch(0,0,4*n*.45,4*n*.45+7,yard_+1,4,yard_-3,5,Kit::Round,r.trim,pi/2);}                               // a bridge house across the lane
        // below: a closed hull with ribs, the plant hung under it
        b.loft(low-22,low,{0,0,h,D*.45,0},{0,0,h,D+9,0},r.wall);for(int i=0;i<8;++i){const double x=-h+chord*(i+.5)/8;for(int e:{-1,1}){Solid& s=b.put(Box,{x,low-11,e*(D*.725+4.8)},{.7,14.2,.8},r.trim);const P v_=P{0,22,e*(D*.55+9)}.unit();s.v=v_;s.u={1,0,0};s.w=s.u.cross(s.v);}}
        for(int e:{-1,1}){const auto rr=d.of(.8,1.6);b.rod({-h,low-25,e*8.},{h,low-25,e*8.},rr,e>0?int(Copper):int(Plate));for(int i=0;i<4;++i)b.rod({-h+chord*(i+.5)/4,low-22,e*8.},{-h+chord*(i+.5)/4,low-25,e*8.},.4,r.frame);}
        for(int i=0;i<3;++i)if(d.odds(.6)){const double x=d.of(-h+8,h-8);const double q=d.of(3,6);const double l=d.of(6,16);const int k=d.odds(.5)?int(Copper):d.odds(.5)?int(Rust):int(Plate);b.put(Oval,{x,low-22-q,0},{l*.7,q,q},k);}
        if(orbit){                                                              // no air outside: a glass vault from walk to walk keeps it in. Its ribs are here, its panes are strips of glass between them
            const double R=D+14,top=std::max(4.*n+16,R*.8);const int parts=18,ribs=6;for(int i=0;i<=ribs;++i){const double x=-h+chord*i/ribs;P last;for(int k=0;k<=parts;++k){const double a=pi*k/parts;const P q{x,top*std::sin(a),R*std::cos(a)};if(k)b.rod(last,q,i%3?.35:.8,r.trim);last=q;}}
            for(int k=1;k<parts;++k){const double a=pi*k/parts;b.rod({-h,top*std::sin(a),R*std::cos(a)},{h,top*std::sin(a),R*std::cos(a)},.22,r.frame);}}
        return add();
    }
    void makeStreets(int n,bool orbit){for(int v=0;v<n;++v)streets.push_back(streetPiece(v,orbit));}
    // A closed ring street of radius R at height y. up=+1: roofs up. Pieces are stretched a little along the street so that they meet.
    void ringStreet(double R,double y,double gap=0){
        const int n=std::max(6,int(std::lround(2*pi*R/chord)));const double s=2*(R+30)*std::tan(pi/n)/chord;int last=-1;for(int i=0;i<n;++i){int v;do v=int(d.of(0,double(streets.size())-.01));while(v==last&&streets.size()>1);last=v;const double q=2*pi*(i+.5)/n;const auto seed=unsigned(d.next());if(gap>0&&std::fmod(q,2*pi/3)<gap)continue;b.place(streets[size_t(v)],polar(q,R,0)+P{0,y,0},q,s,1,1,seed);b.copies.back().dress=100+int(seed%20);}
    }
    // What a quarter's towers are faced with, so that they can be told apart from far: 0 lime plaster, 1 ochre plaster, 2 brick, 3 boards, 4 glazed tiles, 5 bare stone; one house in four has a neighbour's. (Hides the rule of the mast, which stays.)
    int dressOf(int raw)const{static constexpr int skin[6][4]={{100,101,100,104},{101,101,100,119},{105,105,102,104},{45,45,101,46},{9,9,104,100},{103,112,103,105}};return district_<0?100+raw:skin[district_][raw%4];}
    // And what its storeys are for: shares, added up, of homes, homes in planted steps, works, machines, halls (the rest: homes over a hall).
    int useOf(double a)const{static constexpr double upto[6][5]={{.20,.70,.74,.76,.90},{.50,.62,.70,.74,.88},{.30,.36,.60,.78,.92},{.45,.62,.72,.76,.90},{.40,.55,.66,.72,.90},{.22,.28,.48,.66,.90}};for(int i=0;i<5;++i)if(a<upto[quarter_%6][i])return i;return 5;}
    // Round storeys by purpose: 0 homes, owner by owner; 1 workshops, glass all over; 2 shops behind the walk; 3 machines, no windows. Each stored once per girth, purpose and variant.
    std::map<int,int> storeys_;
    int storey(double Q,int use,int v){
        int& at=storeys_[int(Q)*100+use*10+v+100000*(district_+1)];if(at)return at;const Aside aside(*this);const int n=std::max(8,int(std::lround(2*pi*Q/wide)));const double s=2*pi*Q/n/wide;int left=0,kind=0,dress=100;static const int home[5]={0,1,2,3,5};const int own=home[int(d.of(0,4.99))],face=dressOf(int(d.of(0,19.99)));      // one builder a storey, now and then somebody else's house
        for(int i=0;i<n;++i){const double q=2*pi*i/n;if(left--<=0){const auto other=d.odds(.3);left=(other?1:4)+int(d.of(0,3.99));kind=home[int(d.of(0,4.99))];dress=dressOf(int(d.of(0,19.99)));if(!other){kind=own;dress=face;}}const auto seed=unsigned(d.next());const auto trade=int(d.of(0,double(shop.size())-.01));
            if(use==3){const P u=flat(q+pi/n);slab(u*(Q-.4)+P{0,2,0},{1.1,1.5,.5},{u.z,0,-u.x},{0,1,0},i%5?int(Dark):r.trim);if(v%2==0)i+=3;continue;}
            b.place(use==1?outdoors[4]:use==2?shop[size_t(trade)]:outdoors[size_t(kind)],polar(q+pi/n,Q*std::cos(pi/n),0)+P{std::cos(q+pi/n),0,-std::sin(q+pi/n)}*(s*wide/2),q+pi/n+pi,s,1,1,seed);if(use!=1)b.copies.back().dress=dress;}
        b.drum(0,0,0,4,use==3?Q-.7:Q-3.6,use==3?Q-.7:Q-3.6,use==3?(v%4==1?int(Copper):v%4==3?int(Plate):r.wall):r.wall);return at=add();
    }
    int planter_=0,halls_[7]={0,0,0,0,0,0,0};
    // The last body becomes clear glass; addClear() stores a piece together with its glass.
    void clear(){b.all.back().s[7]=glass::MARK;}
    int addClear(){Part whole_=b.take();Part clear_=glass::take<std::vector<Solid>,Part>(whole_.solid);const int id=k.lib.f.add(std::move(whole_));if(!clear_.solid.empty()){const int g=k.lib.f.add(std::move(clear_));glass::layer()[id]=g;}return id;}
    // A glass case round a bed, from y up: frame, panes, a ridge. Outside is no air to grow in.
    void glassCase(double x0,double x1,double y,double z0,double z1,double h){
        const int n=std::max(2,int((x1-x0)/1.5));const double zm=(z0+z1)/2,top=y+h*.78;for(double z:{z0,z1}){b.box(x0,x1,y,top,z-.012,z+.012,Pane);clear();for(int i=0;i<=n;++i){const double x=x0+(x1-x0)*i/n;b.rod({x,y,z},{x,top,z},.03,r.frame);b.rod({x,top,z},{x,y+h,zm},.03,r.frame);}b.rod({x0,top,z},{x1,top,z},.04,r.frame);
            const P up=P{0,y+h-top,zm-z}.unit();slab({(x0+x1)/2,(top+y+h)/2,(z+zm)/2},{(x1-x0)/2,std::hypot(y+h-top,zm-z)/2,.012},{1,0,0},up,Pane);clear();}
        for(double x:{x0,x1}){b.box(x-.012,x+.012,y,top,z0,z1,Pane);clear();}b.rod({x0,y+h,zm},{x1,y+h,zm},.045,r.frame);
    }
    int planter(){if(planter_)return planter_;const Aside aside(*this);b.box(-3,3,0,.62,-.7,.7,r.trim);b.bed(-2.85,2.85,.58,-.55,.55,.6,1.5,.6,.8,true);glassCase(-2.95,2.95,.62,-.65,.65,2.);return planter_=addClear();}      // 6 m of earth in a stone trough
    // One opening of a hall two storeys high: two posts, a glass wall 6 m behind them, a planted edge, lamps under the ceiling. x along the front, z out, front at 0.
    int hallBay(){
        int& hall_=halls_[district_+1];if(hall_)return hall_;const Aside aside(*this);const double h=wide;for(int e:{-1,1})b.box(e*h-.45,e*h+.45,0,8,-1.1,-.2,r.trim);b.arch(0,-.7,4.6,8,h,.5,h-.5,2.8,Kit::Round,r.wall);b.box(-h,h,.3,7.4,-6.6,-6.4,Pane);for(int i=-2;i<=2;++i)b.box(i*h/2-.06,i*h/2+.06,.3,7.4,-6.4,-6.25,r.frame);b.box(-h,h,3.7,3.85,-6.4,-6.2,r.frame);
        b.box(-h+.4,h-.4,.3,7.4,-1.26,-1.235,Pane);clear();for(int i=-2;i<=2;++i)b.box(i*h/2.4-.05,i*h/2.4+.05,.3,7.4,-1.32,-1.18,r.frame);b.box(-h+.4,h-.4,3.4,3.5,-1.32,-1.18,r.frame);b.box(-h+1,h-1,0,.6,-3.,-1.5,int(Timber));b.bed(-h+1.1,h-1.1,.56,-2.9,-1.6,.55,4,.6,.8,true);for(int e:{-1,1}){b.rod({e*h/2,7.9,-3.6},{e*h/2,6.2,-3.6},.03,Dark);b.put(Oval,{e*h/2,6.,-3.6},{.34,.40,.34},Lamp);}return hall_=addClear();
    }
    // Stalls by trade: twelve bodies on one footprint (posts at +-1 m, table -.9 to .1, stores .3 to .9), each with its own goods, roof and height. Goods never take the colour of a house. Its own numbers, so that nothing else moves.
    int stalls_[12]={0,0,0,0,0,0,0,0,0,0,0,0};
    int stallOf(unsigned s){
        const int k_=int((s>>2)%12);int& at=stalls_[k_];if(at)return at;const Aside aside(*this);const auto h=[&](int i){double x=std::sin(double(i)*12.9898+k_*78.233)*43758.5453;return x-std::floor(x);};
        static const int cloth[6]={Saffron,Indigo,Wool,Olive,Rose,Rust};const int dye=cloth[(k_*5+1)%6],roof_=k_%4;const double w=1.55+.32*(k_%4),H=2.15+.13*((k_*7)%5);const bool rail=k_==1||k_==10;
        for(double x:{-w,w})for(double z:{-1.,1.})b.rod({x,0,z},{x,H+(roof_==1||z<0?0.:.32),z},.026+.012*(k_%2),roof_==2?int(Timber):r.frame);
        if(roof_==1)for(int e:{-1,1}){const P v=P{0,.93,e*.36}.unit();slab({0,H+.2,e*.62},{w+.2,.012,.68},{1,0,0},v,dye);}      // two slopes of cloth over a ridge pole
        else if(roof_==2){const P v=P{0,.985,-.17}.unit();for(int i=0;i<9;++i)slab(P{0,H+.19,0}+P{0,.17,.985}.unit()*(-1.24+.31*i),{w+.22,.018,.165},{1,0,0},v,i%4==1?int(Bark):int(Timber));}      // boards
        else{const P v=P{0,.985,-.17}.unit();slab({0,H+.19,0},{w+.25,.012,1.35},{1,0,0},v,dye);for(int i=0;i<int(w*4);++i)slab({-w+.25+.5*i,H+.29,1.33},{.22,.10+.03*(i%2),.008},{1,0,0},{0,1,0},i%2?int(Wool):dye);}      // cloth with a hanging edge
        if(roof_==1)b.rod({-w-.2,H+.42,0},{w+.2,H+.42,0},.03,Timber);
        const double y=.9;b.box(-w+.1,w-.1,.82,y,-.9,.1,Timber);for(double x:{-w+.2,w-.2})for(double z:{-.8,0.})b.box(x-.045,x+.045,0,.82,z-.045,z+.045,Timber);
        if(k_%3==1)slab({0,.50,.112},{w-.1,.36,.008},{1,0,0},{0,1,0},cloth[(k_+2)%6]);      // a cloth down the front of the table
        const double L=2*(w-.25);const auto over=[&](double step,auto put){const int n=std::max(1,int(L/step));for(int i=0;i<n;++i)put(-w+.25+L*(i+.5)/n,i);};
        const auto crate=[&](double x,double z,double y0,double a,double c,double t){b.box(x-a,x+a,y0,y0+.02,z-c,z+c,Timber);for(int e:{-1,1}){b.box(x-a,x+a,y0,y0+t,z+e*c-.012,z+e*c+.012,Timber);b.box(x+e*a-.012,x+e*a+.012,y0,y0+t,z-c,z+c,Timber);}};
        const auto sack=[&](double x,double z,double y0,double R,double t,int in){b.drum(x,z,y0,y0+t,R*.92,R,Wool);b.ring(x,z,y0+t-.03,y0+t+.05,R*1.06,R*1.06,.035,Wool);b.put(Oval,{x,y0+t,z},{R*.9,.07,R*.9},in);};
        switch(k_){
        case 0:over(.62,[&](double x,int i){crate(x,-.52,y,.27,.33,.13);const int m=i%3==0?int(Saffron):i%3==1?int(Rust):int(Olive);const double R=.040+.012*h(i);for(int a=0;a<5;++a)for(int c=0;c<6;++c)if(h(i*50+a*7+c)>.1)b.put(Oval,{x-.2+.1*a+.02*h(i+a*3+c),y+.07+R*.8+.05*h(a*11+c*5+i),-.8+.11*c},{R,R*.93,R},m);});break;      // fruit in crates
        case 1:over(.19,[&](double x,int i){static const int m[5]={Indigo,Wool,Rust,Olive,Saffron};const double R=.062+.022*h(i);b.rod({x,y+R,-.84},{x,y+R,.04-.12*h(i+9)},R,m[int(h(i+3)*4.99)]);if(h(i+20)>.45)b.rod({x+.09,y+2.7*R,-.8},{x+.09,y+2.7*R,-.02},R*.9,m[int(h(i+4)*4.99)]);});break;      // rolls of felt
        case 2:over(.30,[&](double x,int i){for(int j=0;j<3;++j){const double z=-.72+.3*j,R=.065+.05*h(i*3+j),t=.13+.24*h(i*5+j+2);const int m=h(i+j*7)>.7?int(r.trim):int(Clay);b.put(Oval,{x,y+t*.5,z},{R,t*.52,R},m);b.ring(x,z,y+t*.9,y+t*1.12,R*.55,R*.62,.014,m);}});break;      // pots
        case 3:over(.24,[&](double x,int i){for(int j=0;j<4;++j)if(h(i*9+j)>.15){const double q=.5*(h(i+j*5)-.5);b.put(Oval,{x+.03*q,y+.055,-.76+.23*j},{.10,.055,.075+.03*h(i+j)},h(i*2+j)>.5?int(Timber):int(Saffron));}});break;      // loaves
        case 4:over(.34,[&](double x,int i){const double R=.09+.05*h(i),t=.09+.10*h(i+1);b.ring(x,-.6,y,y+t,R,R*1.05,.012,Copper);b.drum(x,-.6,y,y+.012,R,R,Copper);b.rod({x+R,y+t*.8,-.6},{x+R+.17,y+t*.95,-.55},.011,Dark);if(i%2)b.put(Oval,{x,y+.10,-.2},{.085,.10,.085},Copper);b.rod({x,H+.02,-.9},{x,H-.2,-.9},.006,Dark);b.drum(x,-.9,H-.3,H-.2,.08+.04*h(i+7),.05,h(i+5)>.4?int(Copper):int(Plate));});b.rod({-w,H+.02,-.9},{w,H+.02,-.9},.016,Dark);break;      // pans, some of them hung up
        case 5:over(.055,[&](double x,int i){static const int m[6]={Rust,Olive,Indigo,Bark,Wool,Clay};for(int j=0;j<2;++j)if(h(i*3+j)>.08){const double t=.17+.10*h(i*7+j);b.box(x-.021,x+.021,y,y+t,-.82+.42*j,-.66+.42*j+.05*h(i),m[int(h(i*5+j)*5.99)]);}});break;      // books
        case 6:over(.46,[&](double x,int i){const int in=i%3==0?int(Saffron):i%3==1?int(Rust):int(Bark);sack(x,-.42,y,.17+.03*h(i),.17+.07*h(i+2),in);});break;      // spice and grain
        case 7:over(.42,[&](double x,int i){const double R=.13+.05*h(i),t=.075+.03*h(i+1);const int n=1+int(h(i+2)*2.99);for(int j=0;j<n;++j)b.drum(x,-.55,y+j*2*t,y+(j+.96)*2*t,R*(1-.06*j),R*(1-.06*j),j%2?int(Wool):int(Saffron));if(h(i+4)>.5)b.drum(x+.02,-.12,y,y+.09,.09,.09,Wool);});break;      // cheese
        case 8:over(.44,[&](double x,int i){b.ring(x,-.45,y,y+.16,.17,.20,.02,Timber);for(int j=0;j<16;++j){const double a=2*pi*h(i*31+j),q=.15*std::sqrt(h(i*17+j+3));b.put(Oval,{x+q*std::sin(a),y+.15+.09*h(j+i*3),-.45+q*std::cos(a)},{.045,.035+.03*h(j),.05},i%3==2?int(Rust):int(Olive));}});break;      // greens and roots
        case 9:over(.36,[&](double x,int i){b.box(x-.13,x+.13,y,y+.02,-.75,-.2,Bark);for(int j=0;j<4;++j)b.rod({x-.09+.06*j,y+.035,-.70+.05*h(i+j)},{x-.09+.06*j,y+.035,-.3+.1*h(i+j+5)},.012+.008*h(i*3+j),j%2?int(Plate):int(Timber));if(i%2)b.box(x-.10,x+.10,y+.02,y+.16,-.16,.02,Timber);});break;      // tools
        case 10:over(.5,[&](double x,int i){b.box(x-.2,x+.2,y,y+.05+.06*h(i),-.75,-.35,i%2?int(Wool):int(Rust));b.box(x-.19,x+.19,y+.12,y+.17,-.73,-.36,i%3?int(Indigo):int(Olive));b.box(x-.19,x+.19,y+.05,y+.12,-.73,-.36,Wool);});break;      // folded cloth
        default:over(.5,[&](double x,int i){for(int j=0;j<4;++j)b.ring(x,-.5,y+.045*j,y+.045*j+.04,.19-.012*(j%2),.19-.012*(j%2),.05,i%2?int(Wool):int(Timber));});}      // rope
        if(rail){b.rod({-w,H-.12,.92},{w,H-.12,.92},.016,Timber);for(int i=0;i<int(w*3.4);++i){static const int m[5]={Wool,Indigo,Rust,Olive,Saffron};if(h(i+60)<.25)continue;const double t=.36+.14*h(i+61);slab({-w+.3+.56*i,H-.14-t,.92},{.21,t,.010},{1,0,0},{0,1,0},m[int(h(i+62)*4.99)]);}}
        for(int i=0;i<3+(k_%2);++i){const double x=-w+.42+i*.74+.1*h(i+80);if(x>w-.3)break;const int what=int(h(i+81+k_)*3.99);if(what==0)crate(x,.6,0,.31,.26,.30);else if(what==1)sack(x,.6,0,.23,.40+.15*h(i+82),h(i+83)>.5?int(Saffron):int(Bark));else if(what==2){b.box(x-.3,x+.3,0,.34,.34,.86,Timber);b.box(x-.24,x+.26,.34,.60,.38,.80,Timber);}else b.ring(x,.6,0,.38,.20,.25,.022,Timber);}
        if(roof_!=1||k_%2){b.rod({0,H+.14,0},{0,H-.16,0},.01,r.frame);b.put(Oval,{0,H-.23,0},{.07,.08,.07},Lamp);}return at=add();
    }
    // The walk round a tower: people, stalls, planted troughs, awnings between them.
    struct Gallery {P at;double y,Q;int quarter=0;};struct Gate {P at;double y,a,half;};std::vector<Gallery> galleries_;std::vector<Gate> gates_;bool waitRails_=false;
    bool mouth(P at,double y,double a,double q,double more)const{for(const Gate& o:gates_)if(std::hypot(o.at.x-at.x,o.at.z-at.z)<1&&std::abs(o.y-y)<1&&std::abs(std::remainder(a-o.a,2*pi))*q<o.half+more)return true;return false;}      // where a bridge arrives nothing stands
    void walk(P at,double R,double y,bool lane=false){      // lane: on a gallery 7 m wide everything stands along the rail and the way by the house fronts stays free
        const int n=int(2*pi*R/6.8);const double t=d.of(0,1);for(int i=0;i<n;++i){const double q=2*pi*(i+t)/n;const P u=flat(q);const auto a=d.of(0,1);const auto s=unsigned(d.next());if(mouth(at,y,q,R,2.5))continue;if(a<.24)b.place(planter(),at+u*(R+1.6)+P{0,y,0},q,1,1,1,s);else if(a<.36&&lane){const P m=at+u*(R+2.)+P{0,y,0};b.place(stallOf(s),m,q,1,1,1,s);person(m+u*1.05,q+pi,4);person(m-u*1.7,q+.2,1);continue;}else if(a<.32)b.place(stallOf(s),at+u*(R+.4)+P{0,y,0},q+pi,1,1,1,s);
            if(a>.5){const auto f=d.of(0,2*pi);const P p=at+u*(R+d.of(-1.8,.4))+P{0,y,0};person(p,f,a>.86?2:a>.7?1:0);if(a>.86)person(p+flat(f)*.95,f+pi,3);}}
    }
    // A tower round the y axis from y0 down (dir -1) or up: groups of storeys, each with its own purpose, girth, walk and planted edges.
    int quarter_=0;                                                             // what the next tower is built of (Maker::In)
    static bool plan_(){static const bool on=std::getenv("PERI_MEGA_TOWERS")!=nullptr;return on;}
    // The rail of a gallery, open where a bridge arrives.
    void rails(){P last_{1e9,0,0};int k_=0;for(const Gallery& g:galleries_){if(std::hypot(g.at.x-last_.x,g.at.z-last_.z)>1){last_=g.at;++towers_;k_=0;}blinds(g,7001u+unsigned(towers_)*2u+unsigned(k_++%3==2));walk(g.at,g.Q+3.4,g.y,true);const double q=g.Q+6.8;const int n=std::max(16,int(2*pi*q/4.));for(int i=0;i<n;++i){const double a=2*pi*(i+.5)/n;if(mouth(g.at,g.y,a,q,2))continue;
        const P u=g.at+flat(2*pi*i/n)*q+P{0,g.y,0},v=g.at+flat(2*pi*(i+1)/n)*q+P{0,g.y,0};b.rod(u+P{0,1.09,0},v+P{0,1.09,0},.04,r.frame);b.rod(u+P{0,.55,0},v+P{0,.55,0},.02,r.frame);b.rod(u,u+P{0,1.09,0},.03,r.frame);}}}
    // The outline of a tower follows its quarter: gardens a bulb, homes a taper, brick works a drum with steps, the middle a stepped cone, rose quarter a waist, the docks widen towards the ships.
    static double figure(int quarter,double f){switch(quarter%6){case 0:return .74+.34*std::sin(pi*std::min(1.,f*1.15));case 1:return 1-.35*f;case 2:return int(f*5)%2?.80:1.02;case 3:return 1.10-.17*int(f*4.99)*.9;case 4:return 1-.42*std::sin(pi*f);default:return .74+.38*f;}}
    // Sun blinds along the edge of a gallery's roof: runs of cloth on arms, gaps between them. One tower dyes in two colours (Copy::house), so a tower can be told from the next by day.
    int blind_[4]={0,0,0,0},towers_=0;      // plain Cloth draws a colour for every single piece, a named dye does not
    int blind(int dye){int& made=blind_[dye];if(made)return made;static constexpr int cl[4]={Saffron,Indigo,Olive,Wool};const int Dye=cl[dye];const Aside aside(*this);const P a{0,0,0},c{0,-1.15,2.0};const double l=(c-a).size();const P up=(a-c)*(1/l);slab((a+c)*.5,{2.95,l/2,.012},{1,0,0},up,Dye);slab(c+P{0,-.19,.02},{2.95,.19,.012},{1,0,0},{0,1,0},Dye);b.rod(c+P{-3,0,0},c+P{3,0,0},.035,r.frame);for(int e:{-1,1})b.rod(P{e*2.9,-.05,-.1},c+P{e*2.9-e*0.,0,0},.025,r.frame);return made=add();}
    void blinds(const Gallery& g,unsigned dye){const double q=g.Q+7.1;const int n=std::max(8,int(2*pi*q/6.3));int left=0;bool out=false;for(int i=0;i<n;++i){if(left--<=0){out=d.odds(.62);left=2+int(d.of(0,4.99));}if(!out)continue;const double a=2*pi*(i+.5)/n;if(mouth(g.at,g.y,a,q,3)||atRiser(g.at,g.y,a,q))continue;b.place(blind(int((dye/2u+(dye&1u)*2u)%4u)),g.at+flat(a)*(q*std::cos(pi/n))+P{0,g.y+3.5,0},a,2*pi*q/n/6.3,1,1,dye);b.copies.back().house=dye;}}
    // What is larger than a house on a tower: over a whole group of storeys, between two galleries, blind walls several houses wide, piers from gallery to gallery and long banners. How much of each follows from the quarter. Nobody walks here; no draws of the maker's own, so towers, galleries and floors stay where they are.
    void face_(P at,double Q,double lo,double H,double t,unsigned s0,bool halls){
        struct Share {double blind,run;int pier;double banner;};static constexpr Share by[6]={{.20,3,3,.0},{.30,4,0,.16},{.36,3,2,.0},{.14,2,0,.10},{.24,3,0,.26},{.44,5,4,.0}};const Share& w=by[quarter_%6];if(H<7)return;
        const auto h=[&](int i){const double x=std::sin(double(s0%8191u)*.731+i*12.9898)*43758.5453;return x-std::floor(x);};const int m=std::max(10,int(2*pi*Q/6.2));const double half=Q*std::tan(pi/m)+.12;static constexpr int dyes[4]={Saffron,Indigo,Rust,Olive};const int dye=dyes[int(std::abs(at.x*7+at.z*3))%4];
        for(int i=0;i<m;++i){const double q=2*pi*(i+.5)/m+t;if(inCut_(q,pi/m+.05))continue;const P o=flat(q),u{o.z,0,-o.x},up{0,1,0};const bool blind=!halls&&h(int(i/w.run)+100)<w.blind;
            if(blind){const bool low=h(int(i/w.run)+300)<.35;const double y0=low?H*.45:0.,l=H-y0;slab(at+o*(Q+.55)+P{0,lo+y0+l/2,0},{half,l/2,1.05},u,up,h(int(i/w.run)+200)<.75?r.wall:r.trim);
                for(double y=y0+7.8;y<H-2;y+=8)slab(at+o*(Q+1.66)+P{0,lo+y,0},{half,.16,.10},u,up,r.trim);if(i%int(w.run)==0)b.rod(at+o*(Q+1.75)+u*(half*.7)+P{0,lo+y0+.3,0},at+o*(Q+1.75)+u*(half*.7)+P{0,lo+H-.3,0},.09,Copper);}
            else if(w.pier&&i%w.pier==0)slab(at+o*(Q+.6)-u*half+P{0,lo+H/2,0},{.55,H/2,1.2},u,up,r.trim);
            if(!blind&&h(i+500)<w.banner){const double l=std::min(H-1.5,9+13*h(i+600));const P c=at+o*(Q+6.6)+P{0,lo+H-.7,0};b.rod(c-u*1.9,c+u*1.9,.07,Timber);slab(c-up*(l/2),{1.6,l/2,.012},u,up,h(i+700)<.7?dye:int(Wool));b.rod(c-u*1.7-up*l,c+u*1.7-up*l,.06,Timber);}}
    }
    // A roof or a ledge is a place, not a lid. Around a ring between two radii: glass houses over beds, tanks, washing, goods, a bench; on a whole roof also something in the middle: a landing circle, a garden under a glass dome, a group of cisterns. Numbers of its own.
    int washPart_=0,tankPart_=0;
    int washPart(){if(washPart_)return washPart_;const Aside aside(*this);const Dice keep=d;for(double x:{-3.4,3.4}){b.rod({x,0,0},{x,2.5,0},.05,Timber);b.rod({x,2.4,-.5},{x,2.4,.5},.035,Timber);}washing(-3.3,3.3,2.4,-.4);washing(-3.3,3.3,2.4,.4);d=keep;return washPart_=add();}
    int tankPart(){if(tankPart_)return tankPart_;const Aside aside(*this);for(int e:{-1,1}){const double x=e*1.75;for(int k=0;k<4;++k){const double a=pi/4+pi/2*k;b.rod({x+1.1*std::cos(a),0,1.1*std::sin(a)},{x+1.1*std::cos(a),.7,1.1*std::sin(a)},.09,r.frame);}b.drum(x,0,.7,3.1,1.4,1.4,e>0?int(Copper):int(Plate));b.drum(x,0,3.1,3.75,1.46,.2,r.trim);for(double y:{1.,1.9,2.8})b.ring(x,0,y-.05,y+.05,1.45,1.45,.06,r.frame);}b.rod({-.4,1.2,0},{.4,1.2,0},.11,Copper);b.rod({1.75,.9,1.4},{1.75,.2,2.1},.09,Copper);b.rod({3.2,0,.25},{3.2,3.4,.25},.03,r.frame);b.rod({3.2,0,-.25},{3.2,3.4,-.25},.03,r.frame);for(int i=0;i<10;++i)b.rod({3.2,.3+.31*i,-.25},{3.2,.3+.31*i,.25},.018,r.frame);return tankPart_=add();}
    void roofUse_(P at,double y,double in_,double out,unsigned s0){
        const double w=out-in_;if(w<2.4||out<10)return;b.ring(at.x,at.z,at.y+y-.03,at.y+y+.035,out,out,w,s0%3==0?int(Timber):int(Pave));if(w<4.2)return;
        const double q=in_+w*.52;const int n=std::max(4,int(2*pi*q/9.6));const auto h=[&](int i){const double x=std::sin(double(s0%8191u)*.913+i*12.9898)*43758.5453;return x-std::floor(x);};
        for(int i=0;i<n;++i){const double a=2*pi*(i+.5+.25*(h(i)-.5))/n,k=h(i+100);const P o=flat(a),u=flat(a+pi/2),c=at+o*q+P{0,y+.035,0};const auto seed=s0+unsigned(i)*7919u;
            if(k<.26)b.place(w>5?island():planter(),c,a,1,1,1,seed);else if(k<.44)b.place(tankPart(),c,a,1,1,1,seed);else if(k<.64){b.place(washPart(),c,a,1,1,1,seed);if(seed%3)person(c+o*1.1+u*.6,a+pi,6);}
            else if(k<.80){b.place(pileOf(seed>>3),c,a+.4*(h(i+200)-.5),1,1,1,seed);if(seed%2)person(c-o*1.4,a,1);}
            else if(k<.92){slab(c+P{0,.46,0},{1.4,.05,.24},u,{0,1,0},Timber);for(double e:{-1.1,1.1})b.rod(c+u*e,c+u*e+P{0,.44,0},.05,r.frame);person(c+o*.9+u*.5,a+pi/2,2);person(c+o*.9+u*1.4,a-pi/2,3);}}
    }
    void roof_(P at,double y,double R,unsigned s0){
        if(R<11)return;b.drum(at.x,at.z,at.y+y-.05,at.y+y+.03,R,R,Pave);roofUse_(at,y,R-7.5,R-.6,s0);const double q=R-9.;if(q<6)return;const P c=at+P{0,y+.03,0};const int kind=int((s0>>4)%3u);
        if(kind==0){const double L=std::min(q,15.);b.ring(c.x,c.z,c.y,c.y+.02,L,L,.6,Ochre);b.ring(c.x,c.z,c.y,c.y+.02,L*.45,L*.45,.45,White);for(int i=0;i<4;++i){const P o=flat(pi/2*i+.4),u=flat(pi/2*i+.4+pi/2);slab(c+o*(L*.72)+P{0,.012,0},{.28,.012,L*.18},u,{0,1,0},White);}for(int i=0;i<12;++i){const P e=c+flat(2*pi*i/12)*(L+.8);b.drum(e.x,e.z,e.y,e.y+.22,.22,.18,r.frame);b.put(Oval,e+P{0,.30,0},{.13,.10,.13},Lamp);}if(L>11)b.shuttle(c+P{0,2.6,0},.7+double(s0%5u));}
        else if(kind==1){const double L=std::min(q,17.);b.ring(c.x,c.z,c.y,c.y+.7,L+.3,L+.3,.7,r.wall);b.place(domeGlass(L,L*.55),c+P{0,.7,0},0,1,1,1,s0);b.place(bedOpen(),c,.3,1,1,1,s0+5u);const int n=std::max(4,int(2*pi*(L-4.6)/7.6));if(L>9)for(int i=0;i<n;++i){const double a=2*pi*(i+.5)/n;b.place(bedOpen(),c+flat(a)*(L-4.6),a,1,1,1,s0+unsigned(i)*13u);}for(int i=0;i<4;++i){const P e=c+flat(pi/2*i+.8)*(L>9?L-8.6:L*.6);b.rod(e,e+P{0,2.6,0},.06,r.frame);lampAt(e+P{0,2.8,0},.20);}}
        else for(int i=0;i<5;++i){const double a=2*pi*i/5+.5,g=std::min(3.4,q*.26)*(.8+.1*double((s0>>i)%4u)),t=3.5+1.6*double((s0>>(i+3))%4u);const P e=c+flat(a)*(q*.58);b.drum(e.x,e.z,e.y,e.y+t,g,g,i%2?int(Plate):i%3?int(Copper):r.wall);b.dome(e.x,e.z,e.y+t,e.y+t+g*.3,g,g*.3,.2,i%2?int(Copper):r.trim);for(double v=.6;v<t;v+=1.5)b.ring(e.x,e.z,e.y+v,e.y+v+.12,g+.08,g+.08,.1,r.frame);b.rod(e+P{0,1.1,0},c+P{0,1.1,0},.16,Copper);b.drum(e.x,e.z,e.y+t+g*.3-.05,e.y+t+g*.3+.35,.45,.45,r.frame);}
    }
    // Heights of the floors in a group of k: a hall, a workshop or a first floor is taller than a floor of small homes. The sum stays 4 m a floor, and the floor with the walk keeps its 4 m, so nothing outside the group moves.
    static void floors_(double* rise,int k,int use,unsigned s){
        const int m=k-1;double w[16],sum=0;const int kind=int((s>>3)%4u);for(int g=0;g<m;++g){double v=1;if(use==4)v=g%3<2?1.14:.86;else if(use==2||use==3)v=g%3==int(s%3u)?1.34:.94;else if(use==1)v=1;else v=kind==0?(g==m-1?1.36:.96):kind==1?(g%4==1?1.24:.92):kind==2?1.14-.26*g/std::max(1,m-1):1;w[g]=v;sum+=v;}
        rise[0]=0;for(int g=0;g<m;++g)rise[g+1]=rise[g]+4.*m*w[g]/sum;rise[k]=4.*k;}
    // One floor of a winter garden: 6.5 m of bed behind glass, a warm lamp over it. z = 0 at the wall, 2.4 outside.
    int winterBay_=0;
    int winterBay(){if(winterBay_)return winterBay_;const Aside aside(*this);const double h=wide/2;b.box(-h,h,0,.14,0,2.4,r.trim);b.box(-h+.2,h-.2,.14,.72,1.,2.2,Timber);b.bed(-h+.3,h-.3,.68,1.1,2.1,.5,2.4,.75,.9);b.box(-h,h,.14,3.9,2.37,2.394,Pane);clear();for(int e:{-1,1}){b.box(e*h-.012,e*h+.012,.14,3.9,.1,2.36,Pane);clear();}
        for(int i=0;i<=5;++i)b.rod({-h+2*h*i/5,.1,2.38},{-h+2*h*i/5,3.95,2.38},i%5?.035:.07,r.frame);for(double y:{.16,1.4,2.7,3.92})b.rod({-h,y,2.38},{h,y,2.38},.035,r.frame);b.rod({0,4,1.2},{0,3.35,1.2},.02,Dark);lampAt({0,3.15,1.2},.16);return winterBay_=addClear();}
    // Bays: rooms that stand 2.4 m out of the wall over three to six floors, one or two houses wide, with their own cheeks, floor and roof. Nobody walks there; no draws of the maker's own.
    void bays_(P at,double Q,double lo,const double* rise,int floors,double t,unsigned s0,int use){
        const auto h=[&](int i){const double x=std::sin(double(s0%8191u)*.317+i*78.233)*43758.5453;return x-std::floor(x);};const int n=std::max(8,int(std::lround(2*pi*Q/wide)));const double s=2*pi*Q/n/wide,out=2.4;const int count=2+int(h(1)*3.99);static const int home[5]={0,1,2,3,5};
        for(int j=0;j<count;++j){const int i0=int((j+.15+.6*h(10+j))*n/count),broad=1+int(h(20+j)*1.6),tall=std::min(floors,3+int(h(30+j)*3.99)),g0=int(h(40+j)*(floors-tall+.99));const double y0=lo+rise[g0],y1=lo+rise[g0+tall];const bool winter=h(70+j)<.34;const int kind=use==2||use==3?4:home[int(h(50+j)*4.99)],dress=dressOf(int(h(60+j)*19.99));
            for(int i=0;i<broad;++i){const double q=2*pi*(i0+i)/n+t,a=q+pi/n;if(inCut_(a,pi/n+.05))continue;const P o=flat(a),u{o.z,0,-o.x},up{0,1,0};const double z=Q*std::cos(pi/n)+out;
                for(int g=g0;g<g0+tall;++g){if(winter){b.place(winterBay(),at+o*(z-out)+P{0,lo+rise[g],0},a,s,(rise[g+1]-rise[g])/4,1,s0+unsigned(g*7+i+j*31));continue;}b.place(outdoors[size_t(kind)],at+o*z+P{0,lo+rise[g],0}+P{std::cos(a),0,-std::sin(a)}*(s*wide/2),a+pi,s,(rise[g+1]-rise[g])/4,1,s0+unsigned(g*7+i+j*31));b.copies.back().dress=dress;}
                for(double y:{y0,y1})slab(at+o*(z-out/2+.12)+P{0,y,0},{s*wide/2+.22,.16,out/2+.30},u,up,r.trim);
                for(int e:{-1,1})if(!winter)slab(at+o*(z-out/2)+u*(e*(s*wide/2+.02))+P{0,(y0+y1)/2,0},{.13,(y1-y0)/2,out/2+.06},u,up,r.wall);
                for(int e:{-1,1})slab(at+o*(z-1.1)+u*(e*s*wide*.36)+P{0,y0-.9,0},{.16,.9,1.0},u,up,r.trim);}}      // brackets under it
    }
    // What runs past the walks, outside their rails: 0 a glazed stair tower with a lamp at every landing, 1 water pipes with a cistern, 2 a sail from rim to rim. Placed when all bridges are known; blinds leave room for them.
    struct Riser {P at;double a,half,lo,hi;};std::vector<Riser> risers_;int stairRun_=0;
    bool atRiser(P at,double y,double a,double q)const{for(const Riser& o:risers_)if(std::hypot(o.at.x-at.x,o.at.z-at.z)<1&&y>o.lo-6&&y<o.hi+6&&std::abs(std::remainder(a-o.a,2*pi))*q<o.half+3.4)return true;return false;}
    int stairRun(){      // 8 m of stair tower: two landings, four flights round a core, six posts, panes between them
        if(stairRun_)return stairRun_;const Aside aside(*this);const double q=2.35;b.rod({0,0,0},{0,8,0},.20,r.trim);
        for(int g=0;g<2;++g){const double y=4*g;b.ring(0,0,y-.14,y,q,q,q-.25,r.trim);b.ring(0,0,y+3.64,y+3.86,q+.06,q+.06,.16,r.frame);for(int e:{-1,1}){const P a{e*1.15,y+(e>0?0.:2.),e*-1.5},c{e*1.15,y+(e>0?2.:4.),e*1.5},x{1,0,0};const P l=(c-a).unit();slab((a+c)*.5+P{0,-.10,0},{.70,(c-a).size()/2,.09},x,l,int(Timber));b.rod(a+P{e*.62,.95,0},c+P{e*.62,.95,0},.03,r.frame);}
            b.rod({0,y+3.72,.9},{0,y+3.3,.9},.02,Dark);lampAt({0,y+3.08,.9},.20);}
        for(int i=0;i<6;++i){const P o=flat(2*pi*i/6),w=flat(2*pi*(i+1)/6),m=(o+w)*.5;b.rod(o*q,o*q+P{0,8,0},.085,r.frame);const P x=(w-o).unit();for(int g=0;g<2;++g){slab(m*q+P{0,4.*g+1.93,0},{q*.5-.08,1.72,.012},x,{0,1,0},Pane);clear();}}
        return stairRun_=addClear();}
    void risers(){
        size_t from=0;int tower_=0;while(from<galleries_.size()){size_t to=from;while(to<galleries_.size()&&std::hypot(galleries_[to].at.x-galleries_[from].at.x,galleries_[to].at.z-galleries_[from].at.z)<1)++to;const int n=int(to-from);const P at=galleries_[from].at;++tower_;
            const auto h=[&](int i){const double x=std::sin(tower_*127.1+i*311.7)*43758.5453;return x-std::floor(x);};static constexpr int dyes[5]={Saffron,Indigo,Rust,Olive,Wool};const int dye=dyes[(tower_*2)%5];const In in(*this,galleries_[from].quarter);
            const int count=std::clamp(n,3,9);for(int j=0;j<count&&n>1;++j){const int kind=j%3;const int span=std::min(n-1,kind==2?1:kind==1?2+int(h(j+40)*2.99):1+int(h(j+40)*1.99)),g0=std::min(n-1-span,int(h(j+60)*(n-span)));const Gallery &hi=galleries_[from+size_t(g0)],&lo=galleries_[from+size_t(g0+span)];if(hi.y<=lo.y)continue;
                double wide_=0,small=1e9;for(int g=g0;g<=g0+span;++g){wide_=std::max(wide_,galleries_[from+size_t(g)].Q);small=std::min(small,galleries_[from+size_t(g)].Q);}if(kind==0&&wide_-small>16)continue;
                const double half=kind==0?2.6:kind==1?1.6:5.,D=kind==0?wide_+7+2.75:wide_+7.6;double a=0;bool free_=false;for(int tries=0;tries<24&&!free_;++tries){a=2*pi*(h(j+80)+tries*.381966);free_=true;
                    for(const Gate& o:gates_)if(std::hypot(o.at.x-at.x,o.at.z-at.z)<1&&o.y>lo.y-26&&o.y<hi.y+18&&std::abs(std::remainder(a-o.a,2*pi))*D<o.half+half+7)free_=false;for(const Riser& o:risers_)if(std::hypot(o.at.x-at.x,o.at.z-at.z)<1&&o.lo<hi.y+9&&o.hi>lo.y-9&&std::abs(std::remainder(a-o.a,2*pi))*D<o.half+half+5)free_=false;}
                if(!free_)continue;const P o=flat(a),u{o.z,0,-o.x},up{0,1,0};risers_.push_back({at,a,half,lo.y,hi.y+4});if(plan_())std::fprintf(stderr,"RISER tower %d kind %d walks %d to %d angle %.2f distance %.1f from %.1f to %.1f\n",tower_-1,kind,g0,g0+span,a,D,at.y+lo.y,at.y+hi.y+4);
                if(kind==0){const double y0=lo.y-.03,y1=hi.y+4.2;const int m=std::max(1,int(std::lround((y1-y0)/8)));const double s=(y1-y0)/(8*m);for(int i=0;i<m;++i)b.place(stairRun(),at+o*D+P{0,y0+8*s*i,0},a,1,s,1,unsigned(i+j*17+tower_*101));
                    const P c=at+o*D;b.drum(c.x,c.z,c.y+y1,c.y+y1+.35,2.75,2.75,r.trim);b.drum(c.x,c.z,c.y+y1+.35,c.y+y1+2.4,2.7,.15,Copper);b.drum(c.x,c.z,c.y+y0-2.6,c.y+y0-.14,.5,2.5,r.wall);
                    for(int g=g0;g<=g0+span;++g){const Gallery& w=galleries_[from+size_t(g)];const double in_=w.Q+6.7,out=D-2.2;slab(at+o*((in_+out)/2)+P{0,w.y-.16,0},{1.1,.13,(out-in_)/2+.1},u,up,r.trim);for(int e:{-1,1}){if(out-in_>1.2)b.rod(at+o*(in_+.4)+u*(e*1.05)+P{0,w.y+1.05,0},at+o*out+u*(e*1.05)+P{0,w.y+1.05,0},.04,r.frame);slab(at+o*(w.Q+6.92)+u*(e*.47)+P{0,w.y+.56,0},{.44,.48,.03},u,up,Timber);}slab(at+o*(D-2.16)+P{0,w.y+1.05,0},{.62,1.05,.05},u,up,Timber);}}      // a door at each walk and a gate in its rail
                else if(kind==1){static constexpr double r_[3]={.42,.26,.34};const int m_[3]={int(Copper),int(Plate),h(j+90)<.5?int(Rust):int(Copper)};for(int g=g0;g<g0+span;++g){const Gallery &w=galleries_[from+size_t(g)],&v=galleries_[from+size_t(g+1)];for(int e=-1;e<=1;++e){const P side=u*(e*1.02),A=at+o*(w.Q+7.62)+side+P{0,w.y-.9,0},C=at+o*(v.Q+7.62)+side+P{0,v.y+4.6,0},E=at+o*(v.Q+7.62)+side+P{0,v.y-.9,0};if((A-C).y>.5)b.rod(A,C,r_[e+1],m_[e+1]);b.rod(C,E,r_[e+1],m_[e+1]);for(double q:{.2,.5,.8})if((A-C).y>8){const P c=A+(C-A)*q,l=(C-A).unit();b.rod(c-l*.16,c+l*.16,r_[e+1]*1.32,r.frame);}}
                        slab(at+o*(v.Q+7.3)+P{0,v.y+4.5,0},{1.7,.12,.40},u,up,r.frame);slab(at+o*(v.Q+7.3)+P{0,v.y-.35,0},{1.7,.12,.40},u,up,r.frame);}
                    const P c=at+o*(lo.Q+9.4)+P{0,lo.y-4.4,0};b.put(Oval,c,{2.1,3.1,2.1},Copper);for(double y:{-1.5,0.,1.5}){const double w=2.12*std::sqrt(1-y*y/9.61)+.06;b.ring(c.x,c.z,c.y+y-.10,c.y+y+.10,w,w,.12,r.frame);}b.rod(c+P{0,2.8,0},at+o*(lo.Q+7.62)+P{0,lo.y-.8,0},.3,Copper);for(int e:{-1,1})b.rod(c+u*(e*1.6),at+o*(lo.Q+6.8)+u*(e*1.6)+P{0,lo.y-.3,0},.10,r.frame);}
                else{const P A=at+o*(hi.Q+7.5)+P{0,hi.y-.6,0},C=at+o*(lo.Q+7.5)+P{0,lo.y+4.9,0};const double l=(A-C).size();if(l<9)continue;b.rod(A-u*4.9,A+u*4.9,.11,Timber);b.rod(C-u*4.9,C+u*4.9,.11,Timber);const int m=std::max(5,int(l/4));P last=A;for(int i=1;i<=m;++i){const double f=double(i)/m;const P p=A+(C-A)*f+o*(.055*l*std::sin(pi*f));const P v=(last-p).unit();for(int e=-1;e<=1;++e)slab((p+last)*.5+u*(e*3.1),{1.52,(last-p).size()/2+.02,.014},u,v,e?dye:int(Wool));last=p;}}}
            from=to;}
    }
    // Where a gallery is busy at night: two arcs of it, of their own width for each floor. There lamps hang close and large, at uneven steps; between them a few small ones far apart, some stretches quite dark.
    static bool lively_(double a,unsigned s){const double q=(s%628u)/100.;return std::abs(std::remainder(a-q,2*pi))<.34+.05*double((s>>4)%7u)||std::abs(std::remainder(a-q-2.2-.2*double((s>>8)%8u),2*pi))<.20+.05*double((s>>11)%5u);}
    int under_()const{static constexpr int m[4]={White,Timber,Ashlar,Clay};return m[size_t(quarter_)%4];}      // what the undersides are made of, by quarter: lime, boards, stone, brick
    // ---- other builds than a stack of rings. 0 stack; 1 a cage of beams with houses hung in it; 2 a thin core with a long keel through it; 3 a closed block with one deep cut from top to bottom. The walks round all of them are the same, so bridges, stairs and rails fit every build.
    int build_=0;double turn_=0;static constexpr double cut_=.44;
    bool inCut_(double a,double more)const{return build_==3&&std::abs(std::remainder(a-turn_,2*pi))<cut_+more;}
    static double noise_(unsigned s,int i){const double x=std::sin(double(s%8191u)*.523+i*12.9898)*43758.5453;return x-std::floor(x);}
    // One bay of a house front: `mid` the middle of its foot, a the way it looks.
    void bayAt(P mid,double a,int which,double sx,double sy,int dress,unsigned seed){b.place(outdoors[size_t(which)],mid+flat(a+pi/2)*(sx*wide/2),a+pi,sx,sy,1,seed);b.copies.back().dress=dress;}
    // A house with four fronts, n bays by one and a third, m floors; a its street side. No blind side, because every side can be seen.
    void block_(P foot,double a,int n,int m,double high_,unsigned s){
        static const int home[5]={0,1,2,3,5};const int kind=home[int(noise_(s,1)*4.99)],other=home[int(noise_(s,2)*4.99)],dress=dressOf(int(noise_(s,3)*19.99));const double W=n*wide,D=1.34*wide;const P o=flat(a),u=flat(a+pi/2),up{0,1,0};
        for(int g=0;g<m;++g){const P f=foot+P{0,g*high_,0};for(int i=0;i<n;++i){const P x=u*((i+.5)*wide-W/2);bayAt(f+x+o*(D/2),a,g==m-1&&n>2?other:kind,1,high_/4,dress,s+unsigned(g*31+i));bayAt(f+x-o*(D/2),a+pi,kind,1,high_/4,dress,s+unsigned(g*31+i+400));}
            for(int e:{-1,1})bayAt(f+u*(e*W/2),a+e*pi/2,other,D/wide,high_/4,dress,s+unsigned(g*31+e+800));}
        const double H=m*high_;slab(foot+P{0,H/2,0},{W/2-3.4,H/2,D/2-3.4},u,up,r.wall);slab(foot+P{0,-.16,0},{W/2+.35,.16,D/2+.35},u,up,r.trim);slab(foot+P{0,H+.12,0},{W/2+.35,.14,D/2+.35},u,up,r.trim);
        for(int e:{-1,1})for(int q:{-1,1}){const P c=foot+u*(e*(W/2-.2))+o*(q*(D/2-.2));b.rod(c+P{0,-.5,0},c+P{0,H+3.6,0},.13,r.frame);}      // hung at its four corners
        const double top=noise_(s,4);b.place(top<.4?washPart():top<.7?tankPart():planter(),foot+P{0,H+.26,0},a,1,1,1,s);if(top<.4)person(foot+o*1.6+P{0,H+.26,0},a+pi,6);
        if(noise_(s,5)<.6){const P l=foot+o*(D/2+.9)+u*(W*.3)+P{0,3.3,0};b.rod(l-o*1.,l,.035,r.frame);lampAt(l+P{0,-.2,0},.17);}
    }
    // One group of the cage: columns, ring beams and braces; a shaft in the middle with a lit stair beside it; houses of one to three floors in half of the fields, set back unevenly, the rest open air.
    void cage_(P at,double Q,double lo,const double* rise,int floors,unsigned s){
        const int m=12;const double C=Q-1.2,H=rise[floors];const P up{0,1,0};b.drum(at.x,at.z,at.y+lo-.8,at.y+lo+H,7.5,7.5,r.wall);for(int g=0;g<floors;++g)b.ring(at.x,at.z,at.y+lo+rise[g]-.12,at.y+lo+rise[g]+.12,7.8,7.8,.3,r.trim);
        {const double a=turn_+.26;const int runs=std::max(1,int(std::lround((H+.8)/8)));for(int i=0;i<runs;++i)b.place(stairRun(),at+flat(a)*10.3+P{0,lo-.8+(H+.8)*i/runs,0},a,1,(H+.8)/runs/8,1,s+unsigned(i));}
        for(int g0=0;g0<floors;g0+=3){const int g1=std::min(floors,g0+3);const double y0=lo+rise[g0],y1=lo+rise[g1];
            for(int i=0;i<m;++i){const double a=2*pi*i/m,c=2*pi*(i+1)/m;const P A=at+flat(a)*C,B=at+flat(c)*C;b.rod(A+P{0,y0-(g0?0:.8),0},A+P{0,y1,0},.50,Plate);b.rod(A+P{0,y0,0},B+P{0,y0,0},.30,r.frame);b.rod(at+flat(a)*7.5+P{0,y0,0},A+P{0,y0,0},.24,r.frame);b.put(Oval,A+P{0,y0,0},{.85,.85,.85},Copper);
                const int k=int(s%977u)+g0*29+i*7;const double pick=noise_(s,k);if(pick>.56){if(pick>.72)for(int e:{0,1})b.rod((e?B:A)+P{0,y0,0},(e?A:B)+P{0,y1,0},.13,r.frame);continue;}
                const int floors_here=std::max(1,g1-g0-int(noise_(s,k+1)*1.7)),n=std::clamp(int(2*pi*(Q-5)/m/wide-.25),1,3);const double mid=(a+c)/2+.05*(noise_(s,k+2)-.5),F=Q-2.2-1.34*wide/2-6.*noise_(s,k+3)*noise_(s,k+3);
                block_(at+flat(mid)*F+P{0,y0+.65,0},mid,n,floors_here,(y1-y0-(floors_here==g1-g0?1.1:0))/(g1-g0),s+unsigned(k)*7919u);
                const double r1=F-1.34*wide/2;if(r1>9){const P o=flat(mid),u=flat(mid+pi/2);slab(at+o*((7.5+r1)/2)+P{0,y0+.52,0},{.75,.10,(r1-7.5)/2+.2},u,up,Timber);for(int e:{-1,1})b.rod(at+o*7.6+u*(e*.72)+P{0,y0+1.6,0},at+o*r1+u*(e*.72)+P{0,y0+1.6,0},.035,r.frame);}}}
        for(int i=0;i<m;++i)b.rod(at+flat(2*pi*i/m)*C+P{0,lo+H,0},at+flat(2*pi*(i+1)/m)*C+P{0,lo+H,0},.30,r.frame);
    }
    // One floor of a keel: n bays long on both sides, two at the end; z outwards from 0.
    std::map<int,int> keels_;
    int keelFloor(int n,int v){
        int& at_=keels_[n*10+v+1000*(district_+1)];if(at_)return at_;const Aside aside(*this);static const int home[5]={0,1,2,3,5};const double X=6.9,L=n*wide;int left=0,kind=0,dress=100;
        for(int e:{-1,1})for(int i=0;i<n;++i){if(left--<=0){left=1+int(d.of(0,3.99));kind=v==3?4:home[int(d.of(0,4.99))];dress=dressOf(int(d.of(0,19.99)));}const auto seed=unsigned(d.next());bayAt({e*X,0,(i+.5)*wide},e*pi/2,kind,1,1,dress,seed);}
        for(int e:{-1,1}){const auto seed=unsigned(d.next());bayAt({e*X/2,0,L},0,kind,X/wide,1,dress,seed);}
        b.box(-X+3.4,X-3.4,0,4,0,L-3.4,r.wall);b.box(-X,X,0,4,-.3,.05,r.wall);for(int e:{-1,1}){for(int i=0;i<=n;i+=2)b.box(e*(X+.25)-.3,e*(X+.25)+.3,0,4,i*wide-.28,i*wide+.28,r.trim);b.box(e*X-.35,e*X+.35,-.14,.14,0,L,r.trim);}
        return at_=add();
    }
    void keel_(P at,double Q,double R,double lo,const double* rise,int floors,double f,int fall,unsigned s,bool first){
        const double from=Q+7.5;for(int side:{0,1}){const double a=turn_+side*pi;const P o=flat(a),u=flat(a+pi/2),up{0,1,0};double longest=0;
            for(int g=0;g<floors;++g){const double f_=std::min(1.,f+double(floors-1-g)/fall),L=R*(1.95-1.25*std::pow(f_,2.2))*(side?.82:1.);const int n=int((L-from)/wide);if(n<1)continue;longest=std::max(longest,double(n)*wide);
                b.place(keelFloor(n,int((s/7u+unsigned(g)/4u)%4u)),at+o*from+P{0,lo+rise[g]-(g?0:.8),0},a,1,(rise[g+1]-rise[g]+(g?0:.8))/4,1,s+unsigned(g*2+side));}
            if(longest<=0)continue;const double y0=lo+5.2,y1=lo+rise[floors]-(first?.4:5.2);if(y1>y0+2)slab(at+o*((Q-3+from)/2)+P{0,(y0+y1)/2,0},{4.6,(y1-y0)/2,(from-Q+3)/2},u,up,r.wall);
            if(first){const double y=lo+rise[floors];slab(at+o*(from+longest/2)+P{0,y+.15,0},{7.3,.15,longest/2+.5},u,up,Pave);for(int e:{-1,1}){slab(at+o*(from+longest/2)+u*(e*7.1)+P{0,y+.8,0},{.14,.5,longest/2+.4},u,up,r.trim);}slab(at+o*(from+longest+.3)+P{0,y+.8,0},{7.2,.5,.14},u,up,r.trim);
                for(int i=0;(i+1)*9.5<longest;++i){const P c=at+o*(from+9.5*(i+.5))+u*(noise_(s,i+50)<.5?-3.2:3.2)+P{0,y+.3,0};const double w=noise_(s,i+70);b.place(w<.3?tankPart():w<.6?washPart():w<.8?island():planter(),c,a+pi/2,1,1,1,s+unsigned(i));if(i%2){const P l=c-u*(noise_(s,i+50)<.5?-6.:6.);b.rod(l,l+P{0,3.9,0},.07,r.frame);lampAt(l+P{0,4.1,0},.22);}}}
            else for(int e:{-1,1}){const P l=at+o*(from+longest*.98)+u*(e*7.8)+P{0,lo+3.4,0};b.rod(l-u*(e*1.),l,.05,r.frame);lampAt(l+P{0,-.25,0},.20);}}
    }
    // A storey of the block: closed all round but for the cut at angle 0, whose two sides and back are house fronts too.
    int cutStorey(double Q,int use,int v){
        int& at_=storeys_[50000000+int(Q)*100+use*10+v+100000*(district_+1)];if(at_)return at_;const Aside aside(*this);const int n=std::max(8,int(std::lround(2*pi*Q/wide)));const double s=2*pi*Q/n/wide,in_=Q*.36;static const int home[5]={0,1,2,3,5};int left=0,kind=0,dress=100;double edge=pi;const P up{0,1,0};
        for(int i=0;i<n;++i){const double a=2*pi*(i+.5)/n;const auto seed=unsigned(d.next());const auto trade=int(d.of(0,double(shop.size())-.01));if(left--<=0){left=2+int(d.of(0,4.99));kind=home[int(d.of(0,4.99))];dress=dressOf(int(d.of(0,19.99)));}const double off=std::abs(std::remainder(a,2*pi))-pi/n;if(off<cut_)continue;edge=std::min(edge,off);
            const P m=flat(a)*(Q*std::cos(pi/n));if(use==2){b.place(shop[size_t(trade)],m+flat(a+pi/2)*(s*wide/2),a+pi,s,1,1,seed);b.copies.back().dress=dress;}else if(use==3)slab(flat(a)*(Q-.5)+P{0,2,0},{s*wide/2+.05,2,.5},flat(a+pi/2),up,r.wall);else bayAt(m,a,use==1?4:kind,s,1,dress,seed);
            slab(flat(a)*(Q-7.4)+P{0,2,0},{s*wide/2,2,3.9},flat(a+pi/2),up,r.wall);}
        const int m=std::max(1,int((Q-in_)/wide));const double sx=(Q*std::cos(pi/n)-in_)/m/wide;const int back=std::max(1,int(2*in_*std::sin(edge)/wide));
        for(int e:{-1,1}){const double a=e*edge;const P o=flat(a);for(int j=0;j<m;++j){const auto seed=unsigned(d.next());const int which=home[int(d.of(0,4.99))];const int face=dressOf(int(d.of(0,19.99)));bayAt(o*(in_+(j+.5)*sx*wide),a-e*pi/2,use==1?4:which,sx,1,face,seed);}
            slab(o*((in_+Q)/2-1)+flat(a+e*pi/2)*5.2+P{0,2,0},{1.8,2,(Q-in_)/2-2.8},flat(a+pi/2),up,r.wall);}
        for(int i=0;i<back;++i){const auto seed=unsigned(d.next());bayAt(flat(0)*(in_*std::cos(edge))+P{(i+.5-back/2.)*wide,0,0},0,home[int(noise_(seed,1)*4.99)],1,1,dressOf(int(noise_(seed,2)*19.99)),seed);}
        b.drum(0,0,0,4,in_*std::cos(edge)-3.4,in_*std::cos(edge)-3.4,r.wall);for(int e:{-1,1})slab(flat(e*edge)*(in_-1.8)+P{0,2,0},{.9,2,1.9},flat(e*edge+pi/2),up,r.wall);return at_=add();
    }
    // In the cut of the block: a rail where the walk passes it, small bridges from side to side with washing under them and a lamp over the middle.
    void cutLife_(P at,double Q,double lo,const double* rise,int floors,double walk_,unsigned s,bool rail){
        const P up{0,1,0};if(rail){P last{0,0,0};for(int i=0;i<=10;++i){const P c=at+flat(turn_+cut_*1.12*(i/5.-1))*(Q-.55)+P{0,walk_,0};b.rod(c,c+P{0,1.1,0},.03,r.frame);if(i)for(double y:{.55,1.1})b.rod(last+P{0,y,0},c+P{0,y,0},.035,r.frame);last=c;}}
        for(int g=1;g<floors;++g){const double w=noise_(s,g+900);if(w>.42)continue;const double q=Q*(.52+.36*noise_(s,g+930));const P a=at+flat(turn_-cut_*1.06)*q+P{0,lo+rise[g],0},c=at+flat(turn_+cut_*1.06)*q+P{0,lo+rise[g],0},v=(c-a).unit(),o=flat(turn_);const double l=(c-a).size();slab((a+c)*.5+P{0,-.12,0},{1.2,.12,l/2},o,up,w<.2?int(Timber):r.trim);
            for(int e:{-1,1}){for(double y:{.55,1.1})b.rod(a+o*(e*1.12)+P{0,y,0},c+o*(e*1.12)+P{0,y,0},.03,r.frame);const int m=std::max(2,int(l/2.4));for(int i=0;i<=m;++i)b.rod(a+v*(l*i/m)+o*(e*1.12),a+v*(l*i/m)+o*(e*1.12)+P{0,1.1,0},.028,r.frame);}
            if(w<.25){const P p=(a+c)*.5+o*1.05;b.rod(p,p+P{0,2.7,0},.04,r.frame);lampAt(p+P{0,2.9,0},.15);}else b.place(washPart(),(a+c)*.5+P{0,-2.9,0},turn_,1,1,1,s+unsigned(g));}
    }
    void tower(P at,double R,int storeys,int dir){
        const In in(*this,quarter_);
        double y=0,was_=0,wasTop_=0;for(int j=0;j<storeys;){const int k=std::min(storeys-j,4+int(d.of(0,8.99)));const auto girth_=int(d.of(0,5.99));const double Q=std::max(14.,build_?std::floor(R*(build_==1?.94:build_==2?.60:.97)):R*(.72+.07*girth_)*figure(quarter_,double(j)/storeys));const int dress=dressOf(int(d.of(0,19.99)));const auto t_=d.of(0,6);const double t=build_==3?turn_:t_;const auto s=unsigned(d.next());
            const double lo=dir>0?y:y-4.*k;const auto a_=d.of(0,1);const int use_=useOf(a_),use=!build_?use_:use_==2||(use_==3&&build_!=1)?use_:0;      // homes, homes in planted steps, works, machines, a hall, homes over a hall
            double rise_[16];floors_(rise_,k,use,s);const auto Y=[&](int g){return lo+rise_[g];};const auto H=[&](int g){return rise_[g+1]-rise_[g];};
            const auto room=[&](double Z,int what,int g){b.place((build_==3?cutStorey(Z,what,int((s+unsigned(g)/3u)%4)):storey(Z,what,int((s+unsigned(g)/3u)%4))),at+P{0,Y(g),0},t,1,H(g)/4,1,s+unsigned(g));if(what==1||what==3)b.copies.back().dress=dress;};
            const auto hall=[&](int g){const int m=std::max(6,int(std::lround(pi*Q/wide)));const double z=2*pi*Q/m/(2*wide);b.ring(at.x,at.z,at.y+Y(g),at.y+Y(g)+.3,Q,Q,8,r.trim);b.drum(at.x,at.z,at.y+Y(g),at.y+Y(g+2),Q-7.4,Q-7.4,r.wall);b.ring(at.x,at.z,at.y+Y(g+2)-.2,at.y+Y(g+2),Q,Q,8,r.wall);for(int i=0;i<m;++i){const double q=2*pi*(i+.5)/m+t;b.place(hallBay(),at+flat(q)*(Q*std::cos(pi/m))+P{0,Y(g)+.3,0},q,z,(Y(g+2)-Y(g))/8,1,s+unsigned(i));if((s+unsigned(i)*7u)%3==0)person(at+flat(q+.02)*(Q-4.6)+P{0,Y(g)+.32,0},q+(i%2?0.:1.6),i%4);}};
            if(build_==1)cage_(at,Q,lo,rise_,j>0?k-1:k,s);if(build_==2)keel_(at,Q,R,lo,rise_,k,double(j)/storeys,storeys,s,j==0);if(build_==3){cutLife_(at,Q,lo,rise_,j>0?k-1:k,lo+4.*k-4,s,j>0);if(j==0)b.drum(at.x,at.z,at.y+lo+4.*k-.5,at.y+lo+4.*k,Q-.4,Q-.4,r.trim);if(j+k>=storeys)b.drum(at.x,at.z,at.y+lo-.8,at.y+lo,Q,Q,r.trim);}
            for(int g=0;g<k;++g){if(g==k-1&&j>0&&use!=4){room(Q,2,g);continue;}if(build_==1)continue;
                if(use==1){const double Z=std::max(14.,Q-2.4*g*std::min(1.,9./k));room(std::floor(Z),0,g);const double W=std::floor(Z),out=W+2.6;if(g){b.ring(at.x,at.z,at.y+lo+4*g-.3,at.y+lo+4*g+.1,out,out,3,r.trim);b.ring(at.x,at.z,at.y+lo+4*g+1.05,at.y+lo+4*g+1.13,out-.1,out-.1,.08,r.frame);const int m=int(2*pi*out/11);for(int i=0;i<m;++i){const double q=2*pi*(i+.5*(g%2))/m+t;if((s+unsigned(i*13+g*5))%4)b.place(planter(),at+flat(q)*(out-.9)+P{0,lo+4*g+.1,0},q,1,1,1,s+unsigned(i));}}}
                else if((use==4||use==5)&&g+1<k&&(use==4?g%3==0:g==k/2)){hall(g);++g;if(g==k-1&&j>0&&use!=4)room(Q,2,g);}
                else room(Q,use==2?1:use==3?(g%4==3?1:3):use==4?1:0,g);}
            if(waitRails_&&build_!=1&&use!=1&&k>4)bays_(at,Q,lo,rise_,j>0?k-1:k,t,s,use);
            if(waitRails_&&build_!=1&&use!=1&&use!=3)face_(at,Q,lo,j>0?4.*k-4.7:4.*k-1.,t,s,use>=4);
            if(j>0&&!waitRails_)walk(at,Q+3.4,lo+4.*k-4+0.);
            const double top=lo+4.*k;b.ring(at.x,at.z,at.y+top-.4,at.y+top+.4,Q+7,Q+7,8,d.odds(.3)?int(Copper):r.trim);b.ring(at.x,at.z,at.y+top+1.4,at.y+top+1.5,Q+6.8,Q+6.8,.1,r.frame);
            if(j>0){b.ring(at.x,at.z,at.y+top-4.5,at.y+top-4.0,Q+7,Q+7,8,r.trim);b.ring(at.x,at.z,at.y+top-4.56,at.y+top-4.5,Q+6.95,Q+6.95,7.5,under_());b.ring(at.x,at.z,at.y+top-.46,at.y+top-.4,Q+6.95,Q+6.95,7.5,under_());      // undersides live from the light of the clouds below and of the lamps next to them
                if(waitRails_)galleries_.push_back({at,lo+4.*k-4,Q,quarter_});else b.ring(at.x,at.z,at.y+top-2.95,at.y+top-2.87,Q+6.8,Q+6.8,.08,r.frame);for(int i=0;i<30;++i){const unsigned g=(s^unsigned(i)*2654435761u)*2246822519u>>9;const double a=2*pi*(i+.5+.7*(double(g%101u)/100.-.5))/30+t;const bool busy=lively_(a,s);if(busy?g%7u==0:g%4u!=0)continue;lampAt(at+flat(a)*(Q+3.6+(busy?.8*double(g/101u%3u)-.8:0.))+P{0,top-.75,0},busy?.20+.03*double(g/7u%3u):.10);}}
            for(int i=0;i<12;++i){const P u=flat(2*pi*i/12+t);b.rod(at+u*(Q+6.6)+P{0,top+.4,0},at+u*(Q+6.6)+P{0,top+4.2,0},.07,r.frame);if(lively_(2*pi*i/12+t,s)||(s>>unsigned(i))%3u==0)lampAt(at+u*(Q+6.6)+P{0,top+4.5,0},lively_(2*pi*i/12+t,s)?.30:.12);}
            if(j>0){if(dir<0)roofUse_(at,top+.4,was_+3.4,Q+5.6,s);else roofUse_(at,wasTop_+.4,Q+3.4,was_+5.6,s);}was_=Q;wasTop_=top;if(dir>0&&j+k>=storeys)roof_(at,top+.4,Q+6.2,s);
            y+=dir*(4.*k+.8);j+=k;}
    }
    // An open landing ring: ships lie outside it, nose in. n berths for ships of `ship` metres.
    int landing_(double R,int n,double ship){
        const Aside aside(*this);b.ring(0,0,0,6,R,R,22,r.trim);b.ring(0,0,-8,0,R-5,R-5,10,r.wall);b.ring(0,0,6,7.1,R-.2,R-.2,.2,r.frame);b.drum(0,0,-16,22,24,24,r.wall);
        for(int j=0;j<2*n;++j){const P u=flat(2*pi*j/(2*n));b.tube(u*20+P{0,-44,0},u*(R*.55)+P{0,-26,0},u*(R-12)+P{0,-4,0},2.4,r.wall);b.rod(u*20+P{0,3,0},u*(R-18)+P{0,3,0},2,r.trim);b.put(Oval,u*(R-3)+P{0,9.5,0},{.8,.8,.8},Lamp);}
        for(int j=0;j<n;++j){const P u=flat(2*pi*(j+.5)/n),s{u.z,0,-u.x};for(int e:{-1,1}){b.rod(u*(R-2)+s*(e*ship*.16)+P{0,2,0},u*(R+ship*.34)+s*(e*ship*.16)+P{0,2,0},1.3,r.trim);b.put(Oval,u*(R+ship*.34)+s*(e*ship*.16)+P{0,4,0},{.9,.9,.9},Lamp);}      // two arms that hold a ship's bow
            b.rod(u*(R+ship*.30)-s*(ship*.16)+P{0,2,0},u*(R+ship*.30)-s*(ship*.07)+P{0,2,0},1.,Copper);b.rod(u*(R+ship*.30)+s*(ship*.16)+P{0,2,0},u*(R+ship*.30)+s*(ship*.07)+P{0,2,0},1.,Copper);}
        return add();
    }
    void landing_at(int part,P at,double R,int n,double ship){b.place(part,at,0,1,1,1,unsigned(d.next()));for(int j=0;j<n;++j){const P u=flat(2*pi*(j+.5)/n);berth("landing",at+u*(R+ship*.55)+P{0,2,0},u,ship);}}
    // ================= in the air
    // Washing between two posts, along x.
    void washing(double x0,double x1,double y,double z){const int cl[5]={Cloth,Wool,Indigo,Saffron,Rose};b.rod({x0,y,z},{x1,y,z},.015,Dark);for(double x=x0+.4;x<x1-1.4;){const auto n=d.of(.6,1.7);const auto h=d.of(.8,1.7);const auto c=cl[int(d.of(0,4.99))];cloth(x,x+n,y-.02,z,h,c);x+=n+d.of(.1,.5);}}
    // What stands on a deck along x from x0 to x1, half width W: parapet and rail, lamps, planted troughs, stalls, washing, people.
    void deckLife(double x0,double x1,double W,bool beds,double every=6){
        for(int e:{-1,1}){b.box(x0,x1,0,.42,e*(W-.35)-.22,e*(W-.35)+.22,r.trim);b.box(x0,x1,1.08,1.18,e*(W-.35)-.07,e*(W-.35)+.07,r.frame);const int n=std::max(1,int((x1-x0)/2.6));for(int i=0;i<=n;++i)b.box(x0+(x1-x0)*i/n-.045,x0+(x1-x0)*i/n+.045,.42,1.08,e*(W-.35)-.045,e*(W-.35)+.045,r.frame);b.box(x0,x1,.72,.77,e*(W-.35)-.02,e*(W-.35)+.02,r.frame);}
        const int n=std::max(1,int((x1-x0)/22));const double w=(x1-x0)/n;for(int i=0;i<n;++i){const double x=x0+w*(i+.5),e=i%2?1:-1;b.rod({x,0,e*(W-1.3)},{x,4.6,e*(W-1.3)},.08,r.frame);b.rod({x,4.6,e*(W-1.3)},{x,4.6,e*(W-2.6)},.05,r.frame);b.put(Oval,{x,4.3,e*(W-2.6)},{.30,.36,.30},Lamp);
            const auto a=d.of(0,1);if(beds&&a<.42){b.box(x-w*.34,x+w*.34,0,.55,-2,2,r.trim);b.bed(x-w*.34+.2,x+w*.34-.2,.52,-1.8,1.8,.7,3.,.6,.8);glassCase(x-w*.34+.08,x+w*.34-.08,.55,-1.92,1.92,4.2);for(int g:{-1,1})b.box(x-1.2,x+1.2,.40,.48,g*2.6-.25,g*2.6+.25,Timber);}
            else if(a<.72){for(int g=0;g<3;++g){const auto s=unsigned(d.next());const auto z=d.of(-1.,1.);const double p=x+(g-1)*w*.28;b.place(stallOf(s),{p,0,z-e*3.},e>0?0:pi,1,1,1,s);person({p+.4,0,z-e*3.+(e>0?1.3:-1.3)},e>0?pi:0,4);if(s%3)person({p-.5,0,z-e*3.-(e>0?1.6:-1.6)},e>0?0:pi,s%2?1:7);}}
            else if(a<.86){for(double q:{x-w*.38,x+w*.38})b.rod({q,0,-e*(W-3)},{q,2.7,-e*(W-3)},.06,r.frame);washing(x-w*.38,x+w*.38,2.6,-e*(W-3));}}
        for(double x=x0+d.of(1,every);x<x1-1;x+=d.of(.35,1.65)*every){const auto z=d.of(-W+1.6,W-1.6);const auto f=d.of(0,2*pi);const auto a=d.of(0,1);if(std::abs(z)<4.6)continue;if(a<.5)person({x,0,z},(a<.25?pi/2:-pi/2)+.3*(f/pi-1),0);else if(a<.72)person({x,0,z},f,1);else if(a<.94){person({x,0,z},f,2);person(P{x,0,z}+flat(f)*.95,f+pi,3);}else person({x,0,z},f,5);}
    }
    // A lived-in bridge along x, 0 to A, deck at 0. Most are open, with stalls, gardens and people; every third carries two rows of houses with a lane between, as old bridges do.
    double end_=0,half_=0,lane_=0;                                                       // length of a bridge's mouth without rails and stalls; half width of the last one made
    int bridge(double A){
        const Aside aside(*this);const auto built=d.odds(.34);const int rows=built?std::max(0,int((A-60)/(16*wide))):0;const double W=rows?21:11;half_=W;const int n=std::max(2,int(A/46));const double w=A/n;for(int i=0;i<n;++i)for(int e:{-1,1})b.arch(w*(i+.5),e*(W-3),-13,-1.2,w/2+.02,1.4,w/2-2.2,9.5,Kit::Round,r.wall);
        b.box(0,A,-1.2,0,-W,W,Pave);if(dressed_)b.box(0,A,-1.27,-1.2,-W+.02,W-.02,White);const double L=16*wide,from=(A-rows*L)/2;lane_=rows?from:0;
        if(rows){for(int i=0;i<rows;++i)for(int e:{-1,1}){const auto k=1+int(d.of(0,2.99));const auto s0=unsigned(d.next());const auto s1=unsigned(d.next());const double x=from+L*i;b.place(front(k,true,true),{e>0?x:x+L,0,e*7.},e>0?0:pi,1,1,1,s0);b.place(front(std::max(1,k-1)),{e>0?x+L:x,0,e*(W+.6)},e>0?pi:0,1,1,1,s1);b.box(x,x+L,-1.8,0,e>0?W-1:-W-.9,e>0?W+.9:-W+1,r.trim);}
            for(int i=0;i<rows*4;++i){const double x=from+L*(i+.5)/4;const P a{x,5.2,-6.6},c{x,5.2,6.6};b.tube(a,{x,4.2,0},c,.02,Dark);lampAt({x,4.4,0},.26);const auto z=d.of(-4.5,4.5);const auto f=d.of(0,2*pi);person({x+3,0,z},f,2);person(P{x+3,0,z}+flat(f)*.95,f+pi,3);person({x-6,0,-z},pi/2,0);person({x+9,0,z*.5},-pi/2,0);}
            deckLife(end_,from,W,true);deckLife(A-from,A-end_,W,true);}
        else deckLife(end_,A-end_,W,true);
        for(double x=60;x+50<A;x+=d.of(74,118)){const int h=Maker::homes[size_t(d.of(0,double(Maker::homes.size())-.01))];const auto s=unsigned(d.next());b.place(h,{x+16,-14.4,0},0,1,1,1,s);}
        return addClear();
    }
    // From a to c, climbing with it: the deck's length runs along c-a and its up is square to that. (Handing plain up to `turned` laid every bridge level at the height of a.)
    void bridgeTo(P a,P c){const P e=c-a,x=e.unit(),up{0,1,0};const int part=bridge(e.size());turned(part,a,x,up-x*x.dot(up),unsigned(d.next()),100+int(d.of(0,19.99)));}
    std::vector<int> balloon;std::vector<std::pair<P,double>> sky_;
    void makeBalloons(){const double k=d.of(.85,1.1);r.bag*=k;r.tall/=k;for(int v=0;v<3;++v)balloon.push_back(envelope(v,false));}
    // Four main cables carry, eight thinner pairs steady: strands under clamps, a socket at the deck, rungs for whoever looks after them, a light every 72 m on the main ones.
    int fit_[2]={0,0};
    int fitting(int k){if(fit_[k])return fit_[k];const Aside aside(*this);if(k==0){for(int i=0;i<48;++i)b.rod({-.24,.25+.5*i,.98},{.24,.25+.5*i,.98},.022,r.frame);for(int e:{-1,1}){b.rod({e*.24,0,.98},{e*.24,24,.98},.026,r.frame);for(int i=0;i<6;++i)b.rod({e*.24,2.+4*i,.98},{e*.24,2.+4*i,.6},.02,r.frame);}}
        for(double y:{0.,12.}){b.rod({0,y-.42,0},{0,y+.42,0},.98,Copper);for(int e:{-1,1}){b.rod({e*.98,y-.3,-.5},{e*.98,y-.3,.5},.09,Dark);b.rod({e*.98,y+.3,-.5},{e*.98,y+.3,.5},.09,Dark);}}return fit_[k]=add();}
    // Two side ropes gather a third of the way up in a cast head on the main rope between them; above it there are only four heavy ropes. So a load hangs from four strands that fan out below, not from single threads at even distances.
    static double headAt(int j){return .30+.05*((j/3)%3);}
    void cable_(P a,P c,P out,bool main_,int j){
        if(main_){const P e=c-a,v=e.unit(),h=a+e*headAt(j);b.rod(h-v*3.4,h+v*3.4,1.9,Copper);b.rod(h+v*3.4,h+v*6.4,1.35,r.frame);for(double q:{-2.4,0.,2.4})b.rod(h+v*(q-.22),h+v*(q+.22),2.15,Dark);b.rod(h,c,.98,Plate);const P m=h+out*2.9;b.rod(h,m,.09,r.frame);lampAt(m+P{0,.55,0},.45);}
        const P e=c-a,v=e.unit(),side=v.cross(out).unit();const double l=e.size();if(!main_){for(int g:{-1,1})b.rod(a+side*(g*.52),c+side*(g*.52),.27,r.frame);for(double q=16;q<l;q+=32)b.rod(a+v*q-side*.75,a+v*q+side*.75,.34,Plate);b.rod(a+v*.4,a+v*3.,.95,Plate);return;}
        for(int g=0;g<3;++g){const double w=2*pi*g/3;const P o=side*(.40*std::cos(w))+side.cross(v)*(.40*std::sin(w));b.rod(a+o,c+o,.44,Plate);}b.rod(a+v*.3,a+v*4.4,1.22,Copper);b.rod(a+v*4.4,a+v*5.2,1.05,r.frame);
        for(int i=0;24.*(i+1)+6<l;++i)turned(fitting(i<2?0:1),a+v*(6+24.*i),side,v,unsigned(i+j*31));for(double q=54;q<l-20;q+=72){const P m=a+v*q+out*1.5;b.rod(a+v*q,m,.05,r.frame);lampAt(m+P{0,.30,0},.26);}
    }
    // One balloon that carries what hangs at `load` (radius R there). Returns nothing: the ropes are bodies here.
    void lift(P load,double R,double up,double s,int kind){
        const auto turn=d.of(0,6);const auto seed=unsigned(d.next());const P c=load+P{0,up+(r.tall+190)*s,0};b.place(balloon[size_t(kind%3)],c,turn,s,s,s,seed);if(kind%4!=3){b.place(sign(kind%3,int(seed%4)),c,turn,s,s,s,1);}
        for(int j=0;j<12;++j){const P u=flat(2*pi*(j+.5)/12);if(shoes_){const P to=c+P{0,-(r.tall+183)*s,0};if(j%3==1)cable_(load+u*R,to+u*(108*s),u,true,j);else{const int w=j%3==0?j+1:j-1;const P n_=flat(2*pi*(w+.5)/12),from=load+n_*R;cable_(load+u*R,from+(to+n_*(108*s)-from)*headAt(w)-P{0,1.6,0},u,false,j);}}else b.rod(c+P{0,-(r.tall+183)*s,0}+u*(108*s),load+u*R,1.1,r.frame);if(shoes_){const P q=load+u*R;b.drum(q.x,q.z,load.y-1.,load.y-.3,2.1,2.1,r.wall);b.drum(q.x,q.z,load.y-.3,load.y+1.3,1.45,1.45,r.trim);b.ring(q.x,q.z,load.y+1.0,load.y+1.25,1.6,1.6,.3,r.frame);}}
    }
    bool shoes_=false;                                                           // a rope ends in an iron shoe on the deck 1 m below its load point
    int island_=0;                                                                // 8 m of deep earth with trees under its own glass house
    int island(){if(island_)return island_;const Aside aside(*this);b.box(-4.2,4.2,0,.6,-1.7,1.7,r.trim);b.bed(-4.,4.,.56,-1.5,1.5,1.,3.6,.6,.8);glassCase(-4.1,4.1,.6,-1.62,1.62,4.6);for(int e:{-1,1}){b.box(-1.6,1.6,.40,.48,e*2.2-.24,e*2.2+.24,Timber);for(double x:{-1.3,1.3})b.box(x-.05,x+.05,0,.40,e*2.2-.2,e*2.2+.2,r.frame);}return island_=addClear();}
    void middle_(P at,double R,double y,unsigned s0){                            // what stands in the middle of a head's round walk: glazed groves, stalls back to back, talk
        const double q=R+5.2;const int n=int(2*pi*q/13.5);bool played=false;for(int i=0;i<n;++i){const double a=2*pi*(i+.5)/n;const auto s=unsigned(d.next());const P o=flat(a),u=flat(a+pi/2),c=at+o*q+P{0,y,0};const int what=int((s0+unsigned(i)*2u)%5u);const unsigned g_=unsigned(i)*2654435761u^s0*40503u;if(what<4&&g_%4u)b.place(pileOf(g_>>5),c+u*(what<2?6.0:6.5)+o*(.5*double((g_>>9)%3u)-.5),a+.35*double((g_>>12)%5u)-.7,1,1,1,g_);
            if(what==4&&!played){played=true;b.drum(c.x,c.z,c.y,c.y+.22,1.15,1.15,Timber);b.ring(c.x,c.z,c.y+.02,c.y+.20,1.17,1.17,.02,r.trim);person(c+P{0,.22,0},a,1);b.drum((c+u*.62).x,(c+u*.62).z,c.y+.22,c.y+.74,.20,.24,Rust);b.ring((c+u*.62).x,(c+u*.62).z,c.y+.70,c.y+.76,.25,.25,.03,Wool);for(int m=0;m<11;++m){const double w=a+.62+m*.46,q=2.5+.5*double((s>>m)%3u);person(c+flat(w)*q,w+pi+.2*double((s>>(m+3))%3u)-.2,m%4==3?2:1);}for(int e:{-1,1})b.place(pileOf(g_>>(9+3*e)),c+u*(e*5.6),a+.2*e,1,1,1,g_+unsigned(e+1));continue;}
            if(what<2)b.place(island(),c,a,1,1,1,s);
            else if(what<4)for(int e:{-1,1}){const P m=c+u*(e*3.1);b.place(stallOf(s+unsigned(e+1)*10u),m,a+(e>0?pi:0.),1,1,1,s+unsigned(e));const P f=o*double(e);person(m-f*1.3+u*.3,a+(e>0?0.:pi),4);person(m+f*1.7,a+(e>0?pi:0.),1);if(s%3)person(m+f*1.9-u*1.1,a+(e>0?pi:0.)+.4,7);}
            else{person(c,a,2);person(c+o*1.0,a+pi,3);person(c+u*1.1+o*.4,a-pi/2+.2,1);person(c+u*5.,a+pi/2,0);if(s%3){b.place(cart,c-u*4.4,a+pi/2+.3*double(s%5)-.6,1,1,1,s);person(c-u*6.2+o*.5,a+pi/2,1);}}}
    }
    void rim_(P at,double R,double y,unsigned s0){                               // what stands along the rail of a head, between the ropes' shoes
        for(int j=0;j<12;++j){const double w=2*pi/12,L=(R+11.6)*w-4.6;const int n=std::max(1,int(L/5.));for(int i=0;i<n;++i){const double a=w*(j+1)+((i+.5)/n-.5)*L/(R+11.6);const auto s=unsigned(d.next());const int what=int((s0+unsigned(j)*5u+unsigned(i)*3u+s%3u)%7u);const P o=flat(a),u=flat(a+pi/2),c=at+o*(R+11.8)+P{0,y,0};
            if(what<3){b.place(stallOf(s),c,a,1,1,1,s);person(c+o*1.3+u*.4,a+pi,4);if(s%4)person(c-o*1.7-u*.4,a,1);if(s%5<2)person(c-o*1.9+u*.7,a+.3,7);}
            else if(what==3)b.place(planter(),c,a,.9,1,1,s);
            else if(what<6){const P m=c+o*1.4;slab(m+P{0,.46,0},{1.5,.22,.04},u,o,Timber);slab(m+o*.27+P{0,.80,0},{1.5,.16,.03},u,{0,1,0},Timber);for(double e:{-1.2,1.2})b.rod(m+u*e,m+u*e+P{0,.44,0},.05,r.frame);if(s%3)person(m-o*.9+u*.5,a+2.2,1);if(s%3==1){person(m-o*1.2-u*.6,a+pi/2,2);person(m-o*1.2+u*.35,a-pi/2,3);}}
            else{for(int e:{-1,1})b.rod(c+u*(e*2.6),c+u*(e*2.6)+P{0,2.6,0},.05,r.frame);b.rod(c-u*2.6+P{0,2.5,0},c+u*2.6+P{0,2.5,0},.015,Dark);const int cl[4]={Indigo,Wool,Rose,Saffron};for(int k=0;k<4;++k){const double h=.45+.12*((s>>k)%3);slab(c+u*(-1.9+1.25*k)+P{0,2.48-h,0},{.48,h,.012},u,{0,1,0},cl[(s+unsigned(k))%4]);}}}}
    }
    // The head of a tower, inside its ropes: what the quarter keeps on top. 0 winter garden under a glass dome, 1 an upper town, 2 cisterns, 3 a roofed market, 4 the winch house.
    void head_(P at,double R,int kind){
        const double y=7,E=R+15.4;const auto s0=unsigned(d.next());const auto t=d.of(0,6);b.drum(at.x,at.z,at.y+y-1,at.y+y,15,15,r.trim);
        b.ring(at.x,at.z,at.y+y+1.05,at.y+y+1.15,E,E,.1,r.frame);const int posts=int(2*pi*E/2.4);for(int i=0;i<posts;++i){const P u=flat(2*pi*i/posts)*(E-.05);b.rod(at+u+P{0,y,0},at+u+P{0,y+1.1,0},.04,r.frame);}
        b.ring(at.x,at.z,at.y+y-.05,at.y+y+.03,R+7.6,R+7.6,R+5.6,Pave);b.ring(at.x,at.z,at.y+y-.05,at.y+y+.03,R+10.4,R+10.4,2.8,Granite);b.ring(at.x,at.z,at.y+y-.05,at.y+y+.03,R+15,R+15,4.6,Timber);      // flags by the houses, hard stone where everybody walks, boards along the rail
        walk(at,R+.9,y);if(kind==1||kind==2||kind==4)walk(at,R-6.6,y);rim_(at,R,y,s0);middle_(at,R,y,s0);const int lamps=int(2*pi*R/13);for(int i=0;i<lamps;++i){const P u=flat(2*pi*(i+.5)/lamps);b.rod(at+u*(R+7.1)+P{0,y,0},at+u*(R+7.1)+P{0,y+4.2,0},.07,r.frame);lampAt(at+u*(R+7.1)+P{0,y+4.45,0},.24);}      // 2.7 m free up to the rope shoes at R+9.9; at R+7.8 the walk slowed to .7 m/s beside each post
        for(int i=0,m=int(2*pi*R/5);i<m;++i){const auto w=d.of(-.4,.4);const auto z=d.of(-1.1,1.);const bool on=d.odds(.72);const bool way=d.odds(.5);if(!on)continue;const double a=2*pi*(i+.5+w)/m;person(at+flat(a)*(R+2.6+.2*z)+P{0,y,0},a+(way?pi/2:-pi/2),0);}      // who strolls along the houses; nobody has his mark in the lane at R+8.85, it is only 2 m wide between lamp posts and rope shoes
        if(kind==0){const double Q=R*.90,h=Q*.62;b.ring(at.x,at.z,at.y+y,at.y+y+1.2,Q+.5,Q+.5,1.1,r.wall);b.place(domeGlass(Q,h),at+P{0,y+1.2,0},0,1,1,1,1u);
            // rings of deep beds that step up towards the middle, a path of 2.4 m between them, a gap for the ways in every eighth
            const int rings_=std::max(2,int((Q-13)/8.4));for(int k=0;k<rings_;++k){const double q=Q-7.6-8.4*k,up=.17*k;const int n=std::max(6,int(2*pi*q/6.6));b.ring(at.x,at.z,at.y+y-.05,at.y+y+up+.04,q+4.2,q+4.2,8.4,k%2?int(Pave):int(Granite));
                for(int i=0;i<n;++i){const double a=2*pi*(i+.5)/n;if(i%std::max(3,n/8)==0){person(at+flat(a)*(q+1.6)+P{0,y+up+.04,0},a,i%3);if(i%2)person(at+flat(a)*(q-1.5)+P{0,y+up+.04,0},a+2.2,1);continue;}
                    b.place(bedOpen(),at+flat(a)*q+P{0,y+up,0},a,2*pi*q/n/6.6,1,1,s0+unsigned(i)*7u+unsigned(k)*131u);}}
            for(int k=0;k<rings_;++k){const double q=Q-7.6-8.4*k-3.22,up=.17*k+.04;const int n=std::max(6,int(2*pi*q/12.));for(int i=0;i<n;++i){const P c=at+flat(2*pi*(i+.5*(k%2))/n)*q+P{0,y+up,0};b.rod(c,c+P{0,.80,0},.055,r.frame);lampAt(c+P{0,.95,0},.17);}}      // low path lamps, 12 m apart
            const double mid=Q-7.6-8.4*(rings_-1)-4.2,my=y+.17*(rings_-1)+.04;b.drum(at.x,at.z,at.y+y-.05,at.y+my,mid+.1,mid+.1,Pave);b.place(bedOpen(),at+P{0,my-.04,0},t,1,1,1,s0+99u);
            {const int m=std::max(4,int(2*pi*(mid-2.6)/5.2));for(int i=0;i<m;++i){const double a=2*pi*(i+.5)/m;const P c=at+flat(a)*(mid-2.6)+P{0,my,0};b.drum(c.x,c.z,c.y,c.y+.74,.07,.07,r.frame);b.drum(c.x,c.z,c.y+.74,c.y+.79,.55,.55,Timber);for(int e:{-1,1}){const P u=flat(a+pi/2)*(e*1.0);b.drum((c+u).x,(c+u).z,c.y,c.y+.45,.22,.22,Timber);if((i+e)%3)person(c+u*1.75,a+pi/2+(e>0?pi:0),1);}lampAt(c+P{0,.90,0},.10);}}
            for(int i=0;i<24;++i){const auto a=d.of(0,2*pi);const int k=i%rings_;const double q=Q-7.6-8.4*k+4.;person(at+flat(a)*q+P{0,y+.17*k+.04,0},a+(i%2?pi/2:-pi/2),0);}}
        else if(kind==1){tower(at+P{0,y,0},R*.80,7+int(s0%4),1);}
        else if(kind==2){for(int i=0;i<5;++i){const double a=t+2*pi*i/5,q=R*.52,g=R*(.21+.03*((s0>>i)%3)),h=16+7*((s0>>(2*i))%4);const P c=at+flat(a)*q;b.drum(c.x,c.z,c.y+y,c.y+y+h,g,g,i%2?int(Plate):r.wall);b.dome(c.x,c.z,c.y+y+h,c.y+y+h+g*.34,g,g*.34,.3,i%2?int(Copper):r.trim);for(int n=0;n<12;++n)for(int v=0;v<4;++v){const auto rib=[&](int z){const double w=pi/2*z/4;return c+flat(pi/6*n)*(g*std::cos(w)+.03)+P{0,y+h+g*.34*std::sin(w)+.03,0};};b.rod(rib(v),rib(v+1),.07,r.frame);}b.drum(c.x,c.z,c.y+y+h+g*.34-.1,c.y+y+h+g*.34+.5,.9,.9,r.frame);b.drum(c.x+g*.5,c.z,c.y+y+h+g*.26,c.y+y+h+g*.34+.9,.35,.35,Copper);for(double v=3;v<h;v+=4.2)b.ring(c.x,c.z,c.y+y+v,c.y+y+v+.35,g+.22,g+.22,.3,i%2?r.frame:r.trim);
                const P o=flat(a);for(int e:{-1,1})b.rod(c+o*(g+.5)+P{e*.25*o.z,y,-e*.25*o.x},c+o*(g+.5)+P{e*.25*o.z,y+h+1,-e*.25*o.x},.035,r.frame);for(double v=.4;v<h;v+=.4)b.rod(c+o*(g+.5)+P{-.25*o.z,y+v,.25*o.x},c+o*(g+.5)+P{.25*o.z,y+v,-.25*o.x},.02,r.frame);
                b.ring(c.x,c.z,c.y+y+h-.2,c.y+y+h,g+1.3,g+1.3,1.3,r.trim);b.ring(c.x,c.z,c.y+y+h+1,c.y+y+h+1.06,g+1.25,g+1.25,.06,r.frame);b.tube(c+P{0,y+h*.7,0},(c+at)*.5+P{0,y+h*.7+6,0},at+P{0,y+9,0},.6,Copper);}
            b.drum(at.x,at.z,at.y+y,at.y+y+12,R*.16,R*.16,r.wall);b.dome(at.x,at.z,at.y+y+12,at.y+y+12+R*.09,R*.16,R*.09,.3,Copper);}
        else if(kind==3){const double Q=R*.88;for(int k=0;k<2;++k){const double q=k?Q*.55:Q,h=k?17:9;const int n=int(2*pi*q/6.5);for(int i=0;i<n;++i){const P u=flat(2*pi*i/n)*q;b.rod(at+u+P{0,y,0},at+u+P{0,y+h,0},.32,k?int(Timber):r.trim);}b.ring(at.x,at.z,at.y+y+h-.1,at.y+y+h+.5,q+1.6,q+1.6,1.9,Timber);}
            b.place(domeGlass(Q*.57,Q*.26),at+P{0,y+17.4,0},t,1,1,1,3u);const int n=36;for(int i=0;i<n;++i){if(i%3==2)continue;const double a=2*pi*(i+.5)/n,l=std::hypot(Q*.45,7.6);const P u=flat(a),up=(u*(-Q*.45)+P{0,7.6,0}).unit();slab(at+u*(Q*.795)+P{0,y+13.1,0},{pi*Q*.80/n,l/2+.5,.012},{u.z,0,-u.x},up,i%9<3?int(Cloth):i%9<6?int(Wool):int(Saffron));}
            for(double q=Q*.25;q<Q-3;q+=6.8){const int m=int(2*pi*q/5.4);for(int i=0;i<m;++i){const double a=2*pi*i/m+q;const auto s=unsigned(d.next());if(s%6==0){if(s%4){const P m=at+flat(a)*q+P{0,y,0};b.place(cart,m,a+pi/2+.2*double(s%7)-.6,1,1,1,s);person(m+flat(a+pi/2)*1.5,a-pi/2,1);}continue;}b.place(stallOf(s),at+flat(a)*q+P{0,y,0},a+(s%2?pi:0.),1,1,1,s);if(s%3)person(at+flat(a)*(q+(s%2?1.7:-1.7))+P{0,y,0},a+(s%2?pi:0.),s%4==1?4:1);}}
            for(int i=0;i<18;++i){const P c=at+flat(2*pi*i/18)*(Q*.75)+P{0,y+6.4,0};b.rod(c,c+P{0,6,0},.03,Dark);lampAt(c,.3);}}
        else{b.flare(at.x,at.z,at.y+y,at.y+y+30,12,R*.7,R*.7,false,r.wall);b.ring(at.x,at.z,at.y+y+29,at.y+y+30,R*.7+3,R*.7+3,R*.7+3-2,r.trim);b.ring(at.x,at.z,at.y+y+31,at.y+y+31.1,R*.7+2.9,R*.7+2.9,.08,r.frame);
            for(int i=0;i<6;++i){const P u=flat(2*pi*i/6+t),v{u.z,0,-u.x},c=at+u*(R*.42)+P{0,y+35,0};b.rod(c-v*5.,c+v*5.,3.1,Timber);for(int e:{-1,1}){b.rod(c+v*(e*5.),c+v*(e*5.4),4.3,r.frame);b.rod(c+v*(e*5.2)+P{0,-5,0},c+v*(e*5.2)+P{0,1,0},.5,r.trim);}b.rod(c+P{0,3,0},at+u*(R*.10)+P{0,y+64,0},.12,Dark);lampAt(c+u*4.8+P{0,2,0},.3);}
            b.drum(at.x,at.z,at.y+y+30,at.y+y+62,3.2,3.2,r.trim);b.drum(at.x,at.z,at.y+y+62,at.y+y+66,R*.12,R*.12,Timber);b.dome(at.x,at.z,at.y+y+66,at.y+y+66+R*.07,R*.12,R*.07,.3,Copper);}
    }
    int domeGlass(double Q,double h){
        const Aside aside(*this);const int n=28,m=8;const auto at=[&](double i,int k){const double a=k*pi/2/(m+.35);return flat(2*pi*i/n)*(Q*std::cos(a))+P{0,h*std::sin(a),0};};
        for(int i=0;i<n;++i)for(int k=0;k<m;++k){const P a0=at(i,k),a1=at(i+1,k),b0=at(i,k+1),b1=at(i+1,k+1);b.rod(a0,b0,k%2||i%2?.09:.15,r.frame);b.rod(b0,b1,.09,r.frame);
            const P lo=(a0+a1)*.5,hi=(b0+b1)*.5,side=(a1-a0).unit(),up=(hi-lo).unit();const double l=(hi-lo).size(),w0=(a1-a0).size(),w1=(b1-b0).size();for(int s=0;s<3;++s)slab(lo+(hi-lo)*((s+.5)/3),{(w0+(w1-w0)*(s+.5)/3)/2,l/6,.02},side,up,Pane),clear();}
        const P top=at(0,m);b.ring(0,0,top.y-.3,top.y+.3,std::hypot(top.x,top.z)+.3,std::hypot(top.x,top.z)+.3,.5,r.trim);return addClear();
    }
    int bedOpen_=0;
int bedOpen(){if(bedOpen_)return bedOpen_;const Aside aside(*this);b.box(-3.1,3.1,0,.75,-3,3,r.wall);b.bed(-2.8,2.8,.71,-2.7,2.7,1.3,13,.75,.9,true);b.box(-2.2,-.4,.42,.5,3.05,3.45,Timber);for(double x:{-2.,-.6})b.box(x-.05,x+.05,0,.42,3.08,3.42,r.frame);return bedOpen_=add();}
    // The sun's way over the place, worked out once from the planet's turning (sun-path.py) and kept with the place: PERI_CITY_SUN=x,y,z;... in its settings. Nothing there: no rule.
    static std::vector<P> sunPath(){std::vector<P> v;const char* q=std::getenv("PERI_CITY_SUN");double x,y,z;int n;while(q&&std::sscanf(q,"%lf,%lf,%lf%n",&x,&y,&z,&n)==3){v.push_back({x,y,z});q+=n;if(*q!=';')break;++q;}return v;}
    // Share of a round place (middle m, radius R) that a balloon of size s round c keeps in the shade.
    double covered(P c,double s,P m,double R,P sun)const{const double a=r.bag*s,h=r.tall*s;int n=0;for(int i=0;i<9;++i){const P o=m+flat(2*pi*i/8)*(i<8?.7*R:0.)-c;const P p{o.x/a,o.y/h,o.z/a},w{sun.x/a,sun.y/h,sun.z/a};const double k=-p.dot(w)/w.dot(w);if(k>0&&(p+w*k).dot(p+w*k)<1)++n;}return n/9.;}
    static bool clearOf(const P& c,double s,const P& o,double z,double bag,double tall){const double f=std::hypot(c.x-o.x,c.z-o.z)/(1.04*bag*(s+z)+12),g=std::abs(c.y-o.y)/((tall+215)*(s+z)+12);return f*f+g*g>=1;}
    template<class Towers> double liftSize(const Towers& t,size_t i)const{double near_=1e9;for(size_t j=0;j<t.size();++j)if(j!=i)near_=std::min(near_,std::hypot(t[j].at.x-t[i].at.x,t[j].at.z-t[i].at.z));return std::min(std::clamp(.20+.0016*t[i].storeys,.26,.50),(near_-95)/(1.03*r.bag));}
    // Heights of all balloons together: every square may lose a tenth of its sun hours, no more. Each balloon in turn takes the lowest free height that costs least while the others stay, until nothing changes; 400 orders of taking turns, always the same ones; the best end counts, of equal ends the lowest.
    template<class Towers> std::vector<double> heightsBySun(const Towers& t,const std::vector<P>& path,std::vector<double>& hoursOut)const{
        const size_t n=t.size(),H=path.size();const int steps=56;std::vector<double> size(n);for(size_t i=0;i<n;++i)size[i]=liftSize(t,i);
        const auto up=[&](size_t i,int a){return 120.+27*double(i*7%11)+30.*a;};const auto mid=[&](size_t i,int a){return t[i].at+P{0,8+up(i,a)+(r.tall+190)*size[i],0};};
        std::vector<double> cov(n*size_t(steps)*n*H);const auto cell=[&](size_t i,int a){return (i*size_t(steps)+size_t(a))*n*H;};
        for(size_t i=0;i<n;++i)for(int a=0;a<steps;++a)for(size_t j=0;j<n;++j)for(size_t h=0;h<H;++h)cov[cell(i,a)+j*H+h]=covered(mid(i,a),size[i],t[j].at+P{0,8,0},t[j].R,path[h]);
        const auto excess=[&](const std::vector<double>& rest,const double* more,std::vector<double>* out){double sum=0;for(size_t j=0;j<n;++j){double hours=0;for(size_t h=0;h<H;++h)hours+=std::max(rest[j*H+h],more?more[j*H+h]:0.);hours/=double(H);if(out)(*out)[j]=hours;sum+=std::max(0.,hours-.10);}return sum;};
        std::vector<int> best(n,0);double least=1e18;long low=0;
        std::vector<size_t> order(n);for(size_t i=0;i<n;++i)order[i]=i;std::uint64_t draw=88172645463325252ull;
        for(int first=0;first<400;++first){std::vector<int> at(n,-1);double total=1e18;for(size_t i=n;i-->1;){draw^=draw<<13;draw^=draw>>7;draw^=draw<<17;std::swap(order[i],order[size_t(draw%(i+1))]);}
            for(int sweep=0;sweep<10;++sweep){bool moved=false;for(size_t m=0;m<n;++m){const size_t i=order[m];std::vector<double> rest(n*H,0);for(size_t j=0;j<n;++j)if(j!=i&&at[j]>=0)for(size_t q=0;q<n*H;++q)rest[q]=std::max(rest[q],cov[cell(j,at[j])+q]);
                    int take=-1;double cost=1e18;for(int a=0;a<steps;++a){bool ok=true;for(size_t j=0;j<n&&ok;++j)if(j!=i&&at[j]>=0)ok=clearOf(mid(i,a),size[i],mid(j,at[j]),size[j],r.bag,r.tall);if(!ok)continue;const double e=excess(rest,&cov[cell(i,a)],nullptr);if(e<cost-1e-9){cost=e;take=a;}if(cost<1e-9)break;}
                    if(take<0)take=std::max(0,at[i]);if(take!=at[i])moved=true;at[i]=take;}
                if(!moved)break;}
            std::vector<double> all(n*H,0);long sum=0;for(size_t i=0;i<n;++i){sum+=at[i];for(size_t q=0;q<n*H;++q)all[q]=std::max(all[q],cov[cell(i,at[i])+q]);}
            bool touch=false;for(size_t i=0;i<n;++i)for(size_t j=0;j<i;++j)touch|=!clearOf(mid(i,at[i]),size[i],mid(j,at[j]),size[j],r.bag,r.tall);if(touch)continue;
            std::vector<double> hours(n);total=excess(all,nullptr,&hours);if(total<least-.02||(total<least+.005&&sum<low)){least=total;low=sum;best=at;hoursOut=hours;}}
        std::vector<double> v(n);for(size_t i=0;i<n;++i){v[i]=up(i,best[i]);if(plan_())std::fprintf(stderr,"LIFT %d up %.0f size %.3f bag %.0f tall %.0f\n",int(i),v[i],size[i],r.bag*size[i],r.tall*size[i]);}return v;}
    int hang(){
        dressed_=true;whole();makeBalloons();for(int i=0;i<12;++i){const auto w=int(d.of(8,13.99));const auto n=int(d.of(3,9.99));{const In in(*this,i);Maker::homes.push_back(hungNew_(n,w));}}
        const int n=7+int(d.of(0,6.99));const double gap=d.of(430,560);const bool deep=d.odds(.5);struct T {P at;double R;int storeys;};std::vector<T> t;                 // towers on a loose six-sided grid, tallest near the middle or at the rim
        for(int ring_=0;int(t.size())<n;++ring_)for(int j=0;j<std::max(1,6*ring_)&&int(t.size())<n;++j){const double q=2*pi*j/std::max(1,6*ring_)+.4*ring_;const double R=ring_*gap;const auto dx=d.of(-60,60);const auto dz=d.of(-60,60);const auto dy=d.of(-120,120);const double f=deep?1-.28*ring_:.55+.28*ring_;const auto w=d.of(44,70);const auto k=d.of(.75,1.2);t.push_back({P{R*std::sin(q)+dx,dy,R*std::cos(q)+dz},w,int(150*std::max(.25,f)*k)});}
        if(std::getenv("PERI_MEGA_TOWERS"))for(size_t i=0;i<t.size();++i)std::fprintf(stderr,"TOWER %d top %.1f %.1f %.1f radius %.1f storeys %d head %d\n",int(i),t[i].at.x,t[i].at.y,t[i].at.z,t[i].R,t[i].storeys,int(i%5));
        const std::vector<P> path=sunPath();std::vector<double> shadeOf(t.size(),0),heights;if(!path.empty())heights=heightsBySun(t,path,shadeOf);
        const int land=landing_(150,6,110);const auto quarterOf=[](size_t i){return i==0?0:i%2==0?(i%4==2?5:2):(i%6==1?1:i%6==3?4:3);};
        for(size_t i=0;i<t.size();++i){const T& q=t[i];quarter_=quarterOf(i);const In in_(*this,quarter_);b.ring(q.at.x,q.at.z,q.at.y+.8,q.at.y+7,q.R+16,q.R+16,q.R+2,r.trim);b.ring(q.at.x,q.at.z,q.at.y+.72,q.at.y+.8,q.R+15.95,q.R+15.95,q.R+1.9,White);head_(q.at,q.R,int(i%5));waitRails_=true;
            {double best=-1,free1=0,free2=-1,keelTurn=0;for(int n_=0;n_<72;++n_){const double a=2*pi*n_/72;double f1=pi,f2=pi/2;for(size_t j=0;j<t.size();++j){if(j==i)continue;const P e=t[j].at-q.at;if(std::hypot(e.x,e.z)>gap*1.35)continue;const double w=std::atan2(e.x,e.z);f1=std::min(f1,std::abs(std::remainder(a-w,2*pi)));f2=std::min(f2,std::abs(std::remainder(a-w,pi)));}if(f1>best){best=f1;free1=a;}if(f2>free2){free2=f2;keelTurn=a;}}
            build_=i%5==1?1:i%5==3?3:i%5==4&&std::sin(free2)*(q.R*.60+30)>22?2:0;turn_=build_==2?keelTurn:free1;}      // the keel and the cut lie where no bridge arrives; a tower with neighbours on all sides stays a stack
            tower(q.at,q.R,q.storeys,-1);if(build_==2)for(int e:{0,1})risers_.push_back({q.at,turn_+e*pi,9.,-4.9*q.storeys,0.});if(plan_())std::fprintf(stderr,"BUILD tower %d kind %d turn %.2f\n",int(i),build_,turn_);build_=0;waitRails_=false;
            const double s=liftSize(t,i);double up=d.of(120,420);const auto free_=[&](double up_){const P c=q.at+P{0,8+up_+(r.tall+190)*s,0};for(const auto& o:sky_)if(!clearOf(c,s,o.first,o.second,r.bag,r.tall))return false;return true;};
            if(heights.empty()){while(!free_(up))up+=30;}else up=heights[i];      // no balloon touches another, nor the ropes of another tower
            sky_.push_back({q.at+P{0,8+up+(r.tall+190)*s,0},s});shoes_=true;lift(q.at+P{0,8,0},q.R+12,up,s,int(i));shoes_=false;
            const double foot=-4.*q.storeys-.8*(q.storeys/8)-30;b.loft(q.at.y+foot-60,q.at.y+foot+34,{q.at.x,q.at.z,5,5,2},{q.at.x,q.at.z,q.R*.42,q.R*.42,4},r.wall);if(i%2==0)landing_at(land,q.at+P{0,foot-40,0},150,6,110);else{b.rod(q.at+P{0,foot-150,0},q.at+P{0,foot-50,0},1.1,r.frame);lampAt(q.at+P{0,foot-152,0},2);}}
        if(plan_())for(size_t j=0;j<t.size();++j)std::fprintf(stderr,"SHADE %d head %d share of its sun hours under balloons %.2f\n",int(j),int(j%5),path.empty()?-1.:shadeOf[j]);
        for(size_t i=0;i<t.size();++i)for(size_t j=i+1;j<t.size();++j){const P e=t[j].at-t[i].at;const double l=std::hypot(e.x,e.z);if(l>gap*1.35)continue;const int deck=std::min(t[i].storeys,t[j].storeys);const int levels=1+int(d.of(0,1.99));for(int k=0;k<levels;++k){const double y=-4.*deck*(k?d.of(.45,.8):d.of(.06,.3));const In in_(*this,quarterOf(k%2?j:i));const P u=P{e.x,0,e.z}.unit();
            const auto level=[&](const T& o,double want){const Gallery* best=nullptr;for(const Gallery& g:galleries_)if(std::hypot(g.at.x-o.at.x,g.at.z-o.at.z)<1&&(!best||std::abs(g.at.y+g.y-want)<std::abs(best->at.y+best->y-want)))best=&g;return best;};      // a bridge runs from gallery to gallery
            const Gallery *ga=level(t[i],t[i].at.y+y),*gb=ga?level(t[j],ga->at.y+ga->y):nullptr;if(!ga||!gb)continue;const double ya=ga->at.y+ga->y-.03,yb=gb->at.y+gb->y-.03;if(std::abs(yb-ya)>.085*l)continue;
            const double aa=std::atan2(u.x,u.z);bool taken=false;for(const Gate& o:gates_)if((std::hypot(o.at.x-ga->at.x,o.at.z-ga->at.z)<1&&std::abs(o.y-ga->y)<1&&std::abs(std::remainder(o.a-aa,2*pi))<.9)||(std::hypot(o.at.x-gb->at.x,o.at.z-gb->at.z)<1&&std::abs(o.y-gb->y)<1&&std::abs(std::remainder(o.a-aa-pi,2*pi))<.9))taken=true;if(taken)continue;
            const P pa{t[i].at.x+u.x*(ga->Q+1.5),ya,t[i].at.z+u.z*(ga->Q+1.5)},pb{t[j].at.x-u.x*(gb->Q+1.5),yb,t[j].at.z-u.z*(gb->Q+1.5)};end_=6.5;bridgeTo(pa,pb);end_=0;gates_.push_back({t[i].at,ga->y,aa,half_});gates_.push_back({t[j].at,gb->y,aa+pi,half_});
            if(plan_())std::fprintf(stderr,"BRIDGE %.2f %.2f %.2f to %.2f %.2f %.2f half %.1f rows %.2f\n",pa.x,pa.y,pa.z,pb.x,pb.y,pb.z,half_,lane_);}}
        risers();rails();if(plan_())for(const Gallery& g:galleries_)std::fprintf(stderr,"GALLERY %.2f %.2f %.2f radius %.2f\n",g.at.x,g.at.y+g.y,g.at.z,g.Q);
        for(int i=0;i<3*n;++i){const auto q=d.of(0,2*pi);const auto R=d.of(.2,1.4)*gap*2;const auto y=d.of(-600,250);const auto s=d.of(0,2*pi);b.shuttle(polar(q,R,y),s);}
        return add();
    }
    int stack(){
        whole();makeBalloons();r.low=4;r.high=9;makeStreets(8,false);for(int i=0;i<6;++i){const auto w=int(d.of(8,13.99));const auto n=int(d.of(3,7.99));const In in(*this,i);Maker::homes.push_back(hungHouse(n,w));}
        const int n=5+int(d.of(0,3.99)),shape=int(d.of(0,3.99));const double big=d.of(560,820),step=d.of(150,215);double y=0;std::vector<std::pair<double,double>> ring_;                             // radius by level: 0 cone, 1 cup, 2 waist, 3 belly
        for(int j=0;j<n;++j){const double f=double(j)/(n-1),k=shape==0?1-.68*f:shape==1?.32+.68*f:shape==2?.40+.60*std::abs(2*f-1):.36+.64*std::sin(pi*(.12+.76*f));ring_.push_back({std::max(190.,big*k),y});y+=step*d.of(.9,1.1);}
        for(int j=0;j<n;++j){const auto [R,h]=ring_[size_t(j)];ringStreet(R,h);const int m=3+(j%2);for(int k=0;k<m;++k){const double q=2*pi*(k+.5*(j%2))/m+.3*j;const P u=flat(q);bridgeTo(u*30.+P{0,h,0},u*(R-22)+P{0,h,0});}
            if(j)for(int k=0;k<9;++k){const auto [R0,h0]=ring_[size_t(j-1)];const P u=flat(2*pi*k/9+.2),w=flat(2*pi*(k+(k%2?.35:-.35))/9+.2);b.rod(u*(R0+(R0>R?-14:14))+P{0,h0-2,0},w*(R+(R0>R?14:-14))+P{0,h-30,0},1.6,r.frame);}}      // slanted ties make the rings one body
        tower({0,-120,0},44,int((y+90)/4.1),1);b.loft(-330,-118,{0,0,8,8,3},{0,0,46,46,8},r.wall);const int land=landing_(190,8,130);landing_at(land,{0,-190,0},190,8,130);landing_at(land,{0,-300,0},190,8,130);
        const double top=ring_.back().second+70;const int crown=3+int(d.of(0,2.99));const double R1=ring_.back().first;for(int k=0;k<crown;++k){const double q=2*pi*k/crown;const double away=std::max(R1*.8,430.);lift(flat(q)*away+P{0,top,0},14,260,.42,k);for(int e:{-1,1})b.rod(flat(q)*away+P{0,top,0},flat(q+e*.35)*R1+P{0,top-68,0},1.4,r.frame);b.ring(flat(q).x*away,flat(q).z*away,top-3,top+1,17,17,6,r.trim);}
        for(int j=0;j<n-1;++j){const auto [R,h]=ring_[size_t(j)];if(R<R1+150&&j%2==0)continue;const int m=3;for(int k=0;k<m;++k){const double q=2*pi*(k+.5*(j%2))/m+.9;const P at=flat(q)*(R+330)+P{0,h+60,0};lift(at,14,120,.27,k+j);b.ring(at.x,at.z,at.y-3,at.y+1,17,17,6,r.trim);for(int e:{-1,1})b.rod(at,flat(q+e*.25)*(R+24)+P{0,h-2,0},1.3,r.frame);}}      // side balloons pull each wide ring up and out
        for(int i=0;i<18;++i){const auto q=d.of(0,2*pi);const auto R=d.of(.4,1.9)*big;const auto h=d.of(-200,y);const auto s=d.of(0,2*pi);b.shuttle(polar(q,R,h),s);}
        return add();
    }
    // A long envelope along x: lobes of cloth between hoops, nose and tail of metal, fins and strip sails.
    int cigar(double L,double R,int lobes){
        const Aside aside(*this);const int cl[5]={Wool,Ochre,Sage,Pale,Cloth},own=cl[int(d.of(0,4.99))],other=cl[int(d.of(0,4.99))];
        for(int i=0;i<lobes;++i){const double a=pi*i/lobes;Solid& s=b.put(Oval,{0,0,0},{L/2,R,R*2.3/lobes},i%4==1?other:i%7==3?int(Rose):own);s.u={1,0,0};s.v={0,std::cos(a),std::sin(a)};s.w=s.u.cross(s.v);}
        const auto hoop_=[&](double x,double q,double t,int m){Solid& s=b.put(Arch,{x,0,0},{q,q,t},m);s.u={0,0,1};s.v={0,1,0};s.w={-1,0,0};const double k=(q-2.2)/q,v[8]={0,0,k,k,0,0,1,1};std::copy(v,v+8,s.s);};
        for(int i=-5;i<=5;++i){const double x=L*.5*i/6;hoop_(x,R*std::sqrt(1-double(i)*i/36)+1.6,i%5?.8:3,i%5?r.frame:r.trim);}
        for(int e:{-1,1}){Solid& s=b.put(Oval,{e*L*.47,0,0},{L*.045,R*.30,R*.30},Copper);(void)s;}
        for(int k=0;k<4;++k){const double a=pi/2*k+pi/4;const P o{0,std::cos(a),std::sin(a)};Solid& s=b.put(Box,P{-L*.40,0,0}+o*(R*1.0),{L*.075,R*.55,1.1},k%2?int(Saffron):own);s.v=o;s.u=P{1,0,0};s.w=s.u.cross(s.v);b.rod(P{-L*.33,0,0}+o*(R*.5),P{-L*.33,0,0}+o*(R*1.5),1.2,r.frame);b.rod(P{-L*.47,0,0}+o*(R*.3),P{-L*.47,0,0}+o*(R*1.5),1.2,r.frame);lampAt(P{-L*.40,0,0}+o*(R*1.57),1.2);}
        return add();
    }
    int townShip(int v){                                                       // a town under its envelopes: 1 to 4 pieces of street long, bow along x
        const Aside aside(*this);const int n=1+v%4;const double L=n*chord;for(int i=0;i<n;++i){const auto s=unsigned(d.next());b.place(streets[size_t((v*3+i)%int(streets.size()))],{-L/2+chord*(i+.5),0,0},i%2?pi:0,1,1,1,s);b.copies.back().dress=100+(v*5+i*3)%20;}
        const double w=52;for(int e:{-1,1}){Solid& s=b.put(Oval,{e*L/2,-13,0},{e>0?w*.95:w*.5,14,w-4},r.wall);(void)s;b.ring(e*(L/2+(e>0?12:4)),0,1.,1.4,24,24,1.6,r.trim);}      // bow and stern
        for(int i=0;i<6;++i){const double x=-L/2+L*(i+.5)/6;lampAt({x,-9,w+1},.5);lampAt({x,-9,-w-1},.5);}
        b.rod({L/2+30,-10,0},{L/2+74,-4,0},1.6,r.trim);lampAt({L/2+76,-4,0},1.3);
        const double B=std::max(330.,L*1.35),R=B*(.16+.02*(v%2)),up=R+105;const int hulls=v%3==0?1:v%3==1?2:3,skin_=cigar(B,R,12);for(int k=0;k<hulls;++k){const double z=(k-(hulls-1)*.5)*R*2.12,yy=up+(hulls==3&&k==1?R*.8:0);b.place(skin_,{0,yy,z},0,1,1,1,unsigned(k));
            for(int i=0;i<7;++i){const double f=(i+.5)/7-.5;for(int e:{-1,1})b.rod({f*B*.8,yy-R*.75*std::sqrt(1-f*f*2.4),z+e*R*.4},{f*L*.96,0,e*(w-2)},.45,r.frame);}}
        if(hulls>1)for(int i=-2;i<=2;++i)b.rod({B*.16*i,up,-(hulls-1)*R*1.06},{B*.16*i,up,(hulls-1)*R*1.06},1.6,r.trim);
        // a mooring stage under the keel, for ships as long as the town
        b.box(-L*.3,L*.3,-78,-75,-7,7,r.trim);for(int i=-2;i<=2;++i)for(int e:{-1,1}){b.rod({L*.14*i,-75,e*6.},{L*.14*i,-38,e*18.},.9,r.wall);lampAt({L*.14*i,-73.6,e*6.6},.5);}for(int e:{-1,1})b.rod({-L*.3,-73.9,e*6.8},{L*.3,-73.9,e*6.8},.06,r.frame);
        return add();
    }
    int fleet(){
        whole();r.low=3;r.high=7;makeStreets(8,false);const int kinds=6;std::vector<int> ship_;for(int v=0;v<kinds;++v)ship_.push_back(townShip(v));
        const int n=22+int(d.of(0,16.99)),order=int(d.of(0,2.99));const double gap=d.of(760,980),wind=0;struct S {P at;double s;};std::vector<S> all;                          // 0 wedge, 1 column in lanes, 2 loose shoal
        for(int i=0;i<n;++i){P p;double s=1;if(i==0)s=2;else if(order==0){const int k=(i+1)/2,e=i%2?1:-1;p={-k*gap*.72,k*gap*.10*(k%3-1),e*k*gap*.62};if(k%3==0)p.z*=.55;}else if(order==1){const int lane=i%3-1;p={-double(i/3+1)*gap*1.05+lane*gap*.3,lane*gap*.22,lane*gap*.8};}
            else{int tries=0;bool ok;do{const auto a=d.of(0,2*pi);const auto q=std::sqrt(d.of(.02,1));const auto h=d.of(-1,1);p={q*std::cos(a)*gap*3.4,h*gap*.55,q*std::sin(a)*gap*2.5};ok=true;for(const S& o:all){const P e=o.at-p;if(std::hypot(e.x,e.y*1.3,e.z)<gap*.8*(.5+.5*o.s))ok=false;}}while(!ok&&++tries<90);if(!ok)continue;}
            const auto jx=d.of(-70,70);const auto jy=d.of(-60,60);const auto jz=d.of(-70,70);p=p+P{jx,jy,jz};all.push_back({p,s});}
        for(size_t i=0;i<all.size();++i){const double s=i?d.of(.8,1.15):1;const int v=i?int(d.of(0,kinds-.01)):3;const auto turn=wind+d.of(-.06,.06);const auto seed=unsigned(d.next());b.place(ship_[size_t(v)],all[i].at,turn,s,s,s,seed);berth("keel stage",all[i].at+P{0,-88*s,0},{1,0,0},100*(1+v%4)*s);}
        for(size_t i=1;i<all.size();++i)if(d.odds(.5)){size_t near_=0;double best=1e9;for(size_t j=0;j<i;++j){const double l=(all[j].at-all[i].at).size();if(l<best){best=l;near_=j;}}if(best<gap*1.4){const P a=all[i].at+P{0,-14,0},c=all[near_].at+P{0,-14,0};b.tube(a,(a+c)*.5-P{0,best*.16,0},c,.6,Timber);}}      // hawsers between friends
        const int kite=glider(1);for(int i=0;i<60;++i){const auto& o=all[size_t(d.of(0,double(all.size())-.01))];const P draw{o.at.x+d.of(-300,300),o.at.y+d.of(-90,240),o.at.z+d.of(-260,260)};const auto t=d.of(0,6);b.place(kite,draw,t,1,1,1,unsigned(i));}
        for(int i=0;i<30;++i){const auto& o=all[size_t(d.of(0,double(all.size())-.01))];const P draw{o.at.x+d.of(-500,500),o.at.y+d.of(-150,150),o.at.z+d.of(-400,400)};const auto t=d.of(-.4,.4);b.shuttle(draw,t);}
        return add();
    }
    // ================= in orbit
    int panel(double L,double W,bool cold){                                       // y along the arm, x across: cells that turn sunlight into current, or plates that give off heat
        const Aside aside(*this);truss({0,0,0},{0,L,0},5,.5,r.trim);const int n=int(L/26),m=std::max(2,int(W/22));for(int i=0;i<n;++i)for(int e:{-1,1})for(int k=0;k<m;++k){const double x=e*(6+(W-6)*(k+.5)/m),y=L*(i+.5)/n;b.box(x-(W-6)/m*.47,x+(W-6)/m*.47,y-L/n*.46,y+L/n*.46,-.12,.12,cold?int(White):(i+k)%9==4?int(Hull):int(Indigo));}
        for(int i=0;i<=n;++i)b.rod({-W,L*i/n,-.5},{W,L*i/n,-.5},cold?.5:.3,cold?int(Copper):r.frame);for(int e:{-1,1})b.rod({e*W,0,-.4},{e*W,L,-.4},.35,r.frame);lampAt({0,L+2,0},1.2);return add();
    }
    int globe(double R){                                                        // a round house: storeys of windows from pole to pole, a walk at the waist, glass caps
        const Aside aside(*this);const int half=int(R*.88/4);for(int j=-half;j<half;++j){const double y=4.*j,q=std::sqrt(std::max(100.,R*R-(y+2)*(y+2)));const double g=std::max(12.,std::round(q/3)*3);const auto s=unsigned(d.next());b.place(round(g),{0,y,0},.11*j,1,1,1,s);b.copies.back().dress=100+(j+half)/5%20;if((j+half)%5==0)b.ring(0,0,y-.4,y+.4,g+3,g+3,5,r.trim);}
        b.ring(0,0,-5,5,R+9,R+9,11,r.trim);b.ring(0,0,5,6.1,R+8.8,R+8.8,.15,r.frame);for(int j=0;j<24;++j)lampAt(flat(2*pi*j/24)*(R+8)+P{0,8,0},.6);const double cap=std::sqrt(R*R-16.*half*half);for(int e:{-1,1}){Solid& s=b.put(Oval,{0,e*4.*half,0},{cap,R-4.*half,cap},Pane);(void)s;for(int j=0;j<8;++j){const P u=flat(pi*j/4);b.tube(u*cap+P{0,e*4.*half,0},u*(cap*.7)+P{0,e*(R+3),0},P{0,e*(R+1.5),0},.6,r.trim);}}
        return add();
    }
    void wheelAt(P at,double R,double phase,int spokes){                       // a street bent to a wheel round y: people walk on its inside
        const int n=std::max(6,int(std::lround(2*pi*R/chord)));const double s=2*(R+26)*std::tan(pi/n)/chord;for(int i=0;i<n;++i){const double q=2*pi*(i+.5)/n+phase;const P out=flat(q);const auto seed=unsigned(d.next());const int v=int(d.of(0,double(streets.size())-.01));Copy c;c.part=streets[size_t(v)];c.at=at+out*R;c.v=out*-1.;c.w={0,1,0};c.u=c.v.cross(c.w)*s;c.seed=seed;c.dress=100+int(seed%20);b.copies.push_back(c);}
        for(int k=0;k<spokes;++k){const P u=flat(2*pi*k/spokes+phase);b.rod(at+u*24,at+u*(R+4),7,r.wall);for(int e:{-1,1}){b.rod(at+u*30+P{0,e*60.,0},at+u*(R-10)+P{0,e*30.,0},1.1,r.frame);}for(double q=60;q<R-90;q+=64)b.ring(at.x+u.x*q,at.z+u.z*q,at.y-8.4,at.y+8.4,8.4,8.4,1.4,Pane);}
        b.ring(at.x,at.z,at.y-2,at.y+2,R+58,R+58,5,r.trim);
    }
    int axle(){
        whole();r.low=3;r.high=6;makeStreets(6,true);const int n=3+int(d.of(0,4.99)),shape=int(d.of(0,2.99));const double big=d.of(420,760);double y=0;const int ball=globe(75),sun=panel(520,130,false),cold=panel(300,70,true),land=landing_(170,6,190);
        landing_at(land,{0,-60,0},170,6,190);lampAt({0,-118,0},3);
        for(int i=0;i<n;++i){const double f=n>1?double(i)/(n-1):0,k=shape==0?.45+.55*f:shape==1?1-.5*std::abs(2*f-1):i%2?.55:1;const double R=big*k;y+=170+d.of(0,60);wheelAt({0,y,0},R,d.of(0,1),3+i%3);y+=150;
            const int what=int(d.of(0,2.99));const auto turn=d.of(0,pi);if(what==0){const int arms=2+i%2;for(int j=0;j<arms;++j){const P u=flat(turn+2*pi*j/arms);turned(sun,P{0,y+90,0}+u*24.,{0,1,0},u,unsigned(j));}y+=260;}else if(what==1){b.place(ball,{0,y+90,0},turn);y+=180;}else{for(int j=0;j<4;++j){const P u=flat(turn+pi/2*j);turned(cold,P{0,y+70,0}+u*22.,{0,1,0},u,unsigned(j));}y+=150;}}
        landing_at(land,{0,y+120,0},170,6,190);y+=170;b.drum(0,0,-20,y,13,13,r.wall);truss({0,-20,0},{0,y,0},44,1.6,r.trim);for(double q=0;q<y;q+=96)b.place(round(18),{0,q,0},0,1,1,1,unsigned(q));tower({0,y,0},40,18,1);
        return add();
    }
    int braid(){
        whole();r.low=3;r.high=6;makeStreets(8,true);const double R=d.of(3000,5200);const int strands=2+int(d.of(0,2.49)),turns=5+int(d.of(0,8.99));const double a=d.of(230,360);const int n=int(2*pi*R/chord*1.04);
        const auto at=[&](double q,int k){const double w=turns*q+2*pi*k/strands;return flat(q)*(R+a*std::cos(w))+P{0,a*std::sin(w),0};};const auto mid=[&](double q){return flat(q)*R;};
        for(int k=0;k<strands;++k)for(int i=0;i<n;++i){const double q0=2*pi*i/n,q1=2*pi*(i+1)/n,q=(q0+q1)/2;const P p0=at(q0,k),p1=at(q1,k),m=(p0+p1)*.5;const auto seed=unsigned(d.next());const int v=int(d.of(0,double(streets.size())-.01));if(d.odds(.05)){truss(p0,p1,40,1.6,r.trim);continue;}      // here and there an open frame: not built yet, or let go
                turned(streets[size_t(v)],m,p1-p0,mid(q)-m,seed,100+int(seed%20));Copy& c=b.copies.back();c.u=c.u*((p1-p0).size()/chord*1.03);}
        const int land=landing_(170,6,190),ball=globe(63);const int ties=turns*strands*2;for(int i=0;i<ties;++i){const double q=2*pi*(i+.5)/ties;const P c=mid(q);for(int k=0;k<strands;++k){const P e=at(q,k);b.rod(c,e+(c-e).unit()*20,5,r.wall);b.rod(c+P{0,30,0},e+(c-e).unit()*14,.9,r.frame);}
            if(i%3==0){b.place(ball,c,q);}else b.ring(c.x,c.z,c.y-9,c.y+9,26,26,8,r.trim);}
        for(int i=0;i<6;++i){const double q=2*pi*i/6+.13;const P u=flat(q),c=mid(q);for(int e:{-1,1}){const P s=c+P{0,e*(a+330),0};b.rod(c,s,5,r.wall);landing_at(land,s,170,6,190);}(void)u;}      // harbours stand clear of the strands
        return add();
    }
    int lattice(){
        whole();r.low=3;r.high=7;const double gap=d.of(330,430);const int size_=6+int(d.of(0,3.99)),shape=int(d.of(0,2.99));const int ballA=globe(63),ballB=globe(90),sun=panel(360,110,false),land=landing_(150,6,190);
        const auto pod=[&](int storeys,double R){const Aside aside(*this);tower({0,-2.*storeys,0},R,storeys,1);b.drum(0,0,-2.*storeys-14,-2.*storeys,R*.6,R*.6,r.wall);b.drum(0,0,2.*storeys,2.*storeys+18,R*.5,R*.5,r.wall);return add();};const int podA=pod(34,40),podB=pod(22,58),podC=pod(44,28);
        const auto inside=[&](int i,int j,int k){const double x=i-(size_-1)*.5,y=j-(size_-1)*.5,z=k-(size_-1)*.5,h=size_*.5;return shape==0?x*x+y*y+z*z<h*h*.95:shape==1?std::abs(x)+std::abs(y)+std::abs(z)<h*1.35:std::hypot(x,z)<h*(.35+.6*(y+h)/(2*h));};
        std::map<int,int> node;const auto key=[&](int i,int j,int k){return (i*32+j)*32+k;};const auto at=[&](int i,int j,int k){return P{(i-(size_-1)*.5)*gap,(j-(size_-1)*.5)*gap,(k-(size_-1)*.5)*gap};};
        for(int i=0;i<size_;++i)for(int j=0;j<size_;++j)for(int k=0;k<size_;++k)if(inside(i,j,k)){const auto q=d.of(0,1);const auto s=unsigned(d.next());node[key(i,j,k)]=1;const P p=at(i,j,k);const int axis=int(s%3);const P y=axis==0?P{1,0,0}:axis==1?P{0,1,0}:P{0,0,1},x=axis==1?P{1,0,0}:P{0,1,0};
            if(q<.20)turned(ballA,p,x,y,s);else if(q<.30)turned(ballB,p,x,y,s);else if(q<.72)turned(q<.45?podA:q<.6?podB:podC,p,x,y,s);else{b.box(p.x-9,p.x+9,p.y-9,p.y+9,p.z-9,p.z+9,r.trim);}}
        const int dir[3][3]={{1,0,0},{0,1,0},{0,0,1}};for(const auto& kv:node){const int i=kv.first/1024,j=kv.first/32%32,k=kv.first%32;for(const auto& e:dir)if(node.count(key(i+e[0],j+e[1],k+e[2])))truss(at(i,j,k),at(i+e[0],j+e[1],k+e[2]),16,1.0,r.trim);
            for(const auto& e:dir)for(int g:{-1,1}){if(node.count(key(i+g*e[0]>=0?i+g*e[0]:31,j+g*e[1]>=0?j+g*e[1]:31,k+g*e[2]>=0?k+g*e[2]:31)))continue;const P u{double(g*e[0]),double(g*e[1]),double(g*e[2])},p=at(i,j,k);const auto q=d.of(0,1);const auto s=unsigned(d.next());if(q<.13){truss(p,p+u*120,16,1.,r.trim);turned(sun,p+u*120,std::abs(u.y)>.5?P{1,0,0}:P{0,1,0},u,s);}else if(q<.20){truss(p,p+u*210,16,1.,r.trim);const P c=p+u*230;turned(land,c,std::abs(u.y)>.5?P{1,0,0}:P{0,1,0},u,s);berth("frame landing",c+u*110,u,190);}}}      // outer faces: collectors and landings
        return add();
    }
    int beads(){
        whole();r.low=3;r.high=6;makeStreets(5,true);const double L=d.of(9000,15000);const int n=9+int(d.of(0,8.99));std::vector<int> ball;for(double R:{60.,90.,132.,186.})ball.push_back(globe(R));const int sun=panel(520,130,false),land=landing_(190,8,190);
        for(int k=0;k<6;++k){const P u=flat(pi*k/3)*20.;b.rod(u+P{0,-L/2,0},u+P{0,L/2,0},1.5,Dark);}for(double y=-L/2;y<=L/2;y+=120)b.ring(0,0,y-1.2,y+1.2,23,23,5,r.trim);b.drum(0,0,-L/2,L/2,4,4,Pane);
        double y=-L/2+300;for(int i=0;i<n;++i){const double f=double(i)/(n-1),want=std::exp(-std::pow((f-.5)/.24,2));const int v=std::clamp(int(want*3.2+d.of(-.6,.9)),0,3);const auto s=unsigned(d.next());b.place(ball[size_t(v)],{0,y,0},.7*i,1,1,1,s);const double R[4]={60,90,132,186};
            if(i%4==1)wheelAt({0,y,0},R[v]+d.of(210,330),.3*i,5);if(i%3==2){for(int j=0;j<3;++j){const P u=flat(2*pi*j/3+.5*i);turned(sun,P{0,y+R[v]+110,0}+u*22.,{0,1,0},u,unsigned(j));}}if(i%4==3)landing_at(land,{0,y-R[v]-70,0},190,8,190);y+=(L-600)/(n-1);}
        for(int e:{-1,1}){const P c{0,e*L/2,0};Solid& s=b.put(Oval,c+P{0,e*95.,0},{120,100,110},Quarry);(void)s;b.ring(0,0,c.y+e*60-3,c.y+e*60+3,128,128,10,r.trim);for(int j=0;j<6;++j){const P u=flat(pi*j/3);b.tube(u*20+c,u*90+c+P{0,e*4.,0},u*124+c+P{0,e*60.,0},2,r.trim);}}      // boulders at both ends keep the line taut
        landing_at(land,{0,-L/2+90,0},190,8,190);landing_at(land,{0,L/2-120,0},190,8,190);return add();
    }
    // A giant under construction, y along its keel, stern at 0. Three plans of hull; done: how far the skin has come.
    static double hullOf(int plan,double t){const double e=std::sqrt(std::max(0.,1-(t-.62)*(t-.62)/(.385*.385)));if(plan==0)return t<.10?70+20*std::sin(t/.10*pi/2):t<.62?90+26*std::sin((t-.10)/.52*pi):90*e;if(plan==1)return t<.06?96:t<.9?104+18*(std::fmod(t*5,1.)<.5):104*std::sqrt(std::max(0.,1-(t-.9)*(t-.9)/.0101));return t<.3?60+90*t/.3:t<.45?150:t<.55?150-80*(t-.45)/.10:t<.62?70:70*e;}
    int giant(int plan,double L,double done_){
        const Aside aside(*this);b.box(-5,5,0,L*.985,-5,5,Hull);const double step=20;const int n=48;
        for(double y=8;y<L*.96;y+=step){const double R=hullOf(plan,y/L);if(R<9)break;const auto w=d.of(.3,.8);b.ring(0,0,y-1.1,y+1.1,R-1.4,R-1.4,3.4,Hull);for(int j=0;j<6;++j){const P u=flat(pi/3*j+.4);b.rod(u*4+P{0,y,0},u*(R-3)+P{0,y,0},.9,Hull);}if(y/L<done_-.02?int(y/step)%2==0:y/L<done_+.25)b.ring(0,0,y-.6,y+.6,R-4,R-4,(R-4)*(y/L<done_-.02?.96:w),Slab);
            if(y/L>done_-.05&&y/L<done_+.25)for(int j=0;j<4;++j){const auto q=d.of(0,2*pi);lampAt(flat(q)*(R*.6)+P{0,y+3,0},.7);}}
        for(int j=0;j<n;++j){const double q=2*pi*j/n;P last;bool any=false;for(double y=0;y<L*std::min(.97,done_+.32);y+=step){const double R=hullOf(plan,y/L);if(R<6)break;const P p=flat(q)*(R-.9)+P{0,y,0};if(any&&y/L>done_-.12&&j%2==0)b.rod(last,p,.5,r.trim);last=p;any=true;}}      // stringers before the skin
        for(double y=0;y<L*.98;y+=step)for(int i=0;i<n;++i){const double t=(y+step/2)/L,edge=done_+.06*std::sin(5.*i*2*pi/n)+.04*std::sin(2.*i*2*pi/n+plan);const bool cap=t>.93;const auto z=d.of(0,1);const auto z1=d.of(0,1);const auto o=d.of(.02,.28);if(!cap&&t>edge+.08*z)continue;const double q=2*pi*(i+.5*(int(y/step)%2))/n,R0=hullOf(plan,y/L),R1=hullOf(plan,std::min(1.,(y+step)/L)),R=(R0+R1)/2;if(R<5||z1<.012)continue;
            const P out=flat(q),along{out.z,0,-out.x},up=(out*(R1-R0)+P{0,step,0}).unit();const double half=std::hypot(step/2,(R1-R0)/2);slab(out*(R+o)+P{0,y+step/2,0},{pi*R/n*1.0-.08,half-.08,.4},along,up,t>edge-.05&&!cap?(z1<.9?int(Sage):int(Rust)):z1<.93?r.skin:int(Plate));if(z1>.95&&t<edge-.05)slab(out*(R+.35)+P{0,y+step/2,0},{2.2,1.2,.45},along,up,Pane);}
        for(int j=0;j<(plan==1?7:4);++j){const P c=j?flat(2*pi*j/(plan==1?6:3))*46.:P{};b.flare(c.x,c.z,-84,0,14,17,17,false,Dark);b.ring(c.x,c.z,-88,-80,22,22,6,Bronze);b.rod(c+P{0,-84,0},c+P{0,10,0},11,Hull);}
        // staging at the growing edge
        const double Y=done_*L;for(int row=-3;row<=5;++row){const double y=Y+row*9;const double R=hullOf(plan,std::clamp(y/L,0.,.92))+5;b.ring(0,0,y-.2,y+.2,R+2,R+2,2,Timber);b.ring(0,0,y+1.3,y+1.4,R+2,R+2,.12,r.frame);if(row%2==0)for(int j=0;j<20;++j)lampAt(flat(2*pi*j/20)*(R+2)+P{0,y+2.6,0},.45);}for(int j=0;j<40;++j){const P u=flat(2*pi*j/40);b.rod(u*(hullOf(plan,std::clamp(Y/L-.02,0.,.92))+7)+P{0,Y-27,0},u*(hullOf(plan,std::clamp(Y/L+.03,0.,.92))+7)+P{0,Y+46,0},.18,r.frame);}
        return add();
    }
    int slips(){
        whole();r.low=3;r.high=6;makeStreets(5,true);const int n=3+int(d.of(0,3.49));const double off=std::max(620.,250/std::sin(pi/n));const int rib=hoopHouse(1),bare=hoopHouse(2),man=landing_(210,8,190),sun=panel(520,130,false),ball=globe(90);
        double most=0;for(int i=0;i<n;++i){const int plan=(i+int(r.docks))%3;const double L=d.of(1500,2600),done_=std::clamp((i+.6)/n*.8+d.of(-.1,.1),.12,.86);const int g=giant(plan,L,done_);const double q=2*pi*i/n;const P c=flat(q)*off;const double y0=-L*.5;most=std::max(most,L);b.place(g,c+P{0,y0,0},q,1,1,1,unsigned(i));
            const int ribs=int(L/230);for(int k=0;k<=ribs;++k){const double y=y0+L*(k+.3)/(ribs+.6),t=(y-y0)/L;const auto s=unsigned(d.next());const double z=1.12;b.place(t>done_+.22?bare:rib,c+P{0,y,0},q,z,1.4,z,s);b.copies.back().dress=100+int(s%20);const double R=hullOf(plan,std::clamp(t,0.,.95));
                for(int j=0;j<6;++j){const P u=flat(q+pi/3*j+.5);b.rod(c+u*(R+1.5)+P{0,y,0},c+u*176+P{0,y,0},2.4,r.trim);b.put(Oval,c+u*(R+1.8)+P{0,y,0},{5,5,5},Copper);}}      // jaws
            for(int j=0;j<4;++j){const P u=flat(q+pi/2*j+pi/4)*212.;truss(c+u+P{0,y0-60,0},c+u+P{0,-y0+60,0},22,1.4,r.trim);}for(int e:{-1,1})truss(flat(q)*60+P{0,e*L*.28,0},flat(q)*(off-200)+P{0,e*L*.28,0},24,1.5,r.trim);
            for(int k=0;k<4;++k){const auto w=d.of(0,2*pi);const auto h=d.of(-.4,.4);const P u=flat(w);const P at=c+u*292+P{0,h*L,0};for(int j=0;j<9;++j){const auto t0=d.of(-.15,.15);slab(at+u*(j*3.),{16,10,.5},(P{u.z,0,-u.x}+P{0,t0,0}),{0,1,0},j%3?int(Sage):int(Plate));}for(int e:{-1,1})b.rod(at+P{0,e*8.,0},c+u*212+P{0,h*L+e*30.,0},.5,r.frame);}      // plates that wait
            berth("slip",c+P{0,-y0+500,0},{0,1,0},L);}
        const double H=most*.5;b.drum(0,0,-H,H,24,24,r.wall);truss({0,-H,0},{0,H,0},70,2.2,r.trim);tower({0,-150,0},56,74,1);wheelAt({0,H*.55,0},330,0,4);wheelAt({0,-H*.55,0},330,.4,4);b.place(ball,{0,H+80,0},0);landing_at(man,{0,-H-90,0},210,8,190);landing_at(man,{0,H+240,0},210,8,190);b.drum(0,0,H+160,H+240,12,12,r.wall);b.drum(0,0,-H-90,-H,12,12,r.wall);for(int j=0;j<4;++j){const P u=flat(pi/2*j+.3);turned(sun,P{0,-H*.86,0}+u*40.,{0,1,0},u,unsigned(j));}
        for(int i=0;i<16;++i){const auto q=d.of(0,2*pi);const auto R=d.of(300,off+500);const auto y=d.of(-H,H);const auto t=d.of(0,6);b.shuttle(polar(q,R,y),t);}
        return add();
    }
};
// Materials by culture, drawn from the seed: the same five hands build in the air and in orbit.
inline Record megaRecord(unsigned n){
    Record q;Dice d(n*6151ull+17);const int hand=int(d.of(0,4.99));const int wall[5]={White,Pale,Ochre,Brick,Ashlar},trim[5]={Hull,Copper,Bronze,Sage,Rust},skin_[5]={Hull,Pale,Plate,Hull,White};q.wall=wall[hand];q.trim=trim[hand];q.skin=skin_[hand];q.frame=hand==1?int(Bronze):int(Dark);q.gores=12+4*int(d.of(0,2.99));q.docks=int(n%3);return q;
}
}
namespace civ {
inline bool isMega(const std::string& name){return !name.compare(0,5,"mega-");}
inline std::vector<Copy> megaPieces(HouseKit& kit,const std::string& name,P at,double spin,double size,unsigned seed){
    const size_t cut=name.rfind('-');const std::string family=name.substr(5,cut>5?cut-5:std::string::npos);const unsigned n=cut>5?unsigned(std::atoi(name.c_str()+cut+1)):1u;
    static thread_local std::unique_ptr<sky::Mega> m;m=std::make_unique<sky::Mega>(kit,sky::megaRecord(n),n*31u+seed);m->dressed_=true;
    const int whole=family=="hang"?m->hang():family=="stack"?m->stack():family=="fleet"?m->fleet():family=="axle"?m->axle():family=="braid"?m->braid():family=="lattice"?m->lattice():family=="beads"?m->beads():family=="slips"?m->slips():-1;
    if(whole<0){std::fprintf(stderr,"MEGA unknown family %s\n",name.c_str());return {};}
    if(std::getenv("PERI_MEGA_BERTHS"))for(const auto& q:m->berths)std::printf("BERTH %s | %s | %.1f %.1f %.1f | %.3f %.3f %.3f | %.0f\n",name.c_str(),q.what,q.at.x,q.at.y,q.at.z,q.out.x,q.out.y,q.out.z,q.ship);
    Build b;b.place(whole,at,spin,size,size,size,seed);return std::move(b.copies);
}
}
