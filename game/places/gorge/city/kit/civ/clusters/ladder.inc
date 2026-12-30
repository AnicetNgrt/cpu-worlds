    // LADDER in detail. Included inside struct Clusters. Nothing here is a full block: a pylon is four shafts with arches between them, open to the sky,
    // with stairs, capsules, pipes or gardens inside; belts are arcaded streets; quarters stand round courts through which light falls to the street.
    // The lift people's own things (lifts, landings, capsules, hung frames, bridges) are the house kit's parts.
    // PERI_CIV_FINSTONE=1: the wall is of one stone; no bright blocks thrown in, no brick patches
    static bool repairs(){static const bool on=[]{const char* f=std::getenv("PERI_CIV_FINSTONE");return f&&*f=='1';}();return on;}
    int pylon[4][5],flight=-1,arcade[2],joist[4]={-1},gantry=-1,block[4],walkway=-1,laundry=-1;static constexpr double Storey=4,Module=12;
    void small(){
        if(flight>=0)return;Build b;
        // 8 m of stair, two flights of 22 steps, 0.18 m each; cheeks, handrails, landings. Middle at 0, 7.6 m long, 2.7 m deep.
        for(int j=0;j<2;++j){const int s=j?-1:1;const double z=j?.7:-.7;for(int i=0;i<22;++i){const double x=s*(-2.75+.25*i),y=4*j+i*4/22.;b.box(x-.16,x+.16,y+.10,y+4/22.+.02,z-.585,z+.585,Pave);b.box(x+s*.10-.02,x+s*.10+.02,y-.06,y+.11,z-.585,z+.585,Cast);}
            for(int e:{-1,1}){{Solid& q=b.put(Box,{s*-.125,4*j+2.04,z+.605*e},{3.42,.19,.018},Rust);q.u=P{s*5.5,4,0}.unit();q.w={0,0,1};q.v=q.w.cross(q.u);if(q.v.y<0)q.v=q.v*-1.;}for(double k:{.40,.72,1.08})b.rod({s*-2.9,4.*j+k,z+.64*e},{s*2.75,4.*j+k+4,z+.64*e},k>1?.028:.012,k>1?Bronze:Dark);for(int i=0;i<12;++i){const double x=s*(-2.75+.5*i),y=4*j+(i*.5+.15)*4/5.65;b.rod({x,y,z+.64*e},{x,y+1.06,z+.64*e},.016,Dark);}}
            b.box(s>0?2.72:-3.85,s>0?3.85:-2.72,4*j+3.8,4*j+4,-1.35,1.35,Pave);b.rod({s*3.8,4.*j+5.05,-1.3},{s*3.8,4.*j+5.05,1.3},.025,Bronze);for(int i=0;i<5;++i)b.rod({s*3.8,4.*j+4,-1.3+.65*i},{s*3.8,4.*j+5.05,-1.3+.65*i},.014,Dark);}
        flight=kit.lib.f.add(b.take());
        // 12 m of pylon, 10 x 10 m: shafts with joints of their casting lengths, arches on all four sides, a floor ring. Material 0 concrete, 1 stone, 2 brick (repairs).
        for(int m=0;m<4;++m)for(int v=0;v<5;++v){const int wall=m==0?Rust:m==1?Ashlar:m==2?Brick:Granite,trim=m==0?Copper:m==1?Granite:m==2?Rust:Pale;
            for(int s:{-1,1})for(int e:{-1,1}){b.loft(0,12,{s*4.,e*4.,.93,.93,.3},{s*4.,e*4.,.93,.93,.3},wall);for(double y:{0.,3.,6.})b.loft(y+.02,y+(y==0?.5:.16),{s*4.,e*4.,1.,1.,.32},{s*4.,e*4.,1.,1.,.32},trim);for(double y:{3.35,6.35})for(int k:{-1,1})b.put(Oval,{s*4.+k*.45,y,e*4.96},{.07,.07,.05},Rust);
                b.box(s*4-.05,s*4+.05,.6,8,e*4.93-.05,e*4.93+.05,s*e>0?Copper:Dark);}
            for(int e:{-1,1}){b.arch(0,e*4.35,8,11.3,3.1,.42,2.9,2.7,Kit::Round,wall);b.arch(e*4.35,0,8,11.3,3.1,.42,2.9,2.7,Kit::Round,wall,M_PI/2);b.tube({-2.95,7.9,e*4.85},{-2.75,10.9,e*4.85},{0,10.8,e*4.85},.13,trim);b.tube({2.95,7.9,e*4.85},{2.75,10.9,e*4.85},{0,10.8,e*4.85},.13,trim);}
            for(int e:{-1,1}){b.box(-4.95,4.95,11.3,12,e>0?3.2:-4.95,e>0?4.95:-3.2,wall);b.box(e>0?3.2:-4.95,e>0?4.95:-3.2,11.3,12,-3.2,3.2,wall);b.box(-5,5,11.75,12.02,e*5-.12,e*5+.12,trim);b.box(e*5-.12,e*5+.12,11.75,12.02,-5,5,trim);
                for(int i=0;i<5;++i)b.box(-2.4+1.2*i-.11,-2.4+1.2*i+.11,10.95,11.75,e*4.95-.22,e*4.95+.22,trim);b.place(kit.lib.rail,{-3,.02,e*4.75},0,1,1,1);}
            if(v==0){for(int j=0;j<2;++j)if(j==0)b.place(flight,{0,.02,0});b.place(flight,{0,8.02,0},0,1,.5,1);for(int e:{-1,1})for(double y:{4.,8.})b.box(e>0?2.6:-4,e>0?4:-2.6,y-.22,y,-3.3,3.3,Pave);}
            if(v==1)for(int j=0;j<3;++j){b.box(-3.6,3.6,3.6*j+.05,3.6*j+.3,-3.6,3.6,Rust);b.place(kit.kit.old.pod[(j*2+1)%5],{0,3.6*j+.32,-4.3},0,.9,.98,1);b.place(kit.kit.old.pod[(j+3)%5],{0,3.6*j+.32,4.3},M_PI,.9,.98,1);}
            if(v==2){const int hue[4]={Copper,Dark,Rust,Bone};for(int i=0;i<7;++i){const double x=-2.4+.8*i,r=.12+.09*((i*5)%4);b.rod({x,-.1,1.2-.5*(i%3)},{x,12.1,1.2-.5*(i%3)},r,hue[i%4]);for(double y:{3.,9.})b.drum(x,1.2-.5*(i%3),y,y+.22,r*1.5,r*1.5,Dark);}for(double y:{2.,6.,10.})b.box(-3.3,3.3,y,y+.14,-.1,1.7,Rust);b.place(kit.kit.old.tank,{-1.6,.05,-2.2});if(rest::on()){b.box(-3.3,3.3,-.1,.05,-3.3,-.8,Dark);}b.box(-3.3,3.3,5.8,5.95,-3.3,-.8,Dark);b.place(kit.kit.old.walker[2],{1,5.95,-2});}
            if(v==3){b.box(-3.3,3.3,5.6,5.9,-3.4,3.4,Timber);b.bed(-2.8,2.8,.7,-2.8,-.6,.7,9,.5,.5);b.box(-3,3,.02,.7,-3,-.4,wall);b.bed(-2.8,2.8,6.5,1.,3.,.5,4,.4,.6,true);b.box(-3,3,5.9,6.5,.8,3.2,Timber);b.place(green[1],{.6,.7,-1.7},1,.8,.8,.8);b.place(green[2],{0,6.5,-3.2},0,1,.7,1);}
            if(v==4)for(int e:{-1,1})b.rod({e*3.1,.1,-3.1},{-e*3.1,11.2,3.1},.17,Rust);
            pylon[m][v]=kit.lib.f.add(b.take());}
        // 24 m of arcaded street in the belts, 5 m deep, 7 m high; its own street lamps under the vault crowns.
        for(int v=0;v<2;++v){b.box(-12,12,-.5,0,0,5,Pave);b.box(-12,12,-1.3,-.5,.2,.9,Rust);b.box(-12,12,-1.3,-.5,4.1,4.8,Rust);for(int i=0;i<8;++i)b.box(-10.5+3*i-.14,-10.5+3*i+.14,-1.1,-.5,.2,4.8,Rust);b.box(-12,12,6.5,7,0,5,v?Cast:Ashlar);b.box(-12.02,12.02,6.85,7.12,-.22,.3,v?Granite:Bronze);
            for(int i=0;i<4;++i){const double x=-9+6*i;b.arch(x,.35,3.7,6.5,3,.32,2.62,2.4,Kit::Round,v?Concrete:Ashlar);for(int e:{-1,1}){b.box(x+e*2.62+(e<0?-.38:0),x+e*2.62+(e<0?0:.38),0,3.7,.03,.67,v?Concrete:Ashlar);b.box(x+e*2.62+(e<0?-.38:-.08),x+e*2.62+(e<0?.08:.38),3.55,3.75,-.05,.75,v?Granite:Bronze);}Houses2::hood(b,{x,5.55,2.4},.09,Copper);b.rod({x,5.7,2.4},{x,6.5,2.4},.014,Dark);
                if((i+v)%3==0)b.place(kit.kit.old.pod[(i+v)%5],{x,.02,3.6},0,.9,1,.5);}
            for(int i=0;i<4;++i)b.place(kit.lib.rail,{-12.+6*i,0,.72});b.box(-6,-3.6,.02,.5,3.9,4.7,Timber);b.box(3.3,5.4,.02,.95,3.7,4.6,Plate);b.rod({-12,6.2,4.4},{12,6.2,4.4},.09,Copper);b.rod({-12,6.25,4.05},{12,6.25,4.05},.06,Dark);arcade[v]=kit.lib.f.add(b.take());}
        // What hangs under a deck, 12 x 12 m: joists, planking gaps, pipes, a catwalk with its rail and a lamp in a housing.
        for(int i=0;i<5;++i){b.box(-4.8+2.4*i-.11,-4.8+2.4*i+.11,-.75,0,-6,6,Rust);b.box(-4.8+2.4*i-.2,-4.8+2.4*i+.2,-.81,-.75,-6,6,Rust);}for(int e:{-1,1})b.box(-6,6,-1.25,-.75,e*3.4-.13,e*3.4+.13,Rust);const double pr[4]={.16,.09,.22,.07};for(int i=0;i<4;++i){b.rod({-6,-1.5,.2+.5*i},{6,-1.5,.2+.5*i},pr[i],i%2?Copper:Dark);b.box(-1.03,-.97,-1.75,-.8,.2+.5*i-.03,.2+.5*i+.03,Rust);}
        #if 0
        b.box(-6,6,-2.62,-2.56,-2.3,-1.4,Dark);for(int i=0;i<=6;++i){b.rod({-6.+2*i,-2.6,-2.3},{-6.+2*i,-.75,-2.3},.025,Dark);b.rod({-6.+2*i,-2.6,-1.4},{-6.+2*i,-.75,-1.4},.025,Dark);}for(double z:{-2.3,-1.4})b.rod({-6,-1.55,z},{6,-1.55,z},.02,Bronze);Houses2::hood(b,{2,-1.2,-1.85},.08);b.box(1.7,2.3,-1.0,-.75,-2.1,-1.6,Dark);
#endif
        joist[0]=kit.lib.f.add(b.take());
        // 1: closely laid timber on two deep steel beams, one bay re-planked; 2: coffers of cast stone; 3: pipes and ducts hang in a cradle, with a net below them.
        for(int i=0;i<13;++i)b.box(-5.7+.95*i-.16,-5.7+.95*i+.16,-.42,0,-6,6,i%5==3?Pale:Timber);for(int e:{-1,1}){b.box(-6,6,-1.15,-.42,e*3-.10,e*3+.10,Rust);b.box(-6,6,-1.20,-1.12,e*3-.24,e*3+.24,Rust);for(int i=0;i<6;++i)b.box(-5+2*i-.04,-5+2*i+.04,-1.12,-.42,e*3-.22,e*3+.22,Rust);}joist[1]=kit.lib.f.add(b.take());
        for(int i=0;i<=3;++i){b.box(-6+4*i-(i?.35:0),-6+4*i+(i<3?.35:0),-1.05,0,-6,6,Concrete);b.box(-6,6,-.85,0,-6+4*i-(i?.3:0),-6+4*i+(i<3?.3:0),Concrete);}for(int i=0;i<3;++i)for(int k=0;k<3;++k){b.ring(-4+4*i,-4+4*k,-.62,-.02,1.62,1.62,.28,Cast);if((i+k)%4==1){Houses2::hood(b,{-4.+4*i,-1.1,-4.+4*k},.12,Copper);b.rod({-4.+4*i,-.95,-4.+4*k},{-4.+4*i,0,-4.+4*k},.016,Dark);}}joist[2]=kit.lib.f.add(b.take());
        for(int i=0;i<5;++i)b.box(-4.8+2.4*i-.10,-4.8+2.4*i+.10,-.6,0,-6,6,Rust);for(int i=0;i<6;++i){const double r[6]={.31,.12,.20,.09,.42,.15};const int hue[6]={Copper,Dark,Rust,Bone,Plate,Dark};const double z=-3+1.15*i;b.rod({-6,-1.35+r[i]*.4,z},{6,-1.35+r[i]*.4,z},r[i],hue[i]);b.rod({-1.5,-1.35+r[i]*.4,z},{-1.32,-1.35+r[i]*.4,z},r[i]*1.25,hue[i]);}for(double x:{-4.8,0.,4.8}){b.box(x-.07,x+.07,-1.82,-1.7,-3.7,3.5,Rust);for(double z:{-3.6,3.4})b.rod({x,-1.75,z},{x,0,z},.035,Rust);}joist[3]=kit.lib.f.add(b.take());
        // A hanging walkway, 12 m, floor 4.4 m under the deck: grating on two channels, kick plates, rails, hangers, a lamp, a tool chest; beside it a net.
        for(int i=0;i<30;++i)b.box(-5.98+.4*i,-5.98+.4*i+.34,-4.44,-4.40,-.55,.55,Dark);for(int e:{-1,1}){b.box(-6,6,-4.6,-4.40,e*.58-.03,e*.58+.03,Rust);b.box(-6,6,-4.38,-4.24,e*.60-.012,e*.60+.012,Rust);for(double y:{-3.9,-3.35})b.rod({-6,y,e*.60},{6,y,e*.60},.022,Bronze);for(int i=0;i<6;++i)b.rod({-5.+2*i,-4.5,e*.60},{-5.+2*i,i%2?0.:-3.3,e*.60},.024,Dark);}Houses2::hood(b,{1,-2.2,0},.11,Copper);b.rod({1,-2.05,0},{1,0,0},.018,Dark);b.box(3.4,4.4,-4.4,-3.95,.15,.5,Plate);
        for(int i=0;i<=12;++i){b.tube({-5.+.75*i,-2.6,1.4},{-5.+.75*i,-4.3,3.2},{-5.+.75*i,-2.6,5.},.009,Bone);b.tube({-5,-2.6-1.7*2*(i/12.)*(1-i/12.),1.4+3.6*i/12.},{-.5,-2.7-1.9*2*(i/12.)*(1-i/12.),1.4+3.6*i/12.},{4,-2.6-1.7*2*(i/12.)*(1-i/12.),1.4+3.6*i/12.},.009,Bone);}for(double x:{-5.,4.})for(double z:{1.4,5.})b.rod({x,-2.6,z},{x,0,z},.02,Dark);gantry=kit.lib.f.add(b.take());
        // Block courses, 3 m wide, 3.3 m high, wall at z = 0: hewn stones with open joints; 1: worn, with an iron tie; 2: patched in brick; 3: cast in boards, with the marks of the shuttering.
        {Dice q(5210);for(int v=0;v<3;++v){for(int j=0;j<6;++j){const double y=.55*j;double x=-1.5+(j%2?-.45:0);while(x<1.5-.05){const double w=q.of(.7,1.25),x0=std::max(-1.5,x)+.008,x1=(x+w>1.32?1.5:x+w)-.008;const bool patch=v==2&&j>1&&j<4&&x1>-.75&&x0<.6;if(!patch&&x1-x0>.05){const double o=q.of(.035,.10);b.loft(y+.008,y+.542,{(x0+x1)/2,-o/2,(x1-x0)/2,o/2,.012},{(x0+x1)/2,-o/2,(x1-x0)/2,o/2,.012},q.odds(v==1?.16:.07)&&!repairs()?Pale:Granite);}
                    else if(patch&&repairs())for(int r=0;r<3;++r)for(double u=x0;u<x1-.02;){double g=q.of(.24,.42);if(x1-u-g<.16)g=x1-u;b.box(u+.005,u+g-.005,y+.005+.182*r,y+.177+.182*r,-.02-.02*q.of(0,1),0,Granite);u+=g;}      // a window walled up long ago, in small stones of the same kind
                    else if(patch)for(int r=0;r<7;++r)for(double u=x0+(r%2?0:.13);u<x1-.12;u+=.262)b.box(u,std::min(x1,u+.25),y+.01+.077*r,y+.078+.077*r,-.045-.012*q.of(0,1),0,Brick);if(x+w>1.32)break;x+=w;}}
                if(v==2&&repairs()){b.box(-1.02,.82,2.2,2.44,-.125,0,Granite);b.box(-.92,.74,1.0,1.1,-.14,0,Granite);}      // its lintel and sill
                if(v==1){Solid& a=b.put(Box,{.4,1.7,-.13},{.62,.05,.03},Rust);a.u=P{.7,.7,0};a.v=P{-.7,.7,0};a.w={0,0,1};Solid& e=b.put(Box,{.4,1.7,-.13},{.62,.05,.03},Rust);e.u=P{.7,-.7,0};e.v=P{.7,.7,0};e.w={0,0,1};b.put(Oval,{.4,1.7,-.17},{.11,.11,.05},Rust);}block[v]=kit.lib.f.add(b.take());}
            for(int j=0;j<15;++j)b.box(-1.495,1.495,.22*j+.006,.22*j+.214,-.045-.02*q.of(0,1),0,j%7==5?Cast:Concrete);for(double x:{-.9,.9})for(double y:{.77,2.53})b.drum(0,0,0,.001,.001,.001,Dark),slitshut::dot(b.put(Oval,{x,y,-.066},{.05,.05,.03},Dark));block[3]=kit.lib.f.add(b.take());}
        // A washing line of 12 m, sagging between two posts.
        {Dice q(4711);for(int e:{-1,1})b.rod({e*6.,0,0},{e*6.,2.6,0},.04,Timber);b.tube({-6,2.5,0},{0,2.1,0},{6,2.5,0},.008,Dark);double x=-5.4;while(x<5){const double w=q.of(.35,1.1),y=2.31+.19*(x/6)*(x/6);b.box(x,x+w,y-q.of(.5,1.3),y,-.008,.008,q.odds(.3)?Saffron:q.odds(.4)?Cloth:q.odds(.5)?Indigo:Hull);x+=w+q.of(.08,.5);}laundry=kit.lib.f.add(b.take());}
    }
    // An open pylon from y0 to y1. r: half width below, k1: share of it left above. `brick` floors from below are the repair.
    void mast(Build& b,Dice& d,double x,double z,double y0,double y1,double r0,double r1,int m,int brick=0,int most=99){
        const int n=std::max(1,int(std::lround((y1-y0)/Module)));const double h=(y1-y0)/n;for(int j=0;j<n;++j){const double q=(r0+(r1-r0)*(j+.5)/n)/5;const double u=d.of(0,1);const int v=j>most?4:u<.34?0:u<.52?1:u<.72?2:u<.84?3:4;b.place(pylon[j<brick?2:m][v],{x,y0+h*j,z},v==1&&d.odds(.5)?M_PI/2:0,q,h/Module,q,unsigned(d.next()));}
    }
    // Pointed rib between two pylons, one smooth curve a side, doubled, with colonettes up to the belt. axis 0: along x at depth z; 1: along z at x.
    void rib(Build& b,double a,double e,double at,double y0,double spring,double y1,double r,int m,int axis,double deep){
        const double mid=(a+e)/2,H=y1-spring,W=(e-a)/2;const auto p=[&](double u,double y,double w){return axis?P{at+w,y,u}:P{u,y,at+w};};(void)y0;
        for(double w:{-deep,deep}){for(int s:{-1,1}){b.tube(p(mid+s*W,spring,w),p(mid+s*W,spring+H*.74,w),p(mid,y1,w),r,m);b.tube(p(mid+s*W,spring-3,w),p(mid+s*W,spring-1.5,w),p(mid+s*W,spring+.1,w),r*1.25,Dark);}
            const int n=int(W/5.2);for(int s:{-1,1})for(int i=1;i<=n;++i){const double t=std::sqrt(1-double(i)/(n+1)),y=spring+H*(2*t*(1-t)*.74+t*t),u=mid+s*W*(1-t*t);if(y1-y>3)b.rod(p(u,y,w),p(u,y1+.2,w),r*.24,m);}}
        for(int s:{-1,1})for(int i=1;i<9;++i){const double t=i/9.,y=spring+H*(2*t*(1-t)*.74+t*t),u=mid+s*W*(1-t*t);b.rod(p(u,y,-deep),p(u,y,deep),r*.35,Rust);}b.put(Oval,p(mid,y1,0),axis?P{deep*1.25,r*1.5,r*1.7}:P{r*1.7,r*1.5,deep*1.25},Bronze);
    }
    // The street in a belt along one side; out: +1 or -1, the side it looks to.
    void belt(Build& b,Dice& d,double a,double e,double at,double y,int axis,int out,int kind){const int n=std::max(1,int(std::lround((e-a)/24)));const double l=(e-a)/n;for(int i=0;i<n;++i){const double u=a+l*(i+.5);if(axis)b.place(arcade[kind],{at,y,u},out<0?M_PI/2:-M_PI/2,l/24,1,1,unsigned(d.next()));else b.place(arcade[kind],{u,y,at},out<0?0:M_PI,l/24,1,1,unsigned(d.next()));}}
    // The underside. Plain decks: one of four ceilings, by place. The lowest deck of a work, which people see from the street, also gets main and cross beams of different depth, walkways, nets.
    bool bottom=false;
    static unsigned spot(double a,double b,double c){uint64_t k=uint64_t(std::llround(a*8)+(1<<20))*0x9e3779b97f4a7c15ull;k^=uint64_t(std::llround(b*8)+(1<<20))*0xc2b2ae3d27d4eb4full;k^=uint64_t(std::llround(c*8)+(1<<20))*0x165667b19e3779f9ull;k^=k>>31;k*=0x9e3779b97f4a7c15ull;return unsigned(k>>40);}
    void under(Build& b,double x0,double x1,double y,double z0,double z1){const int n=std::max(1,int(std::lround((x1-x0)/12))),m=std::max(1,int(std::lround((z1-z0)/12)));const double u=(x1-x0)/n,w=(z1-z0)/m;const unsigned here=spot(x0,y,z0);const int walk=int(here%unsigned(m)),duct=(walk+1+int((here>>5)%3))%std::max(2,m),base=int((here>>9)%3);
        for(int i=0;i<n;++i)for(int k=0;k<m;++k){const unsigned q=spot(x0+31*i,y,z0+17*k);const int v=k==duct?3:q%6==0?int(q>>4)%3:base;b.place(joist[v],{x0+u*(i+.5),y-.5,z0+w*(k+.5)},0,u/12,1,w/12);if(bottom&&k==walk)b.place(gantry,{x0+u*(i+.5),y-.5,z0+w*(k+.5)},0,u/12,1,1);}
        if(bottom){for(int i=0;i<=n;i+=2){const double x=std::clamp(x0+u*i,x0+.5,x1-.5);b.box(x-.12,x+.12,y-2.5,y-.5,z0+.2,z1-.2,Rust);b.box(x-.45,x+.45,y-2.62,y-2.5,z0+.2,z1-.2,Rust);for(double z=z0+2;z<z1-1;z+=3)b.box(x-.40,x+.40,y-2.5,y-.9,z-.03,z+.03,Rust);}for(int k=0;k<=m;++k){const double z=std::clamp(z0+w*k,z0+.35,z1-.35);b.box(x0+.2,x1-.2,y-1.75,y-.5,z-.09,z+.09,Rust);b.box(x0+.2,x1-.2,y-1.84,y-1.75,z-.3,z+.3,Rust);}}}
    // One strip of a quarter: a deck with its underside, one row of houses, and the life along its walk. face: -1 looks to -z, +1 to +z.
    void strip(Build& b,Dice& d,double x0,double x1,double y,double z0,double z1,double clear,int face,const std::vector<Gap>& gaps,double full,int epoch){
        if(x1-x0<10||z1-z0<8)return;++decks;b.box(x0,x1,y-.5,y,z0,z1,Pave);under(b,x0,x1,y,z0,z1);const double front=face<0?z0:z1,back=face<0?z1:z0;const auto Z=[&](double in){return front-face*in;};
        for(double q:{z0+.12,z1-.12})for(double x=x0;x<x1-.5;x+=6){const double w=std::min(6.,x1-x);b.place(kit.lib.rail,{x,y,q},0,w/6,1,1);}for(double q:{x0+.12,x1-.12})for(double z=z0;z<z1-.5;z+=6){const double w=std::min(6.,z1-z);b.place(kit.lib.rail,{q,y,z+w},M_PI/2,w/6,1,1);}
        kit.kit.edge(b,x0+1,x1-1,y-.55,front+(face<0?-.02:.02),face<0?0:M_PI);
        const double walk=3.2,yard=2.2,deep=std::min(12.,z1-z0-walk-yard);if(clear<3.4||deep<5)return;
        for(double t=x0+.8;t<x1-5.4;){double w=std::min(d.of(5,14),x1-.8-t);if(x1-.8-t-w<4.6)w=x1-.8-t;w=std::min(w,20.);const double m=t+w/2;t+=w;bool open=false;for(const Gap& g:gaps)open|=m>g.a&&m<g.b;
            if(open||!d.odds(full)){const double u=d.of(0,1);if(u<.4){b.box(m-w*.38,m+w*.38,y,y+.65,std::min(Z(walk+1),Z(walk+4)),std::max(Z(walk+1),Z(walk+4)),Ashlar);b.bed(m-w*.36,m+w*.36,y+.62,std::min(Z(walk+1.2),Z(walk+3.8)),std::max(Z(walk+1.2),Z(walk+3.8)),.8,clear,.5,.7,true);const double g=std::min(1.,(clear-1)/7);b.place(green[int(d.of(0,1.99))],{m,y+.6,Z(walk+2.5)},d.of(0,6),g*.8,g,g*.8);}else if(u<.75&&w>7)b.place(laundry,{m,y,Z(walk+deep*.6)},d.of(-.12,.12),std::min(1.,w/13),1,1);else b.place(kit.kit.old.tank,{m,y,Z(walk+3)},d.of(0,6));continue;}
            const double most=std::max(3.2,clear-.9),high=filled?most-d.of(0,.8):std::min(most,3.3*(1+int(d.of(0,3.6)))),D=std::min(deep,d.of(8,12.5));house(b,d,m,y,Z(walk+D/2),face<0?0:M_PI,w-.1,D,high,epoch);
            if(d.odds(.3)&&w>6.5)b.place(laundry,{m,y,back+face*.9},0,std::min(1.,(w-1)/12.5),1,1);}
        for(double x=x0+d.of(4,12);x<x1-4;x+=d.of(9,24)){const double u=d.of(0,1),z=Z(1.1);if(u<.35){b.box(x-1,x+1,y+.38,y+.46,z-.22,z+.22,Timber);for(int e:{-1,1})b.box(x+e*.75-.05,x+e*.75+.05,y,y+.38,z-.2,z+.2,Dark);}else if(u<.6)for(int i=0;i<3;++i)b.box(x-.9+.62*i,x-.35+.62*i,y,y+d.of(.35,.75),z-.3,z+.3,i%2?Timber:Plate);else if(u<.8){b.drum(x,z,y,y+.6,.42,.42,Clay);b.bed(x-.3,x+.3,y+.6,z-.3,z+.3,.4,clear,.4,.8);}else b.place(kit.kit.old.walker[int(d.of(0,7.99))],{x,y,z},d.of(0,6));}
    }
    bool filled=false;
    // A closed hall over several floors: brick or stone screens with tall pointed openings, a blind wall in the middle that keeps it dark inside, a gallery, and a town or a garden on its roof.
    void hall(Build& b,Dice& d,double x0,double x1,double y0,double y1,double z0,double z1,int wall,int trim){
        const int m=std::max(2,int(std::lround((x1-x0)/8.6)));const double w=(x1-x0)/m,H=y1-y0,r=w/2-1.05,up=std::min(r*1.5,H*.4),line=y1-1.6-up;b.box(x0,x1,y0-.6,y0,z0,z1,Pave);under(b,x0,x1,y0-.1,z0,z1);b.box(x0,x1,y1-.7,y1,z0,z1,Pave);
        for(int s:{-1,1}){const double z=s<0?z0+.9:z1-.9;for(int i=0;i<m;++i){const double x=x0+w*(i+.5);const bool shut=d.odds(.3);b.arch(x,z,line,y1-.7,w/2,.8,r,up,Kit::Pointed,wall);for(int e:{-1,1})b.box(x+e*r+(e<0?-1.05:0),x+e*r+(e<0?0:1.05),y0,line,z-.8,z+.8,wall);
                b.loft(y0,line+up*.6,{x-w/2,z+s*.9,.55,.9,.1},{x-w/2,z+s*.55,.35,.45,.1},trim);const double sill=shut?H*.45:1.1;b.box(x-r,x+r,y0,y0+sill,z-.45,z+.45,wall);b.box(x-r-.1,x+r+.1,y0+sill,y0+sill+.22,z-.7,z+.7,trim);for(double q:{-.33,.33})b.box(x+q*r*2-.14,x+q*r*2+.14,y0+sill,line+up*.45,z-.16,z+.16,trim);b.box(x-r,x+r,y0+H*.52,y0+H*.52+.3,z-.2,z+.2,trim);
                if(shut)b.place(kit.kit.old.oriel[i%2],s<0?P{x,y0+2.2,z-.45}:P{x,y0+2.2,z+.45},s<0?0:M_PI);}
            for(double y:{y0+.02,y1-1.9})b.box(x0,x1,y,y+.45,s<0?z-.95:z+.6,s<0?z-.6:z+.95,trim);b.box(x0+1,x1-1,y0+H*.5-.3,y0+H*.5,s<0?z+.8:z-4.4,s<0?z+4.4:z-.8,Timber);for(double x=x0+2;x<x1-7;x+=6)b.place(kit.lib.rail,{x,y0+H*.5,s<0?z+4.3:z-4.4});}
        const double c=(z0+z1)/2;b.box(x0+4,x1-4,y0,y1-.7,c-.7,c+.7,wall);for(double x=x0+7;x<x1-5;x+=9.5)for(int s:{-1,1}){b.box(x-.6,x+.6,y0,y1-.7,s<0?c-2.:c+.7,s<0?c-.7:c+2.,trim);Houses2::hood(b,{x+4,y0+H*.62,c+s*3.4},.24,Copper);b.rod({x+4,y0+H*.62+.4,c+s*3.4},{x+4,y1-.7,c+s*3.4},.02,Dark);}
    }
    // A garden over the whole field: wide troughs with trees, a path between them, water in the middle.
    void park(Build& b,Dice& d,double x0,double x1,double y,double z0,double z1){
        b.box(x0,x1,y-.6,y,z0,z1,Pave);under(b,x0,x1,y-.1,z0,z1);for(double z:{z0+.12,z1-.12})for(double x=x0;x<x1-.5;x+=6)b.place(kit.lib.rail,{x,y,z},0,std::min(6.,x1-x)/6,1,1);const double c=(z0+z1)/2;b.box(x0+6,x1-6,y,y+.5,c-1.6,c+1.6,Granite);
        for(int s:{-1,1})for(double x=x0+2;x<x1-8;){const double w=d.of(6,13),a=c+s*3.6,e=c+s*((z1-z0)/2-2.2);const double q=std::min(w,x1-2-x);b.box(x,x+q,y,y+.8,std::min(a,e),std::max(a,e),Ashlar);b.bed(x+.3,x+q-.3,y+.78,std::min(a,e)+.3,std::max(a,e)-.3,1.2,30,.7,.8,true);for(int i=0;i<1+int(q/4);++i){const double g=d.of(.8,1.6);b.place(green[int(d.of(0,1.99))],{x+d.of(1,q-1),y+.7,d.of(std::min(a,e)+1,std::max(a,e)-1)},d.of(0,6),g,g*1.1,g);}if(d.odds(.7))b.place(green[2],{x+q/2,y+.6,s<0?z0+.1:z1-.1},0,q/5,d.of(.6,1.5),1);x+=q+d.of(1.8,3);}
    }
    // A quarter between y0 and y1 round a court of open air. Decks are whole storeys of 4 m apart, so the stairs in the court fit.
    void court(Build& b,Dice& d,double x0,double x1,double y0,double y1,double z0,double z1,double full,int epoch,double ragged,bool dense=false){
        const double Zd=z1-z0,D=Zd>70?25:std::min(17.5,(Zd-9)/2);std::vector<Gap> gaps;const double w=x1-x0;for(int i=0;i<1+int(w/70);++i){const double n=1+int(w/70),c=x0+w*(i+d.of(.2,.8))/n,h=d.of(4,8);if(!dense)gaps.push_back({c-h,c+h});}
        const bool lowest=bottom;filled=dense;const double sx=x0+w*d.of(.25,.7);double y=y0;int level=0;while(y1-y>7){const double h=Storey*std::clamp(int(d.of(2,4.3)),2,int((y1-y)/Storey)>=2?int((y1-y)/Storey):2),a=d.of(0,ragged),e=d.of(0,ragged),f=d.of(0,ragged*.6),g=d.of(0,ragged*.6);
            bottom=lowest&&!level;const bool front=d.odds(.93),back=d.odds(.86);if(front)strip(b,d,x0+a,x1-e,y,z0+f,z0+D,h-1.9,-1,gaps,full,epoch);if(back)strip(b,d,x0+e,x1-a,y,z1-D,z1-g,h-1.9,1,gaps,full,epoch);
            const double c0=z0+D,c1=z1-D,cm=(c0+c1)/2;if(Zd>70)for(int s:{-1,1})if(d.odds(.7)){const double X=s<0?x0+a:x1-e-22;++decks;b.box(X,X+22,y-.5,y,c0,c1,Pave);under(b,X,X+22,y,c0,c1);for(double q:{X+.12,X+21.88})for(double z=c0;z<c1-.5;z+=6)b.place(kit.lib.rail,{q,y,std::min(z+6,c1)},M_PI/2,1,1,1);
                for(double z=c0+2;z<c1-9;){const double l=d.of(6,13);if(d.odds(full))house(b,d,X+(s<0?8.6:13.4),y,z+l/2,s<0?M_PI/2:-M_PI/2,l-.1,10,std::min(h-2.8,3.3*(1+int(d.of(0,3)))),epoch);z+=l;}}
            // stairs in the court, landings to both strips, one covered bridge; never in the same place twice
            if(y+h<y1-7||d.odds(.4)){const int n=int(std::lround(h/8));for(int i=0;i<std::max(1,n);++i)b.place(flight,{sx,y+h*i/std::max(1,n),c0+1.9},0,1,h/8/std::max(1,n),1);b.box(sx-5.4,sx-3.8,y-.2,y,c0-.2,c0+3.3,Pave);b.place(kit.lib.rail,{sx-5.35,y,c0+3.3},M_PI/2,.55,1,1);}
            if(front&&back&&c1-c0>5&&c1-c0<30){const double bx=x0+w*d.of(.1,.9);const P at=b.at;const double yaw=b.yaw;b.at=at+b.turn({bx,y,cm});b.yaw=yaw+M_PI/2;kit.kit.bridge(b,d,(c1-c0)/2+.3,1.5,-.36,3.);b.at=at;b.yaw=yaw;}
            y+=h;++level;}
        bottom=false;
    }
    void frontier(Build& b,Dice& d,const Bay& f,double y0,double y1,int n,double r,double r1,double full,bool foot){      // one body: pylons, ribs, belts, quarters
        const int m=2;const double h=(y1-y0)/n,x0=f.x0()+r+.3,x1=f.x1()-r-.3,z0=f.z0()+r+.3,z1=f.z1()-r-.3,w=(x1-x0)/m;const int sick=int(d.of(0,2.99))*2+int(d.of(0,1.99));int id=0;
        for(int i=0;i<=m;++i)for(double z:{z0,z1}){const double less=foot?0:d.of(0,1)<.35?d.of(4,16):0;mast(b,d,x0+w*i,z,y0,y1-less,r,r1,foot?1:0,foot&&id==sick?3:0,foot?99:int(.8*(y1-y0)/Module));++id;}
        if(foot)for(double x:{x0,x1})mast(b,d,x,(z0+z1)/2,y0,y1,r,r1,1);
        const int gone=std::min(n-1,1+n/4)*m+(now->vx>0?m-1:0);
        for(int j=0;j<n;++j){const double u=y0+h*j,v=u+h,q=r+(r1-r)*(j+.5)/n;const double top=v-(j+1==n?1.5:0);
            for(int i=0;i<m;++i){const double a=x0+w*i+q,e=x0+w*(i+1)-q;for(int s:{-1,1}){const double z=s<0?z0:z1;
                    if(foot&&j==0){const double rise=std::min((e-a)*.62,h*.58),line=top-8.5-rise;b.arch((a+e)/2,z,line,top-7.5,(e-a)/2+.1,2.,(e-a)/2-.6,rise,Kit::Rise,Ashlar);for(int k:{-1,1})b.tube({(a+e)/2+k*((e-a)/2-.7),line-6,z+s*2.1},{(a+e)/2+k*((e-a)/2-.7),line+rise*.8,z+s*2.1},{(a+e)/2,top-8.6,z+s*2.1},.7,Granite);}
                    else rib(b,a+.8,e-.8,z,u,u+h*d.of(.16,.34),top-8,foot?1.5:.95,foot||j%3==1?Rust:Copper,0,foot?2.4:1.7);
                    belt(b,d,a,e,z-s*0+(s<0?-r+.4:r-.4),top-7.2,0,s,foot?0:1);}
                // half of one field came later or was never built: only its ribs stand
                if(j*m+i==gone){if(!foot){b.box(a-1,e+1,u-.5,u,z0+q+4,z1-q-4,Dark);under(b,a-1,e+1,u,z0+q+4,z1-q-4);const double px=(a+e)/2,pz=now->vz>0?z1-q-5:z0+q+5;b.place(kit.kit.pad,{px,u+1.2,pz},now->vz>0?0:M_PI);}continue;}
                if(!d.odds(full*(1-.3*double(j)/n)))continue;const double za=foot?z0+q*.4+5.4:z0+2.4,ze=foot?z1-q*.4-5.4:z1-2.4,high=u+Storey*int(h*(d.odds(.3)?d.of(.55,.68):d.of(.80,.89))/Storey);const double kind=foot?.2:d.of(0,1);bottom=j==0;
                if(kind<.46)court(b,d,a+.2,e-.2,u,high,za,ze,.97,foot?2:3+j%3,foot?3:1.2,!foot||j==0);
                else if(kind<.74){const double H=Storey*int(d.of(5,9.9));hall(b,d,a+.2,e-.2,u,u+H,za,ze,j%2?Brick:Lime,j%2?Granite:Copper);if(high-u-H>12)court(b,d,a+2,e-2,u+H+.05,high,za+1,ze-1,.93,3+j%3,3,true);else park(b,d,a+1,e-1,u+H+.6,za,ze);}
                else if(kind<.88){park(b,d,a+.5,e-.5,u+.6,za,ze);if(d.odds(.6))court(b,d,a+w*.08,e-w*.08,u+h*.45,high,za,ze,.95,4,2,true);}
                else court(b,d,a+.4,e-.4,u,u+Storey*int(h*.45/Storey),za,ze,.86,3+j%3,4);
                if(d.odds(.45)){b.place(kit.kit.hang[int(d.of(0,2.99))],{(a+e)/2+d.of(-w*.15,w*.15),u-14-d.of(0,5),z0+q+7},0,1,.42,1);}}
            for(double x:{x0,x1}){const int s=x==x0?-1:1;if(foot){const double c=(z0+z1)/2;for(int k:{0,1}){const double a=(k?c:z0)+q,e=(k?z1:c)-q;if(j==0){const double rise=std::min((e-a)*.62,h*.58),line=top-8.5-rise;b.arch(x,(a+e)/2,line,top-7.5,(e-a)/2+.1,2.,(e-a)/2-.6,rise,Kit::Rise,Ashlar,M_PI/2);}else rib(b,a+.8,e-.8,x,u,u+h*.3,top-8,1.4,SheetSlate,1,2.);belt(b,d,a,e,x+s*(r-.4),top-7.2,1,s,0);}}
                else{const double a=z0+q,e=z1-q;if(e-a>8){rib(b,a+.5,e-.5,x,u,u+h*.4,top-8,.8,j%3==1?Rust:Copper,1,1.3);belt(b,d,a,e,x+s*(r-.4),top-7.2,1,s,1);}}}
        }
    }
    void w_ladder(Build& b,Dice& d,const Plan& p){
        small();const Bay &f=p.box[0],&t=p.box[1],&s=p.box[2],&k=p.box[3];const double r=6.6,base=34;
        // The plan's piers are open towers down to the street; one of them has been rebuilt in brick.
        size_t worst=0;for(size_t i=1;i<p.pier.size();++i)if(p.pier[i].foot<p.pier[worst].foot)worst=i;
        for(size_t i=0;i<p.pier.size();++i){const Pier& q=p.pier[i];mast(b,d,q.x,q.z,q.foot+1.4,0,q.half*.98,q.half*.86,i==worst?0:1,i==worst?4:0);b.box(q.x-q.half,q.x+q.half,-1.2,0,q.z-q.half,q.z+q.half,Cast);}
        std::vector<P> node;for(double x:{f.x0()+r+.3,f.x,f.x1()-r-.3})for(double z:{f.z0()+r+.3,f.z1()-r-.3})node.push_back({x,base,z});for(double x:{f.x0()+r+.3,f.x1()-r-.3})node.push_back({x,base,f.z});spread(b,p,node,Concrete,3.4);
        for(const P& q:node){b.loft(base-3.2,base,{q.x,q.z,3.8,3.8,1},{q.x,q.z,r,r,1},Granite);}
        frontier(b,d,f,base,f.hi[0],2,r,r,.95,true);frontier(b,d,t,f.hi[0],t.hi[0],8,4.8,3.1,.86,false);frontier(b,d,s,f.hi[0],s.hi[0],6,4.8,3.3,.84,false);
        // The roof of the foot is a square with trees under the blades: open strips, never one closed slab.
        for(const Bay* q:{&t,&s}){const double y=f.hi[0];for(int e:{-1,1}){const double z=q->z+e*q->hz*.52;b.box(q->x0(),q->x1(),y-.5,y,z-5,z+5,Pave);under(b,q->x0(),q->x1(),y,z-5,z+5);for(double x=q->x0()+8;x<q->x1()-8;x+=d.of(9,19)){b.box(x-2,x+2,y,y+.6,z-1.6,z+1.6,Ashlar);b.bed(x-1.9,x+1.9,y+.58,z-1.5,z+1.5,1.1,20,.5,.8);b.place(green[int(d.of(0,1.99))],{x,y+.55,z},d.of(0,6),d.of(.9,1.5),d.of(.9,1.6),d.of(.9,1.5));}}}
        const bool low=t.z<s.z;const double a=low?t.z1():t.z0(),e=low?s.z0():s.z1(),lo=std::min(a,e),hi=std::max(a,e);
        // The plan's bridge town, and below and above it the covered bridges people added; ropes from blade to blade.
        court(b,d,k.x0(),k.x1(),k.lo[0],k.lo[0]+Storey*int((k.hi[0]-k.lo[0])/Storey),lo,hi,.8,3,2);
        for(double q:{.17,.31,.61}){const double y=f.hi[0]+(t.hi[0]-f.hi[0])*q,x=t.x+(q<.3?18:q<.5?-31:7);if(y>s.hi[0]-20)continue;const P at=b.at;const double yaw=b.yaw;b.at=at+b.turn({x,y,(lo+hi)/2});b.yaw=yaw+M_PI/2;kit.kit.bridge(b,d,(hi-lo)/2+6,2.4,-.36,4.2);b.at=at;b.yaw=yaw;}
        for(int i=0;i<9;++i){const double x=k.x0()+(k.x1()-k.x0())*(i+.5)/9;b.tube({x,t.hi[0]-8-9*i,a},{x,(t.hi[0]+s.hi[0])/2-24-6*i,(a+e)/2},{x,s.hi[0]*(1-.018*i)-9,e},.16,Dark);}
        // Lifts: in every blade two shafts up the inside of its pylons, winch houses on top. None goes down to the street: the plan has no free place for it yet.
        for(const Bay* q:{&t,&s})for(int u:{-1,1}){const double x=q->x+u*8.5,z=q->z+(q==&t?1:-1)*(q->hz-13)*(low?1:-1);const P at=b.at;b.at=at+b.turn({x,0,z});const double top=q->hi[0]-9;kit.kit.lift(b,d,0,f.hi[0]+.2,f.hi[0]+.2+4*int((top-f.hi[0])/4),4);b.at=at;}
        for(const Bay* q:{&t,&s})for(int i=0;i<5;++i){const double x=q->x+(i-2)*q->hx*.42,z=q->z0()+4.9;b.place(i%2?kit.kit.old.mast:kit.kit.old.tank,{x,q->hi[0]-1.5,z},d.of(0,6));}
    }
