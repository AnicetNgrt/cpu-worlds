    // LADDER's outer fields. Before: one even grid from top to bottom. Now each field is a pile of districts, 8 to 24 m high, that run on into the neighbouring field where they can:
    // 0 quiet wall, 1 loggias with homes behind, 2 a shelf of houses, 3 hanging garden, 4 workshops under one large arch, 5 rooms people have stuck on, 6 bare wall under repair behind a scaffold (one place on each face).
    static uint64_t mixKey(double a,double b,double c,uint64_t k){
        for(double q:{a,b,c})k=(k^uint64_t(std::llround(q*100)+(1<<20)))*0x9e3779b97f4a7c15ull,k^=k>>29;
        return k|1;
    }
    void mixedBay(Build& b,const Side& f,double c,double w,double y,double h,double in0,double deep,int m,int epoch,bool solid=false){       // solid: a pier runs behind the face, so only what hangs on a wall fits
        static const int wall_[6]={Granite,Lime,Concrete,Brick,Ashlar,Plaster},trim_[6]={Pale,Ashlar,Cast,Granite,Bronze,Ashlar};
        const int wm=wall_[m],tr=trim_[m];
        const uint64_t base=now->dice();
        Dice d(mixKey(c,y,f.at,base));
        const double half=w/2,free=w/2-1.7,top=y+h-1.7,back=std::min(deep,in0+11.);
        const auto pilaster=[&](double u,double y0,double y1,double out){
            slab(b,f,u-.55,u+.55,y0,y1,in0-out,in0+.2,wm);
            slab(b,f,u-.8,u+.8,y0,y0+1.1,in0-out-.2,in0+.2,tr);
        };
        for(int e:{-1,1})slab(b,f,e<0?c-half:c+free,e<0?c-free:c+half,y,y+h,in0,in0+1.6,wm);
        const auto lamp=[&](double u,double yy,double in,double up){
            const P l=f.p(u,yy,in);
            Houses2::hood(b,l,.12,Copper);
            b.rod(l+P{0,.12,0},{l.x,up,l.z},.018,Dark);
        };
        const auto plain=[&](Dice& r_,double u0,double u1,double y0,double y1){      // courses 3 m high, long stones, the odd one a little back
            if(u1-u0<.2||y1-y0<.2)return;
            slab(b,f,u0,u1,y0,y1,in0,in0+1.6,wm);
            const int rows=std::max(1,int(std::lround((y1-y0)/3.1)));
            for(int j=0;j<rows;++j){
                const double a=y0+(y1-y0)*j/rows,e=y0+(y1-y0)*(j+1)/rows;
                for(double u=u0;u<u1-.05;){
                    double l=r_.of(4.5,8.5);
                    if(u1-u-l<2.5)l=u1-u;
                    slab(b,f,u+.015,u+l-.015,a+.015,e-.015,in0-.16+r_.of(0,.05),in0+.05,wm);
                    u+=l;
                }
            }
        };
        const auto outlet=[&](double u,double v,double low){            // a spout, and the dark trail it has left on the wall
            slab(b,f,u-.35,u+.35,v,v+.5,in0-.75,in0+.2,tr);
            slab(b,f,u-.14,u+.14,v+.5,v+.6,in0-.8,in0,Copper);
            double wide=.55,y_=v;
            while(y_>low+.4){
                const double l=std::min(d.of(1.6,3.4),y_-low);
                slab(b,f,u-wide+d.of(-.15,.15),u+wide+d.of(-.15,.15),y_-l,y_,in0-.185,in0,Cast);
                wide*=d.of(.72,.95);
                y_-=l;
                if(wide<.16)break;
            }
        };
        const auto ledge=[&](double u,double v,double wide){             // a narrow shelf where seed has caught: earth and hanging growth
            slab(b,f,u-wide/2,u+wide/2,v-.35,v,in0-.95,in0+.1,tr);
            slab(b,f,u-wide/2+.1,u+wide/2-.1,v,v+.22,in0-.8,in0,Earth);
            for(double q=u-wide/2+.7;q<u+wide/2-.3;q+=1.7)b.place(green[2],f.p(q,v+.15,in0-.75),f.spin(),d.of(.5,1.),d.of(.5,1.8),.7,unsigned(d.next()));
        };
        const auto quiet=[&](double y0,double y1){                       // closed wall. Now and then one large window with a home behind it; no small holes: from 250 m they became a grid of dots
            const double high=y1-y0,r=std::min(3.4,free*.4);
            if(!solid&&high>9.5&&free>6&&d.odds(.5)){
                const double u=c+d.of(-.6,.6)*(free-r-1),sill=y0+d.of(1.6,2.6),line=sill+4.2,crown=line+r+.7;
                plain(d,c-free,c+free,y0,sill);
                plain(d,c-free,c+free,crown,y1);
                plain(d,c-free,u-r,sill,crown);
                plain(d,u+r,c+free,sill,crown);
                const P a=f.p(u,0,in0+.8);
                b.arch(a.x,a.z,line,crown,r+.05,.8,r-.02,r,Kit::Round,wm,f.axis?M_PI/2:0);
                slab(b,f,u-r-.3,u+r+.3,sill-.4,sill,in0-.7,back,Pave);
                slab(b,f,u-r,u+r,sill,crown,back-.4,back,wm);
                for(int e:{-1,1})slab(b,f,e<0?u-r-.3:u+r,e<0?u-r:u+r+.3,sill,crown,in0+1.5,back,wm);
                slab(b,f,u-r,u+r,crown-.02,crown+.3,in0+1.5,back,wm);
                fence(b,f,u-r,u+r,sill,in0-.6);
                const P p=f.p(u,sill,in0+5.4);
                slotHouse(b,p.x,sill,p.z,f.spin(),2*r-.3,4.2,3.3*std::min(2,int((crown-sill)/3.4)),epoch);
                lamp(u,line+.4,in0+1.9,line+r*.8);
                outlet(u+(u>c?-1:1)*(r+1.6),sill-.4,y0);
                return;
            }
            plain(d,c-free,c+free,y0,y1);
            if(high>6&&d.odds(.6))outlet(c+d.of(-.7,.7)*free,y1-d.of(1.2,2.4),y0);
            if(high>6&&free>4&&d.odds(.45)){
                const double wide=d.of(2.5,std::min(7.,free));
                ledge(c+d.of(-1,1)*(free-wide/2-.3),y0+high*d.of(.35,.75),wide);
            }
        };
        const auto shelf=[&](double yy,double out){
            slab(b,f,c-free,c+free,yy-.6,yy,in0-out,back,Pave);
            slab(b,f,c-free,c+free,yy-1.1,yy-.6,in0-out*.6,in0+.6,tr);
            for(double u=c-free+1;u<c+free;u+=3.4)b.tube(f.p(u,yy-.6,in0-out+.2),f.p(u,yy-1.9,in0-out*.4),f.p(u,yy-2.6,in0+.1),.17,wm);
        };
        const auto homes=[&](double yy,double y1,double front,bool uneven){
            const double D=std::min(8.,back-front-.6);
            const int all=std::max(1,int((y1-yy-.5)/3.3));
            for(double u=c-free+.1;u<c+free-3;){
                double wide=d.of(5.2,8.6);
                if(c+free-u-wide<4.6)wide=c+free-.1-u;
                const int up=uneven&&all>1?std::max(1,all-int(d.of(0,2.2))):all;
                const double set=front+(uneven?d.of(0,1.2):0);
                const P p=f.p(u+wide/2,yy,set+D/2);
                slotHouse(b,p.x,yy,p.z,f.spin(),wide-.08,D-1.2,3.3*up,d.odds(.5)?epoch:1+int(d.of(0,3.99)));
                if(y1-yy-3.3*up>.3)slab(b,f,u,u+wide,yy+3.3*up-.3,y1,set+D*.55,set+D*.55+.4,d.odds(.5)?Pale:wm);
                u+=wide;
            }
        };
        const auto washing=[&](double yy,double in){
            const double a=c+d.of(-free*.8,free*.2),e=a+d.of(4,free*.8);
            b.rod(f.p(a,yy,in),f.p(e,yy,in),.012,Dark);
            for(double u=a+.4;u<e-.7;){
                const double wide=d.of(.4,.95),drop=d.of(.5,1.1);
                slab(b,f,u,u+wide,yy-drop,yy,in-.012,in+.012,d.odds(.45)?White:d.odds(.4)?Indigo:Cloth);
                u+=wide+d.of(.1,.6);
            }
        };
        // About a third of the fields stay calm: large plain courses from top to bottom and one deep opening. Only beside them do the busy ones count.
        Dice calm(mixKey(std::floor(c/17),std::floor(y/40),f.at+f.axis,base+31));
        if(calm.odds(.36)){
            const double top_=y+h-1.7,r=std::min(free-2.6,7.5),up=r*1.15,sill=y+(h-1.7)*calm.of(.22,.42),tall=std::min(calm.of(24,34),top_-sill-6),line=sill+tall-up;
            const bool open=!solid&&r>3.2&&tall>14;
            if(!open)plain(calm,c-free,c+free,y,top_);
            else{
                plain(calm,c-free,c+free,y,sill);
                plain(calm,c-free,c+free,sill+tall+1.4,top_);
                for(int e:{-1,1})plain(calm,e<0?c-free:c+r,e<0?c-r:c+free,sill,sill+tall+1.4);
                const P a=f.p(c,0,in0+1.2);
                b.arch(a.x,a.z,line,sill+tall+1.4,r+.05,1.2,r-.02,up,Kit::Round,wm,f.axis?M_PI/2:0);
                slab(b,f,c-r,c+r,sill-.8,sill,in0-1.1,back,Pave);
                slab(b,f,c-r,c+r,sill,sill+tall+1.4,back-.5,back,wm);
                for(int e:{-1,1})slab(b,f,e<0?c-r-.4:c+r,e<0?c-r:c+r+.4,sill,sill+tall+1.4,in0+1.5,back,wm);
                fence(b,f,c-r,c+r,sill,in0-1.);
                const double wide=2*r-.6;                           // one house at the back, a tree before it, a lamp from the crown
                const P p=f.p(c,0,back-3.6);
                slotHouse(b,p.x,sill,p.z,f.spin(),wide,5.4,3.3*(2+int(calm.of(0,2.5))),1+int(calm.of(0,2.99)));
                const P q=f.p(c+calm.of(-.5,.5)*r,sill,in0+2.4);
                b.box(q.x-1.3,q.x+1.3,sill,sill+.7,q.z-1.3,q.z+1.3,wm);
                b.place(green[1],q+P{0,.65,0},calm.of(0,6),1.,1.,1.,unsigned(calm.next()));
                const P l=f.p(c,sill+5.5,in0+2.5);
                Houses2::hood(b,l,.2,Copper);
                b.rod(l+P{0,.2,0},{l.x,line+up*.9,l.z},.02,Dark);
            }
            for(int e:{-1,1})pilaster(c+e*free,y,top_,.9);
            slab(b,f,c-free,c+free,top_-.01,y+h,in0,in0+1.6,wm);
            return;
        }
        // The scaffold belongs to one spot of each face: the bay and height that lie nearest to it.
        Dice where(mixKey(f.at,f.axis,f.s,base));
        const double lift=where.of(.28,.62)*234+158,at=where.of(-38,38);
        const bool here=std::abs(c-at)<half+2&&lift>y&&lift<top-10;
        int last=-1;
        for(double yy=y;yy<top-.5;){
            // district from a coarse net of its own, so that it doesn't stop at the edge of a field
            const double cu=std::floor((c+13*std::sin(yy*.05))/41),cy=std::floor((yy+7*std::sin(c*.09))/29);
            Dice net(mixKey(cu,cy,f.at,base+7));
            const double g=net.of(0,1);
            int kind=g<.32?0:g<.45?1:g<.63?2:g<.75?3:g<.88?4:5;
            if(solid&&kind>0&&kind<5)kind=g<.34?0:5;
            if(kind==last&&d.odds(.6))kind=d.odds(.5)?0:5;
            double tall=kind==0?d.of(7,15):kind==1?4.1*int(d.of(2,5.99)):kind==2?d.of(8,15):kind==3?d.of(8,12):kind==4?d.of(10,16):d.of(12,20);
            if(here&&lift>=yy&&lift<yy+tall+6)kind=6,tall=std::max(24.,tall);
            if(top-yy-tall<7)tall=top-yy;
            const double y1=yy+tall;
            if(kind==0)quiet(yy,y1);
            if(kind==1){                                            // storeys of small arches; behind them homes, a passage in between
                const int n=std::max(1,int(std::lround(tall/4.1))),k=std::max(2,int(std::lround(2*free/3.3)));
                const double fh=tall/n,bw=2*free/k;
                const int shut0=int(d.of(0,k)),shut1=std::min(k,shut0+1+int(d.of(0,k*.6)));      // a run of arches walled up long ago, not on every floor
                homes(yy+.02,y1-.5,in0+2.4,false);
                for(int j=0;j<n;++j){
                    const double q=yy+fh*j;
                    slab(b,f,c-free,c+free,q-.35,q,in0-.25,in0+2.5,Pave);
                    slab(b,f,c-free,c+free,q-.55,q-.35,in0-.4,in0+.3,tr);
                    for(int i=0;i<k;++i){
                        if(i>=shut0-j%2&&i<shut1-(j*5)%3){
                            slab(b,f,c-free+bw*i,c-free+bw*(i+1),q,q+fh-.35,in0+.02,in0+.5,(i+j)%4?wm:int(Brick));
                            continue;
                        }
                        const P a=f.p(c-free+bw*(i+.5),0,in0+.28);
                        b.arch(a.x,a.z,q+fh*.52,q+fh-.35,bw/2,.28,bw/2-.24,std::min(bw/2-.24,fh*.3),Kit::Round,wm,f.axis?M_PI/2:0);
                        if(i)slab(b,f,c-free+bw*i-.24,c-free+bw*i+.24,q,q+fh*.52,in0,in0+.56,tr);
                    }
                    fence(b,f,c-free,c+free,q,in0+.7);
                    if(d.odds(.6))washing(q+fh*.6,in0+1.2);
                    lamp(c+d.of(-.6,.6)*free,q+fh-1.2,in0+1.5,q+fh-.35);
                    if(d.odds(.4))b.place(green[2],f.p(c+d.of(-.7,.7)*free,q+.3,in0-.1),f.spin(),d.of(.4,.9),d.of(.4,1.1),.6,unsigned(d.next()));
                }
            }
            if(kind==2){                                            // houses on a shelf, every one another height
                shelf(yy+.02,1.7);
                homes(yy+.02,y1-.3,in0-.2,true);
                slab(b,f,c-free,c+free,y1-.6,y1,in0-.3,back,wm);
                slab(b,f,c-free,c+free,yy,y1,back-.5,back,wm);
                fence(b,f,c-free,c+free,yy+.02,in0-1.6);
                if(d.odds(.7))washing(yy+2.5,in0-1.1);
                for(double u=c-free+3;u<c+free;u+=8)lamp(u,y1-1.7,in0+.3,y1-.6);
            }
            if(kind==3){                                            // a deep ledge with beds, water in a channel, plants over the edge
                shelf(yy+.02,1.9);
                slab(b,f,c-free,c+free,yy,y1,in0+6,in0+6.6,wm);
                slab(b,f,c-free,c+free,y1-.7,y1,in0-.2,in0+6.6,wm);
                for(double u=c-free+.6;u<c+free-3;u+=6.5){
                    slab(b,f,u,u+5,yy,yy+.7,in0+1.2,in0+4.4,wm);
                    const P p=f.p(u+.2,0,in0+1.4),q=f.p(u+4.8,0,in0+4.2);
                    b.bed(std::min(p.x,q.x),std::max(p.x,q.x),yy+.71,std::min(p.z,q.z),std::max(p.z,q.z),1.1,14,.7,.8,true);
                    if(d.odds(.4)){
                        const double g_=std::min(1.1,(tall-2)/7);
                        b.place(green[1],f.p(u+2.5,yy+.65,in0+2.8),d.of(0,6),g_,g_,g_,unsigned(d.next()));
                    }
                    b.place(green[2],f.p(u+2.5,yy+.2,in0-1.8),f.spin(),d.of(.7,1.2),d.of(.8,2.2),.8,unsigned(d.next()));
                }
                slab(b,f,c-free,c+free,yy+.02,yy+.12,in0+.3,in0+.7,Copper);
                fence(b,f,c-free,c+free,yy+.02,in0-1.75);
                lamp(c,y1-2,in0+1,y1-.7);
            }
            if(kind==4){                                            // one large arch, a floor of workshops, a loft, a hoist that stands out
                const double r=std::min(free-1.2,8.5),up=std::min(r,tall*.42),line=y1-1.2-up;
                for(int e:{-1,1})slab(b,f,e<0?c-free:c+r,e<0?c-r:c+free,yy,y1,in0,in0+1.6,wm);
                const P a=f.p(c,0,in0+.8);
                b.arch(a.x,a.z,line,y1,r+.05,.8,r-.02,up,Kit::Round,wm,f.axis?M_PI/2:0);
                slab(b,f,c-free,c+free,yy-.4,yy+.02,in0-1.2,back,Pave);
                slab(b,f,c-r,c+r,yy,y1,back-.5,back,wm);
                const int doors=std::max(2,int(2*r/4.2));
                for(int i=0;i<doors;++i)b.place(kit.kit.old.wayside[int(d.of(0,5.99))],f.p(c-r+2*r*(i+.5)/doors,yy+.02,back-.9),f.spin(),1,1,1,unsigned(d.next()));
                const double loft_=yy+4.3;
                slab(b,f,c-r,c+r,loft_-.3,loft_,in0+5,back,Timber);
                fence(b,f,c-r,c+r,loft_,in0+5.1);
                for(int i=0;i<doors;++i)b.place(kit.kit.old.oriel[i%2],f.p(c-r+2*r*(i+.5)/doors,loft_+.9,back-.55),f.spin(),.9,.85,.8);
                fence(b,f,c-r,c-1.6,yy+.02,in0-1.);
                fence(b,f,c+1.6,c+r,yy+.02,in0-1.);
                const P p=f.p(c,line+up*.6,in0+3),q=f.p(c,line+up*.6,in0-2.3);
                b.rod(p,q,.16,Rust);
                const double hang=d.of(4,9);
                b.rod(q,q+P{0,-hang,0},.025,Dark);
                b.box(q.x-.6,q.x+.6,q.y-hang-1,q.y-hang,q.z-.6,q.z+.6,Timber);
                for(double u:{-.55,.55})lamp(c+u*r,yy+3.6,in0+3.4,line+up*.7);
                if(d.odds(.5))washing(loft_+2.4,in0+5.5);
            }
            if(kind==5){                                            // quiet wall, and what people have added without asking anyone
                quiet(yy,y1);
                const int n=2+int(tall*free/70);
                double u=c+d.of(-.5,.5)*free,v=yy+d.of(2,4);
                for(int i=0;i<n&&v<y1-3.6;++i){                     // they grow next to one another, not scattered
                    const double a=std::clamp(u,c-free+3.2,c+free-3.2),g_=d.of(0,1);
                    if(g_<.45){
                        b.place(kit.kit.old.pod[int(d.of(0,4.99))],f.p(a,v,in0-.55),f.spin(),.9,.95,.8,unsigned(d.next()));
                        for(int e:{-1,1})b.tube(f.p(a+e*2,v-.05,in0-1.6),f.p(a+e*2,v-1.2,in0-1.2),f.p(a+e*2,v-2,in0+.1),.1,Rust);
                    }else if(g_<.75)b.place(kit.kit.old.oriel[int(d.of(0,1.99))],f.p(a,v,in0-.16),f.spin());
                    else{
                        b.place(kit.kit.old.balcony[int(d.of(0,1.99))],f.p(a,v,in0-.16),f.spin());
                        b.place(kit.kit.old.life[int(d.of(0,9.99))],f.p(a,v,in0-.2),f.spin());
                    }
                    if(d.odds(.5))washing(v+2.1,in0-1.3);
                    u=a+(d.odds(.5)?-1:1)*d.of(3.2,5.5);
                    v+=d.of(1.2,3.8);
                }
                b.place(skinOf[m%3][2],f.p(c-free+4,yy,in0),f.spin(),1,tall/8,1);      // the pipes that feed them
            }
            if(kind==6){                                            // the empty field: half of the facing is off, brick shows, scaffold in five lifts
                slab(b,f,c-free,c+free,yy,y1,in0+.25,in0+1.6,wm);
                const int q=std::max(2,int(std::lround(2*free/4))),v=std::max(2,int(std::lround(tall/4)));
                for(int x=0;x<q;++x)for(int k=0;k<v;++k){
                    const double edge=.45+.25*std::sin(x*1.7)+.1*std::sin(x*4.1);
                    if(double(k)/v<edge)b.place(smallOf[m%3][int(d.of(0,2.99))],f.p(c-free+2*free/q*(x+.5),yy+tall*k/v,in0),f.spin(),2*free/q/4,tall/v/4,1,unsigned(d.next()));
                    else slab(b,f,c-free+2*free/q*x+.02,c-free+2*free/q*(x+1)-.02,yy+tall*k/v,yy+tall*(k+1)/v,in0+.1,in0+.3,(x*3+k)%4?Brick:wm);
                }
                for(double u=c-free+.4;u<c+free;u+=2.6)for(double in:{in0-.45,in0-1.75})b.rod(f.p(u+d.of(-.06,.06),yy,in),f.p(u,y1-1+d.of(-.5,1),in),.05,Timber);
                for(double v_=yy+2;v_<y1-1;v_+=2.1){
                    for(double in:{in0-.45,in0-1.75})b.rod(f.p(c-free,v_-.12,in),f.p(c+free,v_-.12+d.of(-.05,.05),in),.045,Timber);
                    b.rod(f.p(c-free,v_+.95,in0-1.75),f.p(c+free,v_+.95,in0-1.75),.03,Timber);
                    const double a=c-free+d.of(0,3),e=c+free-d.of(0,5);
                    for(double u=a;u<e;u+=2.4)if(!d.odds(.12))slab(b,f,u,std::min(e,u+2.35),v_-.06,v_,in0-1.7,in0-.5,Timber);
                }
                b.rod(f.p(c-free*.5,y1-2,in0-2.1),f.p(c-free*.5,yy+1.5,in0-2.1),.02,Dark);
                slab(b,f,c-free*.5-.5,c-free*.5+.5,yy+.6,yy+1.5,in0-2.5,in0-1.8,Timber);
                const double a=c+free*.2;
                slab(b,f,a,a+4.5,yy+tall*.4,yy+tall*.4+5,in0-1.86,in0-1.84,Cloth);
            }
            if(kind!=6)slab(b,f,c-free,c+free,y1-.35,y1,in0-.35,in0+.4,tr);
            for(int e:{-1,1})pilaster(c+e*free,yy,y1,e*(int(yy)%2?1:-1)>0?1.4:.9);
            last=kind;
            yy=y1;
        }
        slab(b,f,c-free,c+free,top-.01,y+h,in0,in0+1.6,wm);
    }
