#pragma once
// What people do on large roofs. The kit already puts domes, barrels, awnings, tanks and beds there; this fills what stays empty.
// The free areas of every stored house type are found once, by rays from above, when the kit is built. So nothing stands inside something else, and a house is the same from everywhere.
// Included by newtown.hpp, after houses.hpp.
namespace civ {
struct Roofs {
    enum Use {Washing,Solar,Seats,Fuel,Tanks,Bench,Beds,Rack,Uses};
    struct Area {double x0,x1,z0,z1,y;};                                  // in the type's own frame: x along the front, z from the front inwards
    static inline bool on=true;                                          // off: for "before" measurements
    static constexpr double cell=.4,wide=2.8,deep=2.2;                    // every use stands in the middle of 2.8 x 2.2 m, its front to -z; Solar in 2.2 x 2.2
    int part[Uses][2];std::vector<std::vector<Area>> area;
    // Largest free rectangles of one type, each less a strip to walk on.
    static std::vector<Area> survey(const Forest& f,int part,double x0,double x1,double z0,double z1){
        const int nx=int((x1-x0)/cell),nz=int((z1-z0)/cell);std::vector<Area> r;if(nx<4||nz<4)return r;const double top=f.part[size_t(part)].box.hi.y+1,sx=(x1-x0)/nx,sz=(z1-z0)/nz;const auto at=[&](int a,int b){return size_t(b*nx+a);};
        std::vector<double> y(size_t(nx*nz),-1e9);std::vector<char> up(size_t(nx*nz),0);std::map<int,int> level;
        for(int b=0;b<nz;++b)for(int a=0;a<nx;++a){Found h;h.t=1e9;if(!f.trace(part,{x0+(a+.5)*sx,top,z0+(b+.5)*sz},{0,-1,0},0,h))continue;y[at(a,b)]=top-h.t;up[at(a,b)]=h.n.y>.98;if(up[at(a,b)]&&top-h.t>2.5)++level[int(std::floor((top-h.t)*20+.5))];}
        int best=0,most=0;for(const auto& q:level)if(q.second>most)most=q.second,best=q.first;if(!most)return r;const double roof=best*.05;
        std::vector<char> free(size_t(nx*nz),0);for(size_t i=0;i<free.size();++i)free[i]=up[i]&&std::abs(y[i]-roof)<.06;
        for(int turn=0;turn<6;++turn){std::vector<int> high(size_t(nx),0);double size=0;int a0=0,a1=0,b0=0,b1=0;
            for(int b=0;b<nz;++b){for(int a=0;a<nx;++a)high[size_t(a)]=free[at(a,b)]?high[size_t(a)]+1:0;for(int a=0;a<nx;++a){int low=high[size_t(a)];for(int e=a;e<nx&&low;++e){low=std::min(low,high[size_t(e)]);const double w=(e-a+1)*sx,d=low*sz;if(std::min(w,d)>=1.9&&w*d>size+1e-6)size=w*d,a0=a,a1=e+1,b0=b+1-low,b1=b+1;}}}
            if(size<5.5)break;r.push_back({x0+a0*sx+.12,x0+a1*sx-.12,z0+b0*sz+.12,z0+b1*sz-.12,roof});for(int b=b0;b<b1;++b)for(int a=a0;a<a1;++a)free[at(a,b)]=0;}
        return r;
    }
    void add(const Forest& f,int part_,double x0,double x1,double z0,double z1,bool bare){area.push_back(bare?std::vector<Area>{}:survey(f,part_,x0,x1,z0,z1));}
    explicit Roofs(Library& lib){Build b;Dice d(90417);
        const auto leg=[&](double x,double z,double y0,double y1,double r,int m){b.box(x-r,x+r,y0,y1,z-r,z+r,m);};
        for(int v=0;v<2;++v){
            // Washing: three lines between two trestles, a basket and a stool below.
            for(int e:{-1,1}){for(int k:{-1,1})b.rod({e*1.3,0,k*.75},{e*1.3,1.95,k*.62},.028,v?Rust:Timber);b.rod({e*1.3,1.95,-.85},{e*1.3,1.95,.85},.024,v?Rust:Timber);b.rod({e*1.3,.5,-.72},{e*1.3,.5,.72},.018,Dark);}
            for(int k=-1;k<2;++k){const double z=.62*k;b.rod({-1.3,1.93,z},{1.3,1.93,z},.005,Bone);double x=-1.15;while(x<1.){const double w=d.of(.16,.62),l=d.of(.35,1.15);if(d.odds(.78))b.box(x,x+w,1.94-l,1.945,z-.006,z+.006,(const int[]){Wool,Bone,Indigo,Clay,Saffron}[int(d.of(0,4.999))]);x+=w+d.of(.04,.22);}}
            b.loft(0,.28,{.55,-.95,.24,.18,.06},{.55,-.95,.30,.23,.07},Timber);part[Washing][v]=lib.f.add(b.take());
            // Solar panels: two leaning tables on an iron frame, cells as a raised grid, a cable to the roof's edge. They lean to -z.
            for(int k=0;k<2;++k){const double z=-.55+1.1*k,a=v?.52:.38,c=std::sqrt(1-a*a);const P mid{0,.32+.45*a,z};const P run{0,a,c},out{0,c,-a};const auto lay=[&](P p,P h,int m){Solid& q=b.put(Box,p,h,m);q.u={1,0,0};q.v=out;q.w=run;};lay(mid,{1.05,.018,.46},Dark);lay(mid-out*.03,{1.09,.016,.50},Hull);for(int i=0;i<=6;++i)lay(mid+P{-1.05+.35*i,0,0}+out*.020,{.007,.004,.46},Bronze);for(int i=0;i<=3;++i)lay(mid+run*(-.46+.307*i)+out*.020,{1.05,.004,.007},Bronze);
                for(int e:{-1,1}){leg(e*.9,z+.38*c,0,mid.y+.36*a,.02,Rust);leg(e*.9,z-.38*c,0,mid.y-.40*a,.02,Rust);b.box(e*.9-.09,e*.9+.09,0,.05,z-.5,z+.5,Concrete);}}
            b.pipe({{1.0,.2,-.5},{1.09,.03,-.4},{1.09,.03,1.05}},.014,Dark,.05);part[Solar][v]=lib.f.add(b.take());
            // Seats round a low table behind a wind screen, a rug, cups; a stove instead of the third bench in the second one.
            b.box(-1.1,1.1,0,.015,-.85,.85,v?Indigo:Clay);b.box(-1.0,1.0,.015,.02,-.75,.75,v?Wool:Saffron);b.box(-.48,.48,.30,.35,-.30,.30,Timber);for(int e:{-1,1})for(int k:{-1,1})leg(e*.42,k*.24,0,.30,.025,Timber);for(int i=0;i<4;++i)b.drum(-.32+.21*i,.1*(i%2)-.05,.35,.42,.035,.035,i%2?Bone:Copper);
            b.box(-.85,.85,.36,.41,.52,.95,Timber);for(double x:{-.75,.75})b.box(x-.03,x+.03,0,.36,.55,.92,Timber);b.box(-.80,.80,.41,.50,.54,.92,v?Saffron:Wool);for(int i=0;i<11;++i)b.box(-1.3+.24*i,-1.09+.24*i,.05,1.55+.05*(i%3),1.0,1.03,Timber);for(double y:{.35,1.25})b.box(-1.32,1.34,y,y+.07,1.03,1.07,Timber);for(double x:{-1.25,1.25})leg(x,1.05,0,1.7,.035,Timber);
            if(v){b.drum(-1.0,-.35,.12,.62,.19,.19,Rust);for(int i=0;i<3;++i)b.rod({-1.0+.14*sure::cos(2.1*i),0,-.35+.14*sure::sin(2.1*i)},{-1.0+.14*sure::cos(2.1*i),.14,-.35+.14*sure::sin(2.1*i)},.016,Dark);b.drum(-1.0,-.35,.62,1.75,.055,.055,Dark);b.drum(-1.0,-.35,1.72,1.80,.10,.10,Rust);}else{b.box(-1.18,-.82,.36,.41,-.6,.4,Timber);for(double z:{-.5,.3})b.box(-1.15,-.85,0,.36,z-.03,z+.03,Timber);}
            part[Seats][v]=lib.f.add(b.take());
            // Fuel: cut turf, or bundles of brushwood, on battens under a sheet held down with stones.
            for(double z:{-.5,.0,.5})b.box(-1.2,1.2,0,.08,z-.05,z+.05,Timber);
            if(!v){for(int j=0;j<7;++j){double x=-1.15+.09*(j%2);while(x<1.0-.03*j){const double w=d.of(.22,.32);const double z0=-.55+d.of(0,.05),z1=.55-d.of(0,.05);const int wood=d.odds(.7)?Bark:Earth;b.box(x,x+w-.015,.08+.13*j,.205+.13*j,z0,z1,wood);x+=w;}}}
            else for(int j=0;j<4;++j)for(int i=0;i<6-j;++i){const double x=-1.0+.2*j+.4*i,y=.25+.31*j;const double z0=-.62+d.of(0,.1),z1=.62-d.of(0,.1);b.rod({x,y,z0},{x,y,z1},.17,Bark);for(double z:{-.3,.3}){Solid& q=b.put(Cylinder,{x,y,z},{.178,.012,.178},Wool);q.v={0,0,1};q.u={1,0,0};q.w={0,-1,0};}}
            {const double y=v?1.50:1.02;b.loft(y,y+.03,{0,0,1.15,.66,.05},{0,0,1.12,.62,.05},Rust);for(int i=0;i<4;++i)b.put(Oval,{-.85+.55*i,y+.08,.15*((i*7)%3-1)},{.13,.07,.10},Granite);for(double x:{-1.24,1.24})for(double z:{-.4,.4})leg(x,z,0,y-.05,.03,Timber);}
            part[Fuel][v]=lib.f.add(b.take());
            // Water: two tanks of different age on a frame, or one lying drum; a tap over a bucket.
            if(!v){for(double z:{-.55,.55})b.box(-1.25,1.25,.38,.46,z-.05,z+.05,Rust);for(double x:{-1.2,0.,1.2})for(double z:{-.55,.55})leg(x,z,0,.38,.04,Rust);b.drum(-.65,0,.46,1.75,.55,.55,Copper);b.drum(-.65,0,1.75,1.80,.58,.58,Dark);b.drum(.62,.05,.46,1.45,.46,.46,Hull);for(double y:{.75,1.15})b.drum(.62,.05,y,y+.04,.475,.475,Rust);b.pipe({{-.1,.7,0},{.05,.7,0},{.18,.7,0}},.03,Copper,.04);b.pipe({{.62,.6,-.40},{.62,.6,-.72},{.62,.42,-.72}},.022,Copper,.06);b.loft(0,.27,{.62,-.78,.12,.12,.1},{.62,-.78,.16,.16,.13},Plate);}
            else{Solid& q=b.put(Cylinder,{0,.95,.05},{.56,1.15,.56},Plate);q.v={1,0,0};q.u={0,0,1};q.w={0,1,0};for(double x:{-.85,.85}){Solid& p=b.put(Cylinder,{x,.95,.05},{.575,.03,.575},Rust);p.v={1,0,0};p.u={0,0,1};p.w={0,1,0};b.box(x-.08,x+.08,0,.55,-.45,.55,Timber);}b.drum(.2,.05,1.48,1.62,.14,.14,Dark);b.pipe({{-1.0,.55,-.35},{-1.0,.55,-.75},{-1.0,.38,-.75}},.022,Copper,.06);b.loft(0,.27,{-1.0,-.80,.12,.12,.1},{-1.0,-.80,.16,.16,.13},Hull);}
            part[Tanks][v]=lib.f.add(b.take());
            // A workplace under a lean-to: bench, vice, tools on the back boards, what is being mended before it.
            for(int e:{-1,1}){leg(e*1.3,.95,0,2.35,.04,Timber);leg(e*1.3,-.75,0,2.0,.04,Timber);b.rod({e*1.3,2.0,-.85},{e*1.3,2.38,1.0},.035,Timber);}{Solid& q=b.put(Box,{0,2.24,.07},{1.42,.02,.98},v?Rust:Cloth);const double a=.2,c=std::sqrt(1-a*a);q.v={0,c,-a};q.w={0,a,c};q.u={1,0,0};}
            for(int i=0;i<6;++i)b.box(-1.26+.42*i,-.86+.42*i,.55,1.75,.96,.985,Timber);b.box(-1.15,1.15,.80,.87,.35,.93,Timber);for(double x:{-1.05,1.05})for(double z:{.42,.86})leg(x,z,0,.80,.04,Timber);b.box(-1.1,1.1,.22,.26,.40,.90,Timber);for(int i=0;i<7;++i)b.rod({-1.0+.3*i,1.62,.94},{-1.0+.3*i,1.62-d.of(.2,.45),.94},.014,i%2?Dark:Rust);b.box(.75,.95,.87,1.05,.36,.52,Dark);b.rod({.85,.96,.20},{.85,.96,.37},.014,Bronze);b.box(-.8,-.35,.87,1.02,.50,.80,v?Saffron:Coat);b.box(-.1,.35,.26,.52,.45,.85,Plate);
            if(v){b.rod({-.6,.33,-.55},{-.6,.33,-.45},.33,Dark);b.rod({.5,.33,-.35},{.5,.33,-.25},.33,Dark);b.rod({-.6,.33,-.5},{.5,.62,-.3},.02,Rust);}else{b.box(-.7,.1,0,.42,-.75,-.25,Timber);b.box(-.66,.06,.42,.50,-.70,-.30,Bone);}
            part[Bench][v]=lib.f.add(b.take());
            // Beds of low cold-hardy plants in boxes of two heights, a watering can between them.
            for(int k:{-1,1}){const double y=k>0?.62:.42,z=k*.62;for(int e:{-1,1}){b.box(-1.3,1.3,.06,y,z+e*.38-.02,z+e*.38+.02,v?Timber:Rust);b.box(e*1.28-.02,e*1.28+.02,.06,y,z-.38,z+.38,v?Timber:Rust);b.box(e*1.0-.06,e*1.0+.06,0,.06,z-.36,z+.36,Dark);}b.box(-1.26,1.26,.06,y-.07,z-.36,z+.36,Earth);b.bed(-1.24,1.24,y-.07,z-.34,z+.34,y-.14,3.,k>0?.3:.6,.7);}b.drum(.4,0,0,.24,.11,.11,Copper);b.rod({.5,.08,0},{.74,.26,0},.014,Copper);part[Beds][v]=lib.f.add(b.take());
            // A drying rack: trays of fruit, or skeins of dyed wool.
            for(int e:{-1,1})for(int k:{-1,1})leg(e*1.2,k*.6,0,1.45,.03,Timber);if(!v)for(int j=0;j<3;++j){const double y=.45+.42*j;for(int e:{-1,1}){b.box(-1.25,1.25,y,y+.07,e*.6-.02,e*.6+.02,Timber);b.box(e*1.22-.02,e*1.22+.02,y,y+.07,-.6,.6,Timber);}b.box(-1.2,1.2,y+.01,y+.02,-.58,.58,Cloth);for(int i=0;i<9;++i)for(int q=0;q<4;++q)if(d.odds(.72))b.put(Oval,{-1.05+.26*i+d.of(-.04,.04),y+.045,-.42+.28*q+d.of(-.04,.04)},{.085,.028,.07},j==0?Clay:j==1?Saffron:Olive);}
            else for(int k=0;k<3;++k){const double z=-.6+.6*k;b.rod({-1.25,1.42,z},{1.25,1.42,z},.02,Timber);for(int i=0;i<9;++i){const double l=d.of(.55,.95);b.box(-1.12+.26*i,-.97+.26*i,1.43-l,1.45,z-.045,z+.045,(const int[]){Saffron,Clay,Indigo}[(i/3+k)%3]);}}
            part[Rack][v]=lib.f.add(b.take());
        }
    }
    // One house: front in the middle of its street side, spin of its frame, the type's scale. turn: spin of the lot itself, so that panels lean to the noon sun.
    // The sun at noon stands at (-.108, -.994) in the lots' chart (x, z), calculated from the planet's axis; not yet checked by shadows in a picture.
    void put(Build& b,size_t type,P front,double spin,double sx,double sy,double sz,unsigned seed,double turn)const{
        if(!on||type>=area.size())return;Dice g(uint64_t(seed)*48271+77);const double C=sure::cos(spin),E=sure::sin(spin);int last=-1;
        for(const Area& q:area[type]){const double W=(q.x1-q.x0)*sx,D=(q.z1-q.z0)*sz;const int nx=std::max(1,int((W+.5)/3.4)),nz=std::max(1,int((D+.5)/2.9));const double px=W/nx,pz=D/nz,fx=std::min(1.,(px-.1)/wide),fz=std::min(1.,(pz-.1)/deep);if(fx<.66||fz<.72)continue;std::vector<int> row(size_t(nx),-1);
            for(int j=0;j<nz;++j)for(int i=0;i<nx;++i){int k=int(g.of(0,Uses-.001));const int v=int(g.of(0,1.999));const double jx=g.of(-1,1),jz=g.of(-1,1);const unsigned id=unsigned(g.next());for(int t=0;t<Uses&&(k==last||k==row[size_t(i)]||(k==Solar&&(fx<.8||fz<1)));++t)k=(k+3)%Uses;last=row[size_t(i)]=k;
                const double x=q.x0*sx+px*(i+.5)+jx*std::max(0.,(px-wide)/2-.35),z=q.z0*sz+pz*(j+.5)+jz*std::max(0.,(pz-deep)/2-.35);double own=j==0&&nz>1?M_PI:0;if(k==Solar)own=std::round((.1086-turn-spin)/(M_PI/2))*(M_PI/2);
                b.place(part[k][v],front+P{C*x+E*z,q.y*sy,C*z-E*x},spin+own,k==Solar?1:fx,1,k==Solar?1:fz,id);}}
    }
};
}
