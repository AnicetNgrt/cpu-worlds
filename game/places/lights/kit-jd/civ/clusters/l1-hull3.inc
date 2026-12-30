    // HULL, third design: one vault that reaches the ground. Four great arches stand on the river banks, the hall's shell hangs between them, two more ribs meet at its front like a prow.
    // No deck, no platform: below y 0 there are only the ribs' own legs, on feet the plan allows. Homes stand on ledges outside and galleries inside the shell.
    struct Rib{
        P a,e;                  // both feet: x, height of the ground, z
        double top,thick0,thick1,wide0,wide1;
        P at(double t)const{
            const double q=M_PI*t,c=std::cos(q),g=(t<.5?a.y:e.y)-4;
            return {(a.x+e.x)/2+(a.x-e.x)/2*c,g+(top-g)*std::pow(std::max(0.,std::sin(q)),.9),(a.z+e.z)/2+(a.z-e.z)/2*c};
        }
        double when(double y,int side)const{         // t at height y on the side of a (0) or e (1)
            const double g=(side?e.y:a.y)-4,q=std::clamp((y-g)/(top-g),0.,1.);
            const double t=std::asin(std::pow(q,1/.9))/M_PI;
            return side?1-t:t;
        }
        P aside()const{return P{-(e.z-a.z),0,e.x-a.x}.unit();}
    };
    // One arch of hewn blocks over a dark core, open joints, a course that stands out every eighth block.
    void ribwork(Build& b,const Rib& r){
        const int n=150;
        const P s=r.aside();
        double run=0,next=0;
        for(int i=0;i<n;++i){
            const P p=r.at(double(i)/n),q=r.at(double(i+1)/n);
            const P u=(q-p).unit(),v=s.cross(u);
            const double up=std::sin(M_PI*(i+.5)/n),l=(q-p).size()/2;
            const double h=r.thick0+(r.thick1-r.thick0)*up,w=r.wide0+(r.wide1-r.wide0)*up;
            const auto block=[&](double along,double high,double broad,int m){
                Solid& o=b.put(Box,(p+q)*.5,{along,high,broad},m);
                o.u=u;
                o.v=v;
                o.w=s;
            };
            block(l+.1,h-.2,w-.2,Dark);
            block(std::max(.1,l-.04),h,w,Ashlar);
            run+=2*l;
            if(run>next){
                block(std::min(l,.7),h+.45,w+.45,Pale);
                next+=22;
            }
        }
    }
    // Lower edge of the shell between two ribs, c from 0 to 1 across the bay: a shallow arch from rib to rib. Below it the ribs stand bare, and the city passes underneath.
    static double hem(double c){
        const double q=1-std::abs(2*c-1);
        return 2+14*std::pow(q,.62);
    }
    // The shell between two ribs, down to its hem. Tall slots of light in every other field above height `from`.
    void shell(Build& b,const Rib& r,const Rib& q,double from,int seed){
        const int n=132;
        const int m=std::max(1,int(std::lround((r.at(.5)-q.at(.5)).size()/6.5)));
        for(int i=0;i<n;++i){
            const double t0=double(i)/n,t1=double(i+1)/n,mid=(t0+t1)/2;
            const double high=std::min(r.at(mid).y,q.at(mid).y);
            for(int k=0;k<m;++k){
                const double edge=hem((k+.5)/m);
                if(high<edge)continue;
                const bool slot=m>2&&(k+seed)%3==1&&std::sin(M_PI*mid)<.985&&high>from+16&&i%18>3;
                // the lantern: along the crown the middle fields stay open, so daylight falls on the galleries inside
                const bool lantern=m>2&&std::sin(M_PI*mid)>.90&&std::abs(k-m/2)<=(m>6?1:0)&&i%11>1;
                if(slot||lantern)continue;
                const double c0=double(k)/m,c1=double(k+1)/m;
                const auto p=[&](double t,double c){return r.at(t)*(1-c)+q.at(t)*c;};
                const P lo=(p(t0,c0)+p(t0,c1))*.5,hi=(p(t1,c0)+p(t1,c1))*.5,le=(p(t0,c0)+p(t1,c0))*.5,ri=(p(t0,c1)+p(t1,c1))*.5;
                const P u=(ri-le).unit();
                P v=(hi-lo).unit();
                const P w=u.cross(v).unit();
                v=w.cross(u);
                Solid& o=b.put(Box,(lo+hi)*.5,{(ri-le).size()/2+.12,(hi-lo).size()/2+.12,.9},Plaster);
                o.u=u;
                o.v=v;
                o.w=w;
                if(high<edge+4.5){                               // the hem: a thick course of cut stone
                    Solid& g=b.put(Box,(lo+hi)*.5,{(ri-le).size()/2+.2,(hi-lo).size()/2+.15,2.1},Ashlar);
                    g.u=u;
                    g.v=v;
                    g.w=w;
                }
                if(k&&(k+seed)%3!=2){                             // thin inner ribs beside the slots and between the plain fields
                    Solid& g=b.put(Box,(p(t0,c0)+p(t1,c0))*.5,{.45,(hi-lo).size()/2+.1,1.7},Ashlar);
                    g.u=u;
                    g.v=v;
                    g.w=w;
                }
            }
        }
    }
    // Homes along the shell at one height: a ledge outside on brackets, a gallery inside.
    void ledges(Build& b,Dice& d,const Rib& r,const Rib& q,double y,int epoch){
        if(y>std::min(r.top,q.top)-22)return;
        for(int e:{0,1}){
            const int s=e==(r.a.z<r.e.z?0:1)?-1:1;                 // which way is outside, along z
            const P p=r.at(r.when(y,e)),o=q.at(q.when(y,e)),low=r.at(r.when(y-9,e)),low2=q.at(q.when(y-9,e));
            const double x0=std::min(p.x,o.x)+4.5,x1=std::max(p.x,o.x)-4.5;
            if(x1-x0<6)continue;
            const auto wall=[&](double x){return p.z+(o.z-p.z)*(x-p.x)/(o.x-p.x);};
            const auto wall2=[&](double x){return low.z+(low2.z-low.z)*(x-low.x)/(low2.x-low.x);};
            for(double x=x0;x<x1-5;){
                double w=std::min(d.of(6,11),x1-x);
                if(x1-x-w<5)w=x1-x;
                const double c=x+w/2,z=wall(c);
                if(y-11<hem(std::clamp((c-p.x)/(o.x-p.x),0.,1.))){      // the great opening is here
                    x+=w;
                    continue;
                }
                for(int in:{0,1}){
                    const int f=in?-s:s;
                    const Side side_{0,f,z+f*9.4};
                    slab(b,side_,x,x+w,y-.6,y,0,9.4,Pave);
                    fence(b,side_,x,x+w,y,.2);
                    b.tube({c,y-9,wall2(c)},{c,y-3,z+f*3.},{c,y-.6,z+f*8.},.7,Ashlar);
                    if(d.odds(.8))house(b,d,c,y,z+f*4.5,side_.spin(),w-.3,6.6,3.3*(1+int(d.of(0,2.9))),epoch);
                    else green_(b,d,{c,y,z+f*4.5},d.of(.8,1.4));
                    if(d.odds(.45))b.place(green[2],side_.p(c,y,0),side_.spin(),d.of(.7,1.6),d.of(.6,1.6),1,unsigned(d.next()));
                    if(d.odds(.4)){
                        const P l=side_.p(x+.4,y,.8);
                        b.rod(l,l+P{0,3.4,0},.06,Dark);
                        Houses2::hood(b,l+P{0,3.3,0},.14,Copper);
                    }
                    if(d.odds(.3))b.place(kit.kit.old.walker[int(d.of(0,7.99))],side_.p(c,y,1.4),d.of(0,6));
                }
                x+=w;
            }
        }
    }
    // What is built into a leg: a stair on its outer face from the ground to the first ledge, doors and rooms on its two sides.
    void legtown(Build& b,Dice& d,const Rib& r,int e,double upto){
        const double g=e?r.e.y:r.a.y;
        const int s=e==(r.a.z<r.e.z?0:1)?-1:1;
        for(double y=g+2;y+8<upto;y+=8){
            const P p=r.at(r.when(y+4,e));
            const double up=std::sin(M_PI*r.when(y+4,e)),h=r.thick0+(r.thick1-r.thick0)*up,w=r.wide0+(r.wide1-r.wide0)*up;
            b.place(skinOf[3][4],{p.x,y,p.z+s*(h+.5)},s<0?0:M_PI,2*w/8,1,1);
            for(int f:{-1,1}){
                const P o{p.x+f*(w+.1),y+.2,p.z};
                const double spin=f<0?M_PI/2:-M_PI/2;
                if(d.odds(.45))b.place(kit.kit.old.wayside[d.odds(.4)?0:d.odds(.5)?5:12],o,spin);
                else if(d.odds(.5))b.place(kit.kit.old.oriel[d.odds(.5)],o+P{0,1.5,0},spin);
                if(d.odds(.6))b.place(kit.kit.old.upper[int(d.of(0,5.99))],o+P{0,4.4,0},spin);
            }
        }
    }
    // Homes on the outer face of an end rib, in the sun: one ledge above the other, each on two brackets, with plants and a lamp. f: which way they look, along x.
    void clinging(Build& b,Dice& d,const Rib& r,int e,int f,double from,double upto){
        for(double y=from;y<upto;y+=d.of(13,19)){
            const double t=r.when(y,e),up=std::sin(M_PI*t),h=r.thick0+(r.thick1-r.thick0)*up,w=r.wide0+(r.wide1-r.wide0)*up;
            const P p=r.at(t),low=r.at(r.when(y-8,e));
            const double half=h+d.of(.6,2.4);
            const Side out{1,f,p.x+f*(w+6.8)};
            slab(b,out,p.z-half,p.z+half,y-.6,y,0,7.4,Pave);
            fence(b,out,p.z-half,p.z+half,y,.2);
            for(int k:{-1,1})b.tube({low.x+f*(w-.4),y-8,low.z+k*h*.6},{p.x+f*(w+2),y-3,p.z+k*h*.6},{p.x+f*(w+5.6),y-.6,p.z+k*h*.6},.6,Ashlar);
            if(d.odds(.86))house(b,d,p.x+f*(w+2.7),y,p.z,out.spin(),2*half-.8,4.8,3.3*(1+int(d.of(0,2.6))),2);
            else green_(b,d,{p.x+f*(w+3),y,p.z},d.of(.8,1.3));
            b.place(green[2],out.p(p.z+d.of(-.6,.6)*half,y,0),out.spin(),d.of(.8,1.6),d.of(.7,1.7),1,unsigned(d.next()));
            const P l=out.p(p.z+half-.6,y,.7);
            b.rod(l,l+P{0,3.4,0},.06,Dark);
            Houses2::hood(b,l+P{0,3.3,0},.14,Copper);
        }
    }
    void w_hull3(Build& b,Dice& d,const Plan& p){
        skins();
        wheels();
        sure=true;
        auto others=stand;
        stand.clear();
        const auto foot=[&](double x,double z){
            const Pier* q=&p.pier[0];
            for(const Pier& o:p.pier)if(std::hypot(o.x-x,o.z-z)<std::hypot(q->x-x,q->z-z))q=&o;
            return P{q->x,q->foot,q->z};
        };
        // the plan's own piers, and the two feet that the plan agent has agreed to
        const Rib rib[4]={
            {foot(-50,-57),{-52,-79,28},92,5.4,3.1,5.2,2.9},
            {foot(-25,-29),{-19,-88,44},126,5.4,3.3,5.2,3.},
            {foot(36,-57),foot(31,57),149,5.4,3.6,5.2,3.2},
            {foot(50,-57),foot(44,57),149,5.4,3.6,5.2,3.2}};
        feetHull={{-52,28,-76,6},{-19,44,-85,6}};
        for(const Rib& r:rib){
            ribwork(b,r);
            for(int e:{0,1}){
                const P q=e?r.e:r.a;
                b.loft(q.y-5,q.y+2.2,{q.x,q.z,6.3,6.3,.8},{q.x,q.z,5.7,5.7,.7},Granite);
                b.loft(q.y+2.2,q.y+6,{q.x,q.z,5.7,5.7,.7},{q.x,q.z,5.5,5.5,.7},Cast);
                legtown(b,d,r,e,8);
                const P k=r.at(r.when(20,e));
                stand.push_back({k.x,k.z,20,4});
            }
        }
        for(int i=0;i<3;++i)shell(b,rib[i],rib[i+1],6,i);
        for(int i=0;i<2;++i)for(double y:{14.,34.,55.,76.,98.,120.})ledges(b,d,rib[i],rib[i+1],y,2+int(std::max(0.,y)/40));
        for(int e:{0,1}){
            clinging(b,d,rib[3],e,1,e?16.:9.,104);
            clinging(b,d,rib[0],e,-1,e?9.:15.,62);
        }
        // the prow: two ribs from the river's edge up to the front arch
        const P f0=foot(75,-29),f1=foot(75,0);
        const P crown=rib[3].at(.5),shoulder=rib[3].at(.36);
        flying(b,d,{f1.x,f1.y-3,f1.z},{f1.x+3,crown.y*.92,f1.z},crown+P{2,-3,0},7.6,7.,Ashlar,Pale,0);
        flying(b,d,{f0.x,f0.y-3,f0.z},{f0.x+3,shoulder.y*.85,f0.z},shoulder+P{2,-3,0},7.,6.4,Ashlar,Pale,1);
        for(const P& q:{f0,f1})b.loft(q.y-5,q.y+3,{q.x,q.z,6.2,6.2,.8},{q.x,q.z,5.6,5.6,.7},Granite);
        // the mill at the prow's foot, in the river
        const double wx=f1.x-14.,wy=f1.y+8.1;
        b.place(wheelPart,{wx,wy,f1.z},0,1,1,1);
        for(int s:{-1,1})b.box(wx-1,f1.x-3,wy-.7,wy+.3,f1.z+s*2.6-.5,f1.z+s*2.6+.5,Ashlar);
        // large lamps on rods under the crown of the hall
        for(int i=0;i<3;++i)for(double y:{30.,75.}){
            const P k=(rib[i].at(.5)+rib[i+1].at(.5))*.5;
            Houses2::hood(b,{k.x,y,k.z},.4,Copper);
            b.rod({k.x,y+.6,k.z},{k.x,k.y-1,k.z},.06,Dark);
        }
        grounds(b,d);
        sure=false;
        standHull=stand;
        stand=others;
    }
