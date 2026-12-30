    // VAULTS, second form: a hill town on trees of stone. Every leg opens into boughs, the boughs carry vaults, two separate towns stand on them with the sky between.
    // The first form was a flat plate with upright walls on posts: a box on legs.
    struct Limb {
        P a,e;
        double r0,r1;
        P at(double t)const{const double s=std::pow(t,1.7);return {a.x+(e.x-a.x)*s,a.y+(e.y-a.y)*t,a.z+(e.z-a.z)*s};}          // leaves the leg upright and bends outwards
        double thick(double t)const{return r1+(r0-r1)*std::pow(1-t,1.4);}
    };
    void limb(Build& b,const Limb& l,int m,int trim){
        constexpr int n=18;
        for(int i=0;i<n;++i){                                       // drums of stone, each a little wider or narrower than the last, with an open joint
            const double t=double(i)/n,u=double(i+1)/n;
            const P p=l.at(t),q=l.at(u);
            const double r=l.thick(t),s=l.thick(u);
            const double k=1.032+.018*((i*5)%3-1);
            b.loft(p.y-.05,q.y,{p.x,p.z,r,r,r*.45},{q.x,q.z,s,s,s*.45},m);
            b.loft(p.y+.05,q.y-.05,{p.x,p.z,r*k,r*k,r*.45},{q.x,q.z,s*k,s*k,s*.45},i%7==3?trim:m);
            if(i%6==5)b.loft(q.y-.45,q.y+.25,{q.x,q.z,s*1.1,s*1.1,s*.5},{q.x,q.z,s*1.1,s*1.1,s*.5},trim);
        }
    }
    // One leg from the ground to y=0. way 0: plain, 1: a stair winds round it, 2: an open lift shaft.
    // What makes a leg a place: an open stair up its sides to a hung workshop, lamps along it, workshops and stalls round the foot. Own dice, so that nothing else moves.
    void legLife(Build& b,const Pier& q,double from){
        Dice d(mixKey(q.x,q.z,17,now->dice()));
        const double h=q.half,mid=from*.45;
        const auto radius=[&](double y){return y<from+13?h*(1.16-.22*std::max(0.,y-from)/13):h*(y<mid?.98-.24*(y-from)/(mid-from):.76)+.12;};
        const auto face=[&](int s,double r){return Flank{s,q.x-r,q.x+r,q.z-r,q.z+r};};
        static const int round_[4]={0,3,1,2};                       // sides in walking order: -z, +x, +z, -x
        static const int way_[4]={1,1,-1,-1};                       // direction of t along each of them
        double y=from;
        int turn_=int(d.of(0,3.99));
        const int flights=3+int(d.of(0,2.99));
        for(int i=0;i<flights;++i,turn_=(turn_+1)%4){
            const double r=radius(y)+.02,rise=std::min(6.2,2*r*.62);
            const int n=int(rise/.19);
            const Flank f=face(round_[turn_],r);
            const double mid_=round_[turn_]<2?q.x:q.z,s=way_[turn_];
            for(int k=0;k<n;++k){
                const double t=mid_+s*(-r+2*r*(k+.5)/n),yy=y+rise*(k+1)/n;
                f.slab(b,t-r/n-.02,t+r/n+.02,-1.35,.5,yy-.2,yy,k%6==5?Granite:Quarry);
                if(k%6==2)b.rod(f.at(t,-1.28,yy-.1),f.at(t,-1.28,yy+1.),.022,Dark);
                if(k%9==4)b.rod(f.at(t,.2,yy-1.3),f.at(t,-1.2,yy-.2),.1,Quarry);
            }
            b.rod(f.at(mid_-s*r,-1.28,y+1.05),f.at(mid_+s*r,-1.28,y+rise+1.),.03,Bronze);
            y+=rise;
            const double c0=mid_+s*(r-.1),c1=mid_+s*(r+1.4);        // landing at the corner
            f.slab(b,std::min(c0,c1),std::max(c0,c1),-1.4,1.,y-.25,y,Pave);
            const P l=f.at(mid_+s*(r+.9),-.9,y+2.7);
            Houses2::hood(b,l,.13,Copper);
            b.rod(l+P{0,.1,0},f.at(mid_+s*(r-.1),.3,y+3.1),.025,Dark);
        }
        {                                                           // the workshop at the end of the stair, on brackets, with a hoist down to the ground
            const double r=radius(y);
            const Flank f=face(round_[turn_],r);
            const double m=round_[turn_]<2?q.x:q.z,w=std::min(2*r+1.,9.),D=4.6;
            f.slab(b,m-w/2-1.5,m+w/2+1.5,-D-1.2,.4,y-.35,y,Timber);
            for(double u:{-.42,0.,.42})b.rod(f.at(m+u*w,.3,y-4.4),f.at(m+u*w,-D-.6,y-.3),.2,Timber);
            const P p=f.at(m,-D/2+.1,y);
            slotHouse(b,p.x,y,p.z,f.spin(),w,D-.6,d.odds(.5)?6.6:3.3,1+int(d.of(0,2.99)));
            const P e=f.at(m+w/2+1,-D-.6,y);
            b.rod(e,e+P{0,3.4,0},.11,Timber);
            b.rod(e+P{0,3.3,0},f.at(m+w/2+1,-D-2.6,y+3.7),.1,Timber);
            b.rod(f.at(m+w/2+1,-D-2.5,y+3.6),f.at(m+w/2+1,-D-2.5,from+2.2),.02,Dark);
            const P c=f.at(m+w/2+1,-D-2.5,from+1.6);
            b.box(c.x-.6,c.x+.6,c.y-.5,c.y+.6,c.z-.6,c.z+.6,Timber);
        }
        for(int s=0;s<4;++s)if(d.odds(.8)){                          // round the foot: a workshop front, an awning over the bench, goods, a lamp. Stays within 9 m of the leg's middle
            const double r=h*1.16;
            const Flank f=face(s,r);
            const double m=(s<2?q.x:q.z)+d.of(-.3,.3)*h;
            b.place(kit.kit.old.wayside[int(d.of(0,8.99))],f.at(m,-.04,from),f.spin(),1,1,1,unsigned(d.next()));
            const P a=f.at(m-2.1,-.05,from+3.1),e=f.at(m-2.1,-1.8,from+2.5);
            for(int k=0;k<6;++k){
                const P o=(f.at(m+2.1,0,0)-f.at(m-2.1,0,0))*((k+.5)/6);
                Solid& c=b.put(Box,(a+e)*.5+o,{.34,.015,(e-a).size()/2},k%2?Saffron:Cloth);
                c.w=(e-a).unit();
                c.u=(f.at(1,0,0)-f.at(0,0,0)).unit();
                c.v=c.w.cross(c.u);
                if(c.v.y<0)c.v=c.v*-1.;
            }
            for(double u:{-2.1,2.1})b.rod(f.at(m+u,-1.75,from),f.at(m+u,-1.75,from+2.5),.04,Timber);
            const P l=f.at(m,-.9,from+2.35);
            Houses2::hood(b,l,.12,Copper);
            for(int k=0;k<3;++k){
                const double g=d.of(.25,.5);
                const P o=f.at(m+d.of(-3,3),-d.of(.8,1.5),from);
                b.box(o.x-g,o.x+g,from,from+g*1.5,o.z-g,o.z+g,d.odds(.5)?Timber:Cloth);
            }
        }
    }
    void vaultLeg(Build& b,Dice& d,const Pier& q,int way,double top){
        const double h=q.half,from=q.foot+1.4;
        if(way){                                                    // foot of a stair or lift: a gate on both sides with lamps, a bench, a clock-like sign one sees from the lanes
            for(int s:{0,1}){
                const Flank f{s,q.x-5.2,q.x+5.2,q.z-5.2,q.z+5.2};
                const P a=f.at(q.x,.3,0);
                b.arch(a.x,a.z,from+2.6,from+5.6,2.6,.5,1.7,1.7,Kit::Round,Pale);
                for(int e:{-1,1}){
                    f.slab(b,q.x+e*2.15-.45,q.x+e*2.15+.45,-.2,.8,from,from+2.6,Granite);
                    const P l=f.at(q.x+e*2.15,-.75,from+3.3);
                    Houses2::hood(b,l,.17,Copper);
                    b.rod(l+P{0,.15,0},f.at(q.x+e*2.15,.1,from+3.8),.03,Dark);
                    f.slab(b,q.x+e*3.7-.8,q.x+e*3.7+.8,-.6,-.1,from+.4,from+.5,Timber);
                }
                const P c=f.at(q.x,-.3,from+6.3);
                b.put(Oval,c,{.75,.75,.12},way==1?Saffron:Indigo);
                f.slab(b,q.x-3,q.x+3,-2.2,.2,from-.2,from+.02,Pave);
            }
        }
        b.loft(q.foot-3,q.foot+1.4,{q.x,q.z,h*1.12,h*1.12,h*.3},{q.x,q.z,h*1.08,h*1.08,h*.3},Granite);
        if(way==1){                                                  // a round core, thin enough for the stair to stay inside the plan's footprint
            b.drum(q.x,q.z,from,0,3.75,3.75,Quarry);
            const int turns_=std::max(1,int(std::lround((top-from)/8)));
            for(int i=0;i<turns_;++i){
                const double y=from+(top-from)*i/turns_;
                b.place(winding,{q.x,y,q.z},0,1,(top-from)/turns_/8,1);
                if(i%2)b.ring(q.x,q.z,y-.35,y+.2,3.95,3.95,.4,Granite);
                if(i%2==0){
                    Houses2::hood(b,{q.x+4.1*std::cos(i*1.3),y+3,q.z+4.1*std::sin(i*1.3)},.1,Copper);
                }
            }
            return;
        }
        if(way==2){                                                  // four corner piers, ties every 9 m, guides and a car between them
            const double o=3.6;
            for(int s:{-1,1})for(int e:{-1,1})b.loft(from,0,{q.x+s*o,q.z+e*o,1.5,1.5,.3},{q.x+s*o,q.z+e*o,1.2,1.2,.3},Quarry);
            const int ties=std::max(1,int(std::lround(-from/9)));
            for(int i=1;i<=ties;++i){
                const double y=from-from*i/ties;
                for(int s:{-1,1}){
                    b.arch(q.x,q.z+s*o,y-4,y-.6,2.5,.6,2.35,2.2,Kit::Round,Quarry);
                    b.arch(q.x+s*o,q.z,y-4,y-.6,2.5,.6,2.35,2.2,Kit::Round,Quarry,M_PI/2);
                }
                b.ring(q.x,q.z,y-.6,y,5.0,5.0,1.2,Granite);
                if(i%2)Houses2::hood(b,{q.x,y-1.2,q.z+o-.9},.12,Copper);
            }
            for(int s:{-1,1})b.rod({q.x+s*2.1,from,q.z},{q.x+s*2.1,top,q.z},.09,Dark);
            const double y=from-from*d.of(.35,.7);
            b.box(q.x-1.9,q.x+1.9,y,y+.18,q.z-1.7,q.z+1.7,Timber);
            b.box(q.x-1.9,q.x+1.9,y+2.7,y+2.9,q.z-1.7,q.z+1.7,Copper);
            for(int s:{-1,1})for(int e:{-1,1})b.rod({q.x+s*1.8,y+.1,q.z+e*1.6},{q.x+s*1.8,y+2.8,q.z+e*1.6},.06,Bronze);
            b.rod({q.x,y+2.9,q.z},{q.x,top,q.z},.04,Dark);
            return;
        }
        // plain: a stone shaft, thick at the foot, with a waist, courses that stand out, a door and a lamp
        b.loft(from,from+13,{q.x,q.z,h*1.13,h*1.13,h*.3},{q.x,q.z,h*.92,h*.92,h*.35},Quarry);
        for(int j=0;j<7;++j){
            const double y=from+1.8*j,r=h*(1.145-.21*j/7);
            b.loft(y,y+1.72,{q.x,q.z,r,r,h*.3},{q.x,q.z,r-.03,r-.03,h*.3},j%3==1?Granite:Quarry);
        }
        {
            const int face_=int(d.of(0,3.99));
            const Flank f{face_,q.x-h*1.16,q.x+h*1.16,q.z-h*1.16,q.z+h*1.16};
            const double m=face_<2?q.x:q.z;
            b.place(kit.kit.old.wayside[int(d.of(0,5.99))],f.at(m,-.02,from),f.spin());
            const P l=f.at(m,-.7,from+3.4);
            Houses2::hood(b,l,.12,Copper);
            b.rod(l+P{0,.12,0},f.at(m,.2,from+3.8),.03,Dark);
        }
        const double mid=from*.45;
        {                                                          // courses that run right round the leg, one after the other, all of one stone; an iron ring where a crack was
            const int rows=std::max(4,int((-1.5-from-13)/1.15));
            for(int j=0;j<rows;++j){
                const double y=from+13+(-1.5-from-13)*j/rows,g=(-1.5-from-13)/rows,at=y+g/2,r=h*(at<mid?.98-.24*(at-from)/(mid-from):.74+.06*(at-mid)/-mid)+.05+.025*((j*7)%3);
                b.loft(y+.02,y+g-.02,{q.x,q.z,r,r,h*.35},{q.x,q.z,r,r,h*.35},Granite);
            }
            for(int k=0;k<2;++k){                                   // two outlets a leg, each with its dark trail on the stone below
                const int side=int(d.of(0,3.99));
                const double y=from+(-from)*d.of(.45,.92),r=h*(y<mid?.98-.24*(y-from)/(mid-from):.80)+.11,u=d.of(-.35,.35)*h,long_=d.of(6,15);
                const Flank f{side,q.x-r,q.x+r,q.z-r,q.z+r};
                const double t0=(side<2?q.x:q.z)+u;
                b.box(f.at(t0,0,0).x-.22,f.at(t0,0,0).x+.22,y,y+.4,f.at(t0,0,0).z-.22,f.at(t0,0,0).z+.22,Pale);
                b.rod(f.at(t0,.3,y+.2),f.at(t0,-.7,y+.12),.09,Copper);
                for(int i=0;i<4;++i){
                    const double w=.62-.13*i;
                    f.slab(b,t0-w/2+.06*i,t0+w/2+.03*i,-.035,.2,std::max(from+14,y-long_*(i+1)/4),y-long_*i/4,Cast);
                }
            }
            if(d.odds(.5)){                                         // one mended field, in brick, on every second leg
                const int side=int(d.of(0,3.99));
                const double y=from+(-from)*d.of(.3,.6),r=h*(y<mid?.98-.24*(y-from)/(mid-from):.78)+.09;
                const Flank f{side,q.x-r,q.x+r,q.z-r,q.z+r};
                b.place(brickSmall[0],f.at((side<2?q.x:q.z)+d.of(-.2,.2)*h,0,y),f.spin(),d.of(.6,.9),d.of(.5,.9),1,unsigned(d.next()));
            }
        }
        b.loft(from,mid,{q.x,q.z,h*.98,h*.98,h*.35},{q.x,q.z,h*.74,h*.74,h*.35},Quarry);
        b.loft(mid,0,{q.x,q.z,h*.74,h*.74,h*.35},{q.x,q.z,h*.80,h*.80,h*.4},Quarry);
        const int n=std::max(2,int(-from/17));
        for(int i=1;i<n;++i){
            const double y=from-from*i/n,r=h*(y<mid?.98-.24*(y-from)/(mid-from):.77);
            b.loft(y-.5,y+.4,{q.x,q.z,r*1.07,r*1.07,r*.4},{q.x,q.z,r*1.07,r*1.07,r*.4},i%2?Granite:Brick);
        }
        {                                                          // rain from the town: a pipe down one side with clamps, and lamps on brackets, a turn further round each time
            Dice own(mixKey(q.x,q.z,73,now->dice()));
            const auto wide=[&](double y){return y<from+13?h*(1.16-.22*std::max(0.,y-from)/13):h*(y<mid?.98-.24*(y-from)/(mid-from):.79)+.12;};
            const double off=own.of(-.3,.3)*h;
            const int side=int(own.of(0,3.99));
            const auto at_=[&](int s,double u,double out,double y){
                const double r=wide(y)+out;
                return s==0?P{q.x+u,y,q.z-r}:s==1?P{q.x+u,y,q.z+r}:s==2?P{q.x-r,y,q.z+u}:P{q.x+r,y,q.z+u};
            };
            const double hi=-.8,lo_=from+13.5;
            const int parts=std::max(2,int((hi-lo_)/4.5));
            for(int j=0;j<parts;++j){
                const double a=lo_+(hi-lo_)*j/parts,e=lo_+(hi-lo_)*(j+1)/parts;
                b.rod(at_(side,off,.26,a),at_(side,off,.26,e),.19,Clay);
                b.rod(at_(side,off,.26,e-.2),at_(side,off,.26,e+.2),.25,Dark);
                b.rod(at_(side,off+.55,.1,a),at_(side,off+.55,.1,e),.07,Copper);
            }
            int turn_=side+1;
            for(double y=from+17;y<-4;y+=own.of(13,19)){
                const P w_=at_(turn_%4,own.of(-.4,.4)*h,-.1,y+.5),o=at_(turn_%4,0,1.1,y);
                const P l_{turn_%4<2?w_.x:o.x,y,turn_%4<2?o.z:w_.z};
                Houses2::hood(b,l_,.16,Copper);
                b.rod(l_+P{0,.16,0},w_,.035,Dark);
                ++turn_;
            }
        }
        legLife(b,q,from);
        for(int i=0;i<3;++i){
            const double a=d.of(0,6.283);
            b.place(green[2],{q.x+h*.9*std::cos(a),from+d.of(5,13),q.z+h*.9*std::sin(a)},facing(a),d.of(.3,.6),d.of(.6,1.5),.5,unsigned(d.next()));
        }
    }
    // Brickwork in panels, 8 x 8 and 4 x 4 m, outside is -z: real joints, bands of light stone, 0 plain, 1 a mended field, 2 iron clamps, 3 wet streaks from the upper edge.
    int brickOf[4]={-1,-1,-1,-1},brickSmall[3]={-1,-1,-1};
    void brickSkins(){
        if(brickOf[0]>=0)return;
        Dice d(7741);
        const auto panel=[&](double half,double tall,int kind){
            Build b;
            const int rows=int(std::lround(tall/.62));
            const double h=tall/rows,px=d.of(-half+.5,half-2.4),py=d.of(.6,tall-2.6);
            double run[3],far[3];
            for(int i=0;i<3;++i)run[i]=d.of(-half+.4,half-.4),far[i]=d.of(.3,.95)*tall;
            b.box(-half,half,0,tall,-.02,.12,Clay);
            for(int j=0;j<rows;++j){
                const bool band=j%7==5;
                for(double x=-half;x<half-.01;){
                    double w=band?d.of(1.2,2.2):d.of(.7,1.5);
                    if(half-x-w<.5)w=half-x;
                    const double c=x+w/2,y=h*j,out=(band?.09:.05)+d.of(0,.05);
                    int m=band?int(Lime):d.odds(.24)?int(Clay):d.odds(.05)?int(Ochre):int(Brick);
                    if(kind==1&&c>px&&c<px+2.2&&y>py&&y<py+2.1)m=Quarry;
                    if(kind==3)for(int k=0;k<3;++k)if(std::abs(c-run[k])<w/2+.2&&tall-y<far[k])m=Cast;
                    b.box(x+.012,x+w-.012,y+.012,y+h-.012,-out,.02,m);
                    if(kind==2&&band&&d.odds(.6))b.rod({x+w-.2,y+h/2,-out-.02},{std::min(half-.02,x+w+.2),y+h/2,-out-.02},.026,Rust);
                    x+=w;
                }
            }
            return kit.lib.f.add(b.take());
        };
        for(int k=0;k<4;++k)brickOf[k]=panel(4,8,k);
        for(int k=0;k<3;++k)brickSmall[k]=panel(2,4,k==2?3:k);
    }
    // One side of a building part. P at(t,q,y): t along it, q inwards from its outline.
    struct Flank {
        int side;
        double x0,x1,z0,z1;
        bool ax()const{return side<2;}
        double from()const{return ax()?x0:z0;}
        double to()const{return ax()?x1:z1;}
        double spin()const{return side==0?0:side==1?M_PI:side==2?M_PI/2:-M_PI/2;}
        P at(double t,double q,double y)const{return ax()?P{t,y,side==0?z0+q:z1-q}:P{side==2?x0+q:x1-q,y,t};}
        void slab(Build& b,double t0,double t1,double q0,double q1,double y0,double y1,int m)const{
            const P p=at(t0,q0,0),r=at(t1,q1,0);
            b.box(std::min(p.x,r.x),std::max(p.x,r.x),y0,y1,std::min(p.z,r.z),std::max(p.z,r.z),m);
        }
    };
    int panelOf(Dice& d,int mm,bool wet,bool small_){
        const double g=d.of(0,1);
        if(small_)return mm<0?brickSmall[wet?2:g<.12]:smallOf[mm][int(d.of(0,2.99))];
        return mm<0?brickOf[wet&&g<.6?3:g<.10?1:g<.22?2:0]:plainOf[mm][wet&&g<.6?3:g<.10?1:g<.22?2:0];
    }
    void clad(Build& b,Dice& d,const Flank& f,double t0,double t1,double q,double y0,double y1,int mm){
        const int n=std::max(1,int(std::lround((t1-t0)/7))),k=std::max(1,int(std::lround((y1-y0)/7)));
        const double w=(t1-t0)/n,h=(y1-y0)/k;
        for(int j=0;j<k;++j)for(int i=0;i<n;++i)b.place(panelOf(d,mm,j==k-1,false),f.at(t0+w*(i+.5),q,y0+h*j),f.spin(),w/8,h/8,1,unsigned(d.next()));
    }
    // An arch as wide as its bay in a wall of set stones, and what people have made of it. use 0: open, light at the back; 1: a whole house front; 2: workshop with a loft; 3: two galleries.
    static int useOf(Dice& d){                                      // most arches are lived in
        const double g=d.of(0,1);
        return g<.52?1:g<.74?2:g<.92?3:0;
    }
    void archBay(Build& b,Dice& d,const Flank& f,double t0,double t1,double back,double in,double y,double h,int mm,int use){
        const double w=t1-t0,m=(t0+t1)/2,leg=std::min(1.7,w*.16),r=w/2-leg,rise=std::min(r*1.1,h*.5),line=y+h-rise-1.4;
        const int stone_=mm<0?int(Brick):stone(mm),ringed=mm<0?int(Lime):int(Pale);
        const P p=f.at(m,back+1.5,0);
        b.arch(p.x,p.z,line,y+h,w/2,1.3,r,rise,Kit::Round,stone_,f.ax()?0:M_PI/2);
        for(int s:{-1,1})f.slab(b,m+s*(w/2-leg/2)-leg/2,m+s*(w/2-leg/2)+leg/2,back+.2,back+3,y,line,stone_);
        // the face: quarter panels wherever one fits beside or over the opening
        const int n=std::max(3,int(std::lround(w/2.2))),k=std::max(3,int(std::lround(h/2.4)));
        const double cw=w/n,ch=h/k;
        for(int j=0;j<k;++j)for(int i=0;i<n;++i){
            const double c=t0+cw*(i+.5),near=std::max(0.,std::abs(c-m)-cw/2),low=y+ch*j;
            const double roof=near<r?line+rise*std::sqrt(std::max(0.,1-near*near/(r*r))):-1e9;
            if(low>roof+.1)b.place(panelOf(d,mm,j==k-1,true),f.at(c,back+.2,low),f.spin(),cw/4,ch/4,1,unsigned(d.next()));
        }
        for(int s:{-1,1}){                                          // the inner sides of the bay are set stone too, not bare core
            const int to=f.ax()?(s<0?3:2):(s<0?1:0);
            const double turn=to==0?0:to==1?M_PI:to==2?M_PI/2:-M_PI/2;
            const auto side_=[&](double q0,double q1,double at,double y0_,double y1_){
                const int n_=std::max(1,int(std::lround((q1-q0)/4))),k_=std::max(1,int(std::lround((y1_-y0_)/4)));
                for(int j=0;j<k_;++j)for(int i=0;i<n_;++i)b.place(panelOf(d,mm,j==k_-1,true),f.at(at,q0+(q1-q0)*(i+.5)/n_,y0_+(y1_-y0_)*j/k_),turn,(q1-q0)/n_/4,(y1_-y0_)/k_/4,1,unsigned(d.next()));
            };
            side_(back+.25,back+2.95,m+s*(w/2-leg),y,line);
            if(in-back>5&&use!=1)side_(back+3,in-.4,m+s*(w/2-.4),y,y+h-.7);
        }
        const int stones=std::max(9,int(r*2.6)|1);
        for(int i=0;i<stones;++i){                                  // ring of cut stones
            const double a0=M_PI*(i+.5)/stones,c=std::cos(a0),q=std::sin(a0);
            const P o=f.at(m+c*(r+.32),back+.12,line+q*(rise+.32));
            Solid& e=b.put(Box,o,{M_PI*(r+rise)/2/stones/2-.02,.36,.24},i==stones/2||d.odds(.7)?ringed:stone_);
            const P side=f.ax()?P{1,0,0}:P{0,0,1};
            e.u=(side*-q+P{0,c,0}).unit();
            e.v=(side*c+P{0,q,0}).unit();
            e.w=e.u.cross(e.v);
        }
        f.slab(b,t0,t1,back+2.8,in,y+h-.6,y+h,Pave);
        for(int s:{-1,1})f.slab(b,m+s*(w/2-.2)-.2,m+s*(w/2-.2)+.2,back+3,in,y,y+h-.6,stone_);
        const double deep=in-back,room=2*r-.3;
        const P lamp=f.at(m,back+3.4,std::min(line+rise*.55,y+h-2));
        Houses2::hood(b,lamp,.15,Copper);
        b.rod(lamp+P{0,.16,0},{lamp.x,y+h-.7,lamp.z},.02,Dark);
        if(use==1&&room>4.6&&deep>5.5){                             // the house fills the arch almost to its crown
            const double D=std::min(8.,deep-1.4);
            house(b,d,f.at(m,back+1.2+D/2,0).x,y,f.at(m,back+1.2+D/2,0).z,f.spin(),std::min(room,13.),D,3.3*std::max(1,int((line+rise*.45-y)/3.3)),1);
            clad(b,d,f,t0,t1,in-.3,y,y+h-.6,mm);
            if(d.odds(.55)){
                const double yy=y+3.3*(1+int(d.of(0,1.99)))-.7,q=back+.9;
                if(yy<line+rise*.3){
                    b.rod(f.at(m-r,q,yy),f.at(m+r,q,yy),.012,Dark);
                    for(double u=m-r+.5;u<m+r-1;){
                        const double wide=d.of(.4,.95),drop=d.of(.5,1.15);
                        f.slab(b,u,u+wide,q-.012,q+.012,yy-drop,yy,d.odds(.45)?White:d.odds(.4)?Indigo:Cloth);
                        u+=wide+d.of(.1,.8);
                    }
                }
            }
            return;
        }
        clad(b,d,f,t0+.3,t1-.3,in-.5,y,y+h-.6,mm);
        const int doors=std::max(1,int(room/4.4));
        for(int i=0;i<doors;++i){
            const double c=m-room/2+room*(i+.5)/doors;
            b.place(kit.kit.old.wayside[int(d.of(0,5.99))],f.at(c,in-.85,y),f.spin(),1,1,1,unsigned(d.next()));
            const P l=f.at(c,in-1.7,y+3.1);
            Houses2::hood(b,l,.1,Copper);
            b.rod(l+P{0,.1,0},f.at(c,in-.6,y+3.4),.02,Dark);
        }
        const int floors=use==3?std::max(1,int((h-5)/3.6)):use==2?1:0;
        for(int j=1;j<=floors;++j){                                 // galleries and lofts end where the arch leaves headroom
            const double up=y+3.7*j;
            if(up+2.3>line+rise*.8)break;
            const double q0=use==2?back+deep*.55:back+3;
            f.slab(b,m-r+.05,m+r-.05,q0,in,up-.25,up,Timber);
            f.slab(b,m-r+.05,m+r-.05,q0+.05,q0+.25,up-.5,up-.25,Timber);
            const int parts=std::max(1,int(std::lround(2*r/6)));
            for(int i=0;i<parts;++i){
                const double c=m-r+2*r*(f.side==0||f.side==3?i:i+1)/parts;
                const P q=f.at(c,q0+.12,up);
                b.place(kit.lib.rail,f.ax()?P{m-r+2*r*i/parts,up,q.z}:P{q.x,up,m-r+2*r*(i+1)/parts},f.ax()?0:M_PI/2,2*r/parts/6,1,1);
            }
            for(int i=0;i<doors;++i)if(d.odds(.7))b.place(kit.kit.old.oriel[i%2],f.at(m-room/2+room*(i+.5)/doors,in-.6,up+.9),f.spin(),.9,.85,.8);
            if(d.odds(.8))b.place(kit.kit.old.life[int(d.of(0,9.99))],f.at(m+d.of(-r*.5,r*.5),q0+.8,up),f.spin());
        }
        if(d.odds(.7))b.place(kit.kit.old.life[int(d.of(0,9.99))],f.at(m+d.of(-r*.5,r*.5),back+d.of(3.5,5),y),f.spin());
    }
    // A straight public stair along a wall, steps of 17 cm on solid masonry, from (t0,y0) up to y1; dir: which way it climbs.
    void streetStair(Build& b,const Flank& f,double t0,int dir,double q,double wide,double y0,double y1){
        const int n=std::max(1,int(std::lround((y1-y0)/.172)));
        const double rise=(y1-y0)/n,go=.30;
        for(int i=0;i<n;++i){
            const double a=t0+dir*go*i,e=a+dir*(go+.02);
            f.slab(b,std::min(a,e),std::max(a,e),q,q+wide,std::max(y0-.1,y0+rise*(i+1)-1.6),y0+rise*(i+1),i%11==10?Lime:Pave);
        }
        const double e=t0+dir*go*n;
        const P p0=f.at(t0,q+.12,y0+1.05),p1=f.at(e,q+.12,y1+1.05);
        b.rod(p0,p1,.04,Bronze);
        for(int i=0;i<=n;i+=5){
            const P p=f.at(t0+dir*go*i,q+.12,y0+rise*i);
            b.rod(p,p+P{0,1.05,0},.02,Dark);
        }
    }
    // A slim tower: stair, water, bells. Four sides of set stones, slits, an open top storey, a small dome or a roof.
    void slimTower(Build& b,Dice& d,double x,double z,double half,double y0,double y1,int mm,bool round_){
        const int stone_=mm<0?int(Brick):stone(mm);
        const double top=y1-half*2.2-4;
        b.box(x-half+.1,x+half-.1,y0,top,z-half+.1,z+half-.1,stone_);
        for(int side=0;side<4;++side){
            const Flank f{side,x-half,x+half,z-half,z+half};
            clad(b,d,f,f.from(),f.to(),.1,y0,top,mm);
            for(double y=y0+7+side;y<top-4;y+=8)f.slab(b,(f.from()+f.to())/2-.25,(f.from()+f.to())/2+.25,-.16,.1,y,y+1.7,Dark);
            for(double q:{-.62,.0,.62}){                            // the open storey on top
                const P c=f.at((f.from()+f.to())/2+q*half,.5,0);
                b.arch(c.x,c.z,top+3.2,top+5,half*.33,.4,half*.24,half*.3,Kit::Round,stone_,f.ax()?0:M_PI/2);
            }
            for(double q:{-.95,-.31,.31,.95}){
                const P c=f.at((f.from()+f.to())/2+q*half,.5,0);
                b.box(c.x-.28,c.x+.28,top+.4,top+3.2,c.z-.28,c.z+.28,Lime);
            }
        }
        b.box(x-half-.35,x+half+.35,top,top+.4,z-half-.35,z+half+.35,Lime);
        b.box(x-half-.35,x+half+.35,top+5,top+5.5,z-half-.35,z+half+.35,Lime);
        Houses2::hood(b,{x,top+3.6,z},.2,Copper);
        b.rod({x,top+3.8,z},{x,top+5,z},.03,Dark);
        if(round_)b.dome(x,z,top+5.5,top+5.5+half*1.1,half*.95,half*1.1,.25,Copper);
        else b.loft(top+5.5,top+5.5+half*1.6,{x,z,half,half,.1},{x,z,.2,.2,.05},Copper);
        b.rod({x,top+5.4+half*1.05,z},{x,y1,z},.07,Bronze);
    }
    // A town that climbed: some sides go straight up, others step back into streets, no two terraces alike. On top a hall with a dome or only towers.
    void hillTown(Build& b,Dice& d,const Bay& f0,double y0,double y1,int mm,bool hall){
        double x0=f0.x0(),x1=f0.x1(),z0=f0.z0(),z1=f0.z1(),y=y0;
        const int core=mm<0?int(Brick):stone(mm);
        const double in=8.6;
        std::vector<std::array<double,4>> crown;
        for(int level=0;y1-y>14&&x1-x0>27&&z1-z0>27;++level){
            const double tall[4]={11.,14.3,14.3,17.6},h=tall[int(d.of(0,3.99))];
            // which sides step back here: always the street side or its neighbour, never all four
            double back_[4];
            int stepped=0;
            for(int side=0;side<4;++side){
                const double width=side<2?z1-z0:x1-x0;
                const bool go=width>40&&stepped<2&&d.odds(side==0||side==2?.72:.42);
                back_[side]=go?d.of(8.8,12.5):d.of(0,1.3);
                stepped+=go;
            }
            b.box(x0+in,x1-in,y,y+h-.35,z0+in,z1-in,core);
            b.box(x0+in-.5,x1-in+.5,y+h-.35,y+h,z0+in-.5,z1-in+.5,Pave);
            for(int side=0;side<4;++side){
                const bool ax=side<2,sheer=back_[side]<8;
                const Flank f{side,ax?x0:x0,ax?x1:x1,ax?z0:z0+in,ax?z1:z1-in};
                const double a=f.from(),e=f.to();
                if(sheer)f.slab(b,a,e,.4,in,y+h-.5,y+h,Pave);       // the next storey stands on it
                const double climbs=!sheer&&e-a>h/.172*.30+9?h:0;
                for(double t=a;t<e-4;){
                    double w=d.of(5.6,9.5)*(d.odds(.28)?1.6:1);
                    if(e-t-w<4.8)w=e-t;
                    w=std::min(w,17.);
                    const bool corner=ax&&(t<a+.01||t+w>e-.01);
                    const double out=corner?0:d.of(0,1.8),pick=corner?d.of(.63,.89):d.of(0,1),m=t+w/2;
                    if(pick<.62&&w<13.5){
                        const double D=7.4;
                        int most=std::max(1,int((h-.6)/3.3));
                        if(!sheer&&d.odds(.3))++most;               // where nothing stands above, one may be taller than its terrace
                        const double high=3.3*std::max(1,most-int(d.of(0,sheer?1.6:2.6)));
                        const P p=f.at(m,out+D/2+.2,0);
                        house(b,d,p.x,y,p.z,f.spin(),w-.15,D,high,d.odds(.6)?1:2);
                        f.slab(b,t,t+w,out+D+.2,in+.1,y,y+h-.5,core);
                        if(high<h-3&&!sheer)clad(b,d,f,t,t+w,out+D+.2,y+high,y+h,mm);
                    }else if(pick<.90||w>=13.5)archBay(b,d,f,t,t+w,out,in,y,h,mm,useOf(d));
                    else{
                        f.slab(b,t,t+w,out+1,in+.1,y,y+h-.2,core);
                        clad(b,d,f,t,t+w,out+1,y,y+h-.2,mm);
                        f.slab(b,t,t+w,out+.6,in,y+h-.2,y+h+.35,mm<0?Lime:Pale);
                        for(double u:{t+.9,t+w-.9}){
                            const P p=f.at(u,out+.5,0),q=f.at(u,out+1,0);
                            b.loft(y,y+h*.8,{p.x,p.z,.8,.8,.1},{q.x,q.z,.45,.45,.05},mm<0?Clay:core);
                        }
                        if(side<3)b.place(green[2],f.at(m+d.of(-2,2),out+.7,y+h),f.spin(),d.of(.5,1.1),d.of(.6,1.7),.7,unsigned(d.next()));      // growth on the shady sides only
                    }
                    if(corner)for(int s:{-1,1})if(s<0?t<a+.01:t+w>e-.01){
                        const Flank g{s<0?2:3,x0,x1,z0,z1};
                        clad(b,d,g,side==0?z0+.2:z1-in,side==0?z0+in:z1-.2,-.02,y,y+h-.3,mm);
                    }
                    if(sheer&&d.odds(.35))b.place(green[2],f.at(m,out+.1,y+h),f.spin(),d.of(.4,.8),d.of(.4,1.2),.6,unsigned(d.next()));
                    t+=w;
                }
                if(climbs>0){                                       // the stepped street: along the terrace that was just left, up to this one
                    const Flank wall{side,x0,x1,z0,z1};
                    const int dir=(level+side)%2?1:-1;
                    const double long_=h/.172*.30,from=dir>0?wall.from()+in+1:wall.to()-in-1;
                    if(level&&from+dir*long_>wall.from()+3&&from+dir*long_<wall.to()-3)streetStair(b,wall,from,dir,-3.1,2.9,y,y+h);
                }
            }
            if(level>1||d.odds(.4))crown.push_back({x1-in-3,z1-in-3,y+h,double(level)});
            y+=h;
            x0+=back_[2];
            x1-=back_[3];
            z0+=back_[0];
            z1-=back_[1];
            for(int side=0;side<4;++side)if(back_[side]>8){          // railing, lamps, and what people have put there; the stair's end stays free
                const Flank f{side,x0,x1,z0,z1};
                const double wide_=back_[side];
                for(double u=f.from();u<f.to()-1;u+=6){
                    const double w=std::min(6.,f.to()-u);
                    const P q=f.at(f.ax()?u:u+w,-wide_+.25,y);
                    b.place(kit.lib.rail,q,f.ax()?0:M_PI/2,w/6,1,1);
                }
                for(double u=f.from()+d.of(2,5);u<f.to()-2;u+=d.of(9,14)){
                    const P q=f.at(u,-wide_+.6,y);
                    b.rod(q,q+P{0,3.3,0},.05,Dark);
                    Houses2::hood(b,q+P{0,3.2,0},.13,Copper);
                }
                for(double u=f.from()+d.of(3,6);u<f.to()-4;u+=d.of(4.5,9)){
                    const double g=d.of(0,1);
                    const P q=f.at(u,-wide_+2.1,y);
                    if(g<.38)b.place(kit.kit.old.life[int(d.of(0,9.99))],f.at(u,-wide_+1.9,y),f.spin());
                    else if(g<.62){                                   // a stall: four posts, a sloping cloth, a table with goods
                        for(int s:{-1,1})for(int e:{-1,1})b.rod(q+P{s*1.2,0,e*.9},q+P{s*1.2,2.3+.2*e,e*.9},.035,Timber);
                        b.box(q.x-1.4,q.x+1.4,y+2.35,y+2.39,q.z-1.1,q.z+1.1,Cloth);
                        b.box(q.x-1.1,q.x+1.1,y+.75,y+.8,q.z-.45,q.z+.45,Timber);
                        for(int k=0;k<5;++k)b.box(q.x-1.+.42*k,q.x-.66+.42*k,y+.8,y+.8+d.of(.1,.3),q.z-.3,q.z+.2,k%2?Clay:Ochre);
                    }else if(g<.8){                                   // a low bed of set stone
                        b.box(q.x-1.5,q.x+1.5,y,y+.5,q.z-.8,q.z+.8,Quarry);
                        b.bed(q.x-1.3,q.x+1.3,y+.51,q.z-.6,q.z+.6,.8,10,.7,.8,true);
                    }
                }
            }
            for(int side:{0,2})if(back_[side]>8){                   // one tree in a bed and a lamp on each new terrace
                const Flank f{side,x0,x1,z0,z1};
                const double t=d.of(f.from()+5,f.to()-5);
                const P q=f.at(t,-back_[side]/2+1.4,y);
                b.box(q.x-1.1,q.x+1.1,y,y+.6,q.z-1.1,q.z+1.1,Quarry);
                b.bed(q.x-.9,q.x+.9,y+.61,q.z-.9,q.z+.9,.8,10,.7,.8,true);
            }
        }
        const double cx=(x0+x1)/2,cz=(z0+z1)/2;
        if(hall){                                                   // the landmark: a round hall with a drum of windows and a wide copper dome
            const double R=std::min({(x1-x0)/2-1.5,(z1-z0)/2-1.5,17.});
            b.drum(cx,cz,y,y+9,R,R,Lime);
            const int n=std::max(12,int(R*1.5));
            for(int i=0;i<n;++i){
                const double a=2*M_PI*i/n,c=std::cos(a),q=std::sin(a);
                b.rod({cx+c*R*1.02,y,cz+q*R*1.02},{cx+c*R*1.02,y+9.4,cz+q*R*1.02},.42,Pale);
                b.arch(cx+(R+.1)*std::sin(a+M_PI/n),cz+(R+.1)*std::cos(a+M_PI/n),y+5.4,y+8.4,M_PI*R/n*.8,.25,M_PI*R/n*.5,1.6,Kit::Round,Pale,a+M_PI/n);
            }
            b.ring(cx,cz,y+9,y+9.8,R+.9,R+.9,1.8,Lime);
            b.dome(cx,cz,y+9.8,y+9.8+R*.86,R*.97,R*.9,.4,Copper);
            for(int i=0;i<16;++i){
                const double a=2*M_PI*i/16;
                P was{cx+R*.98*std::cos(a),y+9.8,cz+R*.98*std::sin(a)};
                for(int k=1;k<=6;++k){
                    const double u=k*M_PI/14;
                    const P to{cx+R*.98*std::cos(a)*std::cos(u),y+9.8+R*.91*std::sin(u),cz+R*.98*std::sin(a)*std::cos(u)};
                    b.rod(was,to,.13,Bronze);
                    was=to;
                }
            }
            const double l=y+9.8+R*.86;
            b.ring(cx,cz,l-.6,l+.3,R*.32,R*.32,.5,Lime);
            for(int i=0;i<8;++i)b.rod({cx+R*.27*std::cos(i*M_PI/4),l,cz+R*.27*std::sin(i*M_PI/4)},{cx+R*.27*std::cos(i*M_PI/4),l+3.4,cz+R*.27*std::sin(i*M_PI/4)},.16,Lime);
            Houses2::hood(b,{cx,l+2.4,cz},.22,Copper);
            b.rod({cx,l+2.6,cz},{cx,l+3.6,cz},.03,Dark);
            b.dome(cx,cz,l+3.4,l+3.4+R*.26,R*.31,R*.27,.15,Copper);
            y=l+3.4+R*.27;
        }else roofs(b,d,x0,x1,y,z0,z1,3);
        const size_t most=hall?2:3;
        for(size_t i=0;i<crown.size()&&i<most;++i){
            const auto& c=crown[crown.size()-1-i];
            slimTower(b,d,c[0]-(i%2?22:0)*(i>1),c[1]-(i%2)*18,i==0?4.4:3.4,c[2],std::min(y1,c[2]+(i==0?46.:27.)+d.of(0,8)),i%2?1:mm,i%2);
        }
    }
    // Parts of the town that hang under the belt: small stacks of houses on their own decks, each at another depth, so the lower edge is no line.
    void hangers(Build& b,Dice& d,const Bay& f,double belt){
        for(int side:{0,1})for(double x=f.x0()+7;x<f.x1()-7;x+=d.of(10.5,15)){
            const int floors=1+int(d.of(0,3.6));
            const double w=d.of(6.5,9),D=7,drop=3.6*floors+d.of(4,9),y=belt-drop,z=side?f.z1()-D/2-.8:f.z0()+D/2+.8;
            if(y<3)continue;
            b.box(x-w/2-.8,x+w/2+.8,y-.4,y,z-D/2-.7,z+D/2+.7,Timber);
            for(int s:{-1,1})for(int e:{-1,1})b.rod({x+s*(w/2+.6),y-.3,z+e*(D/2+.5)},{x+s*(w/2+.6),belt,z+e*(D/2+.5)},.1,Dark);
            b.loft(y-2.6,y-.4,{x,z,.5,.5,.2},{x,z,w*.42,D*.42,.6},Timber);
            const bool was=sure;
            sure=true;
            house(b,d,x,y,z,side?M_PI:0,w,D,3.3*floors,2);
            sure=was;
            const P l{x,y-3.1,z};
            Houses2::hood(b,l,.14,Copper);
            b.rod(l+P{0,.14,0},{x,y-2.5,z},.03,Dark);
            b.place(green[2],{x+w*.3,y,side?f.z1()-.2:f.z0()+.2},side?M_PI:0,.6,d.of(.6,1.6),.6,unsigned(d.next()));
        }
    }
    inline static std::vector<std::array<double,4>> standVaults;      // where its load comes down, for check.cpp
    // Life under an arcade: a house in most bays, its front a walk behind the arches, and brick rooms behind, so no hall is empty from edge to edge.
    void dwell(Build& b,Dice& d,const Bay& f,double y0,double y1,double cell,double full,int m){
        const double walk=4.2,D=8.5;
        const int nx=std::max(1,int(std::lround(2*f.hx/cell))),nz=std::max(1,int(std::lround(2*f.hz/cell)));
        const double w=2*f.hx/nx,q=2*f.hz/nz;
        const double in=walk+D+.4;
        if(f.hx>in+3&&f.hz>in+3)b.box(f.x0()+in,f.x1()-in,y0,y1-.5,f.z0()+in,f.z1()-in,m);
        const auto home=[&](double x,double z,double spin,double wide){
            if(!d.odds(full))return;
            house(b,d,x,y0,z,spin,std::min(wide,14.),D,d.odds(.5)&&y1-y0>11?6.6:3.3,1);
        };
        for(int i=0;i<nx;++i)for(int s:{-1,1})home(f.x0()+w*(i+.5),f.z+s*(f.hz-walk-D/2),s<0?0:M_PI,w*.80);
        for(int k=1;k+1<nz;++k)for(int s:{-1,1})home(f.x+s*(f.hx-walk-D/2),f.z0()+q*(k+.5),s<0?M_PI/2:-M_PI/2,q*.80);
    }
    void w_vaults2(Build& b,Dice& d,const Plan& p){
        turns();
        skins();
        brickSkins();
        standVaults.clear();
        const Bay &l=p.box[0],&r=p.box[1],&u=p.box[6],&west=p.box[7],&east=p.box[8];
        const double y1=l.hi[0],belt=36,street=27;
        // which legs carry stairs and lifts: the ones nearest the middle of each side; lifts next to them
        std::vector<int> way(p.pier.size(),0);
        const auto pick=[&](double x,double z,int what){
            int best=-1;
            double least=1e9;
            for(size_t i=0;i<p.pier.size();++i)if(!way[i]&&p.pier[i].half>5.4){
                const double e=std::hypot(p.pier[i].x-x,p.pier[i].z-z);
                if(e<least)least=e,best=int(i);
            }
            if(best>=0)way[size_t(best)]=what;
        };
        pick(-116,54,1);pick(-116,0,2);pick(82,-54,1);pick(130,54,2);       // (116,54) stays plain: it alone carries the back of the eastern grove
        for(size_t i=0;i<p.pier.size();++i)vaultLeg(b,d,p.pier[i],way[i],way[i]==1?street:belt);
        // Boughs: to every point under the vaults from the nearest leg; and every plain leg opens at least into two.
        std::vector<P> node;
        for(const Bay* f:{&l,&r})for(int i=0;i<3;++i)for(int k=0;k<4;++k)node.push_back({f->x0()+7+(2*f->hx-14)*i/2.,belt-1,f->z0()+8+(2*f->hz-16)*k/3.});
        for(int k:{0,1,3})for(const Bay* f:{&l,&r})node.push_back({f==&l?f->x1()-2.4:f->x0()+2.4,19,f->z0()+9+(2*f->hz-18)*k/3.});      // the feet of the great arch
        for(const P& n:node)standVaults.push_back({n.x,n.z,n.y,2});
        std::vector<Limb> limbs;
        std::vector<int> used(p.pier.size(),0);
        const auto join=[&](size_t i,const P& n){
            const Pier& q=p.pier[i];
            limbs.push_back({{q.x,-.6,q.z},n,q.half*.72,1.7});
            ++used[i];
        };
        for(const P& n:node){
            int best=-1;
            double least=1e9;
            for(size_t i=0;i<p.pier.size();++i)if(!way[i]){
                const double e=std::hypot(p.pier[i].x-n.x,p.pier[i].z-n.z)+1.5*used[i];
                if(e<least)least=e,best=int(i);
            }
            if(best>=0)join(size_t(best),n);
        }
        for(size_t i=0;i<p.pier.size();++i)while(!way[i]&&used[i]<2){
            const Pier& q=p.pier[i];
            size_t best=0;
            double least=1e9;
            for(size_t k=0;k<24;++k){
                const double e=std::hypot(node[k].x-q.x,node[k].z-q.z)+(used[i]&&std::hypot(node[k].x-q.x,node[k].z-q.z)<9?30:0);
                if(e<least)least=e,best=k;
            }
            join(i,node[best]);
        }
        for(const Limb& k:limbs)limb(b,k,Quarry,Granite);
        for(size_t k=0;k<24;++k){
            const P& n=node[k];
            const Bay& f=n.x<0?l:r;
            const double hx=std::min({9.5,n.x-f.x0(),f.x1()-n.x}),hz=std::min({9.5,n.z-f.z0(),f.z1()-n.z});
            b.flare(n.x,n.z,belt-8,belt+.1,1.6,hx,hz,false,Tuff);
            const double r0=1.6/std::max(hx,hz);
            const auto skin_=[&](double a,double v,double out){      // a point on the bowl: its own formula, r^2 = r0^2 + (1 - r0^2) v^2
                const double q=std::sqrt(r0*r0+(1-r0*r0)*v*v);
                return P{n.x+(hx*q+out)*std::cos(a),belt-8+8.1*v,n.z+(hz*q+out)*std::sin(a)};
            };
            constexpr int ribs_=12;
            for(int i=0;i<ribs_;++i){                               // ribs from the bough to the edge of the bowl
                const double a=2*M_PI*(i+.5)/ribs_;
                for(int j=0;j<7;++j)b.rod(skin_(a,.04+.13*j,.02),skin_(a,.04+.13*(j+1),.02),i%3?.20:.30,i%3?Quarry:Granite);
            }
            for(double v:{.34,.52,.68,.82})for(int i=0;i<24;++i)b.rod(skin_(2*M_PI*i/24,v,-.03),skin_(2*M_PI*(i+1)/24,v,-.03),.07,Granite);      // courses between them
            const double wet=2*M_PI*(int(k*5)%ribs_)/ribs_;          // one field a bowl is wet: a spout and its dark trail down to the bough
            for(int j=0;j<6;++j)b.rod(skin_(wet,.12+.12*j,.0),skin_(wet,.12+.12*(j+1),.0),.10+.03*j,Cast);
            b.rod(skin_(wet,.86,-.3),skin_(wet,.80,.75),.10,Copper);
            const P l_=skin_(wet+M_PI,.62,1.1);
            Houses2::hood(b,l_,.15,Copper);
            b.rod(l_+P{0,.16,0},skin_(wet+M_PI,.82,0),.025,Dark);
        }
        const auto clear=[&](double x,double y,double z,double away){
            for(const Limb& k:limbs)if(y<k.e.y&&y>k.a.y){
                const double t=(y-k.a.y)/(k.e.y-k.a.y);
                const P c=k.at(t);
                if(std::hypot(c.x-x,c.z-z)<away+k.thick(t))return false;
            }
            for(size_t i=0;i<p.pier.size();++i)if(way[i]&&std::hypot(p.pier[i].x-x,p.pier[i].z-z)<away+5.4)return false;
            return true;
        };
        // The underside: a street hung between the boughs, houses hanging beside it, lamps, plants over the edge.
        for(const Bay* f:{&l,&r})for(int side:{0,1}){
            const double z0=side?f->z1()-15.5:f->z0()+.6,z1=z0+14.9,edge=side?z1:z0,out=side?1:-1;
            b.box(f->x0()+1,f->x1()-1,street-.45,street,z0,z1,Pave);
            for(double x=f->x0()+1;x<f->x1()-1.5;x+=6){
                const double w=std::min(6.,f->x1()-1-x);
                b.place(kit.lib.rail,{x,street,edge-out*.15},0,w/6,1,1);
                b.place(kit.lib.rail,{x,street,(side?z0:z1)+out*.15},0,w/6,1,1);
                for(double z:{z0+.4,z1-.4})b.rod({x+w/2,street-.2,z},{x+w/2,belt,z},.07,Dark);
                b.box(x+w/2-.15,x+w/2+.15,street-.85,street-.45,z0+.2,z1-.2,Timber);
            }
            bool stairs=false;
            for(double x=f->x0()+3;x<f->x1()-8;){
                const double w=d.of(6,10),m=x+w/2;
                x+=w+d.of(.3,3);
                if(!clear(m,street+4,side?z1-6.6:z0+6.6,w*.5+1))continue;
                if(!stairs&&d.odds(.4)){
                    b.place(flight,{m,street,side?z1-2.4:z0+2.4},0,.95,(belt+1.2-street)/8,1);
                    stairs=true;
                    continue;
                }
                house(b,d,m,street,side?z1-6.8:z0+6.8,side?M_PI:0,w-.2,8,d.odds(.35)?6.6:3.3,2);
            }
            for(double x=f->x0()+5;x<f->x1()-3;x+=d.of(6,10)){
                const P q{x,street+4.6+d.of(-.5,.8),edge-out*1.1};
                Houses2::hood(b,q,.12,Copper);
                b.rod(q+P{0,.14,0},{q.x,belt,q.z},.018,Dark);
                b.place(green[2],{x+d.of(-2,2),street+.2,edge+out*.05},side?M_PI:0,d.of(.5,1.1),d.of(.5,1.8),.6,unsigned(d.next()));
            }
            ++decks;
        }
        // The belt on the boughs: an open arcade, set back in front so the stairs from below come out on a walk.
        for(const Bay* f:{&l,&r}){
            b.box(f->x0(),f->x1(),belt,belt+1.2,f->z0()+4.4,f->z1()-4.4,Tuff);
            for(double x=f->x0()+1.4;x<f->x1()-.6;x+=2.9)b.box(x-.28,x+.28,belt-.55,belt+.02,f->z0()+4.4,f->z1()-4.4,int(x)%4?Quarry:Granite);      // cross ribs carry the floor of the belt
            Dice own(mixKey(f->x,belt,71,now->dice()));                 // own dice: the towns above must not change with the floor
            for(int s:{-1,1})for(double x=f->x0();x<f->x1()-.1;){     // the edge of the floor: set stones with joints
                const double w=std::min(own.of(1.2,2.6),f->x1()-x),z=f->z+s*(f->hz-4.4);
                b.box(x+.015,x+w-.015,belt+.03,belt+1.1,std::min(z-s*.3,z+s*own.of(.05,.13)),std::max(z-s*.3,z+s*.13),own.odds(.12)?Pale:Tuff);
                x+=w;
            }
            for(double q:{-.62,-.55,.18,.58}){                       // mains under the floor, hung from the ribs; one of them weeps
                const double z=f->z+q*(f->hz-5),R=q<-.6?.34:q<0?.14:q<.3?.22:.3;
                const int m_=q<-.6?int(Clay):q<0?int(Copper):q<.3?int(Rust):int(Clay);
                b.rod({f->x0()+.6,belt-1.05,z},{f->x1()-.6,belt-1.05,z},R,m_);
                for(double x=f->x0()+1.4;x<f->x1()-.6;x+=5.8){
                    b.rod({x,belt-1.05-R,z},{x,belt-.3,z},.03,Dark);
                    b.rod({x+1.1,belt-1.05,z},{x+1.35,belt-1.05,z},R*1.22,m_==Clay?Granite:Dark);
                }
            }
            for(int s:{-1,1}){                                      // the two ends: corbels like those at the long sides, but coarser
                const Bay& up_=u;
                const double wall=s<0?f->x0():f->x1(),edge=s<0?up_.x0():up_.x1(),far=s*(edge-wall);
                if(f==(s<0?&l:&r)&&far>1.2)for(double z=f->z0()+8.6;z<f->z1()-8;){
                    const double w=own.of(.45,.7),top_=u.lo[0]-1.1,tall=std::min(5.2,1.6+far*.8);
                    for(int j=0;j<5;++j){
                        const double q0=far*.97*std::pow((j+.25)/5,1.35)+.25,q1=far*.97*std::pow((j+1.)/5,1.35)+.25;
                        b.loft(top_-tall*(5-j)/5.+.02,top_-tall*(4-j)/5.,{wall+s*(q0/2-.2),z,q0/2+.2,w,.06},{wall+s*(q1/2-.2),z,q1/2+.2,w,.06},j%4==1?Tuff:Quarry);
                    }
                    z+=own.of(3.4,4.8);
                }
            }
            const Bay q{f->x,f->z,f->hx,f->hz-7.2,{0,0},{0,0}};
            vaults(b,d,q,belt+1.2,y1,12.2,.5,Brick);
            dwell(b,d,q,belt+1.2,y1,12.2,.7,Brick);
            for(int s:{-1,1})for(double x=f->x0();x<f->x1()-1;x+=6){
                const double w=std::min(6.,f->x1()-x);
                b.place(kit.lib.rail,{x,belt+1.2,f->z+s*(f->hz-4.55)},0,w/6,1,1);
            }
        }
        // The great arch between the two groves.
        const double x0=l.x1()-3,x1=r.x0()+3,c=(x0+x1)/2,half=(x1-x0)/2,line=19;
        const double hi=std::max(p.box[3].lo[0],p.box[3].lo[1]),z0=p.box[2].z0(),z1=p.box[2].z1();
        // Two bands, because the plan has no leg at the back of the eastern grove that could carry a foot in the middle. Between them the sky falls through to the ground.
        const double well0=-12,well1=40;
        for(const auto& band:{std::array<double,3>{z0,well0,3},std::array<double,3>{well1,z1,2}}){
            const int ribs=int(band[2]);
            const double step=(band[1]-band[0]-6)/(ribs-1);
            for(int i=0;i<ribs;++i)b.arch(c,band[0]+3+step*i,line,y1,half,3,half-.5,hi-line,Kit::Rise,i%2?Brick:Quarry);
            for(int i=0;i+1<ribs;++i)b.arch(c,band[0]+3+step*(i+.5),line+3,y1,half,std::max(.6,step/2-3),half-.5,hi-line-1.8,Kit::Rise,Clay);
        }
        for(int i=0;i<9;++i){
            const double t=-.8+1.6*i/8,x=c+t*half,top=line+(hi-line)*(1-t*t);
            const P q{x,top-3-d.of(0,3),i%3==2?d.of(well1+2,z1-2):d.of(z0+3,well0-2)};
            Houses2::hood(b,q,.16,Copper);
            b.rod(q+P{0,.2,0},{q.x,top+.6,q.z},.02,Dark);
        }
        // Two towns, not one: each on a storey of vaults of its own, with a garden court open to the sky between them.
        const double y2=u.lo[0]+(u.hi[0]-u.lo[0])*.5,y3=u.hi[0];
        const double gap0=west.x1()+2,gap1=east.x0()-2;
        const Bay lw{(u.x0()+gap0)/2,u.z,(gap0-u.x0())/2,u.hz,{0,0},{0,0}},le{(gap1+u.x1())/2,u.z,(u.x1()-gap1)/2,u.hz-3,{0,0},{0,0}};
        for(const Bay* q:{&lw,&le}){
            const int mm=q==&lw?-1:3;
            const double h=y2-u.lo[0],in=9.4;
            b.box(q->x0()+in,q->x1()-in,u.lo[0],y2-.4,q->z0()+in,q->z1()-in,mm<0?Brick:stone(mm));
            b.box(q->x0()+in-1,q->x1()-in+1,y2-.4,y2,q->z0()+in-1,q->z1()-in+1,Pave);
            b.box(q->x0()-.2,q->x1()+.2,u.lo[0]-1.1,u.lo[0]+.02,q->z0()-.2,q->z1()+.2,Tuff);
            b.box(q->x0()-.5,q->x1()+.5,u.lo[0]-.45,u.lo[0]+.0,q->z0()-.5,q->z1()+.5,Pale);
            for(int side:{0,1}){
                const double wall=side?l.z1()-7.2:l.z0()+7.2,edge=side?q->z1():q->z0(),far=std::abs(edge-wall);
                if(far>1.5)for(double x=q->x0()+1.1,next_=0;x<q->x1()-.5;x=next_){
                    const double gap_=d.of(3.4,4.8),w=d.of(.42,.66),out=edge>wall?1:-1,top_=u.lo[0]-1.1,tall=std::min(5.2,1.6+far*.8);
                    next_=x+gap_;
                    if(d.odds(.09)){                                // here a stone was lost: two oak struts instead
                        for(double s:{-.3,.3})b.rod({x+s,top_-tall,wall-out*.2},{x+s,top_-.15,wall+out*far*.86},.17,Timber);
                        b.box(x-.6,x+.6,top_-.3,top_,std::min(wall,wall+out*far*.92),std::max(wall,wall+out*far*.92),Timber);
                    }else{
                        const int rows=3+int(d.of(0,1.99));
                        const auto reach=[&](double v){return v<.45?.22*std::sqrt(v/.45):v<.62?.22+.10*(v-.45)/.17:.32+.68*(1-std::sqrt(std::max(0.,1-(v-.62)*(v-.62)/.1444)));};      // round below, a fillet, then a hollow curve up to the edge
                        for(int k=0;k<rows;++k)for(int h_=0;h_<3;++h_){
                            const double v0=(k+h_/3.)/rows,v1=(k+(h_+1)/3.)/rows,r0=.25+far*.97*reach(v0),r1=.25+far*.97*reach(v1),w0=w*(.9+.1*v0),w1=w*(.9+.1*v1);
                            b.loft(top_-tall*(1-v0)+(h_?0:.018),top_-tall*(1-v1),{x,wall+out*(r0/2-.2),w0,r0/2+.2,.05},{x,wall+out*(r1/2-.2),w1,r1/2+.2,.05},(k*7+int(x))%5==0?Tuff:Quarry);
                        }
                        const double r_=.25+far*.97*reach(.62);
                        b.rod({x-w-.05,top_-tall*.38,wall+out*r_},{x+w+.05,top_-tall*.38,wall+out*r_},.13,Tuff);
                        b.box(x-w-.12,x+w+.12,top_-.3,top_+.01,std::min(wall,wall+out*far*1.02),std::max(wall,wall+out*far*1.02),Pale);
                    }
                    if(next_<q->x1()-.5)b.arch(x+gap_/2,wall+out*far*.52,top_-gap_*.42,top_+.01,gap_/2,far*.46,gap_/2-.42,gap_*.3,Kit::Round,Quarry);      // small vaults from corbel to corbel carry the edge
                }
            }
            for(int side=0;side<4;++side){
                const Flank f{side,q->x0(),q->x1(),side<2?q->z0():q->z0()+in,side<2?q->z1():q->z1()-in};
                for(double t=f.from();t<f.to()-5;){
                    double w=d.of(10,18);
                    if(f.to()-t-w<8)w=f.to()-t;
                    const bool first=t<f.from()+.01,last=t+w>f.to()-.01;
                    archBay(b,d,f,t,t+w,side<2&&(first||last)?0:d.of(0,.9),in,u.lo[0],h,mm,useOf(d));
                    if(side<2)for(int s:{-1,1})if(s<0?first:last){
                        const Flank g{s<0?2:3,q->x0(),q->x1(),q->z0(),q->z1()};
                        clad(b,d,g,side==0?q->z0()+.2:q->z1()-in,side==0?q->z0()+in:q->z1()-.2,-.02,u.lo[0],y2-.4,mm);
                    }
                    t+=w;
                }
            }
        }
        const Bay &tw=west,&te=east;
        (void)y3;
        for(const Bay* f:{&tw,&te})for(int s:{-1,1})for(int e:{-1,1}){      // a pier under every corner of a town, because an open arch may lie there
            const double px=f->x+s*(f->hx-1.5),pz=f->z+e*(f->hz-1.5);
            b.box(px-1.4,px+1.4,u.lo[0],y2,pz-1.4,pz+1.4,Quarry);
            b.box(px-1.7,px+1.7,y2-1.1,y2-.6,pz-1.7,pz+1.7,Lime);
            standVaults.push_back({px,pz,y2,2});
        }
        // the court in the gap, on the crown of the great arch
        const double gm=(gap0+gap1)/2;
        for(const auto& court:{std::array<double,2>{u.z0()+2,well0},std::array<double,2>{well1,u.z1()-2}}){
            b.box(gap0,gap1,y1-.6,y1,court[0],court[1],Pave);
            for(double edge:{court[0]+.2,court[1]-.2})for(double x=gap0;x<gap1-1;x+=6){
                const double w=std::min(6.,gap1-x);
                b.place(kit.lib.rail,{x,y1,edge},0,w/6,1,1);
            }
            const int beds=std::max(1,int((court[1]-court[0])/17));
            for(int i=0;i<beds;++i){
                const double z=court[0]+(court[1]-court[0])*(i+.5)/beds;
                b.box(gm-8,gm+8,y1,y1+.8,z-5,z+5,Quarry);
                b.bed(gm-7.6,gm+7.6,y1+.81,z-4.6,z+4.6,1.3,12,.7,.8,true);
                for(int k=0;k<1;++k){
                    const double g=d.of(.8,1.2);
                    b.place(green[k%2],{gm-5+5*k+d.of(-1,1),y1+.8,z+d.of(-2.5,2.5)},d.of(0,6),g,g*d.of(.9,1.2),g,unsigned(d.next()));
                }
            }
            for(int i=0;i<5;++i)b.place(green[2],{d.of(gap0+2,gap1-2),y1+.1,court[0]<well0?court[1]:court[0]},court[0]<well0?M_PI:0,d.of(.6,1.2),d.of(1,2.6),.7,unsigned(d.next()));      // over the edge of the light shaft
        }
        // a footbridge from town to town, one thin arch
        b.arch(gm,u.z+6,y2-7,y2+.2,(gap1-gap0)/2,1.6,(gap1-gap0)/2-.4,6.4,Kit::Rise,Lime);
        for(int s:{-1,1})for(double x=gap0;x<gap1-1;x+=6){
            const double w=std::min(6.,gap1-x);
            b.place(kit.lib.rail,{x,y2+.2,u.z+6+s*1.5},0,w/6,1,1);
        }
        // Terraces round the upper storey: houses with their backs to it, beds and trees along the edge.
        struct Strip {
            double x0,x1,z0,z1,spin;
        };
        const Strip strips[]={{u.x0(),tw.x0(),u.z0(),u.z1(),M_PI/2},{te.x1(),u.x1(),le.z0(),le.z1(),-M_PI/2},{tw.x0(),gap0-1,tw.z1(),u.z1(),M_PI},{gap1+1,te.x1(),le.z0(),te.z0(),0}};
        for(const Strip& s:strips){
            const bool along=s.x1-s.x0<s.z1-s.z0&&std::abs(std::abs(s.spin)-M_PI/2)<.1;
            const double wide=along?s.x1-s.x0:s.z1-s.z0,from=along?s.z0:s.x0,to=along?s.z1:s.x1,rows=std::min(wide-4.2,10.);
            if(wide<5)continue;
            for(double t=from+2;t<to-6;){
                const double w=d.of(5.5,11),m=t+w/2;
                t+=w;
                if(t>to-1)break;
                const bool home=rows>6&&d.odds(.66);
                if(home){
                    const double back=s.spin>0&&along?s.x1-rows/2-.3:along?s.x0+rows/2+.3:s.spin>1?s.z0+rows/2+.3:s.z1-rows/2-.3;
                    house(b,d,along?back:m,y2,along?m:back,s.spin,w-.15,rows,3.3*(1+int(d.of(0,2.7))),1);
                }else{
                    const double X=along?(s.x0+s.x1)/2:m,Z=along?m:(s.z0+s.z1)/2;
                    b.box(X-1.9,X+1.9,y2,y2+.7,Z-1.9,Z+1.9,Quarry);
                    b.bed(X-1.6,X+1.6,y2+.71,Z-1.6,Z+1.6,.9,14,.7,.8,true);
                }
                const double E=along?(s.spin>0?s.x0+.1:s.x1-.1):0,F=along?0:(s.spin>1?s.z1-.1:s.z0+.1);
                if(d.odds(.6))b.place(green[2],{along?E:m,y2+.1,along?m:F},s.spin,d.of(.5,1.),d.of(.6,2.),.6,unsigned(d.next()));
            }
        }
        // Higher than the plan's boxes, inside their footprint: a draft until the plan agent has answered (22 December)
        const auto split=[&](const Bay& f,bool alongX,double part,double high,double low,int m0,int m1,bool hall){
            const double cut=alongX?f.x0()+2*f.hx*part:f.z0()+2*f.hz*part;
            Bay a=f,c=f;
            if(alongX)a.x=(f.x0()+cut)/2,a.hx=(cut-f.x0())/2,c.x=(cut+f.x1())/2,c.hx=(f.x1()-cut)/2;
            else a.z=(f.z0()+cut)/2,a.hz=(cut-f.z0())/2,c.z=(cut+f.z1())/2,c.hz=(f.z1()-cut)/2;
            if(2*(alongX?c.hx:c.hz)<28){
                hillTown(b,d,f,y2,high,m0,hall);
                return;
            }
            hillTown(b,d,a,y2,high,m0,hall);
            hillTown(b,d,c,y2,low,m1,false);
        };
        std::printf("VAULTS towns: %.1f x %.1f m and %.1f x %.1f m\n",2*west.hx,2*west.hz,2*east.hx,2*east.hz);
        split(west,true,.62,200,128,-1,3,true);
        split(east,false,.55,160,104,3,-1,false);
        hangers(b,d,l,belt);
        hangers(b,d,r,belt);
        // lift heads: where the shafts come out on the terraces
        for(size_t i=0;i<p.pier.size();++i)if(way[i]==2){
            const Pier& q=p.pier[i];
            for(int s:{-1,1})for(int e:{-1,1})b.box(q.x+s*3.2-.5,q.x+s*3.2+.5,0,y2+5,q.z+e*3.2-.5,q.z+e*3.2+.5,Quarry);
            b.box(q.x-4.2,q.x+4.2,y2+5,y2+5.5,q.z-4.2,q.z+4.2,Copper);
        }
    }
