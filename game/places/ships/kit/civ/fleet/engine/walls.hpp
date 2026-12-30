// Walls of giants with real form, included by craft.hpp inside its namespace. A box marked `rows SEED SHARE` carries on each flat face a relief that is
// computed, not stored: sight and shadow rays travel through the same shape. It only stands OUT from the box, so what is fixed to the wall stays fixed.
//   60-150 m  sections, some standing 4.5 m proud         20-50 m  bays between ribs and deck ledges that run through the whole section
//   2-9 m     storeys of glazing behind parapets, plates, housings, recesses, hatches      under 1 m  mullions, joints, louvres, pipes
// Every size grows out of the flat wall with nearness (width of a pixel at the bay's middle, from the eye in `civcity::lens`), so nothing jumps.
struct Bit {double u0,u1,v0,v1,h=0;int what=0;double tone=1,x=0,w=1;};              // a piece of even height; x: -1..1 across a pipe; w: how far its own colour has come in
enum {Skin=0,Pane,Joint,Deep,Pipe,Ledge,Beam,Housing,Shine};
struct Bay {double row=0,rw=4.3;bool closed=false,hall=false;double I,J,i,j,su,sv,bw,bh,u0,v0,px,go=0,e=0,sh=3.4,W=2.15,f1,f2,f3,h0;bool glazed=false;P tone{1,1,1};bool known=false,asked=false,gangs=false,pipes=false;double s1=0,pu=0,pv=0,in=0,all=0;int what=0;};



inline double soft(double px,double w){return px<w*.3?1.:1-step(.3,1,px/w);}
inline bool areaLit(){static const int on=[]{const char* q=std::getenv("PERI_CIV_FARLIT");return q?std::atoi(q):0;}();return on==1||(on==2&&civcity::waterRay);}
inline bool shipRoom(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_SHIPROOM");return q&&std::atoi(q)>0;}();return on;}
inline bool hullLight(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_HULLLIGHT");return q&&std::atoi(q)>0;}();return on;}
struct Wall {
    // Is this room lit? e: share of its bay. Rooms go on and off in groups.
    static bool on(double I,double m,double k_,double seed,double e){if(!hullLight()||e>.8)return hash(I,m,k_,seed,20)<e;const double w=3+std::floor(6.99*hash(I,m,seed,40));return hash(I,m,std::floor(k_/w),seed,41)<e/.85&&hash(I,m,k_,seed,20)<.85;}
    P h;double r=0,seed=0,share=0;int k=0,sg=1;double A=0,B=0;bool up=true;double base=0,zone=0,start=0;static constexpr double Row=24.2;      // base: height of the flat part's foot in the ship, zone: which stretch of the ship; k: axis of the face, A x B: half of its flat part
    static constexpr double Most=8.6;
    Wall(P h_,double r_,double seed_,double share_,int k_,int sg_,P mid=P{0,0,0}):h(h_),r(r_),seed(seed_*8+k_*2+(sg_>0)),share(share_),k(k_),sg(sg_){up=k!=1;A=(k==0?h.z:h.x)-r;B=(k==1?h.z:h.y)-r;if(!up)share=0;if(!up&&hullLight()){up=true;base=mid.z-B;start=mid.x-A;zone=std::floor(mid.z/9000+.5)+(sg<0?500:900);}else if(up){base=mid.y-B;start=(k==0?mid.z:mid.x)-A;zone=std::floor(mid.z/9000+.5);}}
    bool good()const{return A>6&&B>6;}
    double wide(P p)const{return (k==0?p.z:p.x)+A;}double high(P p)const{return (k==1?p.z:p.y)+B;}double out(P p)const{return sg*(k==0?p.x:k==1?p.y:p.z)-(k==0?h.x:k==1?h.y:h.z);}
    P place(double u,double v,double w)const{u-=A;v-=B;const double a=sg*((k==0?h.x:k==1?h.y:h.z)+w);return k==0?P{a,v,u}:k==1?P{u,a,v}:P{u,v,a};}
    P across()const{return k==0?P{0,0,1}:P{1,0,0};}P upward()const{return k==1?P{0,0,1}:P{0,1,0};}P face()const{return k==0?P{double(sg),0,0}:k==1?P{0,double(sg),0}:P{0,0,double(sg)};}
    // Where people live: quarters of two sections' height (194 m) and some 620 m along the ship, one grid for the whole ship, only in walls marked for it (share).
    // Everything else is closed: armour in large fields, machinery, no decks. A quarter is dense rows; one in seven has halls 23 m high at its foot.
    double sections()const{return std::max(1.,std::round(2*A/150));}
    static bool marketOn(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_HULLMARKET");return q&&std::atoi(q)>0&&nightOn();}();return on;}
    static bool planOn(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_HULLPLAN");return q&&std::atoi(q)>0&&marketOn();}();return on;}
    static constexpr double Often=.55,Calm=.67,OftenPlan=.3,District=.45,Works=.9,Quiet=.78,Failed=.12,Glare=3;      // Works: ledges with lamps inside a work area; Quiet: share of the armour that is no work area; Glare: open market halls against a room
    bool dock()const{return share>=1.5;}
    bool marks(double row,double I,bool closed)const{return closed&&planOn()&&hash(std::floor((start+(I+.5)*2*A/sections())/900),std::floor(row/16),k,zone,13)<Quiet;}
    double burns(const Bay& b,double q)const{if(!planOn())return 1;const double at=b.i*64+q;if(marks(b.row,b.I,b.closed)&&(hash(std::floor((b.I*2+b.i)/2),b.row,zone,14)<.5)!=(std::fmod(b.I*2+b.i,2.)<1))return 0;return hash(b.I,b.row,at,seed,15)<Failed?0:1;}
    bool market(double J,double I)const{if(!marketOn()||2*A<700)return false;const double col=std::floor((start+(I+.5)*2*A/sections())/620),cell=std::floor(col/4);
        if(!(hash(cell,seed,41)<(planOn()?OftenPlan:Often)&&col-4*cell==std::floor(4*hash(cell,seed,42))))return false;const double J0=std::floor((base+2*B*(.3+.4*hash(cell,seed,43)))/(4*Row));return planOn()?J>=J0&&J<J0+4:J==J0;}
    double farLit(double plain)const{const double MarketLit=(2*GoHall*.95+2*GoRoom*(planOn()?.5:.8))/4;if(planOn()){const double lived=dock()?Lit/.6*.75:Lit/.6*District*.85*0.6789;return lived+(2*A<700?0:OftenPlan/4*std::min(1.,16*Row/(2*B))*MarketLit*Glare);}return marketOn()?plain*Calm+(2*A<700?0:Often/4*std::min(1.,4*Row/(2*B))*MarketLit):plain;}
    int use(double J,double I)const{if(!(share>0))return 0;if(market(J,I))return 3;const double J2=std::floor(J/2),col=std::floor((start+(I+.5)*2*A/sections())/620);if(share<1.5&&(planOn()?hash(std::floor(J2/2),std::floor(col/3),k,zone,71)>=District||hash(J2,col,k,3)>=.85:hash(J2,col,k,3)>=.6))return 0;                                    // share 2: the walls round the great dock, lived in all over
        return hash(J2,col,k,4)<.85?1:2;}
    double blind(double I,double m,double k_)const{return !planOn()?1:hash(I,m,k_,seed,31)<.25?.32:1.2267;}      // mean 1
    // One deck: -1 closed or without glass; else the share of its rooms that are lit. hall: one room as high as the deck.
    static bool nightOn(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_HULLNIGHT");return q&&std::atoi(q)>0;}();return on;}
    double busy(double row,double I)const{if(!planOn())return calm(row,I);return dock()?.75:.55+.45*calm(row,I);}
    double calm(double row,double I)const{if(!nightOn())return 1;const double x=(start+(I+.5)*2*A/sections())/1300,y=row*Row/520,i=std::floor(x),j=std::floor(y),a=step(0,1,x-i),b=step(0,1,y-j);
        const double n=mix(mix(hash(i,j,k,61),hash(i+1,j,k,61),a),mix(hash(i,j+1,k,61),hash(i+1,j+1,k,61),a),b);return mix(0.2865,.06+.95*step(.48,.88,n),step(700,2600,2*A));}
    double lived(double row,int what,bool& hall,double I)const{if(what==3){hall=row-4*std::floor(row/4)<2;return hall?.95:planOn()?.5:.8;}const double e=plain(row,what,hall)*(marketOn()&&!planOn()?Calm:1);return e<=0||!nightOn()?e:hall?e*std::min(1.,.2+busy(row,I)):std::min(.8,e*busy(row,I));}
    double plain(double row,int what,bool& hall)const{hall=false;if(!what)return -1;if(what==2&&row-8*std::floor(row/8)<2){hall=true;return .8;}return hash(row,zone,4)<(what==1?.88:.5)?.10+.34*hash(row,zone,5):-1;}
    static constexpr double GoRoom=.453,GoHall=.762,Glass=.236,Lit=.0727;      // panes per area of a glazed deck and of a hall; means over a wall of quarters
    // Deck lamps: about every third lived-in deck is a gangway, and closed fields carry a row along some upper edges, with housings under the ledge every 12 m or so, 3,000 lm each, thrown down along the wall. Warm where people
    // live, cool where they work. Values as civ-lampvalue.hpp: light on white = lux / 250.
    static constexpr double Lumen=3000,Drop=.45,Caught=.35;      // Caught: share of a lamp's light that meets the wall, from wall-test.cpp
    static constexpr double Arm=3.7,Strong=3,CaughtArm=.45;      // CaughtArm: a matt lamp looking down sends half its light to the wall beside it, less what the ribs take
    bool split(double J)const{return nightOn()&&hash(J,zone,11)<.6;}
    double group(double row,double I)const{return marks(row,I,true)?(.35+.35*hash(row,zone,17)):nightOn()?.35+1.3*hash(std::floor((start+(I+.5)*2*A/sections())/450),row,zone,12):1;}
    bool gang(double row,int what)const{if(!up)return false;if(what==3)return true;if(what)return hash(row,zone,7)<.34;const double m=row-4*std::floor(row/4);return (m==3||(m==1&&split(std::floor(row/4))))&&hash(row,zone,7)<(planOn()?Works:nightOn()?.9:hullLight()?.75:.4);}
    P bulb(double row,double I,bool closed)const{return bulb(row);}
    double share_(double row,double I,bool closed)const{return !planOn()?1:marks(row,I,closed)?(1-Failed)/2:1-Failed;}      // of the lamps in a row that burn
    P bulb(double row)const{return hash(row,zone,8)<.62?P{1.16,.96,.62}:P{.92,1.01,1.16};}
    // Light of the nearest three on a point of the wall below them. n: the point's normal in the part's axes.
    P under(const Bay& b,double u,double v,double w,P n)const{
        const double iw=b.bw-2.4,k=std::max(1.,std::round(iw/12)),pitch=iw/k,x=u-(b.u0+1.2),dv=v-(b.v0+b.bh-1.3-Drop),c=std::clamp(std::floor(x/pitch),0.,k-1);if(dv>-.02)return {0,0,0};const P a=across(),y=upward(),f=face();double sum=0;
        for(int i=-1;i<2;++i){const double q=c+i;if(q<0||q>=k||!(burns(b,q)>0))continue;const double du=x-(q+.5)*pitch,dw=w-(b.h0+(nightOn()&&b.closed?Arm:1.15)),d2=std::max(.08,du*du+dv*dv+dw*dw),d=std::sqrt(d2);const double cs=-(du*a.dot(n)+dv*y.dot(n)+dw*f.dot(n))/d;if(cs>0)sum+=cs*(-dv/d)/d2;}      // a matt face looking down: candela falls with the cosine
        return bulb(b.row,b.I,b.closed)*(sum*Lumen/M_PI/250*(nightOn()&&b.closed?Strong*group(b.row,b.I):1));}
    // Mean of glazing (x) and of lit glazing (y) over a height `foot` round v: exact, so lines neither sparkle nor jump.
    void decks(double u,double v,double foot,double& glass,double& lit,P& lamps)const{glass=lit=0;lamps=P{0,0,0};const double y=base+v,a=y-foot/2,b=y+foot/2,n=sections(),su=2*A/n,ua=std::max(0.,u-foot/2),ub=std::min(2*A,u+foot/2);double all=0;
        const int from=int(std::floor(a/Row)),to=std::min(from+15,int(std::floor(b/Row))),left=int(std::clamp(std::floor(ua/su),0.,n-1)),right=std::min(left+3,int(std::clamp(std::floor(ub/su),0.,n-1)));
        for(int I=left;I<=right;++I){const double wu=std::max(1e-6,std::min(ub,(I+1)*su)-std::max(ua,I*su));double J=1e9;int what=0;
            for(int i=from;i<=to;++i){if(std::floor(i/4.)!=J)J=std::floor(i/4.),what=use(J,I);const double w=wu*(std::min(b,(i+1)*Row)-std::max(a,i*Row));bool hall;const double e=lived(i,what,hall,I),g=w*(hall?GoHall:GoRoom);all+=w;if(e>=0)glass+=g,lit+=g*e*(what==3&&planOn()?Glare:1);if(gang(i,what))lamps=lamps+bulb(i,I,!what)*(w*share_(i,I,!what)*(nightOn()&&!what?Strong*CaughtArm/Caught*group(i,I):1));}}
        all=1/std::max(all,1e-9);lamps=lamps*all;glass*=all;lit*=all;}
    Bay bay(double u,double v,P eye,double pixel,bool full=false)const{
        Bay b;const double nu=std::max(1.,std::round(2*A/150)),nv=std::max(1.,std::round(2*B/88));const bool ship=up;b.su=2*A/nu;b.sv=ship?4*Row:2*B/nv;b.I=std::clamp(std::floor(u/b.su),0.,nu-1);b.J=ship?std::floor((base+v)/b.sv):std::clamp(std::floor(v/b.sv),0.,nv-1);const double foot=ship?b.J*b.sv-base:b.J*b.sv;
        const int what=ship?use(b.J,b.I):0;b.closed=ship&&!what;b.what=what;const double c=std::max(1.,std::round(b.su/(b.closed?62+30*hash(b.I,seed,1):26+22*hash(b.I,seed,1)))),q=b.closed?(split(b.J)?2:1):ship?4:std::max(1.,std::round(b.sv/(21+8*hash(b.J,seed,2))));b.bw=b.su/c;b.bh=b.sv/q;
        b.i=std::clamp(std::floor((u-b.I*b.su)/b.bw),0.,c-1);b.j=std::clamp(std::floor((v-foot)/b.bh),0.,q-1);b.u0=b.I*b.su+b.i*b.bw;b.v0=foot+b.j*b.bh;b.row=b.J*4+(b.closed?(split(b.J)&&b.j<1?1:3):b.j);
        b.px=pixel>0?(place(b.u0+b.bw/2,b.v0+b.bh/2,0)-eye).size()*pixel:1e9;
        b.f1=soft(b.px,5.5);b.f2=soft(b.px,3);b.f3=soft(b.px,.5);b.h0=proud(b);if(!(b.f2>0)&&!full)return b;
        const double e=lived(b.row,what,b.hall,b.I);b.glazed=e>=0;

        if(!full)return b;const double z=hash(b.I,b.J*64+b.j,b.i,seed,5);b.e=b.hall?e:std::max(0.,e)*(hullLight()?(z<.35?.15:1.4577):.45+1.1*z);
        const double ih=b.bh-1.3,iw=b.bw-2.4,n=b.hall?1:std::max(1.,std::round(ih/3.4));b.sh=ih/n;b.W=iw/std::max(1.,std::round(iw/(b.hall?4.3:2.15)));b.rw=b.hall?iw:2*b.W;b.go=std::max(0.,(b.sh-1.45)*n/b.bh*iw/b.bw*(1-.16/b.W));
        const double g=hash(b.I,b.J,seed,6),l=hash(b.I,b.J*64+b.j,b.i,seed,7);const P warm{1,.68,.38},cold{.70,.86,1},mild{1,.84,.62};b.tone=l<.8?(g<.68?warm:g<.86?mild:cold):l<.9?cold:mild;return b;}
    // Marks of a field that only a ray near its plates needs.
    bool lampRow(Bay& b)const{if(!b.asked){b.asked=true;b.gangs=up&&gang(b.row,planOn()?b.what:!b.closed);}return b.gangs;}
    void know(Bay& b)const{if(!(b.f2>0))return;lampRow(b);b.s1=hash(b.I,b.J*64+b.j,b.i,seed,9);b.pipes=!b.glazed&&b.s1<(b.closed?.16:.10);if(!b.glazed&&!b.pipes){const double big=b.closed?2.3:1;b.pu=(5+4*hash(b.s1*997,1))*big;b.pv=(3.4+3.2*hash(b.s1*997,2))*big;}b.known=true;}
    struct Slim {double seed=0,start=0,base=0,u0=0,v0=0,bw=-1,bh=0,pixel=0;P eye{0,0,0},h{0,0,0};double A=0,B=0,r=0,zone=0,share=0;Bay b;};
    bool same(const Slim& q,P eye,double pixel)const{return q.seed==seed&&q.start==start&&q.base==base&&q.pixel==pixel&&q.eye.x==eye.x&&q.eye.y==eye.y&&q.eye.z==eye.z&&q.h.x==h.x&&q.h.y==h.y&&q.h.z==h.z&&q.A==A&&q.B==B&&q.r==r&&q.zone==zone&&q.share==share;}
    static Slim& slim(double seed,double at){alignas(64) static thread_local Slim kept[8];return kept[(unsigned(int(seed))*7u+unsigned(int(at)))&7u];}
    double proud(const Bay& b)const{return A>60||B>45?(hash(b.I,seed,8)<.38?4.5*soft(b.px,60):0):0;}      // whole pilasters from foot to top
    Bit bit(double u,double v,P eye,double pixel)const{return bit(u,v,bay(u,v,eye,pixel));}
    Bit bit(double u,double v,const Bay& b)const{
        const double f1=b.f1,f2=b.f2,f3=b.f3,h0=b.h0;Bit o{b.u0,b.u0+b.bw,b.v0,b.v0+b.bh,h0};if(!(f1>0))return o;
        const double x=u-b.u0,y=v-b.v0,rib=1.2;                                      // half a rib each side of the bay
        if(x<rib||x>b.bw-rib){if(x<rib)o.u1=b.u0+rib;else o.u0=o.u1-rib;o.h+=3*f1;o.what=Beam;o.w=f1;return o;}
        o.u0+=rib;o.u1-=rib;if(y>b.bh-1.3){o.v0=o.v1-1.3;o.h+=1.9*f1;o.what=Ledge;o.w=f1;return o;}
        o.v1-=1.3;if(!(f2>0))return o;
        if(b.known?b.gangs:up&&gang(b.row,planOn()?b.what:!b.closed)){if(y>b.bh-1.3-Drop){                                              // duct with the lamp housings
                o.v0=o.v1-Drop;const double k=std::max(1.,std::round((b.bw-2.4)/12)),p=(b.bw-2.4)/k,c=std::clamp(std::floor((x-rib)/p),0.,k-1),m=b.u0+rib+(c+.5)*p;o.w=f2;
                if(std::abs(u-m)<.6){o.u0=m-.6;o.u1=m+.6;o.h+=(nightOn()&&b.closed?Arm+.2:1.35)*f2;const bool low=v<o.v0+.14;o.what=low&&burns(b,c)>0?Shine:Housing;if(low)o.v1=o.v0+.14;else o.v0+=.14;}
                else{if(u<m)o.u1=m-.6,o.u0=std::max(o.u0,m-p/2);else o.u0=m+.6,o.u1=std::min(o.u1,m+p/2);o.h+=.35*f2;o.what=Beam;}return o;}
            o.v1-=Drop;}
        const double s1=b.known?b.s1:hash(b.I,b.J*64+b.j,b.i,seed,9);
        const auto cut=[](double& lo,double& hi,double at,double n){const double w=(hi-lo)/n,i=std::clamp(std::floor((at-lo)/w),0.,n-1);hi=lo+(i+1)*w;lo+=i*w;return i;};
        if(b.glazed){
            o.v1=b.v0+b.bh-1.3;cut(o.v0,o.v1,v,b.hall?1:std::max(1.,std::round((o.v1-o.v0)/3.4)));if(b.known?b.gangs:gang(b.row,planOn()?b.what:!b.closed))o.v1=std::min(o.v1,b.v0+b.bh-1.3-Drop);const double z=v-o.v0,t=o.v1-o.v0;
            if(z<.5){o.v1=o.v0+.5;o.h+=1.0*f2;o.what=Ledge;o.w=f2;return o;}
            if(z<1.05){o.v1=o.v0+1.05;o.v0+=.5;o.h+=.5*f2;return o;}
            if(z>t-.4){o.v0=o.v1-.4;o.h+=.5*f2;return o;}
            o.v0+=1.05;o.v1-=.4;o.what=Pane;if(!(f3>0))return o;
            if(b.hall){cut(o.v0,o.v1,v,4);if(v-o.v0<.16){o.v1=o.v0+.16;o.h+=.32*f3;o.what=Beam;o.w=f3;return o;}o.v0+=.16;}cut(o.u0,o.u1,u,std::max(1.,std::round((o.u1-o.u0)/(b.hall?4.3:2.15))));if(u-o.u0<.08){o.u1=o.u0+.08;o.h+=.32*f3;o.what=Beam;o.w=f3;}else if(u>o.u1-.08){o.u0=o.u1-.08;o.h+=.32*f3;o.what=Beam;o.w=f3;}else o.u0+=.08,o.u1-=.08;return o;}
        if(s1<(b.closed?.16:.10)){                                                                      // pipes that run up the whole bay
            const double n=std::max(1.,std::round((o.u1-o.u0)/1.5));cut(o.u0,o.u1,u,n);const double g=soft(b.px,1.5),w=(o.u1-o.u0)*(.28+.12*hash(std::floor(u),seed,10)),m=(o.u0+o.u1)/2;if(!(g>0)){o.h+=.3*f2;return o;}
            if(std::abs(u-m)<w){o.u0=m-w;o.u1=m+w;o.h+=(.3+.6*g)*f2;o.what=Pipe;o.w=g;o.x=(u-m)/w;const double c=o.v0+4*std::floor((v-o.v0)/4);if(v-c<.3&&f3>0){o.v0=c;o.v1=std::min(o.v1,c+.3);o.h+=.12*f3;o.what=Beam;o.w=f3;}else{o.v0=c+(f3>0?.3:0);o.v1=std::min(o.v1,c+4);}}
            else{if(u<m)o.u1=m-w;else o.u0=m+w;o.h+=(.3-.2*g)*f2;o.what=Deep;o.w=g;}return o;}
        const double big=b.closed?2.3:1,pu=b.known?b.pu:(5+4*hash(s1*997,1))*big,pv=b.known?b.pv:(3.4+3.2*hash(s1*997,2))*big,nu=std::max(1.,std::round((o.u1-o.u0)/pu)),nv=std::max(1.,std::round((o.v1-o.v0)/pv)),a=cut(o.u0,o.u1,u,nu),c=cut(o.v0,o.v1,v,nv);
        const double id=s1*9973+a*31+c*7,t_=hash(id,seed,11),t=b.closed?std::max(0.,2*t_-1):t_,z=hash(id,seed,12);o.tone=1+.30*(hash(id,seed,13)-.5)*f2;
        const auto rim=[&](double w){if(u<o.u0+w){o.u1=o.u0+w;return true;}if(u>o.u1-w){o.u0=o.u1-w;return true;}if(v<o.v0+w){o.u0+=w;o.u1-=w;o.v1=o.v0+w;return true;}if(v>o.v1-w){o.u0+=w;o.u1-=w;o.v0=o.v1-w;return true;}o.u0+=w;o.u1-=w;o.v0+=w;o.v1-=w;return false;};
        const Bit plate=o;const bool seam=f3>0&&rim(.07);const Bit gap=o;o=plate;const auto body=[&]{
        if(t<.46){o.h+=(.15+.4*z)*f2;return o;}
        if(t<.60){const double g=soft(b.px,.7);if(!(g>0)){o.h+=.3*f2;return o;}const double n=std::max(1.,std::round((o.v1-o.v0)/.7));cut(o.v0,o.v1,v,n);const double m=(o.v0+o.v1)/2;if(v<m){o.v1=m;o.h+=(.3+.25*g)*f2;}else{o.v0=m;o.h+=(.3-.25*g)*f2;o.what=Deep;o.w=g;}return o;}
        if(t<.70){if(rim(.7))o.h+=.8*f2;else o.h+=.03*f2,o.what=Deep;return o;}
        if(t<.86){const double nx=1+std::floor(2.99*z),ny=1+std::floor(1.99*hash(id,seed,14)),p=cut(o.u0,o.u1,u,nx),q=cut(o.v0,o.v1,v,ny);if(rim(.35))o.h+=.12*f2;else o.h+=(.4+2.0*hash(id,p,q,seed,15))*f2,o.tone*=.85+.3*hash(id,p,q,seed,16);return o;}
        const double m=(o.u0+o.u1)/2,w=.65,H=std::min(2.1,o.v1-o.v0-.3);                   // a door with its frame
        if(u<m-w){o.u1=m-w;}else if(u>m+w){o.u0=m+w;}else if(v>o.v0+H){o.u0=m-w;o.u1=m+w;o.v0+=H;}else{o.u0=m-w;o.u1=m+w;o.v1=o.v0+H;if(rim(.14))o.h+=.42*f2,o.what=Beam;else o.h+=.1*f2,o.what=Deep;return o;}
        o.h+=.18*f2;return o;};
        o.w=f2;const double h1=o.h;body();const auto within=[&](Bit& j){j.u0=std::max(j.u0,o.u0);j.u1=std::min(j.u1,o.u1);j.v0=std::max(j.v0,o.v0);j.v1=std::min(j.v1,o.v1);};Bit j=gap;if(!seam){within(j);o.u0=j.u0;o.u1=j.u1;o.v0=j.v0;o.v1=j.v1;return o;}j.h=mix(o.h,h1+.02*f2,f3);j.what=Joint;j.w=f3;j.tone=plate.tone;
        within(j);return j;
    }
    // First surface of the relief along p + v t. n: its normal in the part's axes.
    bool meet(P p,P v,double from,double to,P eye,double pixel,double& t,P& n)const{
        const double w0=out(p),dw=sg*(k==0?v.x:k==1?v.y:v.z),U=wide(p),V=high(p),du=k==0?v.z:v.x,dv=k==1?v.z:v.y;double a=from,b=to;int side=-1;
        const auto clip=[&](double x,double d,double hi,int s){if(std::abs(d)<1e-13)return x>=0&&x<=hi;const double i=1/d,q=-x*i,r_=(hi-x)*i,lo=std::min(q,r_);if(lo>a)a=lo,side=s;b=std::min(b,std::max(q,r_));return a<b;};
        if(!clip(w0,dw,Most,2)||!clip(U,du,2*A,0)||!clip(V,dv,2*B,1))return false;
        if((p+v*a-eye).size()*pixel>90||!(pixel>0))return false;
        if(dw>-1e-13&&!clip(w0,dw,(A>60||B>45?4.5:0)+(nightOn()?std::max(3.,Arm+.2):3.)+1e-3,2))return false;
            double s=a;bool inside=side<0,fresh=false;Bay b_;b_.bw=-1;
            const auto hit=[&](P m){n=m;if(!(t>from&&t<to))return false;if(fresh){Slim& q=slim(seed,start+base);q.seed=seed;q.start=start;q.base=base;q.u0=b_.u0;q.v0=b_.v0;q.bw=b_.bw;q.bh=b_.bh;q.pixel=pixel;q.eye=eye;q.h=h;q.A=A;q.B=B;q.r=r;q.zone=zone;q.share=share;q.b=b_;}return true;};
            {const Slim& q=slim(seed,start+base);if(q.seed==seed&&q.start==start){const double at=s+1e-6,u=std::clamp(U+du*at,0.,2*A),y=std::clamp(V+dv*at,0.,2*B);if(q.bw>0&&u>=q.u0&&u<q.u0+q.bw&&y>=q.v0&&y<q.v0+q.bh&&same(q,eye,pixel))b_=q.b;}}
            for(int c=0;c<20000;++c){if(s>=b)return false;
                const double at=s+1e-6,u=std::clamp(U+du*at,0.,2*A),y=std::clamp(V+dv*at,0.,2*B);
                if(!(b_.bw>0&&u>=b_.u0&&u<b_.u0+b_.bw&&y>=b_.v0&&y<b_.v0+b_.bh)){b_=bay(u,y,eye,pixel);fresh=true;b_.in=-1;}
                const double w=w0+dw*s;
                {
                    if(b_.in<0){b_.in=b_.h0+(b_.f2>0?(b_.glazed?1.35:nightOn()&&b_.closed&&lampRow(b_)?std::max(2.4,Arm+.2):2.4)*b_.f2:0);b_.all=std::max(b_.in,b_.h0+3*b_.f1);}
                    const double x_=u-b_.u0,y_=y-b_.v0;const bool over=w>b_.all+1e-3;
                    if(over||(w>b_.in+1e-3&&b_.f1>0&&x_>=1.2&&x_<=b_.bw-1.2&&y_<=b_.bh-1.3)){
                        const double r=over?0:1.2,u0=b_.u0+r,u1=b_.u0+b_.bw-r,v0=b_.v0,v1=b_.v0+b_.bh-(over?0:1.3),x=du>1e-13?(u1-U)/du:du<-1e-13?(u0-U)/du:1e30,z=dv>1e-13?(v1-V)/dv:dv<-1e-13?(v0-V)/dv:1e30,e=std::min(x,z),q=dw<-1e-13?((over?b_.all:b_.in)+1e-4-w0)/dw:1e30;
                        if(std::min(e,q)>=b)return false;inside=false;if(q>=e){s=std::max(e,s+1e-6);side=x<z?0:1;continue;}if(!b_.known)know(b_);if(!b_.pipes){s=std::max(q,s);if(side==2)side=0;continue;}}
                    if(!b_.known)know(b_);}
                const Bit g=bit(u,y,b_);
                if(w<g.h-2e-6&&side!=2){if(!inside){t=s;return hit(side==0?across()*(du>0?-1.:1.):upward()*(dv>0?-1.:1.));}}
                else inside=false;
                const double x=du>1e-13?(g.u1-U)/du:du<-1e-13?(g.u0-U)/du:1e30,z=dv>1e-13?(g.v1-V)/dv:dv<-1e-13?(g.v0-V)/dv:1e30,e=std::min(x,z);
                if(!inside&&dw<-1e-13){const double q=(g.h-w0)/dw;if(q<=std::min(e,b)&&q>=s-1e-6){t=std::max(q,s);return hit(face());}}
                if(e>=b)return false;s=std::max(e,s+1e-6);side=x<z?0:1;}
            return false;
    }
    // Colour, polish and light at a point of the relief. l: ray in the part's axes; px: metres of a pixel there, along the slant.
    void paint(P p,P n,P l,double px,P eye,double pixel,P& c,double& rough,double& metal,P& light,P& lamps,P& tilt,double& edge)const{
        const P in=p-n*1e-4*(std::abs(n.dot(face()))<.5?1.:0.);const double u=std::clamp(wide(in),0.,2*A),v=std::clamp(high(in),0.,2*B);const Bay b=bay(u,v,eye,pixel,share>0||up);const Bit g=bit(u,v,b);
        const bool flat=n.dot(face())>.5;edge=std::max(0.,std::min({u-g.u0,g.u1-u,v-g.v0,g.v1-v}));
        const double f2=std::min(b.f2,soft(px,3)),fr=soft(px,areaLit()?12:4.5),f3=soft(b.px,.5),fl=areaLit()?std::min(f2,soft(px,1.4)):f2;
        c=c*(g.tone*mix(1,g.what==Joint?.4:g.what==Deep?.5:g.what==Beam?.82:g.what==Ledge?1.08:1,g.w));
        if(g.what==Pipe&&flat)tilt=across()*(std::clamp(g.x,-.95,.95)/std::sqrt(1.02-g.x*g.x))*soft(b.px,1.2);
        // Lamps along the gangways: pool by pool near by, the deck's mean farther off.
        if(up){double x_,y_;P far;const double foot=std::clamp(px*std::max(.3,std::abs(l.dot(face()))),.5,360.);decks(u,v,foot,x_,y_,far);const double close=soft(px,8);far=mix(P{1.07,.98,.82}*(planOn()?.49:nightOn()?.2*3.1:.2),far,soft(px,360))*(Lumen/250*Caught/(12*Row));
            P own{0,0,0};if(close>0&&gang(b.row,planOn()?b.what:!b.closed))own=under(b,u,v,out(p),(n+tilt).unit());lamps=mix(far,own,close);
            const double wide_=areaLit()?step(.05,.10,px):0;if(g.what==Shine){light=light+bulb(b.row,b.I,b.closed)*(9*g.w*(1-wide_)*(nightOn()&&b.closed?group(b.row,b.I):1));c=c*(1-g.w);}
            // The shining strips, 1.2 m by 14 cm, by the share of the pixel they fill, not by the luck of the ray.
            if(wide_>0&&b.f2>0&&gang(b.row,planOn()?b.what:!b.closed)){const double s=px*std::max(.15,std::abs(l.dot(face()))),along=std::abs(l.dot(across())),up_=std::abs(l.dot(upward())),z=std::max(.15,std::abs(l.dot(face()))),hx=.5*s*std::sqrt(1+along*along/(z*z)),hy=.5*s*std::sqrt(1+up_*up_/(z*z));
                const double n_=std::max(1.,std::round((b.bw-2.4)/12)),p_=(b.bw-2.4)/n_,y1=b.v0+b.bh-1.3-Drop,y0=y1,top=y0+.14,cy=std::max(0.,std::min(v+hy,top)-std::max(v-hy,y0));
                if(cy>0){double sum=0;for(double q=std::max(0.,std::floor((u-hx-b.u0-1.2)/p_-.5));q<n_;++q){const double m=b.u0+1.2+(q+.5)*p_;if(m-.6>u+hx)break;sum+=std::max(0.,std::min(u+hx,m+.6)-std::max(u-hx,m-.6))*(burns(b,q)>0);}light=light+bulb(b.row,b.I,b.closed)*(9*b.f2*wide_*sum*cy/(4*hx*hy)*(nightOn()&&b.closed?group(b.row,b.I):1));}}}
        if(b.closed)c=c*(1+.26*(hash(b.I,b.J,b.i,seed,30)-.5)*soft(px,60));                    // large fields of armour, each its own batch
        if(!(share>0))return;
        P one{0,0,0},cell{0,0,0};double pane=0;
        // Between the built form and the deck's mean: every room still by itself, evenly over its storey.
        if(b.glazed&&fr>0&&areaLit()){      // every room the pixel covers, by the share it covers
            const double z=std::max(.15,std::abs(l.dot(face()))),s=px*z,al=l.dot(across())/z,uw=l.dot(upward())/z,hx=.5*s*std::sqrt(1+al*al),hy=.5*s*std::sqrt(1+uw*uw),x=u-b.u0,y=v-b.v0,x0=std::clamp(x-hx,0.,b.bw),x1=std::clamp(x+hx,0.,b.bw),y0=std::clamp(y-hy,0.,b.bh),y1=std::clamp(y+hy,0.,b.bh),area=(x1-x0)*(y1-y0);
            if(area>1e-9){const double iw=b.bw-2.4,ih=b.bh-1.3;double sum=0;for(double j=std::max(0.,std::floor(y0/b.sh));(j+.5)*b.sh<ih&&j*b.sh<y1;++j)for(double i=std::max(0.,std::floor((x0-1.2)/b.rw));(i+.01)*b.rw<iw&&1.2+i*b.rw<x1;++i){
                    const double cx=std::min({x1,1.2+(i+1)*b.rw,1.2+iw})-std::max(x0,1.2+i*b.rw),cy=std::min(y1,(j+1)*b.sh)-std::max(y0,j*b.sh);if(!(cx>0&&cy>0))continue;const double k_=b.i*64+i,m=b.J*4096+b.j*64+j;if(on(b.I,m,k_,seed,b.e))sum+=cx*cy*(.35+1.3*hash(b.I,m,k_,seed,21))*blind(b.I,m,k_);}
                cell=b.tone*(sum/area*(b.what==3&&planOn()?Glare:1)*std::max(0.,b.sh-1.45)/b.sh*(1-.16/b.W));}}
        else if(b.glazed&&fr>0){const double x=u-(b.u0+1.2),y=v-b.v0;if(x>0&&x<b.bw-2.4&&y<b.bh-1.3){const double i=std::floor(x/b.rw),j=std::floor(y/b.sh),k_=b.i*64+i,m=b.J*4096+b.j*64+j;if(on(b.I,m,k_,seed,b.e))cell=b.tone*((b.what==3&&planOn()?Glare:1)*(.35+1.3*hash(b.I,m,k_,seed,21))*blind(b.I,m,k_)*std::max(0.,b.sh-1.45)/b.sh*(1-.16/b.W));}}
        if(g.what==Pane&&flat&&f2>0){pane=mix(1-.16/b.W,1.,f3);
            const double x=u-(b.u0+1.2),y=v-b.v0,i=std::floor(x/b.rw),j=std::floor(y/b.sh),W=b.rw,H=b.sh,k_=b.i*64+i,m=b.J*4096+b.j*64+j;
            if(on(b.I,m,k_,seed,b.e)){
                const double S=(.35+1.3*hash(b.I,m,k_,seed,21))*blind(b.I,m,k_),big=b.hall?7:1,R=5.2*big,near=soft(b.px,.8);double see=1;P hue{1,1,1};const bool down=planOn()&&hash(b.I,m,k_,seed,31)<.25;
                if(near>0&&!down){const double lu=k==0?l.z:l.x,lv=l.y,ln=std::max(.03,-l.dot(face())),X=x-i*W,Y=y-j*H,tu=std::abs(lu)<1e-6?1e9:((lu>0?W-X:-X)/lu),tv=std::abs(lv)<1e-6?1e9:((lv>0?H-Y:-Y)/lv),tn=R/ln,t=std::min({tu,tv,tn}),gx=X+lu*t,gy=Y+lv*t,gz=ln*t;
                    P w=mix(P{.62,.56,.46},P{.46,.52,.50},hash(b.I,m,k_,seed,22));if(t==tv)w=lv>0?P{.70,.68,.62}:P{.34,.25,.17};
                    else if(t==tn){const double f=hash(b.I,m,k_,seed,23);if(gy<.9+.5*f&&gx>W*.12&&gx<W*(.35+.4*f))w=P{.20,.13,.08};else if(gy<1.95&&gx>W*.72&&frac(gy/.42)>.12)w=P{.36,.22,.15}*(.6+.8*hash(std::floor(gx/.17),std::floor(gy/.42),seed,24));}
                    else if(gy<2.05&&gz>R*.45&&gz<R*.62)w=P{.24,.17,.11};
                    const P q{W*.5-gx,H-.12-gy,R*.5-gz};hue=mix(P{1,1,1},P{w.x*2.96,w.y*3.05,w.z*3.50}*std::min(6.,.45+3.4*big*big/std::max(.25*big*big,q.dot(q))),near);}
                one=P{b.tone.x*hue.x,b.tone.y*hue.y,b.tone.z*hue.z}*(S*see*pane*(b.what==3&&planOn()?Glare:1));}
            else if(shipRoom()&&!b.hall&&soft(b.px,.8)>0){      // shiproom-patch.py
                const double near=soft(b.px,.8),R=5.2,lu=k==0?l.z:l.x,lv=l.y,ln=std::max(.03,-l.dot(face())),X=x-i*W,Y=y-j*H,tu=std::abs(lu)<1e-6?1e9:((lu>0?W-X:-X)/lu),tv=std::abs(lv)<1e-6?1e9:((lv>0?H-Y:-Y)/lv),tn=R/ln,t=std::min({tu,tv,tn}),gx=X+lu*t,gy=Y+lv*t,gz=ln*t;
                const double way=hash(b.I,m,k_,seed,32);const bool door=way<.5,lamp=way>.8;const double dx=W*(.30+.38*hash(b.I,m,k_,seed,33)),level=.55+.9*hash(b.I,m,k_,seed,34);
                P w=mix(P{.62,.56,.46},P{.46,.52,.50},hash(b.I,m,k_,seed,22));if(t==tv)w=lv>0?P{.70,.68,.62}:P{.34,.25,.17};
                else if(t==tn){const double fu=hash(b.I,m,k_,seed,23);if(gy<.9+.5*fu&&gx>W*.12&&gx<W*(.12+.16*fu))w=P{.20,.13,.08};else if(gy<1.95&&gx>W*.78&&frac(gy/.42)>.12)w=P{.36,.22,.15}*(.6+.8*hash(std::floor(gx/.17),std::floor(gy/.42),seed,24));}
                else if(gy<2.05&&gz>R*.45&&gz<R*.62)w=P{.24,.17,.11};
                const P from=door?P{dx,1.1,R}:lamp?P{dx,2.38,R-.22}:P{dx,.05,R},q{from.x-gx,from.y-gy,from.z-gz};const double d2=q.dot(q);
                P seen=w*(level*(.030+(door?.46:lamp?.42:.05)/(.5+d2)));
                if(t==tn&&door&&std::abs(gx-dx)<.45&&gy<2.05)seen=gy<.08?P{.10,.08,.06}:P{.62,.58,.50}*(level*(.85+.35*step(0,2.05,gy)));      // the lit passage behind the open door
                else if(t==tn&&std::abs(gx-dx)<.52&&gy<2.12)seen=seen*.55;
                if(lamp&&t==tn&&std::abs(gx-dx)<.21&&std::abs(gy-2.38)<.075)seen=std::abs(gx-dx)>.185||std::abs(gy-2.38)>.055?P{.05,.045,.04}:P{1.5,1.35,1.1}*level;      // a wall lamp in its frame above the door
                one=P{b.tone.x*seen.x,b.tone.y*seen.y,b.tone.z*seen.z}*(near*pane);}}
        const P whole=P{1,.76,.50}*.92;                                                    // mean of the tones
        const double foot=std::clamp(px*std::max(.3,std::abs(l.dot(face()))),.5,360.);double glazed,lit;P none;decks(u,v,foot,glazed,lit,none);const double m=soft(px,360),near=soft(px,9);glazed=mix(planOn()?(dock()?Glass/.6:Glass/.6*District*.85):Glass,glazed,m);lit=mix(farLit(nightOn()?Lit*0.2865:Lit),lit,m);
        P L=mix(whole,b.tone,.6*near)*lit;L=mix(L,cell,fr);L=mix(L,one,fl);
        light=light+L*.32;                                                                  // 26 cd/m2 behind a pane of mean brightness, assumed; the same mean near and far, checked with wall-test.cpp
        const double glass=.92*mix(glazed,pane,f2);c=mix(c,P{.030,.036,.042},glass);rough=mix(rough,.12,glass*f2);metal*=1-glass;
    }
};
