    // FINS: the gate. Standing walls pierced by arches, cast in lifts of 4 m; every storey of arches steps back a little, the town hangs in the slots between.
    // The walls stand 3.4 m inside the plan's box: that depth belongs to stairs, galleries, capsules and pipes on their outer faces.
    int skinOf[4][5]={{-1}},crownPart=-1,plainOf[4][4],smallOf[4][3],doorOf[4];
    static int stage(int storey){return storey==0?0:storey==1?3:storey==2?1:2;}      // four building stages, each in its own stone: granite, ashlar, limestone, cast
    static int stone(int m){static const int k[4]={Granite,Lime,Concrete,Ashlar};return k[m];}
    int skin(int m,int v,Dice& d){return v?skinOf[m][v]:plainOf[m][int(d.of(0,3.2))];}      // quiet wall: three kinds in turn, the fourth is the damp one under ledges (seldom elsewhere)
    // Hewn masonry with open joints: courses of about 1.3 m, blocks of 1.4 to 2.8 m, every one a little further out or in. kind 1: an old hole closed with brick, 2: new pale stones with iron cramps, 3: damp, darker stones running down from the top.
    // PERI_CIV_FINSTONE=1: one stone per stage, and every repair has its reason. kind 1: a window walled up with small stones between its old lintel and sill; kind 2: a crack that climbs from course to course, held by iron cramps.
    static bool repairs(){static const bool on=[]{const char* f=std::getenv("PERI_CIV_FINSTONE");return f&&*f=='1';}();return on;}
    static void repaired(Build& b,double x,double w,double y,double h,double out,int wall,int kind,int j,double x0,double y0,int n,double px){
        const double e=x+w,wide=1.5,p=std::max(x0+1.,px),q=p+wide;
        const int low=std::max(1,n/2-1);
        const bool shut=kind==1&&n>=5&&(j==low||j==low+1);
        if(!shut||e<p||x>q)b.box(x+.02,e-.02,y+.02,y+h-.02,-out,.1,wall);
        else{
            if(p-x>.12)b.box(x+.02,p-.01,y+.02,y+h-.02,-out,.1,wall);
            if(e-q>.12)b.box(q+.01,e-.02,y+.02,y+h-.02,-out,.1,wall);
        }
        if(shut&&x<=p&&e>p){                                             // once per course: the filling
            Dice f(unsigned(std::llround(p*1000))*31u+unsigned(j)*97u+unsigned(n));
            const int rows=std::max(1,int(std::lround(h/.3)));
            for(int r=0;r<rows;++r)for(double u=p;u<q-.01;){
                double g=f.of(.3,.55);
                if(q-u-g<.22)g=q-u;
                b.box(u+.008,u+g-.008,y+h*r/rows+.008,y+h*(r+1)/rows-.008,-f.of(.015,.05),.1,wall);
                u+=g;
            }
            if(j==low)b.box(p-.22,q+.22,y-.10,y+.09,-.29,.1,wall);
            else b.box(p-.38,q+.38,y+h-.03,y+h+.34,-.25,.1,wall);
        }
        const double crack=p+.6+.42*std::abs(((j*7)%5)-2)+(y-y0)*.22;
        if(kind==2&&j%2==0&&crack>x+.5&&crack<e-.5)for(int k:{-1,1})b.rod({crack+k*.03-.24,y+h*(.5+.22*k),-out-.015},{crack+k*.03+.24,y+h*(.5+.22*k),-out-.015},.022,Rust);
        if(kind==2&&crack>x+.1&&crack<e-.1)b.box(crack-.012,crack+.012,y+.02,y+h-.02,-out-.004,-out+.02,Dark);
    }
    void courses(Build& b,Dice& d,double x0,double x1,double y0,double y1,int m,int kind){
        const int wall=stone(m),damp=m==0?Cast:m==2?Cast:Granite,n=std::max(1,int(std::lround((y1-y0)/1.33)));const double h=(y1-y0)/n,px=d.of(x0+1,x1-2.6),py=d.of(y0+1,y1-3.4);double run[3]={d.of(x0+.6,x1-.6),d.of(x0+.6,x1-.6),d.of(x0+.6,x1-.6)},far[3]={d.of(2,7),d.of(2,5),d.of(1.5,3.5)};
        for(int j=0;j<n;++j){double x=x0;const double y=y0+h*j;bool first=true;while(x<x1-.01){double w=d.of(1.4,2.8)*(first&&j%2?.55:1);first=false;if(x1-x-w<.9)w=x1-x;const double c=x+w/2,out=d.of(.10,.21);int mat=wall;const double g=d.of(0,1);
                if(g<.05)mat=Pale;if(kind==1&&c>px&&c<px+2.6&&y>py&&y<py+2.8)mat=Brick;if(kind==2&&g<.2)mat=Pale;if(kind==3)for(int k=0;k<3;++k)if(std::abs(c-run[k])<w/2+.25&&y1-y<far[k])mat=damp;
                if(repairs()){repaired(b,x,w,y,h,out,wall,kind,j,x0,y0,n,px);if(kind==0&&d.odds(.05))b.box(c-.09,c+.09,y+h*.4,y+h*.4+.18,-out-.01,-out+.01,Dark);x+=w;continue;}
                b.box(x+.02,x+w-.02,y+.02,y+h-.02,-out,.1,mat);if(kind==2&&mat==Pale&&w>1.2)for(int e:{-1,1})b.rod({c+e*(w/2-.22),y+h*.5,-out-.015},{c+e*(w/2+.18),y+h*.5,-out-.015},.028,Rust);if(kind==0&&d.odds(.05))b.box(c-.09,c+.09,y+h*.4,y+h*.4+.18,-out-.01,-out+.01,Dark);x+=w;}}
    }
    void skins(){
        if(crownPart>=0)return;small();Build b;Dice d(3301);
        for(int m=0;m<4;++m){for(int v=0;v<4;++v){courses(b,d,-4,4,0,8,m,v);plainOf[m][v]=kit.lib.f.add(b.take());}for(int v=0;v<3;++v){courses(b,d,-2,2,0,4,m,v==1?2:0);smallOf[m][v]=kit.lib.f.add(b.take());}
            // a small door in the frame: frame, landing on consoles, rail, lamp, a few iron steps down
            courses(b,d,-4,4,0,8,m,0);b.place(kit.kit.old.wayside[0],{0,1.05,-.22});b.box(-2.1,2.1,.75,1.,-1.9,-.1,Pale);for(int e:{-1,1})b.tube({e*1.6,.75,-1.7},{e*1.6,.1,-1.3},{e*1.6,-.5,-.15},.13,stone(m));b.place(kit.lib.rail,{-2.1,1.,-1.8},0,4.2/6,1,1);Houses2::hood(b,{0,4.1,-.55},.12,Copper);b.box(-2.6,-2.2,1.05,1.5,-.8,-.3,Clay);b.place(green[2],{1.7,1.1,-1.85},0,.3,.35,.6);doorOf[m]=kit.lib.f.add(b.take());}
        for(int m=0;m<4;++m)for(int v=0;v<5;++v){const int wall=stone(m);         // 8 x 8 m of outer face: x along, y up, outside is -z. Real joints, so the lines are real shadow
            courses(b,d,-4,4,0,8,m,0);
            if(v==1){b.box(-4,4,3.75,4,-1.5,0,wall);b.box(-4,4,3.55,3.75,-1.3,-1.1,Rust);for(double x:{-3.,0.,3.})b.tube({x,3.7,-1.35},{x,2.6,-1.2},{x,2.2,-.15},.09,wall);b.place(kit.lib.rail,{-4,4,-1.45},0,8/6.,1,1);for(int i=0;i<2;++i)b.place(kit.kit.old.life[i?1:9],{-1.7+3.6*i,4.1,-.2});kit.kit.edge(b,-4,4,3.72,-1.42,0);b.box(1.2,2.8,4.,4.5,-.75,-.25,Clay);b.bed(1.3,2.7,4.5,-.7,-.3,.4,3.5,.5,.6,true);}
            if(v==2){const int hue[3]={Copper,Dark,Rust};for(int i=0;i<3;++i){b.rod({-2.6+.55*i,0,-.42},{-2.6+.55*i,8,-.42},.11+.05*i,hue[i]);for(double y:{1.6,5.6})b.box(-2.85+.55*i,-2.35+.55*i,y,y+.1,-.55,0,Dark);}for(int i=0;i<20;++i)b.rod({1.9,.2+.4*i,-.36},{2.4,.2+.4*i,-.36},.016,Rust);for(double x:{1.9,2.4})b.rod({x,0,-.36},{x,8,-.36},.026,Rust);}
            if(v==3){b.place(kit.kit.old.oriel[m%2],{-1.9,1.1,-.16});b.place(kit.kit.old.oriel[1-m%2],{1.9,4.7,-.16});b.place(kit.kit.old.life[5],{1.9,3.4,-.2});b.place(kit.kit.old.balcony[m%2],{-1.9,4.9,-.16});}
            if(v==4){b.place(flight,{0,0,-1.55});         // a stair tower one can read from afar: stone cheeks, a solid parapet and a slab at every landing
                for(int e:{-1,1}){b.box(e*3.85-.3,e*3.85+.3,0,8,-3.3,0,wall);b.box(e*3.85-.38,e*3.85+.38,7.7,8,-3.4,0,Pale);}for(double y:{0.,4.}){b.arch(0,-3.02,y+2.1,y+3.8,3.6,.16,3.1,1.35,Kit::Round,wall);b.box(-3.55,3.55,y+3.8,y+4,-3.25,-2.75,Pale);b.rod({-3.5,y+1.05,-3.05},{3.5,y+1.05,-3.05},.05,Bronze);b.box(-3.55,3.55,y,y+.35,-3.1,-2.95,wall);}for(double y:{3.8,7.8})for(int e:{-1,1})b.tube({e*3.3,y,-2.7},{e*3.3,y-1.3,-1.9},{e*3.3,y-1.7,-.1},.12,Rust);Houses2::hood(b,{0,3.2,-.9},.12,Copper);}
            skinOf[m][v]=kit.lib.f.add(b.take());}
        // The crown piece, 12 m long: an open arcade with a stepped ridge and plant troughs.
        for(int i=0;i<3;++i){b.arch(-4+4*i,0,2.8,5.2,2,1.1,1.45,1.5,Kit::Round,Concrete);for(int e:{-1,1})b.box(-4+4*i+e*1.45+(e<0?-.55:0),-4+4*i+e*1.45+(e<0?0:.55),0,2.8,-1.1,1.1,Concrete);}b.box(-6,6,5.2,5.6,-1.35,1.35,Cast);for(int i=0;i<4;++i)b.loft(5.6,6.9+.7*(i%3),{-4.5+3.*i,0,.9,.9,.1},{-4.5+3.*i,0,.35,.6,.1},Concrete);b.box(-5.6,-1,5.6,6.1,-1.2,-.7,Clay);b.bed(-5.5,-1.1,6.1,-1.15,-.75,.4,20,.3,.4,true);b.place(kit.lib.rail,{-6,0,-1.05},0,2,1,1);crownPart=kit.lib.f.add(b.take());
    }
    // One outer face of a fin's storey. k: along z from the middle; the panels leave the arch free.
    void face(Build& b,Dice& d,double x,int s,double zc,double w,double y,double line,double rise,double r,double top,int storey,double stair,double next,double duct){
        // Boxes, bays and galleries keep to the stair and the pipe shaft; the rest of the wall is quiet. The stair of a storey ends on a gallery that leads to the next storey's stair.
        const auto choose=[&](double z,double u,bool last){if(std::abs(z-stair)<=u*.5)return 4;if(last&&z>std::min(stair,next)-u*.5&&z<std::max(stair,next)+u*.5)return 1;if(std::abs(z-duct)<=u*.5)return 2;(void)d.next();return 0;};        // nothing scattered: beside stair and pipes the wall is quiet
        const int m=std::max(1,int(std::lround(w/8))),n=std::max(1,int((top-1.5-y)/8)),mm=stage(storey);const double u=w/m,h=(top-1.5-y)/n,spin=s<0?M_PI/2:-M_PI/2;const auto plain=[&](int j){return j==n-1?plainOf[mm][3]:skin(mm,0,d);};      // under the ledge the stone is damp
        for(int j=0;j<n;++j)for(int i=0;i<m;++i){const double z=zc-w/2+u*(i+.5),yy=y+h*j,in=std::max(0.,std::abs(z-zc)-u/2);
            const double t=in<r?std::sqrt(std::max(0.,1-in*in/(r*r))):-1;if(t>=0&&yy<line+rise*t+1.2){                    // the arch is here: a panel only where a whole one fits beside it
                const double leg=w/2-r;if(yy+h<line&&leg>2.6&&std::abs(z-zc)>r-u*.6){const double c=zc+(z<zc?-1:1)*(r+leg/2);const int v=choose(c,leg,j==n-1);b.place(v?skinOf[mm][v]:j%3==1?doorOf[mm]:plain(j),{x,yy,c},spin,leg/8,h/8,1,unsigned(d.next()));}
                else if(yy+h>=line)for(int e:{0,1})for(int k:{0,1}){       // the spandrels beside and over the arch: quarter panels wherever one fits
                    const double zz=z+u*(k*.5-.25),y2=yy+h*.5*e,near=std::max(0.,std::abs(zz-zc)-u/4),t2=near<r?std::sqrt(std::max(0.,1-near*near/(r*r))):-1;if(t2>=0&&y2<line+rise*t2+.9)continue;b.place(smallOf[mm][int(d.of(0,2.99))],{x,y2,zz},spin,u/8,h/8,1,unsigned(d.next()));}
                continue;}
            const int v=choose(z,u,j==n-1);b.place(v?skinOf[mm][v]:plain(j),{x,yy,z},spin,u/8,h/8,1,unsigned(d.next()));}
    }
    // The walkway on a storey's ledge: consoles, rail, lamps, planted troughs and hanging plants; it leaves the stair tower free.
    inline static std::vector<std::array<double,4>> standFins;       // where the walls stand on the foot, for check.cpp
    void ledgeway(Build& b,Dice& d,double x,int s,double z0,double z1,double y,double stair,int m){
        const Side f{1,s,x+s*2.5};for(double u=z0;u<z1-1;){double e=std::min(u+6,z1);const bool shaft=e>stair-4.4&&u<stair+4.4;if(!shaft){slab(b,f,u,e,y-.45,y,0,2.6,Pave);slab(b,f,u,e,y-.7,y-.45,.15,.6,Pale);const P q=f.p(u+1,y-.5,.5),in=f.p(u+1,y-2.6,2.5);b.tube(q,f.p(u+1,y-1.7,1.6),in,.2,stone(m));fence(b,f,u,e,y,.2);}u=e;}
        for(double u=z0+d.of(3,8);u<z1-3;u+=d.of(13,18)){if(std::abs(u-stair)<5)continue;const P l=f.p(u,y,2.2);b.rod(l,l+P{0,3.2,0},.06,Dark);Houses2::hood(b,l+P{0,3.1,0},.14,Copper);}
        for(double u=z0+d.of(1,9);u<z1-4;u+=d.of(9,21)){if(std::abs(u+1.5-stair)<6.5)continue;const double w=d.of(1.8,4);slab(b,f,u,u+w,y,y+.55,.45,1.15,Clay);const P a=f.p(u+.1,y,.5),e=f.p(u+w-.1,y,1.1);b.bed(std::min(a.x,e.x),std::max(a.x,e.x),y+.55,std::min(a.z,e.z),std::max(a.z,e.z),1.,12,.5,.6,true);b.place(green[2],f.p(u+w/2,y+.3,.1),f.spin(),w/4.6,d.of(.5,1.5),1,unsigned(d.next()));}
    }
    void fins(Build& b,Dice& d,const Bay& f,int n,double){
        skins();const double H=f.hi[0],T0=3.,edge=3.4,x0=f.x0()+edge+T0,x1=f.x1()-edge-T0,pitch=(x1-x0)/(n-1);std::vector<double> top;for(int i=0;i<n;++i)top.push_back(i==n/2?H-14.6:std::min(H-14.6,H*d.of(.80,.955)));
        for(int i=0;i<n;++i){const double x=x0+pitch*i;double y=30;const double grow=d.of(0,14),end=top[size_t(i)];const int outer=i==0?-1:i==n-1?1:0;double Z=f.hz-.6;
            for(int j=0;y<end-18;++j){double h=std::max(38.,(104-9*j+grow)*(j==0?1.05:1));if(end-y-h<34)h=end-y;const bool two=j<3;const int m=two?2:1;const double T=std::max(1.7,T0-.22*j),w=2*Z/m;const int mm=stage(j),wm=stone(mm);
                for(int k=0;k<m;++k){const double z=f.z-Z+w*(k+.5),leg=w*(.15+.012*j),r=w/2-leg,up=std::min(h*.50,r*1.75),line=y+h-up-7;if(line<y+3){b.box(x-T,x+T,y,y+h,z-w/2,z+w/2,wm);continue;}
                    for(int s:{-1,1}){const double c=z+s*(r+leg/2);b.loft(y,line,{x,c,T+.35,leg/2,.4},{x,c,T,leg/2,.3},wm);
                        if(outer){const int q=std::max(1,int((line-1.4-y)/4));const double v=(line-1.4-y)/q;for(int g=0;g<q;++g)for(int e:{-1,1})b.place(smallOf[mm][int(d.of(0,2.99))],{x+e*T*.5,y+v*g,z+s*(r-.02)},s<0?M_PI:0,T/4,v/4,1,unsigned(d.next()));}}      // the legs' faces inside the arch
                    b.arch(x,z,line,y+h,w/2,T,r,up,Kit::Rise,wm,M_PI/2);
                    // a second, thinner order inside the arch: the ring one sees in shadow from below, with a gallery on its springing
                    for(int e:{-1,1}){b.tube({x,line-2,z+e*(r-.4)},{x,line+up*.80,z+e*(r-.35)},{x,line+up*.97,z},.55,Cast);b.box(x-T-.3,x+T+.3,line-1.1,line-.4,z+e*(r-.5)-1.2,z+e*(r-.5)+1.2,Cast);}
                    if(outer){const auto steps=[&](int q){const double Zq=Z-(q>j?(j<2?2.1:1.5):0),lq=(q<3?Zq:2*Zq)*(.15+.012*q);return q<3?f.z+lq/2:f.z-Zq+lq/2;};face(b,d,x+outer*(T+.02),outer,z,w,y+.6,line,up,r,y+h,j,steps(j),steps(j+1),f.z+Z-leg/2);}}
                // narrow ends of the wall: niches with galleries, one above the other, not in every lift
                for(int e:{-1,1}){const double from=y+4+8*int(d.of(0,4)),to=from+8*int(d.of(2,5.9));for(double u=y+4;u<y+h-12;u+=8){const double c=d.of(0,1);const bool run=u>=from&&u<to;b.place(skin(mm,!run?0:c<.42?1:c<.78?3:2,d),{x,u,f.z+e*Z},e<0?0:M_PI,(2*T-.4)/8,1,std::min(1.,.55),unsigned(d.next()));}}
                b.box(x-T-.7,x+T+.7,y+h-1.5,y+h-.5,f.z-Z-.4,f.z+Z+.4,Cast);b.box(x-T-.25,x+T+.25,y+h-1.9,y+h-1.5,f.z-Z+.1,f.z+Z-.1,Dark);
                if(outer){const double Zq=Z,lq=(j<3?Zq:2*Zq)*(.15+.012*j);ledgeway(b,d,x+outer*T,outer,f.z-Z+.5,f.z+Z-.5,y+h-.5,j<3?f.z+lq/2:f.z-Zq+lq/2,mm);}
                y+=h;Z-=j<2?2.1:1.5;}
            // Crown: no straight cut. An arcade in steps, highest where the wall below is strongest, with one stump that was never built on.
            const int c=std::max(3,int(2*Z/12));const double u=2*Z/c;const int peak=int(d.of(0,c-.01));for(int k=0;k<c;++k){const int up=std::max(0,2-std::abs(k-peak));if(k&&d.odds(.18))continue;const double z=f.z-Z+u*(k+.5);for(int q=0;q<up;++q){const double yy=y-.5+5.6*q;if(yy+8.5>H)break;b.place(crownPart,{x,yy,z},M_PI/2,u/12,1,1.1,unsigned(d.next()));}}
            if(i==n/2&&y+9<H)b.place(kit.kit.old.mast,{x,y+4,f.z});}
        for(int i=0;i+1<n;++i){const double a=x0+T0+pitch*i+.5,e=x0+pitch*(i+1)-T0-.5,top_=std::min(top[size_t(i)],top[size_t(i)+1]);double y=30+d.of(0,20);
            // The mills' grain stores, the oldest part: brick silos low in every second slot, a loading floor under them, a gallery on top. The town came later and lives above.
            if(i%2==0){const double R=std::min((e-a)/2-.4,7.5),high=d.of(40,56),y0=36;const int m=std::max(1,int((2*f.hz-16)/(2*R+1.1)));b.box(a,e,y0-1.4,y0-.5,f.z0()+5,f.z1()-5,Cast);under(b,a,e,y0-.9,f.z0()+5,f.z1()-5);for(int k=0;k<m;++k){const double x=(a+e)/2,z=f.z+(k-(m-1)*.5)*(2*R+1.1);if(k==m/2&&m>2)continue;b.drum(x,z,y0+4,y0+high,R,R,k%3==1?Clay:Brick);b.loft(y0-.4,y0+4.05,{x,z,1.1,1.1,.3},{x,z,R*.7,R*.7,R*.3},Rust);for(double q=y0+7;q<y0+high-2;q+=6.2)b.ring(x,z,q,q+.35,R+.12,R+.12,.3,Rust);b.ring(x,z,y0+high-.1,y0+high+1.0,R+.1,R+.1,.4,Cast);for(int c:{-1,1})b.box(x+c*R*.72-.3,x+c*R*.72+.3,y0-.5,y0+5.5,z-.3,z+.3,Rust);}
                b.box(a,a+2.2,y0+high+.1,y0+high+.4,f.z0()+6,f.z1()-6,Pave);for(double z=f.z0()+6;z<f.z1()-12;z+=6)b.place(kit.lib.rail,{a+2.15,y0+high+.4,z+6},M_PI/2);y=y0+high+d.of(7,16);}
            while(y<top_-24){const double h=std::min(top_-y-6,d.of(34,92)),set=2.2*std::min(4.,y/110);slotLive=true;slotOuter=i==0?-1:i==n-2?1:0;quarter(b,d,a,e,y,y+h,f.z0()+2+set+d.of(0,8),f.z1()-2-set-d.of(0,8),Cast,.88,1+i%3,0);slotLive=false;y+=h+d.of(13,44)*(y>H*.5?1.4:1);}
            roofs(b,d,a+1,e-1,std::min(y,top_-24),f.z0()+22,f.z1()-22,1);
            // vaults between the walls' feet: ribs one passes under; every second field is left open for light
            const double w=2*f.hz/5;for(int k=0;k<5;++k)if((k+i)%2==0){const double z=f.z0()+w*(k+.5);b.groin((a+e)/2,z,21,29.4,(e-a)/2+.6,w/2-.5,(e-a)/2-.6,5.6,w/2-2.,6.4,Concrete);Houses2::hood(b,{(a+e)/2,25.6,z},.22,Copper);b.rod({(a+e)/2,25.9,z},{(a+e)/2,28.6,z},.03,Dark);}}
    }
    // The gate's own feet. Two standing slabs with a lit cleft between them, pierced every storey of arches; in the cleft stairs, a lift, pipes; stepped plinths; workshops in the lowest arch; a wet dado up to the splash line.
    void cleft(Build& b,Dice& d,const Pier& q,int index){
        skins();const double R=q.half,base=q.foot+2.6,H=-base,gap=std::clamp(R*.30,1.5,2.4),t=(R-gap)/2;const bool turn=index%2;const auto P2=[&](double u,double y,double w){return turn?P{q.x+w,y,q.z+u}:P{q.x+u,y,q.z+w};};const auto bx=[&](double u0,double u1,double y0,double y1,double w0,double w1,int m){if(turn)b.box(q.x+w0,q.x+w1,y0,y1,q.z+u0,q.z+u1,m);else b.box(q.x+u0,q.x+u1,y0,y1,q.z+w0,q.z+w1,m);};
        for(int i=0;i<3;++i)bx(-R*(1.13-.05*i),R*(1.13-.05*i),q.foot-3,q.foot+.55*(i+1)+.4*(i==2),-R*(1.13-.05*i),R*(1.13-.05*i),i==2?Granite:Ashlar);
        const int n=std::max(1,int(std::lround(H/15)));const double h=H/n;for(int s:{-1,1}){const double u=s*(gap+t);for(int j=0;j<n;++j){const double y=base+h*j,k=1-.10*j/n,r=std::min(R*k-1.5,3.4),line=y+h*.5,W=R*k;for(int e:{-1,1}){const P c=P2(u,0,e*(r+(W-r)/2));b.loft(y,line,{c.x,c.z,turn?(W-r)/2:t,turn?t:(W-r)/2,.2},{c.x,c.z,turn?(W-r)/2:t,turn?t:(W-r)/2,.2},j?Granite:Cast);}
                const P c=P2(u,0,0);b.arch(c.x,c.z,line,y+h-.35,W,t,r,std::min(r*1.25,h*.36),Kit::Rise,j?Granite:Cast,turn?0:M_PI/2);bx(u-t-.12,u+t+.12,y+h-.35,y+h,-W-.12,W+.12,Cast);
                if(j==0&&s>0)bx(u-t+.3,u+t-.3,y,y+.5,-r+.3,r-.3,Timber);
                // Dressed walls, from the house kit where people pass: stone courses on both faces of the slab and on its ends, board-marked concrete higher up; doors, shops and basins in the thickness of the wall, drips and climbers.
                const double leg=W-r,tallest=h-.5;const int rows=std::max(1,int(std::lround(tallest/3.3)));const double v=tallest/rows;const auto spin=[&](int side){return turn?(side<0?0.:M_PI):(side<0?M_PI/2:-M_PI/2);};const auto endspin=[&](int e){return turn?(e<0?M_PI/2:-M_PI/2):(e<0?0.:M_PI);};const auto wall=[&](int k){return j==0||(j==1&&k<2)?(d.odds(.13)?2:d.odds(.2)?1:0):3;};
                for(int k=0;k<rows;++k){for(int e:{-1,1})for(int side:{-1,1})b.place(block[wall(k)],P2(side<0?u-t:u+t,y+v*k,e*(r+leg/2)),spin(side),leg/3,v/3.3,1);for(int e:{-1,1})b.place(block[wall(k)],P2(u,y+v*k,e*W),endspin(e),2*t/3,v/3.3,1);}
                for(int side:{-1,1})for(int e:{-1,1}){const P a=P2(u+side*(t+.05),line,e*(r+.15)),c=P2(u+side*(t+.05),line+std::min(r*1.25,h*.36)*.85,e*(r+.15)),top=P2(u+side*(t+.05),line+std::min(r*1.25,h*.36)+.15,0);b.tube(a,c,top,.20,j?Pale:Granite);}
                for(int e:{-1,1}){const bool outside_=true;(void)outside_;const P o=P2(s*(R+.09),0,e*(r+leg/2));const int kind[8]={0,5,7,10,8,3,6,12};const int k=(index+(s>0?2:0)+(e>0?4:0)+3*j)%8;if(j==0){b.place(kit.kit.old.wayside[kind[k]],{o.x,base+.9,o.z},spin(s),std::min(1.1,leg/3.1),1,1);if(d.odds(.7))b.place(kit.kit.old.upper[int(d.of(0,5.99))],{o.x,base+4.9,o.z},spin(s));}
                    else if(d.odds(.55))b.place(kit.kit.old.wayside[d.odds(.5)?7:d.odds(.5)?11:12],{o.x,y+1,o.z},spin(s),std::min(1.2,leg/3.1),1,1);else if(d.odds(.4))b.place(kit.kit.old.upper[int(d.of(0,5.99))],{o.x,y+1.5,o.z},spin(s));
                    const P in_=P2(s*(gap-.09),0,e*(r+leg/2));if(e<0||j)b.place(kit.kit.old.wayside[j==0?12:d.odds(.5)?4:7],{in_.x,y+.95,in_.z},spin(-s),std::min(1.1,leg/3.1),1,.8);}
                // foot: a battered base course with a bench edge, moss line above the splash
                if(j==0)for(int e:{-1,1}){const P c=P2(u,0,e*(r+leg/2));const double hx=turn?leg/2:t,hz=turn?t:leg/2;b.loft(y,y+.55,{c.x,c.z,hx+.30,hz+.30,.08},{c.x,c.z,hx+.26,hz+.26,.08},Granite);b.loft(y+.55,y+.92,{c.x,c.z,hx+.26,hz+.26,.08},{c.x,c.z,hx+.06,hz+.06,.05},Granite);for(int i=0;i<16;++i){const double a=d.of(-1,1)*(leg/2);const P q=P2(u+s*(t+.27),y+.55+d.of(0,.25),e*(r+leg/2)+a);b.put(Oval,q,{d.of(.05,.16),d.of(.03,.09),d.of(.05,.16)},Leaf);}}}
            // buttress ribs at the outer edge, widening to the foot
            for(int e:{-1,1}){const P lo=P2(s*(R-.6),0,e*(R*.62)),hi=P2(s*(R-1.),0,e*(R*.52));b.loft(base,-1,{lo.x,lo.z,.95,.95,.2},{hi.x,hi.z,.6,.6,.15},Cast);}}
        const int f=std::max(1,int(H/8));for(int j=0;j<f;++j)b.place(flight,P2(0,base+H/f*j,-R*.35),turn?M_PI/2:0,std::min(1.,2*gap/7.9)*1.0,H/f/8,std::min(1.,gap/1.6));
        const P at=b.at;b.at=at+b.turn(P2(0,0,R*.45));kit.kit.lift(b,d,0,base,base+4*std::max(1,int((H-3)/4)),4);b.at=at;for(int i=0;i<3;++i)b.rod(P2(-gap+.35,base-1,R*.12+.42*i),P2(-gap+.35,-.5,R*.12+.42*i),.13+.04*i,i==1?Copper:Dark);
        for(int e:{-1,1}){const P z=P2(0,0,e*(R-.5));b.arch(z.x,z.z,base+3.4,base+6.6,gap+.3,.5,gap-.15,std::min(gap-.2,1.9),Kit::Round,Ashlar,turn?M_PI/2:0);Houses2::hood(b,P2(0,base+6.0-.9,e*(R-.5)),.11,Copper);}
        b.place(kit.kit.old.wayside[index%4],P2(gap+.1,base+.5,0),turn?0:M_PI/2,.8,.9,.7);bx(-R,R,-1.6,0,-R,R,Cast);
    }
    void w_gate(Build& b,Dice& d,const Plan& p){
        skins();const Bay &l=p.box[0],&r=p.box[1];for(size_t i=0;i<p.pier.size();++i)cleft(b,d,p.pier[i],int(i));
        std::vector<P> node;for(const Bay* f:{&l,&r}){const double x0=f->x0()+6.4,pitch=(2*f->hx-12.8)/4;const double Z=f->hz-.6,q[3]={-Z+Z*.15,0,Z-Z*.15};for(int i=0;i<5;++i){const double x=x0+pitch*i;for(double z:q)node.push_back({x,21,f->z+z});
                // under every wall two arches from springer to springer, and a deep sill: the wall's weight goes to three points
                for(int k:{0,1}){const double a=f->z+q[k],e=f->z+q[k+1],W=(e-a)/2;b.arch(x,(a+e)/2,17,28.6,W,2.7,W-2.2,9.2,Kit::Rise,Cast,M_PI/2);b.box(x-2.9,x+2.9,28.6,30,a-(k?0:Z*.15),e+(k?Z*.15:0),Concrete);}}}
        spread(b,p,node,Granite,2.9,2);standFins.clear();for(const P& q:node)standFins.push_back({q.x,q.z,30,3});
        for(const P& q:node){b.loft(16.5,22,{q.x,q.z,3.1,3.1,.6},{q.x,q.z,3.3,4.4,.5},Granite);      // no flat undersides (black at night): a stepped corbel ends in a boss with a lamp under it
            for(int i=0;i<4;++i){const double a=3.1-.62*(i+1),e=3.1-.62*i-.12;b.loft(16.5-1.3*(i+1),16.5-1.3*i,{q.x,q.z,a,a,a*.25},{q.x,q.z,e,e,e*.2},i%2?Ashlar:Granite);}b.rod({q.x,9.6,q.z},{q.x,11.4,q.z},.05,Dark);Houses2::hood(b,{q.x,9.4,q.z},.2,Copper);}
        fins(b,d,l,5,0);fins(b,d,r,5,0);
        // The bridge town between the legs: two deep arches carry it, light falls down between them.
        double x0=1e9,x1=-1e9,z0=0,z1=0,lo=1e9,mid=-1e9,hi=0;for(size_t i=2;i<p.box.size();++i){const Bay& q=p.box[i];x0=std::min(x0,q.x0());x1=std::max(x1,q.x1());z0=q.z0();z1=q.z1();lo=std::min({lo,q.lo[0],q.lo[1]});mid=std::max({mid,q.lo[0],q.lo[1]});hi=q.hi[0];}
        const double c=(x0+x1)/2,half=(x1-x0)/2,T=4.4;for(double z:{z0+T,(z0+z1)/2,z1-T}){b.arch(c,z,lo,mid+16,half,T,half-.4,mid+4-lo,Kit::Rise,Concrete);for(int e:{-1,1})b.tube({c-half+.6,lo+1,z+e*(T+.1)},{c,mid+4+(mid+4-lo)-1.2,z+e*(T+.1)},{c+half-.6,lo+1,z+e*(T+.1)},.7,Cast);for(int i=0;i<3;++i){const double w=half*2/3,x=x0+w*(i+.5),y=mid+16,h=(hi-y)*.5;b.box(x-w/2,x-w/2+2.6,y,y+h*.6,z-T,z+T,Concrete);b.box(x+w/2-2.6,x+w/2,y,y+h*.6,z-T,z+T,Concrete);b.arch(x,z,y+h*.6,y+h,w/2,T,w/2-2.6,h*.33,Kit::Round,Concrete);}}
        const double y=mid+16,h=(hi-y)*.5;quarter(b,d,x0,x1,y,y+h-9,z0+2*T+1,(z0+z1)/2-T-1,Cast,.9,2,0);quarter(b,d,x0,x1,y,y+h-9,(z0+z1)/2+T+1,z1-2*T-1,Cast,.9,2,0);b.box(x0,x1,y+h-1.6,y+h,z0,z1,Cast);quarter(b,d,x0+1,x1-1,y+h,hi-20,z0+1,z1-1,Cast,.85,4,5);roofs(b,d,x0+4,x1-4,hi-20,z0+6,z1-6,6);
    }
