#pragma once
// A HOUSE ON THE MOON, under the glass vault. Frame of the lot: front -z, x right, y = 0 the street; W x D of the lot, S storeys of 3.9 m.
// What follows from what:
//   gravity 2.7       storeys of 3.9 m, thirteen steps of 30 cm; posts a hand thick; the upper house stands out over the lane, galleries hang from rods
//   no rain, no wind  flat roofs that are gardens, no gutter, no pipe, no eaves, no chimney; cloth is hung without fear of storms
//   air is precious   the street door is a pressure door that a family can shut by itself; few and thick panes, round corners
//   sun always north  a front with sun gets awnings and deep reveals; a front that looks south gets light from mirrors on its own roof edge
//   what lies about   sintered dust, cast basalt, glass and metal; timber only where a hand touches it
// Causes come as one row of the moon's list: x z street spin wide deep storeys epoch seed g0 g1 g2 g3 row wall lane.
#include "climate.hpp"
namespace civ::styles {
struct Moonlot {double wide=10,deep=10,lane=0,g[4]={0,0,0,0};int storeys=3,epoch=3;unsigned seed=1;bool lit=false;};      // lit: its block keeps lamps on the house fronts
struct Moonhouse {
    static constexpr double Floor=3.9;
    HouseKit& kit;Moonlot l;Build b;Dice d;double X,Z,H;bool sunless;int wall,trim;
    Moonhouse(HouseKit& k,const Moonlot& q):kit(k),l(q),d(uint64_t(q.seed)*2654435761u+17),X(q.wide/2),Z(q.deep/2),H(q.storeys*Floor),sunless(q.lane>110&&q.lane<250),wall(q.epoch<=2?Cast:Sinter),trim(q.epoch<=2?Sinter:Cast){}
    // Wall bays 3 x 3.9 m, front z = 0, .62 thick. 0 a tall window, 1 a wide one, 2 a loggia, 3 closed, 4 a workshop with a wide pane
    int bay(int m,int t,int v){
        static std::map<std::array<long,4>,int> made;int& k=made[{long(reinterpret_cast<std::intptr_t>(&kit)),m,t,v}];if(k)return k-1;Build w;const double top=Floor;
        if(v==5){const double r=.46,y=1.75;w.box(-1.5,-r,0,top,0,.62,m);w.box(r,1.5,0,top,0,.62,m);w.box(-r,r,0,y-r,0,.62,m);w.box(-r,r,y+r,top,0,.62,m);      // to the outside: a small round light, deep in the wall
            for(int e:{-1,1})for(int u:{-1,1}){Solid& s=w.put(Box,{e*r,y+u*r,.31},{r*.42,r*.42,.30},m);s.u={.70710678,.70710678,0};s.v={-.70710678,.70710678,0};s.w={0,0,1};}P was{r,y,-.05};for(int i=1;i<=16;++i){const double g=2*M_PI*i/16;const P q{r*std::cos(g),y+r*std::sin(g),-.05};w.rod(was,q,.075,Bronze);was=q;}
            glass(w,-r+.02,r-.02,y-r+.02,y+r-.02,.42,1,Rooms::Sleep,-1.7,3.4,0,1,3.7);}
        else if(v==0||v==1||v==4){const double a=v==0?.86:1.30,lo=v==4?.40:v?.45:1.0,hi=v==4?3.3:v?3.25:2.6,c=v==0?.34:.30;w.box(-1.5,-a,0,top,0,.62,m);w.box(a,1.5,0,top,0,.62,m);w.box(-a,a,0,lo,0,.62,m);w.box(-a,a,hi,top,0,.62,m);
            for(int e:{-1,1})for(int u:{0,1}){Solid& s=w.put(Box,{e*(a-.03),u?hi-.03:lo+.03,.33},{c*.72,c*.72,.28},m);const P q{.7071,.7071,0};s.u=q;s.v={-.7071,.7071,0};s.w={0,0,1};}      // corners filled: a pane under pressure must not have sharp ones
            w.box(-a-.09,a+.09,lo-.10,lo,-.10,.45,t);for(double x:{-a,a-.07})w.box(x,x+.07,lo,hi,.40,.52,Bronze);for(double y:{lo,hi-.07})w.box(-a,a,y,y+.07,.40,.52,Bronze);if(v)w.box(-.035,.035,lo,hi,.40,.52,Bronze);
            const int use=v==4?Rooms::Study:v?Rooms::Living:Rooms::Sleep;if(v){glass(w,-a+.07,-.035,lo+.07,hi-.07,.45,1,use,-1.7,3.4,0,1,3.7);glass(w,.035,a-.07,lo+.07,hi-.07,.45,1,use,-1.7,3.4,0,1,3.7);}else glass(w,-a+.07,a-.07,lo+.07,hi-.07,.45,1,use,-1.7,3.4,0,1,3.7);}
        else if(v==2){w.box(-1.5,1.5,-.2,0,0,2,m);w.box(-1.5,1.5,3.5,top,0,2,m);for(int e:{-1,1})w.box(e<0?-1.5:1.34,e<0?-1.34:1.5,0,3.5,0,2,m);w.box(-1.34,1.34,0,3.5,1.9,2.2,t);for(int i=0;i<12;++i)w.rod({-1.25+.227*i,0,.08},{-1.25+.227*i,1.05,.08},.012,Bronze);w.box(-1.34,1.34,1.03,1.08,.04,.12,Timber);w.box(-1.15,-.2,.02,2.5,1.84,1.9,Bronze);w.box(.05,1.2,.6,2.9,1.84,1.9,Bronze);glass(w,.11,1.14,.66,2.84,1.80,1,Rooms::Living,-1.7,3.4,0,1,3.7);}
        else{w.box(-1.5,1.5,0,top,0,.62,m);w.box(-1.5,1.5,1.28,1.31,-.012,.02,t);}
        k=kit.lib.f.add(w.take())+1;return k-1;
    }
    void row(double y,double z,int k,double half,int skip,std::array<double,4> odds,bool shop=false){      // bays of one storey on the front (k=0) or the back (k=2)
        const int n=std::max(2,int(std::lround(2*half/3)));const double w=2*half/n;for(int i=0;i<n;++i){if(i==skip)continue;double t=d.of(0,1);int v=3;for(int j=0;j<4;++j){t-=odds[size_t(j)];if(t<=0){v=j;break;}}if(shop&&d.odds(.6))v=4;if(k&&v!=2)v=v==3||d.odds(.45)?3:5;const double x=(-half+w*(i+.5))*(k?-1:1);b.place(bay(wall,trim,v),{x,y,z},k*M_PI/2,w/3,1,1,unsigned(d.next()));}
    }
    void stairs(P a,P c,double w){                                   // 30 cm up, 30 cm on: thirteen steps a storey; treads on one thin string, a rail to catch a long jump
        const P e=c-a;const double run=sure::hypot(e.x,e.z);const int n=std::max(1,int(std::lround(std::abs(e.y)/.30)));const double spin=std::atan2(-e.z,e.x);for(int i=0;i<n;++i){const P m=a+e*((i+.5)/n);b.put(Box,{m.x,a.y+e.y*(i+1.)/n-.03,m.z},{run/n/2+.03,.03,w/2},trim,spin);}
        b.rod(a-P{0,.12,0},c-P{0,.12,0},.06,Bronze);const P o{-e.z/run,0,e.x/run};for(int s:{-1,1}){const P r=o*(s*(w/2-.03));b.rod(a+r+P{0,1.15,0},c+r+P{0,1.15,0},.022,Bronze);for(int i=0;i<=3;++i){const P m=a+e*(i/3.);b.rod(m+r,m+r+P{0,1.15,0},.014,Bronze);}}
    }
    void door(double x,double z,double side){                                    // a round pressure door in a ring .5 m deep; a flat sill to walk on, a wheel, a small pane, a lamp that tells whether it is tight
        const double r=1.18,y=1.24;b.box(x-side,x-r,0,Floor,z,z+.62,wall);b.box(x+r,x+side,0,Floor,z,z+.62,wall);b.box(x-r,x+r,y+r,Floor,z,z+.62,wall);b.box(x-r,x+r,0,.10,z-.42,z+.62,trim);
        for(int e:{-1,1})for(int u:{-1,1}){Solid& s=b.put(Box,{x+e*r,y+u*r,z+.31},{r*.41,r*.41,.30},wall);s.u=b.turn(P{.70710678,.70710678,0});s.v=b.turn(P{-.70710678,.70710678,0});}
        for(int i=0;i<24;++i){const double g=2*M_PI*(i+.5)/24;const P o{sure::cos(g),sure::sin(g),0};if(y+r*o.y<.12)continue;Solid& s=b.put(Box,P{x,y,z-.08}+o*(r+.02),{.10,r*.137,.40},Bronze);s.u=b.turn(o);s.v=b.turn(P{-o.y,o.x,0});}
        {Solid& s=b.put(Cylinder,{x,y,z+.36},{r-.05,.07,r-.05},l.epoch>3?Ceramic:Plate);s.u=b.turn(P{1,0,0});s.v=b.turn(P{0,0,1});s.w=b.turn(P{0,-1,0});}
        for(int i=0;i<6;++i){const double g=M_PI/3*i+.26;const P o{sure::cos(g),sure::sin(g),0};b.rod(P{x,y,z+.27}+o*.30,P{x,y,z+.27}+o*(r-.12),.030,Dark);}
        for(double q:{.62,1.86})b.box(x-r-.12,x-r+.42,q-.07,q+.07,z+.10,z+.30,Dark);{const P c{x,1.12,z+.16};P was=c+P{.20,0,0};for(int i=1;i<=12;++i){const double g=2*M_PI*i/12;const P q=c+P{.20*sure::cos(g),.20*sure::sin(g),0};b.rod(was,q,.016,Rust);was=q;}for(int i=0;i<3;++i){const double g=2.09*i;b.rod(c,c+P{.20*sure::cos(g),.20*sure::sin(g),0},.011,Rust);}b.rod(c,c+P{0,0,.12},.035,Dark);}
        b.box(x-.15,x+.15,1.62,1.88,z+.265,z+.285,Dark);b.box(x-.11,x+.11,1.66,1.84,z+.255,z+.265,Pane);Rooms::glaze(b.all.back(),7,0,1.7,3.4,Rooms::Kitchen,1,3.7);lampAt(b,{x+r+.32,2.55,z},.28,.07);
    }
    void awning(double x0,double x1,double y,double z,double out,int m){  // cloth on two thin arms; nothing here ever pulls at it but its own light weight, so it hangs in a slack curve
        for(double x:{x0,x1})b.rod({x,y-.02,z},{x,y-.42,z-out},.018,Bronze);b.rod({x0,y-.42,z-out},{x1,y-.42,z-out},.018,Bronze);const int n=4;for(int i=0;i<n;++i){const double t=(i+.5)/n,sag=.16*4*t*(1-t),slope=.42/out+.64/out*(1-2*t);Solid& g=b.put(Box,{(x0+x1)/2,y-.42*t-sag,z-out*t},{(x1-x0)/2,.006,out/n/2*std::sqrt(1+slope*slope)+.01},m);const P w=P{0,slope,1}.unit();g.w=b.turn(w);g.v=b.turn(w.cross({1,0,0}));}
    }
    void mirrors(double y,double z){                                 // only where the front never sees the sun: plates on arms before the roof edge take the northern light over the roof and throw it down the front
        const int n=std::max(2,int(l.wide/3.2));const double s=2*(X-.7)/n;for(int i=0;i<n;++i){const double x=-X+.7+s*(i+.5),out=d.of(2.0,2.8),up=d.of(1.7,2.5),lean=.86+d.of(-.08,.08);const P c{x,y+up,z-out};
            for(int e:{-1,1}){b.rod({x+e*s*.30,y+.1,z+.3},{x+e*s*.30,y+up,z-out},.022,Bronze);b.rod({x+e*s*.30,y+1.0,z+1.5},{x+e*s*.30,y+up,z-out},.010,Dark);}b.rod({x-s*.40,c.y,c.z},{x+s*.40,c.y,c.z},.025,Bronze);
            const P v{0,sure::cos(lean),-sure::sin(lean)},w=P{1,0,0}.cross(v);for(int m:{0,1}){Solid& g=b.put(Box,c+w*(m?-.02:.012),{s*.42,.80,m?.02:.006},m?Dark:Pane);g.u=b.turn(P{1,0,0});g.v=b.turn(v);g.w=b.turn(w);if(!m)g.mat=Plate;}}
    }
    void garden(double y,double z0){                                 // the roof belongs to the plants: beds along the edges, a tree's worth of soil in one corner, cloth over the seat, a cistern that the pumps fill
        const double z1=Z-.35,x=X-.35;b.box(-X,X,y,y+.10,z0,Z,trim);for(int e:{-1,1})b.box(e<0?-X:X-.22,e<0?-X+.22:X,y,y+1.0,z0,Z,wall);b.box(-X,X,y,y+1.0,Z-.22,Z,wall);b.box(-X,X,y,y+.45,z0,z0+.2,wall);for(int i=0;i<=int(2*X/1.6);++i)b.rod({-X+.1+i*(2*X-.2)/int(2*X/1.6),y+.45,z0+.1},{-X+.1+i*(2*X-.2)/int(2*X/1.6),y+1.1,z0+.1},.014,Bronze);b.rod({-X,y+1.1,z0+.1},{X,y+1.1,z0+.1},.022,Timber);
        const auto trough=[&](double a,double e,double p,double q,double soil,double head,bool hang){b.box(a,e,y+.1,y+.1+soil,p,q,trim);b.box(a+.07,e-.07,y+.1+soil,y+.12+soil,p+.07,q-.07,Earth);b.bed(a+.1,e-.1,y+.12+soil,p+.1,q-.1,soil,head,.6,.9,hang,false);};
        trough(-x,x*d.of(.2,.7),z0+.25,z0+1.15,.5,4,true);trough(-x,-x+1.4,z0+1.5,z1,.55,5,false);const double s=d.of(1.8,2.6);trough(x-s,x,z1-s,z1,.9,9,false);if(l.wide>8.5)trough(-x+2.4,-x+3.5,z0+2.4,z1-1.2,.45,3,false);
        const double cx=x-1.9,cz=(z0+z1)/2-.6;for(int e:{-1,1})for(int k:{-1,1})b.rod({cx+e*1.5,y+.1,cz+k*1.3},{cx+e*1.7,y+3.1,cz+k*1.5},.028,Bronze);const int cloth=d.odds(.5)?Saffron:d.odds(.5)?Wool:Indigo;for(int k:{-1,1}){Solid& g=b.put(Box,{cx,y+2.86,cz+k*.75},{1.72,.006,.79},cloth);const P w=P{0,.3*k,1}.unit();g.w=b.turn(w);g.v=b.turn(w.cross({1,0,0}));}
        b.box(cx-1.1,cx+1.1,y+.1,y+.52,cz+.6,cz+1.05,trim);b.box(cx-1.1,cx+1.1,y+.52,y+.57,cz+.58,cz+1.07,Timber);b.drum(cx-.1,cz-.35,y+.1,y+.78,.05,.05,Bronze);b.drum(cx-.1,cz-.35,y+.78,y+.82,.5,.5,Timber);
    }
    Part make(){
        const double foot=std::min({l.g[0],l.g[1],l.g[2],l.g[3]})-.6;const int S=l.storeys;const bool arcade=l.epoch>=3&&S>2;const double z0=-Z+(arcade?2.3:.0);const bool twice=arcade&&S>3;const double over=S>1?(arcade?1.9:.9):0;const int first=twice?2:1;const auto face=[&](int j,double back_){return j<first?z0:-Z-over+(j==S-1?back_:0);};      // the ground floor steps back; the house over it stands on posts a hand thick
        b.box(-X,X,foot,.02,-Z,Z,trim);b.box(-X+.02,X-.02,.02,Floor,z0+.6,Z-.62,wall);const int n=std::max(2,int(std::lround(2*X/3))),at=int(d.of(0,n-.01));const double w=2*X/n;
        row(0,z0,0,X,at,{.25,.25,0,.5},l.epoch>2);{const double x=-X+w*(at+.5);door(x,z0,w/2);}
        // About two blocks in five hang lamps on their house fronts, one every second bay at 3.1 m; the lanes between stay dark. The light is that of the glowing body under its hood. PERI_MOON_FRONTLAMPS=0: none.
        if(l.lit)for(int i=0;i<n;++i)if(i!=at&&(i&1)==(at&1?0:1))lampAt(b,{-X+w*(i+.5)+(w/2-.12),3.1,z0},.45,.14);
        row(0,Z,2,X,-1,{.4,.1,0,.5});for(int e:{-1,1})b.box(e<0?-X:X-.3,e<0?-X+.3:X,0,Floor,z0,Z,wall);
        if(S>1){const double y=first*Floor;b.box(-X,X,y-.30,y,-Z-over,z0+.1,trim);for(int i=0;i<=n;++i){const double x=std::clamp(-X+w*i,-X+.14,X-.14);b.put(Box,{x,y-.52,-Z-over/2+.2},{.09,.24,over/2},trim);}}      // ribs under the part that stands out
        if(arcade){for(int i=0;i<=n;++i){const double x=std::clamp(-X+w*i,-X+.44,X-.44);const double y=first*Floor;b.drum(x,-Z+.25,.02,y-.55,twice?.09:.07,twice?.09:.07,Bronze);b.drum(x,-Z+.25,.02,.12,.17,.17,trim);b.flare(x,-Z+.25,y-1.3,y-.3,.07,.62,.62,false,Bronze);}}
        const int hang=S>2?1+int(d.of(0,S-1.01)):-1;const double back=S>3&&d.odds(.6)?d.of(2.6,3.4):0;      // the last storey may stand back and leave a terrace
        for(int j=1;j<S;++j){const double y=j*Floor,f=face(j,back);const double in=2.1;b.box(-X+.3,X-.3,y,y+Floor,f+in,Z-.62,wall);for(int e:{-1,1})b.box(e<0?-X:X-.3,e<0?-X+.3:X,y,y+Floor,f,Z,wall);
            row(y,f,0,X,-1,j==hang?std::array<double,4>{.10,.35,.55,0}:sunless?std::array<double,4>{.12,.62,.18,.08}:std::array<double,4>{.22,.36,.28,.14});row(y,Z,2,X,-1,{.45,.2,.1,.25});b.box(-X-.0,X+.0,y-.14,y+.02,f-.07,f+.1,trim);
            if(!sunless&&j!=hang)for(int i=0;i<n;++i)if(d.odds(.28))awning(-X+w*i+.25,-X+w*(i+1)-.25,y+3.35,f,d.of(1.1,1.7),d.odds(.45)?Saffron:d.odds(.5)?Wool:Olive);
            if(j==hang){const double out=j<first?1.6:2.3;b.box(-X+.3,X-.3,y-.10,y,f-out,f,trim);b.rod({-X+.3,y+1.15,f-out+.05},{X-.3,y+1.15,f-out+.05},.025,Timber);const int m=std::max(3,int(2*X/.32));for(int i=0;i<=m;++i)b.rod({-X+.3+i*(2*X-.6)/m,y,f-out+.05},{-X+.3+i*(2*X-.6)/m,y+1.15,f-out+.05},.008,Bronze);for(int i=0;i<=n;++i){const double x=std::clamp(-X+w*i,-X+.35,X-.35);b.rod({x,y-.05,f-out+.08},{x,y+Floor-.3,f+.05},.014,Dark);}for(int i=0;i<n;++i)if(d.odds(.6)){const double x=-X+w*(i+.5);b.box(x-.5,x+.5,y+.0,y+.42,f-out+.12,f-out+.45,trim);b.bed(x-.45,x+.45,y+.42,f-out+.15,f-out+.42,.4,2,.6,.9,true,false);}}}      // a gallery hung from rods: 2.4 m out, a span nobody would dare on a heavier world
        const double r0=S>1?face(S-1,back):-Z,e0=S>1?-Z-over:-Z;if(back>0&&S>1){const double y=(S-1)*Floor;b.box(-X,X,y,y+.08,e0,r0,trim);b.box(-X,X,y,y+.5,e0,e0+.2,wall);b.rod({-X,y+1.1,e0+.1},{X,y+1.1,e0+.1},.022,Timber);for(int i=0;i<=6;++i)b.rod({-X+.1+i*(2*X-.2)/6,y+.5,e0+.1},{-X+.1+i*(2*X-.2)/6,y+1.1,e0+.1},.014,Bronze);b.bed(-X+.4,X-.4,y+.1,e0+.25,e0+.8,.45,3,.6,.9,true,false);}
        garden(H,r0);if(sunless)mirrors(H,r0);
        {const double x=X-.55,z=Z-.8;if(S>1&&l.deep>8.8){const double y=H;b.box(x-1.5,x+.2,y+.1,y+2.7,z-1.4,z+.45,wall);b.box(x-1.6,x+.3,y+2.7,y+2.85,z-1.5,z+.55,trim);b.box(x-1.05,x-.25,y+.12,y+2.3,z-1.45,z-1.38,Bronze);}}      // the stair head on the roof
        if(back>0&&S>1)stairs({-X+.9,(S-1)*Floor+.08,-Z+1.4},{-X+.9+std::min(3.9,2*X-2.2),H+.1,-Z+1.4+std::max(0.,back-2.2)},.9);
        return b.take();
    }
};
inline std::vector<Moonlot> moonlots(const char* file){             // the moon's list; the first line without # names the columns
    std::ifstream f(file);if(!f){std::fprintf(stderr,"styles: cannot open %s\n",file);std::exit(9);}std::vector<Moonlot> all;std::string line;while(std::getline(f,line)){if(line.empty()||line[0]=='#'||line[0]=='x')continue;std::istringstream s(line);Moonlot l;double x,z,street,spin,st,ep,sd,row;std::string side;if(!(s>>x>>z>>street>>spin>>l.wide>>l.deep>>st>>ep>>sd>>l.g[0]>>l.g[1]>>l.g[2]>>l.g[3]>>row>>side>>l.lane)){std::fprintf(stderr,"styles: short moon lot: %s\n",line.c_str());std::exit(9);}
        l.storeys=std::max(1,int(st));l.epoch=int(ep);l.seed=unsigned(sd);{static const bool on=[]{const char* e=std::getenv("PERI_MOON_FRONTLAMPS");return !e||*e!='0';}();l.lit=on&&skin::rnd(int(std::floor(x/64)),int(std::floor(z/64)),907)<.4;}for(double& g:l.g)g-=street;all.push_back(l);}return all;
}
}
