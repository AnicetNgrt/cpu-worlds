    // FINS: the gate. Standing walls pierced by arches, cast in lifts of 4 m; every storey of arches steps back a little, the town hangs in the slots between.
    // The walls stand 3.4 m inside the plan's box: that depth belongs to stairs, galleries, capsules and pipes on their outer faces.
    int skinOf[3][5]={{-1}},crownPart=-1;
    void skins(){
        if(crownPart>=0)return;small();Build b;Dice d(3301);
        for(int m=0;m<3;++m)for(int v=0;v<5;++v){const int wall=m==0?Granite:m==1?Lime:Concrete;         // 8 x 8 m of outer face: x along, y up, outside is -z. Cast slabs with open joints, so the lines are real shadow
            for(int i=0;i<2;++i)for(int j=0;j<2;++j){const double x=-4+4*i,y=4*j,out=.13+.05*((i*3+j*5+v)%3);b.box(x+.035,x+3.965,y+.035,y+3.965,-out,.1,(i+j*2+v*3)%11==4?Pale:wall);for(double u:{.7,3.3})for(double w:{.7,3.3})slitshut::dot(b.put(Oval,{x+u,y+w,-out},{.05,.05,.02},Dark));}
            if(v==1){b.box(-4,4,3.75,4,-1.5,0,wall);b.box(-4,4,3.55,3.75,-1.3,-1.1,Rust);for(double x:{-3.,0.,3.})b.tube({x,3.7,-1.35},{x,2.6,-1.2},{x,2.2,-.15},.09,wall);b.place(kit.lib.rail,{-4,4,-1.45},0,8/6.,1,1);for(int i=0;i<2;++i)b.place(kit.kit.old.life[i?1:9],{-1.7+3.6*i,4.1,-.2});kit.kit.edge(b,-4,4,3.72,-1.42,0);b.box(1.2,2.8,4.,4.5,-.75,-.25,Clay);b.bed(1.3,2.7,4.5,-.7,-.3,.4,3.5,.5,.6,true);}
            if(v==2){const int hue[3]={Copper,Dark,Rust};for(int i=0;i<3;++i){b.rod({-2.6+.55*i,0,-.42},{-2.6+.55*i,8,-.42},.11+.05*i,hue[i]);for(double y:{1.6,5.6})b.box(-2.85+.55*i,-2.35+.55*i,y,y+.1,-.55,0,Dark);}for(int i=0;i<20;++i)b.rod({1.9,.2+.4*i,-.36},{2.4,.2+.4*i,-.36},.016,Rust);for(double x:{1.9,2.4})b.rod({x,0,-.36},{x,8,-.36},.026,Rust);}
            if(v==3){b.place(kit.kit.old.oriel[m%2],{-1.9,1.1,-.16});b.place(kit.kit.old.oriel[1-m%2],{1.9,4.7,-.16});b.place(kit.kit.old.life[5],{1.9,3.4,-.2});b.place(kit.kit.old.balcony[m%2],{-1.9,4.9,-.16});}
            if(v==4){b.place(flight,{0,0,-1.55});for(double y:{3.8,7.8})for(int e:{-1,1})b.tube({e*3.3,y,-2.7},{e*3.3,y-1.3,-1.9},{e*3.3,y-1.7,-.1},.12,Rust);Houses2::hood(b,{0,3.2,-.4},.09,Copper);}
            skinOf[m][v]=kit.lib.f.add(b.take());}
        // The crown piece, 12 m long: an open arcade with a stepped ridge and plant troughs.
        for(int i=0;i<3;++i){b.arch(-4+4*i,0,2.8,5.2,2,1.1,1.45,1.5,Kit::Round,Concrete);for(int e:{-1,1})b.box(-4+4*i+e*1.45+(e<0?-.55:0),-4+4*i+e*1.45+(e<0?0:.55),0,2.8,-1.1,1.1,Concrete);}b.box(-6,6,5.2,5.6,-1.35,1.35,Cast);for(int i=0;i<4;++i)b.loft(5.6,6.9+.7*(i%3),{-4.5+3.*i,0,.9,.9,.1},{-4.5+3.*i,0,.35,.6,.1},Concrete);b.box(-5.6,-1,5.6,6.1,-1.2,-.7,Clay);b.bed(-5.5,-1.1,6.1,-1.15,-.75,.4,20,.3,.4,true);b.place(kit.lib.rail,{-6,0,-1.05},0,2,1,1);crownPart=kit.lib.f.add(b.take());
    }
    // One outer face of a fin's storey. k: along z from the middle; the panels leave the arch free.
    void face(Build& b,Dice& d,double x,int s,double zc,double w,double y,double line,double rise,double r,double top,int storey,double stair,double next,double duct){
        // Boxes, bays and galleries keep to the stair and the pipe shaft; the rest of the wall is quiet. The stair of a storey ends on a gallery that leads to the next storey's stair.
        const auto choose=[&](double z,double u,bool last){if(std::abs(z-stair)<=u*.5)return 4;if(last&&z>std::min(stair,next)-u*.5&&z<std::max(stair,next)+u*.5)return 1;if(std::abs(z-duct)<=u*.5)return 2;const double q=d.of(0,1);if(std::abs(z-stair)<=u*1.5)return q<.45?3:q<.72?1:0;if(std::abs(z-duct)<=u*1.5)return q<.3?3:0;return q<.035?3:0;};
        const int m=std::max(1,int(std::lround(w/8))),n=std::max(1,int((top-1.5-y)/8));const double u=w/m,h=(top-1.5-y)/n;
        for(int j=0;j<n;++j)for(int i=0;i<m;++i){const double z=zc-w/2+u*(i+.5),yy=y+h*j,in=std::max(0.,std::abs(z-zc)-u/2);
            const double t=in<r?std::sqrt(std::max(0.,1-in*in/(r*r))):-1;if(t>=0&&yy<line+rise*t+1.2){                    // the arch is here: a panel only where a whole one fits beside it
                const double leg=w/2-r;if(yy+h<line&&leg>2.6&&std::abs(z-zc)>r-u*.6){const double c=zc+(z<zc?-1:1)*(r+leg/2);const int v=choose(c,leg,j==n-1);b.place(skinOf[storey==0?0:storey<3?1:2][v],{x,yy,c},s<0?M_PI/2:-M_PI/2,leg/8,h/8,1,unsigned(d.next()));}continue;}
            const int v=choose(z,u,j==n-1);b.place(skinOf[storey==0?0:storey<3?1:2][v],{x,yy,z},s<0?M_PI/2:-M_PI/2,u/8,h/8,1,unsigned(d.next()));}
    }
    void fins(Build& b,Dice& d,const Bay& f,int n,double){
        skins();const double H=f.hi[0],T0=3.,edge=3.4,x0=f.x0()+edge+T0,x1=f.x1()-edge-T0,pitch=(x1-x0)/(n-1);std::vector<double> top;for(int i=0;i<n;++i)top.push_back(i==n/2?H-14.6:std::min(H-14.6,H*d.of(.80,.955)));
        for(int i=0;i<n;++i){const double x=x0+pitch*i;double y=30;const double grow=d.of(0,14),end=top[size_t(i)];const int outer=i==0?-1:i==n-1?1:0;double Z=f.hz-.6;
            for(int j=0;y<end-18;++j){double h=std::max(38.,(104-9*j+grow)*(j==0?1.05:1));if(end-y-h<34)h=end-y;const bool two=j<3;const int m=two?2:1;const double T=std::max(1.7,T0-.22*j),w=2*Z/m;const int wm=j==0?Granite:j<3?Lime:Concrete;
                for(int k=0;k<m;++k){const double z=f.z-Z+w*(k+.5),leg=w*(.15+.012*j),r=w/2-leg,up=std::min(h*.50,r*1.75),line=y+h-up-7;if(line<y+3){b.box(x-T,x+T,y,y+h,z-w/2,z+w/2,wm);continue;}
                    for(int s:{-1,1}){const double c=z+s*(r+leg/2);b.loft(y,line,{x,c,T+.35,leg/2,.4},{x,c,T,leg/2,.3},wm);}b.arch(x,z,line,y+h,w/2,T,r,up,Kit::Rise,wm,M_PI/2);
                    // a second, thinner order inside the arch: the ring one sees in shadow from below, with a gallery on its springing
                    for(int e:{-1,1}){b.tube({x,line-2,z+e*(r-.4)},{x,line+up*.80,z+e*(r-.35)},{x,line+up*.97,z},.55,Cast);b.box(x-T-.3,x+T+.3,line-1.1,line-.4,z+e*(r-.5)-1.2,z+e*(r-.5)+1.2,Cast);}
                    if(outer){const auto steps=[&](int q){const double Zq=Z-(q>j?(j<2?2.1:1.5):0),lq=(q<3?Zq:2*Zq)*(.15+.012*q);return q<3?f.z+lq/2:f.z-Zq+lq/2;};face(b,d,x+outer*(T+.02),outer,z,w,y+.6,line,up,r,y+h,j,steps(j),steps(j+1),f.z+Z-leg/2);}}
                // narrow ends of the wall: niches with galleries, one above the other, not in every lift
                for(int e:{-1,1}){const double from=y+4+8*int(d.of(0,4)),to=from+8*int(d.of(2,5.9));for(double u=y+4;u<y+h-12;u+=8){const double c=d.of(0,1);const bool run=u>=from&&u<to;if(run||c<.4)b.place(skinOf[j==0?0:j<3?1:2][!run?0:c<.42?1:c<.78?3:2],{x,u,f.z+e*Z},e<0?0:M_PI,(2*T-.4)/8,1,std::min(1.,.55),unsigned(d.next()));}}
                b.box(x-T-.7,x+T+.7,y+h-1.5,y+h-.5,f.z-Z-.4,f.z+Z+.4,Cast);b.box(x-T-.25,x+T+.25,y+h-1.9,y+h-1.5,f.z-Z+.1,f.z+Z-.1,Dark);y+=h;Z-=j<2?2.1:1.5;}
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
        spread(b,p,node,Concrete,2.9,2);for(const P& q:node)b.loft(16.5,22,{q.x,q.z,3.1,3.1,.6},{q.x,q.z,3.3,4.4,.5},Cast);
        fins(b,d,l,5,0);fins(b,d,r,5,0);
        // The bridge town between the legs: two deep arches carry it, light falls down between them.
        double x0=1e9,x1=-1e9,z0=0,z1=0,lo=1e9,mid=-1e9,hi=0;for(size_t i=2;i<p.box.size();++i){const Bay& q=p.box[i];x0=std::min(x0,q.x0());x1=std::max(x1,q.x1());z0=q.z0();z1=q.z1();lo=std::min({lo,q.lo[0],q.lo[1]});mid=std::max({mid,q.lo[0],q.lo[1]});hi=q.hi[0];}
        const double c=(x0+x1)/2,half=(x1-x0)/2,T=4.4;for(double z:{z0+T,(z0+z1)/2,z1-T}){b.arch(c,z,lo,mid+16,half,T,half-.4,mid+4-lo,Kit::Rise,Concrete);for(int e:{-1,1})b.tube({c-half+.6,lo+1,z+e*(T+.1)},{c,mid+4+(mid+4-lo)-1.2,z+e*(T+.1)},{c+half-.6,lo+1,z+e*(T+.1)},.7,Cast);for(int i=0;i<3;++i){const double w=half*2/3,x=x0+w*(i+.5),y=mid+16,h=(hi-y)*.5;b.box(x-w/2,x-w/2+2.6,y,y+h*.6,z-T,z+T,Concrete);b.box(x+w/2-2.6,x+w/2,y,y+h*.6,z-T,z+T,Concrete);b.arch(x,z,y+h*.6,y+h,w/2,T,w/2-2.6,h*.33,Kit::Round,Concrete);}}
        const double y=mid+16,h=(hi-y)*.5;quarter(b,d,x0,x1,y,y+h-9,z0+2*T+1,(z0+z1)/2-T-1,Cast,.9,2,0);quarter(b,d,x0,x1,y,y+h-9,(z0+z1)/2+T+1,z1-2*T-1,Cast,.9,2,0);b.box(x0,x1,y+h-1.6,y+h,z0,z1,Cast);quarter(b,d,x0+1,x1-1,y+h,hi-20,z0+1,z1-1,Cast,.85,4,5);roofs(b,d,x0+4,x1-4,hi-20,z0+6,z1-6,6);
    }
