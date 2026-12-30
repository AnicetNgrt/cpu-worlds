    // LADDER, new from the ground up: a stack of whole quarters. Included inside struct Clusters.
    // Deep masonry with tall niches in which the houses stand; vaulted town floors on massive legs, with lanes, squares and trees; a few enormous openings through both blades.
    // Three rough forms to choose from, CLUSTERS_LADDER = 0, 1, 2:  0 TABLES (quarters stacked with open town floors between them, wide head)
    //   1 GATES (two giant arches above each other between whole towers)   2 SHOULDERS (a mountain that steps in, now left, now right, with an open arch as its head)
    std::vector<double> carry;double carryHalf=8;                               // where legs stand on the bodies built next, along x, in rising order
    inline static std::vector<std::array<double,4>> stand;                      // every leg that stands on something: x, z, height of its foot, half width; for the load test
    inline static std::vector<std::array<double,4>> feet;                       // where legs and posts of our own enter the ground: x, z, height of the ground, half width
    bool mixed=false;                                  // outer fields built up by districts, see districts.inc
    double bayW=18.5,tierA=36,tierB=66,ends=-1;       // width of a bay, height of its tiers, share of open bays on the narrow sides (-1: by size)
    struct Side {int axis,s;double at;P p(double u,double y,double in)const{return axis?P{at-s*in,y,u}:P{u,y,at-s*in};}double spin()const{return axis?(s<0?M_PI/2:-M_PI/2):(s<0?0.:M_PI);}};
    static void slab(Build& b,const Side& f,double u0,double u1,double y0,double y1,double i0,double i1,int m){const P a=f.p(u0,y0,i0),e=f.p(u1,y1,i1);b.box(std::min(a.x,e.x),std::max(a.x,e.x),y0,y1,std::min(a.z,e.z),std::max(a.z,e.z),m);}
    void fence(Build& b,const Side& f,double u0,double u1,double y,double in){const int n=std::max(1,int(std::lround((u1-u0)/6)));const double w=(u1-u0)/n;for(int i=0;i<n;++i)b.place(kit.lib.rail,f.p(f.axis?u0+w*(i+1):u0+w*i,y,in),f.axis?M_PI/2:0,w/6,1,1);}
    void green_(Build& b,Dice& d,P q,double g){b.place(green[int(d.of(0,1.99))],q,d.of(0,6),g,g*d.of(.9,1.2),g,unsigned(d.next()));}
    // One face of a mass. The wall stands 2.4 m inside the plan's box, buttresses fill that depth. `open`: share of bays that are deep niches with floors and houses; the rest is wall with stairs, galleries, bays.
    void side(Build& b,Dice& d,const Side& f,double u0,double u1,double y0,double y1,int m,double deep,double open,int epoch){
        static const int wall[6]={Granite,Lime,Concrete,Brick,Ashlar,Plaster},trim[6]={Pale,Ashlar,Cast,Granite,Bronze,Ashlar};const int wm=wall[m],tr=trim[m];const double in0=2.4;
        std::vector<double> tier{y0};while(y1-tier.back()>1){double h=d.of(tierA,tierB);if(y1-tier.back()-h<tierA*.8)h=y1-tier.back();tier.push_back(tier.back()+h);}
        for(size_t j=0;j+1<tier.size();++j){const double y=tier[j],h=tier[j+1]-y;const double out=std::min(1.6,.35*double(j));
            // every tier has its own bays, narrow and wide, so no vertical line runs through
            // wall piers under the legs of the square above (carry) run straight through all tiers and are whole; bays only between them
            std::vector<double> cut{u0};std::vector<char> whole;const auto fill=[&](double e){const double from=cut.back();if(e-from<.5)return;const int k=std::max(1,int(std::lround((e-from)/bayW)));std::vector<double> g;double sum=0;for(int i=0;i<k;++i){g.push_back(d.of(.72,1.36));sum+=g.back();}double at=from;for(double v:g){at+=v/sum*(e-from);cut.push_back(at);whole.push_back(0);}};
            if(!f.axis)for(double c:carry){const double a=std::max(cut.back(),c-carryHalf),e=std::min(u1,c+carryHalf);if(e<=u0||a>=u1||e-a<2)continue;fill(a);cut.push_back(e);whole.push_back(1);}fill(u1);const int n=int(whole.size());
            for(int i=0;i<=n;++i){const double u=std::clamp(cut[size_t(i)],u0+1.7,u1-1.7);const P c=f.p(u,0,(out+in0+1)/2);const double a=1.7,e=(in0+1-out)/2;const P k=f.p(u,0,(out+.5+in0+1)/2);b.loft(y,y+h-1.2,{c.x,c.z,f.axis?e:a,f.axis?a:e,.25},{k.x,k.z,f.axis?e-.25:a*.86,f.axis?a*.86:e-.25,.25},wm);if(i&&i<n)slab(b,f,u-.6,u+.6,y,y+h,in0+1,deep,wm);}
            for(int i=0;i<n;++i){const double w=cut[size_t(i)+1]-cut[size_t(i)],c=(cut[size_t(i)]+cut[size_t(i)+1])/2,r=w/2-2.6;
                if(whole[size_t(i)])slab(b,f,c-w/2+.1,c+w/2-.1,y,y+h,in0+.2,std::min(deep,in0+11),wm);
                const size_t solids_=b.all.size(),copies_=b.copies.size();
                if(whole[size_t(i)]||r<3||!d.odds(open)){                                // wall: cast or hewn panels with real joints; one column of a bay carries a stair or pipes, the other a few rooms that stick out
                    slab(b,f,c-w/2,c+w/2,y,y+h,in0,in0+1.6,wm);const double free=w-3.4;const int q=std::max(1,int(std::lround(free/8))),v=std::max(1,int(std::lround((h-1.2)/8)));const double pw=free/q,ph=(h-1.2)/v,way=d.of(0,1);const int col=int(d.of(0,q-.01));
                    // Order: one column of the bay is a shaft (stair, pipes) or a stack of rooms that stick out, all of it from bottom to top; the others are quiet wall. A gallery runs through all bays at the same height.
                    const int shaft=way<.34?4:way<.52?2:way<.86?3:0;for(int x=0;x<=q;++x){const double u=c-free/2+pw*x,deepness=x==col||x==col+1?1.7:1.05;slab(b,f,u-.55,u+.55,y+.4,y+h-1.7,in0-deepness,in0+.2,wm);slab(b,f,u-.8,u+.8,y,y+1.6,in0-deepness-.25,in0+.2,tr);slab(b,f,u-.75,u+.75,y+h-3.,y+h-1.7,in0-deepness-.2,in0+.2,tr);}
                    for(int t=1;t<v;++t){const bool big=t%3==0;slab(b,f,c-free/2,c+free/2,y+ph*t-(big?.9:.35),y+ph*t,in0-(big?1.5:.6),in0+.2,big?tr:wm);if(big)slab(b,f,c-free/2,c+free/2,y+ph*t-1.3,y+ph*t-.9,in0-.8,in0+.2,wm);}
                    for(int x=0;x<q;++x)for(int t=0;t<v;++t){const int kind=x==col?(shaft==3&&t==v-1?0:shaft):t%6==3&&v>5?1:0;if(m>2&&!kind)continue;b.place(t==v-1&&!kind?plainOf[m%3][3]:skin(m%3,kind,d),f.p(c-free/2+pw*(x+.5),y+ph*t,in0),f.spin(),pw/8,ph/8,1,unsigned(d.next()));}
                    if(mixed&&w>9){                  // the dice have been thrown as always; the even field goes, a mixed one comes
                        b.all.erase(b.all.begin()+long(solids_),b.all.end());
                        b.copies.erase(b.copies.begin()+long(copies_),b.copies.end());
                        mixedBay(b,f,c,w,y,h,in0,deep,m,epoch,whole[size_t(i)]);
                    }
                    continue;}
                const double up=std::min(r*1.75,h*.42),line=y+h-3.2-up;for(int e:{-1,1})slab(b,f,e<0?c-w/2:c+r,e<0?c-r:c+w/2,y,line,in0,in0+4,wm);const P a=f.p(c,0,in0+2);b.arch(a.x,a.z,line,y+h,w/2,2,r,up,Kit::Rise,wm,f.axis?M_PI/2:0);
                for(int e:{-1,1}){b.tube(f.p(c+e*(r-.1),line-3,in0-.1),f.p(c+e*(r-.1),line+up*.78,in0-.1),f.p(c,line+up+.2,in0-.1),.38,tr);slab(b,f,e<0?c-r-.5:c+r-.4,e<0?c-r+.4:c+r+.5,line-1,line-.2,in0-.5,in0+4.2,tr);}
                slab(b,f,c-w/2,c+w/2,y,y+h,deep,deep+1.2,wm);
                const double full=line+up*.6-y;const int k=std::max(1,int(std::lround(full/d.of(9.5,12.5))));const double fh=full/k;const int garden=int(d.of(0,k+1.5));
                for(int t=0;t<k;++t){const double yy=y+fh*t+.5,D=std::min(11.5,deep-in0-4.4);slab(b,f,c-r-.05,c+r+.05,yy-.5,yy,in0+.5,deep,Pave);for(double q:{-.6,0.,.6})slab(b,f,c+r*q-.2,c+r*q+.2,yy-1.15,yy-.5,in0+.7,deep,Timber);slab(b,f,c-r,c+r,yy-.95,yy-.5,in0+.4,in0+.8,tr);fence(b,f,c-r,c+r,yy,in0+.65);
                    if(t==garden){for(double q:{-.55,.45}){const double u=c+r*q;slab(b,f,u-2.4,u+2.4,yy,yy+.7,in0+2.4,in0+6.5,Ashlar);green_(b,d,f.p(u,yy+.65,in0+4.4),std::min(1.35,(fh-1)/7));}b.place(green[2],f.p(c,yy+.3,in0+.4),f.spin(),r/2.6,d.of(.8,1.7),1,unsigned(d.next()));continue;}
                    const int homes=r>6.2?2:1;for(int e=0;e<homes;++e){const double wide=(2*r-.3)/homes;const P q=f.p(c-r+.15+wide*(e+.5),yy,in0+3.7+D/2);house(b,d,q.x,yy,q.z,f.spin(),std::min(wide-.1,20.),D,std::max(3.2,std::min(fh-1.7,3.3*(2+int(d.of(0,2.6))))),epoch);}
                    if(d.odds(.33))b.place(green[2],f.p(c+d.of(-.4,.4)*r,yy+.2,in0+.45),f.spin(),d.of(.5,1.3),d.of(.5,1.5),1,unsigned(d.next()));if(d.odds(.35))b.place(kit.kit.old.walker[int(d.of(0,7.99))],f.p(c+d.of(-.7,.7)*r,yy,in0+2),d.of(0,6));}
            }
            slab(b,f,u0,u1,y+h-1.2,y+h-.3,in0-.9,in0+2,tr);slab(b,f,u0+.2,u1-.2,y+h-1.7,y+h-1.2,in0-.4,in0+2,Dark);}
    }
    // A whole quarter as a closed body: four faces, a town in its walls, a hollow heart.
    void mass(Build& b,Dice& d,double x0,double x1,double y0,double y1,double z0,double z1,int m,double open,int epoch,bool garden=true){
        if(x1-x0<12||y1-y0<10)return;++decks;const double deep=std::min(16.5,std::min((z1-z0)/2,(x1-x0)/2)-1.4);
        for(int s:{-1,1})side(b,d,{0,s,s<0?z0:z1},x0+2.4,x1-2.4,y0,y1,m,deep,open,epoch);
        for(int s:{-1,1}){const Side f{1,s,s<0?x0:x1};side(b,d,f,z0,z0+deep,y0,y1,m,deep,0,epoch);side(b,d,f,z1-deep,z1,y0,y1,m,deep,0,epoch);if(z1-z0-2*deep>9)side(b,d,f,z0+deep,z1-deep,y0,y1,m,deep,ends>=0?ends:(x1-x0)>2*deep+20?.95:0,epoch);}
        b.box(x0+1,x1-1,y0-1.2,y0,z0+1,z1-1,Cast);bottom=true;under(b,x0+1.5,x1-1.5,y0-.7,z0+1.5,z1-1.5);bottom=false;b.box(x0+1.4,x1-1.4,y1-.8,y1,z0+1.4,z1-1.4,Pave);if(garden)roofTown(b,d,x0+2,x1-2,y1,z0+2,z1-2);
    }
    // What grows on a flat roof or a shoulder: lanes of small houses, squares with trees, a basin; never a bare slab.
    void roofTown(Build& b,Dice& d,double x0,double x1,double y,double z0,double z1){
        const Side n{0,-1,z0},s{0,1,z1},w{1,-1,x0},e{1,1,x1};fence(b,n,x0,x1,y,.1);fence(b,s,x0,x1,y,.1);fence(b,w,z0,z1,y,.1);fence(b,e,z0,z1,y,.1);if(z1-z0<9||x1-x0<9)return;
        lanes(b,d,x0+1.5,x1-1.5,y,z0+1.5,z1-1.5,30,.6,4);
    }
    std::vector<std::array<double,4>> kept_free;                     // x0, x1, z0, z1 that lanes() leaves empty
    void lanes(Build& b,Dice& d,double x0,double x1,double y,double z0,double z1,double clear,double full,int epoch){
        const int rows=std::max(1,int((z1-z0)/19));const double q=(z1-z0)/rows;for(int k=0;k<rows;++k){const double c=z0+q*(k+.5);double x=x0;while(x<x1-7){const double w=std::min(d.of(7,15),x1-x);const double g=d.of(0,1);bool taken=false;for(const auto& f:kept_free)taken|=x<f[1]&&x+w>f[0]&&c-q/2<f[3]&&c+q/2>f[2];if(taken){x+=w;continue;}
                if(g<full){const double D=std::min(9.5,q-5.5);if(D>5)house(b,d,x+w/2,y,c,d.odds(.5)?0:M_PI,w-.3,D,std::min(clear-1,3.3*(1+int(d.of(0,3.2)))),epoch);}
                else if(g<full+.25){b.box(x+1,x+w-1,y,y+.7,c-2.4,c+2.4,Ashlar);b.bed(x+1.3,x+w-1.3,y+.68,c-2.1,c+2.1,1.1,clear,.6,.8,true);for(double u=x+2.4;u<x+w-1.4;u+=3.8)green_(b,d,{u,y+.65,c+d.of(-1,1)},std::min(1.5,(clear-1)/7)*d.of(.75,1));}
                else if(g<full+.32){b.box(x+1,x+w-1,y,y+.55,c-2,c+2,Granite);}else for(int i=0;i<3;++i)b.place(kit.kit.old.walker[int(d.of(0,7.99))],{x+d.of(1,w-1),y,c+d.of(-3,3)},d.of(0,6));x+=w+d.of(.4,2.5);}}
    }
    // An open town floor: groined vaults on massive legs, a town of lanes below them. nx, nz: fields.
    void square(Build& b,Dice& d,double x0,double x1,double y0,double y1,double z0,double z1,int m,int nx,int nz,double leg,double full){
        static const int wall[3]={Granite,Lime,Concrete};const int wm=wall[m];const double w=(x1-x0)/nx,q=(z1-z0)/nz,h=y1-y0,rise=std::min({w*.44,q*.44,h*.55}),line=y1-rise-2.6;++decks;
        for(int i=0;i<nx;++i)for(int k=0;k<nz;++k){const double x=x0+w*(i+.5),z=z0+q*(k+.5);b.groin(x,z,line,y1,w/2,q/2,w/2-leg,rise,q/2-leg,rise,wm);Houses2::hood(b,{x,line+rise*.35,z},.3,Copper);b.rod({x,line+rise*.35+.45,z},{x,line+rise+1.2,z},.035,Dark);}
        for(int i=0;i<=nx;++i)for(int k=0;k<=nz;++k){const double a=std::max(x0,x0+w*i-leg),e=std::min(x1,x0+w*i+leg),c=std::max(z0,z0+q*k-leg),g=std::min(z1,z0+q*k+leg);const Sec lo{(a+e)/2,(c+g)/2,(e-a)/2,(g-c)/2,.7},hi{lo.x,lo.z,lo.hx*.9,lo.hz*.9,.6};const double t=std::min(5.,(line-y0)*.3);stand.push_back({lo.x,lo.z,y0,std::min(lo.hx,lo.hz)});
                b.loft(y0,y0+t,lo,hi,Granite);b.loft(y0+t,line-2,hi,hi,wm);b.loft(line-2,line+.05,hi,lo,Pale);b.loft(y0+t,y0+t+.6,{lo.x,lo.z,lo.hx*.96,lo.hz*.96,.6},{lo.x,lo.z,lo.hx*.92,lo.hz*.92,.6},Rust);}
        for(int k=0;k<nz;++k)lanes(b,d,x0+leg+2,x1-leg-2,y0,z0+q*k+leg*.6+2,z0+q*(k+1)-leg*.6-2,line-y0,full,3);
        for(const Side& f:{Side{0,-1,z0},Side{0,1,z1}})for(int i=0;i<nx;++i){       // large trees at the edge, in deep stone troughs
            for(double u=x0+w*i+leg+6;u<x0+w*(i+1)-leg-4;u+=d.of(10,17)){const P q=f.p(u,y0,4.2);bool taken=false;for(const auto& g:kept_free)taken|=q.x>g[0]-2.6&&q.x<g[1]+2.6&&q.z>g[2]-3&&q.z<g[3]+3;if(taken)continue;b.box(q.x-2.6,q.x+2.6,y0,y0+1.1,q.z-2.2,q.z+2.2,Ashlar);green_(b,d,{q.x,y0+1,q.z},std::min(d.of(2,2.9),(line-y0)/7.5));}{double a=x0+w*i+leg;const double e=x0+w*(i+1)-leg,zf=f.p(0,0,.4).z;for(const auto& g:kept_free)if(zf>g[2]&&zf<g[3]&&g[0]>a&&g[1]<e){fence(b,f,a,g[0]+2,y0,.4);a=g[1]-2;}fence(b,f,a,e,y0,.4);}if(d.odds(.7))b.place(green[2],f.p(x0+w*(i+d.of(.3,.7)),y0,.5),f.spin(),d.of(1,2.4),d.of(1,2.2),1,unsigned(d.next()));}
        for(const Side& f:{Side{1,-1,x0},Side{1,1,x1}})for(int k=0;k<nz;++k)fence(b,f,z0+q*k+leg,z0+q*(k+1)-leg,y0,.4);
    }
    // One enormous arch through the whole depth between two bodies; ribs under it, a town on the bodies' inner faces.
    void gate(Build& b,double xa,double xe,double y0,double y1,double z0,double z1,int m,double over){
        static const int wall[3]={Granite,Lime,Concrete};const double half=(xe-xa)/2,c=(xa+xe)/2,r=half-.6,rise=std::min(r*1.35,(y1-y0)*.6),line=y1-over-rise,zc=(z0+z1)/2,Z=(z1-z0)/2;b.arch(c,zc,line,y1,half+2.4,Z-2.4,r,rise,Kit::Rise,wall[m]);
        const int n=std::max(2,int(std::lround(2*Z/11)));for(int i=0;i<=n;++i){const double z=z0+3+(2*Z-6)*i/n;for(int e:{-1,1}){b.tube({c+e*(r-.3),line-14,z},{c+e*(r-.3),line+rise*.80,z},{c,line+rise-.5,z},1.15,i%2?Cast:Pale);b.loft(line-18,line-13,{c+e*(r+.1),z,.3,.5,.1},{c+e*(r-.1),z,1.3,1.6,.3},Cast);}}
        b.box(c-half-2,c+half+2,y1-1.2,y1-.3,z0+.9,z1-.9,Pale);
    }
    void crown(Build& b,Dice& d,double x0,double x1,double y,double top,double z){const int n=std::max(2,int((x1-x0)/12));const double u=(x1-x0)/n;const int peak=int(d.of(0,n-.01));for(int k=0;k<n;++k){const int up=std::max(1,3-std::abs(k-peak));for(int q=0;q<up;++q){const double yy=y-.1+5.6*q;if(yy+8.4>top)break;b.place(crownPart,{x0+u*(k+.5),yy,z},0,u/12,1,1.6,unsigned(d.next()));}}}
    void tables(Build& b,Dice& d,const Bay& f,const std::vector<double>& floor){       // 0: quarters of unequal width, open town floors between them at the same height in both blades
        double y=f.lo[0];const double top=f.hi[0]-13;int i=0;const int turn=f.z>0?0:1;while(top-y>40){double next=top;for(double q:floor)if(q>y+40&&q<top-60){next=q;break;}const bool last=next==top;const double open=i?30:36,w=2*f.hx,cut=last?0:w*(.10+.07*((i+turn)%3)),shift=((i+turn)%2?1:-1)*cut*.42;
            const double x0=f.x0()+cut/2+(cut?shift:0),x1=f.x1()-cut/2+(cut?shift:0);square(b,d,std::max(x0,f.x0())+(last?14:6),std::min(x1,f.x1())-(last?14:6),y,y+open,f.z0()+3,f.z1()-3,(i+1)%3,3,1,6.4,.55);mass(b,d,std::max(x0,f.x0()),std::min(x1,f.x1()),y+open,next,f.z0(),f.z1(),(i+1)%3,last?.7:.52,2+i%4);y=next;++i;}
        crown(b,d,f.x0()+10,f.x1()-10,y,f.hi[0],f.z0()+5);crown(b,d,f.x0()+10,f.x1()-10,y,f.hi[0],f.z1()-5);
    }
    void gates(Build& b,Dice& d,const Bay& f){                                        // 1: two giant arches above each other
        const double y0=f.lo[0],H=f.hi[0],mid0=438,mid1=514,cap=H>750?H-96:H-62,top=H-14,A=37,B=26;const auto tower=[&](double w,double a,double e,int m,int epoch,double open){mass(b,d,f.x0(),f.x0()+f.hx-w,a,e,f.z0(),f.z1(),m,open,epoch,false);mass(b,d,f.x1()-f.hx+w,f.x1(),a,e,f.z0(),f.z1(),m,open,epoch,false);};
        tower(A,y0,mid0,1,2,.55);gate(b,f.x-A,f.x+A,y0,mid0,f.z0(),f.z1(),1,12);mass(b,d,f.x0(),f.x1(),mid0,mid1,f.z0(),f.z1(),0,.6,3);tower(B,mid1,cap,2,4,.5);gate(b,f.x-B,f.x+B,mid1,cap,f.z0(),f.z1(),2,10);mass(b,d,f.x0(),f.x1(),cap,top,f.z0(),f.z1(),1,.75,5);
        lanes(b,d,f.x-A+4,f.x+A-4,y0,f.z0()+4,f.z1()-4,60,.45,2);crown(b,d,f.x0()+6,f.x1()-6,top,H,f.z0()+5);crown(b,d,f.x0()+6,f.x1()-6,top,H,f.z1()-5);
    }
    void shoulders(Build& b,Dice& d,const Bay& f,int turn){                           // 2: a mountain with shoulders, each a hill town; its head an open arch
        const double y0=f.lo[0],top=f.hi[0]-13;const int n=5;const double h=(top-y0)/n;double x0=f.x0(),x1=f.x1();
        for(int i=0;i<n;++i){const double a=y0+h*i,e=a+h;if(i){((i+turn)%2?x0:x1)+=((i+turn)%2?1:-1)*(i==1?30:26);}const double w=x1-x0;const bool eye=i==1||i==n-1;const double r=i==1?25:17,c=i==1?(x0+x1)/2+(turn?9:-9):(x0+x1)/2;
            if(eye){mass(b,d,x0,c-r,a,e,f.z0(),f.z1(),i%3,.5,1+i,false);mass(b,d,c+r,x1,a,e,f.z0(),f.z1(),i%3,.5,1+i,false);gate(b,c-r,c+r,a,e,f.z0(),f.z1(),i%3,10);if(i==n-1)roofTown(b,d,x0+3,x1-3,e+.1,f.z0()+3,f.z1()-3);}
            else mass(b,d,x0,x1,a,e,f.z0(),f.z1(),i%3,.55,1+i);(void)w;}
        crown(b,d,x0+3,x1-3,top,f.hi[0],f.z0()+5);crown(b,d,x0+3,x1-3,top,f.hi[0],f.z1()-5);
    }
    void w_ladder2(Build& b,Dice& d,const Plan& p){
        skins();const char* pick=std::getenv("PERI_CLUSTERS_LADDER");const int form=pick?std::atoi(pick):3;if(form==3)return w_ladder3(b,d,p);const Bay &f=p.box[0],&t=p.box[1],&s=p.box[2],&k=p.box[3];const double base=34,hall_=96,roof=f.hi[0];
        for(size_t i=0;i<p.pier.size();++i)cleft(b,d,p.pier[i],int(i));
        std::vector<P> node;for(int i=0;i<=4;++i)for(int j=0;j<=3;++j)node.push_back({f.x0()+7+(2*f.hx-14)*i/4,base-3,f.z0()+7+(2*f.hz-14)*j/3});spread(b,p,node,Granite,5.2,2);
        b.box(f.x0(),f.x1(),base-2.6,base,f.z0(),f.z1(),Cast);bottom=true;under(b,f.x0()+1,f.x1()-1,base-2.1,f.z0()+1,f.z1()-1);bottom=false;
        square(b,d,f.x0(),f.x1(),base,hall_,f.z0(),f.z1(),0,4,3,6.5,.6);
        // The foot: two bodies and one arch between them, 135 m deep, a street with light at both ends.
        const double R=24;mass(b,d,f.x0(),f.x-R,hall_,roof-1,f.z0(),f.z1(),0,.5,1,false);mass(b,d,f.x+R,f.x1(),hall_,roof-1,f.z0(),f.z1(),0,.5,1,false);gate(b,f.x-R,f.x+R,hall_,roof-1,f.z0(),f.z1(),0,14);lanes(b,d,f.x-R+4,f.x+R-4,hall_,f.z0()+4,f.z1()-4,60,.4,1);
        b.box(f.x0()+1,f.x1()-1,roof-1,roof,f.z0()+1,f.z1()-1,Pave);const bool low=t.z<s.z;const double lo=low?t.z1():s.z1(),hi=low?s.z0():t.z0();lanes(b,d,f.x0()+4,f.x1()-4,roof,lo+2,hi-2,40,.3,2);
        const std::vector<double> floor={330,440,560,672};
        if(form==0){tables(b,d,t,floor);tables(b,d,s,floor);}else if(form==1){gates(b,d,t);gates(b,d,s);}else{shoulders(b,d,t,0);shoulders(b,d,s,1);}
        mass(b,d,k.x0(),k.x1(),k.lo[0],k.hi[0]-10,lo-2,hi+2,2,.6,3);
        for(const Bay* q:{&t,&s})b.place(kit.kit.old.mast,{q->x+(q==&t?-14.:11.),q->hi[0]-13,q->z},d.of(0,6));
    }
