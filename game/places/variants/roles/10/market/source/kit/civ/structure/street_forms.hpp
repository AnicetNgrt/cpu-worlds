    // street_forms.hpp   forms for streets and squares (a2c83e464e2b0024c, order A229). Included inside TownWork, before make(). Rows of works.txt, as every other work:
    //   KIND half-width half-depth height foot stone snow seed.   Front to -z, y = 0 the paving. Nothing here is drawn unless a row names it. The seed picks the variant; stone and snow come from the town.
    int second()const{static const int with[8]={White,Granite,Ceramic,Bronze,Ochre,Pale,Brick,Copper};int m=with[r.seed%8];return m==st?trim:m;}
    // a low ring of stone with a worn lip, seats all round
    void lip(double R,double y,double wide){b.ring(0,0,-F-.6,y-.09,R,R,wide,st);b.ring(0,0,y-.09,y,R+.05,R+.05,wide+.1,trim);}
    void bench_at(double a,double R,double len){const P q=polar(a,R,0);for(int e:{-1,1}){const P o=polar(a+M_PI/2,e*len*.34,0);b.put(Box,{q.x+o.x,.2-F*.5,q.z+o.z},{.13,.2+F*.5,.2},st,-a+M_PI/2);}b.put(Box,{q.x,.44,q.z},{len/2,.05,.25},r.seed%2?Timber:trim,-a+M_PI/2);}
    // water that runs: a stepped basin, one to three bowls on a turned stem, thin falls from each bowl's rim
    void sq_fountain(){
        const double R=X;for(int i=0;i<2;++i)b.drum(0,0,-F-.6,.14*(2-i),R*(1.10+.10*i),R*(1.10+.10*i),i?trim:st);lip(R,.62,.30);b.drum(0,0,-F-.5,.46,R-.28,R-.28,Pane);
        const int bowls=R<1.6?1:R<2.6?2:3;double y=.46,k=R*.30;b.flare(0,0,y,y+.35,k*.8,k*.55,k*.55,false,trim);y+=.35;
        for(int i=0;i<bowls;++i){const double up=H*(.42-.09*i),w=R*(.52-.16*i);b.drum(0,0,y,y+up*.72,k*.34,k*.34,st);b.ring(0,0,y+up*.34,y+up*.42,k*.46,k*.46,k*.2,trim);b.flare(0,0,y+up*.62,y+up,k*.3,w,w,false,trim);b.ring(0,0,y+up,y+up+.09,w,w,.09,trim);b.drum(0,0,y+up-.02,y+up+.05,w-.08,w-.08,Pane);
            (void)i;
            y+=up;k*=.72;}
        b.put(Oval,{0,y+.16,0},{k*.42,.2,k*.42},r.seed%2?Bronze:trim);
        if(R>2.2){const int n=4+int(r.seed%2)*2;for(int i=0;i<n;++i)bench_at(2*M_PI*(i+.5)/n,R*1.2+1.5,1.7);}}
    // a vaulted walk along one side of a square: groin vaults on pillars, a tiled back wall with niches, a bench in each bay
    void sq_loggia(){
        const int n=std::max(2,int(std::lround(2*X/3.4)));const double w=2*X/n,sp=H*.50,top=H*.80;b.box(-X-.25,X+.25,-F-.6,.12,-Z-.25,Z+.1,trim);
        for(int i=0;i<=n;++i){const double x=-X+i*w;b.box(x-.27,x+.27,.12,.55,-Z-.02,-Z+.52,trim);b.drum(x,-Z+.25,.55,sp-.28,.19,.19,st);b.flare(x,-Z+.25,sp-.28,sp,.19,.27,.27,true,trim);}
        for(int i=0;i<n;++i){const double x=-X+(i+.5)*w;b.groin(x,0,sp,top,w/2,Z,w/2-.22,(top-sp)*.82,Z-.24,(top-sp)*.82,st);
            b.box(x-w/2,x+w/2,.12,sp,Z-.30,Z,st);b.arch(x,Z-.36,.12+sp*.52,sp-.05,w*.36,.07,w*.26,sp*.26,Build::Round,second());b.box(x-w*.30,x+w*.30,.50,.58,Z-.86,Z-.32,r.seed%2?Timber:trim);for(int e:{-1,1})b.box(x+e*w*.22-.08,x+e*w*.22+.08,.12,.50,Z-.80,Z-.36,st);
            if(i%2==int(r.seed%2)){b.put(Oval,{x,sp-.12,0},{.11,.15,.11},Lamp);b.rod({x,sp,0},{x,top-.16,0},.012,Bronze);}}
        b.box(-X-.18,X+.18,top,top+.16,-Z-.16,Z+.1,trim);if(r.snow>.35){barrel(-X-.1,X+.1,top+.16,Z,H*.26,Copper);}else{b.box(-X-.1,X+.1,top+.16,top+.72,-Z-.06,-Z+.14,st);for(int i=0;i<=n;++i)b.box(-X+i*w-.2,-X+i*w+.2,top+.72,top+.98,-Z-.12,-Z+.2,trim);}}
    // a house over the way: two piers, a deep arch, rooms above with a row of small windows; X the free half width of the way
    void sq_overhouse(){
        const double t=1.25,sp=H*.40,mid=H*.60,hx=X+t;for(int e:{-1,1}){b.box(e>0?X:-hx,e>0?hx:-X,-F-.6,sp,-Z,Z,st);b.box((e>0?X:-hx)-.07,(e>0?hx:-X)+.07,-F-.6,.7,-Z-.07,Z+.07,trim);}
        b.arch(0,0,sp,mid,hx,Z,X,std::min(X,(mid-sp)*.86),r.seed%3==1?Build::Pointed:Build::Round,st);for(int s:{-1,1})b.arch(0,s*(Z+.03),sp,mid-.10,X+.42,.06,X,std::min(X,(mid-sp)*.86),r.seed%3==1?Build::Pointed:Build::Round,trim);
        b.box(-hx-.10,hx+.10,mid,mid+.18,-Z-.12,Z+.12,trim);const int n=std::max(2,int(hx/1.1));for(int s:{-1,1})arcade(-hx,hx,mid+.18,H*.90,-(Z-.16),.32,n,.44,second(),false,s>0?M_PI:0);for(int e:{-1,1})b.box(e>0?hx-.32:-hx,e>0?hx:-hx+.32,mid+.18,H*.90,-Z,Z,second());b.box(-hx+.3,hx-.3,mid+.18,mid+.30,-Z+.3,Z-.3,Timber);
        b.box(-hx-.18,hx+.18,H*.90,H*.90+.22,-Z-.2,Z+.2,trim);if(r.snow>.35){const Sec a{0,0,hx+.1,Z+.1,.05},c{0,0,hx*.7,.12,.05};b.loft(H*.90+.22,H*1.16,a,c,Copper);}else{b.box(-hx,hx,H*.90+.22,H*.90+.8,-Z,-Z+.22,st);b.box(-hx,hx,H*.90+.22,H*.90+.8,Z-.22,Z,st);for(int e:{-1,1})b.box(e>0?hx-.22:-hx,e>0?hx:-hx+.22,H*.90+.22,H*.90+.8,-Z+.22,Z-.22,st);}
        for(int e:{-1,1}){b.rod({e*X*.62,mid-.32,-Z*.4},{e*X*.62,mid-.75,-Z*.4},.012,Bronze);b.put(Oval,{e*X*.62,mid-.9,-Z*.4},{.12,.17,.12},Lamp);}}
    // seats in half rings round a small stage of inlaid stone
    void sq_steps(){
        const int n=std::max(2,int(X/1.5));const double in=X*.46,w=(X-in)/n;for(int i=0;i<n;++i){const double R=in+w*(i+1);for(int j=0;j<9;++j){const double a=M_PI*(j+.5)/9,half=(R-w/2)*std::tan(M_PI/18)*1.02;if(j==4&&i>=0){for(int s=0;s<2;++s){const P q=polar(a,R-w*(.75-.5*s),0);const double hh=.21*(2*i+s+1);b.put(Box,{q.x,(hh-F-.4)/2,q.z},{half,(hh+F+.4)/2,w*.25},trim,-a+M_PI/2);}continue;}
                const P q=polar(a,R-w/2,0);const double hh=.42*(i+1);b.put(Box,{q.x,(hh-.07-F-.4)/2,q.z},{half,(hh-.07+F+.4)/2,w/2},st,-a+M_PI/2);b.put(Box,{q.x,hh-.035,q.z},{half,.035,w/2+.03},i%2?trim:second(),-a+M_PI/2);}}
        inlay(in*.92,.03);}
    // rings and rays of two stones in the paving
    void inlay(double R,double y){const int n=8+2*int(r.seed%4);b.drum(0,0,-F-.3,y-.012,R,R,st);b.ring(0,0,-F-.2,y,R,R,R*.10,trim);b.ring(0,0,-F-.2,y,R*.52,R*.52,R*.08,second());b.drum(0,0,-F-.2,y+.002,R*.17,R*.17,second());for(int i=0;i<n;++i){const double a=2*M_PI*i/n;const P q=polar(a,R*.71,0);b.put(Box,{q.x,(y-.004-F-.2)/2,q.z},{R*.19,(y-.004+F+.2)/2,R*(i%2?.055:.09)},i%2?second():trim,-a);}}
    void sq_inlay(){inlay(X,.014);}
    // a stone that stands for something: stepped foot, a tall leaning-in shaft or a figure of ship's plate, posts with a chain round it
    void sq_stone(){
        const double w=X*.42;for(int i=0;i<3;++i)b.box(-w*(1.9-.35*i),w*(1.9-.35*i),-F-.5,.2*(i+1),-w*(1.9-.35*i),w*(1.9-.35*i),i%2?trim:st);const double y=.6;b.box(-w*.98,w*.98,y,y+w*1.5,-w*.98,w*.98,st);b.box(-w*1.1,w*1.1,y+w*1.5,y+w*1.5+.14,-w*1.1,w*1.1,trim);const double q=y+w*1.5+.14;
        switch(r.seed%3){case 0:{const Sec a{0,0,w*.62,w*.62,w*.05},c{0,0,w*.36,w*.36,w*.03},t{0,0,.03,.03,.01};b.loft(q,H*.92,a,c,second());b.loft(H*.92,H,c,t,Bronze);break;}
            case 1:{b.drum(0,0,q,H*.72,w*.42,w*.42,second());for(int i=1;i<5;++i)b.ring(0,0,q+(H*.72-q)*i/5-.05,q+(H*.72-q)*i/5+.05,w*.47,w*.47,w*.1,Bronze);b.flare(0,0,H*.72,H*.78,w*.42,w*.62,w*.62,true,trim);b.put(Oval,{0,H*.78+w*.55,0},{w*.55,w*.55,w*.55},Bronze);break;}
            default:for(int i=0;i<3;++i){const double a=2*M_PI*i/3+.3;const P f=polar(a,w*.62,q),g=polar(a+1.1,w*.34,q+(H-q)*.55),h=polar(a+2.0,w*.08,H);b.tube(f,g,h,w*.13,i==1?Rust:Hull);}b.ring(0,0,q+(H-q)*.60,q+(H-q)*.60+.06,w*.50,w*.50,.07,Bronze);}
        const int n=8;for(int i=0;i<n;++i){const P a=polar(2*M_PI*i/n,X*.96,.72),c=polar(2*M_PI*(i+1)/n,X*.96,.72);b.drum(a.x,a.z,-F-.4,.78,.085,.085,trim);b.put(Oval,{a.x,.82,a.z},{.11,.09,.11},trim);if(i!=6)b.tube(a,{(a.x+c.x)/2,.40,(a.z+c.z)/2},c,.018,Rust);}}
    // a small round house with shutters under a dome: news, bread, tickets
    void sq_kiosk(){const double R=X;b.drum(0,0,-F-.6,.16,R*1.16,R*1.16,trim);b.drum(0,0,.16,.95,R*.97,R*.97,second());round(R,.95,H*.62,8,.70,st,false,.28);b.ring(0,0,H*.62,H*.62+.14,R*1.22,R*1.22,R*.5,trim);cap(R*.98,H*.62+.14,H*.26);
        for(int i=0;i<8;++i)if(i%2==int(r.seed%2)){const double a=2*M_PI*i/8-M_PI/2;const P q=polar(a,R*1.13,1.0);b.put(Box,q,{R*.34,.035,.17},Timber,-a+M_PI/2);}}
    // a channel in the middle of a street: water between low kerbs, slabs to cross, a pool where it begins
    void sq_rill(){
        const double w=std::max(.30,Z);const int n=std::max(1,int(2*X/3.2));const double l=2*X/n;b.box(-X,X,-F-.5,.055,-w+.10,w-.10,Pane);for(int s:{-1,1})for(int i=0;i<n*2;++i){const double x=-X+l*.5*i;b.box(x+.012,x+l*.5-.012,-F-.5,.15+.012*((i*7+int(r.seed))%3),s>0?w-.12:-w-.10,s>0?w+.10:-w+.12,(i*5+int(r.seed))%4?st:trim);}
        if(r.seed%3==0)for(int i=0;i<n;++i){const double x=-X+l*(i+.5),g=std::min(.55,l*.36);b.box(x-g,x+g,.06,.17,-w-.02,w+.02,trim);}for(int e:{-1,1})b.box(e>0?X-.12:-X-.12,e>0?X+.12:-X+.12,-F-.5,.17,-w-.10,w+.10,trim);}
    // cloth over a street, hung between bronze rings on the fronts; X the free half width, Z half the length
    void sq_sails(){
        const int cloth[6]={Saffron,Bone,Indigo,Wool,SheetRed,Cloth};const int n=std::max(2,int(Z/1.4));for(int i=0;i<n;++i){const double z=-Z+2*Z*(i+.5)/n,hz=Z/n*.80,y=H+(i%2?.35:0.)+.18*((i*3+int(r.seed))%3),sag=.32+.05*(i%3);const int m=cloth[(r.seed+i*(1+r.seed%2))%6];const int k=8;
            for(int j=0;j<k;++j){const double u0=-1+2.*j/k,u1=-1+2.*(j+1)/k,y0=y-sag*(1-u0*u0),y1=y-sag*(1-u1*u1);const P c{X*(u0+u1)/2,(y0+y1)/2,z};const P dir=P{X*(u1-u0),y1-y0,0};Solid& q=b.put(Box,c,{dir.size()/2+.01,.012,hz},m);q.u=b.turn(dir.unit());q.w=b.turn({0,0,1});q.v=q.w.cross(q.u);}
            for(int s:{-1,1})b.tube({-X,y,z+s*hz},{0,y-2*sag,z+s*hz},{X,y,z+s*hz},.014,Bark);}}
    // a long tree bed with a kerb to sit on: blocks with open joints, a lip, timber seats in some bays, corner stones; the soil is open, nature plants it (squares.py writes its row into beds.txt)
    void sq_grove(){
        const int n=std::max(2,int(std::lround(2*X/1.25)));const double w=2*X/n;b.box(-X+.2,X-.2,-F-.6,.30,-Z+.2,Z-.2,Earth);
        for(int s:{-1,1})for(int i=0;i<n;++i){const double x0=-X+w*i+.008,x1=x0+w-.016;b.box(x0,x1,-F-.6,.36+.006*((i*5+int(r.seed))%3),s>0?Z-.30:-Z,s>0?Z:-Z+.30,(i*7+int(r.seed)+s)%5?st:trim);
            if((i+int(r.seed))%3==1)for(int k=0;k<3;++k)b.box(x0+.04,x1-.04,.39,.44,s*(Z-.27+.12*k)-.05,s*(Z-.27+.12*k)+.05,Timber);else b.box(x0,x1,.36,.44,s>0?Z-.34:-Z-.05,s>0?Z+.05:-Z+.34,trim);}
        for(int e:{-1,1})b.box(e>0?X-.30:-X,e>0?X:-X+.30,-F-.6,.44,-Z+.31,Z-.31,st);for(int e:{-1,1})for(int s:{-1,1}){b.box(e*(X-.15)-.24,e*(X-.15)+.24,-F-.6,.56,s*(Z-.15)-.24,s*(Z-.15)+.24,trim);if(r.seed%2)b.put(Oval,{e*(X-.15),.66,s*(Z-.15)},{.17,.13,.17},st);}}
    // growers' stand: three troughs of soil one above the other, open to both sides, on forged legs
    void sq_troughs(){      // two steps, each wide enough for real plants
        const int m=r.seed%3==0?Copper:r.seed%3==1?Timber:trim;for(int i=0;i<2;++i){const double y=.16+.44*i,z=(i?1:-1)*(Z-.29);for(int s:{-1,1})b.box(-X,X,y,y+.36,z+s*.26-.03,z+s*.26+.03,m);for(int e:{-1,1})b.box(e*(X-.03)-.03,e*(X-.03)+.03,y,y+.36,z-.23,z+.23,m);b.box(-X+.06,X-.06,y,y+.31,z-.23,z+.23,Earth);
            for(int e:{-1,1})b.box(e*X*.8-.05,e*X*.8+.05,-F-.3,y,z-.2,z+.2,Bark);}}
    // a round seat about the foot of one tree; the soil in it is open, nature plants it
    void sq_treeseat(){const double R=X;b.ring(0,0,-F-.6,.40,R,R,.42,st);b.ring(0,0,.40,.47,R+.07,R+.07,.56,r.seed%2?Timber:trim);b.drum(0,0,-F-.6,.30,R-.40,R-.40,Earth);const double k=(R-.45)*.70;b.bed(-k,k,.32,-k,k,1.0,9,.6,.8);}
